// Copyright Kachi Wars. All Rights Reserved.
// Desktop (Windows / Linux / Mac) client bridge to the online server's WebSocket-to-UDP relay
// (wss://.../kachiwar/udp?to=ip:port, the same relay the browser build uses).
//
// Why: the Windows game joined matches over raw UDP to game.pcworth.com:7777, which networks that block or don't
// forward UDP 7777 (the office firewall, many company / school / hotel networks) silently drop: the lobby (HTTPS)
// worked, then the join timed out after 20 s. Through the relay the game traffic rides HTTPS port 443 instead.
//
// How: a local UDP socket on 127.0.0.1:<free port>; the game ClientTravels to it as if it were the match server.
// Every datagram from the game goes out as one binary WebSocket message, every message back is sent to the game
// as one datagram (the relay's framing: 1 UDP datagram === 1 binary message).
#pragma once

#include "CoreMinimal.h"

#if !PLATFORM_WASM

class IWebSocket;
class FSocket;
class FInternetAddr;

class FKWWsUdpBridge : public TSharedFromThis<FKWWsUdpBridge>
{
public:
	~FKWWsUdpBridge();
	/** Opens the local socket and the relay; returns the local port to travel to (0 on failure). Restarts if running. */
	int32 Start(const FString& RelayUrl);
	void Stop();
	bool IsRunning() const { return LocalSocket != nullptr; }

private:
	bool Tick(float DeltaTime);
	void ForwardToGame(const uint8* Data, int32 Size);

	TSharedPtr<IWebSocket> Ws;
	FSocket* LocalSocket = nullptr;
	TSharedPtr<FInternetAddr> GameAddr;   // where the game's own UDP socket sent from (learned from its first packet)
	TArray<TArray<uint8>> PendingToRelay; // packets sent before the relay finished connecting
	TArray<uint8> Partial;                // a WebSocket message arriving in fragments
	FTSTicker::FDelegateHandle TickHandle;
	FString Url;
	bool bConnected = false;
	double StartedAt = 0.0;
	int64 SentPackets = 0, ReceivedPackets = 0;
};

#endif
