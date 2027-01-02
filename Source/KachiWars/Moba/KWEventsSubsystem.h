// Kachi Wars — gameplay event bus + live unit registry (one per game world).
// UI binds to the delegates below; gameplay code broadcasts. Spatial queries iterate the registry (no physics overlaps).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KWTypes.h"
#include "KWEventsSubsystem.generated.h"

class AKWUnitBase;
class AKWHeroCharacter;
class UNiagaraSystem;
class UNiagaraComponent;
class UAnimMontage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnDamage, const FKWDamageEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnKill, const FKWKillEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnAnnouncement, const FKWAnnouncement&, Announcement);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKWOnHeroLevelUp, AKWHeroCharacter*, Hero, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnHeroRespawn, AKWHeroCharacter*, Hero);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKWOnHeroDied, AKWHeroCharacter*, Hero, float, RespawnSeconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKWOnScoreChanged, int32, RedScore, int32, BlueScore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKWOnMatchEnd, int32, WinningTeam, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKWOnSkillCast, AKWHeroCharacter*, Hero, EKWSkillSlot, Slot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnToast, const FText&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnMatchChat, const FKWMatchChatMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FKWOnUniteScore, uint8, Team, int32, Points, bool, bDoubled, const FString&, ScorerName, FVector, GoalLoc);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FKWOnGoalBroken, uint8, GoalTeam, int32, Tier, FName, Lane, FVector, GoalLoc);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKWOnFinalStretch);

UCLASS()
class KACHIWARS_API UKWEventsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UKWEventsSubsystem* Get(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	/** Starts the background preload of the match's effects and animations (see PreloadMatchAssets). */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	/** 0..1 share of the match preload that has arrived (1 when there is nothing left to load). */
	float GetPreloadProgress() const { return PreloadTotal > 0 ? 1.f - float(PreloadPending) / float(PreloadTotal) : 1.f; }

	// ---------------- events (UI binds here) ----------------
	/** Every damage / heal / dodge / parry result. Use Event.Location + Event.PopupColor for floating numbers. */
	UPROPERTY(BlueprintAssignable) FKWOnDamage OnDamage;
	/** Any unit death (minions, heroes, pillars). */
	UPROPERTY(BlueprintAssignable) FKWOnKill OnUnitKilled;
	/** Hero deaths only (kill feed). */
	UPROPERTY(BlueprintAssignable) FKWOnKill OnHeroKilled;
	/** First blood, streaks, multi-kills, shutdowns, match start/end banners. */
	UPROPERTY(BlueprintAssignable) FKWOnAnnouncement OnAnnouncement;
	UPROPERTY(BlueprintAssignable) FKWOnHeroLevelUp OnHeroLevelUp;
	UPROPERTY(BlueprintAssignable) FKWOnHeroDied OnHeroDied;
	UPROPERTY(BlueprintAssignable) FKWOnHeroRespawn OnHeroRespawn;
	UPROPERTY(BlueprintAssignable) FKWOnScoreChanged OnScoreChanged;
	UPROPERTY(BlueprintAssignable) FKWOnMatchEnd OnMatchEnd;
	UPROPERTY(BlueprintAssignable) FKWOnSkillCast OnSkillCast;
	UPROPERTY(BlueprintAssignable) FKWOnToast OnToast;
	UPROPERTY(BlueprintAssignable) FKWOnMatchChat OnMatchChat;
	/** Unite mode: hero dunked Aeos energy into a Goal Zone. */
	UPROPERTY(BlueprintAssignable) FKWOnUniteScore OnUniteScore;
	/** Unite mode: a Goal Zone reached 0 remaining points and broke. */
	UPROPERTY(BlueprintAssignable) FKWOnGoalBroken OnGoalBroken;
	/** Unite mode: Final Stretch (last 2 minutes, 2x scoring) started. */
	UPROPERTY(BlueprintAssignable) FKWOnFinalStretch OnFinalStretch;

	void Toast(const FText& Message) { OnToast.Broadcast(Message); }
	/** Broadcast damage/heal popup locally and relay to LAN clients when running on a listen/dedicated server. */
	void BroadcastDamage(const FKWDamageEvent& Event);

	// ---------------- unit registry ----------------
	void RegisterUnit(AKWUnitBase* Unit);
	void UnregisterUnit(AKWUnitBase* Unit);
	/** All registered units (alive or dead, pooled minions only while active). Do not modify. */
	const TArray<TObjectPtr<AKWUnitBase>>& GetUnits() const { return Units; }
	UFUNCTION(BlueprintCallable, Category = "KW") TArray<AKWUnitBase*> GetAllUnits() const;
	UFUNCTION(BlueprintCallable, Category = "KW") TArray<AKWHeroCharacter*> GetHeroes() const;

	/** Alive, targetable units hostile to Team within Radius (cm, 2D) of Center. Appends to Out (no allocation if reserved). */
	void QueryEnemies(uint8 Team, const FVector& Center, float Radius, TArray<AKWUnitBase*>& Out, bool bIncludeStructures = false) const;
	/** Alive allies of Team (including heroes) within Radius. */
	void QueryAllies(uint8 Team, const FVector& Center, float Radius, TArray<AKWUnitBase*>& Out) const;
	AKWUnitBase* FindNearestEnemy(uint8 Team, const FVector& Center, float Radius, EKWUnitKind KindFilter, bool bAnyKind = false) const;

	// ---------------- soft-loaded assets (cached, missing => warning once) ----------------
	UNiagaraSystem* GetVfx(FName Name);
	/** ClassId: the hero's own version in <Folder>/../Heroes/Montages/<id>/, made for its body, comes first (KWPortedBodies.h). */
	UAnimMontage* GetMontage(const FString& Folder, FName Name, FName ClassId = NAME_None);
	UObject* LoadSoft(const FString& ObjectPath, UClass* Class);

	/** Spawn a Contracts §5 Niagara system (pooled) at ground level. Sets User.Color / User.Scale / User.Radius (cm) / User.Target
	 *  and, when > 0, User.Duration (s; NS_Shield, NS_BossTelegraph_Circle, projectiles). Automatically multicasts to LAN clients on server. */
	UNiagaraComponent* SpawnVfx(FName Name, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator,
		const FLinearColor& Color = FLinearColor(0.f, 0.9f, 1.f), float Scale = 1.f, float RadiusCm = 0.f,
		const FVector* Target = nullptr, float Duration = 0.f);
	/** Set while a skill that has an Effekseer effect (KWSkillEffects) spawns its Niagara effects: they then play only on machines without Effekseer. */
	bool bCoveredBySkillEffect = false;
	/** Local-only Niagara spawn (used directly for client click feedback and NetMulticast receivers). */
	UNiagaraComponent* SpawnVfxLocal(FName Name, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator,
		const FLinearColor& Color = FLinearColor(0.f, 0.9f, 1.f), float Scale = 1.f, float RadiusCm = 0.f,
		const FVector* Target = nullptr, float Duration = 0.f);
	/** Attach (manual-release pool). Attaching to a capsule root places the system at the capsule bottom (feet). */
	UNiagaraComponent* SpawnVfxAttached(FName Name, USceneComponent* AttachTo, const FLinearColor& Color, float Scale = 1.f, float RadiusCm = 0.f, float Duration = 0.f);

private:
	UPROPERTY() TArray<TObjectPtr<AKWUnitBase>> Units;
	UPROPERTY() TMap<FName, TObjectPtr<UNiagaraSystem>> VfxCache;
	UPROPERTY() TMap<FString, TObjectPtr<UObject>> SoftCache;
	TSet<FString> MissingAssets;
	/** Effects and montages loaded in the background at match start, so the first cast of a skill doesn't stall the game
	 *  for 30-250 ms while its Niagara system loads (measured with the "KW: slow load" log in LoadSoft). */
	void PreloadMatchAssets();
	UPROPERTY() TArray<TObjectPtr<UObject>> Preloaded;
	int32 PreloadPending = 0;
	int32 PreloadTotal = 0;
	double PreloadStart = 0.0;
	/** Shader warm-up: plays every preloaded effect once, small, in front of the camera (behind the loading screen), so the
	 *  GPU compiles its pipeline states (PSOs) before the match. Without it the first cast of each skill compiled them on the
	 *  spot: 25-68 "PSOPrecacheState: Missed" per match and 200-900 ms freezes at the first fights. Once per process (the
	 *  RHI keeps compiled PSOs). Counts as the last step of the preload progress. */
	void StartShaderWarmup();
	void WarmupNextBatch();
	void FinishShaderWarmup();
	TArray<TWeakObjectPtr<UNiagaraSystem>> WarmupQueue;
	UPROPERTY() TArray<TObjectPtr<UNiagaraComponent>> WarmupComps;
	FTimerHandle WarmupTimer;
	double WarmupStart = 0.0;
	static bool bShadersWarmed;
};
