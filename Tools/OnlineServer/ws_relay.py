#!/usr/bin/env python3
"""
Kachi Wars — Standalone Python 3 WebSocket-to-UDP Relay (UE 5.9 Wasm companion)

Zero external dependencies (Python 3.9+ stdlib only).
Matches Epic Games' UE 5.9 Wasm multiplayer relay pattern (`ws_relay.py`) as a
standalone companion/alternative to Node's built-in `/ws-relay` endpoint.

Features:
  - Full RFC-6455 WebSocket handshake (with optional Sec-WebSocket-Protocol echo)
  - Binary/fragmented frame encode & decode (7-bit, 16-bit, 64-bit lengths, masking)
  - Ping/Pong and clean Close frame handling
  - Dedicated per-client UDP4 socket forwarding bidirectionally to UE Dedicated Server
  - Strict SSRF allowlist restricting targets to approved host(s) & UDP port range
  - Automatic idle timeout cleanup (default 60s)
  - Optional TLS (--ssl-cert / --ssl-key) for direct wss:// usage

Usage:
  python ws_relay.py --listen-host 0.0.0.0 --listen-port 8091 --udp-host 127.0.0.1 --udp-port 7777
"""

import argparse
import asyncio
import base64
import hashlib
import logging
import signal
import socket
import ssl
import struct
import time
from typing import Optional, Set, Tuple
from urllib.parse import parse_qs, urlparse

WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
MAX_HEADER_BYTES = 16384
MAX_FRAME_BYTES = 1_048_576  # 1 MiB

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [ws-relay] %(levelname)s %(message)s",
)
log = logging.getLogger("ws_relay")


def encode_ws_frame(opcode: int, payload: bytes = b"") -> bytes:
    """Encode an unmasked server-to-client RFC-6455 WebSocket frame."""
    length = len(payload)
    first_byte = 0x80 | (opcode & 0x0F)
    if length < 126:
        header = struct.pack("!BB", first_byte, length)
    elif length <= 0xFFFF:
        header = struct.pack("!BBH", first_byte, 126, length)
    else:
        header = struct.pack("!BBQ", first_byte, 127, length)
    return header + payload


def build_close_frame(code: int = 1000, reason: str = "") -> bytes:
    reason_bytes = reason.encode("utf-8")[:123]
    return encode_ws_frame(0x8, struct.pack("!H", code) + reason_bytes)


def parse_host_port(raw: str, default_port: int) -> Optional[Tuple[str, int]]:
    if not raw:
        return None
    clean = raw.strip()
    if not clean or any(ch.isspace() for ch in clean):
        return None
    if "://" in clean:
        clean = clean.split("://", 1)[1]
    clean = clean.split("/", 1)[0]
    if not clean:
        return None

    host = clean
    port = default_port
    if clean.startswith("["):
        end = clean.find("]")
        if end == -1:
            return None
        host = clean[1:end]
        rest = clean[end + 1 :]
        if rest.startswith(":"):
            try:
                port = int(rest[1:])
            except ValueError:
                return None
    elif clean.count(":") == 1:
        host, port_str = clean.rsplit(":", 1)
        try:
            port = int(port_str)
        except ValueError:
            return None

    if not host or not (1 <= port <= 65535):
        return None
    return host, port


async def send_http_error(writer: asyncio.StreamWriter, status_line: str, body: str) -> None:
    body_bytes = body.encode("utf-8")
    response = (
        f"HTTP/1.1 {status_line}\r\n"
        "Content-Type: text/plain; charset=utf-8\r\n"
        "Connection: close\r\n"
        f"Content-Length: {len(body_bytes)}\r\n"
        "\r\n"
    ).encode("ascii") + body_bytes
    try:
        writer.write(response)
        await writer.drain()
    except Exception:
        pass


class UdpRelayProtocol(asyncio.DatagramProtocol):
    """Receives UDP datagrams from the UE server and forwards them as WS binary frames."""

    def __init__(self, writer: asyncio.StreamWriter, touch_activity) -> None:
        self.writer = writer
        self.touch_activity = touch_activity
        self.transport: Optional[asyncio.DatagramTransport] = None
        self.closed = False

    def connection_made(self, transport: asyncio.BaseTransport) -> None:
        self.transport = transport  # type: ignore[assignment]

    def datagram_received(self, data: bytes, addr) -> None:
        if self.closed or self.writer.is_closing():
            return
        self.touch_activity()
        try:
            self.writer.write(encode_ws_frame(0x2, data))
        except Exception:
            self.closed = True

    def error_received(self, exc: Exception) -> None:
        if not self.closed:
            log.warning("UDP socket error: %s", exc)

    def connection_lost(self, exc: Optional[Exception]) -> None:
        self.closed = True


class WsUdpRelayServer:
    def __init__(
        self,
        listen_host: str,
        listen_port: int,
        default_udp_host: str,
        default_udp_port: int,
        allowed_hosts: Set[str],
        port_min: int,
        port_max: int,
        idle_timeout: float,
        allowed_paths: Set[str],
    ) -> None:
        self.listen_host = listen_host
        self.listen_port = listen_port
        self.default_udp_host = default_udp_host
        self.default_udp_port = default_udp_port
        self.allowed_hosts = {h.lower() for h in allowed_hosts}
        self.allowed_hosts.add(default_udp_host.lower())
        self.port_min = port_min
        self.port_max = port_max
        self.idle_timeout = idle_timeout
        self.allowed_paths = allowed_paths

    def is_target_allowed(self, host: str, port: int) -> bool:
        if host.lower() not in self.allowed_hosts:
            return False
        return (self.port_min <= port <= self.port_max) or (port == self.default_udp_port)

    async def read_ws_frame(self, reader: asyncio.StreamReader) -> Optional[Tuple[bool, int, bytes]]:
        """Read one RFC-6455 frame with idle timeout. Returns (fin, opcode, payload) or None on EOF."""
        try:
            hdr = await asyncio.wait_for(reader.readexactly(2), timeout=self.idle_timeout)
        except (asyncio.IncompleteReadError, ConnectionError):
            return None

        b0, b1 = hdr[0], hdr[1]
        fin = (b0 & 0x80) != 0
        opcode = b0 & 0x0F
        masked = (b1 & 0x80) != 0
        length = b1 & 0x7F

        if length == 126:
            ext = await asyncio.wait_for(reader.readexactly(2), timeout=self.idle_timeout)
            (length,) = struct.unpack("!H", ext)
        elif length == 127:
            ext = await asyncio.wait_for(reader.readexactly(8), timeout=self.idle_timeout)
            (length,) = struct.unpack("!Q", ext)

        if length > MAX_FRAME_BYTES:
            raise ValueError(f"Frame payload too large ({length} bytes)")

        mask_key = b""
        if masked:
            mask_key = await asyncio.wait_for(reader.readexactly(4), timeout=self.idle_timeout)

        payload = b""
        if length > 0:
            raw_payload = await asyncio.wait_for(reader.readexactly(length), timeout=self.idle_timeout)
            if masked:
                payload = bytes(raw_payload[i] ^ mask_key[i & 3] for i in range(length))
            else:
                payload = raw_payload

        return fin, opcode, payload

    async def handle_client(
        self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter
    ) -> None:
        peer = writer.get_extra_info("peername")
        sock = writer.get_extra_info("socket")
        if sock is not None:
            try:
                sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            except OSError:
                pass

        udp_transport: Optional[asyncio.DatagramTransport] = None
        try:
            raw_headers = await asyncio.wait_for(reader.readuntil(b"\r\n\r\n"), timeout=10.0)
        except Exception:
            writer.close()
            return

        if len(raw_headers) > MAX_HEADER_BYTES:
            await send_http_error(writer, "431 Request Header Fields Too Large", "Headers too large")
            writer.close()
            return

        lines = raw_headers.decode("latin-1", errors="replace").split("\r\n")
        if not lines:
            writer.close()
            return

        req_parts = lines[0].split(" ")
        if len(req_parts) < 2 or req_parts[0].upper() != "GET":
            await send_http_error(writer, "400 Bad Request", "Expected HTTP GET upgrade")
            writer.close()
            return

        parsed_url = urlparse(req_parts[1])
        if parsed_url.path not in self.allowed_paths:
            await send_http_error(writer, "404 Not Found", "WebSocket endpoint is /ws-relay")
            writer.close()
            return

        headers = {}
        for line in lines[1:]:
            if ":" in line:
                k, v = line.split(":", 1)
                headers[k.strip().lower()] = v.strip()

        if headers.get("upgrade", "").lower() != "websocket" or "sec-websocket-key" not in headers:
            await send_http_error(writer, "400 Bad Request", "Invalid WebSocket upgrade headers")
            writer.close()
            return

        # Resolve and validate UDP relay target (SSRF protection)
        qs = parse_qs(parsed_url.query)
        target_host = self.default_udp_host
        target_port = self.default_udp_port

        if "target" in qs and qs["target"]:
            parsed_target = parse_host_port(qs["target"][0], self.default_udp_port)
            if not parsed_target:
                await send_http_error(writer, "400 Bad Request", "Invalid target parameter")
                writer.close()
                return
            target_host, target_port = parsed_target
        else:
            if "host" in qs and qs["host"]:
                target_host = qs["host"][0].strip()
            if "port" in qs and qs["port"]:
                try:
                    target_port = int(qs["port"][0])
                except ValueError:
                    await send_http_error(writer, "400 Bad Request", "Invalid port parameter")
                    writer.close()
                    return

        if not self.is_target_allowed(target_host, target_port):
            log.warning("Blocked disallowed relay target %s:%s from %s", target_host, target_port, peer)
            await send_http_error(
                writer,
                "403 Forbidden",
                f"Relay target {target_host}:{target_port} is not allowed",
            )
            writer.close()
            return

        udp_ip = "127.0.0.1" if target_host.lower() in ("localhost", "::1") else target_host

        # Send RFC-6455 101 Switching Protocols response
        ws_key = headers["sec-websocket-key"]
        accept = base64.b64encode(hashlib.sha1((ws_key + WS_GUID).encode("ascii")).digest()).decode(
            "ascii"
        )
        resp_lines = [
            "HTTP/1.1 101 Switching Protocols",
            "Upgrade: websocket",
            "Connection: Upgrade",
            f"Sec-WebSocket-Accept: {accept}",
        ]
        if "sec-websocket-protocol" in headers:
            first_proto = headers["sec-websocket-protocol"].split(",")[0].strip()
            safe_proto = "".join(c for c in first_proto if c.isalnum() or c in "._-")
            if safe_proto:
                resp_lines.append(f"Sec-WebSocket-Protocol: {safe_proto}")

        writer.write(("\r\n".join(resp_lines) + "\r\n\r\n").encode("ascii"))
        await writer.drain()

        last_activity = [time.monotonic()]

        def touch_activity() -> None:
            last_activity[0] = time.monotonic()

        loop = asyncio.get_running_loop()
        udp_transport, udp_proto = await loop.create_datagram_endpoint(
            lambda: UdpRelayProtocol(writer, touch_activity),
            remote_addr=(udp_ip, target_port),
        )
        log.info("Connected %s -> udp://%s:%d", peer, udp_ip, target_port)

        frag_chunks = []
        frag_size = 0
        frag_active = False

        try:
            while True:
                frame = await self.read_ws_frame(reader)
                if frame is None:
                    break
                touch_activity()
                fin, opcode, payload = frame

                if opcode == 0x8:  # Close
                    writer.write(build_close_frame(1000, ""))
                    await writer.drain()
                    break
                if opcode == 0x9:  # Ping -> Pong
                    writer.write(encode_ws_frame(0xA, payload))
                    await writer.drain()
                    continue
                if opcode == 0xA:  # Pong
                    continue

                if opcode in (0x1, 0x2):
                    if fin and not frag_active:
                        if payload:
                            udp_transport.sendto(payload)
                    else:
                        frag_active = True
                        frag_chunks = [payload]
                        frag_size = len(payload)
                elif opcode == 0x0 and frag_active:
                    frag_size += len(payload)
                    if frag_size > MAX_FRAME_BYTES:
                        writer.write(build_close_frame(1009, "Fragment too large"))
                        await writer.drain()
                        break
                    frag_chunks.append(payload)
                    if fin:
                        full = b"".join(frag_chunks)
                        frag_chunks = []
                        frag_size = 0
                        frag_active = False
                        if full:
                            udp_transport.sendto(full)
                else:
                    writer.write(build_close_frame(1002, "Unsupported opcode"))
                    await writer.drain()
                    break
        except asyncio.TimeoutError:
            log.info("Closing idle session %s (timeout %.0fs)", peer, self.idle_timeout)
            try:
                writer.write(build_close_frame(1000, "Idle timeout"))
                await writer.drain()
            except Exception:
                pass
        except ValueError as exc:
            log.warning("Protocol error from %s: %s", peer, exc)
            try:
                writer.write(build_close_frame(1009, str(exc)))
                await writer.drain()
            except Exception:
                pass
        except Exception as exc:
            log.debug("Session %s ended: %s", peer, exc)
        finally:
            if udp_transport is not None:
                udp_proto.closed = True
                udp_transport.close()
            try:
                writer.close()
                await writer.wait_closed()
            except Exception:
                pass
            log.info("Disconnected %s (target udp://%s:%d)", peer, udp_ip, target_port)


async def run_server(args: argparse.Namespace) -> None:
    allowed_hosts = {h.strip() for h in args.allowed_hosts.split(",") if h.strip()}
    allowed_hosts.update({"127.0.0.1", "localhost", "::1", args.udp_host})
    allowed_paths = {args.path, args.path.rstrip("/") or "/", "/"}

    relay = WsUdpRelayServer(
        listen_host=args.listen_host,
        listen_port=args.listen_port,
        default_udp_host=args.udp_host,
        default_udp_port=args.udp_port,
        allowed_hosts=allowed_hosts,
        port_min=args.port_min,
        port_max=args.port_max,
        idle_timeout=args.idle_timeout,
        allowed_paths=allowed_paths,
    )

    ssl_ctx = None
    if args.ssl_cert and args.ssl_key:
        ssl_ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ssl_ctx.load_cert_chain(certfile=args.ssl_cert, keyfile=args.ssl_key)

    server = await asyncio.start_server(
        relay.handle_client,
        host=args.listen_host,
        port=args.listen_port,
        ssl=ssl_ctx,
    )

    scheme = "wss" if ssl_ctx else "ws"
    log.info(
        "Listening on %s://%s:%d%s -> default udp://%s:%d (allowed ports %d-%d)",
        scheme,
        args.listen_host,
        args.listen_port,
        args.path,
        args.udp_host,
        args.udp_port,
        args.port_min,
        args.port_max,
    )

    stop_event = asyncio.Event()
    loop = asyncio.get_running_loop()
    for sig_name in ("SIGINT", "SIGTERM"):
        sig = getattr(signal, sig_name, None)
        if sig is not None:
            try:
                loop.add_signal_handler(sig, stop_event.set)
            except NotImplementedError:
                pass

    async with server:
        try:
            await stop_event.wait()
        except (KeyboardInterrupt, asyncio.CancelledError):
            pass


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Kachi Wars UE 5.9 Wasm WebSocket-to-UDP Relay (Python 3 stdlib only)"
    )
    parser.add_argument("--listen-host", default="0.0.0.0", help="Bind IP address (default: 0.0.0.0)")
    parser.add_argument("--listen-port", type=int, default=8091, help="WebSocket listen port (default: 8091)")
    parser.add_argument("--udp-host", default="127.0.0.1", help="Default UE server UDP host (default: 127.0.0.1)")
    parser.add_argument("--udp-port", type=int, default=7777, help="Default UE server UDP port (default: 7777)")
    parser.add_argument("--port-min", type=int, default=7777, help="Allowed min UDP target port (default: 7777)")
    parser.add_argument("--port-max", type=int, default=7799, help="Allowed max UDP target port (default: 7799)")
    parser.add_argument(
        "--allowed-hosts",
        default="127.0.0.1,localhost",
        help="Comma-separated SSRF-allowed UDP target hosts",
    )
    parser.add_argument("--idle-timeout", type=float, default=60.0, help="Idle disconnect timeout in seconds")
    parser.add_argument("--path", default="/ws-relay", help="WebSocket URL path (default: /ws-relay)")
    parser.add_argument("--ssl-cert", default="", help="Optional TLS certificate path for wss://")
    parser.add_argument("--ssl-key", default="", help="Optional TLS private key path for wss://")
    args = parser.parse_args()

    try:
        asyncio.run(run_server(args))
    except KeyboardInterrupt:
        log.info("Shutting down.")


if __name__ == "__main__":
    main()
