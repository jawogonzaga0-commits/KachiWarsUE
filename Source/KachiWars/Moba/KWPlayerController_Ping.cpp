// Kachi Wars — ping wheel input + network routing (see UI/KWPing.h for the types, UI/KWHudPaint_Ping.cpp for drawing).
// Over the minimap, H pings the map spot under the cursor instead. Hold H: the wheel opens at the cursor and the ground point under it is remembered. Flick the mouse toward a choice and
// release; releasing in the centre (or a quick tap) sends a plain ping. The server sends it to the sender's team only.
#include "KWPlayerController.h"
#include "KWAudioSubsystem.h"
#include "KWEventsSubsystem.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "UI/KWHUD.h"
#include "UI/KWPing.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

// Test: "kw.PingDemo [sector]" drops one ping of every kind round the local hero through the real server path (the rate
// limit allows six, the rest go straight to this client) and opens the wheel with the cursor over [sector] (default 1).
static FAutoConsoleCommandWithWorldAndArgs GKWPingDemo(TEXT("kw.PingDemo"), TEXT("Ping wheel test: pings round the hero + open wheel [sector]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
		const AKWHeroCharacter* Hero = PC ? PC->GetHero() : nullptr;
		AKWHUD* Hud = PC ? Cast<AKWHUD>(PC->GetHUD()) : nullptr;
		if (!Hero || !Hud)
		{
			UE_LOG(LogTemp, Warning, TEXT("KWPing: demo needs a local hero"));
			return;
		}
		const FVector O = Hero->GetActorLocation();
		for (int32 T = 0; T < (int32)EKWPing::Count; ++T)
		{
			const float A = T * 2.f * PI / (int32)EKWPing::Count;
			const FVector L = O + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 650.f;
			if (T < 6) { PC->RequestPing((uint8)T, L); }
			else { PC->ClientReceivePing_Implementation((uint8)T, L, TEXT("Demo"), TEXT("Demo"), Hero->GetTeam()); }
		}
		Hud->DebugOpenPingWheel(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1);
		UE_LOG(LogTemp, Display, TEXT("KWPing: demo sent %d pings, wheel open"), (int32)EKWPing::Count);
	}));

// Test: "kw.TestMapPing X Y [zoomsteps] [hold]" points at world X,Y on the minimap, zooms in and pings it with H (hold = leave the wheel open).
static FAutoConsoleCommandWithWorldAndArgs GKWTestMapPing(TEXT("kw.TestMapPing"), TEXT("Minimap ping test: X Y [zoomsteps] [hold]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr; PC && Args.Num() >= 2)
		{
			PC->DebugMapPing(FVector(FCString::Atod(*Args[0]), FCString::Atod(*Args[1]), 0.0), Args.Num() > 2 ? FCString::Atof(*Args[2]) : 0.f, Args.Num() > 3);
		}
	}));

void AKWPlayerController::DebugMapPing(const FVector& World, float ZoomSteps, bool bHold)
{
	AKWHUD* Hud = Cast<AKWHUD>(GetHUD());
	if (!Hud)
	{
		return;
	}
	const float Drift = Hud->DebugPointAtMinimap(World, ZoomSteps);
	OnPingPressed();
	UE_LOG(LogTemp, Display, TEXT("KWPing: map test wanted %.0f,%.0f got %s, zoom drift %.1f cm, wheel %d"), World.X, World.Y, *PingWorld.ToString(), Drift, Hud->IsPingWheelOpen() ? 1 : 0);
	if (!bHold)
	{
		OnPingReleased();
	}
}

void AKWPlayerController::OnPingPressed()
{
	AKWHUD* Hud = Cast<AKWHUD>(GetHUD());
	if (!Hud || IsHudBlockingGameplay() || IsSpectator() || !GetHero())
	{
		return;
	}
	FVector Spot;
	const bool bOnMap = Hud->GetMinimapSpotUnderMouse(Spot);
	if (bOnMap)
	{
		// Cursor on the minimap: ping that place, on the ground there.
		PingWorld = FVector(Spot.X, Spot.Y, GetHero()->GetActorLocation().Z);
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(KWMapPingGround), false);
		if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Spot.X, Spot.Y, 3000.0), FVector(Spot.X, Spot.Y, -3000.0), ECC_WorldStatic, Q))
		{
			PingWorld = Hit.ImpactPoint;
		}
	}
	else if (!GetCursorGround(PingWorld))
	{
		return;
	}
	Hud->OpenPingWheel(bOnMap);
}

void AKWPlayerController::OnPingReleased()
{
	AKWHUD* Hud = Cast<AKWHUD>(GetHUD());
	if (!Hud || !Hud->IsPingWheelOpen())
	{
		return;
	}
	const int32 Type = Hud->ClosePingWheel();
	if (Type >= 0)
	{
		RequestPing((uint8)Type, PingWorld);
	}
}

void AKWPlayerController::RequestPing(uint8 Type, const FVector& Location)
{
	if (HasAuthority())
	{
		ServerPing_Implementation(Type, Location);
	}
	else
	{
		ServerPing(Type, Location);
	}
}

void AKWPlayerController::ServerPing_Implementation(uint8 Type, FVector_NetQuantize Location)
{
	UWorld* World = GetWorld();
	const AKWHeroCharacter* Sender = GetHero();
	if (!World || !Sender || Type >= (uint8)EKWPing::Count)
	{
		return;
	}
	// 6 pings per 5 s per player
	const double Now = World->GetRealTimeSeconds();
	PingStamps.RemoveAll([Now](double T) { return Now - T > 5.0; });
	if (PingStamps.Num() >= 6)
	{
		ClientToast(NSLOCTEXT("KW", "PingRateLimit", "Too many pings - wait a moment"));
		return;
	}
	PingStamps.Add(Now);

	FString Name;
	if (const AKWGameState* GS = World->GetGameState<AKWGameState>())
	{
		if (const FKWLobbyPlayer* LP = GS->FindLobbyPlayer(LobbyPlayerId))
		{
			Name = LP->PlayerName;
		}
	}
	if (Name.IsEmpty()) { Name = PreferredPlayerName; }
	if (Name.IsEmpty() && PlayerState) { Name = PlayerState->GetPlayerName(); }
	if (Name.IsEmpty()) { Name = TEXT("Ally"); }
	FString HeroName = Sender->GetClassDef().DisplayName.ToString();
	HeroName.RemoveFromStart(TEXT("Kachi "), ESearchCase::IgnoreCase);

	const uint8 Team = Sender->GetTeam();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get());
		const AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
		if (H && H->GetTeam() == Team)
		{
			PC->ClientReceivePing(Type, Location, Name.Left(20), HeroName.Left(16), Team);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("KWPing: %s (%s) %s at %s"), *Name, *HeroName, KWPing::Label((EKWPing)Type), *Location.ToString());
}

void AKWPlayerController::ClientReceivePing_Implementation(uint8 Type, FVector_NetQuantize Location, const FString& SenderName, const FString& HeroName, uint8 Team)
{
	const EKWPing T = Type < (uint8)EKWPing::Count ? (EKWPing)Type : EKWPing::Ping;
	if (AKWHUD* Hud = Cast<AKWHUD>(GetHUD()))
	{
		Hud->AddPing((uint8)T, Location, HeroName.IsEmpty() ? SenderName : HeroName);
	}
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		FKWMatchChatMessage Msg;
		Msg.SenderName = SenderName;
		Msg.HeroName = HeroName;
		Msg.Text = KWPing::ChatText(T);
		Msg.Team = Team;
		Msg.bTeamOnly = true;
		Events->OnMatchChat.Broadcast(Msg);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayUiSfx(T == EKWPing::Danger || T == EKWPing::Retreat ? TEXT("lobby_join") : TEXT("lobby_chat"));
	}
}
