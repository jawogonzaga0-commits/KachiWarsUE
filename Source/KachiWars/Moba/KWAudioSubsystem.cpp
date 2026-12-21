#include "KWAudioSubsystem.h"
#include "KachiWars.h"
#include "KWEventsSubsystem.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWNeutralUnit.h"
#include "KWPlayerController.h"
#include "KWCameraPawn.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* GOriginalSfxNames[] = {
		TEXT("assassin_skill"), TEXT("attack_1"), TEXT("energy_beam"), TEXT("explosion_1"),
		TEXT("ice_beam"), TEXT("ice_cracking"), TEXT("ice_freezing"), TEXT("knife_blade_hit"),
		TEXT("large_explosion"), TEXT("laser_gun"), TEXT("machine_gun"), TEXT("magi_sound"),
		TEXT("metal_hit"), TEXT("punch_2"), TEXT("punch_sound"), TEXT("robot_sound"),
		TEXT("shattering_ice"), TEXT("slash_hit"), TEXT("sword_clash"), TEXT("sword_hit"),
		TEXT("thud_impact")
	};

	const TCHAR* GSynthSfxNames[] = {
		TEXT("ui_click"), TEXT("ui_hover"), TEXT("hero_lock_in"), TEXT("lobby_join"), TEXT("lobby_chat"),
		TEXT("shop_buy"), TEXT("shop_sell"), TEXT("shop_forge"), TEXT("gold_coin"), TEXT("item_use"),
		TEXT("level_up"), TEXT("rune_pickup"), TEXT("teleport_pad"), TEXT("flash_step"),
		TEXT("recall_cast"), TEXT("respawn"), TEXT("hero_death"), TEXT("crit_flash"),
		TEXT("dodge_whoosh"), TEXT("match_start_horn"), TEXT("boss_roar"),
		TEXT("victory_fanfare"), TEXT("defeat_stinger")
	};

	const TCHAR* GAnnouncerNames[] = {
		TEXT("beyond_godlike"), TEXT("blood_lust"), TEXT("dominating"), TEXT("double_kill"),
		TEXT("first_blood"), TEXT("godlike"), TEXT("killing_spree"), TEXT("mega_kill"),
		TEXT("monster_kill"), TEXT("ownage"), TEXT("quadra_kill"), TEXT("rampage"),
		TEXT("shutdown"), TEXT("triple_kill"), TEXT("ultra_kill"), TEXT("unstoppable"),
		TEXT("wicked_sick"),
		TEXT("match_start"), TEXT("boss_spawn"), TEXT("boss_slain"), TEXT("runes"),
		TEXT("victory"), TEXT("defeat")
	};

	const TCHAR* GHeroIds[] = {
		TEXT("kachi"), TEXT("ryuji"), TEXT("aegis"), TEXT("seraphina"), TEXT("vex"),
		TEXT("nova"), TEXT("kage"), TEXT("freya"), TEXT("ignis"), TEXT("volt"),
		TEXT("titan"), TEXT("brutus"),
		TEXT("reaper"), TEXT("vanguard"), TEXT("havoc"), TEXT("azure"), TEXT("shogun"),
		TEXT("sylvan"), TEXT("glacia"), TEXT("nightshade"), TEXT("tigra"), TEXT("maverick"),
		TEXT("pulsar"), TEXT("stella"), TEXT("ember"), TEXT("jade"), TEXT("raven")
	};

	const TCHAR* GVoiceEvents[] = {
		TEXT("select"), TEXT("move"), TEXT("attack"), TEXT("skill"),
		TEXT("ult"), TEXT("kill"), TEXT("death"), TEXT("respawn")
	};

	const TCHAR* GBgmNames[] = {
		TEXT("Menu"), TEXT("Day"), TEXT("Night"), TEXT("Intense"), TEXT("PCWorthMaster"), TEXT("TitanUlt")
	};

	float GetDefaultCooldownForCue(FName CueId)
	{
		const FString S = CueId.ToString().ToLower();
		if (S.Contains(TEXT("ui_hover"))) return 0.025f;
		if (S.Contains(TEXT("ui_click")) || S.Contains(TEXT("lobby_chat"))) return 0.030f;
		if (S.Contains(TEXT("shop_"))) return 0.040f;
		if (S.Contains(TEXT("punch")) || S.Contains(TEXT("slash")) || S.Contains(TEXT("sword_hit")) || S.Contains(TEXT("knife")) || S.Contains(TEXT("attack_1")) || S.Contains(TEXT("laser_gun"))) return 0.045f;
		if (S.Contains(TEXT("metal_hit"))) return 0.055f;
		if (S.Contains(TEXT("sword_clash"))) return 0.060f;
		if (S.Contains(TEXT("flash_step"))) return 0.065f;
		if (S.Contains(TEXT("thud_impact"))) return 0.070f;
		if (S.Contains(TEXT("explosion")) || S.Contains(TEXT("energy_beam")) || S.Contains(TEXT("shattering_ice"))) return 0.085f;
		return 0.050f;
	}
}

UKWAudioSubsystem* UKWAudioSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UKWAudioSubsystem>() : nullptr;
}

bool UKWAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W
		&& W->IsGameWorld()
		&& W->GetNetMode() != NM_DedicatedServer
		&& FApp::CanEverRender()
		&& !FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
}

void UKWAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (UKWSettingsSubsystem* Settings = UKWSettingsSubsystem::Get(&InWorld))
	{
		CachedSettings = Settings->GetData();
		SettingsHandle = Settings->OnSettingsChanged.AddUObject(this, &UKWAudioSubsystem::HandleSettingsChanged);
	}

	PreloadAllAudio();
	BindDelegates();

	InWorld.GetTimerManager().SetTimer(AudioTickTimer, this, &UKWAudioSubsystem::TickAudio, 0.05f, true, 0.1f);
}

void UKWAudioSubsystem::Deinitialize()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(AudioTickTimer);
		if (UKWSettingsSubsystem* Settings = UKWSettingsSubsystem::Get(W))
		{
			if (SettingsHandle.IsValid())
			{
				Settings->OnSettingsChanged.Remove(SettingsHandle);
				SettingsHandle.Reset();
			}
		}
		if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(W))
		{
			Ev->OnDamage.RemoveAll(this);
			Ev->OnHeroKilled.RemoveAll(this);
			Ev->OnUnitKilled.RemoveAll(this);
			Ev->OnAnnouncement.RemoveAll(this);
			Ev->OnHeroLevelUp.RemoveAll(this);
			Ev->OnHeroDied.RemoveAll(this);
			Ev->OnHeroRespawn.RemoveAll(this);
			Ev->OnMatchEnd.RemoveAll(this);
		}
	}

	auto StopComp = [](TObjectPtr<UAudioComponent>& Comp)
	{
		if (Comp)
		{
			Comp->Stop();
			Comp = nullptr;
		}
	};
	StopComp(ActiveBgmComp);
	StopComp(FadingBgmComp);
	StopComp(UltThemeComp);
	StopComp(ActiveAnnouncerComp);
	StopComp(ActiveVoiceComp);

	Super::Deinitialize();
}

void UKWAudioSubsystem::PreloadAllAudio()
{
	int32 Missing = 0;

	auto LoadWave = [&](const FString& AssetPath) -> USoundWave*
	{
		USoundWave* SW = LoadObject<USoundWave>(nullptr, *AssetPath);
		if (!SW)
		{
			++Missing;
			UE_LOG(LogKachiWars, Warning, TEXT("KWAudio: missing sound asset %s"), *AssetPath);
		}
		return SW;
	};

	for (const TCHAR* Name : GOriginalSfxNames)
	{
		const FString AssetName = FString::Printf(TEXT("SW_Sfx_%s"), Name);
		const FString Path = FString::Printf(TEXT("/Game/KachiWars/Audio/SFX/%s.%s"), *AssetName, *AssetName);
		if (USoundWave* SW = LoadWave(Path))
		{
			SfxMap.Add(FName(*AssetName), SW);
			SfxMap.Add(FName(Name), SW);
		}
	}

	for (const TCHAR* Name : GSynthSfxNames)
	{
		const FString AssetName = FString::Printf(TEXT("SW_Synth_%s"), Name);
		const FString Path = FString::Printf(TEXT("/Game/KachiWars/Audio/SFX/%s.%s"), *AssetName, *AssetName);
		if (USoundWave* SW = LoadWave(Path))
		{
			SfxMap.Add(FName(*AssetName), SW);
			SfxMap.Add(FName(Name), SW);
		}
	}

	for (const TCHAR* Name : GAnnouncerNames)
	{
		const FString AssetName = FString::Printf(TEXT("SW_Ann_%s"), Name);
		const FString Path = FString::Printf(TEXT("/Game/KachiWars/Audio/Announcer/%s.%s"), *AssetName, *AssetName);
		if (USoundWave* SW = LoadWave(Path))
		{
			AnnouncerMap.Add(FName(Name), SW);
		}
	}

	for (const TCHAR* HeroId : GHeroIds)
	{
		for (const TCHAR* Ev : GVoiceEvents)
		{
			const FString AssetName = FString::Printf(TEXT("SW_VO_%s_%s"), HeroId, Ev);
			const FString Path = FString::Printf(TEXT("/Game/KachiWars/Audio/Voices/%s/%s.%s"), HeroId, *AssetName, *AssetName);
			if (USoundWave* SW = LoadWave(Path))
			{
				const FName Key(*FString::Printf(TEXT("%s_%s"), HeroId, Ev));
				VoiceMap.Add(Key, SW);
			}
		}
	}

	for (const TCHAR* Bgm : GBgmNames)
	{
		const FString AssetName = FString::Printf(TEXT("SW_BGM_%s"), Bgm);
		const FString Path = FString::Printf(TEXT("/Game/KachiWars/Audio/Music/%s.%s"), *AssetName, *AssetName);
		if (USoundWave* SW = LoadWave(Path))
		{
			BgmMap.Add(FName(Bgm), SW);
		}
	}

	const int32 UniqueSfx = SfxMap.Num() / 2;
	UE_LOG(LogKachiWars, Display, TEXT("KWAudio: ready sfx=%d ann=%d voice=%d bgm=%d missing=%d"),
		UniqueSfx, AnnouncerMap.Num(), VoiceMap.Num(), BgmMap.Num(), Missing);
}

void UKWAudioSubsystem::BindDelegates()
{
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnDamage.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleDamage);
		Ev->OnHeroKilled.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleHeroKilled);
		Ev->OnUnitKilled.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleUnitKilled);
		Ev->OnAnnouncement.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleAnnouncement);
		Ev->OnHeroLevelUp.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleHeroLevelUp);
		Ev->OnHeroDied.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleHeroDied);
		Ev->OnHeroRespawn.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleHeroRespawn);
		Ev->OnMatchEnd.AddUniqueDynamic(this, &UKWAudioSubsystem::HandleMatchEnd);
	}
}

void UKWAudioSubsystem::HandleSettingsChanged(const FKWUserSettingsData& NewSettings)
{
	const bool bRockChanged = (CachedSettings.bBattleRockMusic != NewSettings.bBattleRockMusic);
	CachedSettings = NewSettings;
	if (ActiveBgmComp && ActiveBgmComp->IsPlaying())
	{
		ActiveBgmComp->SetVolumeMultiplier(FMath::Max(0.0001f, GetMusicGain() * ActiveBgmFade));
	}
	if (FadingBgmComp && FadingBgmComp->IsPlaying())
	{
		FadingBgmComp->SetVolumeMultiplier(FMath::Max(0.0001f, GetMusicGain() * FadingBgmFade));
	}
	if (bRockChanged)
	{
		UpdateMusicState(0.01f);
	}
}

// =====================================================================================================================
// Volume & Spatial Helpers
// =====================================================================================================================

float UKWAudioSubsystem::VolCurve(int32 Pct)
{
	const float Norm = FMath::Clamp(Pct / 100.f, 0.f, 1.f);
	return Norm <= 0.f ? 0.f : FMath::Pow(Norm, 1.25f);
}

float UKWAudioSubsystem::GetSfxGain() const
{
	return CachedSettings.bMuteAll ? 0.f : VolCurve(CachedSettings.SfxVolume);
}

float UKWAudioSubsystem::GetMusicGain() const
{
	return CachedSettings.bMuteAll ? 0.f : (VolCurve(CachedSettings.MusicVolume) * CurrentDuckGain * 0.42f);
}

float UKWAudioSubsystem::GetUiGain() const
{
	return CachedSettings.bMuteAll ? 0.f : VolCurve(CachedSettings.UiVolume);
}

float UKWAudioSubsystem::GetAnnouncerGain() const
{
	return CachedSettings.bMuteAll ? 0.f : (VolCurve(CachedSettings.UiVolume) * 1.05f);
}

float UKWAudioSubsystem::GetVoiceGain() const
{
	if (CachedSettings.bMuteAll)
	{
		return 0.f;
	}
	return FMath::Max(VolCurve(CachedSettings.SfxVolume), VolCurve(CachedSettings.UiVolume)) * 1.08f;
}

float UKWAudioSubsystem::ComputeSpatialScale(const FVector& Location, bool bAlwaysAudible) const
{
	if (bAlwaysAudible)
	{
		return 1.f;
	}
	const UWorld* W = GetWorld();
	const AKWPlayerController* PC = W ? Cast<AKWPlayerController>(W->GetFirstPlayerController()) : nullptr;
	if (!PC)
	{
		return 1.f;
	}
	FVector Focus = FVector::ZeroVector;
	if (const AKWCameraPawn* Cam = PC->GetCameraPawn())
	{
		Focus = Cam->GetFocus();
	}
	else if (const AKWHeroCharacter* Hero = PC->GetHero())
	{
		Focus = Hero->GetActorLocation();
	}
	else
	{
		return 1.f;
	}

	const float Dist = FVector::Dist2D(Focus, Location);
	if (Dist <= 1400.f)
	{
		return 1.f;
	}
	if (Dist >= 3800.f)
	{
		return 0.f;
	}
	const float T = (Dist - 1400.f) / (3800.f - 1400.f);
	const float Inv = 1.f - T;
	return 0.15f + 0.85f * (Inv * Inv);
}

bool UKWAudioSubsystem::IsLocalOrFocusedHero(const AKWHeroCharacter* Hero) const
{
	if (!Hero)
	{
		return false;
	}
	const UWorld* W = GetWorld();
	const AKWPlayerController* PC = W ? Cast<AKWPlayerController>(W->GetFirstPlayerController()) : nullptr;
	if (!PC)
	{
		return Hero->IsPlayerHero();
	}
	if (PC->IsSpectator())
	{
		if (const AKWHeroCharacter* Spec = PC->GetSpectatedHero())
		{
			return Spec == Hero;
		}
		return IsNearCamera(Hero->GetActorLocation(), 1800.f);
	}
	return PC->GetHero() == Hero;
}

bool UKWAudioSubsystem::IsNearCamera(const FVector& Location, float MaxDistCm) const
{
	const UWorld* W = GetWorld();
	const AKWPlayerController* PC = W ? Cast<AKWPlayerController>(W->GetFirstPlayerController()) : nullptr;
	if (!PC)
	{
		return true;
	}
	if (const AKWCameraPawn* Cam = PC->GetCameraPawn())
	{
		return FVector::Dist2D(Cam->GetFocus(), Location) <= MaxDistCm;
	}
	return true;
}

bool UKWAudioSubsystem::CanPlayCue(FName CueKey, float CooldownSec)
{
	const UWorld* W = GetWorld();
	if (!W)
	{
		return false;
	}
	const double Now = W->GetRealTimeSeconds();
	if (const double* Last = CueCooldowns.Find(CueKey))
	{
		if (Now - *Last < CooldownSec)
		{
			return false;
		}
	}
	CueCooldowns.Add(CueKey, Now);
	return true;
}

USoundWave* UKWAudioSubsystem::FindSfx(FName CueId) const
{
	if (const TObjectPtr<USoundWave>* Found = SfxMap.Find(CueId))
	{
		return Found->Get();
	}
	return nullptr;
}

// =====================================================================================================================
// Music State Machine, Crossfade & Ducking
// =====================================================================================================================

void UKWAudioSubsystem::DuckMusic(float TargetGain, float HoldSec, float ReleaseSec)
{
	const UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const double Now = W->GetRealTimeSeconds();
	const float Clamped = FMath::Clamp(TargetGain, 0.2f, 1.f);
	if (Now < DuckHoldUntil)
	{
		DuckTargetGain = FMath::Min(DuckTargetGain, Clamped);
	}
	else
	{
		DuckTargetGain = Clamped;
	}
	DuckHoldUntil = FMath::Max(DuckHoldUntil, Now + FMath::Max(0.1f, HoldSec));
	DuckReleaseRate = 1.f / FMath::Max(0.25f, ReleaseSec);
}

void UKWAudioSubsystem::SetMusicTheme(EKWMusicTheme NewTheme)
{
	if (NewTheme == CurrentTheme)
	{
		return;
	}
	CurrentTheme = NewTheme;

	if (FadingBgmComp)
	{
		FadingBgmComp->Stop();
		FadingBgmComp = nullptr;
		FadingBgmFade = 0.f;
	}

	if (ActiveBgmComp)
	{
		FadingBgmComp = ActiveBgmComp;
		FadingBgmFade = ActiveBgmFade;
		ActiveBgmComp = nullptr;
		ActiveBgmFade = 0.f;
	}

	if (NewTheme == EKWMusicTheme::None)
	{
		return;
	}

	FName Key = TEXT("Menu");
	switch (NewTheme)
	{
	case EKWMusicTheme::Menu:       Key = TEXT("Menu"); break;
	case EKWMusicTheme::Day:        Key = TEXT("Day"); break;
	case EKWMusicTheme::Night:      Key = TEXT("Night"); break;
	case EKWMusicTheme::Intense:    Key = TEXT("Intense"); break;
	case EKWMusicTheme::BattleRock: Key = TEXT("PCWorthMaster"); break;
	default: break;
	}

	USoundWave* Wave = BgmMap.FindRef(Key);
	UWorld* W = GetWorld();
	if (!Wave || !W)
	{
		return;
	}

	// Ensure runtime looping flag is on
	Wave->bLooping = true;
	ActiveBgmFade = 0.01f;
	ActiveBgmComp = UGameplayStatics::SpawnSound2D(W, Wave, FMath::Max(0.0001f, GetMusicGain() * ActiveBgmFade), 1.f, 0.f, nullptr, false, false);
	if (ActiveBgmComp)
	{
		ActiveBgmComp->bAutoDestroy = false;
		ActiveBgmComp->bIsUISound = true;
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWAudio: BGM -> %s (comp=%s)"), *Key.ToString(), ActiveBgmComp ? TEXT("playing") : TEXT("null/nosound"));
}

void UKWAudioSubsystem::StartUltTheme(float Seconds)
{
	UWorld* W = GetWorld();
	USoundWave* Wave = BgmMap.FindRef(TEXT("TitanUlt"));
	if (!W || !Wave || W->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const double Now = W->GetRealTimeSeconds();
	if (UltThemeComp && Now < UltThemeUntil - Seconds + 1.0)
	{
		return;		// the same cast, reported twice on a listen server
	}
	if (UltThemeComp)
	{
		UltThemeComp->Stop();
	}
	UltThemeUntil = Now + Seconds;
	UltThemeComp = UGameplayStatics::SpawnSound2D(W, Wave, FMath::Max(0.0001f, GetMusicGain()), 1.f, 0.f, nullptr, false, false);
	if (UltThemeComp)
	{
		UltThemeComp->bAutoDestroy = false;
		UltThemeComp->bIsUISound = true;
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWAudio: ultimate theme for %.0f s (comp=%s)"), Seconds, UltThemeComp ? TEXT("playing") : TEXT("null/nosound"));
}

void UKWAudioSubsystem::UpdateUltTheme(float Dt, double Now)
{
	if (!UltThemeComp)
	{
		UltThemeFade = 0.f;
		return;
	}
	const bool bOn = Now < UltThemeUntil && CurrentTheme != EKWMusicTheme::None && CurrentTheme != EKWMusicTheme::Menu;
	UltThemeFade = bOn ? FMath::Min(1.f, UltThemeFade + Dt / 0.25f) : FMath::Max(0.f, UltThemeFade - Dt / 1.2f);
	if (!bOn && UltThemeFade <= 0.005f)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWAudio: ultimate theme over (was playing %d, match music playing %d)"), UltThemeComp->IsPlaying() ? 1 : 0, ActiveBgmComp && ActiveBgmComp->IsPlaying() ? 1 : 0);
		UltThemeComp->Stop();
		UltThemeComp = nullptr;
		UltThemeFade = 0.f;
		return;
	}
	UltThemeComp->SetVolumeMultiplier(FMath::Max(0.0001f, GetMusicGain() * (bOn ? 1.f : UltThemeFade)));
}

void UKWAudioSubsystem::TickAudio()
{
	const float Dt = 0.05f;
	UpdateMusicState(Dt);
	UpdateAnnouncerQueue();
}

void UKWAudioSubsystem::UpdateMusicState(float Dt)
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const double Now = W->GetRealTimeSeconds();

	// Desired theme based on match phase, boss combat, kill race climax, and 240s day/night cycle
	EKWMusicTheme Desired = EKWMusicTheme::Menu;
	if (const AKWGameState* GS = W->GetGameState<AKWGameState>())
	{
		switch (GS->GetPhase())
		{
		case EKWMatchPhase::Lobby:
		case EKWMatchPhase::RoomLobby:
		case EKWMatchPhase::HeroSelect:
		case EKWMatchPhase::PreMatch:
			Desired = EKWMusicTheme::Menu;
			break;
		case EKWMatchPhase::Ended:
			Desired = EKWMusicTheme::None;
			break;
		case EKWMatchPhase::Active:
		{
			// Match music: the owner's "PC Worth Master" song — toggleable ON/OFF live during battle!
			if (CachedSettings.bBattleRockMusic && BgmMap.Contains(TEXT("PCWorthMaster")))
			{
				Desired = EKWMusicTheme::BattleRock;
				break;
			}
			bool bIntense = false;
			if (const AKWWorldBoss* Boss = GS->GetWorldBoss())
			{
				if (!Boss->IsDead() && Boss->GetAggroTarget() != nullptr)
				{
					bIntense = true;
				}
			}
			if (const AKWWorldBoss* Boss2 = GS->GetWorldBossSecondary())
			{
				if (!Boss2->IsDead() && Boss2->GetAggroTarget() != nullptr)
				{
					bIntense = true;
				}
			}
			const int32 HighScore = FMath::Max(GS->RedScore, GS->BlueScore);
			if (GS->KillLimit > 0 && HighScore >= FMath::Max(1, GS->KillLimit - 5))
			{
				bIntense = true;
			}
			if (bIntense)
			{
				Desired = EKWMusicTheme::Intense;
			}
			else
			{
				const float Cyc = FMath::Fmod(FMath::Max(0.f, GS->GetMatchTime()), 240.f);
				Desired = (Cyc >= 120.f) ? EKWMusicTheme::Night : EKWMusicTheme::Day;
			}
			break;
		}
		}
	}

	if (Desired != CurrentTheme)
	{
		SetMusicTheme(Desired);
	}

	// Ducking envelope
	if (Now < DuckHoldUntil)
	{
		CurrentDuckGain = FMath::FInterpTo(CurrentDuckGain, DuckTargetGain, Dt, 12.f);
	}
	else
	{
		CurrentDuckGain = FMath::Min(1.f, CurrentDuckGain + Dt * DuckReleaseRate);
	}

	// Crossfade (1.2s)
	const float FadeSpeed = 1.f / 1.2f;
	UpdateUltTheme(Dt, Now);
	const float MusicBus = GetMusicGain() * FMath::Lerp(1.f, 0.02f, UltThemeFade);
	if (ActiveBgmComp)
	{
		ActiveBgmFade = FMath::Min(1.f, ActiveBgmFade + Dt * FadeSpeed);
		ActiveBgmComp->SetVolumeMultiplier(FMath::Max(0.0001f, MusicBus * ActiveBgmFade));
	}
	if (FadingBgmComp)
	{
		FadingBgmFade = FMath::Max(0.f, FadingBgmFade - Dt * FadeSpeed);
		if (FadingBgmFade <= 0.005f)
		{
			FadingBgmComp->Stop();
			FadingBgmComp = nullptr;
		}
		else
		{
			FadingBgmComp->SetVolumeMultiplier(FMath::Max(0.0001f, MusicBus * FadingBgmFade));
		}
	}
}

// =====================================================================================================================
// UI, World SFX, Basic Attacks, & Three.js Skill Archetypes
// =====================================================================================================================

void UKWAudioSubsystem::PlayUiSfx(FName CueId, float Pitch, float VolumeScale)
{
	const float Gain = GetUiGain() * VolumeScale;
	if (Gain <= 0.001f)
	{
		return;
	}
	if (!CanPlayCue(CueId, GetDefaultCooldownForCue(CueId)))
	{
		return;
	}
	USoundWave* Wave = FindSfx(CueId);
	UWorld* W = GetWorld();
	if (Wave && W)
	{
		UGameplayStatics::PlaySound2D(W, Wave, Gain, FMath::Clamp(Pitch, 0.5f, 2.f));
	}
}

void UKWAudioSubsystem::PlayWorldSfx(FName CueId, const FVector& Location, float Pitch, float VolumeScale, bool bAlwaysAudible)
{
	const float Bus = GetSfxGain();
	if (Bus <= 0.001f)
	{
		return;
	}
	const float Spatial = ComputeSpatialScale(Location, bAlwaysAudible);
	const float FinalVol = Bus * VolumeScale * Spatial;
	if (FinalVol <= 0.005f)
	{
		return;
	}
	if (!CanPlayCue(CueId, GetDefaultCooldownForCue(CueId)))
	{
		return;
	}
	USoundWave* Wave = FindSfx(CueId);
	UWorld* W = GetWorld();
	if (Wave && W)
	{
		UGameplayStatics::PlaySound2D(W, Wave, FinalVol, FMath::Clamp(Pitch, 0.5f, 2.f));
	}
}

void UKWAudioSubsystem::ScheduleDelayedSfx(FName CueId, FVector Location, float DelaySec, float Pitch, float VolumeScale)
{
	if (DelaySec <= 0.005f)
	{
		PlayWorldSfx(CueId, Location, Pitch, VolumeScale);
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	TWeakObjectPtr<UKWAudioSubsystem> WeakThis(this);
	FTimerHandle Tmp;
	W->GetTimerManager().SetTimer(Tmp, FTimerDelegate::CreateLambda([WeakThis, CueId, Location, Pitch, VolumeScale]()
	{
		if (UKWAudioSubsystem* Self = WeakThis.Get())
		{
			Self->PlayWorldSfx(CueId, Location, Pitch, VolumeScale);
		}
	}), DelaySec, false);
}

void UKWAudioSubsystem::PlayHeroBasicAttack(FName ClassId, const FVector& Location, bool bCrit)
{
	const FString Id = ClassId.ToString().ToLower();
	const float Jitter = FMath::FRandRange(0.94f, 1.06f);
	const float Vol = bCrit ? 0.96f : 0.80f;

	if (Id == TEXT("kachi"))
	{
		const bool bSecond = bCrit || ((PunchAlternateIdx++ % 2) == 1);
		PlayWorldSfx(bSecond ? TEXT("punch_2") : TEXT("punch_sound"), Location, Jitter, Vol);
	}
	else if (Id == TEXT("ryuji"))
	{
		PlayWorldSfx(bCrit ? TEXT("sword_hit") : TEXT("slash_hit"), Location, Jitter, Vol);
	}
	else if (Id == TEXT("nova"))
	{
		PlayWorldSfx(bCrit ? TEXT("machine_gun") : TEXT("laser_gun"), Location, Jitter, Vol * 0.92f);
	}
	else if (Id == TEXT("volt"))
	{
		PlayWorldSfx(TEXT("laser_gun"), Location, Jitter * 1.08f, Vol * 0.92f);
	}
	else if (Id == TEXT("kage"))
	{
		PlayWorldSfx(TEXT("knife_blade_hit"), Location, Jitter * 1.04f, Vol);
	}
	else if (Id == TEXT("aegis"))
	{
		PlayWorldSfx(bCrit ? TEXT("thud_impact") : TEXT("metal_hit"), Location, Jitter * 0.95f, Vol);
	}
	else if (Id == TEXT("titan"))
	{
		PlayWorldSfx(bCrit ? TEXT("thud_impact") : TEXT("punch_2"), Location, Jitter * 0.82f, Vol * 1.05f);
	}
	else if (Id == TEXT("brutus"))
	{
		PlayWorldSfx(bCrit ? TEXT("sword_clash") : TEXT("sword_hit"), Location, Jitter * 0.84f, Vol * 1.05f);
	}
	else if (Id == TEXT("ignis"))
	{
		PlayWorldSfx(TEXT("explosion_1"), Location, Jitter * 1.18f, Vol * 0.78f);
	}
	else if (Id == TEXT("freya"))
	{
		PlayWorldSfx(bCrit ? TEXT("shattering_ice") : TEXT("ice_beam"), Location, Jitter, Vol * 0.92f);
	}
	else if (Id == TEXT("seraphina") || Id == TEXT("vex"))
	{
		PlayWorldSfx(TEXT("magi_sound"), Location, Jitter * (Id == TEXT("seraphina") ? 1.08f : 0.92f), Vol * 0.90f);
	}
	else
	{
		const FKWHeroClassDef Def = UKWHeroData::GetClassDef(ClassId);
		const FName Sound = bCrit ? Def.BasicCritSound : Def.BasicSound;
		PlayWorldSfx(Sound.IsNone() ? FName(TEXT("attack_1")) : Sound, Location, Jitter, Vol * 0.90f);
	}

	if (bCrit)
	{
		PlayWorldSfx(TEXT("crit_flash"), Location, Jitter, 0.72f);
	}
}

void UKWAudioSubsystem::PlaySkillAudio(FName ClassId, EKWSkillSlot Slot, const FVector& Location, bool bAllowVoice)
{
	if (Slot == EKWSkillSlot::FlashStep)
	{
		PlayWorldSfx(TEXT("flash_step"), Location, FMath::FRandRange(0.95f, 1.06f), 0.92f);
		return;
	}
	if (Slot == EKWSkillSlot::Guard)
	{
		PlayWorldSfx(TEXT("metal_hit"), Location, FMath::FRandRange(0.92f, 1.02f), 0.85f);
		return;
	}
	if (Slot == EKWSkillSlot::Recall)
	{
		PlayWorldSfx(TEXT("recall_cast"), Location, 1.f, 0.85f);
		return;
	}
	if (Slot == EKWSkillSlot::LimitBurst)
	{
		DuckMusic(0.55f, 0.7f, 1.0f);
		PlayWorldSfx(TEXT("large_explosion"), Location, 0.95f, 1.0f);
		ScheduleDelayedSfx(TEXT("energy_beam"), Location, 0.06f, 1.02f, 0.82f);
		if (bAllowVoice && IsNearCamera(Location, 2400.f))
		{
			PlayHeroVoice(ClassId, TEXT("ult"), true, false);
		}
		return;
	}

	const FKWSkillDef Def = UKWHeroData::GetClassSkill(ClassId, Slot);
	const FString Arch = Def.AudioArchetype.ToString().ToLower();
	const FString Elem = Def.Element.ToString().ToLower();
	const FString HeroId = ClassId.ToString().ToLower();
	const FString SkillText = (Def.Id.ToString() + TEXT(" ") + Def.DisplayName.ToString()).ToLower();
	const bool bUlt = (Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F);
	const float Scale = bUlt ? 1.08f : 0.90f;

	if (bUlt)
	{
		DuckMusic(0.58f, 0.65f, 0.95f);
	}
	if (Def.MagnetSeconds > 0.f)
	{
		StartUltTheme(Def.AwakeningDuration);
	}

	// Exact port of Three.js soundEngine.js resolveSkillSampleLayers()
	if (Arch == TEXT("fist_flurry"))
	{
		PlayWorldSfx(TEXT("punch_sound"), Location, FMath::FRandRange(0.96f, 1.06f), 0.92f * Scale);
		ScheduleDelayedSfx(TEXT("punch_2"), Location, 0.085f, FMath::FRandRange(0.98f, 1.08f), 0.88f * Scale);
		if (bUlt)
		{
			ScheduleDelayedSfx(TEXT("thud_impact"), Location, 0.17f, 0.92f, 0.95f * Scale);
			ScheduleDelayedSfx(TEXT("large_explosion"), Location, 0.22f, 1.04f, 0.75f * Scale);
		}
	}
	else if (Arch == TEXT("blade_slash"))
	{
		if (HeroId == TEXT("kage") || Elem == TEXT("shadow") || SkillText.Contains(TEXT("assassin")) || SkillText.Contains(TEXT("phantom")))
		{
			PlayWorldSfx(TEXT("assassin_skill"), Location, FMath::FRandRange(0.96f, 1.06f), 0.88f * Scale);
			ScheduleDelayedSfx(TEXT("knife_blade_hit"), Location, 0.055f, FMath::FRandRange(0.95f, 1.08f), 0.85f * Scale);
		}
		else
		{
			PlayWorldSfx(TEXT("slash_hit"), Location, FMath::FRandRange(0.96f, 1.06f), 0.92f * Scale);
			ScheduleDelayedSfx(TEXT("sword_hit"), Location, 0.075f, FMath::FRandRange(0.95f, 1.05f), 0.86f * Scale);
			if (bUlt)
			{
				ScheduleDelayedSfx(TEXT("sword_clash"), Location, 0.15f, 0.96f, 0.94f * Scale);
			}
		}
	}
	else if (Arch == TEXT("ice_shatter"))
	{
		if (SkillText.Contains(TEXT("crash")) || SkillText.Contains(TEXT("wheel")) || SkillText.Contains(TEXT("shatter")))
		{
			PlayWorldSfx(TEXT("ice_cracking"), Location, FMath::FRandRange(0.96f, 1.06f), 0.88f * Scale);
			ScheduleDelayedSfx(TEXT("shattering_ice"), Location, 0.06f, FMath::FRandRange(0.95f, 1.05f), 0.94f * Scale);
		}
		else if (SkillText.Contains(TEXT("beam")) || SkillText.Contains(TEXT("lance")))
		{
			PlayWorldSfx(TEXT("ice_beam"), Location, FMath::FRandRange(0.96f, 1.06f), 0.92f * Scale);
			ScheduleDelayedSfx(TEXT("ice_cracking"), Location, 0.10f, 1.04f, 0.74f * Scale);
		}
		else
		{
			PlayWorldSfx(TEXT("ice_freezing"), Location, FMath::FRandRange(0.95f, 1.05f), 0.90f * Scale);
			ScheduleDelayedSfx(TEXT("shattering_ice"), Location, 0.12f, 1.02f, 0.82f * Scale);
		}
		if (bUlt)
		{
			ScheduleDelayedSfx(TEXT("large_explosion"), Location, 0.18f, 1.08f, 0.68f * Scale);
		}
	}
	else if (Arch == TEXT("meteor_crash"))
	{
		if (Elem == TEXT("ice") || HeroId == TEXT("freya"))
		{
			PlayWorldSfx(TEXT("ice_freezing"), Location, 0.94f, 0.82f * Scale);
			ScheduleDelayedSfx(TEXT("shattering_ice"), Location, 0.12f, 0.95f, 0.94f * Scale);
			ScheduleDelayedSfx(TEXT("large_explosion"), Location, 0.16f, 0.94f, 0.85f * Scale);
		}
		else if (bUlt)
		{
			ScheduleDelayedSfx(TEXT("large_explosion"), Location, 0.10f, FMath::FRandRange(0.92f, 1.02f), 0.98f * Scale);
			ScheduleDelayedSfx(TEXT("thud_impact"), Location, 0.08f, 0.88f, 0.88f * Scale);
		}
		else
		{
			ScheduleDelayedSfx(TEXT("explosion_1"), Location, 0.08f, FMath::FRandRange(0.96f, 1.06f), 0.92f * Scale);
			ScheduleDelayedSfx(TEXT("thud_impact"), Location, 0.06f, 0.96f, 0.78f * Scale);
		}
	}
	else if (Arch == TEXT("flame_wave"))
	{
		PlayWorldSfx(TEXT("explosion_1"), Location, FMath::FRandRange(0.96f, 1.08f), 0.92f * Scale);
		if (bUlt)
		{
			ScheduleDelayedSfx(TEXT("large_explosion"), Location, 0.14f, 0.95f, 0.95f * Scale);
		}
	}
	else if (Arch == TEXT("orbital_beam"))
	{
		if (Elem == TEXT("ice") || HeroId == TEXT("freya"))
		{
			PlayWorldSfx(TEXT("ice_beam"), Location, 0.95f, 0.94f * Scale);
			ScheduleDelayedSfx(TEXT("energy_beam"), Location, 0.05f, 1.08f, 0.74f * Scale);
		}
		else if (HeroId == TEXT("volt"))
		{
			PlayWorldSfx(TEXT("robot_sound"), Location, 1.06f, 0.74f * Scale);
			ScheduleDelayedSfx(TEXT("energy_beam"), Location, 0.04f, FMath::FRandRange(0.95f, 1.05f), 0.95f * Scale);
		}
		else
		{
			PlayWorldSfx(TEXT("energy_beam"), Location, FMath::FRandRange(0.95f, 1.05f), 0.96f * Scale);
		}
		if (bUlt)
		{
			ScheduleDelayedSfx(TEXT("large_explosion"), Location, 0.24f, 0.96f, 0.82f * Scale);
		}
	}
	else if (Arch == TEXT("projectile_barrage"))
	{
		if (SkillText.Contains(TEXT("rapid")) || SkillText.Contains(TEXT("rain")) || SkillText.Contains(TEXT("brandish")) || (HeroId == TEXT("nova") && bUlt))
		{
			PlayWorldSfx(TEXT("machine_gun"), Location, FMath::FRandRange(0.96f, 1.06f), 0.90f * Scale);
		}
		else if (HeroId == TEXT("nova") || HeroId == TEXT("volt") || Elem == TEXT("lightning"))
		{
			PlayWorldSfx(TEXT("laser_gun"), Location, FMath::FRandRange(0.94f, 1.08f), 0.92f * Scale);
			if (HeroId == TEXT("volt"))
			{
				ScheduleDelayedSfx(TEXT("robot_sound"), Location, 0.04f, 1.12f, 0.58f * Scale);
			}
		}
		else if (Elem == TEXT("ice") || HeroId == TEXT("freya"))
		{
			PlayWorldSfx(TEXT("ice_beam"), Location, FMath::FRandRange(0.96f, 1.08f), 0.94f * Scale);
		}
		else if (Elem == TEXT("shadow") || HeroId == TEXT("kage"))
		{
			PlayWorldSfx(TEXT("knife_blade_hit"), Location, FMath::FRandRange(0.98f, 1.10f), 0.90f * Scale);
			ScheduleDelayedSfx(TEXT("assassin_skill"), Location, 0.04f, 1.08f, 0.68f * Scale);
		}
		else if (Elem == TEXT("fire") || HeroId == TEXT("ignis"))
		{
			PlayWorldSfx(TEXT("explosion_1"), Location, FMath::FRandRange(1.02f, 1.12f), 0.86f * Scale);
		}
		else if (Elem == TEXT("arcane") || Elem == TEXT("holy"))
		{
			PlayWorldSfx(TEXT("magi_sound"), Location, FMath::FRandRange(0.96f, 1.06f), 0.90f * Scale);
			ScheduleDelayedSfx(TEXT("energy_beam"), Location, 0.05f, 1.14f, 0.62f * Scale);
		}
		else
		{
			PlayWorldSfx(TEXT("laser_gun"), Location, FMath::FRandRange(0.95f, 1.06f), 0.88f * Scale);
		}
	}
	else if (Arch == TEXT("dark_chain"))
	{
		PlayWorldSfx(TEXT("assassin_skill"), Location, FMath::FRandRange(0.92f, 1.02f), 0.92f * Scale);
		ScheduleDelayedSfx(TEXT("metal_hit"), Location, 0.06f, 1.12f, 0.72f * Scale);
		if (bUlt)
		{
			ScheduleDelayedSfx(TEXT("knife_blade_hit"), Location, 0.14f, 0.92f, 0.85f * Scale);
		}
	}
	else if (Arch == TEXT("guardian_shield"))
	{
		if (HeroId == TEXT("aegis") || HeroId == TEXT("titan") || Elem == TEXT("kinetic"))
		{
			PlayWorldSfx(TEXT("metal_hit"), Location, FMath::FRandRange(0.92f, 1.02f), 0.90f * Scale);
			ScheduleDelayedSfx(TEXT("thud_impact"), Location, 0.03f, 0.94f, 0.85f * Scale);
			if (bUlt)
			{
				ScheduleDelayedSfx(TEXT("sword_clash"), Location, 0.10f, 0.90f, 0.82f * Scale);
			}
		}
		else
		{
			PlayWorldSfx(TEXT("magi_sound"), Location, FMath::FRandRange(0.94f, 1.04f), 0.88f * Scale);
			ScheduleDelayedSfx(TEXT("metal_hit"), Location, 0.04f, 1.08f, 0.62f * Scale);
		}
	}
	else if (Arch == TEXT("recovery_field"))
	{
		PlayWorldSfx(TEXT("magi_sound"), Location, FMath::FRandRange(0.96f, 1.05f), 0.92f * Scale);
	}
	else if (Arch == TEXT("time_warp"))
	{
		PlayWorldSfx(TEXT("robot_sound"), Location, 0.92f, 0.82f * Scale);
		ScheduleDelayedSfx(TEXT("magi_sound"), Location, 0.08f, 0.94f, 0.86f * Scale);
		if (bUlt)
		{
			ScheduleDelayedSfx(TEXT("energy_beam"), Location, 0.16f, 0.90f, 0.78f * Scale);
		}
	}
	else if (Arch == TEXT("lightning_emp"))
	{
		if (HeroId == TEXT("volt") || SkillText.Contains(TEXT("emp")) || SkillText.Contains(TEXT("cyber")))
		{
			PlayWorldSfx(TEXT("robot_sound"), Location, FMath::FRandRange(0.96f, 1.06f), 0.84f * Scale);
		}
		ScheduleDelayedSfx(TEXT("energy_beam"), Location, 0.02f, 1.12f, 0.86f * Scale);
		ScheduleDelayedSfx(bUlt ? TEXT("large_explosion") : TEXT("explosion_1"), Location, 0.08f, 1.06f, 0.82f * Scale);
	}
	else if (Arch == TEXT("cyclone_vortex"))
	{
		if (Elem == TEXT("ice") || HeroId == TEXT("freya"))
		{
			PlayWorldSfx(TEXT("ice_cracking"), Location, 1.02f, 0.85f * Scale);
			ScheduleDelayedSfx(TEXT("shattering_ice"), Location, 0.12f, 1.04f, 0.78f * Scale);
		}
		else if (HeroId == TEXT("ryuji") || HeroId == TEXT("brutus"))
		{
			PlayWorldSfx(TEXT("slash_hit"), Location, HeroId == TEXT("brutus") ? 0.82f : 1.02f, 0.92f * Scale);
			ScheduleDelayedSfx(TEXT("sword_clash"), Location, 0.09f, HeroId == TEXT("brutus") ? 0.85f : 1.06f, 0.86f * Scale);
		}
		else if (HeroId == TEXT("kage") || Elem == TEXT("shadow"))
		{
			PlayWorldSfx(TEXT("assassin_skill"), Location, 1.0f, 0.88f * Scale);
		}
		else if (Elem == TEXT("fire") || HeroId == TEXT("ignis"))
		{
			PlayWorldSfx(TEXT("explosion_1"), Location, 1.05f, 0.82f * Scale);
		}
		else
		{
			PlayWorldSfx(TEXT("magi_sound"), Location, 1.08f, 0.68f * Scale);
			ScheduleDelayedSfx(TEXT("thud_impact"), Location, 0.04f, 1.05f, 0.78f * Scale);
		}
	}
	else
	{
		PlayWorldSfx(bUlt ? TEXT("large_explosion") : TEXT("explosion_1"), Location, 1.0f, 0.88f * Scale);
	}

	// Trigger hero Tagalog voice line for Ultimates (R/F) and throttled punchy battle calls for Q/W/E/D!
	if (bAllowVoice && IsNearCamera(Location, 2400.f))
	{
		if (bUlt)
		{
			PlayHeroVoice(ClassId, TEXT("ult"), false, false);
		}
		else if (Slot == EKWSkillSlot::Q || Slot == EKWSkillSlot::W || Slot == EKWSkillSlot::E || Slot == EKWSkillSlot::D)
		{
			PlayHeroVoice(ClassId, TEXT("skill"), false, false);
		}
	}
}

// =====================================================================================================================
// Tagalog / Taglish Kachi Character Voices
// =====================================================================================================================

void UKWAudioSubsystem::PlayHeroVoice(FName ClassId, FName EventTag, bool bInterrupt, bool bBypassCooldown)
{
	const float Gain = GetVoiceGain();
	if (Gain <= 0.001f)
	{
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}

	const FString Cls = ClassId.ToString().ToLower();
	const FString Ev = EventTag.ToString().ToLower();
	const FName VoiceKey(*FString::Printf(TEXT("%s_%s"), *Cls, *Ev));
	USoundWave* Wave = VoiceMap.FindRef(VoiceKey);
	if (!Wave)
	{
		return;
	}

	const double Now = W->GetRealTimeSeconds();
	const bool bIsSelect = (Ev == TEXT("select"));
	const bool bIsChatter = (Ev == TEXT("move") || Ev == TEXT("attack") || Ev == TEXT("skill"));
	const bool bIsHighPriority = bIsSelect || (Ev == TEXT("ult") || Ev == TEXT("kill") || Ev == TEXT("death") || Ev == TEXT("respawn"));

	if (!bBypassCooldown && !bIsSelect)
	{
		const float PerEventCd = bIsChatter ? 6.5f : 3.0f;
		if (const double* Last = VoiceCooldowns.Find(VoiceKey))
		{
			if (Now - *Last < PerEventCd)
			{
				return;
			}
			// Natural MOBA cadence: after first time, chatter lines speak ~60% of eligible orders
			if (bIsChatter && FMath::FRand() > 0.60f)
			{
				return;
			}
		}
		if (bIsChatter && (Now - LastGlobalChatterTime) < 4.2)
		{
			return;
		}
	}

	const bool bCurrentlySpeaking = (ActiveVoiceComp && ActiveVoiceComp->IsPlaying()) || (Now < LastVoiceEndEstimate);
	if (bCurrentlySpeaking)
	{
		const bool bCanInterrupt = bInterrupt || bIsSelect || (bIsHighPriority && !bActiveVoiceIsHighPriority);
		if (!bCanInterrupt)
		{
			return;
		}
		if (ActiveVoiceComp)
		{
			ActiveVoiceComp->Stop();
			ActiveVoiceComp = nullptr;
		}
	}

	VoiceCooldowns.Add(VoiceKey, Now);
	if (bIsChatter)
	{
		LastGlobalChatterTime = Now;
	}
	bActiveVoiceIsHighPriority = bIsHighPriority;

	const float Dur = FMath::Max(1.0f, Wave->Duration);
	LastVoiceEndEstimate = Now + Dur + 0.12;

	ActiveVoiceComp = UGameplayStatics::SpawnSound2D(W, Wave, Gain, 1.f, 0.f, nullptr, false, true);
	if (ActiveVoiceComp)
	{
		ActiveVoiceComp->bIsUISound = bIsSelect;
	}
	DuckMusic(bIsHighPriority ? 0.50f : 0.68f, FMath::Min(Dur, 2.8f), 0.75f);
	UE_LOG(LogKachiWars, Log, TEXT("KWAudio: VO %s (comp=%s)"), *VoiceKey.ToString(), ActiveVoiceComp ? TEXT("playing") : TEXT("nosound"));
}

// =====================================================================================================================
// Announcer FIFO Queue
// =====================================================================================================================

void UKWAudioSubsystem::EnqueueAnnouncer(FName ClipId, FName StingerId, int32 Priority)
{
	if (CachedSettings.bMuteAll || GetAnnouncerGain() <= 0.001f)
	{
		return;
	}

	// Play immediate orchestral stinger (warhorn, boss roar, victory/defeat fanfare)
	if (!StingerId.IsNone())
	{
		PlayUiSfx(StingerId, 1.f, 0.95f);
	}

	if (ClipId.IsNone() || !AnnouncerMap.Contains(ClipId))
	{
		return;
	}

	// Deduplicate identical clip already queued
	for (const FQueuedAnnouncer& Q : AnnouncerQueue)
	{
		if (Q.ClipId == ClipId)
		{
			return;
		}
	}

	if (AnnouncerQueue.Num() >= 4)
	{
		// Drop lowest-priority pending item if new callout has higher priority
		int32 LowestIdx = INDEX_NONE;
		int32 LowestPrio = Priority;
		for (int32 i = 0; i < AnnouncerQueue.Num(); ++i)
		{
			if (AnnouncerQueue[i].Priority < LowestPrio)
			{
				LowestPrio = AnnouncerQueue[i].Priority;
				LowestIdx = i;
			}
		}
		if (LowestIdx == INDEX_NONE)
		{
			return;
		}
		AnnouncerQueue.RemoveAt(LowestIdx);
	}

	FQueuedAnnouncer Item;
	Item.ClipId = ClipId;
	Item.StingerId = NAME_None;
	Item.Priority = Priority;
	// Insert highest-priority callouts first (FIFO within equal priority) so voice order matches AKWHUD::BannerQueue 1:1
	int32 InsertIdx = AnnouncerQueue.Num();
	for (int32 i = 0; i < AnnouncerQueue.Num(); ++i)
	{
		if (AnnouncerQueue[i].Priority < Priority)
		{
			InsertIdx = i;
			break;
		}
	}
	AnnouncerQueue.Insert(Item, InsertIdx);
	UpdateAnnouncerQueue();
}

void UKWAudioSubsystem::UpdateAnnouncerQueue()
{
	if (AnnouncerQueue.Num() == 0)
	{
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const double Now = W->GetRealTimeSeconds();
	if ((ActiveAnnouncerComp && ActiveAnnouncerComp->IsPlaying()) || Now < AnnouncerBusyUntil)
	{
		return;
	}

	const FQueuedAnnouncer Next = AnnouncerQueue[0];
	AnnouncerQueue.RemoveAt(0);

	USoundWave* Wave = AnnouncerMap.FindRef(Next.ClipId);
	if (!Wave)
	{
		return;
	}
	const float Gain = GetAnnouncerGain();
	if (Gain <= 0.001f)
	{
		return;
	}

	const float Dur = FMath::Max(1.0f, Wave->Duration);
	AnnouncerBusyUntil = Now + Dur + 0.18;
	ActiveAnnouncerComp = UGameplayStatics::SpawnSound2D(W, Wave, Gain, 1.f, 0.f, nullptr, false, true);
	if (ActiveAnnouncerComp)
	{
		ActiveAnnouncerComp->bIsUISound = true;
	}
	DuckMusic(0.42f, FMath::Min(Dur, 3.0f), 0.85f);
	UE_LOG(LogKachiWars, Log, TEXT("KWAudio: Announcer %s (comp=%s)"), *Next.ClipId.ToString(), ActiveAnnouncerComp ? TEXT("playing") : TEXT("nosound"));
}

// =====================================================================================================================
// Gameplay Event Bus Listeners
// =====================================================================================================================

void UKWAudioSubsystem::HandleDamage(const FKWDamageEvent& Event)
{
	if (Event.Type == EKWDamageType::Heal || Event.bDamageOverTime)
	{
		return;
	}
	if (Event.bParried)
	{
		PlayWorldSfx(TEXT("sword_clash"), Event.Location, FMath::FRandRange(0.95f, 1.05f), 0.96f);
		return;
	}
	if (Event.bGuarded)
	{
		PlayWorldSfx(TEXT("metal_hit"), Event.Location, FMath::FRandRange(0.90f, 1.04f), 0.82f);
		return;
	}
	if (Event.bDodged)
	{
		PlayWorldSfx(TEXT("dodge_whoosh"), Event.Location, FMath::FRandRange(0.95f, 1.10f), 0.78f);
		return;
	}
	if (Event.bWallSlam)
	{
		PlayWorldSfx(TEXT("thud_impact"), Event.Location, 0.92f, 0.98f);
		ScheduleDelayedSfx(TEXT("metal_hit"), Event.Location, 0.03f, 0.88f, 0.65f);
	}

	if (Event.Slot == EKWSkillSlot::Basic)
	{
		if (const AKWHeroCharacter* InstHero = Cast<AKWHeroCharacter>(Event.Instigator.Get()))
		{
			PlayHeroBasicAttack(InstHero->GetClassDef().Id, Event.Location, Event.bCrit);
		}
		else if (const AKWUnitBase* InstUnit = Event.Instigator.Get())
		{
			const bool bIsBoss = (InstUnit->GetKind() == EKWUnitKind::Neutral && Cast<AKWWorldBoss>(InstUnit) != nullptr);
			if (bIsBoss)
			{
				PlayWorldSfx(TEXT("thud_impact"), Event.Location, FMath::FRandRange(0.84f, 0.94f), 0.92f);
			}
			else if (InstUnit->GetKind() == EKWUnitKind::Structure)
			{
				PlayWorldSfx(TEXT("laser_gun"), Event.Location, FMath::FRandRange(0.88f, 0.98f), 0.72f);
			}
			else
			{
				PlayWorldSfx(TEXT("attack_1"), Event.Location, FMath::FRandRange(0.92f, 1.08f), 0.42f);
			}
		}
	}
	else if (Event.bCrit)
	{
		PlayWorldSfx(TEXT("crit_flash"), Event.Location, FMath::FRandRange(0.96f, 1.06f), 0.72f);
	}
}

void UKWAudioSubsystem::HandleHeroKilled(const FKWKillEvent& Event)
{
	if (Event.Victim)
	{
		PlayWorldSfx(TEXT("hero_death"), Event.Victim->GetActorLocation(), 1.f, 0.88f);
	}
	if (const AKWHeroCharacter* KillerHero = Cast<AKWHeroCharacter>(Event.Killer.Get()))
	{
		if (IsLocalOrFocusedHero(KillerHero))
		{
			const FName Cls = KillerHero->GetClassDef().Id;
			if (UWorld* W = GetWorld())
			{
				TWeakObjectPtr<UKWAudioSubsystem> WeakThis(this);
				FTimerHandle Tmp;
				W->GetTimerManager().SetTimer(Tmp, FTimerDelegate::CreateLambda([WeakThis, Cls]()
				{
					if (UKWAudioSubsystem* Self = WeakThis.Get())
					{
						Self->PlayHeroVoice(Cls, TEXT("kill"), false, false);
					}
				}), 0.45f, false);
			}
		}
	}
}

void UKWAudioSubsystem::HandleUnitKilled(const FKWKillEvent& Event)
{
	if (!Event.Victim || Event.Victim->IsHero())
	{
		return;
	}
	if (const AKWHeroCharacter* KillerHero = Cast<AKWHeroCharacter>(Event.Killer.Get()))
	{
		if (IsLocalOrFocusedHero(KillerHero) && Event.KillerGold > 0)
		{
			PlayUiSfx(TEXT("gold_coin"), FMath::FRandRange(0.95f, 1.08f), 0.62f);
		}
	}
}

void UKWAudioSubsystem::HandleAnnouncement(const FKWAnnouncement& Announcement)
{
	const FString Id = Announcement.Id.ToString().ToLower();
	FName Clip = NAME_None;
	FName Stinger = NAME_None;
	int32 Prio = Announcement.Priority;

	if (Id == TEXT("first_blood")) { Clip = TEXT("first_blood"); Prio = 10; }
	else if (Id == TEXT("multi_2")) { Clip = TEXT("double_kill"); Prio = 9; }
	else if (Id == TEXT("multi_3")) { Clip = TEXT("triple_kill"); Prio = 9; }
	else if (Id == TEXT("multi_4")) { Clip = TEXT("quadra_kill"); Prio = 9; }
	else if (Id == TEXT("multi_5")) { Clip = TEXT("ultra_kill"); Prio = 10; }
	else if (Id == TEXT("multi_6")) { Clip = TEXT("rampage"); Prio = 10; }
	else if (Id == TEXT("streak_3")) { Clip = TEXT("killing_spree"); Prio = 7; }
	else if (Id == TEXT("streak_4")) { Clip = TEXT("dominating"); Prio = 7; }
	else if (Id == TEXT("streak_5")) { Clip = TEXT("mega_kill"); Prio = 7; }
	else if (Id == TEXT("streak_6")) { Clip = TEXT("unstoppable"); Prio = 7; }
	else if (Id == TEXT("streak_7")) { Clip = TEXT("wicked_sick"); Prio = 7; }
	else if (Id == TEXT("streak_8")) { Clip = TEXT("monster_kill"); Prio = 7; }
	else if (Id == TEXT("streak_9")) { Clip = TEXT("blood_lust"); Prio = 7; }
	else if (Id == TEXT("streak_10")) { Clip = TEXT("godlike"); Prio = 7; }
	else if (Id == TEXT("streak_11") || Id == TEXT("streak_12")) { Clip = TEXT("beyond_godlike"); Prio = 7; }
	else if (Id == TEXT("shutdown")) { Clip = TEXT("shutdown"); Prio = 8; }
	else if (Id == TEXT("ownage")) { Clip = TEXT("ownage"); Prio = 8; }
	else if (Id == TEXT("match_start")) { Clip = TEXT("match_start"); Stinger = TEXT("match_start_horn"); Prio = 10; }
	else if (Id == TEXT("boss_spawn")) { Clip = TEXT("boss_spawn"); Stinger = TEXT("boss_roar"); Prio = 9; }
	else if (Id == TEXT("boss_slain")) { Clip = TEXT("boss_slain"); Prio = 9; }
	else if (Id == TEXT("runes")) { Clip = TEXT("runes"); Stinger = TEXT("rune_pickup"); Prio = 6; }
	else if (Id == TEXT("victory")) { Clip = TEXT("victory"); Stinger = TEXT("victory_fanfare"); Prio = 10; }
	else if (Id == TEXT("defeat")) { Clip = TEXT("defeat"); Stinger = TEXT("defeat_stinger"); Prio = 10; }
	else if (Id == TEXT("red_wins") || Id == TEXT("blue_wins"))
	{
		bool bVictory = true;
		if (const UWorld* W = GetWorld())
		{
			if (const AKWPlayerController* PC = Cast<AKWPlayerController>(W->GetFirstPlayerController()))
			{
				if (!PC->IsSpectator() && PC->GetHero())
				{
					const uint8 WinTeam = (Id == TEXT("red_wins")) ? KWTeam::Red : KWTeam::Blue;
					bVictory = (PC->GetHero()->GetTeam() == WinTeam);
				}
			}
		}
		Clip = bVictory ? TEXT("victory") : TEXT("defeat");
		Stinger = bVictory ? TEXT("victory_fanfare") : TEXT("defeat_stinger");
		Prio = 10;
	}

	if (!Clip.IsNone() || !Stinger.IsNone())
	{
		EnqueueAnnouncer(Clip, Stinger, Prio);
	}
}

void UKWAudioSubsystem::HandleHeroLevelUp(AKWHeroCharacter* Hero, int32 NewLevel)
{
	if (!Hero)
	{
		return;
	}
	if (IsLocalOrFocusedHero(Hero))
	{
		PlayUiSfx(TEXT("level_up"), 1.f, 0.92f);
	}
	else
	{
		PlayWorldSfx(TEXT("level_up"), Hero->GetActorLocation(), 1.f, 0.65f);
	}
}

void UKWAudioSubsystem::HandleHeroDied(AKWHeroCharacter* Hero, float RespawnSeconds)
{
	if (!Hero)
	{
		return;
	}
	if (IsLocalOrFocusedHero(Hero))
	{
		PlayHeroVoice(Hero->GetClassDef().Id, TEXT("death"), true, false);
	}
}

void UKWAudioSubsystem::HandleHeroRespawn(AKWHeroCharacter* Hero)
{
	if (!Hero)
	{
		return;
	}
	PlayWorldSfx(TEXT("respawn"), Hero->GetActorLocation(), 1.f, 0.85f);
	if (IsLocalOrFocusedHero(Hero))
	{
		PlayHeroVoice(Hero->GetClassDef().Id, TEXT("respawn"), false, false);
	}
}

void UKWAudioSubsystem::HandleMatchEnd(int32 WinningTeam, const FString& Reason)
{
	SetMusicTheme(EKWMusicTheme::None);
}
