// Kachi Wars — arena objectives director (spec §6 + §1 teleport pads), spawned by AKWGameMode at match start.
//  * Neutral camps tier 1 at KW.Camp.<Id> markers (NWScouts, SWSpiders, NEBandits, SESpiders): 3 creeps -> +1 every 60 s
//    (camp escalation) up to 5, global cap 32 creeps, respawn 30 s after a camp is cleared.
//  * World boss "Ironclad Warlord" at KW.Boss.SouthWarlord: spawns at 0:00, respawns 120 s after death.
//  * Power runes (Haste / Double Damage) at KW.Rune.North / KW.Rune.South every 120 s; heroes pick them up within 2.4 m.
//  * Teleport pads KW.Teleport.<Team>.Base <-> .Mid: own-team heroes stepping on a pad (2.04 m) jump to its pair, 45 s CD.
// One 0.2 s think loop drives every neutral, rune pick-up and pad trigger (no per-actor ticking AI).
// Logs: "KWCamp:", "KWBoss:", "KWRune:", "KWTeleport:" lines + "KWObjectives:" every 10 s.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWTypes.h"
#include "KWArenaDirector.generated.h"

class AKWNeutralUnit;
class AKWTeleportPad;
class AKWWorldBoss;
class AKWHeroCharacter;
class AKWUnitBase;
class AKWGoalZone;
class UStaticMeshComponent;
class UNiagaraComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
struct FKWArenaMarkers;

/** One neutral camp (spec §6 row). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWCampState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Id;
	UPROPERTY(BlueprintReadOnly) FText DisplayName;
	UPROPERTY(BlueprintReadOnly) int32 Tier = 1;
	UPROPERTY(BlueprintReadOnly) FVector Center = FVector::ZeroVector;
	/** Creeps the camp spawns now (grows with escalation). */
	UPROPERTY(BlueprintReadOnly) int32 Count = 3;
	UPROPERTY(BlueprintReadOnly) int32 MaxCount = 5;
	UPROPERTY(BlueprintReadOnly) float HP = 600.f;
	UPROPERTY(BlueprintReadOnly) float ATK = 36.f;
	UPROPERTY(BlueprintReadOnly) float Armor = 6.f;
	UPROPERTY(BlueprintReadOnly) float MoveSpeed = 3.8f;
	UPROPERTY(BlueprintReadOnly) float Range = 2.3f;
	UPROPERTY(BlueprintReadOnly) float Gold = 280.f;
	UPROPERTY(BlueprintReadOnly) float Xp = 160.f;
	UPROPERTY(BlueprintReadOnly) float RespawnSeconds = 30.f;
	UPROPERTY(BlueprintReadOnly) FLinearColor Tint = FLinearColor::Green;
	UPROPERTY(BlueprintReadOnly) float CreepHeight = 150.f;
	/** Seconds until the camp respawns (0 while it has live creeps). */
	UPROPERTY(BlueprintReadOnly) float RespawnIn = 0.f;
	UPROPERTY(BlueprintReadOnly) int32 TimesCleared = 0;

	TArray<TWeakObjectPtr<AKWNeutralUnit>> Units;
	/** Dead creeps of this camp kept hidden for reuse (same archetype visual) — avoids spawn hitches on camp respawn. */
	UPROPERTY() TArray<TObjectPtr<AKWNeutralUnit>> Pool;
	double RespawnAt = 0.0;
	FName CreepName;
	/** Jungle model (AKWNeutralUnit::MonsterKind): RamChomper, CpuSpider, SsdScorpion, GpuTitan. */
	FName MonsterKind;
	/** Pokémon UNITE Blu's 3D Monster camp configuration (used on L_Arena_Tropical). */
	UPROPERTY(BlueprintReadOnly) bool bBluMonster = false;
	UPROPERTY(BlueprintReadOnly) FString BluMeshAssetPath;
	UPROPERTY(BlueprintReadOnly) float BluMeshScale = 1.f;
	UPROPERTY(BlueprintReadOnly) int32 EnergyDropCount = 4;
	UPROPERTY(BlueprintReadOnly) EKWUniteObjKind UniteObjKind = EKWUniteObjKind::Wild;
	UPROPERTY(BlueprintReadOnly) FName CampLane = NAME_None;
};

/** Pick-up power rune at a shrine (spec §6): spinning crystal + NS_RuneHaste_Loop / NS_RuneDoubleDamage_Loop. */
UCLASS()
class KACHIWARS_API AKWPowerRune : public AActor
{
	GENERATED_BODY()

public:
	AKWPowerRune();
	void InitRune(FName InRuneId, FName InShrineId);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintCallable, Category = "KW|Rune") FName GetRuneId() const { return RuneId; }
	UFUNCTION(BlueprintCallable, Category = "KW|Rune") FName GetShrineId() const { return ShrineId; }
	UFUNCTION(BlueprintCallable, Category = "KW|Rune") FText GetRuneName() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Rune") FLinearColor GetRuneColor() const;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Halo;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UNiagaraComponent> Loop;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;
	UPROPERTY(ReplicatedUsing = OnRep_RuneInit) FName RuneId;
	UPROPERTY(Replicated) FName ShrineId;
	UFUNCTION() void OnRep_RuneInit();
	void ApplyRuneVisual();
	bool bSculpted = false;		// Halo = the carved stone, Crystal = what hovers over it
	bool bRuneVisualApplied = false;
	float Phase = 0.f;
};

UCLASS()
class KACHIWARS_API AKWArenaDirector : public AActor
{
	GENERATED_BODY()

public:
	AKWArenaDirector();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Resolve & spawn replicated 3D holographic teleport pads on Classic and Skybridge; none on 3-Lane (idempotent; safe during PreMatch). */
	void InitTeleportPads(const FKWArenaMarkers& Markers, float InGroundZ);
	/** Initialize Pokémon UNITE Tropical Arena Goal Zones (10), Base Jump Pads, and 3 landing targets per team (idempotent). */
	void InitTropicalUnite(const FKWArenaMarkers& Markers, float InGroundZ);
	/** Refresh Top/Bot Jump Pad landing coordinates whenever a team's outer Tier-1 goal breaks. */
	void RefreshJumpPadTargets();
	/** Spawn the Final 2-Minute Central Legendary Boss (Blue Screen Titan) in the PC Worth Center Pit (idempotent). */
	void SpawnUniteLegendaryBoss();
	/** Read the Contracts §4 markers and start every timer (called once by AKWGameMode::SetupMatch). */
	void StartDirector(const FKWArenaMarkers& Markers, float InGroundZ);
	void StopDirector();

	// ---------------- Pokémon UNITE queries (HUD, GameMode, AI) ----------------
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsTropicalUniteMode() const { return bTropicalUniteMode; }
	const TArray<TObjectPtr<AKWGoalZone>>& GetGoalZones() const { return GoalZones; }
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") bool GetJumpPadTargetsForTeam(uint8 Team, TArray<FKWJumpPadTarget>& OutTargets) const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") FVector GetJumpPadLocationForTeam(uint8 Team) const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") AKWNeutralUnit* GetUniteTopObjective() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") AKWNeutralUnit* GetUniteBotObjective() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") AKWNeutralUnit* GetUniteCenterLegendary() const;
	/** Front-most active enemy goal in Lane (Tier 1 -> Tier 2 -> Base) for Firewall Colossus weaken reward. */
	AKWGoalZone* FindFrontmostEnemyGoalInLane(uint8 AttackingTeam, FName Lane) const;
	/** Weaken ALL active enemy Goal Zones for DurationSec (Blue Screen Titan legendary reward). */
	void WeakenAllEnemyGoals(uint8 AttackingTeam, float DurationSec);

	// ---------------- queries (AI, UI) ----------------
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") const TArray<FKWCampState>& GetCamps() const { return Camps; }
	/** Live creeps of a camp. */
	int32 GetAliveCount(const FKWCampState& Camp) const;
	/** Nearest camp with live creeps of tier <= MaxTier within MaxDistCm of Location (INDEX_NONE if none). */
	int32 FindCamp(const FVector& Location, float MaxDistCm, int32 MaxTier = 1) const;
	/** A live creep of camp Index (closest to Location). */
	AKWNeutralUnit* GetCampTarget(int32 Index, const FVector& Location) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") AKWWorldBoss* GetBoss() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") AKWWorldBoss* GetBossSecondary() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") AKWWorldBoss* GetNearestBoss(const FVector& Location) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") float GetBossRespawnIn() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") float GetBossSouthRespawnIn() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") float GetBossNorthRespawnIn() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") TArray<AKWPowerRune*> GetActiveRunes() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") float GetNextRuneIn() const;
	/** Pad location for a team (bBase = base pad, else mid pad); false if the map has no pad marker. */
	bool GetPad(uint8 Team, bool bBase, FVector& Out) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Arena") int32 GetCreepCount() const;
	int32 GetCampEscalation() const { return Escalation; }

	static constexpr float RuneInterval = 120.f;
	static constexpr float RunePickupRadius = 240.f;
	static constexpr float PadTriggerRadius = 204.f; // 2.4 m x 0.85
	static constexpr float PadCooldown = 45.f;
	static constexpr int32 GlobalCreepCap = 32;

protected:
	void Think();
	void EscalateCamps();
	void SpawnRunes();
	void LogStatus();
	void SpawnCampCreeps(int32 CampIndex, int32 Num);
	void SpawnBoss(bool bAnnounce = true);
	void SpawnBossSecondary(bool bAnnounce = true);
	void SpawnTropicalWildCamps(const FKWArenaMarkers& Markers);
	void SpawnUniteTopObjective();
	void SpawnUniteBotObjective();
	void ThinkTropicalObjectives(double Now, float Dt);
	AKWNeutralUnit* SpawnBluObjectiveUnit(const FText& InName, const FString& MeshPath, float Scale, float HP, float ATK,
		float Armor, float Gold, float Xp, int32 EnergyDrop, EKWUniteObjKind ObjKind, FName Lane, const FVector& HomeLoc);
	FVector GroundAt(const FVector& P, float HalfHeight) const;

	UPROPERTY() TArray<FKWCampState> Camps;
	UPROPERTY() TObjectPtr<AKWWorldBoss> Boss;
	UPROPERTY() TObjectPtr<AKWWorldBoss> BossSecondary;
	UPROPERTY() TArray<TObjectPtr<AKWNeutralUnit>> Corpses;
	UPROPERTY() TArray<TObjectPtr<AKWPowerRune>> Runes;
	/** Replicated 3D holographic teleport pad actors indexed by [Team * 2 + (0=Base, 1=Mid)]. */
	UPROPERTY() TArray<TObjectPtr<AKWTeleportPad>> PadActors;
	bool bPadsInitialized = false;

	// ---------------- Pokémon UNITE Tropical Arena replicated & objective state ----------------
	UPROPERTY(Replicated) bool bTropicalUniteMode = false;
	UPROPERTY(Replicated) TArray<TObjectPtr<AKWGoalZone>> GoalZones;
	UPROPERTY(Replicated) FVector BaseJumpPads[2];
	UPROPERTY(Replicated) TArray<FKWJumpPadTarget> RedJumpTargets;
	UPROPERTY(Replicated) TArray<FKWJumpPadTarget> BlueJumpTargets;
	TArray<FKWJumpPadTarget> JumpTargets[2];
	FVector JumpTargetOuter[2][3];
	bool bTropicalUniteInitialized = false;

	FVector UniteTopObjHome = FVector(0.f, -2750.f, 605.f);
	FVector UniteBotObjHome = FVector(0.f, 2750.f, 605.f);
	FVector UniteCenterBossHome = FVector(0.f, 0.f, 360.f);
	UPROPERTY(Replicated) TObjectPtr<AKWNeutralUnit> UniteTopObjective;
	UPROPERTY(Replicated) TObjectPtr<AKWNeutralUnit> UniteBotObjective;
	UPROPERTY(Replicated) TObjectPtr<AKWNeutralUnit> UniteCenterLegendary;
	float UniteTopNextSpawnMatchTime = 180.f;
	float UniteBotNextSpawnMatchTime = 180.f;
	bool bUniteTopPendingRespawn = false;
	bool bUniteBotPendingRespawn = false;
	bool bUniteLegendarySpawned = false;

	FVector BossSouthHome = FVector(-2820.f, 2820.f, 0.f);  // SW Boss Alcove -> Boss Jensen
	FVector BossNorthHome = FVector(2820.f, -2820.f, 0.f); // NE Boss Alcove -> Boss Lisa
	FName BossId = TEXT("BossJensen");
	FName BossSecondaryId = TEXT("BossLisa");
	bool bHasBoss = false;
	bool bThreeLaneMode = false;
	bool bSkybridgeMode = false;
	int32 BossSouthTier = 0; // increments each time Boss Jensen resurrects (MK.I -> MK.II -> MK.III...)
	int32 BossNorthTier = 0; // increments each time Boss Lisa resurrects (MK.I -> MK.II -> MK.III...)
	double BossRespawnAt = -1.0;
	double BossSecondaryRespawnAt = -1.0;
	TMap<FName, FVector> RuneShrines;
	double NextRuneTime = 0.0;
	FVector Pads[2][2]; // [team][0 base, 1 mid]
	bool bPad[2][2] = { { false, false }, { false, false } };
	int32 Escalation = 0;
	double StartTime = 0.0;
	double LastThink = 0.0;
	float GroundZ = 0.f;
	bool bRunning = false;
	FTimerHandle ThinkTimer;
	FTimerHandle EscalationTimer;
	FTimerHandle StatusTimer;
};
