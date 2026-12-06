#include "KWLanSubsystem.h"
#include "KachiWars.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "Common/UdpSocketBuilder.h"
#include "IPAddress.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"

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
}

void UKWLanSubsystem::Deinitialize()
{
	StopHostBeacon();
	StopDiscovery();
	Super::Deinitialize();
}

FString UKWLanSubsystem::GetLocalIPv4() const
{
	if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
	{
		TArray<TSharedPtr<FInternetAddr>> Addrs;
		if (SS->GetLocalAdapterAddresses(Addrs))
		{
			FString Fallback;
			for (const TSharedPtr<FInternetAddr>& Addr : Addrs)
			{
				if (!Addr.IsValid()) continue;
				const FString S = Addr->ToString(false);
				if (S.StartsWith(TEXT("127.")) || S.StartsWith(TEXT("0.")) || S.StartsWith(TEXT("169.254.")))
				{
					continue;
				}
				// Prefer RFC1918 private LAN subnets (192.168.*, 10.*, 172.16-31.*)
				if (S.StartsWith(TEXT("192.168.")) || S.StartsWith(TEXT("10.")) || S.StartsWith(TEXT("172.")))
				{
					return S;
				}
				if (Fallback.IsEmpty())
				{
					Fallback = S;
				}
			}
			if (!Fallback.IsEmpty())
			{
				return Fallback;
			}
		}
		bool bCanBindAll = false;
		TSharedRef<FInternetAddr> HostAddr = SS->GetLocalHostAddr(*GLog, bCanBindAll);
		const FString S = HostAddr->ToString(false);
		if (!S.IsEmpty() && S != TEXT("0.0.0.0"))
		{
			return S;
		}
	}
	return TEXT("127.0.0.1");
}

void UKWLanSubsystem::SetStatus(const FString& Msg)
{
	LastStatusMessage = Msg;
	LastStatusTime = FPlatformTime::Seconds();
	UE_LOG(LogKachiWars, Display, TEXT("KWLAN: %s"), *Msg);
}

void UKWLanSubsystem::HostLanMatch(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize, int32 PreferredTeam, bool bOpenRoomLobby)
{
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
	SafeName.ReplaceInline(TEXT("?"), TEXT(""));
	SafeName.ReplaceInline(TEXT(" "), TEXT("_"));
	const FString Opts = FString::Printf(TEXT("listen?KWNoMenu=1?KWLan=1%s?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWTeam=%s?KWName=%s"),
		bOpenRoomLobby ? TEXT("?KWLobby=1") : TEXT(""),
		*ClassId.ToString(), FMath::Max(1, KillLimit), FMath::Clamp(TeamSize, 1, 5), *TeamStr, *SafeName);
	SetStatus(FString::Printf(TEXT("%s on %s:%d..."), bOpenRoomLobby ? TEXT("Creating LAN Lobby") : TEXT("Hosting LAN"), *GetLocalIPv4(), GamePort));
	UGameplayStatics::OpenLevel(W, FName(*Level), true, Opts);
}

void UKWLanSubsystem::StartHostBeacon(int32 InTeamSize, int32 InKillLimit, FName InHostClass, const FString& InitialPhase)
{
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
	if (SendSocket)
	{
		if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			SendSocket->Close();
			SS->DestroySocket(SendSocket);
		}
		SendSocket = nullptr;
	}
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
	if (!SendSocket)
	{
		return;
	}
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SS)
	{
		return;
	}
	const FString Payload = FString::Printf(TEXT("KWLAN1|%s|%s|%d|%d|%d|%d|%d|%s|%s"),
		*HostName, *CachedLocalIp, GamePort, HostTeamSize, HostKillLimit, HostPlayerCount, HostMaxPlayers, *HostPhase, *HostClassId.ToString());
	FTCHARToUTF8 Utf8(*Payload);

	auto SendTo = [&](const TCHAR* DestIp)
	{
		TSharedRef<FInternetAddr> Addr = SS->CreateInternetAddr();
		bool bValid = false;
		Addr->SetIp(DestIp, bValid);
		Addr->SetPort(DiscoveryPort);
		if (bValid)
		{
			int32 Sent = 0;
			SendSocket->SendTo(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), Sent, *Addr);
		}
	};
	SendTo(TEXT("255.255.255.255"));
	SendTo(TEXT("127.0.0.1"));
}

void UKWLanSubsystem::StartDiscovery()
{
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
}

void UKWLanSubsystem::StopDiscovery()
{
	if (ListenSocket)
	{
		if (ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			ListenSocket->Close();
			SS->DestroySocket(ListenSocket);
		}
		ListenSocket = nullptr;
	}
	DiscoveredServers.Reset();
}

void UKWLanSubsystem::PollDiscovery()
{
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
}

bool UKWLanSubsystem::JoinLanMatch(APlayerController* PC, const FString& AddressOrEndpoint, FName ClassId, int32 PreferredTeam)
{
	if (!PC)
	{
		return false;
	}
	FString Addr = AddressOrEndpoint.TrimStartAndEnd();
	if (Addr.IsEmpty())
	{
		SetStatus(TEXT("Enter a LAN IP address (e.g. 192.168.1.10 or 127.0.0.1)"));
		return false;
	}
	LastJoinAddress = Addr;
	PendingClassId = ClassId;
	PendingPreferredTeam = PreferredTeam;
	StopHostBeacon();
	StopDiscovery();

	if (!Addr.Contains(TEXT(":")))
	{
		Addr = FString::Printf(TEXT("%s:%d"), *Addr, GamePort);
	}
	const bool bSpectate = (PreferredTeam == 2);
	const FString TeamStr = bSpectate ? TEXT("spectator") : (PreferredTeam == 0 ? TEXT("red") : (PreferredTeam == 1 ? TEXT("blue") : TEXT("auto")));
	FString SafeName = HostName;
	SafeName.ReplaceInline(TEXT("?"), TEXT(""));
	SafeName.ReplaceInline(TEXT(" "), TEXT("_"));
	const FString Url = bSpectate
		? FString::Printf(TEXT("%s?KWTeam=spectator?KWSpectator=1?KWName=%s"), *Addr, *SafeName)
		: FString::Printf(TEXT("%s?KWPlayerClass=%s?KWTeam=%s?KWName=%s"), *Addr, *ClassId.ToString(), *TeamStr, *SafeName);
	SetStatus(FString::Printf(TEXT("%s %s..."), bSpectate ? TEXT("Spectating") : TEXT("Connecting to"), *Addr));
	PC->ClientTravel(Url, ETravelType::TRAVEL_Absolute);
	return true;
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
