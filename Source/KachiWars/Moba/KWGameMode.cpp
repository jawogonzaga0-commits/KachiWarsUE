#include "KWGameMode.h"
#include "Algo/Reverse.h"
#include "KachiWars.h"
#include "KWArenaDirector.h"
#include "KWAudioSubsystem.h"
#include "KWBossDropItem.h"
#include "KWCameraPawn.h"
#include "KWCombat.h"
#include "KWDefenseTower.h"
#include "KWEnergyOrb.h"
#include "KWEventsSubsystem.h"
#include "KWFloorPatch.h"
#include "KWFogOfWar.h"
#include "KWGameState.h"
#include "KWGoalZone.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWHmacAuth.h"
#include "KWLanSubsystem.h"
#include "KWOnlineSubsystem.h"
#include "KWMinion.h"
#include "KWNeutralCampSpawner.h"
#include "KWNeutralUnit.h"
#include "KWPlayerController.h"
#include "KWSecretShopVolume.h"
#include "KWStructures.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimMontage.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Guid.h"
#include "Modules/ModuleManager.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TimerManager.h"

#if !defined(PLATFORM_WASM)
#define PLATFORM_WASM 0
#endif

#if !PLATFORM_WASM
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#endif
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "NavMesh/RecastNavMesh.h"

// ---------------------------------------------------------------------------------------------------------------------
// Markers
// ---------------------------------------------------------------------------------------------------------------------

void FKWArenaMarkers::Gather(UWorld* World)
{
	Points.Reset();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		for (const FName& Tag : It->Tags)
		{
			const FString S = Tag.ToString();
			if (S.StartsWith(TEXT("KW.")))
			{
				Points.Add(S, It->GetActorLocation());
			}
		}
	}
}

bool FKWArenaMarkers::Get(const FString& Tag, FVector& Out) const
{
	if (const FVector* P = Points.Find(Tag))
	{
		Out = *P;
		return true;
	}
	return false;
}

FVector FKWArenaMarkers::GetOr(const FString& Tag, const FVector& Default) const
{
	const FVector* P = Points.Find(Tag);
	return P ? *P : Default;
}

void FKWArenaMarkers::GetPrefixed(const FString& Prefix, TArray<FVector>& Out) const
{
	TArray<FString> Keys;
	for (const TPair<FString, FVector>& Pair : Points)
	{
		if (Pair.Key.StartsWith(Prefix))
		{
			Keys.Add(Pair.Key);
		}
	}
	Keys.Sort();
	for (const FString& K : Keys)
	{
		Out.Add(Points[K]);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Game mode
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
	/** Case-sensitive room password compare that does not stop at the first differing character. */
	bool RoomPasswordsMatch(const FString& Supplied, const FString& Required)
	{
		const int32 LenS = Supplied.Len();
		const int32 LenR = Required.Len();
		uint32 Diff = static_cast<uint32>(LenS ^ LenR);
		const int32 MaxLen = FMath::Max(LenS, LenR);
		for (int32 I = 0; I < MaxLen; ++I)
		{
			const uint32 CS = I < LenS ? static_cast<uint32>(Supplied[I]) : 0u;
			const uint32 CR = I < LenR ? static_cast<uint32>(Required[I]) : 0u;
			Diff |= (CS ^ CR);
		}
		return Diff == 0u && LenR > 0;
	}

	bool ReadOption(const FString& Options, const TCHAR* Key, FString& Out)
	{
		// URL option ?Key=Value or command line -Key=Value / -Key
		if (UGameplayStatics::HasOption(Options, Key))
		{
			Out = UGameplayStatics::ParseOption(Options, Key);
			return true;
		}
		const FString Cmd = FString(TEXT("-")) + Key;
		if (FParse::Value(FCommandLine::Get(), *(FString(Key) + TEXT("=")), Out))
		{
			return true;
		}
		if (FParse::Param(FCommandLine::Get(), Key))
		{
			Out.Reset();
			return true;
		}
		return false;
	}

	FName ResolveHeroClassIdAlias(const FString& RawHeroId)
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

	bool ParseTeamOptionValue(const FString& RawTeam, int32& OutTeam)
	{
		const FString Low = RawTeam.TrimStartAndEnd().ToLower();
		if (Low == TEXT("red") || Low == TEXT("0"))
		{
			OutTeam = static_cast<int32>(KWTeam::Red);
			return true;
		}
		if (Low == TEXT("blue") || Low == TEXT("1"))
		{
			OutTeam = static_cast<int32>(KWTeam::Blue);
			return true;
		}
		if (Low == TEXT("spectator") || Low == TEXT("spec") || Low == TEXT("2"))
		{
			OutTeam = 2;
			return true;
		}
		return false;
	}
}

bool AKWGameMode::IsAuthoritativeDedicatedMode() const
{
	return IsRunningDedicatedServer() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer")) || bDedicatedLobbyOption;
}

FString AKWGameMode::GetRequiredRoomPassword() const
{
	// Dedicated server: -KWRoomPass=<pw> (read once in InitGame)
	if (!RequiredRoomPassCmdLine.IsEmpty())
	{
		return RequiredRoomPassCmdLine;
	}
	// Listen host: the HOST CUSTOM LOBBY password kept by the online subsystem while hosting
	if (GetNetMode() == NM_ListenServer)
	{
		if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			if (Online->IsHostingListenRoom())
			{
				return Online->GetHostedRoomPassword();
			}
		}
	}
	return FString();
}

FString AKWGameMode::GetMapPathForIndex(int32 MapIndex)
{
	switch (MapIndex)
	{
	case 1: return TEXT("/Game/KachiWars/Maps/L_Arena_3Lane");
	case 2: return TEXT("/Game/KachiWars/Maps/L_Arena_Skybridge");
	case 3: return TEXT("/Game/KachiWars/Maps/L_Arena_Tropical");
	default: return TEXT("/Game/KachiWars/Maps/L_Arena");
	}
}

AKWGameMode::AKWGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AKWCameraPawn::StaticClass();
	PlayerControllerClass = AKWPlayerController::StaticClass();
	GameStateClass = AKWGameState::StaticClass();
}

void AKWGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	UAbilitySystemGlobals::Get().InitGlobalData();

	FString V;
	if (ReadOption(Options, TEXT("KWKillLimit"), V) && !V.IsEmpty())
	{
		KillLimit = FMath::Max(1, FCString::Atoi(*V));
	}
	if (ReadOption(Options, TEXT("KWTeamSize"), V) && !V.IsEmpty())
	{
		TeamSize = FMath::Clamp(FCString::Atoi(*V), 1, 5);
	}
	if (ReadOption(Options, TEXT("KWAiDiff"), V) && !V.IsEmpty())
	{
		const FString Low = V.TrimStartAndEnd().ToLower();
		if (Low == TEXT("easy") || Low == TEXT("0")) AiDifficulty = EKWAiDifficulty::Easy;
		else if (Low == TEXT("hard") || Low == TEXT("2")) AiDifficulty = EKWAiDifficulty::Hard;
		else if (Low == TEXT("extreme") || Low == TEXT("3")) AiDifficulty = EKWAiDifficulty::Extreme;
		else AiDifficulty = EKWAiDifficulty::Normal;
	}
	if (ReadOption(Options, TEXT("KWTimeScale"), V) && !V.IsEmpty())
	{
		TimeScale = FMath::Clamp(FCString::Atof(*V), 0.1f, 8.f);
	}
	if (ReadOption(Options, TEXT("KWUniteDuration"), V) && !V.IsEmpty())
	{
		UniteMatchDurationSec = FMath::Clamp(FCString::Atof(*V), 60.f, 3600.f);
	}
	bAutoPlay = ReadOption(Options, TEXT("KWAutoPlay"), V) && V != TEXT("0");
	bForceMatch = ReadOption(Options, TEXT("KWForceMatch"), V) && V != TEXT("0");
	bMenuOption = ReadOption(Options, TEXT("KWMenu"), V) && V != TEXT("0");
	bNoMenuOption = ReadOption(Options, TEXT("KWNoMenu"), V) && V != TEXT("0");
	bLanOption = (ReadOption(Options, TEXT("KWLan"), V) && V != TEXT("0")) || UGameplayStatics::HasOption(Options, TEXT("listen"));
	bOnlineOption = ReadOption(Options, TEXT("KWOnline"), V) && V != TEXT("0");
	bDedicatedLobbyOption = (ReadOption(Options, TEXT("KWDedicatedLobby"), V) && V != TEXT("0"))
		|| (ReadOption(Options, TEXT("KWDedicated"), V) && V != TEXT("0"));
	bLobbyOption = ReadOption(Options, TEXT("KWLobby"), V) && V != TEXT("0");
	bHeroSelectOption = ReadOption(Options, TEXT("KWHeroSelect"), V) && V != TEXT("0");
	if (ReadOption(Options, TEXT("KWApiUrl"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		OnlineApiUrl = V.TrimStartAndEnd();
	}
	else if (ReadOption(Options, TEXT("KWOnlineApi"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		OnlineApiUrl = V.TrimStartAndEnd();
	}
	if (ReadOption(Options, TEXT("KWRoomId"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		OnlineRoomId = V.TrimStartAndEnd();
	}
	if (ReadOption(Options, TEXT("KWMatchId"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		OnlineMatchId = V.TrimStartAndEnd();
		if (OnlineMatchId.StartsWith(TEXT("kw-ded-")))
		{
			// An always-on room, not one match: with a match id it would close itself whenever it is empty.
			if (OnlineRoomId.IsEmpty()) { OnlineRoomId = OnlineMatchId; }
			OnlineMatchId.Reset();
		}
	}
	ActiveMatchReportId.Reset();
	if (ReadOption(Options, TEXT("KWAuthSecret"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		OnlineAuthSecret = V.TrimStartAndEnd();
	}
	// Default: require HMAC-SHA256 KWToken whenever KW_AUTH_SECRET is configured; explicit -KWRequireAuthToken=0/false/off/no disables strict gate.
	bRequireAuthToken = !OnlineAuthSecret.IsEmpty();
	if (ReadOption(Options, TEXT("KWRequireAuthToken"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		const FString Low = V.TrimStartAndEnd().ToLower();
		bRequireAuthToken = (Low != TEXT("0") && Low != TEXT("false") && Low != TEXT("off") && Low != TEXT("no"));
	}
	// Password-locked Host Custom Lobby (dedicated server): -KWRoomPass=<pw> from the command line only (never the
	// map URL, never logged). PreLogin rejects joins whose ?KWRoomPass= does not match.
	RequiredRoomPassCmdLine.Reset();
	{
		FString CliRoomPass;
		if (FParse::Value(FCommandLine::Get(), TEXT("KWRoomPass="), CliRoomPass))
		{
			RequiredRoomPassCmdLine = CliRoomPass.TrimStartAndEnd();
		}
	}
	if (ReadOption(Options, TEXT("KWRoomName"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		OnlineRoomName = V.TrimStartAndEnd();
		OnlineRoomName.ReplaceInline(TEXT("_"), TEXT(" "));
	}
	if (ReadOption(Options, TEXT("KWPublicEndpoint"), V) && !V.TrimStartAndEnd().IsEmpty())
	{
		OnlinePublicEndpoint = V.TrimStartAndEnd();
	}
	if (IsAuthoritativeDedicatedMode() || !OnlineRoomId.IsEmpty() || !OnlineMatchId.IsEmpty() || !OnlineApiUrl.IsEmpty() || !OnlinePublicEndpoint.IsEmpty())
	{
		bOnlineOption = true;
	}
	if (ReadOption(Options, TEXT("KWFillBots"), V) && !V.IsEmpty())
	{
		const FString Low = V.TrimStartAndEnd().ToLower();
		bFillWithBots = (Low != TEXT("0") && Low != TEXT("false") && Low != TEXT("off"));
		SlotBotMask = bFillWithBots ? 0x03FF : 0x0000;
	}
	bSpectateOption = ReadOption(Options, TEXT("KWSpectator"), V) && V != TEXT("0");
	if (!bSpectateOption && ReadOption(Options, TEXT("KWTeam"), V))
	{
		const FString Low = V.TrimStartAndEnd().ToLower();
		if (Low == TEXT("spectator") || Low == TEXT("spec") || Low == TEXT("2"))
		{
			bSpectateOption = true;
		}
	}
	if (ReadOption(Options, TEXT("KWPlayerClass"), V) && !V.IsEmpty())
	{
		SelectedPlayerClass = ResolveHeroClassIdAlias(V);
	}
	else if (ReadOption(Options, TEXT("KWHero"), V) && !V.IsEmpty())
	{
		SelectedPlayerClass = ResolveHeroClassIdAlias(V);
	}

	InitAgonesSidecarIfConfigured(Options);

	// Headless Linux Game hosts (-KWDedicatedServer -nullrhi) run NM_ListenServer instead of TargetType.Server, so the
	// GameEngine main loop is not automatically throttled by NetServerMaxTickRate. Cap to 30 FPS to prevent burning
	// through Docker --cpus CFS quota and triggering 40-100 ms kernel stalls (which show up as ping spikes + hitches).
	if (IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer())
	{
		if (GEngine)
		{
			GEngine->SetMaxFPS(30.f);
		}
		if (IConsoleVariable* MaxFpsVar = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
		{
			MaxFpsVar->Set(30.f, ECVF_SetByCode);
		}
	}

	// UI area's HUD (Contracts §5: /Script/KachiWars.KWHUD) — soft so gameplay compiles before it exists.
	if (UClass* Hud = FindObject<UClass>(nullptr, TEXT("/Script/KachiWars.KWHUD")))
	{
		if (Hud->IsChildOf(AHUD::StaticClass()))
		{
			HUDClass = Hud;
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: InitGame map=%s killLimit=%d teamSize=%d autoPlay=%d lan=%d online=%d dedicated=%d authDedi=%d authReq=%d agones=%d spectate=%d timeScale=%.2f roomId=%s matchId=%s hud=%s"),
		*MapName, KillLimit, TeamSize, bAutoPlay ? 1 : 0, bLanOption ? 1 : 0, bOnlineOption ? 1 : 0, IsRunningDedicatedServer() ? 1 : 0,
		IsAuthoritativeDedicatedMode() ? 1 : 0, (bRequireAuthToken && !OnlineAuthSecret.IsEmpty()) ? 1 : 0, bAgonesEnabled ? 1 : 0,
		bSpectateOption ? 1 : 0, TimeScale, *OnlineRoomId, *OnlineMatchId, HUDClass ? *HUDClass->GetName() : TEXT("none"));
}

void AKWGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty())
	{
		return;
	}

	// Password-locked rooms: dedicated -KWRoomPass, or the listen host's HOST CUSTOM LOBBY password.
	// Remote joins always carry a remote Address; the listen host's own local player never goes through here.
	const FString RequiredRoomPass = GetRequiredRoomPassword();
	bool bRoomPassNeedsToken = false;
	if (!RequiredRoomPass.IsEmpty() && !Address.IsEmpty())
	{
		// Read the URL option directly (ReadOption would fall back to this server's own command line)
		const FString SuppliedRoomPass = UGameplayStatics::ParseOption(Options, TEXT("KWRoomPass")).TrimStartAndEnd();
		if (!RoomPasswordsMatch(SuppliedRoomPass, RequiredRoomPass))
		{
			// A signed KWToken for this match also proves the right to join: the lobby only signs one after its room
			// password check (join-token) or for a player already in this room's match (RECONNECT after a client
			// restart no longer knows the pass). It is verified below; any failure there is the password error.
			// Only on a server pinned to one -KWMatchId: a reusable host would also accept tokens of other matches.
			bool bHasMatchToken = false;
			if (IsAuthoritativeDedicatedMode() && !OnlineAuthSecret.IsEmpty() && !OnlineMatchId.IsEmpty()
				&& !UGameplayStatics::ParseOption(Options, TEXT("KWToken")).TrimStartAndEnd().IsEmpty())
			{
				bHasMatchToken = true;
			}
			if (!bHasMatchToken)
			{
				ErrorMessage = TEXT("Wrong room password.");
				UE_LOG(LogKachiWars, Warning, TEXT("KWAuth: rejected connection from %s (room password %s)"),
					*Address, SuppliedRoomPass.IsEmpty() ? TEXT("missing") : TEXT("mismatch"));
				return;
			}
			bRoomPassNeedsToken = true;
		}
	}
	ON_SCOPE_EXIT
	{
		if (bRoomPassNeedsToken && !ErrorMessage.IsEmpty())
		{
			ErrorMessage = TEXT("Wrong room password.");
		}
	};

	if (!IsAuthoritativeDedicatedMode() || OnlineAuthSecret.IsEmpty())
	{
		return;
	}

	const FString Token = UGameplayStatics::ParseOption(Options, TEXT("KWToken")).TrimStartAndEnd();
	const FString PlayerId = UGameplayStatics::ParseOption(Options, TEXT("KWPlayerId")).TrimStartAndEnd();

	// Explicit open mode (-KWRequireAuthToken=0): allow tokenless joins, but still verify any token that IS supplied!
	if (!bRequireAuthToken && Token.IsEmpty())
	{
		if (!PlayerId.IsEmpty())
		{
			VerifiedPlayersByPlayerId.Remove(PlayerId);
		}
		return;
	}

	FString RawHeroId = UGameplayStatics::ParseOption(Options, TEXT("KWHero")).TrimStartAndEnd();
	if (RawHeroId.IsEmpty())
	{
		RawHeroId = UGameplayStatics::ParseOption(Options, TEXT("KWClass")).TrimStartAndEnd();
	}
	if (RawHeroId.IsEmpty())
	{
		RawHeroId = UGameplayStatics::ParseOption(Options, TEXT("KWPlayerClass")).TrimStartAndEnd();
	}

	const FString TeamRaw = UGameplayStatics::ParseOption(Options, TEXT("KWTeam")).TrimStartAndEnd();
	int32 TeamInt = -1;
	if (PlayerId.IsEmpty())
	{
		ErrorMessage = TEXT("KWAuth rejected: missing KWPlayerId");
		UE_LOG(LogKachiWars, Warning, TEXT("KWAuth: rejected connection from %s (missing KWPlayerId)"), *Address);
		return;
	}
	if (RawHeroId.IsEmpty())
	{
		ErrorMessage = TEXT("KWAuth rejected: missing KWHero");
		UE_LOG(LogKachiWars, Warning, TEXT("KWAuth: rejected playerId=%s from %s (missing KWHero)"), *PlayerId, *Address);
		return;
	}
	if (!ParseTeamOptionValue(TeamRaw, TeamInt))
	{
		ErrorMessage = TEXT("KWAuth rejected: invalid KWTeam");
		UE_LOG(LogKachiWars, Warning, TEXT("KWAuth: rejected playerId=%s from %s (invalid KWTeam=%s)"), *PlayerId, *Address, *TeamRaw);
		return;
	}

	const FString UrlMatchId = UGameplayStatics::ParseOption(Options, TEXT("KWMatchId")).TrimStartAndEnd();
	FString EffectiveMatchId;
	if (!OnlineMatchId.IsEmpty())
	{
		// Container pinned to a specific -KWMatchId: strictly verify against it
		EffectiveMatchId = OnlineMatchId;
	}
	else
	{
		// Reusable 24/7 dedicated host: accept signed UrlMatchId (Champ Select) or fallback to registered roomId (Quick Play / Reconnect)
		EffectiveMatchId = !UrlMatchId.IsEmpty() ? UrlMatchId : OnlineRoomId;
		if (EffectiveMatchId.IsEmpty())
		{
			if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				EffectiveMatchId = Online->GetActiveRoomId();
			}
		}
	}

	const int64 NowUnixSec = FDateTime::UtcNow().ToUnixTimestamp();
	FString AuthErr;
	if (!KWHmacAuth::VerifyMatchToken(Token, OnlineAuthSecret, EffectiveMatchId, PlayerId, RawHeroId, TeamInt, NowUnixSec, AuthErr))
	{
		ErrorMessage = FString::Printf(TEXT("KWAuth rejected: %s"), *AuthErr);
		UE_LOG(LogKachiWars, Warning, TEXT("KWAuth: rejected playerId=%s from %s matchId=%s hero=%s team=%d (%s)"),
			*PlayerId, *Address, *EffectiveMatchId, *RawHeroId, TeamInt, *AuthErr);
		return;
	}

	// If a reusable host verified a Champ Select session matchId, report match results under that exact session matchId
	if (OnlineMatchId.IsEmpty() && !UrlMatchId.IsEmpty() && ActiveMatchReportId.IsEmpty())
	{
		ActiveMatchReportId = UrlMatchId;
	}

	FKWVerifiedPlayerInfo Verified;
	Verified.RawHeroId = RawHeroId;
	Verified.ClassId = ResolveHeroClassIdAlias(RawHeroId);
	Verified.Team = TeamInt;
	VerifiedPlayersByPlayerId.Add(PlayerId, Verified);

	UE_LOG(LogKachiWars, Display, TEXT("KWAuth: verified playerId=%s hero=%s(%s) team=%d matchId=%s from %s"),
		*PlayerId, *RawHeroId, *Verified.ClassId.ToString(), TeamInt, *EffectiveMatchId, *Address);
}

FString AKWGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	const FString Err = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
	if (AKWPlayerController* PC = Cast<AKWPlayerController>(NewPlayerController))
	{
		FString V;
		if (UGameplayStatics::HasOption(Options, TEXT("KWHero")))
		{
			V = UGameplayStatics::ParseOption(Options, TEXT("KWHero")).TrimStartAndEnd();
			if (!V.IsEmpty())
			{
				PC->PreferredClassId = ResolveHeroClassIdAlias(V);
			}
		}
		else if (UGameplayStatics::HasOption(Options, TEXT("KWClass")))
		{
			V = UGameplayStatics::ParseOption(Options, TEXT("KWClass")).TrimStartAndEnd();
			if (!V.IsEmpty())
			{
				PC->PreferredClassId = ResolveHeroClassIdAlias(V);
			}
		}
		else if (UGameplayStatics::HasOption(Options, TEXT("KWPlayerClass")))
		{
			V = UGameplayStatics::ParseOption(Options, TEXT("KWPlayerClass")).TrimStartAndEnd();
			if (!V.IsEmpty())
			{
				PC->PreferredClassId = ResolveHeroClassIdAlias(V);
			}
		}
		else if (PC->IsLocalController())
		{
			PC->PreferredClassId = SelectedPlayerClass;
		}
		if (UGameplayStatics::HasOption(Options, TEXT("KWTeam")))
		{
			V = UGameplayStatics::ParseOption(Options, TEXT("KWTeam")).TrimStartAndEnd().ToLower();
			int32 ParsedTeam = -1;
			PC->PreferredTeam = ParseTeamOptionValue(V, ParsedTeam) ? ParsedTeam : -1;
		}
		if (UGameplayStatics::HasOption(Options, TEXT("KWSpectator")))
		{
			V = UGameplayStatics::ParseOption(Options, TEXT("KWSpectator")).TrimStartAndEnd();
			if (V != TEXT("0"))
			{
				PC->PreferredTeam = 2;
			}
		}
		else if (PC->IsLocalController() && bSpectateOption)
		{
			PC->PreferredTeam = 2;
		}
		if (UGameplayStatics::HasOption(Options, TEXT("KWName")))
		{
			FString RawName = UGameplayStatics::ParseOption(Options, TEXT("KWName")).TrimStartAndEnd();
			RawName.ReplaceInline(TEXT("_"), TEXT(" "));
			if (!RawName.IsEmpty())
			{
				PC->PreferredPlayerName = RawName.Left(20);
			}
		}
		if (UGameplayStatics::HasOption(Options, TEXT("KWPlayerId")))
		{
			const FString RawId = UGameplayStatics::ParseOption(Options, TEXT("KWPlayerId")).TrimStartAndEnd();
			if (!RawId.IsEmpty())
			{
				PC->PersistentPlayerId = RawId.Left(64);
			}
		}

		// Enforce matchmaker-verified hero & team when HMAC PreLogin auth is active (prevents client URL spoofing)
		if (IsAuthoritativeDedicatedMode() && !OnlineAuthSecret.IsEmpty() && !PC->PersistentPlayerId.IsEmpty())
		{
			if (const FKWVerifiedPlayerInfo* VerifiedEntry = VerifiedPlayersByPlayerId.Find(PC->PersistentPlayerId))
			{
				PC->PreferredClassId = VerifiedEntry->ClassId;
				PC->PreferredTeam = VerifiedEntry->Team;
			}
		}

		UE_LOG(LogKachiWars, Display, TEXT("KWLAN: InitNewPlayer local=%d name=%s playerId=%s class=%s teamPref=%d"),
			PC->IsLocalController() ? 1 : 0, *PC->PreferredPlayerName, *PC->PersistentPlayerId, *PC->PreferredClassId.ToString(), PC->PreferredTeam);
	}
	return Err;
}

void AKWGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	AKWPlayerController* PC = Cast<AKWPlayerController>(NewPlayer);
	if (!PC)
	{
		return;
	}
	if (IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer() && PC->IsLocalController())
	{
		// Destroy the dummy local HUD on headless-game hosts (keep HUDClass=KWHUD intact so remote clients receive it via PostLogin!)
		PC->ClientSetHUD(nullptr);
		return;
	}
	if (!PC->IsSpectator())
	{
		CancelDedicatedReset();
	}
	if (IsInMainMenu())
	{
		if (!PC->IsLocalController())
		{
			// If a remote LAN client connects while Host is still on Main Menu, promote seamlessly into Room Lobby!
			EnterRoomLobby();
			if (AKWGameState* GS = GetGameState<AKWGameState>())
			{
				GS->ForceNetUpdate();
			}
			PC->ForceNetUpdate();
			return;
		}
		if (AKWCameraPawn* Cam = PC->GetCameraPawn())
		{
			Cam->SetMenuShowcaseView(MenuDaisOrigin);
		}
	}
	else if (IsInRoomLobby() || IsInHeroSelect())
	{
		RegisterLobbyPlayer(PC);
		if (AKWCameraPawn* Cam = PC->GetCameraPawn())
		{
			Cam->SetMenuShowcaseView(MenuDaisOrigin);
		}
		SyncLobbyBeacon();
		if (AKWGameState* GS = GetGameState<AKWGameState>())
		{
			GS->ForceNetUpdate();
		}
		PC->ForceNetUpdate();
		return;
	}
	else if ((IsMatchRunning() || IsInPreMatch()) && Heroes.Num() > 0)
	{
		AssignHumanPlayerToMatch(PC);
		if (IsInPreMatch())
		{
			if (AKWHeroCharacter* AssignedH = PC->GetHero())
			{
				if (AKWHeroAIController* Brain = AssignedH->GetHeroController())
				{
					Brain->SetFrozen(true);
				}
			}
			RegisterLobbyPlayer(PC);
			RecomputePreMatchReadyCounts();
		}
	}
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		GS->ActivePlayerCount = CountActiveHumanPlayers();
		GS->SpectatorCount = CountSpectators();
		if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			if (Lan->IsHostBeaconActive())
			{
				Lan->UpdateHostBeaconStats(GS->ActivePlayerCount, TeamSize * 2, GetOnlinePhaseString(), TeamSize, KillLimit);
			}
		}
		SyncOnlineHeartbeat();
	}
}

void AKWGameMode::Logout(AController* Exiting)
{
	if (AKWPlayerController* PC = Cast<AKWPlayerController>(Exiting))
	{
		ReevaluateSurrenderVoteAfterLogout(PC);
		if (IsInRoomLobby() || IsInHeroSelect())
		{
			RemoveLobbyPlayer(PC);
		}
		else if (IsInPreMatch())
		{
			if (!PC->IsSpectator())
			{
				if (AKWHeroCharacter* H = PC->GetHero())
				{
					const FString ReconnectKey = GetReconnectKey(PC);
					if (!ReconnectKey.IsEmpty() && Heroes.Contains(H))
					{
						DisconnectedHeroesByPlayerId.Add(ReconnectKey, H);
					}
					H->SetPlayerControlledState(false);
					if (AKWHeroAIController* Brain = H->GetHeroController())
					{
						Brain->SetBrainEnabled(true);
					}
					UE_LOG(LogKachiWars, Display, TEXT("KWOnline: pre-match disconnect (key=%s) — reserved %s (%s) for reconnect"),
						*ReconnectKey, *H->GetDisplayName().ToString(), *KWTeam::Name(H->GetTeam()));
				}
			}
			RemoveLobbyPlayer(PC);
			RecomputePreMatchReadyCounts();
		}
		else if (PC->IsSpectator())
		{
			UE_LOG(LogKachiWars, Display, TEXT("KWLAN: spectator disconnected"));
		}
		else if (AKWHeroCharacter* H = PC->GetHero())
		{
			// Reserve this exact hero for reconnection (position, team, class, HP/MP, level, skills, cooldowns, gold & 6-slot build).
			const FString ReconnectKey = GetReconnectKey(PC);
			if (!ReconnectKey.IsEmpty() && IsMatchRunning() && Heroes.Contains(H))
			{
				DisconnectedHeroesByPlayerId.Add(ReconnectKey, H);
			}
			// Return disconnected human player's hero smoothly to the AI brain so the match stays balanced while away.
			H->SetPlayerControlledState(false);
			if (AKWHeroAIController* Brain = H->GetHeroController())
			{
				Brain->SetBrainEnabled(true);
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWOnline: player disconnected (key=%s) — AI took over %s (%s), reserved for reconnect"),
				*ReconnectKey, *H->GetDisplayName().ToString(), *KWTeam::Name(H->GetTeam()));
		}
	}
	Super::Logout(Exiting);
	if (IsInRoomLobby() || IsInHeroSelect())
	{
		const int32 RemainingHumans = CountActiveHumanPlayers(Exiting);
		if (IsAuthoritativeDedicatedMode() && RemainingHumans == 0)
		{
			if (IsInHeroSelect())
			{
				if (UWorld* W = GetWorld())
				{
					W->GetTimerManager().ClearTimer(HeroSelectTimer);
				}
				if (AKWGameState* GS = GetGameState<AKWGameState>())
				{
					GS->Phase = EKWMatchPhase::RoomLobby;
					GS->HeroSelectEndTime = 0.0;
					LobbyAddSystemChat(TEXT("All players left draft — returned to Match Lobby"));
					GS->ForceNetUpdate();
				}
			}
			if (!OnlineMatchId.IsEmpty() || bAgonesEnabled)
			{
				ScheduleDedicatedResetIfEmpty(10.0f);
			}
			else if (AKWGameState* GS = GetGameState<AKWGameState>(); GS && (GS->LobbyPlayers.Num() > 0 || GS->LobbyChat.Num() > 1))
			{
				// Reusable 24/7 host with only spectators or stale chat left: clear lobby cleanly after 20 s.
				ScheduleDedicatedResetIfEmpty(20.0f);
			}
		}
		SyncLobbyBeacon();
		return;
	}
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		GS->ActivePlayerCount = CountActiveHumanPlayers(Exiting);
		GS->SpectatorCount = CountSpectators(Exiting);
		if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			if (Lan->IsHostBeaconActive())
			{
				Lan->UpdateHostBeaconStats(GS->ActivePlayerCount, TeamSize * 2, GetOnlinePhaseString(), TeamSize, KillLimit);
			}
		}
		SyncOnlineHeartbeat();

		if (IsAuthoritativeDedicatedMode() && GS->ActivePlayerCount == 0)
		{
			if (GS->Phase == EKWMatchPhase::Active || GS->Phase == EKWMatchPhase::PreMatch)
			{
				ScheduleDedicatedResetIfEmpty(15.0f);
			}
			else if (GS->Phase == EKWMatchPhase::Ended)
			{
				ScheduleDedicatedResetIfEmpty((bAgonesEnabled || !OnlineMatchId.IsEmpty()) ? 10.0f : 15.0f);
			}
		}
	}
}

int32 AKWGameMode::CountActiveHumanPlayers(const AController* Exclude) const
{
	int32 Count = 0;
	const bool bIgnoreLocalDummy = IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer();
	const bool bLobbyOrDraft = IsInRoomLobby() || IsInHeroSelect();
	const AKWGameState* GS = bLobbyOrDraft ? GetGameState<AKWGameState>() : nullptr;
	if (const UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
			{
				if (bIgnoreLocalDummy && PC->IsLocalController())
				{
					continue;
				}
				if (PC == Exclude || !IsValid(PC) || PC->IsSpectator())
				{
					continue;
				}
				if (GS && PC->LobbyPlayerId != 0)
				{
					if (const FKWLobbyPlayer* LP = GS->FindLobbyPlayer(PC->LobbyPlayerId); LP && LP->Team == 2)
					{
						// Player seated in a Broadcast Spectator Channel does not count as an active playing human.
						continue;
					}
				}
				++Count;
			}
		}
	}
	return Count;
}

int32 AKWGameMode::CountSpectators(const AController* Exclude) const
{
	int32 Count = 0;
	const bool bIgnoreLocalDummy = IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer();
	const bool bLobbyOrDraft = IsInRoomLobby() || IsInHeroSelect();
	const AKWGameState* GS = bLobbyOrDraft ? GetGameState<AKWGameState>() : nullptr;
	if (const UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
			{
				if (bIgnoreLocalDummy && PC->IsLocalController())
				{
					continue;
				}
				if (PC == Exclude || !IsValid(PC))
				{
					continue;
				}
				bool bIsSpec = PC->IsSpectator();
				if (!bIsSpec && GS && PC->LobbyPlayerId != 0)
				{
					if (const FKWLobbyPlayer* LP = GS->FindLobbyPlayer(PC->LobbyPlayerId); LP && LP->Team == 2)
					{
						bIsSpec = true;
					}
				}
				if (bIsSpec)
				{
					++Count;
				}
			}
		}
	}
	return Count;
}

void AKWGameMode::AssignHumanPlayerToMatch(AKWPlayerController* PC)
{
	if (!PC || Heroes.Num() == 0)
	{
		return;
	}
	if (IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer() && PC->IsLocalController())
	{
		return;
	}
	if (AKWCameraPawn* Cam = PC->GetCameraPawn())
	{
		Cam->ClearMenuShowcaseView();
	}
	// Explicit spectator request (LAN ?KWTeam=spectator / ?KWSpectator=1 or Local Spectate AI Match)
	if (PC->PreferredTeam == 2 || (PC->IsLocalController() && bSpectateOption))
	{
		PC->SetSpectatorMode(true);
		PC->ClientToast(NSLOCTEXT("KW", "SpecJoined", "Spectating live match — click portraits or press 1-9 / Space to follow"));
		ReplayMatchChatToPlayer(PC);
		UE_LOG(LogKachiWars, Display, TEXT("KWLAN: assigned joining spectator (local=%d)"), PC->IsLocalController() ? 1 : 0);
		return;
	}
	// Already assigned to a valid hero in this match?
	if (AKWHeroCharacter* Existing = PC->GetHero())
	{
		if (Heroes.Contains(Existing))
		{
			ApplyPlayerProfileToHero(PC, Existing);
			PC->SetControlledHero(Existing, PC->IsLocalController() && bAutoPlay);
			return;
		}
	}

	// Same player logging in again while the previous connection is still open: after a client crash or a network
	// drop the host only times the old connection out after about a minute, and a quick restart beats that. Without
	// this the returning player was treated as a newcomer and handed a different hero. Move the hero from the stale
	// connection into the reconnect reserve (the block below restores it) and close the stale connection.
	// Allowed when this login is token-verified, or when the old connection has gone silent; a live connection on
	// an open (token-less) room keeps its hero, so a made-up player id cannot kick someone.
	if (!PC->PersistentPlayerId.IsEmpty())
	{
		const bool bTokenVerified = IsAuthoritativeDedicatedMode()
			&& !OnlineAuthSecret.IsEmpty()
			&& (bRequireAuthToken || VerifiedPlayersByPlayerId.Contains(PC->PersistentPlayerId));
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			AKWPlayerController* Stale = Cast<AKWPlayerController>(It->Get());
			if (!Stale || Stale == PC || Stale->IsLocalController() || Stale->IsSpectator()
				|| Stale->PersistentPlayerId != PC->PersistentPlayerId)
			{
				continue;
			}
			UNetConnection* StaleConn = Stale->GetNetConnection();
			const double SilentSec = StaleConn ? (FPlatformTime::Seconds() - StaleConn->LastReceiveRealtime) : 1000.0;
			if (!bTokenVerified && SilentSec < 3.0)
			{
				continue;
			}
			AKWHeroCharacter* StaleHero = Stale->GetHero();
			if (StaleHero && Heroes.Contains(StaleHero))
			{
				DisconnectedHeroesByPlayerId.Add(PC->PersistentPlayerId, StaleHero);
				Stale->SetControlledHero(nullptr, false); // so its Logout does not hand the hero back to the AI
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWOnline: key=%s logged in again while the old connection was still open (silent %.1fs, hero=%s) — taking over"),
				*PC->PersistentPlayerId, SilentSec, StaleHero ? *StaleHero->GetDisplayName().ToString() : TEXT("none"));
			// Drop the stale connection (runs its Logout now; it no longer owns a hero)
			if (!GameSession || !GameSession->KickPlayer(Stale, NSLOCTEXT("KW", "ReplacedByNewLogin", "You joined this match from another session.")))
			{
				Stale->Destroy();
			}
			break;
		}
	}

	// Collect heroes currently controlled by active human players.
	TSet<AKWHeroCharacter*> Claimed;
	int32 HumanCount[2] = { 0, 0 };
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* Other = Cast<AKWPlayerController>(It->Get()))
		{
			if (Other == PC) continue;
			if (AKWHeroCharacter* OH = Other->GetHero())
			{
				Claimed.Add(OH);
				if (OH->GetTeam() < 2) HumanCount[OH->GetTeam()]++;
			}
		}
	}

	// Exact-hero reconnection: restore the exact hero (team, class, position, HP/MP, level, skills, cooldowns, gold & 6-slot build) without resetting!
	const FString ReconnectKey = GetReconnectKey(PC);
	if (!ReconnectKey.IsEmpty())
	{
		if (TWeakObjectPtr<AKWHeroCharacter>* SavedPtr = DisconnectedHeroesByPlayerId.Find(ReconnectKey))
		{
			AKWHeroCharacter* SavedHero = SavedPtr->Get();
			DisconnectedHeroesByPlayerId.Remove(ReconnectKey);
			if (SavedHero && Heroes.Contains(SavedHero) && !Claimed.Contains(SavedHero))
			{
				SavedHero->SetPlayerControlledState(true);
				ApplyPlayerProfileToHero(PC, SavedHero);
				if (AKWHeroAIController* Brain = SavedHero->GetHeroController())
				{
					Brain->SetBrainEnabled(false);
					Brain->IssueStop();
				}
				PC->SetControlledHero(SavedHero, false);
				SavedHero->ForceNetUpdate();
				PC->ForceNetUpdate();
				PC->ClientToast(NSLOCTEXT("KW", "ReconnectedHero", "Reconnected to your hero — position, skills & build restored!"));
				ReplayMatchChatToPlayer(PC);
				UE_LOG(LogKachiWars, Display, TEXT("KWOnline: reconnected key=%s to exact hero %s (%s, Lv%d)"),
					*ReconnectKey, *SavedHero->GetDisplayName().ToString(), *KWTeam::Name(SavedHero->GetTeam()), SavedHero->GetHeroLevel());
				return;
			}
		}
	}

	// Host gets PlayerHero when unclaimed.
	if (PC->IsLocalController() && PlayerHero && !Claimed.Contains(PlayerHero))
	{
		PlayerHero->SetPlayerControlledState(true);
		ApplyPlayerProfileToHero(PC, PlayerHero);
		if (AKWHeroAIController* Brain = PlayerHero->GetHeroController())
		{
			Brain->SetBrainEnabled(bAutoPlay);
		}
		PC->SetControlledHero(PlayerHero, bAutoPlay);
		return;
	}

	// Track heroes currently reserved for recently disconnected players so new joiners prefer unreserved bots first.
	TSet<AKWHeroCharacter*> ReservedForReconnect;
	for (const TPair<FString, TWeakObjectPtr<AKWHeroCharacter>>& Pair : DisconnectedHeroesByPlayerId)
	{
		if (AKWHeroCharacter* RH = Pair.Value.Get())
		{
			ReservedForReconnect.Add(RH);
		}
	}

	// Pick target team: explicit preference if free, otherwise balance humans (tie -> Blue so P2 opposes Host).
	uint8 TargetTeam = KWTeam::Blue;
	if (PC->PreferredTeam == (int32)KWTeam::Red) TargetTeam = KWTeam::Red;
	else if (PC->PreferredTeam == (int32)KWTeam::Blue) TargetTeam = KWTeam::Blue;
	else TargetTeam = (HumanCount[KWTeam::Red] <= HumanCount[KWTeam::Blue]) ? KWTeam::Red : KWTeam::Blue;

	auto FindFreeBotOnTeam = [&](uint8 Team, bool bAllowReserved) -> AKWHeroCharacter*
	{
		AKWHeroCharacter* FirstFree = nullptr;
		for (AKWHeroCharacter* H : Heroes)
		{
			if (!H || H->GetTeam() != Team || Claimed.Contains(H)) continue;
			if (!bAllowReserved && ReservedForReconnect.Contains(H)) continue;
			if (!PC->PreferredClassId.IsNone() && H->GetClassDef().Id == PC->PreferredClassId)
			{
				return H;
			}
			if (!FirstFree) FirstFree = H;
		}
		return FirstFree;
	};

	AKWHeroCharacter* Picked = FindFreeBotOnTeam(TargetTeam, false);
	if (!Picked)
	{
		Picked = FindFreeBotOnTeam(TargetTeam == KWTeam::Red ? KWTeam::Blue : KWTeam::Red, false);
	}
	if (!Picked)
	{
		Picked = FindFreeBotOnTeam(TargetTeam, true);
	}
	if (!Picked)
	{
		Picked = FindFreeBotOnTeam(TargetTeam == KWTeam::Red ? KWTeam::Blue : KWTeam::Red, true);
	}
	if (!Picked)
	{
		PC->SetSpectatorMode(true);
		PC->ClientToast(NSLOCTEXT("KW", "LanFull", "Match is full — spectating live arena"));
		UE_LOG(LogKachiWars, Display, TEXT("KWLAN: match full — assigned joining spectator (local=%d)"), PC->IsLocalController() ? 1 : 0);
		return;
	}
	if (ReservedForReconnect.Contains(Picked))
	{
		for (auto It = DisconnectedHeroesByPlayerId.CreateIterator(); It; ++It)
		{
			if (It.Value().Get() == Picked)
			{
				It.RemoveCurrent();
			}
		}
	}

	// Apply joining player's chosen Kachi class form cleanly.
	if (!PC->PreferredClassId.IsNone() && Picked->GetClassDef().Id != PC->PreferredClassId)
	{
		Picked->SwapPreviewClass(PC->PreferredClassId);
		Picked->RecomputeStats();
		Picked->SetHealth(Picked->GetMaxHealth());
		Picked->SetMana(Picked->GetMaxMana());
	}
	Picked->SetPlayerControlledState(true);
	ApplyPlayerProfileToHero(PC, Picked);
	if (AKWHeroAIController* Brain = Picked->GetHeroController())
	{
		Brain->SetBrainEnabled(false);
	}
	PC->SetControlledHero(Picked, false);
	Picked->ForceNetUpdate();
	PC->ForceNetUpdate();

	const FString TeamLabel = KWTeam::Name(Picked->GetTeam());
	PC->ClientToast(FText::Format(bOnlineOption
		? NSLOCTEXT("KW", "OnlineJoinedAs", "Joined Online match as {0} ({1} Team)")
		: NSLOCTEXT("KW", "LanJoinedAs", "Joined LAN match as {0} ({1} Team)"),
		Picked->GetDisplayName(), FText::FromString(TeamLabel)));
	ReplayMatchChatToPlayer(PC);
	UE_LOG(LogKachiWars, Display, TEXT("KWLAN: assigned joining player to %s (%s Team)"),
		*Picked->GetDisplayName().ToString(), *TeamLabel);
}

void AKWGameMode::EnsureMarkers()
{
	if (!bMarkersGathered)
	{
		Markers.Gather(GetWorld());
		bMarkersGathered = true;
		const FString CurrentLvl = UGameplayStatics::GetCurrentLevelName(this, true);
		bTropicalUniteMode = Markers.Points.Contains(TEXT("KW.Map.Tropical"))
			|| Markers.Points.Contains(TEXT("KW.Goal.Red.Top1"))
			|| CurrentLvl.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase);
		FVector Min, Max;
		if (Markers.Get(TEXT("KW.CameraBounds.Min"), Min) && Markers.Get(TEXT("KW.CameraBounds.Max"), Max))
		{
			CameraBounds = FBox2D(FVector2D(FMath::Min(Min.X, Max.X), FMath::Min(Min.Y, Max.Y)), FVector2D(FMath::Max(Min.X, Max.X), FMath::Max(Min.Y, Max.Y)));
		}
		else if (bTropicalUniteMode)
		{
			CameraBounds = FBox2D(FVector2D(-6800.f, -4400.f), FVector2D(6800.f, 4400.f));
		}
		UKWCombat::ArenaBounds = CameraBounds;
	}
}

FVector AKWGameMode::GetFountainLocation(uint8 Team) const
{
	FVector Found;
	if (Markers.Get(Team == KWTeam::Red ? TEXT("KW.Fountain.Red") : TEXT("KW.Fountain.Blue"), Found))
	{
		return Found;
	}
	if (Markers.Get(Team == KWTeam::Red ? TEXT("KW.Spawn.Red") : TEXT("KW.Spawn.Blue"), Found))
	{
		return Found;
	}
	if (bTropicalUniteMode)
	{
		return FVector(Team == KWTeam::Red ? -5650.f : 5650.f, 0.f, 650.f);
	}
	return FVector(Team == KWTeam::Red ? -5120.f : 5120.f, 0.f, 0.f);
}

void AKWGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsPendingKillPending())
	{
		return;
	}
	EnsureMarkers();
	const FVector Loc = GetFountainLocation(KWTeam::Red) + FVector(0, 0, 200.f);
	RestartPlayerAtTransform(NewPlayer, FTransform(FRotator::ZeroRotator, Loc));
	if (IsInMainMenu() || IsInRoomLobby() || IsInHeroSelect())
	{
		if (AKWPlayerController* PC = Cast<AKWPlayerController>(NewPlayer))
		{
			if (AKWCameraPawn* Cam = PC->GetCameraPawn())
			{
				Cam->SetMenuShowcaseView(MenuDaisOrigin);
			}
		}
	}
}

bool AKWGameMode::IsInShopZone(uint8 Team, FVector Location) const
{
	const float X = Location.X;
	const float Y = Location.Y;
	if (!bThreeLaneMap && !bSkybridgeMap && !bTropicalUniteMode && FMath::Abs(Y) <= KW_M(20.f) && ((Team == KWTeam::Red && X <= -KW_M(47.f)) || (Team == KWTeam::Blue && X >= KW_M(47.f))))
	{
		return true;
	}
	// 3-Lane Cyber Rift, Skybridge ARAM & base shop proximity
	const FVector BaseShop = Markers.GetOr(Team == KWTeam::Red ? TEXT("KW.Shop.Red") : TEXT("KW.Shop.Blue"), GetFountainLocation(Team));
	if (FVector::Dist2D(BaseShop, Location) <= KW_M(16.f))
	{
		return true;
	}
	for (const FVector& S : SecretShops)
	{
		if (FVector::Dist2D(S, Location) <= KW_M(7.5f))
		{
			return true;
		}
	}
	return false;
}

bool AKWGameMode::IsMatchRunning() const
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	return GS && GS->Phase == EKWMatchPhase::Active;
}

bool AKWGameMode::IsInMainMenu() const
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	return !bPassive && GS && GS->Phase == EKWMatchPhase::Lobby;
}

bool AKWGameMode::IsInRoomLobby() const
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	return !bPassive && GS && GS->Phase == EKWMatchPhase::RoomLobby;
}

bool AKWGameMode::IsInHeroSelect() const
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	return !bPassive && GS && GS->Phase == EKWMatchPhase::HeroSelect;
}

bool AKWGameMode::IsInPreMatch() const
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	return !bPassive && GS && GS->Phase == EKWMatchPhase::PreMatch;
}

void AKWGameMode::StartPlay()
{
	Super::StartPlay();
	if (bAgonesEnabled)
	{
		if (UWorld* AgonesWorld = GetWorld(); AgonesWorld && !AgonesWorld->GetTimerManager().IsTimerActive(AgonesHealthTimer))
		{
			AgonesWorld->GetTimerManager().SetTimer(AgonesHealthTimer, this, &AKWGameMode::TickAgonesHealth, 5.0f, true);
		}
	}
	EnsureMarkers();
	if (TimeScale != 1.f)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, TimeScale);
	}
	const bool bHasMatchMarkers = Markers.Points.Contains(TEXT("KW.Core.Red"))
		|| Markers.Points.Contains(TEXT("KW.HeroSpawn.Red.1"))
		|| Markers.Points.Contains(TEXT("KW.Fountain.Red"))
		|| Markers.Points.Contains(TEXT("KW.Spawn.Red"))
		|| Markers.Points.Contains(TEXT("KW.Goal.Red.Top1"))
		|| bTropicalUniteMode;
	if (!bHasMatchMarkers && !bForceMatch)
	{
		bPassive = true;
		UE_LOG(LogKachiWars, Display, TEXT("KWMatch: no KW.* match markers in this map (%d tags) — passive mode (camera only). Use ?KWForceMatch to force."), Markers.Num());
		return;
	}

	FString ShowArg;
	FParse::Value(FCommandLine::Get(), TEXT("KWUIShow="), ShowArg);
	ShowArg = ShowArg.ToLower();
	if (bHeroSelectOption || ShowArg.Contains(TEXT("hero_select")))
	{
		EnterRoomLobby();
		EnterHeroSelect();
		return;
	}
	const bool bDedicatedLobby = (IsAuthoritativeDedicatedMode() && !bAutoPlay && !bForceMatch && !bNoMenuOption)
		|| (bOnlineOption && bLobbyOption);
	if (bDedicatedLobby || bLobbyOption || ShowArg.Contains(TEXT("room_lobby")))
	{
		if (bDedicatedLobby)
		{
			bOnlineOption = true;
		}
		EnterRoomLobby();
		return;
	}
	const bool bMenuFlag = bMenuOption || ShowArg.Contains(TEXT("menu"));
	const bool bHasNonMenuShow = !ShowArg.IsEmpty() && !ShowArg.Contains(TEXT("menu"));
	const bool bHasAutoShot = FString(FCommandLine::Get()).Contains(TEXT("KWAutoShot"), ESearchCase::IgnoreCase);
	const bool bOpenMenu = bMenuFlag || (!bAutoPlay && !bSpectateOption && !bForceMatch && !bNoMenuOption && !bHasNonMenuShow && !bHasAutoShot);

	if (bOpenMenu)
	{
		EnterMainMenu();
	}
	else
	{
		SetupMatch();
	}
}

void AKWGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(AgonesHealthTimer);
		W->GetTimerManager().ClearTimer(WasmLobbyReturnTimer);
		W->GetTimerManager().ClearTimer(DedicatedResetTimer);
	}
	if (bAgonesEnabled && !bAgonesShutdownSent && (EndPlayReason == EEndPlayReason::Quit || IsEngineExitRequested()))
	{
		bAgonesShutdownSent = true;
		SendAgonesPost(TEXT("/shutdown"));
	}
	Super::EndPlay(EndPlayReason);
}

void AKWGameMode::EnterMainMenu()
{
	MatchChatHistory.Reset();
	MatchChatRateTimes.Reset();
	NextMatchChatSeq = 0;
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (GS)
	{
		GS->Phase = EKWMatchPhase::Lobby;
		GS->KillLimit = KillLimit;
		GS->RedScore = 0;
		GS->BlueScore = 0;
		GS->WinningTeam = -1;
		GS->EndReason.Reset();
	}

	const FVector DaisProbe(0.f, 0.f, GetFountainLocation(KWTeam::Red).Z);
	const FVector Grounded = SnapToGround(DaisProbe, 0.f);
	MenuDaisOrigin = FVector(0.f, 0.f, Grounded.Z - 5.f);

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector SpawnPos = SnapToGround(FVector(0.f, 0.f, MenuDaisOrigin.Z), 133.f);
	// Camera sits at +Y looking toward -Y, so Yaw=+108 deg turns Kachi heroically 3/4 toward the camera and left rail.
	MenuPreviewHero = World->SpawnActor<AKWHeroCharacter>(AKWHeroCharacter::StaticClass(), SpawnPos, FRotator(0.f, 108.f, 0.f), SP);
	if (MenuPreviewHero)
	{
		MenuPreviewHero->InitHero(SelectedPlayerClass, KWTeam::Red, true);
		if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			if (Online->HasExplicitProfileName())
			{
				MenuPreviewHero->SetPlayerProfileName(Online->GetExplicitProfileName());
			}
		}
		if (AKWHeroAIController* C = MenuPreviewHero->GetHeroController())
		{
			C->SetBrainEnabled(false);
			C->SetFrozen(true);
		}
		if (GS)
		{
			GS->PlayerHero = MenuPreviewHero;
		}
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
		{
			if (AKWCameraPawn* Cam = PC->GetCameraPawn())
			{
				Cam->SetMenuShowcaseView(MenuDaisOrigin);
			}
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: entered Main Menu (class=%s, killLimit=%d, teamSize=%d)"), *SelectedPlayerClass.ToString(), KillLimit, TeamSize);
}

// ---------------------------------------------------------------------------------------------------------------------
// Dedicated Server Lifecycle, Online Room Heartbeat & Reconnect Identity Helpers
// ---------------------------------------------------------------------------------------------------------------------

bool AKWGameMode::IsLobbyHost(const AKWPlayerController* PC) const
{
	if (!PC)
	{
		return false;
	}
	if (PC->IsLocalController())
	{
		return true;
	}
	if (const AKWGameState* GS = GetGameState<AKWGameState>())
	{
		if (const FKWLobbyPlayer* Entry = GS->FindLobbyPlayer(PC->LobbyPlayerId))
		{
			return Entry->bIsHost;
		}
	}
	return false;
}

FString AKWGameMode::GetReconnectKey(const AKWPlayerController* PC) const
{
	if (!PC)
	{
		return FString();
	}
	const FString Id = PC->PersistentPlayerId.TrimStartAndEnd();
	if (!Id.IsEmpty())
	{
		return Id;
	}
	return PC->PreferredPlayerName.TrimStartAndEnd();
}

FString AKWGameMode::ResolvePlayerProfileName(const AKWPlayerController* PC) const
{
	if (!PC)
	{
		return FString();
	}
	FString Name = PC->PreferredPlayerName.TrimStartAndEnd();
	if (Name.IsEmpty())
	{
		if (const AKWGameState* GS = GetGameState<AKWGameState>())
		{
			if (const FKWLobbyPlayer* LP = GS->FindLobbyPlayer(PC->LobbyPlayerId))
			{
				Name = LP->PlayerName.TrimStartAndEnd();
			}
		}
	}
	if (Name.IsEmpty() && PC->IsLocalController())
	{
		if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			if (Online->HasExplicitProfileName())
			{
				Name = Online->GetExplicitProfileName();
			}
			else if (bLanOption || bOnlineOption)
			{
				Name = Online->GetLocalPlayerName();
			}
		}
	}
	Name.ReplaceInline(TEXT("_"), TEXT(" "));
	Name.ReplaceInline(TEXT("|"), TEXT(" "));
	Name.ReplaceInline(TEXT("?"), TEXT(""));
	Name.ReplaceInline(TEXT("&"), TEXT(""));
	Name.ReplaceInline(TEXT("\r"), TEXT(""));
	Name.ReplaceInline(TEXT("\n"), TEXT(""));
	Name = Name.TrimStartAndEnd().Left(20);
	// Don't prepend generic anonymous guest fallback IDs (Web_XXXX / Kachi_XXXX) unless in multiplayer where humans need distinguishing.
	if (!bLanOption && !bOnlineOption && !IsAuthoritativeDedicatedMode())
	{
		if (Name.StartsWith(TEXT("Web_"), ESearchCase::IgnoreCase) || Name.StartsWith(TEXT("Kachi_"), ESearchCase::IgnoreCase))
		{
			return FString();
		}
	}
	return Name;
}

void AKWGameMode::ApplyPlayerProfileToHero(AKWPlayerController* PC, AKWHeroCharacter* Hero)
{
	if (!PC || !Hero)
	{
		return;
	}
	const FString ProfileName = ResolvePlayerProfileName(PC);
	if (!ProfileName.IsEmpty())
	{
		Hero->SetPlayerProfileName(ProfileName);
	}
}

void AKWGameMode::HandlePlayerProfileNameUpdate(AKWPlayerController* PC, const FString& RawProfileName)
{
	if (!PC)
	{
		return;
	}
	FString Clean = RawProfileName.TrimStartAndEnd();
	Clean.ReplaceInline(TEXT("_"), TEXT(" "));
	Clean.ReplaceInline(TEXT("|"), TEXT(" "));
	Clean.ReplaceInline(TEXT("?"), TEXT(""));
	Clean.ReplaceInline(TEXT("&"), TEXT(""));
	Clean.ReplaceInline(TEXT("\r"), TEXT(""));
	Clean.ReplaceInline(TEXT("\n"), TEXT(""));
	Clean = Clean.TrimStartAndEnd().Left(20);
	if (Clean.IsEmpty())
	{
		return;
	}
	PC->PreferredPlayerName = Clean;
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		bool bUpdatedHost = false;
		for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
		{
			if (LP.PlayerId == PC->LobbyPlayerId)
			{
				LP.PlayerName = Clean;
				bUpdatedHost = LP.bIsHost;
				break;
			}
		}
		if (bUpdatedHost || IsLobbyHost(PC))
		{
			GS->LobbyName = Clean;
			OnlineRoomName = Clean;
			if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				Online->SetActiveRoomName(Clean, Clean);
			}
			SyncOnlineHeartbeat();
		}
		GS->ForceNetUpdate();
	}
	if (AKWHeroCharacter* H = PC->GetHero())
	{
		H->SetPlayerProfileName(Clean);
	}
	if (PC->IsLocalController() && MenuPreviewHero)
	{
		MenuPreviewHero->SetPlayerProfileName(Clean);
	}
}

FString AKWGameMode::GetOnlinePhaseString() const
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS)
	{
		return TEXT("LOBBY");
	}
	switch (GS->Phase)
	{
	case EKWMatchPhase::RoomLobby:  return TEXT("LOBBY");
	case EKWMatchPhase::HeroSelect: return TEXT("PICKING");
	case EKWMatchPhase::PreMatch:   return TEXT("LOADING");
	case EKWMatchPhase::Active:     return TEXT("ACTIVE");
	case EKWMatchPhase::Ended:      return TEXT("ENDED");
	default:                        return TEXT("LOBBY");
	}
}

void AKWGameMode::InitOnlineHeartbeatIfConfigured(const FString& InitialPhase)
{
	const bool bHasConfig = !OnlineApiUrl.IsEmpty() || !OnlineRoomId.IsEmpty() || !OnlineMatchId.IsEmpty() || !OnlineRoomName.IsEmpty() || !OnlinePublicEndpoint.IsEmpty();
	if (!bHasConfig)
	{
		return;
	}
	UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	if (!Online)
	{
		return;
	}
	if (!OnlineApiUrl.IsEmpty() && !Online->GetServerApiUrl().Equals(OnlineApiUrl, ESearchCase::IgnoreCase))
	{
		Online->SetServerApiUrl(OnlineApiUrl, false);
	}
	const bool bIsAuthDedicated = IsAuthoritativeDedicatedMode();
	if (Online->IsRoomHeartbeatActive())
	{
		if (OnlineRoomId.IsEmpty())
		{
			OnlineRoomId = Online->GetActiveRoomId();
		}
		SyncOnlineHeartbeat();
		// Always arm the empty-host watchdog even after ServerTravel when heartbeat was already running.
		if (bIsAuthDedicated && !OnlineMatchId.IsEmpty() && CountActiveHumanPlayers() == 0)
		{
			ScheduleDedicatedResetIfEmpty(90.0f);
		}
		return;
	}
	const FString MapShort = UGameplayStatics::GetCurrentLevelName(this, true);
	const FString RoomId = !OnlineRoomId.IsEmpty()
		? OnlineRoomId
		: (!OnlineMatchId.IsEmpty() ? OnlineMatchId : FGuid::NewGuid().ToString(EGuidFormats::DigitsLower).Left(12));
	if (OnlineRoomId.IsEmpty())
	{
		OnlineRoomId = RoomId;
	}
	const FString RoomName = !OnlineRoomName.IsEmpty() ? OnlineRoomName
		: (bIsAuthDedicated ? TEXT("Kachi Wars Dedicated")
			: (!Online->GetLocalPlayerName().IsEmpty() ? Online->GetLocalPlayerName() : TEXT("Kachi Wars Online Lobby")));
	FString Endpoint = OnlinePublicEndpoint;
	if (Endpoint.IsEmpty())
	{
		int32 Port = UKWLanSubsystem::GamePort;
		if (const UWorld* W = GetWorld(); W && W->URL.Port > 0)
		{
			Port = W->URL.Port;
		}
		if (const UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			Endpoint = FString::Printf(TEXT("%s:%d"), *Lan->GetLocalIPv4(), Port);
		}
		else
		{
			Endpoint = FString::Printf(TEXT("127.0.0.1:%d"), Port);
		}
	}
	Online->StartRoomHeartbeat(RoomId, RoomName, Endpoint, MapShort, TeamSize, KillLimit, bFillWithBots, bIsAuthDedicated, InitialPhase, OnlineMatchId);
	// Watchdog for per-match spawned dedicated servers: if no playing account ever connects, shut down cleanly instead of idling forever.
	if (bIsAuthDedicated && !OnlineMatchId.IsEmpty() && CountActiveHumanPlayers() == 0)
	{
		ScheduleDedicatedResetIfEmpty(90.0f);
	}
}

void AKWGameMode::SyncOnlineHeartbeat()
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	if (!GS || !Online || !Online->IsRoomHeartbeatActive())
	{
		return;
	}
	const FString CurrentMapShort = UGameplayStatics::GetCurrentLevelName(this, true);
	Online->UpdateRoomHeartbeatStats(GS->ActivePlayerCount, TeamSize * 2, GetOnlinePhaseString(), TeamSize, KillLimit, CurrentMapShort);
}

void AKWGameMode::ScheduleDedicatedResetIfEmpty(float DelaySeconds)
{
	if (!IsAuthoritativeDedicatedMode())
	{
		return;
	}
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(DedicatedResetTimer);
		W->GetTimerManager().SetTimer(DedicatedResetTimer, this, &AKWGameMode::ExecuteDedicatedReset, FMath::Max(1.0f, DelaySeconds), false);
		UE_LOG(LogKachiWars, Display, TEXT("KWOnline: Dedicated server empty — scheduling clean %s in %.1fs"),
			bAgonesEnabled ? TEXT("Agones shutdown") : TEXT("Room Lobby reset"), DelaySeconds);
	}
}

void AKWGameMode::CancelDedicatedReset()
{
	if (UWorld* W = GetWorld())
	{
		if (W->GetTimerManager().IsTimerActive(DedicatedResetTimer))
		{
			W->GetTimerManager().ClearTimer(DedicatedResetTimer);
			UE_LOG(LogKachiWars, Display, TEXT("KWOnline: Human joined/reconnected — cancelled pending Dedicated Server reset"));
		}
	}
}

void AKWGameMode::ExecuteDedicatedReset()
{
	if (!IsAuthoritativeDedicatedMode())
	{
		return;
	}
	if (CountActiveHumanPlayers() > 0)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (const UNetDriver* Net = World->GetNetDriver(); Net && Net->ClientConnections.Num() > 0)
	{
		ScheduleDedicatedResetIfEmpty(30.f); // somebody is still loading in; a dead connection times out by itself
		return;
	}
	DisconnectedHeroesByPlayerId.Reset();
	VerifiedPlayersByPlayerId.Reset();
	World->GetTimerManager().ClearTimer(EconomyTimer);
	World->GetTimerManager().ClearTimer(PerfTimer);
	World->GetTimerManager().ClearTimer(HeroSelectTimer);
	World->GetTimerManager().ClearTimer(PreMatchTimer);
	World->GetTimerManager().ClearTimer(PreMatchFightClearTimer);
	World->GetTimerManager().ClearTimer(DedicatedResetTimer);

	if (bAgonesEnabled)
	{
		if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			Online->StopRoomHeartbeat();
		}
		World->GetTimerManager().ClearTimer(AgonesHealthTimer);
		if (!bAgonesShutdownSent)
		{
			bAgonesShutdownSent = true;
			SendAgonesPost(TEXT("/shutdown"));
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWAgones: Clean empty-server teardown complete — requested sidecar /shutdown"));
		return;
	}

	// Per-match spawned dedicated servers (webhook/docker/process orchestrator with -KWMatchId=...) should remove
	// their lobby entry immediately via DELETE /api/rooms/:id and exit cleanly once that HTTP call completes (or after 1.5 s max).
	if (!OnlineMatchId.IsEmpty())
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWOnline: No playing accounts in match server (%s) — clearing room and exiting cleanly"), *OnlineMatchId);
		World->GetTimerManager().ClearTimer(DedicatedExitFallbackTimer);
		World->GetTimerManager().SetTimer(DedicatedExitFallbackTimer, this, &AKWGameMode::ExecuteDedicatedProcessExit, 1.5f, false);
		if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			TWeakObjectPtr<AKWGameMode> WeakThis(this);
			Online->StopRoomHeartbeat([WeakThis]()
			{
				if (AKWGameMode* Self = WeakThis.Get())
				{
					Self->ExecuteDedicatedProcessExit();
				}
				else
				{
					FPlatformMisc::RequestExit(false);
				}
			});
		}
		else
		{
			ExecuteDedicatedProcessExit();
		}
		return;
	}

	const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
	const FString ListenPrefix = IsRunningDedicatedServer() ? TEXT("") : TEXT("?listen?KWDedicated=1");
	const FString Url = FString::Printf(TEXT("%s%s?KWOnline=1?KWLobby=1?KWTeamSize=%d?KWKillLimit=%d?KWFillBots=%d"),
		*Level, *ListenPrefix, TeamSize, KillLimit, bFillWithBots ? 1 : 0);
	UE_LOG(LogKachiWars, Display, TEXT("KWOnline: Executing 24/7 Dedicated Server clean reset -> %s"), *Url);
	World->ServerTravel(Url, true);
}

void AKWGameMode::ExecuteDedicatedProcessExit()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DedicatedExitFallbackTimer);
	}
	if (CountActiveHumanPlayers() > 0)
	{
		return;
	}
	FPlatformMisc::RequestExit(false);
}

void AKWGameMode::InitAgonesSidecarIfConfigured(const FString& Options)
{
	bAgonesEnabled = false;
	bAgonesShutdownSent = false;
	AgonesHttpPort = 9358;

	if (!IsAuthoritativeDedicatedMode())
	{
		return;
	}

	FString AgonesFlagVal;
	const bool bAgonesFlag = ReadOption(Options, TEXT("KWAgones"), AgonesFlagVal) && AgonesFlagVal != TEXT("0");
	const FString EnvAgonesPort = FPlatformMisc::GetEnvironmentVariable(TEXT("AGONES_SDK_HTTP_PORT")).TrimStartAndEnd();
	if (!bAgonesFlag && EnvAgonesPort.IsEmpty())
	{
		return;
	}

	if (!EnvAgonesPort.IsEmpty() && EnvAgonesPort.IsNumeric())
	{
		const int32 ParsedPort = FCString::Atoi(*EnvAgonesPort);
		if (ParsedPort > 0 && ParsedPort <= 65535)
		{
			AgonesHttpPort = ParsedPort;
		}
	}

	bAgonesEnabled = true;
	UE_LOG(LogKachiWars, Display, TEXT("KWAgones: Sidecar hooks enabled on http://127.0.0.1:%d"), AgonesHttpPort);
	SendAgonesPost(TEXT("/ready"));

	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(AgonesHealthTimer, this, &AKWGameMode::TickAgonesHealth, 5.0f, true);
	}
}

void AKWGameMode::SendAgonesPost(const TCHAR* EndpointPath)
{
#if !PLATFORM_WASM
	if (!bAgonesEnabled || !EndpointPath || *EndpointPath == TEXT('\0'))
	{
		return;
	}
	if (!FModuleManager::Get().IsModuleLoaded(TEXT("HTTP")))
	{
		if (IsEngineExitRequested() || FModuleManager::Get().LoadModule(TEXT("HTTP")) == nullptr)
		{
			return;
		}
	}

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:%d%s"), AgonesHttpPort, EndpointPath);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(Url);
	Req->SetVerb(TEXT("POST"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetContentAsString(TEXT("{}"));
	Req->SetTimeout(3.0f);

	const FString EndpointCopy(EndpointPath);
	Req->OnProcessRequestComplete().BindLambda(
		[EndpointCopy](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
		{
			const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
			if (!bSucceeded || Code < 200 || Code >= 300)
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWAgones: POST %s failed (ok=%d code=%d)"), *EndpointCopy, bSucceeded ? 1 : 0, Code);
			}
			else if (EndpointCopy != TEXT("/health"))
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWAgones: POST %s -> HTTP %d"), *EndpointCopy, Code);
			}
		});
	Req->ProcessRequest();
#else
	(void)EndpointPath;
#endif
}

void AKWGameMode::TickAgonesHealth()
{
	if (!bAgonesEnabled || bAgonesShutdownSent)
	{
		if (UWorld* W = GetWorld())
		{
			W->GetTimerManager().ClearTimer(AgonesHealthTimer);
		}
		return;
	}
	SendAgonesPost(TEXT("/health"));
}

FString AKWGameMode::BuildMatchResultSummaryJson(uint8 WinningTeam, const FString& Reason) const
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);

	FString EffectiveMatchId = OnlineMatchId;
	if (EffectiveMatchId.IsEmpty() && !ActiveMatchReportId.IsEmpty())
	{
		EffectiveMatchId = ActiveMatchReportId;
	}
	if (EffectiveMatchId.IsEmpty() && Online && !Online->GetActiveWebMatchId().IsEmpty())
	{
		EffectiveMatchId = Online->GetActiveWebMatchId();
	}
	if (EffectiveMatchId.IsEmpty())
	{
		EffectiveMatchId = OnlineRoomId;
	}
	if (EffectiveMatchId.IsEmpty() && Online)
	{
		EffectiveMatchId = Online->GetActiveRoomId();
	}

	TMap<const AKWHeroCharacter*, const AKWPlayerController*> HeroToPC;
	if (const UWorld* W = GetWorld())
	{
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			if (const AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
			{
				if (const AKWHeroCharacter* Controlled = PC->GetHero())
				{
					HeroToPC.Add(Controlled, PC);
				}
			}
		}
	}

	TMap<const AKWHeroCharacter*, FString> DisconnectedHeroToId;
	for (const TPair<FString, TWeakObjectPtr<AKWHeroCharacter>>& Pair : DisconnectedHeroesByPlayerId)
	{
		if (const AKWHeroCharacter* DH = Pair.Value.Get())
		{
			DisconnectedHeroToId.Add(DH, Pair.Key);
		}
	}

	TSharedRef<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetStringField(TEXT("matchId"), EffectiveMatchId);
	const FString EffectiveRoomId = !OnlineRoomId.IsEmpty()
		? OnlineRoomId
		: (Online ? Online->GetActiveRoomId() : FString());
	if (!EffectiveRoomId.IsEmpty())
	{
		RootObj->SetStringField(TEXT("roomId"), EffectiveRoomId);
	}
	RootObj->SetStringField(TEXT("mapName"), UGameplayStatics::GetCurrentLevelName(this, true));
	RootObj->SetNumberField(TEXT("winningTeam"), static_cast<int32>(WinningTeam));
	RootObj->SetStringField(TEXT("reason"), Reason);
	RootObj->SetNumberField(TEXT("durationSec"), GS ? FMath::RoundToInt(GS->GetMatchTime()) : 0);
	RootObj->SetNumberField(TEXT("redScore"), GS ? (GS->IsUniteMode() ? GS->GetUniteScore(KWTeam::Red) : GS->RedScore) : 0);
	RootObj->SetNumberField(TEXT("blueScore"), GS ? (GS->IsUniteMode() ? GS->GetUniteScore(KWTeam::Blue) : GS->BlueScore) : 0);

	TArray<TSharedPtr<FJsonValue>> PlayersArr;
	PlayersArr.Reserve(Heroes.Num());
	int32 BotCounter = 0;

	for (const AKWHeroCharacter* Hero : Heroes)
	{
		if (!Hero)
		{
			continue;
		}
		TSharedRef<FJsonObject> PObj = MakeShared<FJsonObject>();

		FString PlayerIdStr;
		FString PlayerNameStr;
		bool bIsBotEntry = true;

		if (const AKWPlayerController* const* FoundPC = HeroToPC.Find(Hero); FoundPC && *FoundPC)
		{
			const AKWPlayerController* PC = *FoundPC;
			PlayerIdStr = !PC->PersistentPlayerId.IsEmpty()
				? PC->PersistentPlayerId
				: ((PC->IsLocalController() && Online && !Online->GetPersistentPlayerId().IsEmpty())
					? Online->GetPersistentPlayerId()
					: FString::Printf(TEXT("pc_%d"), PC->LobbyPlayerId));
			PlayerNameStr = !PC->PreferredPlayerName.IsEmpty()
				? PC->PreferredPlayerName
				: ((PC->IsLocalController() && Online && !Online->GetLocalPlayerName().IsEmpty())
					? Online->GetLocalPlayerName()
					: Hero->GetDisplayName().ToString());
			bIsBotEntry = false;
		}
		else if (const FString* ReconnectId = DisconnectedHeroToId.Find(Hero); ReconnectId && !ReconnectId->IsEmpty())
		{
			PlayerIdStr = *ReconnectId;
			PlayerNameStr = !Hero->GetPlayerProfileName().IsEmpty()
				? Hero->GetPlayerProfileName()
				: Hero->GetDisplayName().ToString();
			bIsBotEntry = false;
		}
		else
		{
			++BotCounter;
			PlayerIdStr = FString::Printf(TEXT("bot_%d_%d"), static_cast<int32>(Hero->GetTeam()), BotCounter);
			PlayerNameStr = Hero->GetDisplayName().ToString();
		}

		FString HeroIdStr = Hero->GetClassDef().Id.ToString();
		if (const FKWVerifiedPlayerInfo* VerifiedEntry = VerifiedPlayersByPlayerId.Find(PlayerIdStr))
		{
			if (!VerifiedEntry->RawHeroId.IsEmpty())
			{
				HeroIdStr = VerifiedEntry->RawHeroId;
			}
		}

		PObj->SetStringField(TEXT("playerId"), PlayerIdStr);
		PObj->SetStringField(TEXT("name"), PlayerNameStr);
		PObj->SetStringField(TEXT("heroId"), HeroIdStr);
		PObj->SetNumberField(TEXT("team"), static_cast<int32>(Hero->GetTeam()));
		PObj->SetNumberField(TEXT("kills"), Hero->Kills);
		PObj->SetNumberField(TEXT("deaths"), Hero->Deaths);
		PObj->SetNumberField(TEXT("assists"), Hero->Assists);
		PObj->SetNumberField(TEXT("gold"), FMath::RoundToInt(FMath::Max(Hero->GetNetWorth(), Hero->GetGold())));
		PObj->SetBoolField(TEXT("isBot"), bIsBotEntry);
		PlayersArr.Add(MakeShared<FJsonValueObject>(PObj));
	}

	RootObj->SetArrayField(TEXT("players"), PlayersArr);

	FString OutJson;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
	FJsonSerializer::Serialize(RootObj, Writer);
	return OutJson;
}

void AKWGameMode::PostDedicatedMatchResult(const FString& SummaryJson)
{
#if !PLATFORM_WASM
	if (OnlineApiUrl.IsEmpty() || SummaryJson.IsEmpty())
	{
		return;
	}
	if (!FModuleManager::Get().IsModuleLoaded(TEXT("HTTP")))
	{
		if (IsEngineExitRequested() || FModuleManager::Get().LoadModule(TEXT("HTTP")) == nullptr)
		{
			return;
		}
	}

	FString BaseApi = OnlineApiUrl.TrimStartAndEnd();
	while (BaseApi.EndsWith(TEXT("/")))
	{
		BaseApi.LeftChopInline(1);
	}
	const FString Url = FString::Printf(TEXT("%s/api/internal/match-result"), *BaseApi);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(Url);
	Req->SetVerb(TEXT("POST"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	if (!OnlineAuthSecret.IsEmpty())
	{
		Req->SetHeader(TEXT("X-KW-Auth-Secret"), OnlineAuthSecret);
	}
	Req->SetContentAsString(SummaryJson);
	Req->SetTimeout(10.0f);

	const FString MatchIdCopy = !OnlineMatchId.IsEmpty()
		? OnlineMatchId
		: (!ActiveMatchReportId.IsEmpty() ? ActiveMatchReportId : OnlineRoomId);
	Req->OnProcessRequestComplete().BindLambda(
		[MatchIdCopy](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
		{
			const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
			if (!bSucceeded || Code < 200 || Code >= 300)
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWOnline: POST /api/internal/match-result matchId=%s failed (ok=%d code=%d)"),
					*MatchIdCopy, bSucceeded ? 1 : 0, Code);
			}
			else
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWOnline: Reported match result matchId=%s -> HTTP %d"), *MatchIdCopy, Code);
			}
		});
	Req->ProcessRequest();
#else
	(void)SummaryJson;
#endif
}

void AKWGameMode::TriggerWasmLobbyReturn()
{
#if PLATFORM_WASM
	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		Online->NotifyWebLobbyMatchEnded(!LastMatchSummaryJson.IsEmpty() ? LastMatchSummaryJson : TEXT("{}"));
	}
#endif
}

// ---------------------------------------------------------------------------------------------------------------------
// Pre-Match Multiplayer Room Lobby & Character Selection (LAN active now, Online Dedicated Server enabled)
// ---------------------------------------------------------------------------------------------------------------------

void AKWGameMode::EnterRoomLobby()
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!World || !GS)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(HeroSelectTimer);
	CancelDedicatedReset();
	DisconnectedHeroesByPlayerId.Reset();

	const FVector DaisProbe(0.f, 0.f, GetFountainLocation(KWTeam::Red).Z);
	const FVector Grounded = SnapToGround(DaisProbe, 0.f);
	MenuDaisOrigin = FVector(0.f, 0.f, Grounded.Z - 5.f);

	const bool bIsDedicated = IsAuthoritativeDedicatedMode();
	const bool bOnlineRunning = bOnlineOption || bIsDedicated || bDedicatedLobbyOption
		|| !OnlineRoomId.IsEmpty() || !OnlineMatchId.IsEmpty() || !OnlineApiUrl.IsEmpty() || !OnlinePublicEndpoint.IsEmpty();
	const bool bLanRunning = bLanOption || bOnlineRunning || World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer;
	GS->Phase = EKWMatchPhase::RoomLobby;
	GS->LobbyMapName = UGameplayStatics::GetCurrentLevelName(this, true);
	GS->KillLimit = KillLimit;
	GS->TeamSize = TeamSize;
	GS->bFillWithBots = bFillWithBots;
	GS->SlotBotMask = SlotBotMask;
	GS->PreMatchStage = EKWPreMatchStage::None;
	GS->RedScore = 0;
	GS->BlueScore = 0;
	GS->WinningTeam = -1;
	GS->EndReason.Reset();
	GS->bIsLanMatch = bLanRunning;
	GS->SessionTransport = bOnlineRunning ? EKWSessionTransport::Online
		: (bLanRunning ? EKWSessionTransport::Lan : EKWSessionTransport::Local);
	GS->LobbyPlayers.Reset();
	LobbyJoinTimes.Reset();
	GS->LobbyChat.Reset();

	InitOnlineHeartbeatIfConfigured(TEXT("LOBBY"));

	if (bOnlineRunning)
	{
		const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
		if (!OnlineRoomName.IsEmpty())
		{
			GS->LobbyName = OnlineRoomName;
		}
		else if (bIsDedicated)
		{
			GS->LobbyName = TEXT("Kachi Wars Online Server");
		}
		else if (Online && !Online->GetLocalPlayerName().IsEmpty())
		{
			GS->LobbyName = Online->GetLocalPlayerName();
		}
		else if (const UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			GS->LobbyName = Lan->GetLocalPlayerName();
		}
		else
		{
			GS->LobbyName = TEXT("Kachi Wars Online Lobby");
		}

		if (!OnlinePublicEndpoint.IsEmpty())
		{
			GS->LanHostAddress = OnlinePublicEndpoint;
		}
		else if (Online && !Online->GetActiveEndpoint().IsEmpty())
		{
			GS->LanHostAddress = Online->GetActiveEndpoint();
		}
		else if (const UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			GS->LanHostAddress = FString::Printf(TEXT("%s:%d"), *Lan->GetLocalIPv4(), UKWLanSubsystem::GamePort);
		}
	}
	else
	{
		const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
		UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this);
		if (Online && !Online->GetLocalPlayerName().IsEmpty())
		{
			GS->LobbyName = Online->GetLocalPlayerName();
		}
		else if (Lan && !Lan->GetLocalPlayerName().IsEmpty())
		{
			GS->LobbyName = Lan->GetLocalPlayerName();
		}
		else
		{
			GS->LobbyName = TEXT("Kachi Wars LAN Lobby");
		}
		if (Lan && bLanRunning)
		{
			GS->LanHostAddress = FString::Printf(TEXT("%s:%d"), *Lan->GetLocalIPv4(), UKWLanSubsystem::GamePort);
			Lan->StartHostBeacon(TeamSize, KillLimit, SelectedPlayerClass, TEXT("LOBBY"));
		}
	}

	if (bOnlineRunning && bLanRunning && !bIsDedicated)
	{
		if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			Lan->StartHostBeacon(TeamSize, KillLimit, SelectedPlayerClass, TEXT("LOBBY"));
		}
	}

	LobbyAddSystemChat(bOnlineRunning
		? FString::Printf(TEXT("Online Server Lobby open (%s)"), !GS->LanHostAddress.IsEmpty() ? *GS->LanHostAddress : TEXT("Dedicated"))
		: (bLanRunning
			? FString::Printf(TEXT("LAN Lobby open at %s"), *GS->LanHostAddress)
			: TEXT("Match Lobby open — pick a seat!")));

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
		{
			RegisterLobbyPlayer(PC);
			if (AKWCameraPawn* Cam = PC->GetCameraPawn())
			{
				Cam->SetMenuShowcaseView(MenuDaisOrigin);
			}
		}
	}
	SyncLobbyBeacon();
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: entered Room Lobby (online=%d, dedicated=%d, lan=%d, teamSize=%d, killLimit=%d, members=%d)"),
		bOnlineRunning ? 1 : 0, bIsDedicated ? 1 : 0, bLanRunning ? 1 : 0, TeamSize, KillLimit, GS->LobbyPlayers.Num());
}

void AKWGameMode::RegisterLobbyPlayer(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS)
	{
		return;
	}
	if (IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer() && PC->IsLocalController())
	{
		return;
	}
	if (PC->LobbyPlayerId != 0 && GS->FindLobbyPlayer(PC->LobbyPlayerId))
	{
		return;
	}
	PC->LobbyPlayerId = NextLobbyPlayerId++;

	FString Name = PC->PreferredPlayerName;
	if (Name.IsEmpty())
	{
		if (PC->IsLocalController())
		{
			if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				Name = Online->GetLocalPlayerName();
			}
			if (Name.IsEmpty())
			{
				if (const UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
				{
					Name = Lan->GetLocalPlayerName();
				}
			}
		}
		if (Name.IsEmpty())
		{
			Name = FString::Printf(TEXT("Player %d"), PC->LobbyPlayerId);
		}
	}

	auto FindFreeSlot = [&](uint8 Team, int32 MaxSlots) -> int32
	{
		for (int32 S = 0; S < MaxSlots; ++S)
		{
			if (!GS->FindSlotOccupant(Team, S))
			{
				return S;
			}
		}
		return INDEX_NONE;
	};

	int32 RedCount = 0, BlueCount = 0;
	for (const FKWLobbyPlayer& Existing : GS->LobbyPlayers)
	{
		if (Existing.Team == KWTeam::Red) ++RedCount;
		else if (Existing.Team == KWTeam::Blue) ++BlueCount;
	}

	uint8 AssignedTeam = KWTeam::Red;
	int32 AssignedSlot = INDEX_NONE;
	if (PC->PreferredTeam == 2 || (PC->IsLocalController() && bSpectateOption))
	{
		AssignedTeam = 2;
		AssignedSlot = FindFreeSlot(2, 4);
		if (AssignedSlot == INDEX_NONE) AssignedSlot = 0;
	}
	else
	{
		uint8 FirstTeam = (PC->PreferredTeam == (int32)KWTeam::Red) ? KWTeam::Red
			: ((PC->PreferredTeam == (int32)KWTeam::Blue) ? KWTeam::Blue
				: (RedCount <= BlueCount ? KWTeam::Red : KWTeam::Blue));
		AssignedSlot = FindFreeSlot(FirstTeam, TeamSize);
		if (AssignedSlot != INDEX_NONE)
		{
			AssignedTeam = FirstTeam;
		}
		else
		{
			const uint8 OtherTeam = FirstTeam == KWTeam::Red ? KWTeam::Blue : KWTeam::Red;
			AssignedSlot = FindFreeSlot(OtherTeam, TeamSize);
			if (AssignedSlot != INDEX_NONE)
			{
				AssignedTeam = OtherTeam;
			}
			else
			{
				// All team seats full -> seat cleanly in a Broadcast Spectator Channel!
				AssignedTeam = 2;
				AssignedSlot = FindFreeSlot(2, 4);
				if (AssignedSlot == INDEX_NONE) AssignedSlot = 0;
			}
		}
	}

	bool bHasHost = false;
	for (const FKWLobbyPlayer& Existing : GS->LobbyPlayers)
	{
		if (Existing.bIsHost)
		{
			bHasHost = true;
			break;
		}
	}

	FKWLobbyPlayer Entry;
	Entry.PlayerId = PC->LobbyPlayerId;
	Entry.PlayerName = Name;
	Entry.Team = AssignedTeam;
	Entry.SlotIndex = AssignedSlot;
	Entry.SelectedClass = PC->PreferredClassId.IsNone() ? SelectedPlayerClass : UKWHeroData::GetClassDef(PC->PreferredClassId).Id;
	Entry.bIsHost = PC->IsLocalController() || (IsAuthoritativeDedicatedMode() && !bHasHost);
	Entry.bReady = false;
	Entry.bLockedIn = false;
	GS->LobbyPlayers.Add(Entry);
	LobbyJoinTimes.Add(Entry.PlayerId, FPlatformTime::Seconds());

	// Lobby name always matches the host's PC Worth profile name.
	if (Entry.bIsHost && !Entry.PlayerName.IsEmpty())
	{
		GS->LobbyName = Entry.PlayerName;
		OnlineRoomName = Entry.PlayerName;
		if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			Online->SetActiveRoomName(Entry.PlayerName, Entry.PlayerName);
		}
		GS->ForceNetUpdate();
		SyncOnlineHeartbeat();
	}

	const FString RoleTag = AssignedTeam == 2
		? FString::Printf(TEXT("Broadcast Channel %d"), AssignedSlot + 1)
		: (AssignedTeam == KWTeam::Red ? TEXT("Red Team") : TEXT("Blue Team"));
	LobbyAddSystemChat(Entry.bIsHost && IsAuthoritativeDedicatedMode()
		? FString::Printf(TEXT("%s joined the lobby (%s) — assigned Lobby Host"), *Entry.PlayerName, *RoleTag)
		: FString::Printf(TEXT("%s joined the lobby (%s)"), *Entry.PlayerName, *RoleTag));
	UE_LOG(LogKachiWars, Display, TEXT("KWLAN: lobby player registered id=%d name=%s team=%d slot=%d host=%d"),
		Entry.PlayerId, *Entry.PlayerName, Entry.Team, Entry.SlotIndex, Entry.bIsHost ? 1 : 0);
}

void AKWGameMode::RemoveLobbyPlayer(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || PC->LobbyPlayerId == 0)
	{
		return;
	}
	bool bRemovedWasHost = false;
	FString LeftName;
	for (int32 I = GS->LobbyPlayers.Num() - 1; I >= 0; --I)
	{
		if (GS->LobbyPlayers[I].PlayerId == PC->LobbyPlayerId)
		{
			bRemovedWasHost = bRemovedWasHost || GS->LobbyPlayers[I].bIsHost;
			LeftName = GS->LobbyPlayers[I].PlayerName;
			GS->LobbyPlayers.RemoveAt(I);
		}
	}
	if (!LeftName.IsEmpty())
	{
		const double* JoinTime = LobbyJoinTimes.Find(PC->LobbyPlayerId);
		const bool bInstantDrop = !PC->IsLocalController() && JoinTime && (FPlatformTime::Seconds() - *JoinTime) < 2.0;
		LobbyJoinTimes.Remove(PC->LobbyPlayerId);
		if (bInstantDrop)
		{
			LobbyAddSystemChat(FString::Printf(TEXT("%s disconnected immediately — ensure both PCs run the same KachiWars build!"), *LeftName));
			UE_LOG(LogKachiWars, Warning, TEXT("KWLAN: %s dropped within 2s of joining lobby (likely ActorChannelFailure / build version mismatch)"), *LeftName);
		}
		else
		{
			LobbyAddSystemChat(FString::Printf(TEXT("%s left the lobby"), *LeftName));
		}
	}
	if (bRemovedWasHost && GS->LobbyPlayers.Num() > 0)
	{
		int32 PromoteIdx = INDEX_NONE;
		for (int32 I = 0; I < GS->LobbyPlayers.Num(); ++I)
		{
			if (GS->LobbyPlayers[I].Team <= KWTeam::Blue)
			{
				PromoteIdx = I;
				break;
			}
		}
		if (PromoteIdx == INDEX_NONE)
		{
			PromoteIdx = 0;
		}
		GS->LobbyPlayers[PromoteIdx].bIsHost = true;
		const FString NewHostName = GS->LobbyPlayers[PromoteIdx].PlayerName;
		if (!NewHostName.IsEmpty())
		{
			GS->LobbyName = NewHostName;
			OnlineRoomName = NewHostName;
			if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				Online->SetActiveRoomName(NewHostName, NewHostName);
			}
			GS->ForceNetUpdate();
			SyncOnlineHeartbeat();
		}
		LobbyAddSystemChat(FString::Printf(TEXT("%s is now the Lobby Host"), *NewHostName));
		UE_LOG(LogKachiWars, Display, TEXT("KWOnline: promoted %s (id=%d) to Lobby Host"),
			*GS->LobbyPlayers[PromoteIdx].PlayerName, GS->LobbyPlayers[PromoteIdx].PlayerId);
		GS->ForceNetUpdate();
	}
}

void AKWGameMode::LobbyAddSystemChat(const FString& Message)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || Message.IsEmpty())
	{
		return;
	}
	FKWLobbyChatMessage Line;
	Line.Sender = TEXT("SYSTEM");
	Line.Text = Message;
	Line.Team = 255;
	GS->LobbyChat.Add(Line);
	if (GS->LobbyChat.Num() > 28)
	{
		GS->LobbyChat.RemoveAt(0, GS->LobbyChat.Num() - 28);
	}
}

void AKWGameMode::SyncLobbyBeacon()
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS)
	{
		return;
	}
	int32 Players = 0, Specs = 0;
	for (const FKWLobbyPlayer& P : GS->LobbyPlayers)
	{
		if (P.Team == 2) ++Specs;
		else if (P.Team <= KWTeam::Blue) ++Players;
	}
	GS->ActivePlayerCount = Players;
	GS->SpectatorCount = Specs;
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
	{
		if (Lan->IsHostBeaconActive())
		{
			Lan->UpdateHostBeaconStats(Players, TeamSize * 2, GetOnlinePhaseString(), TeamSize, KillLimit);
		}
	}
	SyncOnlineHeartbeat();
}

void AKWGameMode::LobbyJoinSlot(AKWPlayerController* PC, uint8 Team, int32 SlotIndex)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || GS->Phase != EKWMatchPhase::RoomLobby || Team > 2)
	{
		return;
	}
	const int32 MaxSlot = Team == 2 ? 4 : TeamSize;
	if (SlotIndex < 0 || SlotIndex >= MaxSlot)
	{
		return;
	}
	if (const FKWLobbyPlayer* Occupant = GS->FindSlotOccupant(Team, SlotIndex))
	{
		if (Occupant->PlayerId != PC->LobbyPlayerId)
		{
			return;
		}
	}
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.PlayerId == PC->LobbyPlayerId)
		{
			if (LP.Team == Team && LP.SlotIndex == SlotIndex)
			{
				return;
			}
			LP.Team = Team;
			LP.SlotIndex = SlotIndex;
			LP.bReady = false;
			const FString Dest = Team == 2
				? FString::Printf(TEXT("Broadcast Channel %d"), SlotIndex + 1)
				: (Team == KWTeam::Red ? TEXT("Red Team") : TEXT("Blue Team"));
			LobbyAddSystemChat(FString::Printf(TEXT("%s moved to %s"), *LP.PlayerName, *Dest));
			SyncLobbyBeacon();
			if (IsAuthoritativeDedicatedMode())
			{
				if (CountActiveHumanPlayers() == 0)
				{
					if (!OnlineMatchId.IsEmpty() || bAgonesEnabled)
					{
						ScheduleDedicatedResetIfEmpty(10.0f);
					}
				}
				else
				{
					CancelDedicatedReset();
				}
			}
			return;
		}
	}
}

void AKWGameMode::LobbyToggleReady(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || GS->Phase != EKWMatchPhase::RoomLobby)
	{
		return;
	}
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.PlayerId == PC->LobbyPlayerId)
		{
			LP.bReady = !LP.bReady;
			return;
		}
	}
}

void AKWGameMode::LobbySendChat(AKWPlayerController* PC, const FString& Message)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || (GS->Phase != EKWMatchPhase::RoomLobby && GS->Phase != EKWMatchPhase::HeroSelect))
	{
		return;
	}
	FString Clean = Message.TrimStartAndEnd().Left(120);
	if (Clean.IsEmpty())
	{
		return;
	}
	const FKWLobbyPlayer* LP = GS->FindLobbyPlayer(PC->LobbyPlayerId);
	FKWLobbyChatMessage Line;
	Line.Sender = LP ? LP->PlayerName : TEXT("Player");
	Line.Text = Clean;
	Line.Team = LP ? LP->Team : 255;
	GS->LobbyChat.Add(Line);
	if (GS->LobbyChat.Num() > 28)
	{
		GS->LobbyChat.RemoveAt(0, GS->LobbyChat.Num() - 28);
	}
}

uint8 AKWGameMode::ResolvePlayerChatTeam(const AKWPlayerController* PC) const
{
	if (!PC)
	{
		return 255;
	}
	if (PC->IsSpectator())
	{
		return 2;
	}
	if (const AKWHeroCharacter* H = PC->GetHero())
	{
		return H->GetTeam();
	}
	if (const AKWGameState* GS = GetGameState<AKWGameState>())
	{
		if (const FKWLobbyPlayer* LP = GS->FindLobbyPlayer(PC->LobbyPlayerId))
		{
			return LP->Team;
		}
	}
	return KWTeam::Red;
}

void AKWGameMode::HandleMatchChat(AKWPlayerController* SenderPC, const FString& RawText, bool bTeamOnly)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!SenderPC || !World || !GS || bPassive)
	{
		return;
	}
	if (GS->Phase != EKWMatchPhase::Active && GS->Phase != EKWMatchPhase::Ended)
	{
		return;
	}

	// Sanitize printable ASCII, normalize control characters, and parse optional /all /a /t /team prefixes.
	FString Clean;
	Clean.Reserve(FMath::Min(160, RawText.Len()));
	for (TCHAR Ch : RawText)
	{
		if (Ch == TEXT('\r') || Ch == TEXT('\n') || Ch == TEXT('\t'))
		{
			Clean.AppendChar(TEXT(' '));
		}
		else if (Ch >= 32 && Ch < 127)
		{
			Clean.AppendChar(Ch);
		}
	}
	Clean = Clean.TrimStartAndEnd();
	bool bEffectiveTeamOnly = bTeamOnly;
	if (Clean.StartsWith(TEXT("/all "), ESearchCase::IgnoreCase))
	{
		Clean.RightChopInline(5);
		bEffectiveTeamOnly = false;
	}
	else if (Clean.StartsWith(TEXT("/a "), ESearchCase::IgnoreCase))
	{
		Clean.RightChopInline(3);
		bEffectiveTeamOnly = false;
	}
	else if (Clean.StartsWith(TEXT("/team "), ESearchCase::IgnoreCase))
	{
		Clean.RightChopInline(6);
		bEffectiveTeamOnly = true;
	}
	else if (Clean.StartsWith(TEXT("/t "), ESearchCase::IgnoreCase))
	{
		Clean.RightChopInline(3);
		bEffectiveTeamOnly = true;
	}
	Clean = Clean.TrimStartAndEnd().Left(140);
	if (Clean.IsEmpty())
	{
		return;
	}
	// Slash commands for surrender vote (/ff, /surrender, /yes, /no)
	if (GS->Phase == EKWMatchPhase::Active)
	{
		if (Clean.Equals(TEXT("/ff"), ESearchCase::IgnoreCase) || Clean.Equals(TEXT("/surrender"), ESearchCase::IgnoreCase))
		{
			HandleSurrenderRequest(SenderPC);
			return;
		}
		if (Clean.Equals(TEXT("/yes"), ESearchCase::IgnoreCase) || Clean.Equals(TEXT("/y"), ESearchCase::IgnoreCase))
		{
			HandleSurrenderVote(SenderPC, true);
			return;
		}
		if (Clean.Equals(TEXT("/no"), ESearchCase::IgnoreCase) || Clean.Equals(TEXT("/n"), ESearchCase::IgnoreCase))
		{
			HandleSurrenderVote(SenderPC, false);
			return;
		}
	}

	// Sliding-window rate limit for LAN/Online (max 5 msgs per 4 s per player; unconstrained in Solo practice).
	if (GS->SessionTransport != EKWSessionTransport::Local)
	{
		const double NowSec = FPlatformTime::Seconds();
		TArray<double>& Stamps = MatchChatRateTimes.FindOrAdd(SenderPC);
		Stamps.RemoveAll([NowSec](double T) { return (NowSec - T) > 4.0; });
		if (Stamps.Num() >= 5)
		{
			SenderPC->ClientToast(NSLOCTEXT("KW", "MatchChatRateLimit", "Chat rate limited — slow down"));
			return;
		}
		Stamps.Add(NowSec);
	}

	const uint8 SenderTeam = ResolvePlayerChatTeam(SenderPC);

	// Resolve authoritative player name and short hero name.
	FString Name;
	if (const FKWLobbyPlayer* LP = GS->FindLobbyPlayer(SenderPC->LobbyPlayerId))
	{
		if (!LP->PlayerName.IsEmpty())
		{
			Name = LP->PlayerName;
		}
	}
	if (Name.IsEmpty() && !SenderPC->PreferredPlayerName.IsEmpty())
	{
		Name = SenderPC->PreferredPlayerName;
	}
	if (Name.IsEmpty() && SenderPC->IsLocalController())
	{
		if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			if (!Online->GetLocalPlayerName().IsEmpty())
			{
				Name = Online->GetLocalPlayerName();
			}
		}
	}
	if (Name.IsEmpty())
	{
		Name = SenderPC->IsLocalController()
			? TEXT("YOU")
			: FString::Printf(TEXT("Player %d"), SenderPC->LobbyPlayerId > 0 ? SenderPC->LobbyPlayerId : 1);
	}

	FKWMatchChatMessage Msg;
	Msg.SequenceId = ++NextMatchChatSeq;
	Msg.SenderName = Name.Left(20);
	if (const AKWHeroCharacter* H = SenderPC->GetHero())
	{
		FString HName = H->GetClassDef().DisplayName.ToString();
		HName.RemoveFromStart(TEXT("Kachi "), ESearchCase::IgnoreCase);
		Msg.HeroName = HName.Left(16);
	}
	Msg.Text = Clean;
	Msg.Team = SenderTeam;
	Msg.bTeamOnly = bEffectiveTeamOnly;
	Msg.MatchTimeSeconds = GS->GetMatchTime();

	MatchChatHistory.Add(Msg);
	if (MatchChatHistory.Num() > 40)
	{
		MatchChatHistory.RemoveAt(0, MatchChatHistory.Num() - 40);
	}

	const bool bIsHeadlessLocalHost = IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AKWPlayerController* RecipPC = Cast<AKWPlayerController>(It->Get());
		if (!RecipPC || RecipPC->IsPendingKillPending())
		{
			continue;
		}
		if (bIsHeadlessLocalHost && RecipPC->IsLocalController())
		{
			continue;
		}
		if (Msg.bTeamOnly)
		{
			const bool bIsSender = (RecipPC == SenderPC);
			const bool bIsSpec = RecipPC->IsSpectator();
			const uint8 RecipTeam = ResolvePlayerChatTeam(RecipPC);
			const bool bSameTeam = (Msg.Team <= KWTeam::Blue && RecipTeam == Msg.Team);
			if (!bIsSender && !bIsSpec && !bSameTeam)
			{
				continue;
			}
		}
		RecipPC->ClientReceiveMatchChat(Msg);
	}

	UE_LOG(LogKachiWars, Display, TEXT("KWChat: [%s] %s (%s) [T%u %.0fs]: %s"),
		Msg.bTeamOnly ? TEXT("TEAM") : TEXT("ALL"), *Msg.SenderName, *Msg.HeroName, Msg.Team, Msg.MatchTimeSeconds, *Msg.Text);
}

void AKWGameMode::AddMatchSystemChat(const FString& Message)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	const FString Clean = Message.TrimStartAndEnd().Left(140);
	if (!World || !GS || Clean.IsEmpty())
	{
		return;
	}
	FKWMatchChatMessage Msg;
	Msg.SequenceId = ++NextMatchChatSeq;
	Msg.SenderName = TEXT("SYSTEM");
	Msg.Text = Clean;
	Msg.Team = 255;
	Msg.bTeamOnly = false;
	Msg.MatchTimeSeconds = GS->GetMatchTime();
	MatchChatHistory.Add(Msg);
	if (MatchChatHistory.Num() > 40)
	{
		MatchChatHistory.RemoveAt(0, MatchChatHistory.Num() - 40);
	}
	const bool bIsHeadlessLocalHost = IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AKWPlayerController* RecipPC = Cast<AKWPlayerController>(It->Get());
		if (!RecipPC || RecipPC->IsPendingKillPending() || (bIsHeadlessLocalHost && RecipPC->IsLocalController()))
		{
			continue;
		}
		RecipPC->ClientReceiveMatchChat(Msg);
	}
}

void AKWGameMode::ReplayMatchChatToPlayer(AKWPlayerController* RecipPC) const
{
	if (!RecipPC || RecipPC->IsPendingKillPending() || MatchChatHistory.Num() == 0)
	{
		return;
	}
	const bool bIsSpec = RecipPC->IsSpectator();
	const uint8 RecipTeam = ResolvePlayerChatTeam(RecipPC);
	const int32 StartIdx = FMath::Max(0, MatchChatHistory.Num() - 12);
	for (int32 I = StartIdx; I < MatchChatHistory.Num(); ++I)
	{
		const FKWMatchChatMessage& M = MatchChatHistory[I];
		if (M.bTeamOnly && !bIsSpec && !(M.Team <= KWTeam::Blue && RecipTeam == M.Team))
		{
			continue;
		}
		RecipPC->ClientReceiveMatchChat(M);
	}
}

void AKWGameMode::LobbySetSettings(AKWPlayerController* PC, int32 NewTeamSize, int32 NewKillLimit, bool bNewFillBots)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::RoomLobby)
	{
		return;
	}
	const bool bFillChanged = (bNewFillBots != bFillWithBots);
	TeamSize = FMath::Clamp(NewTeamSize, 1, 5);
	KillLimit = FMath::Clamp(NewKillLimit, 5, 200);
	bFillWithBots = bNewFillBots;
	if (bFillChanged)
	{
		SlotBotMask = bFillWithBots ? 0x03FF : 0x0000;
	}
	GS->TeamSize = TeamSize;
	GS->KillLimit = KillLimit;
	GS->bFillWithBots = bFillWithBots;
	GS->SlotBotMask = SlotBotMask;

	// Reseat any player whose seat index fell outside the reduced TeamSize.
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.Team <= KWTeam::Blue && LP.SlotIndex >= TeamSize)
		{
			bool bMoved = false;
			for (int32 TryTeam = 0; TryTeam < 2 && !bMoved; ++TryTeam)
			{
				const uint8 T = (TryTeam == 0) ? LP.Team : (LP.Team == KWTeam::Red ? KWTeam::Blue : KWTeam::Red);
				for (int32 S = 0; S < TeamSize; ++S)
				{
					if (!GS->FindSlotOccupant(T, S))
					{
						LP.Team = T;
						LP.SlotIndex = S;
						bMoved = true;
						break;
					}
				}
			}
			if (!bMoved)
			{
				LP.Team = 2;
				LP.SlotIndex = 0;
			}
		}
	}
	SyncLobbyBeacon();
}

void AKWGameMode::LobbySetMap(AKWPlayerController* PC, const FString& NewMapShort)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!World || !IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::RoomLobby)
	{
		return;
	}
	FString CleanShort = NewMapShort.TrimStartAndEnd();
	int32 MapIndex = 0;
	if (CleanShort.Equals(TEXT("L_Arena_3Lane"), ESearchCase::IgnoreCase) || CleanShort.Equals(TEXT("3Lane"), ESearchCase::IgnoreCase))
	{
		CleanShort = TEXT("L_Arena_3Lane");
		MapIndex = 1;
	}
	else if (CleanShort.Equals(TEXT("L_Arena_Skybridge"), ESearchCase::IgnoreCase) || CleanShort.Equals(TEXT("Skybridge"), ESearchCase::IgnoreCase))
	{
		CleanShort = TEXT("L_Arena_Skybridge");
		MapIndex = 2;
	}
	else if (CleanShort.Equals(TEXT("L_Arena_Tropical"), ESearchCase::IgnoreCase) || CleanShort.Equals(TEXT("Tropical"), ESearchCase::IgnoreCase))
	{
		CleanShort = TEXT("L_Arena_Tropical");
		MapIndex = 3;
	}
	else if (CleanShort.Equals(TEXT("L_Arena"), ESearchCase::IgnoreCase) || CleanShort.Equals(TEXT("Classic"), ESearchCase::IgnoreCase))
	{
		CleanShort = TEXT("L_Arena");
		MapIndex = 0;
	}
	else
	{
		return;
	}

	GS->LobbyMapName = CleanShort;
	GS->ForceNetUpdate();

	const FString CurrentLevel = UGameplayStatics::GetCurrentLevelName(this, true);
	if (CurrentLevel.Equals(CleanShort, ESearchCase::IgnoreCase))
	{
		SyncLobbyBeacon();
		return;
	}

	const TCHAR* FriendlyName = MapIndex == 1 ? TEXT("3-Lane Cyber Rift")
		: (MapIndex == 2 ? TEXT("Skybridge ARAM") : (MapIndex == 3 ? TEXT("Tropical Unite") : TEXT("Classic Coliseum")));
	LobbyAddSystemChat(FString::Printf(TEXT("Host switched Custom Lobby map to %s — loading..."), FriendlyName));

	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		if (Online->IsRoomHeartbeatActive())
		{
			Online->UpdateRoomHeartbeatStats(GS->ActivePlayerCount, TeamSize * 2, TEXT("LOBBY"), TeamSize, KillLimit, CleanShort);
		}
	}

	const FString TargetMapPath = GetMapPathForIndex(MapIndex);
	const bool bIsDedicated = IsAuthoritativeDedicatedMode();
	const bool bIsOnline = bOnlineOption || bIsDedicated || bDedicatedLobbyOption
		|| !OnlineRoomId.IsEmpty() || !OnlineMatchId.IsEmpty() || !OnlineApiUrl.IsEmpty() || !OnlinePublicEndpoint.IsEmpty();

	FString TravelUrl = TargetMapPath;
	if (bIsDedicated)
	{
		TravelUrl += IsRunningDedicatedServer() ? TEXT("?KWLobby=1?KWMenu=0") : TEXT("?listen?KWDedicated=1?KWLobby=1?KWMenu=0");
	}
	else
	{
		TravelUrl += TEXT("?listen?KWLan=1?KWLobby=1?KWMenu=0");
	}
	if (bIsOnline)
	{
		TravelUrl += TEXT("?KWOnline=1");
	}
	TravelUrl += FString::Printf(TEXT("?KWTeamSize=%d?KWKillLimit=%d?KWFillBots=%d"), TeamSize, KillLimit, bFillWithBots ? 1 : 0);
	// Never place KWAuthSecret or KWRoomPass (or static CLI identity options) in ServerTravel URL:
	// InitGame reads them from FCommandLine::Get(), and relative travel (bAbsolute = false) preserves each
	// connected client's original ?KWToken=&KWPlayerId=&KWHero=&KWTeam=&KWRoomPass= options on reconnect.

	UE_LOG(LogKachiWars, Display, TEXT("KWLobby: Host switching Custom Lobby map %s -> %s"), *CurrentLevel, *TargetMapPath);
	World->ServerTravel(TravelUrl, false);
}

void AKWGameMode::ClearSurrenderVote()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(SurrenderVoteTimer);
	}
	SurrenderVotes.Reset();
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		GS->SurrenderTeam = 255;
		GS->SurrenderYesCount = 0;
		GS->SurrenderNoCount = 0;
		GS->SurrenderNeededCount = 0;
		GS->SurrenderEndTime = 0.0;
		GS->SurrenderInitiatorName.Reset();
		GS->ForceNetUpdate();
	}
}

void AKWGameMode::HandleSurrenderRequest(AKWPlayerController* PC)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !World || !GS || GS->Phase != EKWMatchPhase::Active || PC->IsSpectator())
	{
		return;
	}
	AKWHeroCharacter* Hero = PC->GetHero();
	if (!Hero)
	{
		return;
	}
	const uint8 Team = Hero->GetTeam();
	if (Team > KWTeam::Blue)
	{
		return;
	}

	// Count active human players on this team
	int32 TeamHumans = 0;
	const bool bIgnoreLocalDummy = IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* Other = Cast<AKWPlayerController>(It->Get()))
		{
			if (bIgnoreLocalDummy && Other->IsLocalController()) continue;
			if (!IsValid(Other) || Other->IsSpectator()) continue;
			if (AKWHeroCharacter* OH = Other->GetHero(); OH && OH->GetTeam() == Team)
			{
				++TeamHumans;
			}
		}
	}

	const uint8 OtherTeam = (Team == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
	const FString TeamLabel = KWTeam::Name(Team);

	// Solo human on this team (Solo mode, 1v1, or 1 human + AI teammates): surrender immediately!
	if (TeamHumans <= 1)
	{
		ClearSurrenderVote();
		AddMatchSystemChat(FString::Printf(TEXT("%s Team has surrendered!"), *TeamLabel));
		EndMatch(OtherTeam, FString::Printf(TEXT("%s Team surrendered"), *TeamLabel));
		return;
	}

	// If a vote is already active for this team, treat /ff or Surrender click as voting YES
	if (GS->IsSurrenderVoteActive())
	{
		if (GS->SurrenderTeam == Team)
		{
			HandleSurrenderVote(PC, true);
		}
		else
		{
			PC->ClientToast(NSLOCTEXT("KW", "SurrenderBusy", "Another surrender vote is currently in progress."));
		}
		return;
	}

	const double NowSec = GS->GetServerWorldTimeSeconds();
	if (NowSec < SurrenderCooldownUntil[Team])
	{
		const int32 WaitSec = FMath::CeilToInt((float)(SurrenderCooldownUntil[Team] - NowSec));
		PC->ClientToast(FText::FromString(FString::Printf(TEXT("Surrender vote on cooldown (%ds remaining)."), WaitSec)));
		return;
	}

	const int32 Needed = FMath::Max(2, (TeamHumans / 2) + 1);
	FString Initiator = !PC->PreferredPlayerName.IsEmpty() ? PC->PreferredPlayerName : Hero->GetDisplayName().ToString();
	SurrenderVotes.Reset();
	SurrenderVotes.Add(PC, true);

	GS->SurrenderTeam = Team;
	GS->SurrenderYesCount = 1;
	GS->SurrenderNoCount = 0;
	GS->SurrenderNeededCount = Needed;
	GS->SurrenderEndTime = NowSec + 30.0;
	GS->SurrenderInitiatorName = Initiator;
	GS->ForceNetUpdate();

	World->GetTimerManager().ClearTimer(SurrenderVoteTimer);
	World->GetTimerManager().SetTimer(SurrenderVoteTimer, this, &AKWGameMode::OnSurrenderVoteTimeout, 30.0f, false);

	AddMatchSystemChat(FString::Printf(TEXT("%s started a %s Team surrender vote (1/%d — click YES/NO or type /yes /no)."),
		*Initiator, *TeamLabel, Needed));
}

void AKWGameMode::HandleSurrenderVote(AKWPlayerController* PC, bool bAccept)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !World || !GS || !GS->IsSurrenderVoteActive() || PC->IsSpectator())
	{
		return;
	}
	AKWHeroCharacter* Hero = PC->GetHero();
	if (!Hero || Hero->GetTeam() != GS->SurrenderTeam)
	{
		return;
	}
	const uint8 Team = GS->SurrenderTeam;
	SurrenderVotes.Add(PC, bAccept);

	int32 YesCount = 0, NoCount = 0, TeamHumans = 0;
	const bool bIgnoreLocalDummy = IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* Other = Cast<AKWPlayerController>(It->Get()))
		{
			if (bIgnoreLocalDummy && Other->IsLocalController()) continue;
			if (!IsValid(Other) || Other->IsSpectator()) continue;
			if (AKWHeroCharacter* OH = Other->GetHero(); OH && OH->GetTeam() == Team)
			{
				++TeamHumans;
				if (const bool* V = SurrenderVotes.Find(Other))
				{
					if (*V) ++YesCount;
					else ++NoCount;
				}
			}
		}
	}

	const int32 Needed = FMath::Max(1, (TeamHumans <= 1) ? 1 : ((TeamHumans / 2) + 1));
	GS->SurrenderYesCount = YesCount;
	GS->SurrenderNoCount = NoCount;
	GS->SurrenderNeededCount = Needed;
	GS->ForceNetUpdate();

	const uint8 OtherTeam = (Team == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
	const FString TeamLabel = KWTeam::Name(Team);

	if (YesCount >= Needed)
	{
		ClearSurrenderVote();
		AddMatchSystemChat(FString::Printf(TEXT("%s Team surrender vote passed (%d/%d)!"), *TeamLabel, YesCount, TeamHumans));
		EndMatch(OtherTeam, FString::Printf(TEXT("%s Team surrendered"), *TeamLabel));
		return;
	}
	const int32 MaxPossibleYes = TeamHumans - NoCount;
	if (MaxPossibleYes < Needed)
	{
		SurrenderCooldownUntil[Team] = GS->GetServerWorldTimeSeconds() + 45.0;
		ClearSurrenderVote();
		AddMatchSystemChat(FString::Printf(TEXT("%s Team surrender vote failed (%d Yes / %d No)."), *TeamLabel, YesCount, NoCount));
	}
}

void AKWGameMode::ReevaluateSurrenderVoteAfterLogout(const AKWPlayerController* ExitingPC)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!ExitingPC || !World || !GS || !GS->IsSurrenderVoteActive())
	{
		return;
	}
	SurrenderVotes.Remove(const_cast<AKWPlayerController*>(ExitingPC));

	const uint8 Team = GS->SurrenderTeam;
	int32 YesCount = 0, NoCount = 0, TeamHumans = 0;
	const bool bIgnoreLocalDummy = IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* Other = Cast<AKWPlayerController>(It->Get()))
		{
			if (Other == ExitingPC || !IsValid(Other) || Other->IsSpectator()) continue;
			if (bIgnoreLocalDummy && Other->IsLocalController()) continue;
			if (AKWHeroCharacter* OH = Other->GetHero(); OH && OH->GetTeam() == Team)
			{
				++TeamHumans;
				if (const bool* V = SurrenderVotes.Find(Other))
				{
					if (*V) ++YesCount;
					else ++NoCount;
				}
			}
		}
	}

	if (TeamHumans <= 0)
	{
		ClearSurrenderVote();
		return;
	}
	const int32 Needed = FMath::Max(1, (TeamHumans <= 1) ? 1 : ((TeamHumans / 2) + 1));
	GS->SurrenderYesCount = YesCount;
	GS->SurrenderNoCount = NoCount;
	GS->SurrenderNeededCount = Needed;
	GS->ForceNetUpdate();

	const uint8 OtherTeam = (Team == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
	const FString TeamLabel = KWTeam::Name(Team);
	if (YesCount >= Needed)
	{
		ClearSurrenderVote();
		AddMatchSystemChat(FString::Printf(TEXT("%s Team surrender vote passed (%d/%d)!"), *TeamLabel, YesCount, TeamHumans));
		EndMatch(OtherTeam, FString::Printf(TEXT("%s Team surrendered"), *TeamLabel));
		return;
	}
	if ((TeamHumans - NoCount) < Needed)
	{
		SurrenderCooldownUntil[Team] = GS->GetServerWorldTimeSeconds() + 45.0;
		ClearSurrenderVote();
		AddMatchSystemChat(FString::Printf(TEXT("%s Team surrender vote failed (%d Yes / %d No)."), *TeamLabel, YesCount, NoCount));
	}
}

void AKWGameMode::OnSurrenderVoteTimeout()
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || !GS->IsSurrenderVoteActive())
	{
		ClearSurrenderVote();
		return;
	}
	const uint8 Team = GS->SurrenderTeam;
	const int32 YesCount = GS->SurrenderYesCount;
	const int32 NoCount = GS->SurrenderNoCount;
	if (Team <= KWTeam::Blue)
	{
		SurrenderCooldownUntil[Team] = GS->GetServerWorldTimeSeconds() + 45.0;
		AddMatchSystemChat(FString::Printf(TEXT("%s Team surrender vote expired (%d Yes / %d No)."), *KWTeam::Name(Team), YesCount, NoCount));
	}
	ClearSurrenderVote();
}

void AKWGameMode::LobbyBalancedShuffle(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::RoomLobby)
	{
		return;
	}
	TArray<int32> Indices;
	for (int32 I = 0; I < GS->LobbyPlayers.Num(); ++I)
	{
		if (GS->LobbyPlayers[I].Team <= KWTeam::Blue)
		{
			Indices.Add(I);
		}
	}
	if (Indices.Num() < 2)
	{
		return;
	}
	for (int32 I = Indices.Num() - 1; I > 0; --I)
	{
		const int32 J = FMath::RandRange(0, I);
		Indices.Swap(I, J);
	}
	int32 RedSlot = 0, BlueSlot = 0;
	for (int32 K = 0; K < Indices.Num(); ++K)
	{
		FKWLobbyPlayer& LP = GS->LobbyPlayers[Indices[K]];
		if ((K % 2) == 0 && RedSlot < TeamSize)
		{
			LP.Team = KWTeam::Red;
			LP.SlotIndex = RedSlot++;
		}
		else if (BlueSlot < TeamSize)
		{
			LP.Team = KWTeam::Blue;
			LP.SlotIndex = BlueSlot++;
		}
		else
		{
			LP.Team = KWTeam::Red;
			LP.SlotIndex = RedSlot++;
		}
		LP.bReady = false;
	}
	LobbyAddSystemChat(TEXT("Host ran Balanced Shuffle across Red & Blue teams"));
	SyncLobbyBeacon();
}

void AKWGameMode::LobbySwapTeams(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::RoomLobby)
	{
		return;
	}
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.Team == KWTeam::Red) LP.Team = KWTeam::Blue;
		else if (LP.Team == KWTeam::Blue) LP.Team = KWTeam::Red;
		LP.bReady = false;
	}
	LobbyAddSystemChat(TEXT("Host swapped Red & Blue sides"));
	SyncLobbyBeacon();
}

void AKWGameMode::LobbyKickPlayer(AKWPlayerController* PC, int32 TargetPlayerId)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || TargetPlayerId == PC->LobbyPlayerId)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* Other = Cast<AKWPlayerController>(It->Get()))
		{
			if (Other != PC && Other->LobbyPlayerId == TargetPlayerId && !Other->IsLocalController())
			{
				RemoveLobbyPlayer(Other);
				Other->ClientReturnToMainMenuWithTextReason(NSLOCTEXT("KW", "LobbyKicked", "Removed from lobby by Host"));
				SyncLobbyBeacon();
				return;
			}
		}
	}
}

void AKWGameMode::LobbyStartHeroSelect(AKWPlayerController* PC)
{
	if (!IsLobbyHost(PC) || !IsInRoomLobby())
	{
		return;
	}
	EnterHeroSelect();
}

void AKWGameMode::LobbyToggleSlotBot(AKWPlayerController* PC, uint8 Team, int32 SlotIndex)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::RoomLobby || Team > KWTeam::Blue || SlotIndex < 0 || SlotIndex >= TeamSize)
	{
		return;
	}
	if (GS->FindSlotOccupant(Team, SlotIndex) != nullptr)
	{
		return;
	}
	const uint16 Bit = (uint16)(1u << (Team * 5 + SlotIndex));
	SlotBotMask ^= Bit;
	GS->SlotBotMask = SlotBotMask;
	// Reflect whether ANY open team slot currently has an AI bot enabled
	bool bAnyBot = false;
	for (uint8 T = 0; T < 2; ++T)
	{
		for (int32 S = 0; S < TeamSize; ++S)
		{
			if (!GS->FindSlotOccupant(T, S) && GS->IsSlotBotEnabled(T, S))
			{
				bAnyBot = true;
			}
		}
	}
	bFillWithBots = bAnyBot;
	GS->bFillWithBots = bFillWithBots;
}

void AKWGameMode::LobbyCycleHero(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || GS->Phase != EKWMatchPhase::RoomLobby)
	{
		return;
	}
	const TArray<FKWHeroClassDef>& AllClasses = UKWHeroData::GetClasses();
	if (AllClasses.Num() == 0)
	{
		return;
	}
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.PlayerId == PC->LobbyPlayerId)
		{
			if (LP.Team > KWTeam::Blue)
			{
				return;
			}
			int32 CurIdx = 0;
			for (int32 I = 0; I < AllClasses.Num(); ++I)
			{
				if (AllClasses[I].Id == LP.SelectedClass) { CurIdx = I; break; }
			}
			LP.SelectedClass = AllClasses[(CurIdx + 1) % AllClasses.Num()].Id;
			if (LP.bIsHost)
			{
				SelectedPlayerClass = LP.SelectedClass;
			}
			return;
		}
	}
}

void AKWGameMode::LobbyStartMatchDirect(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::RoomLobby)
	{
		return;
	}
	const TArray<FKWHeroClassDef>& AllClasses = UKWHeroData::GetClasses();
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.Team <= KWTeam::Blue)
		{
			FName Pick = UKWHeroData::GetClassDef(LP.SelectedClass).Id;
			if (GS->IsClassLockedOnTeam(LP.Team, Pick, LP.PlayerId))
			{
				for (const FKWHeroClassDef& C : AllClasses)
				{
					if (!GS->IsClassLockedOnTeam(LP.Team, C.Id, LP.PlayerId)) { Pick = C.Id; break; }
				}
			}
			LP.SelectedClass = Pick;
			LP.bLockedIn = true;
			if (LP.bIsHost)
			{
				SelectedPlayerClass = LP.SelectedClass;
			}
		}
	}
	if (MenuPreviewHero)
	{
		MenuPreviewHero->Destroy();
		MenuPreviewHero = nullptr;
	}
	GS->PlayerHero = nullptr;
	bLaunchedFromLobby = true;
	SetupMatch();
}

void AKWGameMode::EnterHeroSelect()
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!World || !GS)
	{
		return;
	}
	GS->Phase = EKWMatchPhase::HeroSelect;
	GS->HeroSelectDuration = 45.f;
	GS->HeroSelectEndTime = GS->GetServerWorldTimeSeconds() + (double)GS->HeroSelectDuration;

	// Ensure each player begins with a valid non-conflicting hover class
	TArray<FName> TeamHover[2];
	const TArray<FKWHeroClassDef>& AllClasses = UKWHeroData::GetClasses();
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		LP.bLockedIn = false;
		if (LP.Team <= KWTeam::Blue)
		{
			FName Pick = UKWHeroData::GetClassDef(LP.SelectedClass).Id;
			if (TeamHover[LP.Team].Contains(Pick))
			{
				for (const FKWHeroClassDef& C : AllClasses)
				{
					if (!TeamHover[LP.Team].Contains(C.Id))
					{
						Pick = C.Id;
						break;
					}
				}
			}
			LP.SelectedClass = Pick;
			TeamHover[LP.Team].Add(Pick);
		}
	}
	LobbyAddSystemChat(TEXT("Hero Selection started — choose your Kachi and click LOCK IN!"));
	SyncLobbyBeacon();
	World->GetTimerManager().SetTimer(HeroSelectTimer, this, &AKWGameMode::TickHeroSelectTimer, 0.25f, true);
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: entered Hero Select (members=%d, timer=%.0fs)"), GS->LobbyPlayers.Num(), GS->HeroSelectDuration);
}

void AKWGameMode::HeroSelectHover(AKWPlayerController* PC, FName ClassId)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || GS->Phase != EKWMatchPhase::HeroSelect)
	{
		return;
	}
	const FName Resolved = UKWHeroData::GetClassDef(ClassId).Id;
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.PlayerId == PC->LobbyPlayerId)
		{
			if (!LP.bLockedIn && LP.Team <= KWTeam::Blue)
			{
				LP.SelectedClass = Resolved;
			}
			return;
		}
	}
}

void AKWGameMode::HeroSelectLockIn(AKWPlayerController* PC, FName ClassId)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || GS->Phase != EKWMatchPhase::HeroSelect)
	{
		return;
	}
	const FName Resolved = UKWHeroData::GetClassDef(ClassId).Id;
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.PlayerId == PC->LobbyPlayerId)
		{
			if (LP.Team > KWTeam::Blue || LP.bLockedIn)
			{
				return;
			}
			if (GS->IsClassLockedOnTeam(LP.Team, Resolved, LP.PlayerId))
			{
				PC->ClientToast(NSLOCTEXT("KW", "HeroTaken", "That Kachi is already locked in by a teammate!"));
				return;
			}
			LP.SelectedClass = Resolved;
			LP.bLockedIn = true;
			LobbyAddSystemChat(FString::Printf(TEXT("%s locked in %s"), *LP.PlayerName, *UKWHeroData::GetClassDef(Resolved).DisplayName.ToString()));
			break;
		}
	}

	// If every seated player (non-spectator) is locked in, jump countdown to 2.5s for a crisp launch!
	int32 TotalPlayers = 0, LockedPlayers = 0;
	for (const FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.Team <= KWTeam::Blue)
		{
			++TotalPlayers;
			if (LP.bLockedIn) ++LockedPlayers;
		}
	}
	if (TotalPlayers > 0 && LockedPlayers == TotalPlayers)
	{
		GS->HeroSelectEndTime = FMath::Min(GS->HeroSelectEndTime, GS->GetServerWorldTimeSeconds() + 2.5);
		LobbyAddSystemChat(TEXT("All players locked in — launching Coliseum!"));
	}
}

void AKWGameMode::HeroSelectBackToLobby(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::HeroSelect)
	{
		return;
	}
	GetWorld()->GetTimerManager().ClearTimer(HeroSelectTimer);
	GS->Phase = EKWMatchPhase::RoomLobby;
	GS->HeroSelectEndTime = 0.0;
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		LP.bLockedIn = false;
		LP.bReady = false;
	}
	LobbyAddSystemChat(TEXT("Host returned to Match Lobby"));
	SyncLobbyBeacon();
}

void AKWGameMode::HeroSelectForceStart(AKWPlayerController* PC)
{
	if (!IsLobbyHost(PC) || !IsInHeroSelect())
	{
		return;
	}
	LaunchMatchFromHeroSelect();
}

void AKWGameMode::TickHeroSelectTimer()
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || GS->Phase != EKWMatchPhase::HeroSelect)
	{
		GetWorld()->GetTimerManager().ClearTimer(HeroSelectTimer);
		return;
	}
	if (GS->GetHeroSelectRemaining() <= 0.f)
	{
		LaunchMatchFromHeroSelect();
	}
}

void AKWGameMode::LaunchMatchFromHeroSelect()
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!World || !GS || GS->Phase != EKWMatchPhase::HeroSelect)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(HeroSelectTimer);

	// Auto-lock any player who hadn't clicked Lock In before timer hit 0
	const TArray<FKWHeroClassDef>& AllClasses = UKWHeroData::GetClasses();
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.Team <= KWTeam::Blue && !LP.bLockedIn)
		{
			FName Pick = UKWHeroData::GetClassDef(LP.SelectedClass).Id;
			if (GS->IsClassLockedOnTeam(LP.Team, Pick, LP.PlayerId))
			{
				for (const FKWHeroClassDef& C : AllClasses)
				{
					if (!GS->IsClassLockedOnTeam(LP.Team, C.Id, LP.PlayerId))
					{
						Pick = C.Id;
						break;
					}
				}
			}
			LP.SelectedClass = Pick;
			LP.bLockedIn = true;
		}
		if (LP.bIsHost && LP.Team <= KWTeam::Blue)
		{
			SelectedPlayerClass = LP.SelectedClass;
		}
	}

	if (MenuPreviewHero)
	{
		MenuPreviewHero->Destroy();
		MenuPreviewHero = nullptr;
	}
	GS->PlayerHero = nullptr;
	bLaunchedFromLobby = true;
	SetupMatch();
}

void AKWGameMode::SetMenuPreviewClass(FName ClassId)
{
	SelectedPlayerClass = UKWHeroData::GetClassDef(ClassId).Id;
	if (MenuPreviewHero)
	{
		MenuPreviewHero->SwapPreviewClass(SelectedPlayerClass);
	}
}

void AKWGameMode::SetAiDifficulty(EKWAiDifficulty InDifficulty)
{
	AiDifficulty = InDifficulty;
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		GS->AiDifficulty = AiDifficulty;
	}
	for (AKWHeroCharacter* H : Heroes)
	{
		if (AKWHeroAIController* C = H ? H->GetHeroController() : nullptr)
		{
			C->ApplyDifficulty(AiDifficulty);
		}
	}
}

void AKWGameMode::StartMatchFromMenu(FName ClassId, int32 InKillLimit, int32 InTeamSize, bool bInFillBots)
{
	if (!IsInMainMenu())
	{
		return;
	}
	bSpectateOption = false;
	bLaunchedFromLobby = false;
	bFillWithBots = bInFillBots;
	SlotBotMask = bFillWithBots ? 0x03FF : 0x0000;
	SelectedPlayerClass = UKWHeroData::GetClassDef(ClassId).Id;
	KillLimit = FMath::Max(1, InKillLimit);
	TeamSize = FMath::Clamp(InTeamSize, 1, 5);

	if (MenuPreviewHero)
	{
		MenuPreviewHero->Destroy();
		MenuPreviewHero = nullptr;
	}
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		GS->PlayerHero = nullptr;
		GS->bFillWithBots = bFillWithBots;
		GS->SlotBotMask = SlotBotMask;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
		{
			if (AKWCameraPawn* Cam = PC->GetCameraPawn())
			{
				Cam->ClearMenuShowcaseView();
			}
		}
	}
	SetupMatch();
}

void AKWGameMode::StartSpectateFromMenu(int32 InKillLimit, int32 InTeamSize)
{
	if (!IsInMainMenu())
	{
		return;
	}
	bSpectateOption = true;
	KillLimit = FMath::Max(1, InKillLimit);
	TeamSize = FMath::Clamp(InTeamSize, 1, 5);

	if (MenuPreviewHero)
	{
		MenuPreviewHero->Destroy();
		MenuPreviewHero = nullptr;
	}
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		GS->PlayerHero = nullptr;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
		{
			PC->PreferredTeam = 2;
			if (AKWCameraPawn* Cam = PC->GetCameraPawn())
			{
				Cam->ClearMenuShowcaseView();
			}
		}
	}
	SetupMatch();
}

void AKWGameMode::RestartMatch()
{
	UGameplayStatics::SetGamePaused(this, false);
	const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
	const bool bIsDedicated = IsAuthoritativeDedicatedMode();
	const bool bIsServer = bLanOption || bOnlineOption || bIsDedicated || (GetWorld() && (GetWorld()->GetNetMode() == NM_ListenServer || GetWorld()->GetNetMode() == NM_DedicatedServer));
	const FString SpecOpt = bSpectateOption ? TEXT("?KWSpectator=1") : TEXT("");
	if (bIsServer && GetWorld())
	{
		const FString OnlineOpt = bOnlineOption ? TEXT("?KWOnline=1") : TEXT("");
		const FString ListenOpt = bIsDedicated
			? (IsRunningDedicatedServer() ? TEXT("?KWLobby=1") : TEXT("?listen?KWDedicated=1?KWLobby=1"))
			: TEXT("?listen?KWNoMenu=1?KWLan=1");
		const FString Url = FString::Printf(TEXT("%s%s%s?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWFillBots=%d%s"),
			*Level, *ListenOpt, *OnlineOpt, *SelectedPlayerClass.ToString(), KillLimit, TeamSize, bFillWithBots ? 1 : 0, *SpecOpt);
		GetWorld()->ServerTravel(Url, true);
		return;
	}
	const FString Opts = FString::Printf(TEXT("KWNoMenu=1?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWFillBots=%d%s"),
		*SelectedPlayerClass.ToString(), KillLimit, TeamSize, bFillWithBots ? 1 : 0, *SpecOpt);
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Opts);
}

void AKWGameMode::ReturnToMainMenu()
{
	UGameplayStatics::SetGamePaused(this, false);
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(WasmLobbyReturnTimer);
	}
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
	{
		Lan->StopHostBeacon();
	}
	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		Online->StopRoomHeartbeat();
		Online->MarkMatchEndedCleanly();
#if PLATFORM_WASM
		if (Online->IsLaunchedFromWebLobby())
		{
			Online->NotifyWebLobbyMatchEnded(!LastMatchSummaryJson.IsEmpty() ? LastMatchSummaryJson : TEXT("{}"));
			return;
		}
#endif
	}
	const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
	const FString Opts = FString::Printf(TEXT("KWMenu=1?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d"),
		*SelectedPlayerClass.ToString(), KillLimit, TeamSize);
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Opts);
}

FVector AKWGameMode::SnapToGround(const FVector& P, float HalfHeight) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWSnap), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 3000.f), P - FVector(0, 0, 3000.f), ECC_WorldStatic, Q))
	{
		return Hit.ImpactPoint + FVector(0, 0, HalfHeight + 5.f);
	}
	return P + FVector(0, 0, HalfHeight + 5.f);
}

void AKWGameMode::SetupMatch()
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	DisconnectedHeroesByPlayerId.Reset();
	MatchChatHistory.Reset();
	MatchChatRateTimes.Reset();
	NextMatchChatSeq = 0;
	SurrenderCooldownUntil[0] = SurrenderCooldownUntil[1] = 0.0;
	ClearSurrenderVote();
	CancelDedicatedReset();
	PassiveGoldAccum = 0.f;
	FVector ThreeLaneMarker, SkybridgeMarker, TropicalMarker;
	const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	bTropicalUniteMode = Markers.Get(TEXT("KW.Map.Tropical"), TropicalMarker)
		|| Markers.Points.Contains(TEXT("KW.Goal.Red.Top1"))
		|| CurrentLevelName.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase);
	bThreeLaneMap = !bTropicalUniteMode && (Markers.Get(TEXT("KW.Map.ThreeLane"), ThreeLaneMarker) || CurrentLevelName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase));
	bSkybridgeMap = !bTropicalUniteMode && !bThreeLaneMap && (Markers.Get(TEXT("KW.Map.Skybridge"), SkybridgeMarker) || CurrentLevelName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase));
	const TCHAR* ModeLogName = bTropicalUniteMode ? TEXT("Tropical Unite Arena")
		: (bThreeLaneMap ? TEXT("3-Lane Cyber Rift") : (bSkybridgeMap ? TEXT("Skybridge ARAM") : TEXT("Classic Kill Race")));
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: setting up %s from %d markers"), ModeLogName, Markers.Num());

	if (bTropicalUniteMode && GS)
	{
		GS->EnableUniteMode(UniteMatchDurationSec);
	}

	SpawnStructures();
	// Fill thin seams in the floor mesh (Tropical had 50-75 cm gaps around the centre plaza that heroes fell through) before
	// the navmesh is built, so paths and collision agree. One per world; clients rebuild the same patches locally.
	if (World && Markers.Num() > 0 && !TActorIterator<AKWFloorPatch>(World))
	{
		FBox Bounds(ForceInit);
		for (const TPair<FString, FVector>& P : Markers.Points) Bounds += P.Value;
		const FTransform Xf = FTransform::Identity;
		if (AKWFloorPatch* Patch = World->SpawnActorDeferred<AKWFloorPatch>(AKWFloorPatch::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Patch->ScanMin = Bounds.Min - FVector(1500.f, 1500.f, 3000.f);
			Patch->ScanMax = Bounds.Max + FVector(1500.f, 1500.f, 3000.f);
			Patch->FinishSpawning(Xf);
		}
	}
	// The arena maps ship a baked navmesh (Tools/Scripts/nav/bake_navmesh.py); actors spawned above dirty only their own
	// tiles, which the Dynamic runtime generator patches. A full rebuild (2-11 s of tile work at match start) runs only
	// when the map has no navmesh tiles, or with -KWNavRebuild. Without any navmesh, bots fall back to straight-line moves
	// and wedge against walls.
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		if (ANavigationData* NavData = NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
		{
			const ARecastNavMesh* Recast = Cast<ARecastNavMesh>(NavData);
			const int32 BakedTiles = Recast ? Recast->GetNumActiveTiles() : 0;
			if (BakedTiles == 0 || FParse::Param(FCommandLine::Get(), TEXT("KWNavRebuild")))
			{
				NavData->RebuildAll();
				UE_LOG(LogKachiWars, Display, TEXT("KWMatch: full navmesh rebuild requested (%s, %d baked tiles)"), *NavData->GetName(), BakedTiles);
			}
			else
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWMatch: using baked navmesh (%s, %d tiles)"), *NavData->GetName(), BakedTiles);
			}
		}
	}
	SpawnHeroes();

	// Minion waves (skipped in Tropical Unite — pure Pokémon UNITE wild monsters + Energy + Goal Zone scoring!)
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const float GroundZ = GetFountainLocation(KWTeam::Red).Z;
	// -KWPreMatch: bot test matches (-KWAutoPlay) still show the loading screen, e.g. to measure the shader warm-up
	const bool bUsePreMatch = FParse::Param(FCommandLine::Get(), TEXT("KWPreMatch")) || (!bAutoPlay && !bForceMatch
		&& !FString(FCommandLine::Get()).Contains(TEXT("KWAutoShot"), ESearchCase::IgnoreCase));
	PreMatchGroundZ = GroundZ;

	if (bTropicalUniteMode)
	{
		WaveManager = nullptr;
	}
	else
	{
		WaveManager = World->SpawnActor<AKWWaveManager>(AKWWaveManager::StaticClass(), FTransform::Identity, SP);
		auto AvgX = [this](const TCHAR* Prefix, float Default)
		{
			TArray<FVector> Pts;
			Markers.GetPrefixed(Prefix, Pts);
			if (Pts.Num() == 0) return Default;
			float Sum = 0.f;
			for (const FVector& P : Pts) Sum += P.X;
			return Sum / Pts.Num();
		};
		if (bThreeLaneMap)
		{
			TArray<FVector> TopPts, MidPts, BotPts;
			Markers.GetPrefixed(TEXT("KW.Lane.Top."), TopPts);
			Markers.GetPrefixed(TEXT("KW.Lane.Mid."), MidPts);
			Markers.GetPrefixed(TEXT("KW.Lane.Bot."), BotPts);
			WaveManager->ConfigureThreeLanes(TopPts, MidPts, BotPts, GroundZ);
		}
		else if (bSkybridgeMap)
		{
			WaveManager->ConfigureSkybridge(AvgX(TEXT("KW.MinionSpawn.Red."), -4850.f), AvgX(TEXT("KW.MinionSpawn.Blue."), 4850.f),
				Markers.GetOr(TEXT("KW.MinionGoal.Red"), FVector(5150.f, 0, 0)).X, Markers.GetOr(TEXT("KW.MinionGoal.Blue"), FVector(-5150.f, 0, 0)).X, GroundZ);
		}
		else
		{
			WaveManager->Configure(AvgX(TEXT("KW.MinionSpawn.Red."), -3250.f), AvgX(TEXT("KW.MinionSpawn.Blue."), 3250.f),
				Markers.GetOr(TEXT("KW.MinionGoal.Red"), FVector(3750.f, 0, 0)).X, Markers.GetOr(TEXT("KW.MinionGoal.Blue"), FVector(-3750.f, 0, 0)).X, GroundZ);
		}
		if (!bUsePreMatch)
		{
			WaveManager->StartWaves();
		}
	}

	// Neutral camps, world bosses, power runes, teleport pads / Tropical Unite Goal Zones & Jump Pads.
	SecretShops.Reset();
	Markers.GetPrefixed(TEXT("KW.SecretShop."), SecretShops);
	ArenaDirector = World->SpawnActor<AKWArenaDirector>(AKWArenaDirector::StaticClass(), FTransform::Identity, SP);
	if (ArenaDirector)
	{
		if (bTropicalUniteMode)
		{
			ArenaDirector->InitTropicalUnite(Markers, GroundZ);
		}
		else
		{
			ArenaDirector->InitTeleportPads(Markers, GroundZ);
		}
		if (!bUsePreMatch)
		{
			ArenaDirector->StartDirector(Markers, GroundZ);
		}
	}

	// Dynamic Dota-style Fog of War & Stealth Grass: active on ALL 4 maps (Classic, 3-Lane, Skybridge, Tropical Unite)!
	{
		FogOfWarManager = World->SpawnActor<AKWFogOfWarManager>(AKWFogOfWarManager::StaticClass(), FTransform::Identity, SP);
		if (FogOfWarManager)
		{
			if (bTropicalUniteMode)
			{
				FogOfWarManager->HeroVisionRadiusCm = 1450.f;
				FogOfWarManager->MinionVisionRadiusCm = 850.f;
				FogOfWarManager->TowerVisionRadiusCm = 1400.f;
				FogOfWarManager->CoreVisionRadiusCm = 1500.f;
				FogOfWarManager->InitBounds(FVector2D(-7200.f, -4600.f), FVector2D(7200.f, 4600.f));
				FogOfWarManager->AddContainmentPit(Markers.GetOr(TEXT("KW.Boss.Center"), FVector(0.f, 0.f, 360.f)), 860.f);
			}
			else if (bSkybridgeMap)
			{
				// Tactical Skybridge ARAM vision radii so extended Top/Bottom wings stay shrouded until patrolled/warded
				FogOfWarManager->HeroVisionRadiusCm = 1350.f;
				FogOfWarManager->MinionVisionRadiusCm = 850.f;
				FogOfWarManager->TowerVisionRadiusCm = 1250.f;
				FogOfWarManager->CoreVisionRadiusCm = 1400.f;
				FogOfWarManager->InitBounds(FVector2D(-6800.f, -3000.f), FVector2D(6800.f, 3000.f));
			}
			else if (bThreeLaneMap)
			{
				FogOfWarManager->InitBounds(CameraBounds.Min - FVector2D(200.f, 200.f), CameraBounds.Max + FVector2D(200.f, 200.f));
				FVector NorthPit, SouthPit;
				if (Markers.Get(TEXT("KW.Boss.NorthTitan"), NorthPit)) { FogOfWarManager->AddContainmentPit(NorthPit, 780.f); }
				if (Markers.Get(TEXT("KW.Boss.SouthWarlord"), SouthPit)) { FogOfWarManager->AddContainmentPit(SouthPit, 780.f); }
			}
			else
			{
				// Expanded Classic Coliseum (138.6 m x 96.6 m): tactical Fog of War with scaled vision radii & wall LOS occlusion
				FogOfWarManager->HeroVisionRadiusCm = 1750.f;
				FogOfWarManager->MinionVisionRadiusCm = 1000.f;
				FogOfWarManager->TowerVisionRadiusCm = 1750.f;
				FogOfWarManager->CoreVisionRadiusCm = 2400.f;
				FogOfWarManager->InitBounds(CameraBounds.Min - FVector2D(200.f, 200.f), CameraBounds.Max + FVector2D(200.f, 200.f));
			}
			// League-style brush: oval zones that match each placed grass/bush mesh, then circle fallbacks for bare markers
			FogOfWarManager->RegisterGrassActorsFromLevel();
			TArray<FVector> BushPts;
			Markers.GetPrefixed(TEXT("KW.Bush."), BushPts);
			if (bTropicalUniteMode && BushPts.Num() == 0)
			{
				// Exact 16 symmetrical Tropical Tall Grass centroids (matching build_tropical_map.py KW.Bush.Trop01..16)
				static const FVector2D TropBushQ1[4] = {
					FVector2D(970.f, 738.f),
					FVector2D(1222.f, 2100.f),
					FVector2D(3648.f, 1275.f),
					FVector2D(3250.f, 608.f),
				};
				static const float Signs[4][2] = { { -1.f, -1.f }, { 1.f, -1.f }, { -1.f, 1.f }, { 1.f, 1.f } };
				for (const FVector2D& Q : TropBushQ1)
				{
					for (int32 q = 0; q < 4; ++q)
					{
						BushPts.Add(FVector(Q.X * Signs[q][0], Q.Y * Signs[q][1], 425.f));
					}
				}
			}
			for (const FVector& BP : BushPts)
			{
				FogOfWarManager->AddStealthGrassZone(BP, 360.f);
			}
			FogOfWarManager->ForceRefresh();
		}
	}

	// 3-Lane Cyber Rift extra systems: Proximity Secret Shops & Stackable Scaling Jungle Camps!
	if (bThreeLaneMap)
	{
		// Proximity Secret Shop volumes (unlocks Secret Tier in HUD when entered)
		static const TCHAR* SecretTags[2] = { TEXT("KW.SecretShop.West"), TEXT("KW.SecretShop.East") };
		static const TCHAR* SecretIds[2] = { TEXT("SecretShopWest"), TEXT("SecretShopEast") };
		for (int32 s = 0; s < 2; ++s)
		{
			FVector SPt;
			if (Markers.Get(SecretTags[s], SPt))
			{
				const FVector Pos = SnapToGround(SPt, 0.f);
				if (AKWSecretShopVolume* Vol = World->SpawnActor<AKWSecretShopVolume>(AKWSecretShopVolume::StaticClass(), Pos, FRotator::ZeroRotator, SP))
				{
					Vol->InitSecretShop(SecretIds[s], 750.f);
				}
			}
		}
		// 8 Stackable Scaling Jungle Monster Camps (60s spawn-box stacking + 5m global tier scaling)
		struct FCamp3LDef { const TCHAR* Tag; const TCHAR* Id; int32 Diff; };
		static const FCamp3LDef Camps3L[] = {
			{ TEXT("KW.Camp3L.RedSmall"),   TEXT("RedSmall"),   1 },
			{ TEXT("KW.Camp3L.RedMed"),     TEXT("RedMed"),     2 },
			{ TEXT("KW.Camp3L.RedLarge"),   TEXT("RedLarge"),   3 },
			{ TEXT("KW.Camp3L.RedAncient"), TEXT("RedAncient"), 4 },
			{ TEXT("KW.Camp3L.BlueSmall"),  TEXT("BlueSmall"),  1 },
			{ TEXT("KW.Camp3L.BlueMed"),    TEXT("BlueMed"),    2 },
			{ TEXT("KW.Camp3L.BlueLarge"),  TEXT("BlueLarge"),  3 },
			{ TEXT("KW.Camp3L.BlueAncient"),TEXT("BlueAncient"),4 },
		};
		for (const FCamp3LDef& C : Camps3L)
		{
			FVector CPt;
			if (Markers.Get(C.Tag, CPt))
			{
				const FVector Pos = SnapToGround(CPt, 0.f);
				if (AKWNeutralCampSpawner* Spawner = World->SpawnActor<AKWNeutralCampSpawner>(AKWNeutralCampSpawner::StaticClass(), Pos, FRotator::ZeroRotator, SP))
				{
					Spawner->InitCamp(C.Id, C.Diff, 3, 9);
					Spawner->StartCamp();
				}
			}
		}
	}

	if (GS)
	{
		GS->ModeName = bTropicalUniteMode
			? NSLOCTEXT("KW", "UniteModeName", "Tropical Unite Arena")
			: (bThreeLaneMap
				? NSLOCTEXT("KW", "CyberRift3L", "3-Lane Cyber Rift")
				: (bSkybridgeMap ? NSLOCTEXT("KW", "SkybridgeAram", "Skybridge ARAM") : NSLOCTEXT("KW", "KillRace", "Classic Kill Race")));
		GS->KillLimit = KillLimit;
		GS->TeamSize = TeamSize;
		GS->AiDifficulty = AiDifficulty;
		GS->bFillWithBots = bFillWithBots;
		GS->SlotBotMask = SlotBotMask;
		GS->PlayerHero = PlayerHero;
		GS->WaveManager = WaveManager;
		GS->ArenaDirector = ArenaDirector;
		GS->WorldBoss = ArenaDirector ? ArenaDirector->GetBoss() : nullptr;
		GS->WorldBossSecondary = ArenaDirector ? ArenaDirector->GetBossSecondary() : nullptr;
		GS->RedShopLoc = Markers.GetOr(TEXT("KW.Shop.Red"), GetFountainLocation(KWTeam::Red));
		GS->BlueShopLoc = Markers.GetOr(TEXT("KW.Shop.Blue"), GetFountainLocation(KWTeam::Blue));
		GS->SecretShops = SecretShops;
		GS->CameraBoundsMin = CameraBounds.Min;
		GS->CameraBoundsMax = CameraBounds.Max;
		const bool bIsDedicated = IsAuthoritativeDedicatedMode();
		const bool bOnlineRunning = bOnlineOption || bIsDedicated || bDedicatedLobbyOption
			|| !OnlineRoomId.IsEmpty() || !OnlineMatchId.IsEmpty() || !OnlineApiUrl.IsEmpty() || !OnlinePublicEndpoint.IsEmpty();
		const bool bLanRunning = bLanOption || bOnlineRunning || World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer;
		GS->bIsLanMatch = bLanRunning;
		GS->SessionTransport = bOnlineRunning ? EKWSessionTransport::Online
			: (bLanRunning ? EKWSessionTransport::Lan : EKWSessionTransport::Local);
		GS->ActivePlayerCount = CountActiveHumanPlayers();
		GS->SpectatorCount = CountSpectators();
		if (bOnlineRunning)
		{
			InitOnlineHeartbeatIfConfigured(bUsePreMatch ? TEXT("LOADING") : TEXT("ACTIVE"));
			if (!OnlinePublicEndpoint.IsEmpty())
			{
				GS->LanHostAddress = OnlinePublicEndpoint;
			}
			else if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this); Online && !Online->GetActiveEndpoint().IsEmpty())
			{
				GS->LanHostAddress = Online->GetActiveEndpoint();
			}
		}
		if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			if (bLanRunning && !bIsDedicated)
			{
				if (!bOnlineRunning || GS->LanHostAddress.IsEmpty())
				{
					GS->LanHostAddress = FString::Printf(TEXT("%s:%d"), *Lan->GetLocalIPv4(), UKWLanSubsystem::GamePort);
				}
				Lan->StartHostBeacon(TeamSize, KillLimit, SelectedPlayerClass);
				Lan->UpdateHostBeaconStats(GS->ActivePlayerCount, TeamSize * 2, bUsePreMatch ? TEXT("LOADING") : TEXT("ACTIVE"), TeamSize, KillLimit);
			}
			else if (!bOnlineRunning)
			{
				GS->LanHostAddress.Reset();
				Lan->StopHostBeacon();
			}
		}

		if (bUsePreMatch)
		{
			// Freeze every hero cleanly at fountain during Loading -> Waiting for Other Players -> 3-2-1-FIGHT!
			for (AKWHeroCharacter* H : Heroes)
			{
				if (AKWHeroAIController* C = H ? H->GetHeroController() : nullptr)
				{
					C->SetFrozen(true);
				}
			}
			// Ensure LobbyPlayers has every connected human so Waiting screen shows live READY badges
			if (GS->LobbyPlayers.Num() == 0)
			{
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
					{
						if (bIsDedicated && !IsRunningDedicatedServer() && PC->IsLocalController())
						{
							continue;
						}
						if (PC->LobbyPlayerId == 0) { PC->LobbyPlayerId = NextLobbyPlayerId++; }
						FKWLobbyPlayer Entry;
						Entry.PlayerId = PC->LobbyPlayerId;
						Entry.PlayerName = !PC->PreferredPlayerName.IsEmpty() ? PC->PreferredPlayerName
							: (PC->IsLocalController() ? TEXT("YOU") : FString::Printf(TEXT("Player %d"), PC->LobbyPlayerId));
						if (AKWHeroCharacter* PH = PC->GetHero())
						{
							Entry.Team = PH->GetTeam();
							Entry.SelectedClass = PH->GetClassDef().Id;
						}
						else
						{
							Entry.Team = PC->IsSpectator() ? 2 : KWTeam::Red;
							Entry.SelectedClass = SelectedPlayerClass;
						}
						Entry.SlotIndex = 0;
						Entry.bIsHost = PC->IsLocalController() || (bIsDedicated && GS->LobbyPlayers.Num() == 0);
						Entry.bReady = true;
						Entry.bLockedIn = true;
						Entry.bArenaLoaded = false;
						GS->LobbyPlayers.Add(Entry);
						LobbyJoinTimes.Add(Entry.PlayerId, FPlatformTime::Seconds());
					}
				}
			}
			else
			{
				for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
				{
					LP.bArenaLoaded = false;
				}
			}

			GS->Phase = EKWMatchPhase::PreMatch;
			GS->PreMatchStage = EKWPreMatchStage::Loading;
			GS->PreMatchStageStartTime = GS->GetServerWorldTimeSeconds();
			GS->PreMatchCountdownEndTime = 0.0;
			GS->PreMatchCountdownDuration = 3.0f;
			GS->PreMatchReadyHumans = 0;
			GS->PreMatchTotalHumans = FMath::Max(1, GS->LobbyPlayers.Num());
			LastPreMatchCountBeep = 0;
			SyncOnlineHeartbeat();
			World->GetTimerManager().SetTimer(PreMatchTimer, this, &AKWGameMode::TickPreMatch, 0.10f, true);
			UE_LOG(LogKachiWars, Display, TEXT("KWMatch: PreMatch Loading started — %d heroes, %d humans, fillBots=%d"),
				Heroes.Num(), GS->PreMatchTotalHumans, bFillWithBots ? 1 : 0);
			return;
		}

		GS->Phase = EKWMatchPhase::Active;
		GS->PreMatchStage = EKWPreMatchStage::None;
		GS->MatchStartTime = GS->GetServerWorldTimeSeconds();
		SyncOnlineHeartbeat();
	}
	World->GetTimerManager().SetTimer(EconomyTimer, this, &AKWGameMode::EconomyTick, 0.25f, true);
	World->GetTimerManager().SetTimer(PerfTimer, this, &AKWGameMode::PerfLog, 10.f, true);
	Announce(TEXT("match_start"), FText::Format(NSLOCTEXT("KW", "MatchStart", "{0} — FIGHT!"), GS ? GS->ModeName : FText::GetEmpty()),
		bTropicalUniteMode
			? NSLOCTEXT("KW", "MatchStartUniteSub", "Collect Aeos Energy from wild monsters & dunk into Enemy Goal Zones — highest score in 10:00 wins!")
			: (bSkybridgeMap
				? FText::Format(NSLOCTEXT("KW", "MatchStartSkySub", "Destroy the enemy Nexus or reach {0} kills"), FText::AsNumber(KillLimit))
				: FText::Format(NSLOCTEXT("KW", "MatchStartSub", "First team to {0} kills wins"), FText::AsNumber(KillLimit))),
		KWColors::Hex(TEXT("00E5FF")), KWTeam::Red, 8);
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: started — %d heroes, kill limit %d, autoPlay=%d, spectate=%d, lan=%d"), Heroes.Num(), KillLimit, bAutoPlay ? 1 : 0, bSpectateOption ? 1 : 0, (GS && GS->bIsLanMatch) ? 1 : 0);
}

void AKWGameMode::RecomputePreMatchReadyCounts()
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || GS->Phase != EKWMatchPhase::PreMatch)
	{
		return;
	}
	int32 Ready = 0, Total = 0;
	for (const FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		++Total;
		if (LP.bArenaLoaded)
		{
			++Ready;
		}
	}
	GS->PreMatchTotalHumans = FMath::Max(1, Total);
	GS->PreMatchReadyHumans = Ready;
	if (GS->PreMatchStage == EKWPreMatchStage::Loading || GS->PreMatchStage == EKWPreMatchStage::Waiting)
	{
		if (Ready >= GS->PreMatchTotalHumans)
		{
			BeginPreMatchCountdown(3.0f);
		}
		else if (Ready > 0 && GS->PreMatchTotalHumans > 1 && GS->PreMatchStage == EKWPreMatchStage::Loading)
		{
			GS->PreMatchStage = EKWPreMatchStage::Waiting;
			GS->PreMatchStageStartTime = GS->GetServerWorldTimeSeconds();
		}
	}
}

void AKWGameMode::HandlePlayerArenaLoaded(AKWPlayerController* PC)
{
	if (IsAuthoritativeDedicatedMode() && PC && PC->IsLocalController())
	{
		return;
	}
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!PC || !GS || GS->Phase != EKWMatchPhase::PreMatch)
	{
		return;
	}
	bool bMatched = false;
	for (FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.PlayerId == PC->LobbyPlayerId || (PC->IsLocalController() && LP.bIsHost))
		{
			LP.bArenaLoaded = true;
			bMatched = true;
		}
	}
	if (!bMatched && GS->LobbyPlayers.Num() > 0)
	{
		GS->LobbyPlayers[0].bArenaLoaded = true;
	}
	RecomputePreMatchReadyCounts();
}

void AKWGameMode::PreMatchForceStart(AKWPlayerController* PC)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!IsLobbyHost(PC) || !GS || GS->Phase != EKWMatchPhase::PreMatch)
	{
		return;
	}
	if (GS->PreMatchStage == EKWPreMatchStage::Loading || GS->PreMatchStage == EKWPreMatchStage::Waiting)
	{
		BeginPreMatchCountdown(3.0f);
	}
}

void AKWGameMode::BeginPreMatchCountdown(float Seconds)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || GS->Phase != EKWMatchPhase::PreMatch || GS->PreMatchStage == EKWPreMatchStage::Countdown)
	{
		return;
	}
	GS->PreMatchStage = EKWPreMatchStage::Countdown;
	GS->PreMatchCountdownDuration = FMath::Max(1.0f, Seconds);
	GS->PreMatchStageStartTime = GS->GetServerWorldTimeSeconds();
	GS->PreMatchCountdownEndTime = GS->PreMatchStageStartTime + (double)GS->PreMatchCountdownDuration;
	LastPreMatchCountBeep = FMath::CeilToInt(GS->PreMatchCountdownDuration) + 1;
}

void AKWGameMode::TickPreMatch()
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || GS->Phase != EKWMatchPhase::PreMatch)
	{
		if (UWorld* W = GetWorld())
		{
			W->GetTimerManager().ClearTimer(PreMatchTimer);
		}
		return;
	}
	if (GS->PreMatchStage == EKWPreMatchStage::Countdown)
	{
		const float Rem = GS->GetPreMatchCountdownRemaining();
		const int32 SecInt = FMath::CeilToInt(Rem);
		if (SecInt > 0 && SecInt < LastPreMatchCountBeep)
		{
			LastPreMatchCountBeep = SecInt;
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayUiSfx(TEXT("ui_click"));
			}
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
				{
					if (!PC->IsLocalController())
					{
						PC->ClientPlayUiSfx(TEXT("ui_click"));
					}
				}
			}
		}
		if (Rem <= 0.f)
		{
			FinishPreMatchAndStartActive();
		}
	}
}

void AKWGameMode::FinishPreMatchAndStartActive()
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!World || !GS || GS->Phase != EKWMatchPhase::PreMatch)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(PreMatchTimer);

	for (AKWHeroCharacter* H : Heroes)
	{
		if (AKWHeroAIController* C = H ? H->GetHeroController() : nullptr)
		{
			C->SetFrozen(false);
		}
	}
	if (WaveManager)
	{
		WaveManager->StartWaves();
	}
	if (ArenaDirector)
	{
		ArenaDirector->StartDirector(Markers, PreMatchGroundZ);
	}

	GS->Phase = EKWMatchPhase::Active;
	GS->MatchStartTime = GS->GetServerWorldTimeSeconds();
	GS->PreMatchStage = EKWPreMatchStage::Fight;
	GS->PreMatchStageStartTime = GS->MatchStartTime;
	GS->WorldBoss = ArenaDirector ? ArenaDirector->GetBoss() : nullptr;
	GS->WorldBossSecondary = ArenaDirector ? ArenaDirector->GetBossSecondary() : nullptr;
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
	{
		if (Lan->IsHostBeaconActive())
		{
			Lan->UpdateHostBeaconStats(GS->ActivePlayerCount, TeamSize * 2, TEXT("ACTIVE"), TeamSize, KillLimit);
		}
	}
	SyncOnlineHeartbeat();
	World->GetTimerManager().SetTimer(EconomyTimer, this, &AKWGameMode::EconomyTick, 0.25f, true);
	World->GetTimerManager().SetTimer(PerfTimer, this, &AKWGameMode::PerfLog, 10.f, true);
	World->GetTimerManager().SetTimer(PreMatchFightClearTimer, this, &AKWGameMode::ClearFightOverlayStage, 0.90f, false);

	Announce(TEXT("match_start"), FText::Format(NSLOCTEXT("KW", "MatchStart", "{0} — FIGHT!"), GS->ModeName),
		bTropicalUniteMode
			? NSLOCTEXT("KW", "MatchStartUniteSub", "Collect Aeos Energy from wild monsters & dunk into Enemy Goal Zones — highest score in 10:00 wins!")
			: (bSkybridgeMap
				? FText::Format(NSLOCTEXT("KW", "MatchStartSkySub", "Destroy the enemy Nexus or reach {0} kills"), FText::AsNumber(KillLimit))
				: FText::Format(NSLOCTEXT("KW", "MatchStartSub", "First team to {0} kills wins"), FText::AsNumber(KillLimit))),
		KWColors::Hex(TEXT("00E5FF")), KWTeam::Red, 8);
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: ACTIVE after PreMatch — %d heroes, kill limit %d, fillBots=%d"),
		Heroes.Num(), KillLimit, bFillWithBots ? 1 : 0);
}

void AKWGameMode::ClearFightOverlayStage()
{
	if (AKWGameState* GS = GetGameState<AKWGameState>())
	{
		if (GS->PreMatchStage == EKWPreMatchStage::Fight)
		{
			GS->PreMatchStage = EKWPreMatchStage::None;
		}
	}
}

void AKWGameMode::SpawnStructures()
{
	if (bTropicalUniteMode)
	{
		// Pure Pokémon UNITE loop on Tropical Arena: 10 AKWGoalZones owned by ArenaDirector, zero lane towers/cores/pillars!
		return;
	}
	UWorld* World = GetWorld();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto HasAuthoredCoreMeshNear = [World](const FVector& Loc) -> bool
	{
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			const AStaticMeshActor* SMA = *It;
			if (!SMA || FVector::DistSquared2D(SMA->GetActorLocation(), Loc) > FMath::Square(450.f))
			{
				continue;
			}
			const UStaticMeshComponent* Comp = SMA->GetStaticMeshComponent();
			const UStaticMesh* Mesh = Comp ? Comp->GetStaticMesh() : nullptr;
			if (Mesh)
			{
				const FString MeshName = Mesh->GetName();
				if (MeshName.Contains(TEXT("Core")) || MeshName.Contains(TEXT("Reactor")) || MeshName.Contains(TEXT("Nexus")) || MeshName.Contains(TEXT("CrystalCluster")))
				{
					return true;
				}
			}
		}
		return false;
	};
	for (uint8 Team = 0; Team < 2; ++Team)
	{
		const FVector Def(Team == KWTeam::Red ? -4320.f : 4320.f, 0.f, 0.f);
		FVector RawCore = Def;
		const bool bHasMarker = Markers.Get(Team == KWTeam::Red ? TEXT("KW.Core.Red") : TEXT("KW.Core.Blue"), RawCore);
		const bool bUseAuthoredCore = bThreeLaneMap || bSkybridgeMap || (bHasMarker && HasAuthoredCoreMeshNear(RawCore));
		// When an authored 3D Core mesh + Block_Core blocker sits at KW.Core.*, anchor directly to marker Z so SnapToGround doesn't stack on top of the blocker.
		const FVector P = bUseAuthoredCore ? (RawCore + FVector(0.f, 0.f, 300.f)) : SnapToGround(RawCore, 300.f);
		// Classic Coliseum: the base structure is the armed crystal inhibitor; the other maps keep their passive Nexus.
		UClass* CoreClass = (bThreeLaneMap || bSkybridgeMap) ? AKWCore::StaticClass() : AKWInhibitor::StaticClass();
		if (AKWCore* Core = World->SpawnActor<AKWCore>(CoreClass, P, FRotator::ZeroRotator, SP))
		{
			Core->SetTeam(Team);
			if (bUseAuthoredCore)
			{
				Core->HideFallbackMeshes();
			}
		}
	}
	if (bSkybridgeMap)
	{
		// Spawn 4 mid-lane Defense Towers anchored cleanly at KW.Tower.{Red|Blue}.Mid.{1|2} without stacking on Block_Tower_*,
		// hiding placeholder primitive tower meshes so the level's sculpted SM_KW_SkyTower spires own the visuals!
		static const TCHAR* TeamNames[2] = { TEXT("Red"), TEXT("Blue") };
		int32 TowersSpawned = 0;
		for (uint8 Team = 0; Team < 2; ++Team)
		{
			for (int32 Tier = 1; Tier <= 2; ++Tier)
			{
				FVector TP;
				const FString Tag = FString::Printf(TEXT("KW.Tower.%s.Mid.%d"), TeamNames[Team], Tier);
				if (Markers.Get(Tag, TP))
				{
					// Anchor directly to TP.Z + capsule half-height (240 cm) so feet & RangeRing sit flush on the Z=0 skybridge deck.
					const FVector TowerPos = TP + FVector(0.f, 0.f, 240.f);
					if (AKWDefenseTower* T = World->SpawnActor<AKWDefenseTower>(AKWDefenseTower::StaticClass(), TowerPos, FRotator::ZeroRotator, SP))
					{
						T->InitTower(Team, Tier, TEXT("Mid"));
						T->HideVisualMeshes();
						T->EnableSkybridgeRules(0.40f, 0.40f, 3);
						++TowersSpawned;
					}
				}
			}
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWSkybridge: spawned %d crystal spire defense towers (authored visuals)"), TowersSpawned);
		return;
	}
	if (bThreeLaneMap)
	{
		// Spawn 22 upgrading 3-tier + Core Guardian plasma defense towers along Top, Mid, Bot, and Core!
		static const TCHAR* TeamNames[2] = { TEXT("Red"), TEXT("Blue") };
		static const TCHAR* LaneNames[3] = { TEXT("Top"), TEXT("Mid"), TEXT("Bot") };
		int32 TowersSpawned = 0;
		for (uint8 Team = 0; Team < 2; ++Team)
		{
			for (int32 L = 0; L < 3; ++L)
			{
				for (int32 Tier = 1; Tier <= 3; ++Tier)
				{
					FVector TP;
					const FString Tag = FString::Printf(TEXT("KW.Tower.%s.%s.%d"), TeamNames[Team], LaneNames[L], Tier);
					if (Markers.Get(Tag, TP))
					{
						if (AKWDefenseTower* T = World->SpawnActor<AKWDefenseTower>(AKWDefenseTower::StaticClass(), SnapToGround(TP, 210.f), FRotator::ZeroRotator, SP))
						{
							T->InitTower(Team, Tier, FName(LaneNames[L]));
							T->LateWeakenTime = AKWDefenseTower::ThreeLaneWeakenTime;
							// Same tower combat rules as Skybridge ARAM: closest target, sticky hero-aggro, defense pen, same-target ramp.
							T->EnableSkybridgeRules(0.40f, 0.40f, 3);
							++TowersSpawned;
						}
					}
				}
			}
			for (int32 C = 1; C <= 2; ++C)
			{
				FVector TP;
				const FString Tag = FString::Printf(TEXT("KW.Tower.%s.Core.%d"), TeamNames[Team], C);
				if (Markers.Get(Tag, TP))
				{
					if (AKWDefenseTower* T = World->SpawnActor<AKWDefenseTower>(AKWDefenseTower::StaticClass(), SnapToGround(TP, 210.f), FRotator::ZeroRotator, SP))
					{
						T->InitTower(Team, 4, TEXT("Core"));
						T->LateWeakenTime = AKWDefenseTower::ThreeLaneWeakenTime;
						T->EnableSkybridgeRules(0.40f, 0.40f, 3);
						++TowersSpawned;
					}
				}
			}
		}
		UE_LOG(LogKachiWars, Display, TEXT("KW3Lane: spawned %d upgrading plasma defense towers"), TowersSpawned);
		return;
	}
	TArray<FVector> Pillars;
	Markers.GetPrefixed(TEXT("KW.Pillar."), Pillars);
	if (Pillars.Num() == 0)
	{
		Pillars = { FVector(-480.f, -580.f, 0.f), FVector(480.f, -580.f, 0.f), FVector(-480.f, 580.f, 0.f), FVector(480.f, 580.f, 0.f) };
	}
	for (const FVector& Raw : Pillars)
	{
		World->SpawnActor<AKWPillar>(AKWPillar::StaticClass(), SnapToGround(Raw, 260.f), FRotator::ZeroRotator, SP);
	}
}

FVector AKWGameMode::HeroSpawnPoint(uint8 Team, int32 Index) const
{
	FVector P;
	const FString Tag = FString::Printf(TEXT("KW.HeroSpawn.%s.%d"), *KWTeam::Name(Team), Index + 1);
	if (Markers.Get(Tag, P))
	{
		return P;
	}
	const FVector F = GetFountainLocation(Team);
	const float Side = Team == KWTeam::Red ? 1.f : -1.f;
	return F + FVector(Side * 250.f, (Index - 2) * 220.f, 0.f);
}

AKWHeroCharacter* AKWGameMode::SpawnHero(FName ClassId, uint8 Team, int32 Index, bool bPlayer)
{
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FVector P = SnapToGround(HeroSpawnPoint(Team, Index), 133.f);
	const FRotator R(0.f, Team == KWTeam::Red ? 0.f : 180.f, 0.f);
	AKWHeroCharacter* Hero = GetWorld()->SpawnActor<AKWHeroCharacter>(AKWHeroCharacter::StaticClass(), P, R, SP);
	if (!Hero)
	{
		return nullptr;
	}
	Hero->InitHero(ClassId, Team, bPlayer);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWTeam::Color(Team), 1.f, KW_M(2.f));
	}
	if (AKWHeroAIController* C = Hero->GetHeroController())
	{
		static const float Lanes[] = { 0.f, -700.f, 700.f, -1400.f, 1400.f };
		static const float SkyLanes[] = { 0.f, -350.f, 350.f, -680.f, 680.f };
		static const float UniteLanes[] = { 0.f, -2700.f, 2700.f, -2700.f, 2700.f };
		C->LaneY = bTropicalUniteMode ? UniteLanes[Index % 5] : (bSkybridgeMap ? SkyLanes[Index % 5] : Lanes[Index % 5]);
		if (bThreeLaneMap)
		{
			static const TCHAR* LanePrefixes[3] = { TEXT("KW.Lane.Mid."), TEXT("KW.Lane.Top."), TEXT("KW.Lane.Bot.") };
			TArray<FVector> Path;
			Markers.GetPrefixed(LanePrefixes[Index % 3], Path);
			if (Team == KWTeam::Blue)
			{
				Algo::Reverse(Path);
			}
			C->SetThreeLanePath(Path, GetFountainLocation((uint8)(1 - Team)));
		}
		else if (bSkybridgeMap)
		{
			C->SetSkybridgeMode(GetFountainLocation((uint8)(1 - Team)));
		}
		C->ApplyDifficulty(AiDifficulty);
		C->SetBrainEnabled(!bPlayer || bAutoPlay);
	}
	else
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KW: hero %s has no AKWHeroAIController"), *Hero->GetName());
	}
	Heroes.Add(Hero);
	return Hero;
}

void AKWGameMode::SpawnHeroes()
{
	// Bots = the other Kachi class forms (spec §4, no duplicates). The web build drafts them in raw roster order, which gives
	// one side three ranged casters; here the first picks are a role-balanced draft (spec §15.5: melee blade / ranged /
	// support per side) and any further slots fall back to the remaining classes in roster order.
	// Draft history (480 s 4v4 autoplay runs, player = Kachi Blaze): Kurogane/Seraphina/Nova vs Ignis/Viper/Frost/Volt ->
	// 1/107 and 0/47; Aegis/Seraphina/Nova vs the same -> 9/35 (Ignis 13/1 and Viper 13/3 carried); the current cross draft
	// gave 14/23 with the trailing side winning the second half 11-3. Each side fields one STR bruiser, one carry, one
	// healer and one ranged caster (a different player class takes its slot from the pool; drafts skip used classes):
	//   Red  (player side): Kachi Blaze (melee striker), Ignis (STR warlord),  Seraphina (healer),   Volt (ranged tactician)
	//   Blue:               Viper (blade assassin),      Aegis (STR vanguard), Frost (mage w/ heal), Nova (ranged sniper)
	// Every slot keeps its role and picks one of the heroes that fill it, so all 27 show up in bot teams. -KWClassicDraft = always the first one.
	static const bool bClassicDraft = FParse::Param(FCommandLine::Get(), TEXT("KWClassicDraft"));
	auto OneOf = [](std::initializer_list<const TCHAR*> Ids) { return FName(Ids.begin()[bClassicDraft ? 0 : FMath::RandHelper((int32)Ids.size())]); };
	const FName AllyDraft[] = {
		OneOf({ TEXT("titan"), TEXT("azure"), TEXT("vanguard") }), OneOf({ TEXT("seraphina"), TEXT("jade") }),
		OneOf({ TEXT("volt"), TEXT("pulsar"), TEXT("stella") }), OneOf({ TEXT("ignis"), TEXT("shogun"), TEXT("havoc") }) };
	const FName EnemyDraft[] = {
		OneOf({ TEXT("brutus"), TEXT("reaper"), TEXT("raven") }), OneOf({ TEXT("aegis"), TEXT("azure"), TEXT("vanguard") }),
		OneOf({ TEXT("freya"), TEXT("ember"), TEXT("vex") }), OneOf({ TEXT("nova"), TEXT("sylvan"), TEXT("glacia"), TEXT("maverick") }),
		OneOf({ TEXT("kage"), TEXT("nightshade"), TEXT("tigra") }) };
	const FName PlayerClass = UKWHeroData::GetClassDef(SelectedPlayerClass).Id;
	TArray<FName> Used = { PlayerClass };
	TArray<FName> Pool;
	for (const FKWHeroClassDef& D : UKWHeroData::GetClasses())
	{
		Pool.Add(D.Id);
	}
	auto Pick = [&Used, &Pool](const FName* Draft, int32 DraftNum, int32 Index)
	{
		FName Id = Index < DraftNum ? Draft[Index] : NAME_None;
		if (Id.IsNone() || Used.Contains(Id))
		{
			Id = NAME_None;
			for (const FName& P : Pool)
			{
				if (!Used.Contains(P)) { Id = P; break; }
			}
			if (Id.IsNone()) Id = Pool[(Used.Num() + Index) % Pool.Num()]; // more heroes than classes: allow duplicates
		}
		Used.Add(Id);
		return Id;
	};

	// Test hook: -KWRoster=red1,red2,red3/blue1,blue2,blue3,blue4 (class ids, duplicates allowed) overrides the draft.
	TArray<FName> RosterRed, RosterBlue;
	FString RosterArg;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWRoster="), RosterArg, false))
	{
		FString R, B;
		if (!RosterArg.Split(TEXT("/"), &R, &B)) { R = RosterArg; }
		TArray<FString> Parts;
		R.ParseIntoArray(Parts, TEXT(","));
		for (const FString& P : Parts) RosterRed.Add(FName(*P.TrimStartAndEnd()));
		B.ParseIntoArray(Parts, TEXT(","));
		for (const FString& P : Parts) RosterBlue.Add(FName(*P.TrimStartAndEnd()));
		UE_LOG(LogKachiWars, Display, TEXT("KWMatch: roster override red=[%s] blue=[%s]"), *R, *B);
	}

	if (bLaunchedFromLobby)
	{
		AKWGameState* GS = GetGameState<AKWGameState>();
		TMap<int32, AKWPlayerController*> PcById;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
			{
				PcById.Add(PC->LobbyPlayerId, PC);
			}
		}
		PlayerHero = nullptr;
		TMap<AKWPlayerController*, AKWHeroCharacter*> AssignedMap;
		TArray<FName> TeamUsed[2];
		if (GS)
		{
			for (const FKWLobbyPlayer& LP : GS->LobbyPlayers)
			{
				if (LP.Team <= KWTeam::Blue)
				{
					TeamUsed[LP.Team].AddUnique(LP.SelectedClass);
					Used.AddUnique(LP.SelectedClass);
				}
			}
		}

		for (uint8 Team = 0; Team < 2; ++Team)
		{
			const FName* Draft = Team == KWTeam::Red ? AllyDraft : EnemyDraft;
			const int32 DraftNum = Team == KWTeam::Red ? UE_ARRAY_COUNT(AllyDraft) : UE_ARRAY_COUNT(EnemyDraft);
			int32 BotIdx = 0;
			for (int32 Slot = 0; Slot < TeamSize; ++Slot)
			{
				const FKWLobbyPlayer* Occ = GS ? GS->FindSlotOccupant(Team, Slot) : nullptr;
				AKWPlayerController** FoundPC = Occ ? PcById.Find(Occ->PlayerId) : nullptr;
				if (Occ && FoundPC && *FoundPC)
				{
					AKWHeroCharacter* H = SpawnHero(Occ->SelectedClass, Team, Slot, true);
					if (H)
					{
						AssignedMap.Add(*FoundPC, H);
						if ((*FoundPC)->IsLocalController())
						{
							PlayerHero = H;
						}
					}
				}
				else if (GS ? GS->IsSlotBotEnabled(Team, Slot) : bFillWithBots)
				{
					FName BotClass = Pick(Draft, DraftNum, BotIdx++);
					if (TeamUsed[Team].Contains(BotClass))
					{
						for (const FName& P : Pool)
						{
							if (!TeamUsed[Team].Contains(P)) { BotClass = P; break; }
						}
					}
					TeamUsed[Team].AddUnique(BotClass);
					SpawnHero(BotClass, Team, Slot, false);
				}
			}
		}

		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
			{
				if (IsAuthoritativeDedicatedMode() && !IsRunningDedicatedServer() && PC->IsLocalController())
				{
					continue;
				}
				if (AKWCameraPawn* Cam = PC->GetCameraPawn())
				{
					Cam->ClearMenuShowcaseView();
				}
				if (AKWHeroCharacter** Assigned = AssignedMap.Find(PC); Assigned && *Assigned)
				{
					ApplyPlayerProfileToHero(PC, *Assigned);
					PC->SetControlledHero(*Assigned, false);
				}
				else
				{
					PC->SetSpectatorMode(true);
					PC->ClientToast(NSLOCTEXT("KW", "SpecLobbyLaunch", "Spectating live match from Broadcast Channel"));
				}
			}
		}
		return;
	}

	if (bSpectateOption || IsAuthoritativeDedicatedMode())
	{
		// All-AI exhibition match or dedicated server pre-join: every hero on both teams is driven by the AI brain until humans take over.
		PlayerHero = nullptr;
		SpawnHero(PlayerClass, KWTeam::Red, 0, false);
	}
	else
	{
		PlayerHero = SpawnHero(PlayerClass, KWTeam::Red, 0, true);
	}
	if (bFillWithBots || bSpectateOption)
	{
		for (int32 i = 1; i < TeamSize; ++i)
		{
			SpawnHero(RosterRed.IsValidIndex(i - 1) ? RosterRed[i - 1] : Pick(AllyDraft, UE_ARRAY_COUNT(AllyDraft), i - 1), KWTeam::Red, i, false);
		}
		for (int32 i = 0; i < TeamSize; ++i)
		{
			SpawnHero(RosterBlue.IsValidIndex(i) ? RosterBlue[i] : Pick(EnemyDraft, UE_ARRAY_COUNT(EnemyDraft), i), KWTeam::Blue, i, false);
		}
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
		{
			// HandleStartingNewPlayer runs while the phase is still Lobby and arms the menu showcase camera even when no
			// menu opens (autoplay / -KWNoMenu); a started match always uses the RTS view.
			if (AKWCameraPawn* Cam = PC->GetCameraPawn())
			{
				Cam->ClearMenuShowcaseView();
			}
			AssignHumanPlayerToMatch(PC);
		}
	}
}

void AKWGameMode::NotifyTowersWeakened()
{
	if (bTowersWeakenedAnnounced)
	{
		return;
	}
	bTowersWeakenedAnnounced = true;
	Announce(TEXT("towers_weakened"), NSLOCTEXT("KW", "TowersWeakened", "TOWERS WEAKENED!"),
		NSLOCTEXT("KW", "TowersWeakenedSub", "All tower defense drops to 25% - push now"), FLinearColor(1.f, 0.35f, 0.08f), KWTeam::Neutral, 7);
}

void AKWGameMode::Announce(FName Id, const FText& Title, const FText& Subtitle, const FLinearColor& Color, uint8 Team, int32 Priority, AKWUnitBase* Killer, AKWUnitBase* Victim)
{
	FKWAnnouncement A;
	A.Id = Id;
	A.Title = Title;
	A.Subtitle = Subtitle;
	A.Color = Color;
	A.Team = Team;
	A.Priority = Priority;
	A.Killer = Killer;
	A.Victim = Victim;
	if (const AKWHeroCharacter* KH = Cast<AKWHeroCharacter>(Killer))
	{
		A.StreakCount = KH->Streak;
		A.MultiKillCount = KH->MultiKillCount;
	}
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->OnAnnouncement.Broadcast(A);
	}
	if (GetWorld() && (GetWorld()->GetNetMode() == NM_ListenServer || GetWorld()->GetNetMode() == NM_DedicatedServer))
	{
		if (AKWGameState* GS = GetGameState<AKWGameState>())
		{
			GS->MulticastAnnouncement(A);
		}
	}
	UE_LOG(LogKachiWars, Log, TEXT("KWAnnounce: [%s] %s — %s"), *Id.ToString(), *Title.ToString(), *Subtitle.ToString());
}

void AKWGameMode::HandleUnitKilled(AKWUnitBase* Victim, AKWUnitBase* Killer)
{
	if (!Victim || bPassive)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (AKWHeroCharacter* VictimHero = Cast<AKWHeroCharacter>(Victim))
	{
		HandleHeroKilled(VictimHero, Killer);
		return;
	}

	FKWKillEvent Ev;
	Ev.Victim = Victim;
	Ev.Killer = Killer;
	AKWHeroCharacter* KillerHero = Cast<AKWHeroCharacter>(Killer);
	if (KillerHero && KillerHero->GetTeam() != Victim->GetTeam())
	{
		// Killer earns the greatest XP & Gold (100%); allied teammates receive a shared portion (greater if nearby).
		Ev.KillerGold = FMath::RoundToInt(Victim->GetGoldBounty());
		Ev.KillerXp = FMath::RoundToInt(Victim->GetXpBounty());
		KillerHero->AddGold(Ev.KillerGold);
		KillerHero->AddXp(Ev.KillerXp);
		if (Victim->GetKind() == EKWUnitKind::Minion || Victim->GetKind() == EKWUnitKind::Neutral)
		{
			KillerHero->LastHits++;
		}
		const float BaseGold = Victim->GetGoldBounty();
		const float BaseXp = Victim->GetXpBounty();
		if (BaseGold > 0.f || BaseXp > 0.f)
		{
			for (AKWHeroCharacter* Ally : Heroes)
			{
				if (!Ally || Ally == KillerHero || Ally->GetTeam() != KillerHero->GetTeam())
				{
					continue;
				}
				const bool bNear = Ally->DistanceTo2D(Victim) <= KW_M(16.f);
				const float ShareXp = BaseXp * (bNear ? 0.45f : 0.25f);
				const float ShareGold = BaseGold * (bNear ? 0.30f : 0.18f);
				if (ShareXp > 0.f) Ally->AddXp(ShareXp);
				if (ShareGold > 0.f) Ally->AddGold(ShareGold);
			}
		}
	}
	else if (Victim->GetKind() == EKWUnitKind::Minion && Killer && Killer->GetTeam() != Victim->GetTeam())
	{
		// Allied minion/tower kill: nearby heroes earn 55% XP + 25% Gold, rest of the team gets 20% XP + 12% Gold.
		const float BaseGold = Victim->GetGoldBounty();
		const float BaseXp = Victim->GetXpBounty();
		for (AKWHeroCharacter* Ally : Heroes)
		{
			if (!Ally || Ally->GetTeam() != Killer->GetTeam())
			{
				continue;
			}
			const bool bNear = Ally->IsTargetable() && Ally->DistanceTo2D(Victim) <= KW_M(14.f);
			Ally->AddXp(BaseXp * (bNear ? 0.55f : 0.20f));
			Ally->AddGold(BaseGold * (bNear ? 0.25f : 0.12f));
		}
	}
	// Flagbearer payoff: grants its bonus gold bounty to every enemy hero within 12 m on death!
	if (const AKWMinion* DeadMinion = Cast<AKWMinion>(Victim); DeadMinion && DeadMinion->IsFlagbearer())
	{
		const float AuraGold = DeadMinion->GetFlagbearerAuraGoldBounty();
		const uint8 EnemyTeam = (DeadMinion->GetTeam() == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
		if (AuraGold > 0.f && Killer && Killer->GetTeam() == EnemyTeam)
		{
			int32 Recipients = 0;
			for (AKWHeroCharacter* EnemyHero : Heroes)
			{
				if (EnemyHero && EnemyHero->GetTeam() == EnemyTeam && EnemyHero->IsTargetable()
					&& EnemyHero->DistanceTo2D(DeadMinion) <= AKWMinion::FlagbearerAuraRadiusCm)
				{
					EnemyHero->AddGold(AuraGold);
					++Recipients;
				}
			}
			if (Recipients > 0 && Events)
			{
				Events->SpawnVfx(TEXT("NS_LevelUp"), DeadMinion->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("FACC15")), 0.85f, 110.f);
				UE_LOG(LogKachiWars, Log, TEXT("KWFlagbearer: %s slain -> +%.0fg AoE bounty awarded to %d nearby %s hero(es)"),
					*DeadMinion->GetDisplayName().ToString(), AuraGold, Recipients, *KWTeam::Name(EnemyTeam));
			}
		}
	}
	// Pokémon UNITE Wild Monster & Objective death drops + team rewards
	if (AKWGameState* UniteGS = GetGameState<AKWGameState>(); UniteGS && UniteGS->IsUniteMode())
	{
		if (AKWNeutralUnit* Neutral = Cast<AKWNeutralUnit>(Victim))
		{
			const int32 TotalEnergy = Neutral->GetEnergyDropCount();
			if (TotalEnergy > 0)
			{
				const FVector DropPos = Neutral->GetFeetLocation();
				const int32 OrbCount = (TotalEnergy <= 6) ? 1 : ((TotalEnergy <= 12) ? 2 : 3);
				int32 Rem = TotalEnergy;
				for (int32 i = 0; i < OrbCount && Rem > 0; ++i)
				{
					const int32 Chunk = (i == OrbCount - 1) ? Rem : FMath::Max(1, Rem / (OrbCount - i));
					AKWEnergyOrb::SpawnEnergyOrb(GetWorld(), DropPos, Chunk);
					Rem -= Chunk;
				}
			}
			if (KillerHero && KillerHero->GetTeam() <= KWTeam::Blue)
			{
				const uint8 WinTeam = KillerHero->GetTeam();
				const FString TeamStr = KWTeam::Name(WinTeam);
				switch (Neutral->GetUniteObjKind())
				{
				case EKWUniteObjKind::BuffAttack:
					KillerHero->ApplyRune(TEXT("double_damage"));
					break;
				case EKWUniteObjKind::BuffSpeed:
					KillerHero->ApplyRune(TEXT("haste"));
					break;
				case EKWUniteObjKind::TopObjective:
				{
					if (AKWGoalZone* WeakGoal = ArenaDirector ? ArenaDirector->FindFrontmostEnemyGoalInLane(WinTeam, TEXT("Top")) : nullptr)
					{
						WeakGoal->SetWeakenedFor(25.f);
					}
					for (AKWHeroCharacter* Ally : Heroes)
					{
						if (Ally && Ally->GetTeam() == WinTeam && !Ally->IsDead())
						{
							Ally->AddCarriedEnergy(10);
						}
					}
					Announce(TEXT("boss_slain"), NSLOCTEXT("KW", "TopObjSlainTitle", "FIREWALL COLOSSUS DEFEATED!"),
						FText::Format(NSLOCTEXT("KW", "TopObjSlainSub", "{0} Team weakened the Enemy Top Goal (25s) & gained +10 Energy!"), FText::FromString(TeamStr)),
						KWTeam::Color(WinTeam), WinTeam, 9, KillerHero, Neutral);
					break;
				}
				case EKWUniteObjKind::BotObjective:
				{
					for (AKWHeroCharacter* Ally : Heroes)
					{
						if (Ally && Ally->GetTeam() == WinTeam)
						{
							Ally->AddXp(400.f);
							if (!Ally->IsDead())
							{
								Ally->AddShield(Ally->GetMaxHealth() * 0.25f, 18.f);
								Ally->AddCarriedEnergy(8);
							}
						}
					}
					Announce(TEXT("boss_slain"), NSLOCTEXT("KW", "BotObjSlainTitle", "OVERCLOCK DRAGON DEFEATED!"),
						FText::Format(NSLOCTEXT("KW", "BotObjSlainSub", "{0} Team gained 25% MaxHP Shield, +400 XP & +8 Energy!"), FText::FromString(TeamStr)),
						KWTeam::Color(WinTeam), WinTeam, 9, KillerHero, Neutral);
					break;
				}
				case EKWUniteObjKind::CenterLegendary:
				{
					for (AKWHeroCharacter* Ally : Heroes)
					{
						if (Ally && Ally->GetTeam() == WinTeam && !Ally->IsDead())
						{
							Ally->AddCarriedEnergy(25);
							Ally->AddShield(Ally->GetMaxHealth() * 0.30f, 25.f);
							Ally->ApplyRune(TEXT("haste"));
						}
					}
					if (ArenaDirector)
					{
						ArenaDirector->WeakenAllEnemyGoals(WinTeam, 30.f);
					}
					Announce(TEXT("boss_slain"), NSLOCTEXT("KW", "CenterBossSlainTitle", "BLUE SCREEN TITAN CONQUERED!"),
						FText::Format(NSLOCTEXT("KW", "CenterBossSlainSub", "{0} Team gained +25 Energy, 30% Shield, Haste & WEAKENED ALL ENEMY GOALS (30s)!"), FText::FromString(TeamStr)),
						KWColors::Hex(TEXT("FACC15")), WinTeam, 10, KillerHero, Neutral);
					break;
				}
				default:
					break;
				}
			}
		}
	}
	if (Events)
	{
		Events->OnUnitKilled.Broadcast(Ev);
	}
	if (GetWorld() && (GetWorld()->GetNetMode() == NM_ListenServer || GetWorld()->GetNetMode() == NM_DedicatedServer))
	{
		if (AKWGameState* GS = GetGameState<AKWGameState>())
		{
			GS->MulticastKillEvent(Ev, false);
		}
	}
	if (Victim->GetKind() == EKWUnitKind::Structure && Cast<AKWCore>(Victim))
	{
		EndMatch(Victim->GetTeam() == KWTeam::Red ? KWTeam::Blue : KWTeam::Red, Cast<AKWInhibitor>(Victim) ? TEXT("Inhibitor destroyed") : TEXT("Ancient Core destroyed"));
	}
}

void AKWGameMode::HandleHeroKilled(AKWHeroCharacter* Victim, AKWUnitBase* Killer, bool bAegisRevive)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = GetGameState<AKWGameState>();
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	const double Now = GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	const int32 VictimLevel = Victim->GetHeroLevel();

	// Credit: killer hero, or the most recent enemy hero damager (10 s) when a minion/neutral finished the job.
	AKWHeroCharacter* KillerHero = Cast<AKWHeroCharacter>(Killer);
	TArray<AKWHeroCharacter*> Damagers;
	Victim->GetRecentHeroDamagers(10.f, Damagers);
	Damagers.RemoveAll([Victim](AKWHeroCharacter* H) { return !H || H->GetTeam() == Victim->GetTeam(); });
	if (!KillerHero || KillerHero->GetTeam() == Victim->GetTeam())
	{
		KillerHero = Damagers.Num() > 0 ? Damagers.Last() : nullptr;
	}
	const uint8 ScoringTeam = KillerHero ? KillerHero->GetTeam() : (Killer && Killer->GetTeam() != Victim->GetTeam() && Killer->GetTeam() != KWTeam::Neutral ? Killer->GetTeam() : 255);

	FKWKillEvent Ev;
	Ev.Victim = Victim;
	Ev.Killer = KillerHero ? KillerHero : Killer;

	const int32 EndedStreak = Victim->Streak;
	Victim->Streak = 0;
	Victim->Deaths++;
	Victim->MultiKillCount = 0;

	if (KillerHero)
	{
		int32 Gold = FMath::RoundToInt(Victim->GetGoldBounty());
		// spec §8: kill XP x1.25 for an underdog killer (>= 3 levels below the enemy team's average level).
		float EnemyLevelSum = 0.f;
		int32 EnemyCount = 0;
		for (const AKWHeroCharacter* H : Heroes)
		{
			if (H && H->GetTeam() == Victim->GetTeam())
			{
				EnemyLevelSum += H->GetHeroLevel();
				++EnemyCount;
			}
		}
		const bool bUnderdog = EnemyCount > 0 && KillerHero->GetHeroLevel() + 3 <= EnemyLevelSum / EnemyCount;
		// Bot-match tuning (not in the web build): a killer above the victim's level gets 10 % less kill XP per level of
		// difference (min 40 %), so early kills do not snowball a whole team several levels ahead.
		const int32 LevelLead = KillerHero->GetHeroLevel() - Victim->GetHeroLevel();
		const float LeadScale = LevelLead > 0 ? FMath::Max(0.4f, 1.f - 0.1f * LevelLead) : 1.f;
		const int32 Xp = FMath::RoundToInt(Victim->GetXpBounty() * (bUnderdog ? 1.25f : 1.f) * LeadScale);
		KillerHero->Kills++;
		KillerHero->OnTakedown();
		KillerHero->Streak++;
		KillerHero->MultiKillCount = (Now - KillerHero->LastKillTime <= 15.0) ? KillerHero->MultiKillCount + 1 : 1;
		KillerHero->LastKillTime = Now;

		if (GS && !GS->bFirstBloodTaken)
		{
			GS->bFirstBloodTaken = true;
			Ev.bFirstBlood = true;
			Gold += 1500;
			Announce(TEXT("first_blood"), NSLOCTEXT("KW", "FirstBlood", "FIRST BLOOD!"),
				FText::Format(NSLOCTEXT("KW", "FirstBloodSub", "{0} drew FIRST BLOOD on {1}!"), KillerHero->GetDisplayName(), Victim->GetDisplayName()),
				KWColors::Hex(TEXT("FF243C")), KillerHero->GetTeam(), 10, KillerHero, Victim);
		}
		const int32 StreakGold = UKWHeroData::StreakBonusGold(KillerHero->Streak);
		Gold += StreakGold;
		if (KillerHero->Streak >= 3)
		{
			const FText StreakTitle = UKWHeroData::StreakName(KillerHero->Streak);
			const FLinearColor StreakCol =
				KillerHero->Streak >= 10 ? KWColors::Hex(TEXT("FF243C")) :
				KillerHero->Streak >= 8  ? KWColors::Hex(TEXT("E879F9")) :
				KillerHero->Streak >= 6  ? KWColors::Hex(TEXT("FF4D88")) :
				KillerHero->Streak >= 5  ? KWColors::Hex(TEXT("F97316")) :
				KWColors::Hex(TEXT("FFC83D"));
			Announce(*FString::Printf(TEXT("streak_%d"), FMath::Min(12, KillerHero->Streak)), StreakTitle,
				FText::Format(NSLOCTEXT("KW", "StreakSub", "{0} is on a {1}-kill streak — {2}"), KillerHero->GetDisplayName(), FText::AsNumber(KillerHero->Streak), StreakTitle),
				StreakCol, KillerHero->GetTeam(), 7, KillerHero, Victim);
		}
		if (EndedStreak >= 3)
		{
			Ev.ShutdownGold = 500 * FMath::Min(7, EndedStreak - 2);
			Gold += Ev.ShutdownGold;
			Announce(TEXT("shutdown"), NSLOCTEXT("KW", "Shutdown", "SHUTDOWN!"),
				FText::Format(NSLOCTEXT("KW", "ShutdownSub", "{0} shut down {1}'s streak (+{2}g)!"), KillerHero->GetDisplayName(), Victim->GetDisplayName(), FText::AsNumber(Ev.ShutdownGold)),
				KWColors::Hex(TEXT("FACC15")), KillerHero->GetTeam(), 8, KillerHero, Victim);
		}
		if (KillerHero->MultiKillCount >= 2)
		{
			Ev.MultiKill = KillerHero->MultiKillCount;
			const FText MultiTitle = UKWHeroData::MultiKillName(Ev.MultiKill);
			const FLinearColor MultiCol =
				Ev.MultiKill >= 6 ? KWColors::Hex(TEXT("FF243C")) :
				Ev.MultiKill == 5 ? KWColors::Hex(TEXT("E879F9")) :
				Ev.MultiKill == 4 ? KWColors::Hex(TEXT("FF4D88")) :
				Ev.MultiKill == 3 ? KWColors::Hex(TEXT("F97316")) :
				KWColors::Hex(TEXT("38BDF8"));
			const int32 MultiPrio = Ev.MultiKill >= 5 ? 10 : 9;
			Announce(*FString::Printf(TEXT("multi_%d"), FMath::Min(6, Ev.MultiKill)), MultiTitle,
				FText::Format(NSLOCTEXT("KW", "MultiKillSub", "{0} unleashed a {1}"), KillerHero->GetDisplayName(), MultiTitle),
				MultiCol, KillerHero->GetTeam(), MultiPrio, KillerHero, Victim);
		}
		Ev.KillerGold = Gold;
		Ev.KillerXp = Xp;
		Ev.KillerStreak = KillerHero->Streak;
		KillerHero->AddGold(Gold);
		KillerHero->AddXp(Xp);

		// Assists & Team-Shared Kill XP/Gold: killer received 100%; assisters earn 55% XP + assist gold; rest of team earns 30% XP + 20% base kill gold.
		const float BaseKillGold = Victim->GetGoldBounty();
		for (AKWHeroCharacter* A : Damagers)
		{
			if (A != KillerHero && A->GetTeam() == KillerHero->GetTeam())
			{
				Ev.Assisters.Add(A);
			}
		}
		const float AssistEachGold = Ev.Assisters.Num() > 0
			? (250.f + 40.f * VictimLevel + BaseKillGold * 0.25f + 0.4f * Ev.ShutdownGold / Ev.Assisters.Num())
			: 0.f;
		for (AKWHeroCharacter* A : Ev.Assisters)
		{
			A->Assists++;
			A->OnTakedown();
			A->AddGold(AssistEachGold);
			A->AddXp(Xp * 0.55f);
		}
		for (AKWHeroCharacter* Ally : Heroes)
		{
			if (!Ally || Ally == KillerHero || Ally->GetTeam() != KillerHero->GetTeam() || Ev.Assisters.Contains(Ally))
			{
				continue;
			}
			Ally->AddGold(BaseKillGold * 0.20f);
			Ally->AddXp(Xp * 0.30f);
		}
	}

	if (GS && ScoringTeam <= KWTeam::Blue)
	{
		(ScoringTeam == KWTeam::Red ? GS->RedScore : GS->BlueScore)++;
		GS->Unanswered[ScoringTeam]++;
		GS->Unanswered[1 - ScoringTeam] = 0;
		const int32 U = GS->Unanswered[ScoringTeam];
		if (U == 5 || (U > 5 && (U % 2) == 1))
		{
			Announce(TEXT("ownage"), NSLOCTEXT("KW", "Ownage", "OWNAGE!"),
				FText::Format(NSLOCTEXT("KW", "OwnageSub", "{0} Team is OWNING! ({1} unanswered kills)"), FText::FromString(KWTeam::Name(ScoringTeam)), FText::AsNumber(U)),
				KWTeam::Color(ScoringTeam), ScoringTeam, 8);
		}
		if (bSkybridgeMap && WaveManager)
		{
			const int32 NewTeamKills = (ScoringTeam == KWTeam::Red) ? GS->RedScore : GS->BlueScore;
			WaveManager->NotifyTeamKillCountChanged(ScoringTeam, NewTeamKills);
		}
		if (Events)
		{
			Events->OnScoreChanged.Broadcast(GS->RedScore, GS->BlueScore);
		}
	}

	if (GS && GS->IsUniteMode())
	{
		// Unite mode: defeated hero drops half their carried Aeos Energy as collectible Energy Orbs
		Victim->DropHalfEnergyOnDeath();
	}
	const float RespawnSeconds = bAegisRevive ? AKWBossDropItem::AegisStasisSeconds : UKWHeroData::RespawnTime(VictimLevel);
	Victim->RespawnAtTime = bAegisRevive ? 0.0 : (Now + RespawnSeconds);
	Ev.VictimRespawnTime = RespawnSeconds;
	if (Events)
	{
		Events->OnHeroKilled.Broadcast(Ev);
		Events->OnUnitKilled.Broadcast(Ev);
		if (!bAegisRevive)
		{
			Events->OnHeroDied.Broadcast(Victim, RespawnSeconds);
		}
	}
	if (GS && (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer))
	{
		GS->MulticastKillEvent(Ev, true);
		if (!bAegisRevive)
		{
			GS->MulticastHeroDied(Victim, RespawnSeconds);
		}
	}
	UE_LOG(LogKachiWars, Log, TEXT("KWKill: %s (%s) killed %s (%s)%s gold=%d xp=%d score R/B=%d/%d"),
		Ev.Killer ? *Ev.Killer->GetDisplayName().ToString() : TEXT("?"), Ev.Killer ? *KWTeam::Name(Ev.Killer->GetTeam()) : TEXT("-"),
		*Victim->GetDisplayName().ToString(), *KWTeam::Name(Victim->GetTeam()),
		bAegisRevive ? TEXT(" [AEGIS]") : TEXT(""),
		Ev.KillerGold, Ev.KillerXp, GS ? GS->RedScore : 0, GS ? GS->BlueScore : 0);

	if (GS && GS->Phase == EKWMatchPhase::Active && !GS->IsUniteMode())
	{
		if (GS->RedScore >= KillLimit) EndMatch(KWTeam::Red, TEXT("Kill limit reached"));
		else if (GS->BlueScore >= KillLimit) EndMatch(KWTeam::Blue, TEXT("Kill limit reached"));
	}
}

void AKWGameMode::EndMatch(uint8 WinningTeam, const FString& Reason)
{
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || GS->Phase == EKWMatchPhase::Ended)
	{
		return;
	}
	GS->Phase = EKWMatchPhase::Ended;
	ClearSurrenderVote();
	GS->WinningTeam = WinningTeam;
	GS->EndReason = Reason;
	GS->MatchEndTime = GS->GetServerWorldTimeSeconds();

	// Ensure reusable 24/7 dedicated hosts generate a unique per-match report ID once per match (avoiding duplicate drops on match #2+)
	if (OnlineMatchId.IsEmpty() && ActiveMatchReportId.IsEmpty())
	{
		FString RoomPrefix = OnlineRoomId;
		if (RoomPrefix.IsEmpty())
		{
			if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				RoomPrefix = Online->GetActiveRoomId();
			}
		}
		ActiveMatchReportId = FString::Printf(TEXT("%s-%lld"),
			RoomPrefix.IsEmpty() ? TEXT("kw-ded") : *RoomPrefix,
			FDateTime::UtcNow().ToUnixTimestamp());
	}

	// Capture authoritative match summary BEFORE clearing DisconnectedHeroesByPlayerId
	const FString MatchSummaryJson = BuildMatchResultSummaryJson(WinningTeam, Reason);
	LastMatchSummaryJson = MatchSummaryJson;

	DisconnectedHeroesByPlayerId.Reset();
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
	{
		if (Lan->IsHostBeaconActive())
		{
			Lan->UpdateHostBeaconStats(GS->ActivePlayerCount, TeamSize * 2, TEXT("ENDED"), TeamSize, KillLimit);
		}
	}
	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		if (Online->IsRoomHeartbeatActive())
		{
			Online->UpdateRoomHeartbeatStats(GS->ActivePlayerCount, TeamSize * 2, TEXT("ENDED"), TeamSize, KillLimit);
		}
		if (!IsAuthoritativeDedicatedMode())
		{
			Online->MarkMatchEndedCleanly();
		}
#if PLATFORM_WASM
		if (Online->IsLaunchedFromWebLobby())
		{
			if (UWorld* WasmWorld = GetWorld())
			{
				WasmWorld->GetTimerManager().ClearTimer(WasmLobbyReturnTimer);
				WasmWorld->GetTimerManager().SetTimer(WasmLobbyReturnTimer, this, &AKWGameMode::TriggerWasmLobbyReturn, 5.0f, false);
			}
		}
#endif
	}
	if (IsAuthoritativeDedicatedMode() && !OnlineApiUrl.IsEmpty())
	{
		PostDedicatedMatchResult(MatchSummaryJson);
	}
	if (IsAuthoritativeDedicatedMode() && CountActiveHumanPlayers() == 0)
	{
		ScheduleDedicatedResetIfEmpty((bAgonesEnabled || !OnlineMatchId.IsEmpty()) ? 10.0f : 20.0f);
	}
	if (WaveManager)
	{
		WaveManager->StopWaves();
	}
	if (ArenaDirector)
	{
		ArenaDirector->StopDirector();
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	for (AKWHeroCharacter* H : Heroes)
	{
		if (!H) continue;
		if (AKWHeroAIController* C = H->GetHeroController())
		{
			C->SetFrozen(true);
		}
		if (H->GetTeam() == WinningTeam && !H->IsDead() && Events)
		{
			const TCHAR* VictoryFolder = TEXT("/Game/KachiWars/Characters/Kachi/Montages");
			const FName VictoryId = H->GetClassDef().Id;
			UAnimMontage* M = VictoryId == TEXT("tigra") ? Events->GetMontage(VictoryFolder, TEXT("AM_Kachi_TigerVictory"), VictoryId)	// handstand flip
				: VictoryId == TEXT("raven") ? Events->GetMontage(VictoryFolder, TEXT("AM_Kachi_SpearVictory"), VictoryId)				// spear whirl, then at rest
				: VictoryId == TEXT("ryuji") ? Events->GetMontage(VictoryFolder, TEXT("AM_Kachi_KatanaVictory"), VictoryId)				// last cut, blade put away
				: nullptr;
			if (!M)
			{
				M = Events->GetMontage(VictoryFolder, TEXT("AM_Kachi_Victory"), VictoryId);
			}
			if (M)
			{
				H->PlayUnitMontage(M);
			}
		}
	}
	if (bSpectateOption)
	{
		const bool bRedWon = WinningTeam == KWTeam::Red;
		Announce(bRedWon ? FName(TEXT("red_wins")) : FName(TEXT("blue_wins")),
			bRedWon ? NSLOCTEXT("KW", "RedWins", "RED TEAM WINS!") : NSLOCTEXT("KW", "BlueWins", "BLUE TEAM WINS!"),
			FText::FromString(Reason), KWTeam::Color(WinningTeam), WinningTeam, 10);
	}
	else
	{
		const bool bPlayerWon = WinningTeam == KWTeam::Red;
		Announce(bPlayerWon ? FName(TEXT("victory")) : FName(TEXT("defeat")), bPlayerWon ? NSLOCTEXT("KW", "Victory", "VICTORY") : NSLOCTEXT("KW", "Defeat", "DEFEAT"),
			FText::FromString(Reason), bPlayerWon ? KWColors::Hex(TEXT("FFC83D")) : KWColors::Hex(TEXT("CF151A")), WinningTeam, 10);
	}
	if (Events)
	{
		Events->OnMatchEnd.Broadcast(WinningTeam, Reason);
	}
	if (GetWorld() && (GetWorld()->GetNetMode() == NM_ListenServer || GetWorld()->GetNetMode() == NM_DedicatedServer))
	{
		GS->MulticastMatchEnd((int32)WinningTeam, Reason);
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: END winner=%s reason=\"%s\" t=%.0f score R/B=%d/%d"),
		*KWTeam::Name(WinningTeam), *Reason, GS->GetMatchTime(), GS->RedScore, GS->BlueScore);
}

void AKWGameMode::EconomyTick()
{
	const float Dt = 0.25f;
	AKWGameState* GS = GetGameState<AKWGameState>();
	if (!GS || GS->Phase != EKWMatchPhase::Active)
	{
		return;
	}
	const double Now = GS->GetServerWorldTimeSeconds();
	// Pokémon UNITE 10-Minute Match Countdown, Final 2 Minutes (2x Scores + Center Legendary Boss) & Point-Based Victory
	if (GS->IsUniteMode())
	{
		const float TimeRem = GS->GetUniteTimeRemaining();
		if (TimeRem <= 120.f && !GS->IsFinalTwoMinutes())
		{
			GS->SetFinalTwoMinutes(true);
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				Events->OnFinalStretch.Broadcast();
			}
			GS->MulticastFinalStretch();
			if (ArenaDirector)
			{
				ArenaDirector->SpawnUniteLegendaryBoss();
			}
			Announce(TEXT("boss_spawn"), NSLOCTEXT("KW", "FinalStretchTitle", "FINAL STRETCH — 2× SCORES!"),
				NSLOCTEXT("KW", "FinalStretchSub", "All Goals award DOUBLE points · Blue Screen Titan has awakened in the Center Pit!"),
				KWColors::Hex(TEXT("FACC15")), KWTeam::Neutral, 10);
			UE_LOG(LogKachiWars, Display, TEXT("KWUnite: FINAL STRETCH started (2x scores + Blue Screen Titan spawned)"));
		}
		if (TimeRem <= 0.f)
		{
			const uint8 Winner = GS->ComputeUniteWinner();
			const FString Reason = FString::Printf(TEXT("Time Up — Red %d vs Blue %d"),
				GS->GetUniteScore(KWTeam::Red), GS->GetUniteScore(KWTeam::Blue));
			EndMatch(Winner, Reason);
			return;
		}
	}
	// Replicate objective countdowns (quantized to whole seconds so GameState does not dirty every 0.25 s tick).
	const float NextWaveSec = WaveManager ? FMath::CeilToFloat(FMath::Max(0.f, WaveManager->GetNextWaveIn())) : 0.f;
	if (!FMath::IsNearlyEqual(GS->NextWaveIn, NextWaveSec)) { GS->NextWaveIn = NextWaveSec; }
	if (ArenaDirector)
	{
		const float NextRuneSec = FMath::CeilToFloat(FMath::Max(0.f, ArenaDirector->GetNextRuneIn()));
		const float BossRespawnSec = FMath::CeilToFloat(FMath::Max(0.f, ArenaDirector->GetBossRespawnIn()));
		if (!FMath::IsNearlyEqual(GS->NextRuneIn, NextRuneSec)) { GS->NextRuneIn = NextRuneSec; }
		if (!FMath::IsNearlyEqual(GS->BossRespawnIn, BossRespawnSec)) { GS->BossRespawnIn = BossRespawnSec; }
		GS->WorldBoss = ArenaDirector->GetBoss();
		GS->WorldBossSecondary = ArenaDirector->GetBossSecondary();
	}
	GS->ActivePlayerCount = CountActiveHumanPlayers();
	GS->SpectatorCount = CountSpectators();
	// Catch-up for the trailing team (not in the web build; added because 4v4 bot Kill Races snowballed to 3/51 once one
	// side won the first team fight): when a team's average level trails the other team's, its heroes earn
	// (gap >= 1.5 levels) passive XP x(1 + 0.5 x gap, max x3) and passive gold x1.5.
	float LevelSum[2] = { 0.f, 0.f };
	int32 LevelNum[2] = { 0, 0 };
	for (const AKWHeroCharacter* H : Heroes)
	{
		if (H && H->GetTeam() < 2)
		{
			LevelSum[H->GetTeam()] += H->GetHeroLevel();
			++LevelNum[H->GetTeam()];
		}
	}
	float CatchUpXp[2] = { 1.f, 1.f };
	float CatchUpGold[2] = { 1.f, 1.f };
	if (LevelNum[0] > 0 && LevelNum[1] > 0)
	{
		const float Gap = LevelSum[1] / LevelNum[1] - LevelSum[0] / LevelNum[0]; // > 0: red trails
		const uint8 Trailing = Gap > 0.f ? 0 : 1;
		const float AbsGap = FMath::Abs(Gap);
		if (AbsGap >= 1.5f)
		{
			CatchUpXp[Trailing] = FMath::Min(3.f, 1.f + 0.5f * AbsGap);
			CatchUpGold[Trailing] = 1.5f;
		}
	}
	// Passive gold ticks cleanly every PassiveGoldInterval seconds (default 2.0 s)
	const float GoldStep = FMath::Max(0.5f, PassiveGoldInterval);
	PassiveGoldAccum += Dt;
	const bool bAwardPassiveGold = (PassiveGoldAccum + KINDA_SMALL_NUMBER >= GoldStep);
	if (bAwardPassiveGold)
	{
		PassiveGoldAccum = FMath::Max(0.f, PassiveGoldAccum - GoldStep);
	}
	for (AKWHeroCharacter* H : Heroes)
	{
		if (!H)
		{
			continue;
		}
		if (H->IsDead())
		{
			if (Now >= H->RespawnAtTime)
			{
				const FVector P = SnapToGround(HeroSpawnPoint(H->GetTeam(), Heroes.IndexOfByKey(H) % TeamSize), H->GetSimpleCollisionHalfHeight());
				H->Respawn(P, FRotator(0.f, H->GetTeam() == KWTeam::Red ? 0.f : 180.f, 0.f));
			}
			continue;
		}
		// Passive income: gold ticks every 2.0 s (player 90 g / 2 s = 45 g/s; bots scale with difficulty + catch-up).
		const AKWHeroAIController* C = H->GetHeroController();
		const uint8 HT = FMath::Min<uint8>(H->GetTeam(), 1);
		if (H->IsPlayerHero())
		{
			if (bAwardPassiveGold)
			{
				H->AddGold(PlayerPassiveGold * GoldStep);
			}
			// -KWAutoPlay: the player hero is driven by the bot brain, so it also gets the bot passive XP (fair 4v4 bot test).
			if (bAutoPlay && C)
			{
				H->AddXp(C->Profile.PassiveXpPerSec * CatchUpXp[HT] * Dt);
			}
		}
		else if (C)
		{
			if (bAwardPassiveGold)
			{
				H->AddGold(C->Profile.PassiveGoldPerSec * CatchUpGold[HT] * GoldStep);
			}
			H->AddXp(C->Profile.PassiveXpPerSec * CatchUpXp[HT] * Dt);
		}
		// Fountain: inside own base deck (|x| > 34 m on own side, |y| < 13 m) or circular Tropical Base Dome => 15 % HP & MP per second.
		const FVector L = H->GetActorLocation();
		const FVector F = GetFountainLocation(H->GetTeam());
		bool bIn = false;
		if (bTropicalUniteMode)
		{
			bIn = FVector::DistSquared2D(L, F) <= FMath::Square(1050.f);
		}
		else
		{
			const bool bOwnSide = (H->GetTeam() == KWTeam::Red) ? (L.X < F.X + 500.f) : (L.X > F.X - 500.f);
			bIn = bOwnSide && FMath::Abs(L.Y - F.Y) < 1300.f;
		}
		H->SetInFountain(bIn);
		if (bIn)
		{
			H->Heal(H->GetMaxHealth() * FountainRegenPct * Dt, nullptr, false);
			H->RestoreMana(H->GetMaxMana() * FountainRegenPct * Dt);
		}
	}
}

void AKWGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bWebLobbyAutoJoinChecked && IsInMainMenu())
	{
		if (APlayerController* FirstPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			bWebLobbyAutoJoinChecked = true;
			if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				Online->TryAutoJoinFromWebLobby(FirstPC);
			}
		}
	}
	const double Real = FApp::GetDeltaTime();
	PerfFrames++;
	PerfRealSeconds += Real;
	PerfMaxFrame = FMath::Max(PerfMaxFrame, Real);
}

void AKWGameMode::PerfLog()
{
	const AKWGameState* GS = GetGameState<AKWGameState>();
	int32 HeroesAlive = 0;
	for (const AKWHeroCharacter* H : Heroes)
	{
		if (H && !H->IsDead()) ++HeroesAlive;
	}
	const int32 Minions = WaveManager ? WaveManager->GetActiveTotal() : 0;
	const double Fps = PerfRealSeconds > 0.0 ? PerfFrames / PerfRealSeconds : 0.0;
	const double FrameMs = PerfFrames > 0 ? 1000.0 * PerfRealSeconds / PerfFrames : 0.0;
	const double GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	const double RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	const double GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	FString Levels;
	for (const AKWHeroCharacter* H : Heroes)
	{
		if (H) Levels += FString::Printf(TEXT("%s%d "), H->GetTeam() == KWTeam::Red ? TEXT("R") : TEXT("B"), H->GetHeroLevel());
	}
	// Player hero + camera state (diagnostics for unattended screenshots).
	FVector PL = FVector::ZeroVector;
	if (PlayerHero) PL = PlayerHero->GetActorLocation() / 100.f;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AKWCameraPawn* Cam = PC ? Cast<AKWCameraPawn>(PC->GetPawn()) : nullptr;
	UE_LOG(LogKachiWars, Display, TEXT("KWMatch: t=%.0f score R/B=%d/%d heroes=%d minions=%d fps=%.1f frameMs=%.2f maxFrameMs=%.1f gameMs=%.2f renderMs=%.2f gpuMs=%.2f levels=[%s] player=(%.1f,%.1f,%.1f)%s cam=%.1fm"),
		GS ? GS->GetMatchTime() : 0.f, GS ? GS->RedScore : 0, GS ? GS->BlueScore : 0, HeroesAlive, Minions, Fps, FrameMs, PerfMaxFrame * 1000.0,
		GameMs, RenderMs, GpuMs, *Levels.TrimEnd(), PL.X, PL.Y, PL.Z, (PlayerHero && PlayerHero->IsDead()) ? TEXT("dead") : TEXT(""),
		Cam ? Cam->GetZoom() : 0.f);
	PerfFrames = 0;
	PerfRealSeconds = 0.0;
	PerfMaxFrame = 0.0;

	// Integration/perf test hook: -KWExecAt=<matchSeconds>:<console+command>[;<sec>:<cmd>...] ('+' = space), e.g.
	// -KWExecAt=60:csvprofile+frames=1200 runs "csvprofile frames=1200" at the first perf tick at/after t=60 s.
	FString ExecArg;
	if (GS && FParse::Value(FCommandLine::Get(), TEXT("KWExecAt="), ExecArg, false))
	{
		TArray<FString> Entries;
		ExecArg.ParseIntoArray(Entries, TEXT(";"), true);
		for (int32 i = 0; i < Entries.Num(); ++i)
		{
			FString At, Cmd;
			if (!Entries[i].Split(TEXT(":"), &At, &Cmd) || (PerfExecDoneMask & (1u << i)))
			{
				continue;
			}
			if (GS->GetMatchTime() + 0.5f >= FCString::Atof(*At))
			{
				PerfExecDoneMask |= (1u << i);
				Cmd.ReplaceInline(TEXT("+"), TEXT(" "));
				UE_LOG(LogKachiWars, Display, TEXT("KWMatch: exec '%s' at t=%.0f"), *Cmd, GS->GetMatchTime());
				if (APlayerController* ExecPC = GetWorld()->GetFirstPlayerController())
				{
					ExecPC->ConsoleCommand(Cmd, false);
				}
			}
		}
	}
}
