#include "KWLanSubsystem.h"
#include "KWOnlineSubsystem.h"
#include "KachiWars.h"

#if !defined(PLATFORM_WASM)
#define PLATFORM_WASM 0
#endif

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#if !PLATFORM_WASM
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "Common/UdpSocketBuilder.h"
#include "IPAddress.h"
#endif
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"

#if !PLATFORM_WASM
namespace
{
	bool IsPrivate172(const FString& Ip)
	{
		if (!Ip.StartsWith(TEXT("172."))) return false;
		TArray<FString> Octets;
		Ip.ParseIntoArray(Octets, TEXT("."), false);
		if (Octets.Num() != 4) return false;
		const int32 Second = FCString::Atoi(*Octets[1]);
		return Second >= 16 && Second <= 31;
	}

	/** Rank candidate LAN IPv4 addresses so real Wi-Fi/Ethernet (192.168.*, 10.*) beat Windows WSL/Hyper-V/Docker virtual switches (172.16-31.*.1). */
	int32 ScoreLanIPv4(const FString& S)
	{
		if (S.IsEmpty() || S.StartsWith(TEXT("127.")) || S.StartsWith(TEXT("0.")) || S.StartsWith(TEXT("169.254.")))
		{
			return -1;
		}
		if (S.StartsWith(TEXT("192.168.")))
		{
			// Avoid typical virtual host-only .56.1 / .137.1 if another 192.168.* exists, but keep 192.168.* top tier
			return S.EndsWith(TEXT(".1")) ? 90 : 100;
		}
		if (S.StartsWith(TEXT("10.")))
		{
			return S.EndsWith(TEXT(".1")) ? 75 : 85;
		}
		if (IsPrivate172(S))
		{
			// Windows WSL / Hyper-V / Docker default switches almost always end in .1 (e.g. 172.21.144.1, 172.23.80.1)
			return S.EndsWith(TEXT(".1")) ? 10 : 60;
		}
		// Tailscale (100.64-127.*) or other routable interface as fallback
		if (S.StartsWith(TEXT("100.")))
		{
			return 40;
		}
		return 30;
	}

	FString ComputeSlash24Broadcast(const FString& Ip)
	{
		TArray<FString> Octets;
		Ip.ParseIntoArray(Octets, TEXT("."), false);
		if (Octets.Num() != 4) return FString();
		return FString::Printf(TEXT("%s.%s.%s.255"), *Octets[0], *Octets[1], *Octets[2]);
	}
}
#endif // !PLATFORM_WASM

bool UKWLanSubsystem::IsLanSupportedOnPlatform()
{
#if PLATFORM_WASM
	return false;
#else
	return true;
#endif
}

UKWLanSubsystem* UKWLanSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UKWLanSubsystem>() : nullptr;
}

void UKWLanSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	HostName = FPlatformProcess::ComputerName();
	if (HostName.IsEmpty())
	{
		HostName = TEXT("KachiArena");
	}
	// Strip delimiter characters so UDP packet parsing stays clean
	HostName.ReplaceInline(TEXT("|"), TEXT("-"));
	HostName.ReplaceInline(TEXT("\n"), TEXT(""));
	HostName.ReplaceInline(TEXT("\r"), TEXT(""));
	CachedLocalIp = GetLocalIPv4();
	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UKWLanSubsystem::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UKWLanSubsystem::HandleTravelFailure);
	}
}

void UKWLanSubsystem::Deinitialize()
{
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
	StopHostBeacon();
	StopDiscovery();
	Super::Deinitialize();
}

void UKWLanSubsystem::NotifyEnteredMainMenu()
{
	bIsConnecting = false;
}

void UKWLanSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	bIsConnecting = false;
	bReturnToLanTab = true;
	FString Friendly;
	switch (FailureType)
	{
	case ENetworkFailure::NetChecksumMismatch:
		Friendly = TEXT("BUILD MISMATCH with Host — update Mac & Windows to the exact same KachiWars build!");
		break;
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer:
		Friendly = TEXT("VERSION MISMATCH with Host — rebuild both Mac & Windows from the same project.");
		break;
	case ENetworkFailure::ConnectionTimeout:
	case ENetworkFailure::PendingConnectionFailure:
		Friendly = FString::Printf(TEXT("TIMED OUT joining %s — check Host is in LAN Lobby, same Wi-Fi, & UDP 7777 open."), *LastJoinAddress);
		break;
	case ENetworkFailure::ConnectionLost:
		Friendly = TEXT("DISCONNECTED from LAN Host.");
		break;
	default:
		Friendly = FString::Printf(TEXT("LAN join failed (%s): %s"), ENetworkFailure::ToString(FailureType), *ErrorString.Left(96));
		break;
	}
	SetStatus(Friendly, true);
}

void UKWLanSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	bIsConnecting = false;
	bReturnToLanTab = true;
	SetStatus(FString::Printf(TEXT("LAN travel failed (%s): %s"), ETravelFailure::ToString(FailureType), *ErrorString.Left(96)), true);
}

FString UKWLanSubsystem::GetLocalIPv4() const
{
#if PLATFORM_WASM
	return TEXT("127.0.0.1");
#else
	const double Now = FPlatformTime::Seconds();
	if (!CachedLocalIp.IsEmpty() && (Now - CachedLocalIpTime) < 10.0)
	{
		return CachedLocalIp;
	}
	FString BestIp;
	int32 BestScore = -1;
	if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
	{
		TArray<TSharedPtr<FInternetAddr>> Addrs;
		if (SS->GetLocalAdapterAddresses(Addrs))
		{
			for (const TSharedPtr<FInternetAddr>& Addr : Addrs)
			{
				if (!Addr.IsValid()) continue;
				const FString S = Addr->ToString(false);
				const int32 Score = ScoreLanIPv4(S);
				if (Score > BestScore)
				{
					BestScore = Score;
					BestIp = S;
				}
			}
		}
		if (BestIp.IsEmpty())
		{
			bool bCanBindAll = false;
			TSharedRef<FInternetAddr> HostAddr = SS->GetLocalHostAddr(*GLog, bCanBindAll);
			const FString S = HostAddr->ToString(false);
			if (ScoreLanIPv4(S) >= 0)
			{
				BestIp = S;
			}
		}
	}
	CachedLocalIp = BestIp.IsEmpty() ? TEXT("127.0.0.1") : BestIp;
	CachedLocalIpTime = Now;
	return CachedLocalIp;
#endif
}

void UKWLanSubsystem::SetStatus(const FString& Msg, bool bIsError)
{
	LastStatusMessage = Msg;
	LastStatusTime = FPlatformTime::Seconds();
	bLastStatusIsError = bIsError;
	if (bIsError)
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KWLAN ERROR: %s"), *Msg);
	}
	else
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWLAN: %s"), *Msg);
	}
}

void UKWLanSubsystem::HostLanMatch(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize, int32 PreferredTeam, bool bOpenRoomLobby, bool bFillBots)
{
#if PLATFORM_WASM
	SetStatus(TEXT("LAN listen hosting is not supported in Web/Wasm builds — use the ONLINE tab to host on a Dedicated Server."), true);
	return;
#else
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W)
	{
		return;
	}
	StopDiscovery();
	PendingClassId = ClassId;
	PendingPreferredTeam = PreferredTeam;
	StartHostBeacon(TeamSize, KillLimit, ClassId, bOpenRoomLobby ? TEXT("LOBBY") : TEXT("ACTIVE"));
	UGameplayStatics::SetGamePaused(W, false);

	const FString Level = UGameplayStatics::GetCurrentLevelName(W, true);
	const FString TeamStr = PreferredTeam == 0 ? TEXT("red") : (PreferredTeam == 1 ? TEXT("blue") : TEXT("auto"));
	FString SafeName = HostName;
	if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(W))
	{
		if (!Online->GetLocalPlayerName().IsEmpty())
		{
			SafeName = Online->GetLocalPlayerName();
		}
	}
	SafeName.ReplaceInline(TEXT("?"), TEXT(""));
	SafeName.ReplaceInline(TEXT(" "), TEXT("_"));
	const FString Opts = FString::Printf(TEXT("listen?KWNoMenu=1?KWLan=1%s?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWFillBots=%d?KWTeam=%s?KWName=%s"),
		bOpenRoomLobby ? TEXT("?KWLobby=1") : TEXT(""),
		*ClassId.ToString(), FMath::Max(1, KillLimit), FMath::Clamp(TeamSize, 1, 5), bFillBots ? 1 : 0, *TeamStr, *SafeName);
	SetStatus(FString::Printf(TEXT("%s on %s:%d..."), bOpenRoomLobby ? TEXT("Creating LAN Lobby") : TEXT("Hosting LAN"), *GetLocalIPv4(), GamePort));
	UGameplayStatics::OpenLevel(W, FName(*Level), true, Opts);
#endif
}

void UKWLanSubsystem::StartHostBeacon(int32 InTeamSize, int32 InKillLimit, FName InHostClass, const FString& InitialPhase)
{
#if PLATFORM_WASM
	bHostingBeacon = false;
	return;
#else
	HostTeamSize = FMath::Clamp(InTeamSize, 1, 5);
	HostKillLimit = FMath::Max(1, InKillLimit);
	HostClassId = InHostClass;
	HostPlayerCount = 1;
	HostMaxPlayers = HostTeamSize * 2;
	HostPhase = InitialPhase.IsEmpty() ? TEXT("ACTIVE") : InitialPhase;
	CachedLocalIp = GetLocalIPv4();

	if (!SendSocket)
	{
		SendSocket = FUdpSocketBuilder(TEXT("KWLanBeaconSend"))
			.AsNonBlocking()
			.AsReusable()
			.WithBroadcast()
			.Build();
	}
	bHostingBeacon = true;
	if (!BeaconTicker.IsValid())
	{
		BeaconTicker = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UKWLanSubsystem::TickHostBeacon), 1.0f);
	}
	SendBeaconOnce();
	UE_LOG(LogKachiWars, Display, TEXT("KWLAN: host beacon started (%s:%d, %dv%d, kills=%d)"),
		*CachedLocalIp, GamePort, HostTeamSize, HostTeamSize, HostKillLimit);
#endif
}

void UKWLanSubsystem::UpdateHostBeaconStats(int32 InPlayerCount, int32 InMaxPlayers, const FString& InPhase, int32 InTeamSize, int32 InKillLimit)
{
	HostPlayerCount = FMath::Max(0, InPlayerCount);
	HostMaxPlayers = FMath::Max(2, InMaxPlayers);
	HostPhase = InPhase;
	if (InTeamSize > 0) HostTeamSize = FMath::Clamp(InTeamSize, 1, 5);
	if (InKillLimit > 0) HostKillLimit = FMath::Max(1, InKillLimit);
}

void UKWLanSubsystem::StopHostBeacon()
{
	bHostingBeacon = false;
	if (BeaconTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(BeaconTicker);
		BeaconTicker.Reset();
	}
#if !PLATFORM_WASM
	if (SendSocket)
	{
		if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			SendSocket->Close();
			SS->DestroySocket(SendSocket);
		}
		SendSocket = nullptr;
	}
#endif
}

bool UKWLanSubsystem::TickHostBeacon(float DeltaTime)
{
	if (!bHostingBeacon)
	{
		return false;
	}
	SendBeaconOnce();
	return true;
}

void UKWLanSubsystem::SendBeaconOnce()
{
#if !PLATFORM_WASM
	if (!SendSocket)
	{
		return;
	}
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		return;
	}
	FString BeaconName = HostName;
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UKWOnlineSubsystem* Online = GI->GetSubsystem<UKWOnlineSubsystem>())
		{
			if (!Online->GetLocalPlayerName().IsEmpty())
			{
				BeaconName = Online->GetLocalPlayerName();
			}
		}
	}
	BeaconName.ReplaceInline(TEXT("|"), TEXT("-"));
	BeaconName.ReplaceInline(TEXT("\n"), TEXT(""));
	BeaconName.ReplaceInline(TEXT("\r"), TEXT(""));
	const FString Payload = FString::Printf(TEXT("KWLAN1|%s|%s|%d|%d|%d|%d|%d|%s|%s|%d"),
		*BeaconName, *CachedLocalIp, GamePort, HostTeamSize, HostKillLimit, HostPlayerCount, HostMaxPlayers, *HostPhase, *HostClassId.ToString(), LanProtocolVersion);
	FTCHARToUTF8 Utf8(*Payload);

	TSet<FString> Targets;
	Targets.Add(TEXT("255.255.255.255"));
	Targets.Add(TEXT("127.0.0.1"));

	// Send directed /24 subnet broadcasts on every active LAN adapter (fixes multi-homed Windows WSL/Hyper-V & macOS en0!)
	TArray<TSharedPtr<FInternetAddr>> LocalAddrs;
	if (SS->GetLocalAdapterAddresses(LocalAddrs))
	{
		for (const TSharedPtr<FInternetAddr>& Local : LocalAddrs)
		{
			if (!Local.IsValid()) continue;
			const FString IpStr = Local->ToString(false);
			if (ScoreLanIPv4(IpStr) >= 30)
			{
				const FString Bcast = ComputeSlash24Broadcast(IpStr);
				if (!Bcast.IsEmpty())
				{
					Targets.Add(Bcast);
				}
			}
		}
	}
	else if (!CachedLocalIp.IsEmpty() && CachedLocalIp != TEXT("127.0.0.1"))
	{
		const FString Bcast = ComputeSlash24Broadcast(CachedLocalIp);
		if (!Bcast.IsEmpty())
		{
			Targets.Add(Bcast);
		}
	}

	for (const FString& DestIp : Targets)
	{
		TSharedRef<FInternetAddr> Addr = SS->CreateInternetAddr();
		bool bValid = false;
		Addr->SetIp(*DestIp, bValid);
		Addr->SetPort(DiscoveryPort);
		if (bValid)
		{
			int32 Sent = 0;
			SendSocket->SendTo(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), Sent, *Addr);
		}
	}
#endif
}

void UKWLanSubsystem::StartDiscovery()
{
#if !PLATFORM_WASM
	if (ListenSocket)
	{
		return;
	}
	ListenSocket = FUdpSocketBuilder(TEXT("KWLanDiscoveryListen"))
		.AsNonBlocking()
		.AsReusable()
		.WithBroadcast()
		.BoundToPort(DiscoveryPort)
		.WithReceiveBufferSize(65536)
		.Build();
	if (ListenSocket)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWLAN: listening for LAN rooms on UDP port %d"), DiscoveryPort);
	}
#endif
}

void UKWLanSubsystem::StopDiscovery()
{
#if !PLATFORM_WASM
	if (ListenSocket)
	{
		if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			ListenSocket->Close();
			SS->DestroySocket(ListenSocket);
		}
		ListenSocket = nullptr;
	}
#endif
	DiscoveredServers.Reset();
}

void UKWLanSubsystem::PollDiscovery()
{
#if PLATFORM_WASM
	DiscoveredServers.Reset();
	return;
#else
	if (!ListenSocket)
	{
		StartDiscovery();
	}
	const double Now = FPlatformTime::Seconds();
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (ListenSocket && SS)
	{
		uint32 Pending = 0;
		TSharedRef<FInternetAddr> Sender = SS->CreateInternetAddr();
		uint8 Buf[1024];
		int32 Loops = 0;
		while (ListenSocket->HasPendingData(Pending) && ++Loops < 32)
		{
			int32 Read = 0;
			if (!ListenSocket->RecvFrom(Buf, sizeof(Buf) - 1, Read, *Sender) || Read <= 0)
			{
				break;
			}
			Buf[Read] = 0;
			const FString Msg = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Buf)));
			TArray<FString> Parts;
			Msg.ParseIntoArray(Parts, TEXT("|"), false);
			if (Parts.Num() < 10 || Parts[0] != TEXT("KWLAN1"))
			{
				continue;
			}
			FKWLanServerInfo Info;
			Info.HostName = Parts[1];
			// Prefer the actual UDP sender address (works across LAN routers AND localhost 127.0.0.1)
			const FString SenderIp = Sender->ToString(false);
			Info.Address = (!SenderIp.IsEmpty() && SenderIp != TEXT("0.0.0.0")) ? SenderIp : Parts[2];
			Info.Port = FCString::Atoi(*Parts[3]);
			if (Info.Port <= 0) Info.Port = GamePort;
			Info.TeamSize = FMath::Clamp(FCString::Atoi(*Parts[4]), 1, 5);
			Info.KillLimit = FMath::Max(1, FCString::Atoi(*Parts[5]));
			Info.PlayerCount = FMath::Max(1, FCString::Atoi(*Parts[6]));
			Info.MaxPlayers = FMath::Max(2, FCString::Atoi(*Parts[7]));
			Info.Phase = Parts[8];
			Info.HostClassId = FName(*Parts[9]);
			Info.ProtocolVersion = Parts.Num() >= 11 ? FCString::Atoi(*Parts[10]) : 1;
			Info.LastSeenTime = Now;

			// Deduplicate by HostName + Port (since host sends both 255.255.255.255 and 127.0.0.1 on the same machine)
			int32 ExistingIdx = INDEX_NONE;
			for (int32 I = 0; I < DiscoveredServers.Num(); ++I)
			{
				if (DiscoveredServers[I].HostName == Info.HostName && DiscoveredServers[I].Port == Info.Port)
				{
					ExistingIdx = I;
					break;
				}
			}
			if (ExistingIdx != INDEX_NONE)
			{
				// Prefer non-loopback LAN IP if we already have one unless sender is non-loopback
				if (Info.Address == TEXT("127.0.0.1") && DiscoveredServers[ExistingIdx].Address != TEXT("127.0.0.1"))
				{
					Info.Address = DiscoveredServers[ExistingIdx].Address;
				}
				DiscoveredServers[ExistingIdx] = Info;
			}
			else
			{
				DiscoveredServers.Add(Info);
			}
		}
	}

	// Prune hosts that haven't beaconed for 4.5 seconds
	DiscoveredServers.RemoveAll([Now](const FKWLanServerInfo& S) { return (Now - S.LastSeenTime) > 4.5; });
#endif
}

bool UKWLanSubsystem::JoinLanMatch(APlayerController* PC, const FString& AddressOrEndpoint, FName ClassId, int32 PreferredTeam)
{
#if PLATFORM_WASM
	SetStatus(TEXT("Raw UDP LAN join is not supported in Web/Wasm builds — use the ONLINE tab instead."), true);
	return false;
#else
	if (!PC)
	{
		return false;
	}
	FString Addr = AddressOrEndpoint.TrimStartAndEnd();
	Addr.RemoveFromStart(TEXT("http://"), ESearchCase::IgnoreCase);
	Addr.RemoveFromStart(TEXT("https://"), ESearchCase::IgnoreCase);
	Addr.ReplaceInline(TEXT(" "), TEXT(""));
	if (Addr.Equals(TEXT("localhost"), ESearchCase::IgnoreCase))
	{
		Addr = TEXT("127.0.0.1");
	}
	if (Addr.IsEmpty())
	{
		SetStatus(TEXT("Enter a LAN IP address (e.g. 192.168.1.10 or 127.0.0.1)"), true);
		return false;
	}
	LastJoinAddress = Addr;
	PendingClassId = ClassId;
	PendingPreferredTeam = PreferredTeam;
	bReturnToLanTab = false;
	bIsConnecting = true;
	StopHostBeacon();
	StopDiscovery();

	if (!Addr.Contains(TEXT(":")))
	{
		Addr = FString::Printf(TEXT("%s:%d"), *Addr, GamePort);
	}
	const bool bSpectate = (PreferredTeam == 2);
	const FString TeamStr = bSpectate ? TEXT("spectator") : (PreferredTeam == 0 ? TEXT("red") : (PreferredTeam == 1 ? TEXT("blue") : TEXT("auto")));
	FString SafeName = HostName;
	if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(PC))
	{
		if (!Online->GetLocalPlayerName().IsEmpty())
		{
			SafeName = Online->GetLocalPlayerName();
		}
	}
	SafeName.ReplaceInline(TEXT("?"), TEXT(""));
	SafeName.ReplaceInline(TEXT(" "), TEXT("_"));
	const FString Url = bSpectate
		? FString::Printf(TEXT("%s?KWTeam=spectator?KWSpectator=1?KWName=%s"), *Addr, *SafeName)
		: FString::Printf(TEXT("%s?KWPlayerClass=%s?KWTeam=%s?KWName=%s"), *Addr, *ClassId.ToString(), *TeamStr, *SafeName);
	SetStatus(FString::Printf(TEXT("%s %s..."), bSpectate ? TEXT("Spectating") : TEXT("Connecting to"), *Addr));
	PC->ClientTravel(Url, ETravelType::TRAVEL_Absolute);
	return true;
#endif
}

bool UKWLanSubsystem::SpectateLanMatch(APlayerController* PC, const FString& AddressOrEndpoint)
{
	return JoinLanMatch(PC, AddressOrEndpoint, PendingClassId, 2);
}

void UKWLanSubsystem::ReturnToLocalMainMenu(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W)
	{
		return;
	}
	StopHostBeacon();
	UGameplayStatics::SetGamePaused(W, false);
	const FString Opts = FString::Printf(TEXT("KWMenu=1?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d"),
		*ClassId.ToString(), FMath::Max(1, KillLimit), FMath::Clamp(TeamSize, 1, 5));
	UGameplayStatics::OpenLevel(W, FName(TEXT("/Game/KachiWars/Maps/L_Arena")), true, Opts);
}
