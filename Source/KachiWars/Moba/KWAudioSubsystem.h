// Kachi Wars — complete audio subsystem (Three.js SFX & announcer port + cinematic looping BGM +
// 10 distinct female Filipina Kachi Tagalog/Taglish voice sets + live Options Sound mixing).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KWTypes.h"
#include "KWSettingsSubsystem.h"
#include "KWAudioSubsystem.generated.h"

class USoundWave;
class UAudioComponent;
class AKWHeroCharacter;
class AKWUnitBase;

UENUM(BlueprintType)
enum class EKWMusicTheme : uint8
{
	None,
	Menu,
	Day,
	Night,
	Intense,
	BattleRock
};

UCLASS()
class KACHIWARS_API UKWAudioSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UKWAudioSubsystem* Get(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Public Audio Triggers ----
	/** Play a UI / menu / lobby / shop 2D cue (uses UiVolume bus). */
	void PlayUiSfx(FName CueId, float Pitch = 1.f, float VolumeScale = 1.f);

	/** Play a world combat SFX with MOBA camera-focus 2D distance rolloff and per-cue cooldowns. */
	void PlayWorldSfx(FName CueId, const FVector& Location, float Pitch = 1.f, float VolumeScale = 1.f, bool bAlwaysAudible = false);

	/** Exact port of Three.js soundEngine.js playHeroHit() for all 10 hero weapon profiles. */
	void PlayHeroBasicAttack(FName ClassId, const FVector& Location, bool bCrit = false);

	/** Exact port of Three.js soundEngine.js resolveSkillSampleLayers() for all 13 archetypes + Tagalog skill/ult voice. */
	void PlaySkillAudio(FName ClassId, EKWSkillSlot Slot, const FVector& Location, bool bAllowVoice = true);

	/** Play a Tagalog/Taglish Kachi character voice line: select, move, attack, skill, ult, kill, death, respawn. */
	void PlayHeroVoice(FName ClassId, FName EventTag, bool bInterrupt = false, bool bBypassCooldown = false);

	/** Enqueue a prioritized announcer callout (max 4 pending, sequential non-overlapping playback + optional stinger). */
	void EnqueueAnnouncer(FName ClipId, FName StingerId = NAME_None, int32 Priority = 6);

	/** Duck active music smoothly during announcer callouts, ultimates, and character voices. */
	void DuckMusic(float TargetGain, float HoldSec, float ReleaseSec);

	/** Force switch BGM theme (also driven automatically by match phase / day-night / world boss). */
	void SetMusicTheme(EKWMusicTheme NewTheme);

protected:
	void PreloadAllAudio();
	void BindDelegates();
	void TickAudio();
	void UpdateMusicState(float Dt);
	void UpdateAnnouncerQueue();
	void HandleSettingsChanged(const FKWUserSettingsData& NewSettings);

	// ---- UKWEventsSubsystem listeners ----
	UFUNCTION() void HandleDamage(const FKWDamageEvent& Event);
	UFUNCTION() void HandleHeroKilled(const FKWKillEvent& Event);
	UFUNCTION() void HandleUnitKilled(const FKWKillEvent& Event);
	UFUNCTION() void HandleAnnouncement(const FKWAnnouncement& Announcement);
	UFUNCTION() void HandleHeroLevelUp(AKWHeroCharacter* Hero, int32 NewLevel);
	UFUNCTION() void HandleHeroDied(AKWHeroCharacter* Hero, float RespawnSeconds);
	UFUNCTION() void HandleHeroRespawn(AKWHeroCharacter* Hero);
	UFUNCTION() void HandleMatchEnd(int32 WinningTeam, const FString& Reason);

	// ---- Internal Helpers ----
	static float VolCurve(int32 Pct);
	float GetSfxGain() const;
	float GetMusicGain() const;
	float GetUiGain() const;
	float GetAnnouncerGain() const;
	float GetVoiceGain() const;

	float ComputeSpatialScale(const FVector& Location, bool bAlwaysAudible) const;
	bool CanPlayCue(FName CueKey, float CooldownSec);
	void ScheduleDelayedSfx(FName CueId, FVector Location, float DelaySec, float Pitch, float VolumeScale);
	bool IsLocalOrFocusedHero(const AKWHeroCharacter* Hero) const;
	bool IsNearCamera(const FVector& Location, float MaxDistCm) const;
	USoundWave* FindSfx(FName CueId) const;

	struct FQueuedAnnouncer
	{
		FName ClipId;
		FName StingerId;
		int32 Priority = 6;
	};

	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> SfxMap;
	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> AnnouncerMap;
	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> VoiceMap;
	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> BgmMap;

	UPROPERTY() TObjectPtr<UAudioComponent> ActiveBgmComp;
	UPROPERTY() TObjectPtr<UAudioComponent> FadingBgmComp;
	UPROPERTY() TObjectPtr<UAudioComponent> ActiveAnnouncerComp;
	UPROPERTY() TObjectPtr<UAudioComponent> ActiveVoiceComp;

	EKWMusicTheme CurrentTheme = EKWMusicTheme::None;
	/** Titan's ultimate anthem: plays over the match music, which stays running almost silent underneath. */
	void StartUltTheme(float Seconds);
	void UpdateUltTheme(float Dt, double Now);
	UPROPERTY() TObjectPtr<UAudioComponent> UltThemeComp;
	double UltThemeUntil = 0.0;
	float UltThemeFade = 0.f;
	float ActiveBgmFade = 0.f;
	float FadingBgmFade = 0.f;
	float CurrentDuckGain = 1.f;
	float DuckTargetGain = 1.f;
	double DuckHoldUntil = 0.0;
	float DuckReleaseRate = 1.2f;

	FKWUserSettingsData CachedSettings;
	FDelegateHandle SettingsHandle;
	FTimerHandle AudioTickTimer;

	TMap<FName, double> CueCooldowns;
	TMap<FName, double> VoiceCooldowns;
	double LastGlobalChatterTime = -100.0;
	double LastVoiceEndEstimate = 0.0;
	bool bActiveVoiceIsHighPriority = false;
	int32 PunchAlternateIdx = 0;

	TArray<FQueuedAnnouncer> AnnouncerQueue;
	double AnnouncerBusyUntil = 0.0;
};
