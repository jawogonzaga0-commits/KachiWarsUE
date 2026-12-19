// Copyright Kachi Wars. All Rights Reserved.
#include "KWWsUdpBridge.h"

#if !PLATFORM_WASM

#include "KachiWars.h"
#include "IWebSocket.h"
#include "WebSocketsModule.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "Containers/Ticker.h"
#include "Modules/ModuleManager.h"
#include "PlatformHttp.h"

FKWWsUdpBridge::~FKWWsUdpBridge()
{
	Stop();
}

int32 FKWWsUdpBridge::Start(const FString& RelayUrl)
{
	Stop();
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS || RelayUrl.IsEmpty())
	{
		return 0;
	}
	LocalSocket = SS->CreateSocket(NAME_DGram, TEXT("KWWsUdpBridge"), FNetworkProtocolTypes::IPv4);
	if (!LocalSocket)
	{
		return 0;
	}
	TSharedRef<FInternetAddr> Bind = SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	bool bValid = false;
	Bind->SetIp(TEXT("127.0.0.1"), bValid);
	Bind->SetPort(0);
	LocalSocket->SetNonBlocking(true);
	int32 Actual = 0;
	LocalSocket->SetReceiveBufferSize(262144, Actual);
	LocalSocket->SetSendBufferSize(262144, Actual);
	if (!LocalSocket->Bind(*Bind))
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KWRelay: could not open a local UDP port"));
		Stop();
		return 0;
	}
	const int32 LocalPort = LocalSocket->GetPortNo();

	Url = RelayUrl;
	StartedAt = FPlatformTime::Seconds();
	FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));
	// a User-Agent like the game's lobby HTTP calls: Cloudflare in front of the website answers a WebSocket upgrade
	// without one with a bot challenge (403), which is what a bare libwebsockets client sends
	TMap<FString, FString> Headers;
	Headers.Add(TEXT("User-Agent"), FPlatformHttp::GetDefaultUserAgent());
	Ws = FWebSocketsModule::Get().CreateWebSocket(Url, TEXT(""), Headers);
	TWeakPtr<FKWWsUdpBridge> Weak = AsShared();
	Ws->OnConnected().AddLambda([Weak]()
	{
		if (TSharedPtr<FKWWsUdpBridge> Self = Weak.Pin())
		{
			Self->bConnected = true;
			UE_LOG(LogKachiWars, Display, TEXT("KWRelay: connected in %.0f ms (%s), %d packets waiting"),
				(FPlatformTime::Seconds() - Self->StartedAt) * 1000.0, *Self->Url, Self->PendingToRelay.Num());
			for (const TArray<uint8>& P : Self->PendingToRelay)
			{
				Self->Ws->Send(P.GetData(), P.Num(), true);
			}
			Self->PendingToRelay.Reset();
		}
	});
	Ws->OnConnectionError().AddLambda([Weak](const FString& Error)
	{
		if (TSharedPtr<FKWWsUdpBridge> Self = Weak.Pin())
		{
			UE_LOG(LogKachiWars, Warning, TEXT("KWRelay: connection failed: %s (%s)"), *Error, *Self->Url);
			Self->bConnected = false;
		}
	});
	Ws->OnClosed().AddLambda([Weak](int32 Code, const FString& Reason, bool bClean)
	{
		if (TSharedPtr<FKWWsUdpBridge> Self = Weak.Pin())
		{
			UE_LOG(LogKachiWars, Display, TEXT("KWRelay: closed %d %s (sent %lld, received %lld packets)"),
				Code, *Reason, Self->SentPackets, Self->ReceivedPackets);
			Self->bConnected = false;
		}
	});
	Ws->OnRawMessage().AddLambda([Weak](const void* Data, SIZE_T Size, SIZE_T BytesRemaining)
	{
		if (TSharedPtr<FKWWsUdpBridge> Self = Weak.Pin())
		{
			if (BytesRemaining == 0 && Self->Partial.Num() == 0)
			{
				Self->ForwardToGame(static_cast<const uint8*>(Data), int32(Size));
				return;
			}
			Self->Partial.Append(static_cast<const uint8*>(Data), int32(Size));
			if (BytesRemaining == 0)
			{
				Self->ForwardToGame(Self->Partial.GetData(), Self->Partial.Num());
				Self->Partial.Reset();
			}
		}
	});
	Ws->Connect();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FKWWsUdpBridge::Tick), 0.f);
	UE_LOG(LogKachiWars, Display, TEXT("KWRelay: game traffic via %s on local port %d"), *Url, LocalPort);
	return LocalPort;
}

void FKWWsUdpBridge::Stop()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
	if (Ws.IsValid())
	{
		Ws->OnConnected().Clear();
		Ws->OnConnectionError().Clear();
		Ws->OnClosed().Clear();
		Ws->OnRawMessage().Clear();
		if (Ws->IsConnected())
		{
			Ws->Close();
		}
		Ws.Reset();
	}
	if (LocalSocket)
	{
		LocalSocket->Close();
		if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			SS->DestroySocket(LocalSocket);
		}
		LocalSocket = nullptr;
	}
	GameAddr.Reset();
	PendingToRelay.Reset();
	Partial.Reset();
	bConnected = false;
	SentPackets = ReceivedPackets = 0;
}

void FKWWsUdpBridge::ForwardToGame(const uint8* Data, int32 Size)
{
	if (!LocalSocket || !GameAddr.IsValid() || Size <= 0)
	{
		return;
	}
	int32 Sent = 0;
	LocalSocket->SendTo(Data, Size, Sent, *GameAddr);
	++ReceivedPackets;
}

bool FKWWsUdpBridge::Tick(float)
{
	if (!LocalSocket)
	{
		return false;
	}
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	TSharedRef<FInternetAddr> From = SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	uint8 Buf[2048];
	int32 Read = 0;
	// drain everything the game sent this frame
	for (int32 Guard = 0; Guard < 512 && LocalSocket->RecvFrom(Buf, sizeof(Buf), Read, *From); ++Guard)
	{
		if (Read <= 0)
		{
			break;
		}
		if (!GameAddr.IsValid() || !GameAddr->CompareEndpoints(*From))
		{
			GameAddr = From->Clone();
			From = SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
		}
		if (bConnected && Ws.IsValid())
		{
			Ws->Send(Buf, Read, true);
			++SentPackets;
		}
		else if (PendingToRelay.Num() < 64)
		{
			PendingToRelay.Emplace(Buf, Read);
		}
	}
	return true;
}

#endif
