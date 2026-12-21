#include "KWOnlineSubsystem.h"
#include "KWLanSubsystem.h"
#include "KachiWars.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWEventsSubsystem.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWPlayerController.h"

#if !defined(PLATFORM_WASM)
#define PLATFORM_WASM 0
#endif

#if PLATFORM_WASM
#include <emscripten.h>
#include <emscripten/em_js.h>
#include <emscripten/proxying.h>
#include <emscripten/threading.h>
#endif

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HttpModule.h"
#include "KWWsUdpBridge.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"
#include "Misc/CommandLine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Modules/ModuleManager.h"

#if PLATFORM_WASM
/*
 * UE 5.9 Wasm HTTP + Origin + localStorage EM_JS Bridge.
 * Follows Epic's SocketSubsystemWasm.cpp / WasmStartup.cpp conventions:
 *  - Every pointer argument is passed as double(UPTRINT(ptr)) for Memory64 safety (Number, never BigInt).
 *  - Invoked on the browser main thread via emscripten_proxy_sync so window, fetch(), location.origin,
 *    and localStorage work reliably under -sPROXY_TO_PTHREAD.
 */
EM_JS(int, KWWasmHttp_Start, (double UrlPtr, double MethodPtr, double BodyPtr), {
	try {
		var Root = (typeof window !== "undefined") ? window : globalThis;
		if (!Root.__kwHttpReqs) { Root.__kwHttpReqs = Object.create(null); }
		if (!Root.__kwHttpNextId || Root.__kwHttpNextId > 1000000000) { Root.__kwHttpNextId = 1; }
		var Id = Root.__kwHttpNextId++;
		var Url = UrlPtr ? UTF8ToString(UrlPtr) : "";
		var Method = MethodPtr ? UTF8ToString(MethodPtr) : "GET";
		var BodyStr = BodyPtr ? UTF8ToString(BodyPtr) : "";
		var HasBody = (BodyStr.length > 0 && Method !== "GET" && Method !== "HEAD");
		var Headers = { "Accept": "application/json" };
		if (HasBody) { Headers["Content-Type"] = "application/json"; }
		var Controller = (typeof AbortController !== "undefined") ? new AbortController() : null;
		var Entry = { done: false, ok: false, status: 0, text: "", bytes: null, controller: Controller };
		Root.__kwHttpReqs[Id] = Entry;
		var Opts = {
			method: Method,
			headers: Headers,
			mode: "cors",
			cache: "no-store"
		};
		if (HasBody) { Opts.body = BodyStr; }
		if (Controller) { Opts.signal = Controller.signal; }
		fetch(Url, Opts).then(function(Resp) {
			Entry.status = Resp.status | 0;
			Entry.ok = !!Resp.ok;
			return Resp.text();
		}).then(function(Text) {
			Entry.text = Text || "";
			Entry.bytes = (typeof TextEncoder !== "undefined") ? new TextEncoder().encode(Entry.text) : null;
			Entry.done = true;
		}).catch(function() {
			Entry.ok = false;
			Entry.status = 0;
			Entry.text = "";
			Entry.bytes = new Uint8Array(0);
			Entry.done = true;
		});
		return Id;
	} catch (Err) {
		return -1;
	}
});

EM_JS(int, KWWasmHttp_Poll, (int Id, double OutStatusPtr, double OutLenPtr), {
	var Root = (typeof window !== "undefined") ? window : globalThis;
	var ReqMap = Root.__kwHttpReqs;
	if (!ReqMap || !ReqMap[Id]) { return -1; }
	var Entry = ReqMap[Id];
	if (!Entry.done) { return 0; }
	if (OutStatusPtr) {
		new Int32Array(HEAP8.buffer, OutStatusPtr, 1)[0] = Entry.status | 0;
	}
	if (OutLenPtr) {
		var ByteLen = Entry.bytes ? Entry.bytes.length : (Entry.text ? Entry.text.length : 0);
		new Int32Array(HEAP8.buffer, OutLenPtr, 1)[0] = ByteLen | 0;
	}
	return 1;
});

EM_JS(int, KWWasmHttp_ReadBody, (int Id, double BufPtr, int BufLen), {
	var Root = (typeof window !== "undefined") ? window : globalThis;
	var ReqMap = Root.__kwHttpReqs;
	if (!ReqMap || !ReqMap[Id]) { return 0; }
	var Entry = ReqMap[Id];
	delete ReqMap[Id];
	if (!BufPtr || BufLen <= 0) { return 0; }
	if (Entry.bytes && Entry.bytes.length > 0) {
		var CopyLen = Math.min(Entry.bytes.length, BufLen - 1);
		var Dst = new Uint8Array(HEAP8.buffer, BufPtr, CopyLen + 1);
		if (CopyLen > 0) {
			Dst.set(Entry.bytes.subarray(0, CopyLen), 0);
		}
		Dst[CopyLen] = 0;
		return CopyLen;
	}
	if (Entry.text && Entry.text.length > 0) {
		stringToUTF8(Entry.text, BufPtr, BufLen);
		return Math.min(Entry.text.length, BufLen - 1);
	}
	new Uint8Array(HEAP8.buffer, BufPtr, 1)[0] = 0;
	return 0;
});

EM_JS(void, KWWasmHttp_Cancel, (int Id), {
	var Root = (typeof window !== "undefined") ? window : globalThis;
	var ReqMap = Root.__kwHttpReqs;
	if (!ReqMap || !ReqMap[Id]) { return; }
	var Entry = ReqMap[Id];
	delete ReqMap[Id];
	if (Entry && Entry.controller) {
		try { Entry.controller.abort(); } catch (Err) {}
	}
});

EM_JS(int, KWWasmHttp_GetBaseApiUrl, (double BufPtr, int BufLen), {
	try {
		if (!BufPtr || BufLen <= 0) { return 0; }
		var Root = (typeof window !== "undefined") ? window : globalThis;
		var BaseUrl = "";
		if (Root.__kwBaseApiUrl && typeof Root.__kwBaseApiUrl === "string") {
			BaseUrl = Root.__kwBaseApiUrl;
		} else {
			var Origin = (Root.location && Root.location.origin) ? String(Root.location.origin) : "";
			if (!Origin || Origin === "null") { return 0; }
			var Path = (Root.location && Root.location.pathname) ? String(Root.location.pathname) : "";
			if (Path.length >= 11 && Path.slice(Path.length - 11).toLowerCase() === "/index.html") {
				Path = Path.slice(0, Path.length - 11);
			}
			while (Path.length > 0 && Path.charAt(Path.length - 1) === "/") {
				Path = Path.slice(0, Path.length - 1);
			}
			if (Path.length >= 7 && Path.slice(Path.length - 7).toLowerCase() === "/engine") {
				Path = Path.slice(0, Path.length - 7);
			} else if (Path.length >= 5 && Path.slice(Path.length - 5).toLowerCase() === "/play") {
				Path = Path.slice(0, Path.length - 5);
			}
			while (Path.length > 0 && Path.charAt(Path.length - 1) === "/") {
				Path = Path.slice(0, Path.length - 1);
			}
			var MountPrefix = Path ? Path : "";
			BaseUrl = Origin + MountPrefix;
		}
		while (BaseUrl.length > 0 && BaseUrl.charAt(BaseUrl.length - 1) === "/") {
			BaseUrl = BaseUrl.slice(0, BaseUrl.length - 1);
		}
		if (!BaseUrl || BaseUrl === "null") { return 0; }
		var Bytes = (typeof TextEncoder !== "undefined") ? new TextEncoder().encode(BaseUrl) : null;
		if (Bytes) {
			var CopyLen = Math.min(Bytes.length, BufLen - 1);
			var Dst = new Uint8Array(HEAP8.buffer, BufPtr, CopyLen + 1);
			if (CopyLen > 0) { Dst.set(Bytes.subarray(0, CopyLen), 0); }
			Dst[CopyLen] = 0;
			return CopyLen;
		}
		stringToUTF8(BaseUrl, BufPtr, BufLen);
		return Math.min(BaseUrl.length, BufLen - 1);
	} catch (Err) {
		return 0;
	}
});

EM_JS(int, WasmStorage_Get, (double KeyPtr, double BufPtr, int BufLen), {
	try {
		if (!KeyPtr || !BufPtr || BufLen <= 0) { return 0; }
		var Root = (typeof window !== "undefined") ? window : globalThis;
		if (!Root.localStorage) { return 0; }
		var Key = UTF8ToString(KeyPtr);
		var Val = Root.localStorage.getItem(Key);
		if (Val === null || Val === undefined || Val === "") { return 0; }
		var Str = String(Val);
		var Bytes = (typeof TextEncoder !== "undefined") ? new TextEncoder().encode(Str) : null;
		if (Bytes) {
			var CopyLen = Math.min(Bytes.length, BufLen - 1);
			var Dst = new Uint8Array(HEAP8.buffer, BufPtr, CopyLen + 1);
			if (CopyLen > 0) { Dst.set(Bytes.subarray(0, CopyLen), 0); }
			Dst[CopyLen] = 0;
			return CopyLen;
		}
		stringToUTF8(Str, BufPtr, BufLen);
		return Math.min(Str.length, BufLen - 1);
	} catch (Err) {
		return 0;
	}
});

EM_JS(void, WasmStorage_Set, (double KeyPtr, double ValPtr), {
	try {
		if (!KeyPtr) { return; }
		var Root = (typeof window !== "undefined") ? window : globalThis;
		if (!Root.localStorage) { return; }
		var Key = UTF8ToString(KeyPtr);
		var Val = ValPtr ? UTF8ToString(ValPtr) : "";
		Root.localStorage.setItem(Key, Val);
	} catch (Err) {
	}
});

EM_JS(int, WasmBridge_PopMatchSession, (double BufPtr, int BufLen), {
	try {
		if (!BufPtr || BufLen <= 0) { return 0; }
		var Root = (typeof window !== "undefined") ? window : globalThis;
		var Raw = "";
		if (Root.__kwMatchSession && typeof Root.__kwMatchSession === "object") {
			Raw = JSON.stringify(Root.__kwMatchSession);
			Root.__kwMatchSession = null;
		} else if (Root.sessionStorage) {
			var Stored = Root.sessionStorage.getItem("kw_active_match");
			if (Stored && typeof Stored === "string") {
				Raw = Stored;
			}
		}
		if (Root.sessionStorage) {
			try { Root.sessionStorage.removeItem("kw_active_match"); } catch (RmErr) {}
		}
		if (!Raw) { return 0; }
		var Bytes = (typeof TextEncoder !== "undefined") ? new TextEncoder().encode(Raw) : null;
		if (Bytes) {
			var CopyLen = Math.min(Bytes.length, BufLen - 1);
			var Dst = new Uint8Array(HEAP8.buffer, BufPtr, CopyLen + 1);
			if (CopyLen > 0) { Dst.set(Bytes.subarray(0, CopyLen), 0); }
			Dst[CopyLen] = 0;
			return CopyLen;
		}
		stringToUTF8(Raw, BufPtr, BufLen);
		return Math.min(Raw.length, BufLen - 1);
	} catch (Err) {
		return 0;
	}
});

EM_JS(void, WasmBridge_ReturnToWebLobby, (double SummaryPtr), {
	try {
		var Root = (typeof window !== "undefined") ? window : globalThis;
		var Summary = SummaryPtr ? UTF8ToString(SummaryPtr) : "{}";
		if (typeof Root.__kwNotifyMatchEnded === "function") {
			Root.__kwNotifyMatchEnded(Summary);
			return;
		}
		if (Root.sessionStorage) {
			try { Root.sessionStorage.setItem("kw_last_match_summary", Summary); } catch (SetErr) {}
			try { Root.sessionStorage.removeItem("kw_active_match"); } catch (RmErr) {}
		}
		var Prefix = (Root.__kwMountPrefix && typeof Root.__kwMountPrefix === "string") ? Root.__kwMountPrefix : "";
		if (Root.location) {
			Root.location.href = Prefix + "/?view=postgame";
		}
	} catch (Err) {
	}
});

EM_JS(void, WasmSockets_SetActiveRelayUrl, (double RelayUrlPtr), {
	try {
		var Root = (typeof window !== "undefined") ? window : globalThis;
		var Raw = RelayUrlPtr ? UTF8ToString(RelayUrlPtr) : "";
		Raw = Raw ? String(Raw).trim() : "";
		if (!Raw) { return; }

		// Parse BOTH the base origin+prefix (e.g. "wss://www.pcworth.com/kachiwar") AND the optional
		// ?to= / ?target= destination (e.g. "kachiwars-dedi-1:7777" for webhook-spawned Docker containers).
		// SocketSubsystemWasm can only ClientTravel to numeric IPv4 ("127.0.0.1:7777"), so preserving Target
		// here lets WrappedWS rewrite /udp?to=127.0.0.1:7777 -> /udp?to=kachiwars-dedi-1%3A7777 instead of
		// misrouting webhook matches (such as Tropical Unite) onto a pre-warmed 127.0.0.1:7777 Classic server.
		var QueryIdx = Raw.indexOf("?");
		var Base = (QueryIdx >= 0) ? Raw.slice(0, QueryIdx) : Raw;
		var QueryStr = (QueryIdx >= 0) ? Raw.slice(QueryIdx + 1) : "";
		var Target = "";
		if (QueryStr) {
			var Pairs = QueryStr.split("&");
			for (var I = 0; I < Pairs.length; ++I) {
				var Eq = Pairs[I].indexOf("=");
				if (Eq < 0) { continue; }
				var Key = Pairs[I].slice(0, Eq).trim().toLowerCase();
				if (Key === "to" || Key === "target") {
					var Val = Pairs[I].slice(Eq + 1);
					try { Target = decodeURIComponent(Val).trim(); } catch (DecErr) { Target = Val.trim(); }
					if (Target) { break; }
				}
			}
		}
		if (Base.indexOf("://") < 0) {
			var Proto = (Root.location && Root.location.protocol === "https:") ? "wss://" : "ws://";
			if (Base.charAt(0) === "/" && Root.location && Root.location.host) {
				Base = Proto + Root.location.host + Base;
			} else {
				Base = Proto + Base;
			}
		} else if (Base.slice(0, 8).toLowerCase() === "https://") {
			Base = "wss://" + Base.slice(8);
		} else if (Base.slice(0, 7).toLowerCase() === "http://") {
			Base = "ws://" + Base.slice(7);
		}
		while (Base.length > 0 && Base.charAt(Base.length - 1) === "/") {
			Base = Base.slice(0, Base.length - 1);
		}
		if (Base.length >= 4 && Base.slice(Base.length - 4).toLowerCase() === "/udp") {
			Base = Base.slice(0, Base.length - 4);
		} else if (Base.length >= 9 && Base.slice(Base.length - 9).toLowerCase() === "/ws-relay") {
			Base = Base.slice(0, Base.length - 9);
		}
		while (Base.length > 0 && Base.charAt(Base.length - 1) === "/") {
			Base = Base.slice(0, Base.length - 1);
		}
		if (!Base) { return; }

		Root.__kwActiveRelayBase = Base;
		Root.__kwActiveRelayTarget = Target;

		// Install idempotent WebSocket URL rewriter on main thread if index.html didn't already install the
		// target-aware version (also rescues older cached index.html pages that only rewrote the base host).
		if (!Root.__kwWsRelayTargetWrapped && typeof Root.WebSocket === "function") {
			var NativeWS = Root.WebSocket;
			var WrappedWS = function(url, protocols) {
				var UrlStr = String(url || "");
				try {
					var Override = Root.__kwActiveRelayBase;
					var TargetOverride = Root.__kwActiveRelayTarget;
					var UdpIdx = UrlStr.indexOf("/udp?");
					var BeaconIdx = UrlStr.indexOf("/beacon?");
					if (UdpIdx >= 0 && ((Override && typeof Override === "string") || (TargetOverride && typeof TargetOverride === "string"))) {
						var EffectiveBase = (Override && typeof Override === "string") ? Override : UrlStr.slice(0, UdpIdx);
						var EffectiveSuffix = (TargetOverride && typeof TargetOverride === "string")
							? ("/udp?to=" + encodeURIComponent(TargetOverride))
							: UrlStr.slice(UdpIdx);
						var RewrittenUdp = EffectiveBase + EffectiveSuffix;
						if (RewrittenUdp !== UrlStr) {
							console.log("KWONLINE (Wasm): Rerouted relay WS " + UrlStr + " -> " + RewrittenUdp);
							UrlStr = RewrittenUdp;
						}
					} else if (BeaconIdx >= 0 && Override && typeof Override === "string") {
						var RewrittenBeacon = Override + UrlStr.slice(BeaconIdx);
						if (RewrittenBeacon !== UrlStr) {
							console.log("KWONLINE (Wasm): Rerouted relay WS " + UrlStr + " -> " + RewrittenBeacon);
							UrlStr = RewrittenBeacon;
						}
					}
				} catch (RewriteErr) {}
				if (arguments.length > 1) {
					return new NativeWS(UrlStr, protocols);
				}
				return new NativeWS(UrlStr);
			};
			WrappedWS.prototype = NativeWS.prototype;
			WrappedWS.CONNECTING = NativeWS.CONNECTING;
			WrappedWS.OPEN = NativeWS.OPEN;
			WrappedWS.CLOSING = NativeWS.CLOSING;
			WrappedWS.CLOSED = NativeWS.CLOSED;
			Root.WebSocket = WrappedWS;
			Root.__kwWsRelayWrapped = true;
			Root.__kwWsRelayTargetWrapped = true;
		}

		// Update any already-open UE 5.9 datagram sockets and drop stale connections whenever EITHER
		// the relay base OR the ?to= target changes (e.g. switching between 127.0.0.1:7777 and kachiwars-dedi-1:7777).
		if (typeof Module !== "undefined" && Module && Module["ueSockets"]) {
			var Sockets = Module["ueSockets"];
			for (var Key in Sockets) {
				if (!Object.prototype.hasOwnProperty.call(Sockets, Key)) { continue; }
				var Sock = Sockets[Key];
				if (Sock && !Sock.Closed && (Sock.Relay !== Base || (Sock._kwRelayTarget || "") !== Target)) {
					Sock.Relay = Base;
					Sock._kwRelayTarget = Target;
					if (Sock.Conns && typeof Sock.Conns.forEach === "function") {
						Sock.Conns.forEach(function(Conn) {
							if (Conn && Conn.Ws) {
								try { Conn.Ws.close(); } catch (CloseErr) {}
							}
						});
						Sock.Conns.clear();
					}
				}
			}
		}
		console.log("KWONLINE (Wasm): Active WS-to-UDP relay base = " + Base + (Target ? (" target = " + Target) : ""));
	} catch (Err) {
	}
});

EM_JS(int, WasmAccount_GetProfileName, (double BufPtr, int BufLen), {
	try {
		if (!BufPtr || BufLen <= 0) { return 0; }
		var Root = (typeof window !== "undefined") ? window : globalThis;
		var Pick = function(Raw) {
			if (typeof Raw !== "string") { return ""; }
			var S = Raw.split(String.fromCharCode(13)).join(" ").split(String.fromCharCode(10)).join(" ").replace(/[|?&]/g, " ").trim();
			if (!S) { return ""; }
			var Low = S.toLowerCase();
			if (Low === "wasm" || Low === "unknown" || Low === "localhost" || Low === "player" || Low === "commander" || Low === "guest") {
				return "";
			}
			if (Low.indexOf("web_") === 0 || Low.indexOf("kachi_") === 0) {
				return "";
			}
			return S.slice(0, 20);
		};
		var Found = "";
		// 1. Explicit page/wrapper globals
		if (!Found) { Found = Pick(Root.__kwProfileName); }
		if (!Found) { Found = Pick(Root.__kwAccountName); }
		if (!Found) { Found = Pick(Root.__kwPlayerName); }
		// 2. Live PC Worth SSO pill rendered by kw-account.js ("Playing as <b>IGN</b>")
		if (!Found && typeof document !== "undefined" && document.querySelector) {
			try {
				var IgnEl = document.querySelector("#kw-acct b");
				if (IgnEl && IgnEl.textContent) {
					Found = Pick(IgnEl.textContent);
				}
			} catch (DomErr) {}
		}
		// 3. Active Web Lobby handoff payload
		if (!Found && Root.__kwMatchSession && typeof Root.__kwMatchSession === "object") {
			Found = Pick(Root.__kwMatchSession.playerName);
		}
		if (!Found && Root.sessionStorage) {
			try {
				var SessRaw = Root.sessionStorage.getItem("kw_active_match");
				if (SessRaw) {
					var SessObj = JSON.parse(SessRaw);
					if (SessObj && typeof SessObj === "object") {
						Found = Pick(SessObj.playerName);
					}
				}
			} catch (SessErr) {}
		}
		// 4. Stored PC Worth / Lobby user profile in localStorage
		if (!Found && Root.localStorage) {
			var Keys = ["kw_auth_user", "kw_lobby_user", "kw_user", "pcworth_user", "pcworth_profile"];
			for (var I = 0; I < Keys.length && !Found; ++I) {
				try {
					var RawVal = Root.localStorage.getItem(Keys[I]);
					if (!RawVal) { continue; }
					var Trimmed = String(RawVal).trim();
					if (!Trimmed) { continue; }
					if (Trimmed.charAt(0) === "{") {
						var Obj = JSON.parse(Trimmed);
						if (Obj && typeof Obj === "object") {
							Found = Pick(Obj.ign) || Pick(Obj.username) || Pick(Obj.displayName) || Pick(Obj.name) || Pick(Obj.playerName);
						}
					} else {
						Found = Pick(Trimmed);
					}
				} catch (StoreErr) {}
			}
		}
		// 5. URL query params (?name= / ?ign= / ?playerName= / ?profile=)
		if (!Found && Root.location && Root.location.search && typeof URLSearchParams !== "undefined") {
			try {
				var QP = new URLSearchParams(Root.location.search);
				Found = Pick(QP.get("ign")) || Pick(QP.get("name")) || Pick(QP.get("playerName")) || Pick(QP.get("profile"));
			} catch (QpErr) {}
		}
		if (!Found) { return 0; }
		var Bytes = (typeof TextEncoder !== "undefined") ? new TextEncoder().encode(Found) : null;
		if (Bytes) {
			var CopyLen = Math.min(Bytes.length, BufLen - 1);
			var Dst = new Uint8Array(HEAP8.buffer, BufPtr, CopyLen + 1);
			if (CopyLen > 0) { Dst.set(Bytes.subarray(0, CopyLen), 0); }
			Dst[CopyLen] = 0;
			return CopyLen;
		}
		stringToUTF8(Found, BufPtr, BufLen);
		return Math.min(Found.length, BufLen - 1);
	} catch (Err) {
		return 0;
	}
});
#endif // PLATFORM_WASM

namespace
{
#if !PLATFORM_WASM
	const TCHAR* OnlineConfigSection = TEXT("/Script/KachiWars.KWOnlineSettings");
#endif
	constexpr float MenuPollIntervalSeconds = 4.0f;
	constexpr float RoomHeartbeatIntervalSeconds = 8.0f;
	constexpr float MatchmakingPollIntervalSeconds = 1.5f;
	constexpr float MatchmakingTickerStepSeconds = 0.25f;

	bool ParseIPv4Octets(const FString& Host, int32 (&OutOctets)[4])
	{
		FString CleanHost = Host.TrimStartAndEnd();
		FString HostOnly;
		FString UnusedPort;
		if (CleanHost.Split(TEXT(":"), &HostOnly, &UnusedPort))
		{
			CleanHost = HostOnly;
		}
		TArray<FString> Parts;
		CleanHost.ParseIntoArray(Parts, TEXT("."), false);
		if (Parts.Num() != 4)
		{
			return false;
		}
		for (int32 Idx = 0; Idx < 4; ++Idx)
		{
			const FString& Part = Parts[Idx];
			if (Part.IsEmpty() || Part.Len() > 3)
			{
				return false;
			}
			for (const TCHAR Ch : Part)
			{
				if (!FChar::IsDigit(Ch))
				{
					return false;
				}
			}
			const int32 ByteVal = FCString::Atoi(*Part);
			if (ByteVal < 0 || ByteVal > 255)
			{
				return false;
			}
			OutOctets[Idx] = ByteVal;
		}
		return true;
	}

	bool IsPrivateLanIPv4Host(const FString& Host)
	{
		int32 Octets[4];
		if (!ParseIPv4Octets(Host, Octets))
		{
			return false;
		}
		if (Octets[0] == 10)
		{
			return true; // 10.0.0.0/8
		}
		if (Octets[0] == 192 && Octets[1] == 168)
		{
			return true; // 192.168.0.0/16
		}
		if (Octets[0] == 172 && Octets[1] >= 16 && Octets[1] <= 31)
		{
			return true; // 172.16.0.0/12
		}
		if (Octets[0] == 169 && Octets[1] == 254)
		{
			return true; // 169.254.0.0/16 link-local
		}
		return false;
	}

	// "http(s)://<host>..." with a real host. Rejects what an unquoted ini URL decays to: the engine ini reader
	// treats // as a comment, so ServerApiUrl=https://game.pcworth.com was read as "https:" and then saved and
	// re-normalized to "http://https:" (v1.3.3 - v1.3.5 desktop builds).
	bool IsUsableApiUrl(const FString& Url)
	{
		FString Rest;
		if (Url.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase)) { Rest = Url.Mid(8); }
		else if (Url.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase)) { Rest = Url.Mid(7); }
		else { return false; }

		int32 HostEnd = Rest.Len();
		for (int32 I = 0; I < Rest.Len(); ++I)
		{
			const TCHAR C = Rest[I];
			if (C == TEXT('/') || C == TEXT(':') || C == TEXT('?') || C == TEXT('#')) { HostEnd = I; break; }
		}
		const FString Host = Rest.Left(HostEnd);
		return !Host.IsEmpty()
			&& !Host.Equals(TEXT("http"), ESearchCase::IgnoreCase)
			&& !Host.Equals(TEXT("https"), ESearchCase::IgnoreCase);
	}

	bool IsLegacyMigratedApiUrl(const FString& NormalizedUrl)
	{
		return NormalizedUrl.Equals(TEXT("http://100.67.151.48:8090"), ESearchCase::IgnoreCase)
			|| NormalizedUrl.Equals(TEXT("https://www.pcworth.com/kachiwar"), ESearchCase::IgnoreCase)
			|| NormalizedUrl.Equals(TEXT("http://www.pcworth.com/kachiwar"), ESearchCase::IgnoreCase)
			|| NormalizedUrl.Equals(TEXT("https://pcworth.com/kachiwar"), ESearchCase::IgnoreCase)
			|| NormalizedUrl.Equals(TEXT("http://pcworth.com/kachiwar"), ESearchCase::IgnoreCase);
	}

	FString GetConfiguredDefaultServerApiUrl()
	{
		FString ConfiguredUrl;
		if (GConfig)
		{
			GConfig->GetString(TEXT("KachiWars.Online"), TEXT("ServerApiUrl"), ConfiguredUrl, GGameIni);
		}
		ConfiguredUrl.TrimStartAndEndInline();
		while (ConfiguredUrl.EndsWith(TEXT("/")))
		{
			ConfiguredUrl.LeftChopInline(1);
		}
		// Empty or mangled config value (see IsUsableApiUrl): use the compiled-in default
		return IsUsableApiUrl(ConfiguredUrl) ? ConfiguredUrl : FString(UKWOnlineSubsystem::DefaultServerApiUrl);
	}

	FString BuildDedicatedRelayRawUrl(const FString& ServerWsRelayPath, const FString& ActiveEndpoint)
	{
		FString CliRelayUrl;
		if (FParse::Value(FCommandLine::Get(), TEXT("KWWsRelayUrl="), CliRelayUrl))
		{
			CliRelayUrl.TrimStartAndEndInline();
			if (!CliRelayUrl.IsEmpty())
			{
				return CliRelayUrl;
			}
		}

		FString RelayPath = ServerWsRelayPath.TrimStartAndEnd();
		if (RelayPath.IsEmpty())
		{
			return FString();
		}

		if (!RelayPath.Contains(TEXT("?")) && !ActiveEndpoint.IsEmpty())
		{
			FString EncodedEndpoint = ActiveEndpoint.TrimStartAndEnd();
			EncodedEndpoint.ReplaceInline(TEXT(" "), TEXT(""));
			EncodedEndpoint.ReplaceInline(TEXT(":"), TEXT("%3A"));
			RelayPath += FString::Printf(TEXT("?to=%s"), *EncodedEndpoint);
		}
		return RelayPath;
	}

#if PLATFORM_WASM
	constexpr float WasmHttpPollIntervalSeconds = 0.05f;
	constexpr int32 WasmHttpMaxBodyBytes = 4 * 1024 * 1024;
	const char* WasmKeyServerUrl = "kw_online_server_url";
	const char* WasmKeyPlayerId = "kw_persistent_player_id";

	template <typename TFunc>
	void RunOnBrowserMainThread(TFunc&& Func)
	{
		if (emscripten_is_main_runtime_thread())
		{
			Func();
			return;
		}
		TFunc* FuncPtr = &Func;
		emscripten_proxy_sync(
			emscripten_proxy_get_system_queue(),
			emscripten_main_runtime_thread_id(),
			[](void* Arg)
			{
				(*static_cast<TFunc*>(Arg))();
			},
			FuncPtr);
	}

	FString ReadBrowserBaseApiUrlOnMainThread()
	{
		char Buf[512];
		Buf[0] = '\0';
		int32 Len = 0;
		RunOnBrowserMainThread([&]()
		{
			Len = KWWasmHttp_GetBaseApiUrl(double(UPTRINT(Buf)), static_cast<int>(sizeof(Buf)));
		});
		if (Len <= 0)
		{
			return FString();
		}
		const FUTF8ToTCHAR Conv(Buf, FMath::Clamp(Len, 0, static_cast<int32>(sizeof(Buf)) - 1));
		FString BaseUrl = FString::ConstructFromPtrSize(Conv.Get(), Conv.Length());
		BaseUrl.TrimStartAndEndInline();
		while (BaseUrl.EndsWith(TEXT("/")))
		{
			BaseUrl.LeftChopInline(1);
		}
		if (!BaseUrl.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase) &&
			!BaseUrl.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
		{
			return FString();
		}
		return BaseUrl;
	}

	FString ExtractOriginFromUrl(const FString& FullUrl)
	{
		const int32 SchemeIdx = FullUrl.Find(TEXT("://"));
		if (SchemeIdx == INDEX_NONE)
		{
			return FullUrl;
		}
		const int32 PathStart = FullUrl.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromStart, SchemeIdx + 3);
		return (PathStart == INDEX_NONE) ? FullUrl : FullUrl.Left(PathStart);
	}

	FString ReadBrowserStorageOnMainThread(const char* Key)
	{
		if (!Key || Key[0] == '\0')
		{
			return FString();
		}
		char Buf[1024];
		Buf[0] = '\0';
		int32 Len = 0;
		RunOnBrowserMainThread([&]()
		{
			Len = WasmStorage_Get(double(UPTRINT(Key)), double(UPTRINT(Buf)), static_cast<int>(sizeof(Buf)));
		});
		if (Len <= 0)
		{
			return FString();
		}
		const FUTF8ToTCHAR Conv(Buf, FMath::Clamp(Len, 0, static_cast<int32>(sizeof(Buf)) - 1));
		return FString::ConstructFromPtrSize(Conv.Get(), Conv.Length()).TrimStartAndEnd();
	}

	void WriteBrowserStorageOnMainThread(const char* Key, const FString& Value)
	{
		if (!Key || Key[0] == '\0')
		{
			return;
		}
		const FTCHARToUTF8 Utf8Val(*Value);
		RunOnBrowserMainThread([&]()
		{
			WasmStorage_Set(
				double(UPTRINT(Key)),
				Utf8Val.Length() > 0 ? double(UPTRINT(Utf8Val.Get())) : 0.0);
		});
	}

	FString PopWebMatchSessionJsonOnMainThread()
	{
		constexpr int32 SessionBufSize = 16384;
		TArray<char> Buf;
		Buf.SetNumUninitialized(SessionBufSize);
		Buf[0] = '\0';
		int32 Len = 0;
		RunOnBrowserMainThread([&]()
		{
			Len = WasmBridge_PopMatchSession(double(UPTRINT(Buf.GetData())), SessionBufSize);
		});
		if (Len <= 0)
		{
			return FString();
		}
		const int32 SafeLen = FMath::Clamp(Len, 0, SessionBufSize - 1);
		Buf[SafeLen] = '\0';
		const FUTF8ToTCHAR Conv(Buf.GetData(), SafeLen);
		return FString::ConstructFromPtrSize(Conv.Get(), Conv.Length()).TrimStartAndEnd();
	}

	void ReturnToWebLobbyOnMainThread(const FString& SummaryJson)
	{
		const FString SafeSummary = SummaryJson.IsEmpty() ? TEXT("{}") : SummaryJson;
		const FTCHARToUTF8 Utf8Summary(*SafeSummary);
		RunOnBrowserMainThread([&]()
		{
			WasmBridge_ReturnToWebLobby(Utf8Summary.Length() > 0 ? double(UPTRINT(Utf8Summary.Get())) : 0.0);
		});
	}

	void ApplyWasmRelayUrlOnMainThread(const FString& RelayUrl)
	{
		const FString Clean = RelayUrl.TrimStartAndEnd();
		if (Clean.IsEmpty())
		{
			return;
		}
		const FTCHARToUTF8 Utf8Relay(*Clean);
		RunOnBrowserMainThread([&]()
		{
			WasmSockets_SetActiveRelayUrl(Utf8Relay.Length() > 0 ? double(UPTRINT(Utf8Relay.Get())) : 0.0);
		});
	}

	bool IsNumericIPv4Host(const FString& Host)
	{
		int32 Octets[4];
		return !Host.Contains(TEXT(":")) && ParseIPv4Octets(Host, Octets);
	}

	FString SimplePercentDecode(const FString& Raw)
	{
		FString Out;
		Out.Reserve(Raw.Len());
		auto HexDigit = [](TCHAR C) -> int32
		{
			if (C >= TEXT('0') && C <= TEXT('9')) { return C - TEXT('0'); }
			if (C >= TEXT('a') && C <= TEXT('f')) { return 10 + (C - TEXT('a')); }
			if (C >= TEXT('A') && C <= TEXT('F')) { return 10 + (C - TEXT('A')); }
			return -1;
		};
		for (int32 Idx = 0; Idx < Raw.Len(); ++Idx)
		{
			if (Raw[Idx] == TEXT('%') && Idx + 2 < Raw.Len())
			{
				const int32 Hi = HexDigit(Raw[Idx + 1]);
				const int32 Lo = HexDigit(Raw[Idx + 2]);
				if (Hi >= 0 && Lo >= 0)
				{
					Out.AppendChar(static_cast<TCHAR>((Hi << 4) | Lo));
					Idx += 2;
					continue;
				}
			}
			Out.AppendChar(Raw[Idx]);
		}
		return Out;
	}

	bool TryExtractRelayTargetEndpoint(const FString& RelayUrl, FString& OutEndpoint)
	{
		int32 QueryIdx = INDEX_NONE;
		if (!RelayUrl.FindChar(TEXT('?'), QueryIdx))
		{
			return false;
		}
		const FString Query = RelayUrl.Mid(QueryIdx + 1);
		TArray<FString> Pairs;
		Query.ParseIntoArray(Pairs, TEXT("&"), true);
		for (const FString& Pair : Pairs)
		{
			FString ParamKey;
			FString ParamVal;
			if (!Pair.Split(TEXT("="), &ParamKey, &ParamVal))
			{
				continue;
			}
			if (ParamKey.Equals(TEXT("target"), ESearchCase::IgnoreCase) ||
				ParamKey.Equals(TEXT("to"), ESearchCase::IgnoreCase))
			{
				FString Decoded = SimplePercentDecode(ParamVal).TrimStartAndEnd();
				if (Decoded.StartsWith(TEXT("localhost:"), ESearchCase::IgnoreCase))
				{
					Decoded = TEXT("127.0.0.1") + Decoded.RightChop(9);
				}
				FString RelayHost;
				FString RelayPort;
				if (Decoded.Split(TEXT(":"), &RelayHost, &RelayPort) &&
					IsNumericIPv4Host(RelayHost) &&
					RelayPort.IsNumeric())
				{
					OutEndpoint = FString::Printf(TEXT("%s:%s"), *RelayHost, *RelayPort);
					return true;
				}
			}
		}
		return false;
	}
#endif // PLATFORM_WASM

	FString SerializeJsonObject(const TSharedRef<FJsonObject>& Obj)
	{
		FString Out;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Obj, Writer);
		return Out;
	}

	int32 ReadJsonInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, int32 DefaultValue)
	{
		if (!Obj.IsValid())
		{
			return DefaultValue;
		}
		double Val = 0.0;
		if (Obj->TryGetNumberField(FieldName, Val))
		{
			return FMath::RoundToInt(Val);
		}
		return DefaultValue;
	}

	float ReadJsonFloat(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, float DefaultValue)
	{
		if (!Obj.IsValid())
		{
			return DefaultValue;
		}
		double Val = 0.0;
		if (Obj->TryGetNumberField(FieldName, Val))
		{
			return static_cast<float>(Val);
		}
		return DefaultValue;
	}

	bool ReadJsonBool(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, bool DefaultValue)
	{
		if (!Obj.IsValid())
		{
			return DefaultValue;
		}
		bool Val = DefaultValue;
		return Obj->TryGetBoolField(FieldName, Val) ? Val : DefaultValue;
	}

	FString ReadJsonString(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, const FString& DefaultValue = FString())
	{
		if (!Obj.IsValid())
		{
			return DefaultValue;
		}
		FString Val;
		return Obj->TryGetStringField(FieldName, Val) ? Val : DefaultValue;
	}

	bool ParseRoomObjectFromJson(const TSharedPtr<FJsonObject>& Obj, int32 DefaultProtocolVersion, FKWOnlineRoomInfo& OutInfo)
	{
		if (!Obj.IsValid())
		{
			return false;
		}

		OutInfo = FKWOnlineRoomInfo();
		OutInfo.RoomId = ReadJsonString(Obj, TEXT("roomId"));
		OutInfo.RoomName = ReadJsonString(Obj, TEXT("roomName"));
		OutInfo.HostName = ReadJsonString(Obj, TEXT("hostName"));
		OutInfo.ConnectEndpoint = ReadJsonString(Obj, TEXT("connectEndpoint"));
		OutInfo.WsRelayUrl = ReadJsonString(Obj, TEXT("wsRelayUrl"));
		OutInfo.MapName = ReadJsonString(Obj, TEXT("mapName"), TEXT("L_Arena"));
		OutInfo.Phase = ReadJsonString(Obj, TEXT("phase"), TEXT("LOBBY")).ToUpper();
		const FString HostClassStr = ReadJsonString(Obj, TEXT("hostClassId"), TEXT("kachi"));
		OutInfo.HostClassId = HostClassStr.IsEmpty() ? FName(TEXT("kachi")) : FName(*HostClassStr);
		OutInfo.TeamSize = FMath::Clamp(ReadJsonInt(Obj, TEXT("teamSize"), 4), 1, 5);
		OutInfo.KillLimit = FMath::Max(1, ReadJsonInt(Obj, TEXT("killLimit"), 50));
		OutInfo.PlayerCount = FMath::Max(0, ReadJsonInt(Obj, TEXT("playerCount"), 1));
		OutInfo.MaxPlayers = FMath::Max(2, ReadJsonInt(Obj, TEXT("maxPlayers"), OutInfo.TeamSize * 2));
		OutInfo.ProtocolVersion = ReadJsonInt(Obj, TEXT("protocolVersion"), DefaultProtocolVersion);
		OutInfo.bIsDedicated = ReadJsonBool(Obj, TEXT("isDedicated"), true);
		OutInfo.bFillBots = ReadJsonBool(Obj, TEXT("fillBots"), true);
		const bool bLocked = ReadJsonBool(Obj, TEXT("hasPassword"), false);
		OutInfo.bHasPassword = bLocked;

		if (OutInfo.RoomName.IsEmpty())
		{
			OutInfo.RoomName = !OutInfo.HostName.IsEmpty()
				? OutInfo.HostName
				: OutInfo.ConnectEndpoint;
		}

		return !OutInfo.RoomId.IsEmpty() || !OutInfo.ConnectEndpoint.IsEmpty();
	}

	FString NormalizeOnlineMapShortName(const FString& MapShortName)
	{
		FString Clean = MapShortName.TrimStartAndEnd();
		if (Clean.IsEmpty())
		{
			return TEXT("L_Arena");
		}
		int32 SlashIdx = INDEX_NONE;
		if (Clean.FindLastChar(TEXT('/'), SlashIdx))
		{
			Clean = Clean.Mid(SlashIdx + 1);
		}
		int32 DotIdx = INDEX_NONE;
		if (Clean.FindChar(TEXT('.'), DotIdx) && DotIdx > 0)
		{
			Clean = Clean.Left(DotIdx);
		}
		if (Clean.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase) || Clean.Contains(TEXT("Unite"), ESearchCase::IgnoreCase))
		{
			return TEXT("L_Arena_Tropical");
		}
		if (Clean.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase))
		{
			return TEXT("L_Arena_Skybridge");
		}
		if (Clean.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase))
		{
			return TEXT("L_Arena_3Lane");
		}
		return TEXT("L_Arena");
	}

	FString ResolveArenaMapPath(const FString& MapShortName)
	{
		FString Clean = MapShortName.TrimStartAndEnd();
		if (Clean.IsEmpty())
		{
			return TEXT("/Game/KachiWars/Maps/L_Arena");
		}
		if (Clean.StartsWith(TEXT("/Game/")))
		{
			return Clean;
		}
		if (Clean.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase))
		{
			return TEXT("/Game/KachiWars/Maps/L_Arena_3Lane");
		}
		if (Clean.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase))
		{
			return TEXT("/Game/KachiWars/Maps/L_Arena_Skybridge");
		}
		if (Clean.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase) || Clean.Contains(TEXT("Unite"), ESearchCase::IgnoreCase))
		{
			return TEXT("/Game/KachiWars/Maps/L_Arena_Tropical");
		}
		return FString::Printf(TEXT("/Game/KachiWars/Maps/%s"), *Clean);
	}

	FName ResolveOnlineHeroClassId(const FString& RawHeroId)
	{
		const FString Low = RawHeroId.TrimStartAndEnd().ToLower();
		if (Low.IsEmpty())
		{
			return TEXT("kachi");
		}
		if (Low == TEXT("kurogane")) return TEXT("ryuji");
		if (Low == TEXT("seraph")) return TEXT("seraphina");
		if (Low == TEXT("chronos")) return TEXT("vex");
		if (Low == TEXT("viper")) return TEXT("kage");
		if (Low == TEXT("frost")) return TEXT("freya");
		if (Low == TEXT("juggernaut")) return TEXT("titan");
		if (Low == TEXT("executioner") || Low == TEXT("berserker")) return TEXT("brutus");
		return UKWHeroData::GetClassDef(FName(*Low)).Id;
	}

	int32 ParseSessionTeamValue(const TSharedPtr<FJsonObject>& Obj, int32 DefaultTeam)
	{
		if (!Obj.IsValid())
		{
			return DefaultTeam;
		}
		double NumVal = 0.0;
		if (Obj->TryGetNumberField(TEXT("team"), NumVal))
		{
			const int32 Rounded = FMath::RoundToInt(NumVal);
			return (Rounded >= 0 && Rounded <= 2) ? Rounded : DefaultTeam;
		}
		FString StrVal;
		if (Obj->TryGetStringField(TEXT("team"), StrVal))
		{
			const FString Low = StrVal.TrimStartAndEnd().ToLower();
			if (Low == TEXT("red") || Low == TEXT("0")) return 0;
			if (Low == TEXT("blue") || Low == TEXT("1")) return 1;
			if (Low == TEXT("spectator") || Low == TEXT("spec") || Low == TEXT("2")) return 2;
		}
		return DefaultTeam;
	}

	FString ExtractJsonErrorMessage(const FString& Body)
	{
		if (Body.IsEmpty())
		{
			return FString();
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			FString Msg;
			if (Root->TryGetStringField(TEXT("error"), Msg) && !Msg.IsEmpty())
			{
				return Msg;
			}
			if (Root->TryGetStringField(TEXT("message"), Msg) && !Msg.IsEmpty())
			{
				return Msg;
			}
		}
		return FString();
	}
}

UKWOnlineSubsystem* UKWOnlineSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UKWOnlineSubsystem>() : nullptr;
}

void UKWOnlineSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadConfigFromDisk();

	LocalPlayerName = FPlatformProcess::ComputerName();
	ExplicitProfileName.Reset();
	FString CliName;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWName="), CliName) && !CliName.TrimStartAndEnd().IsEmpty())
	{
		SetLocalPlayerName(CliName, true);
	}
#if PLATFORM_WASM
	RefreshProfileNameFromBrowser();
	if (LocalPlayerName.IsEmpty() ||
		LocalPlayerName.Equals(TEXT("Wasm"), ESearchCase::IgnoreCase) ||
		LocalPlayerName.Equals(TEXT("Unknown"), ESearchCase::IgnoreCase) ||
		LocalPlayerName.Equals(TEXT("localhost"), ESearchCase::IgnoreCase))
	{
		const FString Suffix = PersistentPlayerId.Len() >= 4 ? PersistentPlayerId.Left(4).ToUpper() : TEXT("0001");
		LocalPlayerName = FString::Printf(TEXT("Web_%s"), *Suffix);
	}
	if (!WasmProfileSyncTickerHandle.IsValid())
	{
		WasmProfileSyncTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UKWOnlineSubsystem::TickWasmProfileSync),
			1.0f);
	}
#else
	if (ExplicitProfileName.IsEmpty())
	{
		const FString IniPath = GetIniPath();
		if (FPaths::FileExists(IniPath))
		{
			FConfigFile Cfg;
			Cfg.Read(IniPath);
			FString SavedProfile;
			if (Cfg.GetString(OnlineConfigSection, TEXT("ProfileName"), SavedProfile) && !SavedProfile.TrimStartAndEnd().IsEmpty())
			{
				SetLocalPlayerName(SavedProfile, true);
			}
		}
	}
#endif
	if (LocalPlayerName.IsEmpty())
	{
		const FString Suffix = PersistentPlayerId.Len() >= 4 ? PersistentPlayerId.Left(4).ToUpper() : TEXT("0001");
		LocalPlayerName = FString::Printf(TEXT("Kachi_%s"), *Suffix);
	}
	LocalPlayerName.ReplaceInline(TEXT("|"), TEXT("-"));
	LocalPlayerName.ReplaceInline(TEXT("?"), TEXT(""));
	LocalPlayerName.ReplaceInline(TEXT("&"), TEXT(""));
	LocalPlayerName.ReplaceInline(TEXT("\n"), TEXT(""));
	LocalPlayerName.ReplaceInline(TEXT("\r"), TEXT(""));

	// Dedicated server room password (-KWRoomPass=<pw>, forwarded from KW_ROOM_PASS by the dedicated entrypoints).
	// Advertised in register / heartbeat so the lobby lists the room as locked. Never logged.
	FString CliPw;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWRoomPass="), CliPw))
	{
		CliPw.TrimStartAndEndInline();
		if (IsValidRoomPassword(CliPw))
		{
			DedicatedRoomPassword = CliPw;
		}
		else
		{
			UE_LOG(LogKachiWars, Warning, TEXT("KWONLINE: -KWRoomPass ignored for room listing (must be 4-24 letters, digits or - _ . ! @)"));
		}
	}

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UKWOnlineSubsystem::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UKWOnlineSubsystem::HandleTravelFailure);
	}

	UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Initialized ApiUrl=%s PlayerId=%s Name=%s Dedicated=%d Wasm=%d"),
		*ServerApiUrl, *PersistentPlayerId.Left(8), *LocalPlayerName, IsRunningDedicatedServer() ? 1 : 0, PLATFORM_WASM);
}

void UKWOnlineSubsystem::Deinitialize()
{
#if !PLATFORM_WASM
	if (RelayBridge.IsValid())
	{
		RelayBridge->Stop();
		RelayBridge.Reset();
	}
#endif
	if (GEngine)
	{
		if (NetworkFailureHandle.IsValid())
		{
			GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
			NetworkFailureHandle.Reset();
		}
		if (TravelFailureHandle.IsValid())
		{
			GEngine->OnTravelFailure().Remove(TravelFailureHandle);
			TravelFailureHandle.Reset();
		}
	}

	CancelMatchmakingQueueInternal(false);
	CancelPendingMenuRequests();
	CancelHttpRequest(HostRequest);
	CancelHttpRequest(HeartbeatRequest);
	CancelHttpRequest(RoomJoinRequest);
	CancelHttpRequest(ProfileRequest);
	bRoomJoinPending = false;
	StopRoomHeartbeat();

	if (WasmHttpTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(WasmHttpTickerHandle);
		WasmHttpTickerHandle.Reset();
	}
	if (WasmProfileSyncTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(WasmProfileSyncTickerHandle);
		WasmProfileSyncTickerHandle.Reset();
	}
	if (WasmRemoteMatchEndTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(WasmRemoteMatchEndTickerHandle);
		WasmRemoteMatchEndTickerHandle.Reset();
	}

#if PLATFORM_WASM
	if (!IsEngineExitRequested() && PendingWasmRequests.Num() > 0)
	{
		TArray<int32> RemainingIds;
		RemainingIds.Reserve(PendingWasmRequests.Num());
		for (const FKWPendingWasmHttpRequest& Req : PendingWasmRequests)
		{
			if (Req.Id > 0)
			{
				RemainingIds.Add(Req.Id);
			}
		}
		RunOnBrowserMainThread([&]()
		{
			for (int32 ReqId : RemainingIds)
			{
				KWWasmHttp_Cancel(ReqId);
			}
		});
	}
#endif
	PendingWasmRequests.Reset();

	Super::Deinitialize();
}

UKWOnlineSubsystem::FKWHttpRequestHandle UKWOnlineSubsystem::SendJsonHttpRequest(
	const FString& Verb,
	const FString& FullUrl,
	const FString& JsonBody,
	float TimeoutSec,
	FKWHttpCallback Callback)
{
	FKWHttpRequestHandle Handle;

#if PLATFORM_WASM
	if (IsEngineExitRequested())
	{
		return Handle;
	}

	const FTCHARToUTF8 Utf8Url(*FullUrl);
	const FTCHARToUTF8 Utf8Verb(*Verb);
	const FTCHARToUTF8 Utf8Body(*JsonBody);

	int32 ReqId = -1;
	RunOnBrowserMainThread([&]()
	{
		ReqId = KWWasmHttp_Start(
			double(UPTRINT(Utf8Url.Get())),
			double(UPTRINT(Utf8Verb.Get())),
			Utf8Body.Length() > 0 ? double(UPTRINT(Utf8Body.Get())) : 0.0);
	});

	if (ReqId <= 0)
	{
		return Handle;
	}

	FKWPendingWasmHttpRequest Pending;
	Pending.Id = ReqId;
	Pending.DeadlineSeconds = FPlatformTime::Seconds() + static_cast<double>(FMath::Max(1.0f, TimeoutSec));
	Pending.Callback = MoveTemp(Callback);
	PendingWasmRequests.Add(MoveTemp(Pending));

	if (!WasmHttpTickerHandle.IsValid())
	{
		WasmHttpTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UKWOnlineSubsystem::TickWasmHttpRequests),
			WasmHttpPollIntervalSeconds);
	}

	Handle.WasmRequestId = ReqId;
	return Handle;
#else
	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(FullUrl);
	Req->SetVerb(Verb);
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetHeader(TEXT("Cache-Control"), TEXT("no-cache"));
	Req->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("KachiWars-Online/%d"), OnlineProtocolVersion));
	if (!JsonBody.IsEmpty())
	{
		Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Req->SetContentAsString(JsonBody);
	}
	Req->SetTimeout(TimeoutSec);

	if (Callback)
	{
		TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
		Req->OnProcessRequestComplete().BindLambda(
			[WeakThis, Cb = MoveTemp(Callback)](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
			{
				if (!WeakThis.IsValid())
				{
					return;
				}
				const bool bHasResponse = bSucceeded && Response.IsValid();
				const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
				const FString Body = Response.IsValid() ? Response->GetContentAsString() : FString();
				Cb(bHasResponse, Code, Body);
			});
	}

	if (!Req->ProcessRequest())
	{
		return Handle;
	}

	Handle.NativeRequest = Req;
	return Handle;
#endif
}

void UKWOnlineSubsystem::CancelHttpRequest(FKWHttpRequestHandle& Handle)
{
	if (Handle.NativeRequest.IsValid())
	{
		Handle.NativeRequest->OnProcessRequestComplete().Unbind();
		Handle.NativeRequest->CancelRequest();
		Handle.NativeRequest.Reset();
	}

	if (Handle.WasmRequestId > 0)
	{
		const int32 CancelId = Handle.WasmRequestId;
		Handle.WasmRequestId = 0;

		for (int32 Idx = PendingWasmRequests.Num() - 1; Idx >= 0; --Idx)
		{
			if (PendingWasmRequests[Idx].Id == CancelId)
			{
				PendingWasmRequests.RemoveAtSwap(Idx);
				break;
			}
		}

#if PLATFORM_WASM
		if (!IsEngineExitRequested())
		{
			RunOnBrowserMainThread([CancelId]()
			{
				KWWasmHttp_Cancel(CancelId);
			});
		}
#endif
	}
}

bool UKWOnlineSubsystem::TickWasmHttpRequests(float DeltaTime)
{
#if PLATFORM_WASM
	if (PendingWasmRequests.IsEmpty() || IsEngineExitRequested())
	{
		WasmHttpTickerHandle.Reset();
		return false;
	}

	struct FCompletedWasmHttp
	{
		bool bSucceeded = false;
		int32 StatusCode = 0;
		FString Body;
		FKWHttpCallback Callback;
	};

	const double NowSec = FPlatformTime::Seconds();
	TArray<FCompletedWasmHttp> Completed;
	TArray<int32> IndicesToRemove;

	// Batch-poll all active requests in a single browser main-thread hop
	RunOnBrowserMainThread([&]()
	{
		for (int32 Idx = 0; Idx < PendingWasmRequests.Num(); ++Idx)
		{
			FKWPendingWasmHttpRequest& Pending = PendingWasmRequests[Idx];
			int32 StatusCode = 0;
			int32 BodyByteLen = 0;
			const int32 PollState = KWWasmHttp_Poll(
				Pending.Id,
				double(UPTRINT(&StatusCode)),
				double(UPTRINT(&BodyByteLen)));

			if (PollState == 1)
			{
				FString BodyStr;
				if (BodyByteLen > 0)
				{
					const int32 ClampedLen = FMath::Min(BodyByteLen, WasmHttpMaxBodyBytes);
					TArray<char> Utf8Buf;
					Utf8Buf.SetNumUninitialized(ClampedLen + 1);
					const int32 Copied = KWWasmHttp_ReadBody(
						Pending.Id,
						double(UPTRINT(Utf8Buf.GetData())),
						ClampedLen + 1);
					const int32 SafeCopied = FMath::Clamp(Copied, 0, ClampedLen);
					Utf8Buf[SafeCopied] = '\0';
					if (SafeCopied > 0)
					{
						const FUTF8ToTCHAR Conv(Utf8Buf.GetData(), SafeCopied);
						BodyStr = FString::ConstructFromPtrSize(Conv.Get(), Conv.Length());
					}
				}
				else
				{
					// Still read/delete entry from window.__kwHttpReqs so nothing leaks
					KWWasmHttp_ReadBody(Pending.Id, 0.0, 0);
				}

				FCompletedWasmHttp Done;
				Done.bSucceeded = (StatusCode > 0);
				Done.StatusCode = StatusCode;
				Done.Body = MoveTemp(BodyStr);
				Done.Callback = MoveTemp(Pending.Callback);
				Completed.Add(MoveTemp(Done));
				IndicesToRemove.Add(Idx);
			}
			else if (PollState < 0 || NowSec >= Pending.DeadlineSeconds)
			{
				KWWasmHttp_Cancel(Pending.Id);

				FCompletedWasmHttp TimedOut;
				TimedOut.bSucceeded = false;
				TimedOut.StatusCode = 0;
				TimedOut.Callback = MoveTemp(Pending.Callback);
				Completed.Add(MoveTemp(TimedOut));
				IndicesToRemove.Add(Idx);
			}
		}
	});

	for (int32 RemoveIdx = IndicesToRemove.Num() - 1; RemoveIdx >= 0; --RemoveIdx)
	{
		PendingWasmRequests.RemoveAtSwap(IndicesToRemove[RemoveIdx]);
	}

	// Invoke callbacks on the GameThread AFTER PendingWasmRequests has been updated (re-entrancy safe)
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	for (FCompletedWasmHttp& Done : Completed)
	{
		if (!WeakThis.IsValid())
		{
			break;
		}
		if (Done.Callback)
		{
			Done.Callback(Done.bSucceeded, Done.StatusCode, Done.Body);
		}
	}

	if (!WeakThis.IsValid() || PendingWasmRequests.IsEmpty())
	{
		if (WeakThis.IsValid())
		{
			WasmHttpTickerHandle.Reset();
		}
		return false;
	}
	return true;
#else
	WasmHttpTickerHandle.Reset();
	return false;
#endif
}

FString UKWOnlineSubsystem::GetIniPath() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Config"), TEXT("KachiWarsOnline.ini"));
}

FString UKWOnlineSubsystem::GetEffectiveDefaultServerApiUrl() const
{
#if PLATFORM_WASM
	if (!BrowserOriginApiUrl.IsEmpty() && !IsLegacyMigratedApiUrl(BrowserOriginApiUrl))
	{
		return BrowserOriginApiUrl;
	}
#endif
	return GetConfiguredDefaultServerApiUrl();
}

FString UKWOnlineSubsystem::NormalizeApiUrl(const FString& RawUrl, const FString& FallbackUrl)
{
	const FString EffectiveFallback = !FallbackUrl.IsEmpty() ? FallbackUrl : FString(DefaultServerApiUrl);
	FString Clean = RawUrl.TrimStartAndEnd();
	Clean.ReplaceInline(TEXT(" "), TEXT(""));
	if (Clean.IsEmpty())
	{
		return EffectiveFallback;
	}
	if (!Clean.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase) &&
		!Clean.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
	{
		Clean = FString::Printf(TEXT("http://%s"), *Clean);
	}
	while (Clean.EndsWith(TEXT("/")))
	{
		Clean.LeftChopInline(1);
	}
	return Clean.IsEmpty() ? EffectiveFallback : Clean;
}

FString UKWOnlineSubsystem::SanitizeUrlOptionValue(const FString& Raw)
{
	FString Out = Raw.TrimStartAndEnd();
	Out.ReplaceInline(TEXT("?"), TEXT("%3F"));
	Out.ReplaceInline(TEXT("#"), TEXT("%23"));
	Out.ReplaceInline(TEXT("&"), TEXT("%26"));
	Out.ReplaceInline(TEXT(" "), TEXT("_"));
	Out.ReplaceInline(TEXT("\n"), TEXT(""));
	Out.ReplaceInline(TEXT("\r"), TEXT(""));
	return Out;
}

FString UKWOnlineSubsystem::ResolveWsRelayUrl(const FString& RawRelayUrl) const
{
	FString Relay = RawRelayUrl.TrimStartAndEnd();
	if (Relay.IsEmpty())
	{
		return FString();
	}
	if (Relay.StartsWith(TEXT("ws://"), ESearchCase::IgnoreCase) ||
		Relay.StartsWith(TEXT("wss://"), ESearchCase::IgnoreCase))
	{
		return Relay;
	}
	if (Relay.StartsWith(TEXT("/")))
	{
		FString Base = ServerApiUrl;
		if (Base.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
		{
			Base = TEXT("wss://") + Base.RightChop(8);
		}
		else if (Base.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase))
		{
			Base = TEXT("ws://") + Base.RightChop(7);
		}
		else
		{
			Base = TEXT("ws://") + Base;
		}
		// Avoid duplicating mount subpath (e.g. Base="wss://www.pcworth.com/kachiwar" + Relay="/kachiwar/udp?...")
		const int32 SchemeIdx = Base.Find(TEXT("://"));
		if (SchemeIdx != INDEX_NONE)
		{
			const int32 PathStart = Base.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromStart, SchemeIdx + 3);
			if (PathStart != INDEX_NONE)
			{
				const FString BaseOrigin = Base.Left(PathStart);
				const FString BasePath = Base.Mid(PathStart);
				if (Relay.Equals(BasePath, ESearchCase::IgnoreCase) ||
					Relay.StartsWith(BasePath + TEXT("/"), ESearchCase::IgnoreCase) ||
					Relay.StartsWith(BasePath + TEXT("?"), ESearchCase::IgnoreCase))
				{
					return BaseOrigin + Relay;
				}
			}
		}
		return Base + Relay;
	}
	return Relay;
}

void UKWOnlineSubsystem::LoadConfigFromDisk()
{
	PersistentPlayerId.Reset();

#if PLATFORM_WASM
	BrowserOriginApiUrl = ReadBrowserBaseApiUrlOnMainThread();
	const FString BrowserOriginOnly = ExtractOriginFromUrl(BrowserOriginApiUrl);
	ServerApiUrl = GetEffectiveDefaultServerApiUrl();

	const FString SavedBrowserUrl = ReadBrowserStorageOnMainThread(WasmKeyServerUrl);
	if (!SavedBrowserUrl.IsEmpty())
	{
		const FString NormalizedSaved = NormalizeApiUrl(SavedBrowserUrl, GetEffectiveDefaultServerApiUrl());
		const bool bLegacyStaleUrl = IsLegacyMigratedApiUrl(NormalizedSaved) || !IsUsableApiUrl(NormalizedSaved);
		const bool bBareOriginUnderSubpath =
			!BrowserOriginApiUrl.IsEmpty() &&
			!BrowserOriginOnly.IsEmpty() &&
			!BrowserOriginApiUrl.Equals(BrowserOriginOnly, ESearchCase::IgnoreCase) &&
			NormalizedSaved.Equals(BrowserOriginOnly, ESearchCase::IgnoreCase);

		if (bLegacyStaleUrl || bBareOriginUnderSubpath)
		{
			ServerApiUrl = GetEffectiveDefaultServerApiUrl();
			WriteBrowserStorageOnMainThread(WasmKeyServerUrl, ServerApiUrl);
			UE_LOG(LogKachiWars, Display, TEXT("KWONLINE (Wasm): Auto-upgraded saved ServerApiUrl %s -> %s"),
				*NormalizedSaved, *ServerApiUrl);
		}
		else
		{
			ServerApiUrl = NormalizedSaved;
		}
	}

	const FString SavedBrowserId = ReadBrowserStorageOnMainThread(WasmKeyPlayerId);
	if (!SavedBrowserId.IsEmpty())
	{
		PersistentPlayerId = SavedBrowserId;
	}
	else
	{
		PersistentPlayerId = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower);
		WriteBrowserStorageOnMainThread(WasmKeyPlayerId, PersistentPlayerId);
	}
#else
	const FString EffectiveDefaultUrl = GetEffectiveDefaultServerApiUrl();
	ServerApiUrl = EffectiveDefaultUrl;
	bool bNeedsSave = false;
	const FString IniPath = GetIniPath();
	if (FPaths::FileExists(IniPath))
	{
		FConfigFile Cfg;
		Cfg.Read(IniPath);

		FString SavedUrl;
		if (Cfg.GetString(OnlineConfigSection, TEXT("ServerApiUrl"), SavedUrl) && !SavedUrl.TrimStartAndEnd().IsEmpty())
		{
			const FString NormalizedSaved = NormalizeApiUrl(SavedUrl, EffectiveDefaultUrl);
			// Also repairs installs whose saved URL is the mangled "https:" / "http://https:" from v1.3.3 - v1.3.5
			if (IsLegacyMigratedApiUrl(NormalizedSaved) || !IsUsableApiUrl(NormalizedSaved))
			{
				ServerApiUrl = EffectiveDefaultUrl;
				bNeedsSave = true;
				UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Auto-upgraded saved ServerApiUrl %s -> %s"),
					*NormalizedSaved, *ServerApiUrl);
			}
			else
			{
				ServerApiUrl = NormalizedSaved;
			}
		}

		FString SavedId;
		if (Cfg.GetString(OnlineConfigSection, TEXT("PersistentPlayerId"), SavedId) && !SavedId.TrimStartAndEnd().IsEmpty())
		{
			PersistentPlayerId = SavedId.TrimStartAndEnd();
		}
	}

	if (PersistentPlayerId.IsEmpty())
	{
		PersistentPlayerId = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower);
		bNeedsSave = true;
	}

	if (bNeedsSave)
	{
		SaveConfigToDisk();
	}
#endif

	// Command-line overrides (applied after persistence so CLI overrides do not clobber saved user config)
	FString CliApiUrl;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWOnlineApi="), CliApiUrl) && !CliApiUrl.TrimStartAndEnd().IsEmpty())
	{
		ServerApiUrl = NormalizeApiUrl(CliApiUrl, GetEffectiveDefaultServerApiUrl());
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("KWApiUrl="), CliApiUrl) && !CliApiUrl.TrimStartAndEnd().IsEmpty())
	{
		ServerApiUrl = NormalizeApiUrl(CliApiUrl, GetEffectiveDefaultServerApiUrl());
	}

	FString CliPlayerId;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWPlayerId="), CliPlayerId) && !CliPlayerId.TrimStartAndEnd().IsEmpty())
	{
		PersistentPlayerId = CliPlayerId.TrimStartAndEnd();
	}
}

void UKWOnlineSubsystem::SaveConfigToDisk() const
{
#if PLATFORM_WASM
	if (!IsEngineExitRequested())
	{
		WriteBrowserStorageOnMainThread(WasmKeyServerUrl, ServerApiUrl);
		WriteBrowserStorageOnMainThread(WasmKeyPlayerId, PersistentPlayerId);
	}
#else
	const FString IniPath = GetIniPath();
	const FString Dir = FPaths::GetPath(IniPath);
	if (!Dir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*Dir, true);
	}

	FConfigFile Cfg;
	Cfg.SetString(OnlineConfigSection, TEXT("ServerApiUrl"), *ServerApiUrl);
	Cfg.SetString(OnlineConfigSection, TEXT("PersistentPlayerId"), *PersistentPlayerId);
	if (!ExplicitProfileName.IsEmpty())
	{
		Cfg.SetString(OnlineConfigSection, TEXT("ProfileName"), *ExplicitProfileName);
	}
	Cfg.Dirty = true;
	Cfg.Write(IniPath);
#endif
}

void UKWOnlineSubsystem::SetLocalPlayerName(const FString& InName, bool bIsExplicitProfile)
{
	FString Clean = InName.TrimStartAndEnd();
	Clean.ReplaceInline(TEXT("_"), TEXT(" "));
	Clean.ReplaceInline(TEXT("|"), TEXT("-"));
	Clean.ReplaceInline(TEXT("?"), TEXT(""));
	Clean.ReplaceInline(TEXT("&"), TEXT(""));
	Clean.ReplaceInline(TEXT("\n"), TEXT(""));
	Clean.ReplaceInline(TEXT("\r"), TEXT(""));
	Clean = Clean.TrimStartAndEnd().Left(20);
	if (Clean.IsEmpty())
	{
		return;
	}
	const bool bChanged = (LocalPlayerName != Clean) || (bIsExplicitProfile && ExplicitProfileName != Clean);
	LocalPlayerName = Clean;
	if (bIsExplicitProfile)
	{
		ExplicitProfileName = Clean;
	}
	if (bChanged)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Local player profile synced -> '%s' (explicit=%d)"), *LocalPlayerName, bIsExplicitProfile ? 1 : 0);
		PushProfileNameToActiveController();
	}
}

bool UKWOnlineSubsystem::RefreshProfileNameFromBrowser()
{
#if PLATFORM_WASM
	if (IsEngineExitRequested() || IsRunningDedicatedServer())
	{
		return false;
	}
	FString BrowserProfile;
	RunOnBrowserMainThread([&BrowserProfile]()
	{
		char Buf[128] = { 0 };
		const int32 Len = WasmAccount_GetProfileName(double(UPTRINT(Buf)), static_cast<int32>(sizeof(Buf)));
		if (Len > 0)
		{
			const int32 SafeLen = FMath::Clamp(Len, 0, static_cast<int32>(sizeof(Buf)) - 1);
			Buf[SafeLen] = '\0';
			const FUTF8ToTCHAR Conv(Buf, SafeLen);
			BrowserProfile = FString::ConstructFromPtrSize(Conv.Get(), Conv.Length()).TrimStartAndEnd();
		}
	});
	if (!BrowserProfile.IsEmpty() && (ExplicitProfileName != BrowserProfile || LocalPlayerName != BrowserProfile))
	{
		SetLocalPlayerName(BrowserProfile, true);
		return true;
	}
#endif
	return false;
}

bool UKWOnlineSubsystem::TickWasmProfileSync(float DeltaTime)
{
	if (IsEngineExitRequested())
	{
		WasmProfileSyncTickerHandle.Reset();
		return false;
	}
	RefreshProfileNameFromBrowser();
	return true;
}

void UKWOnlineSubsystem::FetchAuthenticatedProfileIfNeeded()
{
#if PLATFORM_WASM
	if (bProfileFetchAttempted || HasExplicitProfileName() || IsRunningDedicatedServer() || ServerApiUrl.IsEmpty())
	{
		return;
	}
	bProfileFetchAttempted = true;
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString Url = FString::Printf(TEXT("%s/api/profile"), *ServerApiUrl);
	ProfileRequest = SendJsonHttpRequest(TEXT("GET"), Url, FString(), 5.0f,
		[WeakThis](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->ProfileRequest.Reset();
			if (!bSucceeded || Code < 200 || Code >= 300 || Body.IsEmpty())
			{
				return;
			}
			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
			if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
			{
				return;
			}
			FString FoundName;
			const TSharedPtr<FJsonObject>* UserObj = nullptr;
			if (Root->TryGetObjectField(TEXT("user"), UserObj) && UserObj && UserObj->IsValid())
			{
				FoundName = ReadJsonString(*UserObj, TEXT("ign"));
				if (FoundName.IsEmpty()) { FoundName = ReadJsonString(*UserObj, TEXT("username")); }
				if (FoundName.IsEmpty()) { FoundName = ReadJsonString(*UserObj, TEXT("displayName")); }
			}
			const TSharedPtr<FJsonObject>* PlayerObj = nullptr;
			if (FoundName.IsEmpty() && Root->TryGetObjectField(TEXT("player"), PlayerObj) && PlayerObj && PlayerObj->IsValid())
			{
				FoundName = ReadJsonString(*PlayerObj, TEXT("ign"));
				if (FoundName.IsEmpty()) { FoundName = ReadJsonString(*PlayerObj, TEXT("username")); }
			}
			if (FoundName.IsEmpty()) { FoundName = ReadJsonString(Root, TEXT("ign")); }
			if (FoundName.IsEmpty()) { FoundName = ReadJsonString(Root, TEXT("username")); }
			FoundName = FoundName.TrimStartAndEnd();
			if (!FoundName.IsEmpty() && !Self->HasExplicitProfileName())
			{
				Self->SetLocalPlayerName(FoundName, true);
			}
		});
#endif
}

void UKWOnlineSubsystem::PushProfileNameToActiveController()
{
	if (ExplicitProfileName.IsEmpty())
	{
		return;
	}
	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return;
	}
	if (AKWPlayerController* PC = Cast<AKWPlayerController>(GI->GetFirstLocalPlayerController()))
	{
		PC->RequestSyncPlayerProfileName(ExplicitProfileName);
	}
}

void UKWOnlineSubsystem::CancelPendingMenuRequests()
{
	CancelHttpRequest(PingRequest);
	bIsPinging = false;

	CancelHttpRequest(RoomsRequest);
	bIsRefreshingRooms = false;
}

void UKWOnlineSubsystem::SetServerApiUrl(const FString& InUrl, bool bSaveToDisk)
{
	const FString Normalized = NormalizeApiUrl(InUrl, GetEffectiveDefaultServerApiUrl());
	if (bInMatchmakingQueue && !Normalized.Equals(ServerApiUrl, ESearchCase::IgnoreCase))
	{
		CancelMatchmakingQueueInternal(false);
	}
	ServerApiUrl = Normalized;

	if (bSaveToDisk)
	{
		SaveConfigToDisk();
	}

	CancelPendingMenuRequests();
	bServerReachable = false;
	ServerPingMs = -1;
	bServerDedicatedCapable = false;
	bServerWasmReady = false;
	ServerWsRelayPath.Reset();
	ServerPublicHost.Reset();
	Rooms.Reset();
	MenuPollAccumulator = 0.f;
	bHasDoneInitialMenuPoll = true;

	SetStatus(FString::Printf(TEXT("Connecting to Online Server %s..."), *ServerApiUrl));
	PingServer();
	RefreshRooms();
}

void UKWOnlineSubsystem::SetStatus(const FString& Msg, bool bIsError)
{
	LastStatusMessage = Msg;
	LastStatusTime = FPlatformTime::Seconds();
	bLastStatusIsError = bIsError;
	if (bIsError)
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KWONLINE ERROR: %s"), *Msg);
	}
	else
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: %s"), *Msg);
	}
}

void UKWOnlineSubsystem::PingServer()
{
	if (bIsPinging)
	{
		return;
	}

	bIsPinging = true;
	const double StartSec = FPlatformTime::Seconds();
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString Url = FString::Printf(TEXT("%s/api/health"), *ServerApiUrl);

	PingRequest = SendJsonHttpRequest(TEXT("GET"), Url, FString(), 5.0f,
		[WeakThis, StartSec](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->PingRequest.Reset();
			Self->bIsPinging = false;

			if (bSucceeded && Code >= 200 && Code < 300)
			{
				const int32 RttMs = FMath::Max(1, FMath::RoundToInt((FPlatformTime::Seconds() - StartSec) * 1000.0));
				bool bOk = true;
				bool bDedCapable = false;
				bool bWasm = false;
				FString RelayPath;
				FString PubHost;

				TSharedPtr<FJsonObject> Root;
				const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
				if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
				{
					bOk = ReadJsonBool(Root, TEXT("ok"), true);
					bDedCapable = ReadJsonBool(Root, TEXT("dedicatedCapable"), false);
					bWasm = ReadJsonBool(Root, TEXT("wasmReady"), false);
					RelayPath = ReadJsonString(Root, TEXT("wsRelayPath"));
					PubHost = ReadJsonString(Root, TEXT("publicHost"));
				}

				if (bOk)
				{
					Self->bServerReachable = true;
					Self->ServerPingMs = RttMs;
					Self->bServerDedicatedCapable = bDedCapable;
					Self->bServerWasmReady = bWasm;
					Self->ServerWsRelayPath = RelayPath;
					Self->ServerPublicHost = PubHost;
					Self->FetchAuthenticatedProfileIfNeeded();
					return;
				}
			}

			Self->bServerReachable = false;
			Self->ServerPingMs = -1;
			Self->bServerDedicatedCapable = false;
			Self->bServerWasmReady = false;
		});

	if (!PingRequest.IsValid())
	{
		bIsPinging = false;
		bServerReachable = false;
		ServerPingMs = -1;
	}
}

void UKWOnlineSubsystem::RefreshRooms()
{
	if (bIsRefreshingRooms)
	{
		return;
	}

	bIsRefreshingRooms = true;
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString Url = FString::Printf(TEXT("%s/api/rooms"), *ServerApiUrl);

	RoomsRequest = SendJsonHttpRequest(TEXT("GET"), Url, FString(), 6.0f,
		[WeakThis](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->RoomsRequest.Reset();
			Self->bIsRefreshingRooms = false;

			if (!bSucceeded || Code < 200 || Code >= 300)
			{
				if (Code == 0)
				{
					Self->Rooms.Reset();
					Self->bServerReachable = false;
					Self->ServerPingMs = -1;
				}
				return;
			}

			TSharedPtr<FJsonValue> ParsedVal;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
			if (!FJsonSerializer::Deserialize(Reader, ParsedVal) || !ParsedVal.IsValid())
			{
				return;
			}

			const TArray<TSharedPtr<FJsonValue>>* RoomsArr = nullptr;
			if (ParsedVal->Type == EJson::Object)
			{
				const TSharedPtr<FJsonObject> RootObj = ParsedVal->AsObject();
				if (RootObj.IsValid())
				{
					RootObj->TryGetArrayField(TEXT("rooms"), RoomsArr);
				}
			}
			else if (ParsedVal->Type == EJson::Array)
			{
				RoomsArr = &ParsedVal->AsArray();
			}

			if (!RoomsArr)
			{
				return;
			}

			TArray<FKWOnlineRoomInfo> ParsedRooms;
			ParsedRooms.Reserve(RoomsArr->Num());

			for (const TSharedPtr<FJsonValue>& Entry : *RoomsArr)
			{
				const TSharedPtr<FJsonObject> Obj = Entry.IsValid() ? Entry->AsObject() : nullptr;
				FKWOnlineRoomInfo Info;
				if (ParseRoomObjectFromJson(Obj, OnlineProtocolVersion, Info))
				{
					Info.WsRelayUrl = Self->ResolveWsRelayUrl(Info.WsRelayUrl);
					ParsedRooms.Add(MoveTemp(Info));
				}
			}

			Self->Rooms = MoveTemp(ParsedRooms);
			Self->bServerReachable = true;
		});

	if (!RoomsRequest.IsValid())
	{
		bIsRefreshingRooms = false;
	}
}

void UKWOnlineSubsystem::PollOnlineMenu(float DeltaSeconds)
{
	if (bIsConnecting)
	{
		return;
	}

	if (!bWebLobbyAutoJoinAttempted)
	{
		if (APlayerController* LocalPC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr)
		{
			if (TryAutoJoinFromWebLobby(LocalPC))
			{
				return;
			}
		}
	}

	if (!bHasDoneInitialMenuPoll)
	{
		bHasDoneInitialMenuPoll = true;
		MenuPollAccumulator = 0.f;
		PingServer();
		RefreshRooms();
		return;
	}

	MenuPollAccumulator += FMath::Max(0.f, DeltaSeconds);
	if (MenuPollAccumulator >= MenuPollIntervalSeconds)
	{
		MenuPollAccumulator = 0.f;
		PingServer();
		RefreshRooms();
		// Keeps the RECONNECT banner honest: appears when a match can be rejoined, goes away when it ends
		if (!bInMatchmakingQueue && !ActiveMatchRequest.IsValid())
		{
			QueryActiveMatchFromServer();
		}
	}
}

void UKWOnlineSubsystem::JoinMatchmakingQueue(UObject* WorldContext, FName ClassId, int32 TeamSize, int32 KillLimit, bool bFillBots, const FString& MapShortName)
{
	if (bIsConnecting || bIsCreatingRoom)
	{
		SetStatus(TEXT("Already creating or joining an online match..."));
		return;
	}

	if (bInMatchmakingQueue)
	{
		return;
	}

	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W && GetGameInstance())
	{
		W = GetGameInstance()->GetWorld();
	}
	if (!W)
	{
		SetStatus(TEXT("Cannot enter matchmaking — world context is invalid."), true);
		return;
	}

	const int32 ClampedTeamSize = FMath::Clamp(TeamSize, 1, 5);
	const int32 ClampedKillLimit = FMath::Max(1, KillLimit);
	const FString CleanMap = MapShortName.TrimStartAndEnd().IsEmpty() ? TEXT("L_Arena") : MapShortName.TrimStartAndEnd();

	PendingClassId = ClassId;
	if (PendingPreferredTeam == 2)
	{
		// Quick Play matchmaking always enters as a player, not a spectator
		PendingPreferredTeam = -1;
	}

	MatchmakingWorld = W;
	MatchmakingClassId = ClassId;
	MatchmakingTeamSize = ClampedTeamSize;
	MatchmakingKillLimit = ClampedKillLimit;
	bMatchmakingFillBots = bFillBots;
	MatchmakingMapName = CleanMap;

	bInMatchmakingQueue = true;
	bIsPollingMatchmaking = true;
	MatchmakingQueueCount = 1;
	MatchmakingTargetCount = FMath::Min(2, ClampedTeamSize * 2);
	MatchmakingElapsedSec = 0.f;
	MatchmakingQueueStartWallTime = FPlatformTime::Seconds();
	LastMatchmakingPollWallTime = MatchmakingQueueStartWallTime;
	MatchmakingConsecutiveFailures = 0;
	MatchmakingUnreachableSinceWallTime = 0.0;
	MatchmakingStatusText = TEXT("Entering matchmaking queue...");

	SetStatus(FString::Printf(TEXT("Searching for %dv%d match on %s..."), ClampedTeamSize, ClampedTeamSize, *CleanMap));

	if (!MatchmakingTickerHandle.IsValid())
	{
		MatchmakingTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UKWOnlineSubsystem::TickMatchmakingQueue),
			MatchmakingTickerStepSeconds);
	}

	RefreshProfileNameFromBrowser();
	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("playerId"), PersistentPlayerId);
	BodyObj->SetStringField(TEXT("playerName"), LocalPlayerName);
	BodyObj->SetStringField(TEXT("classId"), ClassId.ToString());
	BodyObj->SetNumberField(TEXT("teamSize"), ClampedTeamSize);
	BodyObj->SetNumberField(TEXT("killLimit"), ClampedKillLimit);
	BodyObj->SetBoolField(TEXT("fillBots"), bFillBots);
	BodyObj->SetStringField(TEXT("mapName"), CleanMap);
	BodyObj->SetNumberField(TEXT("protocolVersion"), OnlineProtocolVersion);
#if PLATFORM_WASM
	BodyObj->SetStringField(TEXT("platform"), TEXT("wasm"));
	// Browser builds can only reach Dedicated Server rooms through the WS-to-UDP relay
	BodyObj->SetBoolField(TEXT("requireDedicated"), true);
#elif PLATFORM_MAC
	BodyObj->SetStringField(TEXT("platform"), TEXT("mac"));
	BodyObj->SetBoolField(TEXT("requireDedicated"), false);
#else
	BodyObj->SetStringField(TEXT("platform"), TEXT("win64"));
	BodyObj->SetBoolField(TEXT("requireDedicated"), false);
#endif

	CancelHttpRequest(MatchmakingRequest);
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString Url = FString::Printf(TEXT("%s/api/matchmaking/join"), *ServerApiUrl);

	MatchmakingRequest = SendJsonHttpRequest(TEXT("POST"), Url, SerializeJsonObject(BodyObj), 10.0f,
		[WeakThis](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->MatchmakingRequest.Reset();
			Self->bIsPollingMatchmaking = false;

			if (!Self->bInMatchmakingQueue)
			{
				// User cancelled while /join was in flight — ensure server removes them from queue
				if (bSucceeded && Code >= 200 && Code < 300 && !IsEngineExitRequested())
				{
					TSharedRef<FJsonObject> LeaveObj = MakeShared<FJsonObject>();
					LeaveObj->SetStringField(TEXT("playerId"), Self->PersistentPlayerId);
					const FString LeaveUrl = FString::Printf(TEXT("%s/api/matchmaking/leave"), *Self->ServerApiUrl);
					Self->SendJsonHttpRequest(TEXT("POST"), LeaveUrl, SerializeJsonObject(LeaveObj), 4.0f, FKWHttpCallback());
				}
				return;
			}

			if (!bSucceeded || Code < 200 || Code >= 300)
			{
				Self->StopMatchmakingLocalState();
				// 409 in_match: still in a running match. Arm RECONNECT from the handoff instead of queueing.
				if (Code == 409)
				{
					TSharedPtr<FJsonObject> Busy;
					const TSharedRef<TJsonReader<>> BusyReader = TJsonReaderFactory<>::Create(Body);
					if (FJsonSerializer::Deserialize(BusyReader, Busy) && Busy.IsValid()
						&& ReadJsonString(Busy, TEXT("status")).Equals(TEXT("in_match"), ESearchCase::IgnoreCase)
						&& Self->ApplyReconnectHandoff(Busy))
					{
						Self->SetStatus(TEXT("You are still in a match - click RECONNECT to rejoin your hero, or X to leave it."), true);
						return;
					}
				}
				const FString ServerErr = ExtractJsonErrorMessage(Body);
				if (Code == 0 || ServerErr.IsEmpty())
				{
					Self->bServerReachable = false;
					Self->ServerPingMs = -1;
					Self->SetStatus(FString::Printf(
						TEXT("Matchmaking server unreachable (%s) — check Server URL"),
						*Self->ServerApiUrl), true);
				}
				else
				{
					Self->SetStatus(FString::Printf(TEXT("Matchmaking error (%d): %s"), Code, *ServerErr), true);
				}
				return;
			}

			Self->MatchmakingConsecutiveFailures = 0;
			Self->bServerReachable = true;
			// Make the next ticker call (within MatchmakingTickerStepSeconds) poll /status right away
			Self->LastMatchmakingPollWallTime = 0.0;
			Self->HandleMatchmakingResponse(Body, true);
		});

	if (!MatchmakingRequest.IsValid())
	{
		StopMatchmakingLocalState();
		SetStatus(FString::Printf(TEXT("Failed to send matchmaking request to %s."), *ServerApiUrl), true);
	}
}

void UKWOnlineSubsystem::CancelMatchmakingQueue()
{
	CancelMatchmakingQueueInternal(true);
}

void UKWOnlineSubsystem::CancelMatchmakingQueueInternal(bool bSetCancelledStatus)
{
	const bool bWasQueued = bInMatchmakingQueue;
	StopMatchmakingLocalState();

	if (bWasQueued && !IsEngineExitRequested())
	{
		TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
		BodyObj->SetStringField(TEXT("playerId"), PersistentPlayerId);
		const FString Url = FString::Printf(TEXT("%s/api/matchmaking/leave"), *ServerApiUrl);
		SendJsonHttpRequest(TEXT("POST"), Url, SerializeJsonObject(BodyObj), 4.0f, FKWHttpCallback());

		if (bSetCancelledStatus)
		{
			SetStatus(TEXT("Matchmaking cancelled."));
		}
	}
}

void UKWOnlineSubsystem::StopMatchmakingLocalState()
{
	bInMatchmakingQueue = false;
	bIsPollingMatchmaking = false;
	MatchmakingQueueCount = 0;
	MatchmakingElapsedSec = 0.f;
	LastMatchmakingPollWallTime = 0.0;
	MatchmakingConsecutiveFailures = 0;
	MatchmakingUnreachableSinceWallTime = 0.0;
	MatchmakingStatusText.Reset();
	MatchmakingWorld.Reset();

	if (MatchmakingTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(MatchmakingTickerHandle);
		MatchmakingTickerHandle.Reset();
	}

	CancelHttpRequest(MatchmakingRequest);
}

bool UKWOnlineSubsystem::TickMatchmakingQueue(float DeltaTime)
{
	if (!bInMatchmakingQueue || bIsConnecting)
	{
		MatchmakingTickerHandle.Reset();
		return false;
	}

	const double NowWall = FPlatformTime::Seconds();
	const float LocalElapsed = static_cast<float>(FMath::Max(0.0, NowWall - MatchmakingQueueStartWallTime));
	if (LocalElapsed > MatchmakingElapsedSec)
	{
		MatchmakingElapsedSec = LocalElapsed;
	}

	// DeltaTime here is the frame delta, not the time since this ticker last fired, so pace polls by wall clock
	if (!bIsPollingMatchmaking && (NowWall - LastMatchmakingPollWallTime) >= static_cast<double>(MatchmakingPollIntervalSeconds))
	{
		LastMatchmakingPollWallTime = NowWall;
		PollMatchmakingStatus();
	}

	return bInMatchmakingQueue;
}

void UKWOnlineSubsystem::PollMatchmakingStatus()
{
	if (!bInMatchmakingQueue || bIsPollingMatchmaking || bIsConnecting)
	{
		return;
	}

	bIsPollingMatchmaking = true;
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString SafeId = SanitizeUrlOptionValue(PersistentPlayerId);
	const FString Url = FString::Printf(TEXT("%s/api/matchmaking/status?playerId=%s"), *ServerApiUrl, *SafeId);

	MatchmakingRequest = SendJsonHttpRequest(TEXT("GET"), Url, FString(), 6.0f,
		[WeakThis](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->MatchmakingRequest.Reset();
			Self->bIsPollingMatchmaking = false;

			if (!Self->bInMatchmakingQueue)
			{
				return;
			}

			if (!bSucceeded || Code < 200 || Code >= 300)
			{
				// A non-2xx reply that still carries status 'unavailable' is a final server verdict, not a network blip
				if (bSucceeded && Code >= 400 && !Body.IsEmpty())
				{
					TSharedPtr<FJsonObject> ErrRoot;
					const TSharedRef<TJsonReader<>> ErrReader = TJsonReaderFactory<>::Create(Body);
					if (FJsonSerializer::Deserialize(ErrReader, ErrRoot) && ErrRoot.IsValid() &&
						ReadJsonString(ErrRoot, TEXT("status")).Equals(TEXT("unavailable"), ESearchCase::IgnoreCase))
					{
						Self->MatchmakingConsecutiveFailures = 0;
						Self->bServerReachable = true;
						Self->HandleMatchmakingResponse(Body, false);
						return;
					}
				}

				Self->MatchmakingConsecutiveFailures++;
				if (Self->MatchmakingConsecutiveFailures >= 4)
				{
					Self->StopMatchmakingLocalState();
					Self->bServerReachable = false;
					Self->ServerPingMs = -1;
					Self->SetStatus(FString::Printf(
						TEXT("Lost connection to matchmaking server (%s)."),
						*Self->ServerApiUrl), true);
				}
				return;
			}

			Self->MatchmakingConsecutiveFailures = 0;
			Self->bServerReachable = true;
			Self->HandleMatchmakingResponse(Body, false);
		});

	if (!MatchmakingRequest.IsValid())
	{
		bIsPollingMatchmaking = false;
	}
}

void UKWOnlineSubsystem::HandleMatchmakingResponse(const FString& ResponseBody, bool bFromJoin)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (bFromJoin)
		{
			StopMatchmakingLocalState();
			SetStatus(FString::Printf(
				TEXT("Invalid matchmaking response from %s."),
				*ServerApiUrl), true);
		}
		return;
	}

	const FString QueueStatus = ReadJsonString(Root, TEXT("status"), TEXT("queued")).ToLower();

	// ok:false (e.g. status 'unavailable' when the server cannot host this queue) ends the queue with the server's text
	if (!ReadJsonBool(Root, TEXT("ok"), true) || QueueStatus == TEXT("unavailable"))
	{
		FString Err = ReadJsonString(Root, TEXT("error")).TrimStartAndEnd();
		if (Err.IsEmpty())
		{
			Err = TEXT("Matchmaking request declined");
		}
		StopMatchmakingLocalState();
		SetStatus(Err, true);
		return;
	}

	MatchmakingQueueCount = FMath::Max(0, ReadJsonInt(Root, TEXT("queueCount"), MatchmakingQueueCount));
	MatchmakingTargetCount = FMath::Max(1, ReadJsonInt(Root, TEXT("targetPlayers"), MatchmakingTargetCount));
	const float ServerElapsed = ReadJsonFloat(Root, TEXT("elapsedSec"), -1.f);
	if (ServerElapsed > MatchmakingElapsedSec)
	{
		MatchmakingElapsedSec = ServerElapsed;
	}
	const FString ServerMsg = ReadJsonString(Root, TEXT("message"));
	if (!ServerMsg.IsEmpty())
	{
		MatchmakingStatusText = ServerMsg;
	}

	if (QueueStatus == TEXT("matched"))
	{
		const TSharedPtr<FJsonObject>* RoomObjPtr = nullptr;
		FKWOnlineRoomInfo MatchedRoom;
		const bool bHasRoom = Root->TryGetObjectField(TEXT("room"), RoomObjPtr) &&
			RoomObjPtr &&
			ParseRoomObjectFromJson(*RoomObjPtr, OnlineProtocolVersion, MatchedRoom);

		bool bRoomReachable = bHasRoom && !MatchedRoom.ConnectEndpoint.IsEmpty() && MatchedRoom.IsCompatibleBuild();
		if (bRoomReachable)
		{
			MatchedRoom.WsRelayUrl = ResolveWsRelayUrl(MatchedRoom.WsRelayUrl);
		}
#if PLATFORM_WASM
		// Browser builds can only reach Dedicated Server rooms through the WS-to-UDP relay
		bRoomReachable = bRoomReachable && MatchedRoom.bIsDedicated && !MatchedRoom.WsRelayUrl.IsEmpty();
#endif

		if (!bRoomReachable)
		{
			UE_LOG(LogKachiWars, Log, TEXT("KWONLINE: Ignoring matched room '%s' (hasRoom=%d endpoint='%s' protocol=%d dedicated=%d relay=%d) - still searching"),
				*MatchedRoom.RoomName, bHasRoom ? 1 : 0, *MatchedRoom.ConnectEndpoint, MatchedRoom.ProtocolVersion,
				MatchedRoom.bIsDedicated ? 1 : 0, MatchedRoom.WsRelayUrl.IsEmpty() ? 0 : 1);
			// The server has already moved this player out of its queue and returns the same record on every
			// /status poll, so waiting would never succeed: after a grace period leave the queue and report it.
			constexpr double UnreachableGiveUpSeconds = 12.0;
			const double NowWall = FPlatformTime::Seconds();
			if (MatchmakingUnreachableSinceWallTime <= 0.0)
			{
				MatchmakingUnreachableSinceWallTime = NowWall;
			}
			else if (NowWall - MatchmakingUnreachableSinceWallTime >= UnreachableGiveUpSeconds)
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWONLINE: Matched room '%s' stayed unreachable for %.0fs - leaving matchmaking"),
					*MatchedRoom.RoomName, NowWall - MatchmakingUnreachableSinceWallTime);
				// Sends /api/matchmaking/leave (clears the server's matched record) and stops the local queue
				CancelMatchmakingQueueInternal(false);
				SetStatus(TEXT("Matched room is not reachable from this client. Click FIND MATCH to try again."), true);
				return;
			}
			MatchmakingStatusText = TEXT("Matched room is not reachable from this client - still searching...");
			return;
		}

		// Same handoff fields as the champ-select path: matchToken (KWToken), heroId (sent as KWHero) and team
		const FString MatchId = ReadJsonString(Root, TEXT("matchId")).TrimStartAndEnd();
		const FString MatchToken = ReadJsonString(Root, TEXT("matchToken")).TrimStartAndEnd();
		const FString RawHeroId = ReadJsonString(Root, TEXT("heroId")).TrimStartAndEnd();
		const FName MatchedClassId = RawHeroId.IsEmpty() ? PendingClassId : ResolveOnlineHeroClassId(RawHeroId);
		// team: 0 = Red, 1 = Blue, null/missing for non-dedicated rooms (keep the local preference)
		int32 MatchedTeam = ParseSessionTeamValue(Root, PendingPreferredTeam);
		if (MatchedTeam != 0 && MatchedTeam != 1)
		{
			MatchedTeam = PendingPreferredTeam;
		}

		UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Matchmaking matched matchId=%s room=%s hero=%s(%s) team=%d token=%d"),
			*MatchId, *MatchedRoom.RoomName, *RawHeroId, *MatchedClassId.ToString(), MatchedTeam, MatchToken.IsEmpty() ? 0 : 1);

		UWorld* TargetWorld = MatchmakingWorld.Get();
		if (!TargetWorld && GetGameInstance())
		{
			TargetWorld = GetGameInstance()->GetWorld();
		}

		StopMatchmakingLocalState();

		const FString FoundMsg = FString::Printf(TEXT("Match found! Connecting to %s..."), *MatchedRoom.RoomName);
		MatchmakingStatusText = FoundMsg;
		SetStatus(FoundMsg);

		APlayerController* PC = TargetWorld ? TargetWorld->GetFirstPlayerController() : nullptr;
		if (!PC && GetGameInstance())
		{
			PC = GetGameInstance()->GetFirstLocalPlayerController();
		}
		if (PC)
		{
			JoinOnlineMatch(PC, MatchedRoom.ConnectEndpoint, MatchedClassId, MatchedTeam, MatchedRoom.RoomName, MatchedRoom.WsRelayUrl, MatchToken, RawHeroId, MatchId);
		}
		else
		{
			SetStatus(TEXT("Match found, but no local PlayerController found to connect."), true);
		}
		return;
	}

	// Any non-'matched' reply ends a run of unreachable matches
	MatchmakingUnreachableSinceWallTime = 0.0;

	if (QueueStatus == TEXT("idle") && !bFromJoin)
	{
		StopMatchmakingLocalState();
		SetStatus(TEXT("Matchmaking queue ended — click FIND MATCH to queue again."));
		return;
	}

	if (MatchmakingStatusText.IsEmpty())
	{
		MatchmakingStatusText = FString::Printf(TEXT("Searching for players (%d/%d)..."), MatchmakingQueueCount, MatchmakingTargetCount);
	}
}

void UKWOnlineSubsystem::HostOnlineMatch(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize, int32 PreferredTeam, bool bFillBots, const FString& MapShortName, const FString& RoomPassword)
{
	if (bIsConnecting || bIsCreatingRoom)
	{
		SetStatus(TEXT("Already creating or joining an online match..."));
		return;
	}

	const FString CleanPw = RoomPassword.TrimStartAndEnd();
	if (!IsValidRoomPassword(CleanPw))
	{
		SetStatus(TEXT("Password must be 4-24 characters."), true);
		return;
	}
	const bool bWantsPassword = !CleanPw.IsEmpty();

	if (bInMatchmakingQueue)
	{
		CancelMatchmakingQueueInternal(false);
	}

	const FString CleanMap = NormalizeOnlineMapShortName(MapShortName);

	// A password-locked lobby is never turned into a claim of an existing public Dedicated Server room,
	// and we only claim an open dedicated room when its map matches the requested arena map.
	auto TryClaimOpenDedicatedRoom = [&]() -> bool
	{
		if (bWantsPassword)
		{
			return false;
		}
		const FKWOnlineRoomInfo* BestRoom = nullptr;
		for (const FKWOnlineRoomInfo& Rm : Rooms)
		{
			if (!Rm.bIsDedicated || !Rm.IsCompatibleBuild() || Rm.ConnectEndpoint.IsEmpty() || Rm.bHasPassword)
			{
				continue;
			}
			if (!Rm.Phase.Equals(TEXT("LOBBY"), ESearchCase::IgnoreCase) || Rm.PlayerCount >= Rm.MaxPlayers)
			{
				continue;
			}
			if (!NormalizeOnlineMapShortName(Rm.MapName).Equals(CleanMap, ESearchCase::IgnoreCase))
			{
				continue;
			}
#if PLATFORM_WASM
			if (IsPrivateLanIPv4Host(Rm.ConnectEndpoint) && ResolveWsRelayUrl(Rm.WsRelayUrl).IsEmpty())
			{
				continue;
			}
#endif
			if (!BestRoom || (Rm.PlayerCount == 0 && BestRoom->PlayerCount > 0))
			{
				BestRoom = &Rm;
			}
		}
		if (!BestRoom)
		{
			return false;
		}
		UWorld* ClaimWorld = WorldContext ? WorldContext->GetWorld() : nullptr;
		APlayerController* ClaimPC = ClaimWorld ? ClaimWorld->GetFirstPlayerController() : nullptr;
		if (!ClaimPC && GetGameInstance())
		{
			ClaimPC = GetGameInstance()->GetFirstLocalPlayerController();
		}
		if (!ClaimPC)
		{
			return false;
		}
		const FString ClaimName = !BestRoom->RoomName.IsEmpty() ? BestRoom->RoomName : BestRoom->RoomId;
		SetStatus(FString::Printf(TEXT("Claiming open Dedicated Server (%s)..."), *ClaimName));
		return JoinOnlineMatch(ClaimPC, BestRoom->ConnectEndpoint, ClassId, PreferredTeam, ClaimName, ResolveWsRelayUrl(BestRoom->WsRelayUrl));
	};

	if (!bServerDedicatedCapable)
	{
		if (TryClaimOpenDedicatedRoom())
		{
			return;
		}
#if PLATFORM_WASM
		if (bServerReachable)
		{
			SetStatus(TEXT("No Dedicated Server online for this map yet — join a room or switch to LOCAL SOLO."), true);
			return;
		}
#endif
	}

	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W)
	{
		SetStatus(TEXT("Cannot host online match — world context is invalid."), true);
		return;
	}

	RefreshProfileNameFromBrowser();
	const int32 ClampedTeamSize = FMath::Clamp(TeamSize, 1, 5);
	const int32 ClampedKillLimit = FMath::Max(1, KillLimit);
	const FString DefaultRoomName = LocalPlayerName;

	PendingClassId = ClassId;
	PendingPreferredTeam = PreferredTeam;
	bIsCreatingRoom = true;
	bIsConnecting = true;
	// Kept for the listen-host register / heartbeat bodies and the host's PreLogin check; cleared when hosting stops
	HostedRoomPassword = CleanPw;

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("roomName"), DefaultRoomName);
	BodyObj->SetStringField(TEXT("hostName"), LocalPlayerName);
	BodyObj->SetStringField(TEXT("mapName"), CleanMap);
	BodyObj->SetNumberField(TEXT("teamSize"), ClampedTeamSize);
	BodyObj->SetNumberField(TEXT("killLimit"), ClampedKillLimit);
	BodyObj->SetBoolField(TEXT("fillBots"), bFillBots);
	BodyObj->SetStringField(TEXT("classId"), ClassId.ToString());
	BodyObj->SetStringField(TEXT("playerId"), PersistentPlayerId);
	BodyObj->SetNumberField(TEXT("protocolVersion"), OnlineProtocolVersion);
	if (bWantsPassword)
	{
		BodyObj->SetStringField(TEXT("password"), CleanPw);
	}

	SetStatus(FString::Printf(TEXT("Requesting Online Room from %s..."), *ServerApiUrl));

	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	TWeakObjectPtr<UWorld> WeakWorld(W);
	TWeakObjectPtr<APlayerController> WeakPC(W->GetFirstPlayerController());
	const FString Url = FString::Printf(TEXT("%s/api/rooms"), *ServerApiUrl);

	HostRequest = SendJsonHttpRequest(TEXT("POST"), Url, SerializeJsonObject(BodyObj), 12.0f,
		[WeakThis, WeakWorld, WeakPC, ClassId, ClampedKillLimit, ClampedTeamSize, PreferredTeam, bFillBots, CleanMap, DefaultRoomName, CleanPw, bWantsPassword]
		(bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->HostRequest.Reset();
			Self->bIsCreatingRoom = false;

			if (!bSucceeded || Code < 200 || Code >= 300)
			{
				Self->bIsConnecting = false;
				Self->HostedRoomPassword.Reset();
				const FString ServerErr = ExtractJsonErrorMessage(Body);
				if (Code == 0 || ServerErr.IsEmpty())
				{
					Self->bServerReachable = false;
					Self->ServerPingMs = -1;
					Self->SetStatus(FString::Printf(
						TEXT("Online Server unreachable (%s) — check the Server URL or start Tools/OnlineServer/server.mjs"),
						*Self->ServerApiUrl), true);
				}
				else
				{
					Self->SetStatus(FString::Printf(TEXT("Online Server error (%d): %s"), Code, *ServerErr), true);
				}
				return;
			}

			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
			if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
			{
				Self->bIsConnecting = false;
				Self->HostedRoomPassword.Reset();
				Self->SetStatus(FString::Printf(
					TEXT("Invalid response from %s — verify Server URL points to Tools/OnlineServer/server.mjs"),
					*Self->ServerApiUrl), true);
				return;
			}

			if (!ReadJsonBool(Root, TEXT("ok"), true))
			{
				Self->bIsConnecting = false;
				Self->HostedRoomPassword.Reset();
				const FString Err = ReadJsonString(Root, TEXT("error"), TEXT("Server declined room creation"));
				Self->SetStatus(Err, true);
				return;
			}

			const TSharedPtr<FJsonObject>* NestedRoomPtr = nullptr;
			const TSharedPtr<FJsonObject> NestedRoom =
				(Root->TryGetObjectField(TEXT("room"), NestedRoomPtr) && NestedRoomPtr) ? *NestedRoomPtr : nullptr;

			const FString Mode = ReadJsonString(Root, TEXT("mode"), TEXT("listen")).ToLower();
			FString RoomId = ReadJsonString(Root, TEXT("roomId"), ReadJsonString(NestedRoom, TEXT("roomId")));
			if (RoomId.IsEmpty())
			{
				RoomId = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower).Left(12);
			}
			const FString RoomName = ReadJsonString(Root, TEXT("roomName"), ReadJsonString(NestedRoom, TEXT("roomName"), DefaultRoomName));
			const FString ConnectEndpoint = ReadJsonString(Root, TEXT("connectEndpoint"), ReadJsonString(NestedRoom, TEXT("connectEndpoint")));
			const FString RawRelay = ReadJsonString(Root, TEXT("wsRelayUrl"), ReadJsonString(NestedRoom, TEXT("wsRelayUrl")));
			const FString WsRelayUrl = Self->ResolveWsRelayUrl(RawRelay);

			if (Mode == TEXT("dedicated") && !ConnectEndpoint.IsEmpty())
			{
				Self->bIsConnecting = false;
				Self->bServerDedicatedCapable = true;
				APlayerController* PC = WeakPC.Get();
				if (!PC && WeakWorld.IsValid())
				{
					PC = WeakWorld->GetFirstPlayerController();
				}
				// Not hosting a listen room: the host joins the spawned Dedicated Server like any other player
				Self->HostedRoomPassword.Reset();
				if (!PC)
				{
					Self->SetStatus(TEXT("Dedicated room ready, but no local PlayerController found to join."), true);
					return;
				}
				if (bWantsPassword)
				{
					// The server echoes the room pass (roomPass) when it locked the spawned Dedicated Server; fall back to ours
					const FString EchoedPass = ReadJsonString(Root, TEXT("roomPass")).TrimStartAndEnd();
					Self->PendingRoomPass = !EchoedPass.IsEmpty() ? EchoedPass : CleanPw;
				}
				Self->JoinOnlineMatch(PC, ConnectEndpoint, ClassId, PreferredTeam, RoomName, WsRelayUrl);
				return;
			}

			// Registry / Listen Server fallback mode
			// First, if a standalone dedicated server self-registered into Rooms while orchestrator mode is 'none', claim it seamlessly on BOTH desktop and Wasm
			Self->bServerDedicatedCapable = false;
			// (never for a password-locked lobby, and never into another player's locked room)
			const FKWOnlineRoomInfo* OpenDed = nullptr;
			for (const FKWOnlineRoomInfo& Rm : Self->Rooms)
			{
				if (bWantsPassword)
				{
					break;
				}
				if (Rm.bIsDedicated && Rm.IsCompatibleBuild() && !Rm.ConnectEndpoint.IsEmpty() && !Rm.bHasPassword
					&& Rm.Phase.Equals(TEXT("LOBBY"), ESearchCase::IgnoreCase) && Rm.PlayerCount < Rm.MaxPlayers
					&& NormalizeOnlineMapShortName(Rm.MapName).Equals(CleanMap, ESearchCase::IgnoreCase))
				{
#if PLATFORM_WASM
					if (IsPrivateLanIPv4Host(Rm.ConnectEndpoint) && Self->ResolveWsRelayUrl(Rm.WsRelayUrl).IsEmpty())
					{
						continue;
					}
#endif
					if (!OpenDed || (Rm.PlayerCount == 0 && OpenDed->PlayerCount > 0))
					{
						OpenDed = &Rm;
					}
				}
			}
			if (OpenDed)
			{
				APlayerController* ClaimPC = WeakPC.Get();
				if (!ClaimPC && WeakWorld.IsValid()) { ClaimPC = WeakWorld->GetFirstPlayerController(); }
				if (!ClaimPC && Self->GetGameInstance()) { ClaimPC = Self->GetGameInstance()->GetFirstLocalPlayerController(); }
				if (ClaimPC)
				{
					Self->bIsConnecting = false;
					Self->HostedRoomPassword.Reset();
					if (!RoomId.IsEmpty())
					{
						Self->SendRoomDelete(RoomId);
					}
					const FString ClaimName = !OpenDed->RoomName.IsEmpty() ? OpenDed->RoomName : OpenDed->RoomId;
					Self->SetStatus(FString::Printf(TEXT("Claiming open Dedicated Server (%s)..."), *ClaimName));
					Self->JoinOnlineMatch(ClaimPC, OpenDed->ConnectEndpoint, ClassId, PreferredTeam, ClaimName, Self->ResolveWsRelayUrl(OpenDed->WsRelayUrl));
					return;
				}
			}
#if PLATFORM_WASM
			Self->bIsConnecting = false;
			Self->HostedRoomPassword.Reset();
			if (!RoomId.IsEmpty())
			{
				Self->SendRoomDelete(RoomId);
			}
			Self->SetStatus(TEXT("No Dedicated Server online yet — join a room or switch to LOCAL SOLO."), true);
#else
			UWorld* World = WeakWorld.Get();
			if (!World)
			{
				Self->bIsConnecting = false;
				Self->HostedRoomPassword.Reset();
				return;
			}

			FString HostEndpoint = ConnectEndpoint;
			if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(World))
			{
				Lan->StopDiscovery();
				Lan->StopHostBeacon();
				if (HostEndpoint.IsEmpty())
				{
					HostEndpoint = FString::Printf(TEXT("%s:%d"), *Lan->GetLocalIPv4(), UKWLanSubsystem::GamePort);
				}
			}
			if (HostEndpoint.IsEmpty())
			{
				HostEndpoint = FString::Printf(TEXT("127.0.0.1:%d"), UKWLanSubsystem::GamePort);
			}

			Self->bOnlineSessionActive = true;
			Self->bHostingListenRoom = true;
			Self->bHasActiveReconnectSession = false;
			Self->bReturnToOnlineTab = false;

			Self->StartRoomHeartbeat(RoomId, RoomName, HostEndpoint, CleanMap, ClampedTeamSize, ClampedKillLimit, bFillBots, false, TEXT("LOBBY"));

			UGameplayStatics::SetGamePaused(World, false);

			const int32 HostTeamPref = (PreferredTeam == 2) ? -1 : PreferredTeam;
			const FString TeamStr = HostTeamPref == 0 ? TEXT("red") : (HostTeamPref == 1 ? TEXT("blue") : TEXT("auto"));
			const FString SafeName = SanitizeUrlOptionValue(Self->LocalPlayerName);
			const FString SafeRoomName = SanitizeUrlOptionValue(RoomName);
			const FString SafePlayerId = SanitizeUrlOptionValue(Self->PersistentPlayerId);
			const FString SafeRoomId = SanitizeUrlOptionValue(RoomId);
			const FString MapPath = ResolveArenaMapPath(CleanMap);
			const FString MapTag = CleanMap.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase)
				? TEXT("Tropical")
				: (CleanMap.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase)
					? TEXT("3Lane")
					: (CleanMap.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase) ? TEXT("Skybridge") : TEXT("Classic")));

			const FString Opts = FString::Printf(
				TEXT("listen?KWNoMenu=1?KWLan=1?KWOnline=1?KWLobby=1?KWRoomId=%s?KWRoomName=%s?KWMap=%s?KWPlayerId=%s?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWFillBots=%d?KWTeam=%s?KWName=%s"),
				*SafeRoomId,
				*SafeRoomName,
				*MapTag,
				*SafePlayerId,
				*ClassId.ToString(),
				ClampedKillLimit,
				ClampedTeamSize,
				bFillBots ? 1 : 0,
				*TeamStr,
				*SafeName);

			if (IsPrivateLanIPv4Host(HostEndpoint))
			{
				Self->SetStatus(FString::Printf(
					TEXT("Hosted PC LAN Lobby (%s) — same-Wi-Fi PCs can join; browser cross-play needs a Dedicated Server."),
					*HostEndpoint));
			}
			else
			{
				Self->SetStatus(FString::Printf(TEXT("Hosting Online Lobby %s (%s)..."), *RoomName, *HostEndpoint));
			}
			UGameplayStatics::OpenLevel(World, FName(*MapPath), true, Opts);
#endif
		});

	if (!HostRequest.IsValid())
	{
		bIsCreatingRoom = false;
		bIsConnecting = false;
		HostedRoomPassword.Reset();
		SetStatus(FString::Printf(TEXT("Failed to send online room request to %s."), *ServerApiUrl), true);
	}
}

bool UKWOnlineSubsystem::JoinOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, FName ClassId, int32 PreferredTeam, const FString& RoomName, const FString& WsRelayUrl, const FString& MatchToken, const FString& RawHeroId, const FString& InMatchId)
{
	// The room pass belongs to this one join attempt only: consume it up front so it never leaks into a later travel
	const FString CleanRoomPass = PendingRoomPass.TrimStartAndEnd();
	PendingRoomPass.Reset();

	if (!PC)
	{
		return false;
	}

	if (bInMatchmakingQueue)
	{
		CancelMatchmakingQueueInternal(false);
	}

	FString Target = EndpointOrRoomId.TrimStartAndEnd();
	FString ResolvedRoomName = RoomName.TrimStartAndEnd();
	FString ResolvedRelay = ResolveWsRelayUrl(WsRelayUrl);
	const FString CleanMatchToken = MatchToken.TrimStartAndEnd();
	const FString CleanRawHeroId = RawHeroId.TrimStartAndEnd();

	// Look up cached rooms by RoomId first, then by ConnectEndpoint (e.g. clicking a room card in HUD)
	const FKWOnlineRoomInfo* MatchedRoom = nullptr;
	for (const FKWOnlineRoomInfo& Room : Rooms)
	{
		if (!Room.RoomId.IsEmpty() && Room.RoomId.Equals(Target, ESearchCase::IgnoreCase))
		{
			MatchedRoom = &Room;
			break;
		}
	}
	if (!MatchedRoom)
	{
		for (const FKWOnlineRoomInfo& Room : Rooms)
		{
			if (!Room.ConnectEndpoint.IsEmpty() && Room.ConnectEndpoint.TrimStartAndEnd().Equals(Target, ESearchCase::IgnoreCase))
			{
				MatchedRoom = &Room;
				if (!ResolvedRoomName.IsEmpty() && Room.RoomName.Equals(ResolvedRoomName, ESearchCase::IgnoreCase))
				{
					break;
				}
			}
		}
	}
	// Dedicated rooms only accept signed join tokens: get one first, the answer comes back here with it.
	if (CleanMatchToken.IsEmpty() && !bJoinTokenAnswered && MatchedRoom && MatchedRoom->bIsDedicated
		&& !MatchedRoom->bHasPassword && !MatchedRoom->RoomId.IsEmpty())
	{
		const FString TokenRoomId = MatchedRoom->RoomId;
		const FString TokenRoomName = ResolvedRoomName.IsEmpty() ? MatchedRoom->RoomName : ResolvedRoomName;
		SetStatus(FString::Printf(TEXT("Joining %s..."), *TokenRoomName));
		JoinRoomWithToken(PC, TokenRoomId, TokenRoomName, ClassId, PreferredTeam, CleanRoomPass, true);
		return true;
	}
	if (MatchedRoom)
	{
		if (!MatchedRoom->ConnectEndpoint.IsEmpty())
		{
			Target = MatchedRoom->ConnectEndpoint.TrimStartAndEnd();
		}
		if (ResolvedRoomName.IsEmpty())
		{
			ResolvedRoomName = MatchedRoom->RoomName;
		}
		if (ResolvedRelay.IsEmpty())
		{
			ResolvedRelay = ResolveWsRelayUrl(MatchedRoom->WsRelayUrl);
		}
	}

	Target.RemoveFromStart(TEXT("http://"), ESearchCase::IgnoreCase);
	Target.RemoveFromStart(TEXT("https://"), ESearchCase::IgnoreCase);
	Target.ReplaceInline(TEXT(" "), TEXT(""));
	while (Target.EndsWith(TEXT("/")))
	{
		Target.LeftChopInline(1);
	}
	if (Target.Equals(TEXT("localhost"), ESearchCase::IgnoreCase))
	{
		Target = TEXT("127.0.0.1");
	}
	else if (Target.StartsWith(TEXT("localhost:"), ESearchCase::IgnoreCase))
	{
		Target = TEXT("127.0.0.1") + Target.RightChop(9);
	}

	if (Target.IsEmpty())
	{
		SetStatus(TEXT("Online room has no valid connect endpoint."), true);
		return false;
	}

	if (!Target.Contains(TEXT(":")))
	{
		Target = FString::Printf(TEXT("%s:%d"), *Target, UKWLanSubsystem::GamePort);
	}

	if (!MatchedRoom)
	{
		for (const FKWOnlineRoomInfo& Room : Rooms)
		{
			if (!Room.ConnectEndpoint.IsEmpty() && Room.ConnectEndpoint.TrimStartAndEnd().Equals(Target, ESearchCase::IgnoreCase))
			{
				MatchedRoom = &Room;
				if (ResolvedRoomName.IsEmpty())
				{
					ResolvedRoomName = Room.RoomName;
				}
				if (ResolvedRelay.IsEmpty())
				{
					ResolvedRelay = ResolveWsRelayUrl(Room.WsRelayUrl);
				}
				break;
			}
		}
	}

	// Preserve the server-advertised room endpoint before Wasm IPv4 travel mapping so reconnect matching keeps it intact.
	const FString CanonicalEndpoint = Target;

#if PLATFORM_WASM
	const bool bMatchedNonDedicated = (MatchedRoom != nullptr && !MatchedRoom->bIsDedicated);
	FString TargetHostPart;
	FString TargetPortPart;
	const bool bHasHostPort = Target.Split(TEXT(":"), &TargetHostPart, &TargetPortPart);
	const bool bIsPrivateLanTarget = bHasHostPort && IsPrivateLanIPv4Host(TargetHostPart);

	// Browser Wasm clients cannot dial a player's home-Wi-Fi P2P Listen Server directly over UDP,
	// nor can the public WS-to-UDP relay reach a private LAN IPv4 without a dedicated relay path.
	if (bMatchedNonDedicated || (bIsPrivateLanTarget && ResolvedRelay.IsEmpty()))
	{
		bIsConnecting = false;
		SetStatus(FString::Printf(
			TEXT("Cannot join PC LAN host (%s) from browser — requires a live Dedicated Server room."),
			*Target), true);
		return false;
	}

	// UE 5.9 SocketSubsystemWasm::GetAddressInfo only parses numeric IPv4 ("A.B.C.D") or "localhost",
	// and sends datagrams via -WebRelay (/udp?to=ip:port). Prefer the server-computed numeric IPv4
	// relay target when present (hairpin-NAT safe + guaranteed allowlisted on the relay), and map
	// any DNS / Docker container hostname (e.g. kachiwars-dedi-1:7777 or game.pcworth.com:7777) to a
	// numeric IPv4 travel placeholder while WasmSockets_SetActiveRelayUrl preserves the real ?to= target.
	{
		const FString OriginalTarget = Target;
		FString RelayIpEndpoint;
		if (TryExtractRelayTargetEndpoint(ResolvedRelay, RelayIpEndpoint))
		{
			Target = RelayIpEndpoint;
			if (!Target.Equals(OriginalTarget, ESearchCase::IgnoreCase))
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWONLINE (Wasm): Using relay target %s for room endpoint %s"),
					*Target, *OriginalTarget);
			}
		}
		else if (bHasHostPort && !IsNumericIPv4Host(TargetHostPart))
		{
			const int32 ParsedPort = TargetPortPart.IsNumeric() ? FCString::Atoi(*TargetPortPart) : UKWLanSubsystem::GamePort;
			Target = FString::Printf(TEXT("127.0.0.1:%d"), FMath::Clamp(ParsedPort, 1, 65535));
			UE_LOG(LogKachiWars, Display, TEXT("KWONLINE (Wasm): Mapped non-IPv4 endpoint %s -> %s for UE travel (WS relay preserves ?to= target)"),
				*OriginalTarget, *Target);
		}
	}

	// Switch the browser's active WS-to-UDP relay base + ?to= target dynamically before ClientTravel opens a new datagram socket.
	{
		FString EffectiveRelay = ResolvedRelay;
		if (EffectiveRelay.IsEmpty() && !ServerWsRelayPath.IsEmpty())
		{
			EffectiveRelay = ResolveWsRelayUrl(ServerWsRelayPath);
		}
		if (EffectiveRelay.IsEmpty())
		{
			EffectiveRelay = ServerApiUrl;
		}
		// Rescue case: if an older Web Lobby handed off a Docker container endpoint (e.g. "kachiwars-dedi-1:7777")
		// without wsRelayUrl, preserve that container target in ?to= so the relay does not hit 127.0.0.1:7777.
		if (!EffectiveRelay.Contains(TEXT("?")) && bHasHostPort && !IsNumericIPv4Host(TargetHostPart) && !TargetHostPart.Contains(TEXT(".")))
		{
			const int32 ParsedPort = TargetPortPart.IsNumeric() ? FCString::Atoi(*TargetPortPart) : UKWLanSubsystem::GamePort;
			FString BaseRelay = EffectiveRelay;
			while (BaseRelay.EndsWith(TEXT("/"))) { BaseRelay.LeftChopInline(1); }
			if (!BaseRelay.EndsWith(TEXT("/udp"), ESearchCase::IgnoreCase))
			{
				BaseRelay += TEXT("/udp");
			}
			EffectiveRelay = FString::Printf(TEXT("%s?to=%s:%d"), *BaseRelay, *TargetHostPart, FMath::Clamp(ParsedPort, 1, 65535));
		}
		ApplyWasmRelayUrlOnMainThread(EffectiveRelay);
	}
#else
	// Desktop: dedicated online rooms are joined through the server's WebSocket relay (HTTPS port 443) instead of raw
	// UDP to the room's port 7777, which many networks block: there the lobby worked but every join timed out.
	// kw.DesktopRelay 0 (or -KWDirectUdp) goes back to direct UDP.
	{
		static IConsoleVariable* RelayVar = IConsoleManager::Get().RegisterConsoleVariable(TEXT("kw.DesktopRelay"),
			FParse::Param(FCommandLine::Get(), TEXT("KWDirectUdp")) ? 0 : 1,
			TEXT("1: Windows / desktop clients join online rooms through the server's WebSocket relay; 0: direct UDP"));
		const bool bDedicatedRoom = !MatchedRoom || MatchedRoom->bIsDedicated;
		if (RelayVar && RelayVar->GetInt() > 0 && bDedicatedRoom && ResolvedRelay.StartsWith(TEXT("ws"), ESearchCase::IgnoreCase))
		{
			if (!RelayBridge.IsValid())
			{
				RelayBridge = MakeShared<FKWWsUdpBridge>();
			}
			const int32 LocalPort = RelayBridge->Start(ResolvedRelay);
			if (LocalPort > 0)
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: joining %s through the relay (local port %d)"), *Target, LocalPort);
				Target = FString::Printf(TEXT("127.0.0.1:%d"), LocalPort);
			}
		}
		else if (RelayBridge.IsValid())
		{
			RelayBridge->Stop();
		}
	}
#endif

	StopRoomHeartbeat();
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(PC))
	{
		Lan->StopDiscovery();
		Lan->StopHostBeacon();
		Lan->bReturnToLanTab = false;
	}

	// Save reconnect state BEFORE ClientTravel so disconnects can 1-click reconnect to exact hero
	if (LastOnlineEndpoint != CanonicalEndpoint)
	{
		// A different room than the one the server offered: this session is no longer the server's to end
		bReconnectSessionFromServer = false;
		ReconnectMatchId.Reset();
	}
	LastOnlineEndpoint = CanonicalEndpoint;
	LastOnlineRoomName = ResolvedRoomName.IsEmpty() ? CanonicalEndpoint : ResolvedRoomName;
	LastWsRelayUrl = ResolvedRelay;
	LastMatchToken = CleanMatchToken;
	LastRawHeroId = CleanRawHeroId;
	LastRoomPass = CleanRoomPass;
	PendingClassId = ClassId;
	PendingPreferredTeam = PreferredTeam;
	bHasActiveReconnectSession = true;
	bOnlineSessionActive = true;
	bHostingListenRoom = false;
	HostedRoomPassword.Reset();
	bReturnToOnlineTab = false;
	bIsConnecting = true;

	RefreshProfileNameFromBrowser();
	const bool bSpectate = (PreferredTeam == 2);
	const FString TeamStr = bSpectate ? TEXT("spectator") : (PreferredTeam == 0 ? TEXT("red") : (PreferredTeam == 1 ? TEXT("blue") : TEXT("auto")));
	const FString SafeName = SanitizeUrlOptionValue(LocalPlayerName);
	const FString SafePlayerId = SanitizeUrlOptionValue(PersistentPlayerId);
	const FString EffectiveHeroOpt = !CleanRawHeroId.IsEmpty() ? CleanRawHeroId : ClassId.ToString();
	const FString CleanInMatchId = InMatchId.TrimStartAndEnd();
	const FString EffectiveMatchId = !CleanInMatchId.IsEmpty() ? CleanInMatchId : ActiveWebMatchId;

	FString Url = FString::Printf(
		TEXT("%s?KWOnline=1?KWPlayerId=%s?KWPlayerClass=%s?KWHero=%s?KWTeam=%s?KWName=%s"),
		*Target,
		*SafePlayerId,
		*ClassId.ToString(),
		*SanitizeUrlOptionValue(EffectiveHeroOpt),
		*TeamStr,
		*SafeName);

	if (bSpectate)
	{
		Url += TEXT("?KWSpectator=1");
	}
	if (!CleanMatchToken.IsEmpty())
	{
		Url += FString::Printf(TEXT("?KWToken=%s"), *SanitizeUrlOptionValue(CleanMatchToken));
	}
	if (!EffectiveMatchId.IsEmpty())
	{
		Url += FString::Printf(TEXT("?KWMatchId=%s"), *SanitizeUrlOptionValue(EffectiveMatchId));
	}
	if (!ResolvedRelay.IsEmpty())
	{
		Url += FString::Printf(TEXT("?KWRelay=%s"), *SanitizeUrlOptionValue(ResolvedRelay));
	}
	if (!CleanRoomPass.IsEmpty())
	{
		// Checked by AKWGameMode::PreLogin on password-locked rooms (KW logs never print the pass)
		Url += FString::Printf(TEXT("?KWRoomPass=%s"), *SanitizeUrlOptionValue(CleanRoomPass));
	}

	SetStatus(FString::Printf(TEXT("%s %s (%s)..."),
		bSpectate ? TEXT("Spectating") : TEXT("Connecting to"),
		*LastOnlineRoomName,
		*Target));

	PC->ClientTravel(Url, ETravelType::TRAVEL_Absolute);
	return true;
}

bool UKWOnlineSubsystem::SpectateOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, const FString& RoomName, const FString& WsRelayUrl)
{
	return JoinOnlineMatch(PC, EndpointOrRoomId, PendingClassId, 2, RoomName, WsRelayUrl);
}

bool UKWOnlineSubsystem::IsAllowedRoomPasswordChar(TCHAR Ch)
{
	return (Ch >= TEXT('a') && Ch <= TEXT('z'))
		|| (Ch >= TEXT('A') && Ch <= TEXT('Z'))
		|| (Ch >= TEXT('0') && Ch <= TEXT('9'))
		|| Ch == TEXT('-') || Ch == TEXT('_') || Ch == TEXT('.') || Ch == TEXT('!') || Ch == TEXT('@');
}

bool UKWOnlineSubsystem::IsValidRoomPassword(const FString& Password)
{
	if (Password.IsEmpty())
	{
		return true;
	}
	if (Password.Len() < RoomPasswordMinLen || Password.Len() > RoomPasswordMaxLen)
	{
		return false;
	}
	for (const TCHAR Ch : Password)
	{
		if (!IsAllowedRoomPasswordChar(Ch))
		{
			return false;
		}
	}
	return true;
}

FString UKWOnlineSubsystem::GetAdvertisedRoomPassword() const
{
	if (bActiveDedicated)
	{
		return DedicatedRoomPassword;
	}
	return bHostingListenRoom ? HostedRoomPassword : FString();
}

void UKWOnlineSubsystem::CancelLockedRoomJoin()
{
	CancelHttpRequest(RoomJoinRequest);
	bRoomJoinPending = false;
	RoomJoinError.Reset();
}

void UKWOnlineSubsystem::JoinLockedRoom(APlayerController* PC, const FString& RoomId, const FString& RoomName, FName ClassId, int32 PreferredTeam, const FString& Password)
{
	JoinRoomWithToken(PC, RoomId, RoomName, ClassId, PreferredTeam, Password, false);
}

void UKWOnlineSubsystem::JoinRoomWithToken(APlayerController* PC, const FString& RoomId, const FString& RoomName, FName ClassId, int32 PreferredTeam, const FString& Password, bool bOpenRoom)
{
	if (bRoomJoinPending)
	{
		return;
	}
	// The password prompt shows RoomJoinError itself; an open room has no prompt, so its errors go to the status line
	ON_SCOPE_EXIT
	{
		if (bOpenRoom && !RoomJoinError.IsEmpty())
		{
			SetStatus(RoomJoinError, true);
			RoomJoinError.Reset();
		}
	};
	if (bIsConnecting)
	{
		RoomJoinError = TEXT("Already creating or joining an online match...");
		return;
	}
	const FString CleanRoomId = RoomId.TrimStartAndEnd();
	if (!PC || CleanRoomId.IsEmpty())
	{
		RoomJoinError = TEXT("This room is no longer available. Refresh the room list.");
		return;
	}
	if ((Password.IsEmpty() && !bOpenRoom) || !IsValidRoomPassword(Password))
	{
		RoomJoinError = TEXT("Password must be 4-24 characters.");
		return;
	}

	if (bInMatchmakingQueue)
	{
		CancelMatchmakingQueueInternal(false);
	}

	RefreshProfileNameFromBrowser();
	const bool bSpectate = (PreferredTeam == 2);
	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("playerId"), PersistentPlayerId);
	BodyObj->SetStringField(TEXT("playerName"), LocalPlayerName);
	BodyObj->SetStringField(TEXT("heroId"), ClassId.ToString());
	BodyObj->SetStringField(TEXT("password"), Password);
	if (bSpectate)
	{
		BodyObj->SetBoolField(TEXT("spectator"), true);
	}
	else if (PreferredTeam == 0 || PreferredTeam == 1)
	{
		BodyObj->SetNumberField(TEXT("team"), PreferredTeam);
	}

	RoomJoinError.Reset();
	bRoomJoinPending = true;
	CancelHttpRequest(RoomJoinRequest);

	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	TWeakObjectPtr<APlayerController> WeakPC(PC);
	const FString Url = FString::Printf(TEXT("%s/api/rooms/%s/join-token"), *ServerApiUrl, *FGenericPlatformHttp::UrlEncode(CleanRoomId));

	RoomJoinRequest = SendJsonHttpRequest(TEXT("POST"), Url, SerializeJsonObject(BodyObj), 8.0f,
		[WeakThis, WeakPC, CleanRoomId, RoomName, ClassId, PreferredTeam, bSpectate, Password, bOpenRoom](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			ON_SCOPE_EXIT
			{
				if (bOpenRoom && !Self->RoomJoinError.IsEmpty())
				{
					Self->SetStatus(Self->RoomJoinError, true);
					Self->RoomJoinError.Reset();
				}
			};
			Self->RoomJoinRequest.Reset();
			Self->bRoomJoinPending = false;

			if (!bSucceeded || Code == 0)
			{
				Self->RoomJoinError = FString::Printf(TEXT("Online Server unreachable (%s)."), *Self->ServerApiUrl);
				return;
			}

			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
			const bool bParsed = FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid();
			const FString ServerErr = bParsed ? ReadJsonString(Root, TEXT("error")).TrimStartAndEnd() : FString();
			const FString ServerCode = bParsed ? ReadJsonString(Root, TEXT("code")).TrimStartAndEnd() : FString();

			if (Code == 403 || ServerCode.Equals(TEXT("ROOM_PASSWORD"), ESearchCase::IgnoreCase))
			{
				Self->RoomJoinError = TEXT("Wrong room password.");
				return;
			}
			if (Code == 429 || ServerCode.Equals(TEXT("ROOM_PASSWORD_RATE"), ESearchCase::IgnoreCase))
			{
				Self->RoomJoinError = !ServerErr.IsEmpty() ? ServerErr : FString(TEXT("Too many wrong tries. Wait a minute and try again."));
				return;
			}
			if (Code == 404)
			{
				Self->RoomJoinError = TEXT("This room is gone. Refresh the room list.");
				Self->RefreshRooms();
				return;
			}
			if (Code < 200 || Code >= 300 || !bParsed || !ReadJsonBool(Root, TEXT("ok"), true))
			{
				Self->RoomJoinError = !ServerErr.IsEmpty()
					? ServerErr
					: FString::Printf(TEXT("Online Server error (%d)."), Code);
				return;
			}

			const FString Endpoint = ReadJsonString(Root, TEXT("connectEndpoint")).TrimStartAndEnd();
			if (Endpoint.IsEmpty() || Endpoint.Equals(TEXT("LOCAL_PRACTICE"), ESearchCase::IgnoreCase))
			{
				Self->RoomJoinError = TEXT("This room has no game server address yet. Try again in a moment.");
				return;
			}
			APlayerController* LocalPC = WeakPC.Get();
			if (!LocalPC && Self->GetGameInstance())
			{
				LocalPC = Self->GetGameInstance()->GetFirstLocalPlayerController();
			}
			if (!LocalPC)
			{
				Self->RoomJoinError = TEXT("No local player found to join the room.");
				return;
			}

			const FString JoinRoomName = ReadJsonString(Root, TEXT("roomName"), RoomName).TrimStartAndEnd();
			const FString Relay = Self->ResolveWsRelayUrl(ReadJsonString(Root, TEXT("wsRelayUrl")));
			const FString SignedTok = ReadJsonString(Root, TEXT("matchToken")).TrimStartAndEnd();
			const FString JoinMatchId = ReadJsonString(Root, TEXT("matchId")).TrimStartAndEnd();
			const FString RawHeroId = ReadJsonString(Root, TEXT("heroId")).TrimStartAndEnd();
			const FString EchoedPass = ReadJsonString(Root, TEXT("roomPass")).TrimStartAndEnd();

			FName JoinClassId = ClassId;
			int32 JoinTeam = PreferredTeam;
			FString JoinToken;
			FString JoinRawHero;
			// A spectator needs a token signed for team 2 (a lobby server before v1.3.24 signs a player team instead)
			const bool bTokenFits = !bSpectate || ParseSessionTeamValue(Root, -1) == 2;
			if (bTokenFits && !SignedTok.IsEmpty())
			{
				// The match token is signed for the server's heroId + team: travel with exactly those
				JoinToken = SignedTok;
				JoinRawHero = RawHeroId;
				if (!RawHeroId.IsEmpty())
				{
					JoinClassId = ResolveOnlineHeroClassId(RawHeroId);
				}
				const int32 SignedTeam = ParseSessionTeamValue(Root, PreferredTeam);
				if (SignedTeam == 0 || SignedTeam == 1)
				{
					JoinTeam = SignedTeam;
				}
			}

			Self->PendingRoomPass = !EchoedPass.IsEmpty() ? EchoedPass : Password;
			TGuardValue<bool> TokenGuard(Self->bJoinTokenAnswered, true);
			if (!Self->JoinOnlineMatch(LocalPC, Endpoint, JoinClassId, JoinTeam, JoinRoomName.IsEmpty() ? CleanRoomId : JoinRoomName, Relay, JoinToken, JoinRawHero, JoinMatchId))
			{
				Self->RoomJoinError = (Self->bLastStatusIsError && !Self->LastStatusMessage.IsEmpty())
					? Self->LastStatusMessage
					: FString(TEXT("Could not join this room."));
			}
		});

	if (!RoomJoinRequest.IsValid())
	{
		bRoomJoinPending = false;
		RoomJoinError = FString::Printf(TEXT("Failed to send the join request to %s."), *ServerApiUrl);
	}
}

bool UKWOnlineSubsystem::HasReconnectSession() const
{
	return bHasActiveReconnectSession && !LastOnlineEndpoint.IsEmpty();
}

FString UKWOnlineSubsystem::GetReconnectSummary() const
{
	if (!HasReconnectSession())
	{
		return FString();
	}
	if (!LastOnlineRoomName.IsEmpty() && LastOnlineRoomName != LastOnlineEndpoint)
	{
		return FString::Printf(TEXT("%s (%s)"), *LastOnlineRoomName, *LastOnlineEndpoint);
	}
	return LastOnlineEndpoint;
}

bool UKWOnlineSubsystem::JoinFromReconnectSession(APlayerController* PC)
{
	if (!HasReconnectSession() || !PC)
	{
		return false;
	}
	const FString Endpoint = LastOnlineEndpoint;
	const FString RoomName = LastOnlineRoomName;
	const FString Relay = LastWsRelayUrl;
	const FString Token = LastMatchToken;
	const FString RawHero = LastRawHeroId;
	SetStatus(FString::Printf(TEXT("Reconnecting to %s..."), *GetReconnectSummary()));
	PendingRoomPass = LastRoomPass;
	return JoinOnlineMatch(PC, Endpoint, PendingClassId, PendingPreferredTeam, RoomName, Relay, Token, RawHero, ReconnectMatchId);
}

bool UKWOnlineSubsystem::ReconnectToLastMatch(APlayerController* PC)
{
	if (!HasReconnectSession() || !PC)
	{
		return false;
	}

	// Ask the server first: it hands out a freshly signed match token (the original expires after 15 minutes)
	// and knows whether the match is still running. If the server cannot be reached, try with what we have.
	SetStatus(FString::Printf(TEXT("Reconnecting to %s..."), *GetReconnectSummary()));
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	TWeakObjectPtr<APlayerController> WeakPC(PC);
	const bool bWasFromServer = bReconnectSessionFromServer;
	QueryActiveMatchFromServer([WeakThis, WeakPC, bWasFromServer](bool bServerAnswered, bool bActive)
	{
		UKWOnlineSubsystem* Self = WeakThis.Get();
		APlayerController* LocalPC = WeakPC.Get();
		if (!Self || !LocalPC)
		{
			return;
		}
		if (bServerAnswered && !bActive && bWasFromServer)
		{
			Self->SetStatus(TEXT("That match has ended - nothing to reconnect to."), true);
			return;
		}
		Self->JoinFromReconnectSession(LocalPC);
	});
	return true;
}

void UKWOnlineSubsystem::ClearReconnectSession()
{
	bHasActiveReconnectSession = false;
	bOnlineSessionActive = false;
	bReconnectSessionFromServer = false;
	bReconnectFoundNotice = false;
	ReconnectMatchId.Reset();
	LastOnlineEndpoint.Reset();
	LastOnlineRoomName.Reset();
	LastWsRelayUrl.Reset();
	LastMatchToken.Reset();
	LastRawHeroId.Reset();
	LastRoomPass.Reset();
}

bool UKWOnlineSubsystem::ConsumeReconnectFoundNotice()
{
	const bool bNotice = bReconnectFoundNotice;
	bReconnectFoundNotice = false;
	return bNotice;
}

bool UKWOnlineSubsystem::ApplyReconnectHandoff(const TSharedPtr<FJsonObject>& Root)
{
	if (!Root.IsValid())
	{
		return false;
	}
	const TSharedPtr<FJsonObject>* HandoffPtr = nullptr;
	if (!Root->TryGetObjectField(TEXT("handoff"), HandoffPtr) || !HandoffPtr || !HandoffPtr->IsValid())
	{
		return false;
	}
	const TSharedPtr<FJsonObject>& Handoff = *HandoffPtr;

	// Prefer the serialized room (same parsing as the room browser / 'matched' replies), fall back to the handoff fields
	FString Endpoint = ReadJsonString(Handoff, TEXT("connectEndpoint")).TrimStartAndEnd();
	FString RoomName = ReadJsonString(Handoff, TEXT("roomName")).TrimStartAndEnd();
	FString Relay = ReadJsonString(Handoff, TEXT("wsRelayUrl")).TrimStartAndEnd();
	bool bDedicated = ReadJsonBool(Handoff, TEXT("dedicatedAvailable"), true);
	const TSharedPtr<FJsonObject>* RoomPtr = nullptr;
	FKWOnlineRoomInfo Room;
	if (Root->TryGetObjectField(TEXT("room"), RoomPtr) && RoomPtr && ParseRoomObjectFromJson(*RoomPtr, OnlineProtocolVersion, Room))
	{
		if (!Room.IsCompatibleBuild())
		{
			return false;
		}
		if (!Room.ConnectEndpoint.IsEmpty()) { Endpoint = Room.ConnectEndpoint; }
		if (!Room.RoomName.IsEmpty()) { RoomName = Room.RoomName; }
		if (!Room.WsRelayUrl.IsEmpty()) { Relay = Room.WsRelayUrl; }
		bDedicated = Room.bIsDedicated;
	}
	Relay = ResolveWsRelayUrl(Relay);

	if (Endpoint.IsEmpty() || Endpoint.Equals(TEXT("LOCAL_PRACTICE"), ESearchCase::IgnoreCase))
	{
		return false;
	}
#if PLATFORM_WASM
	// Browser builds can only reach Dedicated Server rooms through the WS-to-UDP relay
	if (!bDedicated || Relay.IsEmpty())
	{
		return false;
	}
#endif

	const FString RawHero = ReadJsonString(Handoff, TEXT("heroId")).TrimStartAndEnd();
	const int32 Team = ParseSessionTeamValue(Handoff, PendingPreferredTeam);

	const bool bWasArmed = HasReconnectSession();
	// Locked rooms: the server may hand the room pass back; keep a known pass when it re-arms the same endpoint
	const FString HandoffRoomPass = ReadJsonString(Handoff, TEXT("roomPass")).TrimStartAndEnd();
	if (!HandoffRoomPass.IsEmpty() || !LastOnlineEndpoint.Equals(Endpoint, ESearchCase::IgnoreCase))
	{
		LastRoomPass = HandoffRoomPass;
	}
	LastOnlineEndpoint = Endpoint;
	LastOnlineRoomName = RoomName.IsEmpty() ? Endpoint : RoomName;
	LastWsRelayUrl = Relay;
	LastMatchToken = ReadJsonString(Handoff, TEXT("matchToken")).TrimStartAndEnd();
	LastRawHeroId = RawHero;
	if (!RawHero.IsEmpty())
	{
		PendingClassId = ResolveOnlineHeroClassId(RawHero);
	}
	if (Team == 0 || Team == 1)
	{
		PendingPreferredTeam = Team;
	}
	ReconnectMatchId = ReadJsonString(Handoff, TEXT("matchId")).TrimStartAndEnd();
	bHasActiveReconnectSession = true;
	bReconnectSessionFromServer = true;
	if (!bWasArmed)
	{
		bReconnectFoundNotice = true;
		UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Server reports a match to rejoin: matchId=%s room=%s endpoint=%s hero=%s team=%d"),
			*ReconnectMatchId, *LastOnlineRoomName, *LastOnlineEndpoint, *RawHero, Team);
	}
	return true;
}

void UKWOnlineSubsystem::QueryActiveMatchFromServer(TFunction<void(bool, bool)> OnDone)
{
	// Match hosts never ask; a client that is in a session (or hosting one) already knows where it is.
	const bool bIsHost = IsRunningDedicatedServer() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer")) || bHostingListenRoom;
	if (bIsHost || ServerApiUrl.IsEmpty() || PersistentPlayerId.IsEmpty())
	{
		if (OnDone) { OnDone(false, false); }
		return;
	}

	CancelHttpRequest(ActiveMatchRequest);
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString Url = FString::Printf(TEXT("%s/api/matchmaking/active?playerId=%s"), *ServerApiUrl, *SanitizeUrlOptionValue(PersistentPlayerId));
	ActiveMatchRequest = SendJsonHttpRequest(TEXT("GET"), Url, FString(), 5.0f,
		[WeakThis, OnDone](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->ActiveMatchRequest.Reset();

			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
			// An older server without this endpoint answers 404: treat it as "no answer" and keep the local session
			const bool bAnswered = bSucceeded && Code >= 200 && Code < 300
				&& FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid() && ReadJsonBool(Root, TEXT("ok"), false);
			bool bActive = false;
			if (bAnswered)
			{
				bActive = ReadJsonBool(Root, TEXT("active"), false) && Self->ApplyReconnectHandoff(Root);
				// The server is the authority for sessions it handed out: no match there means nothing to rejoin.
				if (!bActive && Self->bReconnectSessionFromServer && !Self->bOnlineSessionActive && !Self->bIsConnecting)
				{
					Self->ClearReconnectSession();
				}
			}
			if (OnDone) { OnDone(bAnswered, bActive); }
		});

	if (!ActiveMatchRequest.IsValid() && OnDone)
	{
		OnDone(false, false);
	}
}

void UKWOnlineSubsystem::AbandonReconnectSession()
{
	if (!ServerApiUrl.IsEmpty() && !PersistentPlayerId.IsEmpty() && !IsEngineExitRequested())
	{
		TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("playerId"), PersistentPlayerId);
		if (!ReconnectMatchId.IsEmpty())
		{
			Obj->SetStringField(TEXT("matchId"), ReconnectMatchId);
		}
		const FString Url = FString::Printf(TEXT("%s/api/matchmaking/abandon"), *ServerApiUrl);
		SendJsonHttpRequest(TEXT("POST"), Url, SerializeJsonObject(Obj), 4.0f, FKWHttpCallback());
	}
	CancelHttpRequest(ActiveMatchRequest);
	ClearReconnectSession();
}

bool UKWOnlineSubsystem::TryAutoJoinFromWebLobby(APlayerController* PC)
{
	if (bWebLobbyAutoJoinAttempted || bIsConnecting)
	{
		return false;
	}

	FString AutoJoinVal;
	const bool bHasAutoJoinFlag = FParse::Value(FCommandLine::Get(), TEXT("KWAutoJoinMatch="), AutoJoinVal)
		|| FParse::Param(FCommandLine::Get(), TEXT("KWAutoJoinMatch"));
	if (!bHasAutoJoinFlag || AutoJoinVal == TEXT("0"))
	{
		bWebLobbyAutoJoinAttempted = true;
		return false;
	}

	if (!PC && GetGameInstance())
	{
		PC = GetGameInstance()->GetFirstLocalPlayerController();
	}
	if (!PC)
	{
		return false;
	}

	bWebLobbyAutoJoinAttempted = true;

	FString SessionJson;
#if PLATFORM_WASM
	SessionJson = PopWebMatchSessionJsonOnMainThread();
#endif
	if (SessionJson.IsEmpty())
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KWONLINE: -KWAutoJoinMatch=1 set, but no browser kw_active_match payload was found"));
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(SessionJson);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KWONLINE: Failed to parse kw_active_match session JSON (%d chars)"), SessionJson.Len());
		return false;
	}

	const FString MatchId = ReadJsonString(Root, TEXT("matchId")).TrimStartAndEnd();
	const FString MatchToken = ReadJsonString(Root, TEXT("matchToken")).TrimStartAndEnd();
	const FString ConnectEndpoint = ReadJsonString(Root, TEXT("connectEndpoint")).TrimStartAndEnd();
	const FString MapName = ReadJsonString(Root, TEXT("mapName"), TEXT("L_Arena")).TrimStartAndEnd();
	FString RawHeroId = ReadJsonString(Root, TEXT("heroId")).TrimStartAndEnd();
	if (RawHeroId.IsEmpty())
	{
		RawHeroId = ReadJsonString(Root, TEXT("classId"), TEXT("kachi")).TrimStartAndEnd();
	}
	const FName ResolvedClassId = ResolveOnlineHeroClassId(RawHeroId);
	const int32 TeamInt = ParseSessionTeamValue(Root, 0);
	const FString SessionPlayerId = ReadJsonString(Root, TEXT("playerId")).TrimStartAndEnd();
	const FString SessionPlayerName = ReadJsonString(Root, TEXT("playerName")).TrimStartAndEnd();
	const FString WsRelayUrl = ReadJsonString(Root, TEXT("wsRelayUrl")).TrimStartAndEnd();
	// Password-locked custom room: the web lobby got roomPass from join-token; forwarded as ?KWRoomPass=
	const FString SessionRoomPass = ReadJsonString(Root, TEXT("roomPass")).TrimStartAndEnd();
	const int32 SessionTeamSize = FMath::Clamp(ReadJsonInt(Root, TEXT("teamSize"), 4), 1, 5);
	const int32 SessionKillLimit = FMath::Max(1, ReadJsonInt(Root, TEXT("killLimit"), 50));
	const bool bSessionFillBots = ReadJsonBool(Root, TEXT("fillBots"), true);

	const bool bHasDedicatedEndpoint = !ConnectEndpoint.IsEmpty()
		&& !ConnectEndpoint.Equals(TEXT("LOCAL_PRACTICE"), ESearchCase::IgnoreCase);
	const bool bDedicatedAvailable = ReadJsonBool(Root, TEXT("dedicatedAvailable"), bHasDedicatedEndpoint) && bHasDedicatedEndpoint;

	if (!SessionPlayerId.IsEmpty())
	{
		PersistentPlayerId = SessionPlayerId;
	}
	if (!SessionPlayerName.IsEmpty())
	{
		SetLocalPlayerName(SessionPlayerName, true);
	}

	bLaunchedFromWebLobby = true;
	bWebLobbyMatchEndNotified = false;
	ActiveWebMatchId = MatchId;
	PendingClassId = ResolvedClassId;
	PendingPreferredTeam = TeamInt;

	UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Auto-joining from Web Lobby matchId=%s hero=%s(%s) team=%d map=%s dedicated=%d endpoint=%s"),
		*MatchId, *RawHeroId, *ResolvedClassId.ToString(), TeamInt, *MapName, bDedicatedAvailable ? 1 : 0, *ConnectEndpoint);

	if (bDedicatedAvailable)
	{
		const FString DisplayRoom = !MatchId.IsEmpty()
			? FString::Printf(TEXT("Match %s"), *MatchId)
			: ConnectEndpoint;

#if PLATFORM_WASM
		WasmRemoteMatchEndObservedAt = -1.0;
		if (!WasmRemoteMatchEndTickerHandle.IsValid())
		{
			WasmRemoteMatchEndTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
				FTickerDelegate::CreateUObject(this, &UKWOnlineSubsystem::TickWasmRemoteMatchEnd),
				0.5f);
		}
#endif
		PendingRoomPass = SessionRoomPass;
		return JoinOnlineMatch(PC, ConnectEndpoint, ResolvedClassId, TeamInt, DisplayRoom, WsRelayUrl, MatchToken, RawHeroId, MatchId);
	}

	// Seamless Local Solo / Practice fallback when no live Dedicated Server is allocated yet
	UWorld* W = PC->GetWorld();
	if (!W && GetGameInstance())
	{
		W = GetGameInstance()->GetWorld();
	}
	if (!W)
	{
		return false;
	}

	const FString CurrentLevel = UGameplayStatics::GetCurrentLevelName(W, true);
	auto ClassifyMap = [](const FString& Name) -> int32
	{
		if (Name.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase)) return 1;
		if (Name.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase)) return 2;
		if (Name.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase) || Name.Contains(TEXT("Unite"), ESearchCase::IgnoreCase)) return 3;
		return 0;
	};
	const bool bSameMap = MapName.IsEmpty() || (ClassifyMap(MapName) == ClassifyMap(CurrentLevel));

	if (bSameMap)
	{
		if (AKWGameMode* GM = W->GetAuthGameMode<AKWGameMode>(); GM && GM->IsInMainMenu())
		{
			SetStatus(FString::Printf(TEXT("Entering Arena as %s..."), *ResolvedClassId.ToString()));
			GM->StartMatchFromMenu(ResolvedClassId, SessionKillLimit, SessionTeamSize, bSessionFillBots);
			return true;
		}
	}

	const FString MapPath = ResolveArenaMapPath(MapName);
	const FString Opts = FString::Printf(
		TEXT("KWNoMenu=1?KWPlayerClass=%s?KWHero=%s?KWKillLimit=%d?KWTeamSize=%d?KWFillBots=%d?KWPlayerId=%s?KWName=%s"),
		*ResolvedClassId.ToString(),
		*SanitizeUrlOptionValue(RawHeroId),
		SessionKillLimit,
		SessionTeamSize,
		bSessionFillBots ? 1 : 0,
		*SanitizeUrlOptionValue(PersistentPlayerId),
		*SanitizeUrlOptionValue(LocalPlayerName));
	SetStatus(FString::Printf(TEXT("Loading %s as %s..."), *MapName, *ResolvedClassId.ToString()));
	UGameplayStatics::OpenLevel(W, FName(*MapPath), true, Opts);
	return true;
}

void UKWOnlineSubsystem::NotifyWebLobbyMatchEnded(const FString& SummaryJson)
{
	if (bWebLobbyMatchEndNotified)
	{
		return;
	}
	bWebLobbyMatchEndNotified = true;
	bLaunchedFromWebLobby = false;

	if (WasmRemoteMatchEndTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(WasmRemoteMatchEndTickerHandle);
		WasmRemoteMatchEndTickerHandle.Reset();
	}

	MarkMatchEndedCleanly();
	UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Returning to Web Lobby post-game screen (summary=%d chars)"), SummaryJson.Len());

#if PLATFORM_WASM
	if (!IsEngineExitRequested())
	{
		ReturnToWebLobbyOnMainThread(SummaryJson);
	}
#endif
}

FString UKWOnlineSubsystem::BuildClientMatchEndSummaryJson(UWorld* World) const
{
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	const UKWEventsSubsystem* Events = World ? UKWEventsSubsystem::Get(World) : nullptr;
	const AKWPlayerController* LocalPC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
	const AKWHeroCharacter* LocalHero = LocalPC ? LocalPC->GetHero() : nullptr;

	TSharedRef<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetStringField(TEXT("matchId"), ActiveWebMatchId);
	RootObj->SetNumberField(TEXT("winningTeam"), GS ? GS->GetWinningTeam() : -1);
	RootObj->SetStringField(TEXT("reason"), GS ? GS->GetEndReason() : FString());
	RootObj->SetNumberField(TEXT("durationSec"), GS ? FMath::RoundToInt(GS->GetMatchTime()) : 0);
	RootObj->SetNumberField(TEXT("redScore"), GS ? (GS->IsUniteMode() ? GS->GetUniteScore(KWTeam::Red) : GS->RedScore) : 0);
	RootObj->SetNumberField(TEXT("blueScore"), GS ? (GS->IsUniteMode() ? GS->GetUniteScore(KWTeam::Blue) : GS->BlueScore) : 0);

	TArray<TSharedPtr<FJsonValue>> PlayersArr;
	if (Events)
	{
		const TArray<AKWHeroCharacter*> AllHeroes = Events->GetHeroes();
		PlayersArr.Reserve(AllHeroes.Num());
		int32 BotIdx = 0;
		for (const AKWHeroCharacter* Hero : AllHeroes)
		{
			if (!Hero)
			{
				continue;
			}
			const bool bIsLocal = (Hero == LocalHero);
			TSharedRef<FJsonObject> PObj = MakeShared<FJsonObject>();
			if (bIsLocal)
			{
				PObj->SetStringField(TEXT("playerId"), PersistentPlayerId);
				PObj->SetStringField(TEXT("name"), LocalPlayerName);
				PObj->SetBoolField(TEXT("isBot"), false);
			}
			else
			{
				++BotIdx;
				PObj->SetStringField(TEXT("playerId"), FString::Printf(TEXT("hero_%d_%d"), static_cast<int32>(Hero->GetTeam()), BotIdx));
				PObj->SetStringField(TEXT("name"), Hero->GetDisplayName().ToString());
				PObj->SetBoolField(TEXT("isBot"), Hero->bBot);
			}
			PObj->SetStringField(TEXT("heroId"), (bIsLocal && !LastRawHeroId.IsEmpty()) ? LastRawHeroId : Hero->GetClassDef().Id.ToString());
			PObj->SetNumberField(TEXT("team"), static_cast<int32>(Hero->GetTeam()));
			PObj->SetNumberField(TEXT("kills"), Hero->Kills);
			PObj->SetNumberField(TEXT("deaths"), Hero->Deaths);
			PObj->SetNumberField(TEXT("assists"), Hero->Assists);
			PObj->SetNumberField(TEXT("gold"), FMath::RoundToInt(FMath::Max(Hero->GetNetWorth(), Hero->GetGold())));
			PlayersArr.Add(MakeShared<FJsonValueObject>(PObj));
		}
	}
	RootObj->SetArrayField(TEXT("players"), PlayersArr);

	return SerializeJsonObject(RootObj);
}

bool UKWOnlineSubsystem::TickWasmRemoteMatchEnd(float DeltaTime)
{
#if PLATFORM_WASM
	if (!bLaunchedFromWebLobby || bWebLobbyMatchEndNotified || IsEngineExitRequested())
	{
		WasmRemoteMatchEndTickerHandle.Reset();
		return false;
	}

	UWorld* W = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!W || W->GetNetMode() != NM_Client)
	{
		return true;
	}

	const AKWGameState* GS = W->GetGameState<AKWGameState>();
	if (GS && GS->GetPhase() == EKWMatchPhase::Ended)
	{
		const double NowSec = FPlatformTime::Seconds();
		if (WasmRemoteMatchEndObservedAt < 0.0)
		{
			WasmRemoteMatchEndObservedAt = NowSec;
			return true;
		}
		if ((NowSec - WasmRemoteMatchEndObservedAt) >= 5.0)
		{
			const FString SummaryJson = BuildClientMatchEndSummaryJson(W);
			NotifyWebLobbyMatchEnded(SummaryJson);
			return false;
		}
	}
	else
	{
		WasmRemoteMatchEndObservedAt = -1.0;
	}
	return true;
#else
	WasmRemoteMatchEndTickerHandle.Reset();
	return false;
#endif
}

void UKWOnlineSubsystem::MarkMatchEndedCleanly()
{
	ClearReconnectSession();
	bIsConnecting = false;
	if (!IsRunningDedicatedServer() && bHostingListenRoom)
	{
		bHostingListenRoom = false;
		HostedRoomPassword.Reset();
		StopRoomHeartbeat();
	}
}

void UKWOnlineSubsystem::NotifyEnteredMainMenu()
{
	bIsConnecting = false;
	bOnlineSessionActive = false;
	bHasDoneInitialMenuPoll = false;
	MenuPollAccumulator = 0.f;

	if (bHostingListenRoom)
	{
		bHostingListenRoom = false;
		StopRoomHeartbeat();
	}
	// Not hosting anything from the menu: drop any Host Custom Lobby password
	HostedRoomPassword.Reset();

	// Back at the menu (fresh start, left a match, got dropped): is there a running match to rejoin?
	QueryActiveMatchFromServer();
}

void UKWOnlineSubsystem::StartRoomHeartbeat(const FString& InRoomId, const FString& InRoomName, const FString& InEndpoint, const FString& InMapName, int32 InTeamSize, int32 InKillLimit, bool bInFillBots, bool bInDedicated, const FString& InitialPhase, const FString& InMatchId)
{
	ActiveRoomId = InRoomId.TrimStartAndEnd();
	if (ActiveRoomId.IsEmpty())
	{
		ActiveRoomId = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower).Left(12);
	}
	ActiveMatchId = InMatchId.TrimStartAndEnd();
	ActiveRoomName = InRoomName.TrimStartAndEnd();
	if (ActiveRoomName.IsEmpty())
	{
		ActiveRoomName = LocalPlayerName;
	}
	ActiveRoomHostName = bInDedicated && !InRoomName.TrimStartAndEnd().IsEmpty() ? ActiveRoomName : LocalPlayerName;
	ActiveEndpoint = InEndpoint.TrimStartAndEnd();
	ActiveMapName = InMapName.TrimStartAndEnd().IsEmpty() ? TEXT("L_Arena") : InMapName.TrimStartAndEnd();
	ActiveTeamSize = FMath::Clamp(InTeamSize, 1, 5);
	ActiveKillLimit = FMath::Max(1, InKillLimit);
	ActivePlayerCount = bInDedicated ? 0 : 1;
	ActiveMaxPlayers = ActiveTeamSize * 2;
	bActiveFillBots = bInFillBots;
	bActiveDedicated = bInDedicated;
	ActivePhase = InitialPhase.TrimStartAndEnd().IsEmpty() ? TEXT("LOBBY") : InitialPhase.TrimStartAndEnd().ToUpper();
	bHeartbeatActive = true;

	if (!HeartbeatTicker.IsValid())
	{
		HeartbeatTicker = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UKWOnlineSubsystem::TickRoomHeartbeat),
			RoomHeartbeatIntervalSeconds);
	}

	if (bInDedicated)
	{
		SendRoomRegister();
	}
	else
	{
		SendRoomHeartbeatOnce();
	}

	UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Room heartbeat started id=%s name=%s endpoint=%s dedicated=%d phase=%s"),
		*ActiveRoomId, *ActiveRoomName, *ActiveEndpoint, bActiveDedicated ? 1 : 0, *ActivePhase);
}

void UKWOnlineSubsystem::SetActiveRoomName(const FString& InRoomName, const FString& InHostName)
{
	const FString CleanRoom = InRoomName.TrimStartAndEnd().Left(48);
	const FString CleanHost = InHostName.TrimStartAndEnd().Left(32);
	bool bChanged = false;
	if (!CleanRoom.IsEmpty() && ActiveRoomName != CleanRoom)
	{
		ActiveRoomName = CleanRoom;
		bChanged = true;
	}
	if (!CleanHost.IsEmpty() && ActiveRoomHostName != CleanHost)
	{
		ActiveRoomHostName = CleanHost;
		bChanged = true;
	}
	if (bChanged && bHeartbeatActive)
	{
		SendRoomHeartbeatOnce();
	}
}

void UKWOnlineSubsystem::UpdateRoomHeartbeatStats(int32 InPlayerCount, int32 InMaxPlayers, const FString& InPhase, int32 InTeamSize, int32 InKillLimit, const FString& InMapName)
{
	const FString CleanPhase = InPhase.TrimStartAndEnd().IsEmpty() ? ActivePhase : InPhase.TrimStartAndEnd().ToUpper();
	const int32 NewPlayerCount = FMath::Max(0, InPlayerCount);
	const int32 NewMaxPlayers = FMath::Max(2, InMaxPlayers);
	const int32 NewTeamSize = InTeamSize > 0 ? FMath::Clamp(InTeamSize, 1, 5) : ActiveTeamSize;
	const int32 NewKillLimit = InKillLimit > 0 ? FMath::Max(1, InKillLimit) : ActiveKillLimit;
	const FString CleanMap = InMapName.TrimStartAndEnd().IsEmpty() ? ActiveMapName : InMapName.TrimStartAndEnd();

	const bool bPhaseChanged = (CleanPhase != ActivePhase);
	const bool bMapChanged = (CleanMap != ActiveMapName);
	const bool bBecameEmpty = (NewPlayerCount == 0 && ActivePlayerCount > 0);
	const bool bStatsChanged = bPhaseChanged || bMapChanged || (NewPlayerCount != ActivePlayerCount) || (NewTeamSize != ActiveTeamSize) || (NewKillLimit != ActiveKillLimit);

	ActivePlayerCount = NewPlayerCount;
	ActiveMaxPlayers = NewMaxPlayers;
	ActivePhase = CleanPhase;
	ActiveTeamSize = NewTeamSize;
	ActiveKillLimit = NewKillLimit;
	ActiveMapName = CleanMap;

	if (bHeartbeatActive && bStatsChanged)
	{
		const double Now = FPlatformTime::Seconds();
		if (bPhaseChanged || bMapChanged || bBecameEmpty || (Now - LastHeartbeatSentTime) >= 1.5)
		{
			SendRoomHeartbeatOnce();
		}
	}
}

void UKWOnlineSubsystem::StopRoomHeartbeat(TFunction<void()> OnComplete)
{
	if (HeartbeatTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HeartbeatTicker);
		HeartbeatTicker.Reset();
	}

	const bool bWasActive = bHeartbeatActive;
	const FString RoomIdCopy = ActiveRoomId;

	bHeartbeatActive = false;
	ActiveRoomId.Reset();
	ActiveMatchId.Reset();
	ActiveEndpoint.Reset();

	if (bWasActive && !RoomIdCopy.IsEmpty())
	{
		SendRoomDelete(RoomIdCopy, MoveTemp(OnComplete));
	}
	else if (OnComplete)
	{
		OnComplete();
	}
}

void UKWOnlineSubsystem::HandleRoomClosedByRegistry(int32 StatusCode)
{
	if (HeartbeatTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HeartbeatTicker);
		HeartbeatTicker.Reset();
	}
	const bool bHadMatchId = !ActiveMatchId.IsEmpty();
	const bool bWasDedicated = bActiveDedicated;
	const FString ClosedRoomId = ActiveRoomId;
	bHeartbeatActive = false;
	ActiveRoomId.Reset();
	ActiveMatchId.Reset();
	ActiveEndpoint.Reset();

	UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Registry closed empty room %s (HTTP %d) — stopped heartbeat"), *ClosedRoomId, StatusCode);

	if (bWasDedicated && bHadMatchId && (IsRunningDedicatedServer() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"))))
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Exiting per-match dedicated server cleanly after HTTP %d"), StatusCode);
		FPlatformMisc::RequestExit(false);
	}
}

bool UKWOnlineSubsystem::TickRoomHeartbeat(float DeltaTime)
{
	if (!bHeartbeatActive)
	{
		return false;
	}
	SendRoomHeartbeatOnce();
	return true;
}

void UKWOnlineSubsystem::SendRoomRegister()
{
	if (!bHeartbeatActive || ActiveRoomId.IsEmpty() || IsEngineExitRequested())
	{
		return;
	}

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("roomId"), ActiveRoomId);
	if (!ActiveMatchId.IsEmpty())
	{
		BodyObj->SetStringField(TEXT("matchId"), ActiveMatchId);
	}
	BodyObj->SetStringField(TEXT("roomName"), ActiveRoomName);
	BodyObj->SetStringField(TEXT("hostName"), ActiveRoomHostName.IsEmpty() ? LocalPlayerName : ActiveRoomHostName);
	BodyObj->SetStringField(TEXT("connectEndpoint"), ActiveEndpoint);
	BodyObj->SetStringField(TEXT("mapName"), ActiveMapName);
	BodyObj->SetNumberField(TEXT("teamSize"), ActiveTeamSize);
	BodyObj->SetNumberField(TEXT("killLimit"), ActiveKillLimit);
	BodyObj->SetNumberField(TEXT("playerCount"), ActivePlayerCount);
	BodyObj->SetNumberField(TEXT("maxPlayers"), ActiveMaxPlayers);
	BodyObj->SetStringField(TEXT("phase"), ActivePhase);
	BodyObj->SetStringField(TEXT("hostClassId"), PendingClassId.ToString());
	BodyObj->SetNumberField(TEXT("protocolVersion"), OnlineProtocolVersion);
	BodyObj->SetBoolField(TEXT("isDedicated"), bActiveDedicated);
	BodyObj->SetBoolField(TEXT("fillBots"), bActiveFillBots);
	if (bActiveDedicated)
	{
		const FString AdvertisedRelay = ResolveWsRelayUrl(BuildDedicatedRelayRawUrl(ServerWsRelayPath, ActiveEndpoint));
		if (!AdvertisedRelay.IsEmpty())
		{
			BodyObj->SetStringField(TEXT("wsRelayUrl"), AdvertisedRelay);
		}
	}
	const FString RegisterRoomPass = GetAdvertisedRoomPassword();
	if (!RegisterRoomPass.IsEmpty())
	{
		BodyObj->SetStringField(TEXT("password"), RegisterRoomPass);
	}

	CancelHttpRequest(HeartbeatRequest);
	LastHeartbeatSentTime = FPlatformTime::Seconds();
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString Url = FString::Printf(TEXT("%s/api/rooms/register"), *ServerApiUrl);

	HeartbeatRequest = SendJsonHttpRequest(TEXT("POST"), Url, SerializeJsonObject(BodyObj), 6.0f,
		[WeakThis](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->HeartbeatRequest.Reset();
			if (bSucceeded && Code == 410 && Self->bHeartbeatActive)
			{
				Self->HandleRoomClosedByRegistry(Code);
			}
			else if (!bSucceeded || Code < 200 || Code >= 300)
			{
				UE_LOG(LogKachiWars, Verbose, TEXT("KWONLINE: room register HTTP %d"), Code);
			}
		});
}

void UKWOnlineSubsystem::SendRoomHeartbeatOnce()
{
	if (!bHeartbeatActive || ActiveRoomId.IsEmpty() || IsEngineExitRequested())
	{
		return;
	}

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("roomId"), ActiveRoomId);
	if (!ActiveMatchId.IsEmpty())
	{
		BodyObj->SetStringField(TEXT("matchId"), ActiveMatchId);
	}
	BodyObj->SetStringField(TEXT("roomName"), ActiveRoomName);
	BodyObj->SetStringField(TEXT("hostName"), ActiveRoomHostName.IsEmpty() ? LocalPlayerName : ActiveRoomHostName);
	BodyObj->SetStringField(TEXT("connectEndpoint"), ActiveEndpoint);
	BodyObj->SetStringField(TEXT("mapName"), ActiveMapName);
	BodyObj->SetNumberField(TEXT("teamSize"), ActiveTeamSize);
	BodyObj->SetNumberField(TEXT("killLimit"), ActiveKillLimit);
	BodyObj->SetNumberField(TEXT("playerCount"), ActivePlayerCount);
	BodyObj->SetNumberField(TEXT("maxPlayers"), ActiveMaxPlayers);
	BodyObj->SetStringField(TEXT("phase"), ActivePhase);
	BodyObj->SetBoolField(TEXT("isDedicated"), bActiveDedicated);
	BodyObj->SetBoolField(TEXT("fillBots"), bActiveFillBots);
	BodyObj->SetNumberField(TEXT("protocolVersion"), OnlineProtocolVersion);
	if (bActiveDedicated)
	{
		const FString AdvertisedRelay = ResolveWsRelayUrl(BuildDedicatedRelayRawUrl(ServerWsRelayPath, ActiveEndpoint));
		if (!AdvertisedRelay.IsEmpty())
		{
			BodyObj->SetStringField(TEXT("wsRelayUrl"), AdvertisedRelay);
		}
	}
	// Every heartbeat repeats the password so a restarted lobby server re-learns the lock
	const FString HeartbeatRoomPass = GetAdvertisedRoomPassword();
	if (!HeartbeatRoomPass.IsEmpty())
	{
		BodyObj->SetStringField(TEXT("password"), HeartbeatRoomPass);
	}

	CancelHttpRequest(HeartbeatRequest);
	LastHeartbeatSentTime = FPlatformTime::Seconds();
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	const FString Url = FString::Printf(TEXT("%s/api/rooms/%s/heartbeat"), *ServerApiUrl, *ActiveRoomId);

	HeartbeatRequest = SendJsonHttpRequest(TEXT("PUT"), Url, SerializeJsonObject(BodyObj), 6.0f,
		[WeakThis](bool bSucceeded, int32 Code, const FString& Body)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->HeartbeatRequest.Reset();
			if (bSucceeded && Code == 410 && Self->bHeartbeatActive)
			{
				// Lobby server explicitly closed this room because no playing accounts remained — do not resurrect.
				Self->HandleRoomClosedByRegistry(Code);
			}
			else if (bSucceeded && Code == 404 && Self->bHeartbeatActive)
			{
				// Registry server restarted or pruned the room — re-register automatically
				Self->SendRoomRegister();
			}
		});
}

void UKWOnlineSubsystem::SendRoomDelete(const FString& RoomIdToDelete, TFunction<void()> OnComplete)
{
	if (RoomIdToDelete.IsEmpty())
	{
		if (OnComplete) { OnComplete(); }
		return;
	}
#if PLATFORM_WASM
	if (IsEngineExitRequested())
	{
		if (OnComplete) { OnComplete(); }
		return;
	}
#else
	if (IsEngineExitRequested() && !FModuleManager::Get().IsModuleLoaded(TEXT("HTTP")))
	{
		if (OnComplete) { OnComplete(); }
		return;
	}
#endif

	const FString Url = FString::Printf(TEXT("%s/api/rooms/%s"), *ServerApiUrl, *RoomIdToDelete);
	FKWHttpCallback Cb;
	if (OnComplete)
	{
		TSharedRef<TFunction<void()>> SharedDone = MakeShared<TFunction<void()>>(MoveTemp(OnComplete));
		Cb = [SharedDone](bool, int32, const FString&)
		{
			if (*SharedDone)
			{
				(*SharedDone)();
			}
		};
	}
	SendJsonHttpRequest(TEXT("DELETE"), Url, FString(), 4.0f, MoveTemp(Cb));
}

void UKWOnlineSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (!bOnlineSessionActive && !bIsConnecting)
	{
		return;
	}

	bIsConnecting = false;
	bOnlineSessionActive = false;
	bReturnToOnlineTab = true;

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UKWLanSubsystem* Lan = GI->GetSubsystem<UKWLanSubsystem>())
		{
			Lan->bReturnToLanTab = false;
		}
	}

	// PreLogin of a password-locked room (AKWGameMode) rejected the room pass: retrying the same pass is pointless
	if (ErrorString.Contains(TEXT("Wrong room password"), ESearchCase::IgnoreCase))
	{
		bHasActiveReconnectSession = false;
		LastRoomPass.Reset();
		SetStatus(TEXT("Wrong room password."), true);
		return;
	}

	FString Friendly;
	switch (FailureType)
	{
	case ENetworkFailure::NetChecksumMismatch:
		bHasActiveReconnectSession = false;
		Friendly = TEXT("BUILD MISMATCH with Online Server — update Kachi Wars to the matching build!");
		break;
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer:
		bHasActiveReconnectSession = false;
		Friendly = TEXT("VERSION MISMATCH with Online Server — update Kachi Wars to the latest release.");
		break;
	case ENetworkFailure::ConnectionTimeout:
	case ENetworkFailure::PendingConnectionFailure:
		// Keep bHasActiveReconnectSession = true so user can 1-click RECONNECT
		Friendly = FString::Printf(TEXT("TIMED OUT joining %s — click RECONNECT to retry."), *LastOnlineEndpoint);
		break;
	case ENetworkFailure::ConnectionLost:
		// Keep bHasActiveReconnectSession = true so user can 1-click RECONNECT to their exact hero
		Friendly = TEXT("DISCONNECTED from Online Server — click RECONNECT to rejoin your hero!");
		break;
	default:
		Friendly = FString::Printf(TEXT("Online connection failed (%s): %s — click RECONNECT to retry."),
			ENetworkFailure::ToString(FailureType), *ErrorString.Left(96));
		break;
	}

	SetStatus(Friendly, true);
}

void UKWOnlineSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (!bOnlineSessionActive && !bIsConnecting)
	{
		return;
	}

	bIsConnecting = false;
	bOnlineSessionActive = false;
	bReturnToOnlineTab = true;

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UKWLanSubsystem* Lan = GI->GetSubsystem<UKWLanSubsystem>())
		{
			Lan->bReturnToLanTab = false;
		}
	}

	if (ErrorString.Contains(TEXT("Wrong room password"), ESearchCase::IgnoreCase))
	{
		bHasActiveReconnectSession = false;
		LastRoomPass.Reset();
		SetStatus(TEXT("Wrong room password."), true);
		return;
	}

	SetStatus(FString::Printf(TEXT("Online travel failed (%s): %s — click RECONNECT to retry."),
		ETravelFailure::ToString(FailureType), *ErrorString.Left(96)), true);
}

#if !UE_BUILD_SHIPPING
// Test hook: kw.JoinRoom <endpoint> [wsRelayUrl] — joins through JoinOnlineMatch as a spectator, the same path as the
// Online tab (e.g. -ExecCmds="kw.JoinRoom game.pcworth.com:7777 wss://www.pcworth.com/kachiwar/udp?to=127.0.0.1%3A7777").
static FAutoConsoleCommandWithWorldAndArgs GKWJoinRoomCmd(TEXT("kw.JoinRoom"),
	TEXT("kw.JoinRoom <endpoint> [wsRelayUrl]: join an online room as a spectator (test)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		UKWOnlineSubsystem* Online = PC && PC->GetGameInstance() ? PC->GetGameInstance()->GetSubsystem<UKWOnlineSubsystem>() : nullptr;
		if (!Online || Args.Num() < 1)
		{
			UE_LOG(LogKachiWars, Warning, TEXT("kw.JoinRoom: no player / online subsystem / endpoint"));
			return;
		}
		const bool bOk = Online->JoinOnlineMatch(PC, Args[0], FName(TEXT("kachi")), 2, TEXT("Relay test"), Args.Num() > 1 ? Args[1] : FString());
		UE_LOG(LogKachiWars, Display, TEXT("kw.JoinRoom %s -> %d"), *Args[0], bOk ? 1 : 0);
	}));
#endif
