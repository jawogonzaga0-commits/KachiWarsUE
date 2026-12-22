// Kachi Wars — lane minions (Melee, Flagbearer, Ranged, Siege) and pooled wave manager.
// Baseline Dota 2 wave rules + Brawl adaptations:
//   - Starting wave (0:00): 3 Melee + 1 Ranged per lane.
//   - Flagbearer: first at 2:00 (wave 5), then every 2nd wave (every 1:00 on 30 s cadence), replacing 1 Melee;
//     carries 12 m HP-regen aura and awards AoE bonus gold bounty to nearby enemy heroes on death.
//   - Siege (GPU Monster): first at 5:00 (wave 11), then every 5:00 (every 10th wave) as an extra unit;
//     deals 2.5x Siege damage to buildings with 80% Magic Resist to break stalemates & keep Backdoor Protection off.
//   - Stat scaling: upgrades HP & damage every 7:30, up to 30 times.
//   - Wave size table: 0:00 (3M/1R/0S) -> 5:00 (3/1/1) -> 15:00 (4/1/1) -> 30:00 (5/1/1) -> 35:00 (5/1/2) -> 40:00 (5/2/2) -> 45:00+ (6/2/2).
//   - Barracks / T3 Tower payoff: Super Creeps in fallen lane, Mega Creeps once all lanes fall.
//   - Brawl rules: 20 s cadence on 1-lane brawls (Skybridge / Classic), staggered Melee/Ranged/Siege spacing against AoE,
//     structure-kill tempo acceleration, off-lane wanderer slow ramping to 25% over 10 s.
#pragma once

#include "CoreMinimal.h"
#include "KWUnitBase.h"
#include "GameFramework/Actor.h"
#include "KWMinion.generated.h"

struct FBranchingPointNotifyPayload;
class UAnimInstance;
class AKWWaveManager;

UENUM(BlueprintType)
enum class EKWMinionRole : uint8
{
	Melee,
	Flagbearer,
	Ranged,
	Siege,
};

UENUM(BlueprintType)
enum class EKWCreepTier : uint8
{
	Normal,
	Super,
	Mega,
};

USTRUCT(BlueprintType)
struct KACHIWARS_API FKWWaveComposition
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 MeleeCount = 3;
	UPROPERTY(BlueprintReadOnly) int32 FlagbearerCount = 0;
	UPROPERTY(BlueprintReadOnly) int32 RangedCount = 1;
	UPROPERTY(BlueprintReadOnly) int32 SiegeCount = 0;
	UPROPERTY(BlueprintReadOnly) int32 StatUpgradeCount = 0;
	UPROPERTY(BlueprintReadOnly) EKWCreepTier CreepTier = EKWCreepTier::Normal;
};

UCLASS()
class KACHIWARS_API AKWMinion : public AKWUnitBase
{
	GENERATED_BODY()

public:
	AKWMinion();

	virtual void BeginPlay() override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float GetGoldBounty() const override;
	virtual float GetXpBounty() const override;
	virtual float GetKnockbackScale() const override
	{
		const float BaseKb = (MinionRole == EKWMinionRole::Siege || bGpuMonster) ? 0.55f : (MinionRole == EKWMinionRole::Flagbearer ? 0.78f : 1.f);
		return BaseKb / FMath::Sqrt(FMath::Max(1.f, RepMinionScale));
	}

	/** Configure this minion as an elite Siege GPU Monster (quadruped + mouth laser attack). Call before Activate. */
	void InitAsGpuMonster();
	bool IsGpuMonster() const { return bGpuMonster; }
	FVector GetMouthLocation() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") EKWMinionRole GetMinionRole() const { return MinionRole; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") EKWCreepTier GetCreepTier() const { return CreepTier; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") bool IsFlagbearer() const { return MinionRole == EKWMinionRole::Flagbearer; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") bool IsRangedCreep() const { return MinionRole == EKWMinionRole::Ranged; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") bool IsSiegeCreep() const { return MinionRole == EKWMinionRole::Siege || bGpuMonster; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") float GetMinionScale() const { return RepMinionScale; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") int32 GetTowerEmpowerTier() const { return TowerEmpowerTier; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") float GetOffLaneSlowPct() const { return OffLaneSlowPct; }
	int32 GetActiveWaveIndex() const { return ActiveWaveIndex; }
	AKWUnitBase* GetCurrentTarget() const { return Target.Get(); }
	int32 GetAssignedLaneIndex() const { return AssignedLaneIndex; }
	/** Bonus AoE gold granted to every enemy hero within 12 m when a Flagbearer dies. */
	float GetFlagbearerAuraGoldBounty() const;

	/** Scale up size, Super/Mega creep tier & combat stats when an enemy tower/barracks is destroyed (safe on active or spawning minions). */
	void SetTowerEmpowerment(int32 InTowerTier, float InScale, bool bPlayGrowVfx = false, EKWCreepTier InCreepTier = EKWCreepTier::Normal);

	/** Pool hooks. */
	void Activate(uint8 InTeam, const FVector& Location, float InLaneY, float InGoalX, int32 WaveIndex = 0,
		int32 InTowerEmpowerTier = 0, float InMinionScale = 1.f,
		EKWMinionRole InRole = EKWMinionRole::Melee, EKWCreepTier InCreepTier = EKWCreepTier::Normal,
		int32 InStatUpgradeCount = 0, int32 InLaneIndex = 1);
	/** Optional 3-lane waypoint path (Top / Mid / Bot lanes on L_Arena_3Lane). */
	void SetLaneWaypoints(const TArray<FVector>& InWaypoints);
	void ReturnToPool();
	/** The wave manager whose pool this minion goes back to. Kept apart from the actor owner, which the AI controller takes over on possession. */
	void SetPoolManager(AKWWaveManager* InManager) { PoolManager = InManager; }
	bool IsPooled() const { return bPooled; }

	/** Called by AKWWaveManager every 0.2 s. */
	void Think(double Now);

	static constexpr float FlagbearerAuraRadiusCm = 1200.f;
	static constexpr float FlagbearerBaseRegenPerSec = 18.f;
	static constexpr float OffLaneThresholdCm = 650.f;
	static constexpr float OffLaneSlowMaxPct = 0.25f;
	static constexpr float OffLaneSlowRampSec = 10.f;

protected:
	void PerformHit();
	void StartLaserAttack(AKWUnitBase* InTarget, double Now);
	void PerformLaserFire();
	void ApplyRoleAndTierStats(bool bPreserveHealthDelta);
	void TickFlagbearerAura(double Now);
	void TickOffLaneSlow(float Dt);
	float ComputeDistanceFromLanePath(const FVector& Loc) const;
	/** AM_MinionRobot_Attack / AM_GpuMonster_Attack "Hit" and AM_GpuMonster_Laser "Fire" notifies. */
	UFUNCTION() void HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload);
	TWeakObjectPtr<UAnimInstance> NotifyBoundAnim;
	void MoveTowards(const FVector& Dest, float Acceptance);

	UPROPERTY(ReplicatedUsing = OnRep_GpuMonster) bool bGpuMonster = false;
	UPROPERTY(ReplicatedUsing = OnRep_MinionRole) EKWMinionRole MinionRole = EKWMinionRole::Melee;
	UPROPERTY(ReplicatedUsing = OnRep_CreepTier) EKWCreepTier CreepTier = EKWCreepTier::Normal;
	UPROPERTY(ReplicatedUsing = OnRep_MinionScale) float RepMinionScale = 1.f;
	UPROPERTY(ReplicatedUsing = OnRep_TowerEmpowerTier) int32 TowerEmpowerTier = 0;
	UFUNCTION() void OnRep_GpuMonster();
	UFUNCTION() void OnRep_MinionRole();
	UFUNCTION() void OnRep_CreepTier();
	UFUNCTION() void OnRep_MinionScale();
	UFUNCTION() void OnRep_TowerEmpowerTier();
	void ApplyGpuMonsterVisuals();
	void ApplyRoleVisualTint();
	void ApplyMinionScale(float NewScale, bool bAdjustGroundZ);
	void UpdateEmpoweredDisplayName();
	int32 ActiveWaveIndex = 0;
	int32 StatUpgradeCount = 0;
	int32 AssignedLaneIndex = 1;
	float BaseMoveSpeed = 415.f;
	float OffLaneSeconds = 0.f;
	float OffLaneSlowPct = 0.f;
	double NextAuraTickTime = 0.0;
	TWeakObjectPtr<AKWUnitBase> Target;
	float LaneY = 0.f;
	float GoalX = 0.f;
	TArray<FVector> Waypoints;
	int32 WaypointIndex = 0;
	double NextAttackTime = 0.0;
	double NextLaserTime = 0.0;
	double AttackLockUntil = 0.0;
	FVector LastMoveDest = FVector(BIG_NUMBER);
	FVector PendingLaserEnd = FVector::ZeroVector;
	FTimerHandle HitTimer;
	FTimerHandle LaserTimer;
	FTimerHandle PoolTimer;
	TWeakObjectPtr<AKWWaveManager> PoolManager;
	TWeakObjectPtr<AKWUnitBase> PendingHitTarget;
	TWeakObjectPtr<AKWUnitBase> PendingLaserTarget;
};

UCLASS()
class KACHIWARS_API AKWWaveManager : public AActor
{
	GENERATED_BODY()

public:
	AKWWaveManager();

	/** Spawn positions / goals come from Contracts §4 markers (defaults from spec §5). */
	void Configure(float InRedSpawnX, float InBlueSpawnX, float InRedGoalX, float InBlueGoalX, float InGroundZ);
	/** Skybridge ARAM mode: single straight lane brawl with 20 s respawn, Dota wave rules, kill doubling, & tower scaling. */
	void ConfigureSkybridge(float InRedSpawnX, float InBlueSpawnX, float InRedGoalX, float InBlueGoalX, float InGroundZ);
	/** 3-Lane Cyber Rift mode: spawns Dota 2 baseline waves down Top, Mid, and Bot waypoint paths simultaneously (30 s interval). */
	void ConfigureThreeLanes(const TArray<FVector>& TopPts, const TArray<FVector>& MidPts, const TArray<FVector>& BotPts, float InGroundZ);
	void StartWaves();
	void StopWaves();

	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetActiveCount(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetActiveGpuCount(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetActiveTotal() const { return GetActiveCount(0) + GetActiveCount(1); }
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetWaveCount() const { return WaveCount; }
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") float GetNextWaveIn() const;
	/** True until the first wave of this match has spawned. */
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") bool IsWaitingForFirstWave() const { return bWaitingForFirstWave; }
	void NotifyMinionPooled(AKWMinion* Minion);
	/** Skybridge ARAM: called when a team scores a hero kill (doubles wave size every 5 kills). */
	void NotifyTeamKillCountChanged(uint8 Team, int32 NewTeamKills);
	/** Called when an enemy Defense Tower / Barracks falls: upgrades Super/Mega Creeps and brawl tower size/tempo. */
	void NotifyEnemyTowerDestroyed(uint8 EmpoweringTeam, int32 DestroyedTowerTier, FName DestroyedLaneId = NAME_None);
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetEnemyTowersDestroyed(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") EKWCreepTier GetLaneCreepTier(uint8 Team, int32 LaneIndex) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") float GetSkybridgeMinionScale(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetSkybridgeWaveMultiplier(uint8 Team) const;
	/** Pure deterministic wave table computation (0:00..45:00+, Flagbearer at Wave 5 / every 2nd wave, Siege at Wave 11 / every 10th wave, 7:30 stat scaling x30). */
	FKWWaveComposition ComputeWaveComposition(uint8 Team, int32 LaneIndex, double ElapsedSec, int32 ZeroBasedWaveIndex) const;

	/** Standard 3-Lane Dota 2 cadence: 30 s (0:00 wave 1, 2:00 wave 5 Flagbearer, 5:00 wave 11 Siege). */
	static constexpr float StandardWaveInterval = 30.f;
	/** Brawl 1-Lane cadence (Skybridge ARAM & Classic Coliseum): 20 s so AoE spells don't stall lane pushes. */
	static constexpr float BrawlWaveInterval = 20.f;
	/** Starting wave spawns at 0:00 across all lane maps (overridable via -KWMinionDelay=N). */
	static constexpr float SkybridgeFirstWaveDelay = 0.f;
	static constexpr float SkybridgeWaveInterval = BrawlWaveInterval;
	/** Stat scaling interval: every 7:30 (450 s), up to 30 times. */
	static constexpr float StatScalingIntervalSec = 450.f;
	static constexpr int32 MaxStatUpgradeCount = 30;
	/** Skybridge ARAM: minion wave doubles for every 5 kills added to that team (1x -> 2x -> 4x -> max surge). */
	static constexpr int32 SkybridgeKillsPerDouble = 5;
	static constexpr int32 SkybridgeMaxDoubleSteps = 2;
	static constexpr int32 SkybridgeMaxRobotsPerWave = 24;
	static constexpr int32 SkybridgeMaxGpusPerWave = 6;
	static constexpr int32 SkybridgeMaxActivePerTeam = 48;
	static constexpr int32 SkybridgeMaxGpuPerTeam = 14;
	/** Skybridge ARAM: minion physical & combat scale increase per destroyed enemy tower (+35% per tower: 1.0x -> 1.35x -> 1.70x). */
	static constexpr float SkybridgeTowerSizeStep = 0.35f;
	static constexpr float SkybridgeMaxMinionScale = 1.85f;

	float GetWaveInterval() const { return bThreeLaneMode ? StandardWaveInterval : BrawlWaveInterval; }

	static constexpr int32 ThreeLaneMaxActivePerTeam = 48;
	static constexpr int32 ThreeLaneMaxSiegePerTeam = 12;
	static constexpr int32 ClassicMaxActivePerTeam = 40;
	static constexpr int32 ClassicMaxSiegePerTeam = 10;

protected:
	void SpawnWave();
	void ThinkAll();
	void AnnounceMinionsSoon();
	void EnsureWaveCapacity(uint8 Team, int32 NeededRobots, int32 NeededSiege, int32 MaxActiveCap, int32 MaxSiegeCap);
	static int32 LaneNameToIndex(FName LaneName);
	AKWMinion* Acquire(bool bGpu = false);
	/** Fills the minion pools a few minions per frame before the waves need them, so no minion is spawned in a fight. */
	void BeginPoolPrewarm();
	void PrewarmStep();
	AKWMinion* SpawnPoolMinion(bool bGpu);
	/** Minions spawned per frame while pre-filling: keeps each frame's extra work small (browser and match host). */
	static constexpr int32 PrewarmPerFrame = 4;

	UPROPERTY() TArray<TObjectPtr<AKWMinion>> Pool;
	UPROPERTY() TArray<TObjectPtr<AKWMinion>> GpuPool;
	UPROPERTY() TArray<TObjectPtr<AKWMinion>> Active;
	FTimerHandle WaveTimer;
	FTimerHandle ThinkTimer;
	FTimerHandle MinionsSoonTimer;
	FTimerHandle PrewarmTimer;
	int32 OwnedMinions = 0;
	int32 OwnedGpuMinions = 0;
	bool bPrewarmDone = false;
	uint64 LastPrewarmFrame = 0;
	double PrewarmStartSec = 0.0;
	int32 WaveCount = 0;
	/** Delay before the first wave (0 = spawn the first wave immediately at 0:00). */
	float FirstWaveDelay = 0.f;
	bool bWaitingForFirstWave = false;
	double StartTime = 0.0;
	double NextWaveTime = 0.0;
	float RedSpawnX = -3250.f, BlueSpawnX = 3250.f, RedGoalX = 3750.f, BlueGoalX = -3750.f, GroundZ = 0.f;
	bool bThreeLaneMode = false;
	bool bSkybridgeMode = false;
	int32 EnemyTowersDestroyed[2] = { 0, 0 };
	int32 LastAnnouncedKillTier[2] = { 0, 0 };
	/** Per-team per-lane barracks upgrade state (0=Top, 1=Mid, 2=Bot): Normal -> Super -> Mega. */
	EKWCreepTier LaneCreepTier[2][3] = { { EKWCreepTier::Normal, EKWCreepTier::Normal, EKWCreepTier::Normal }, { EKWCreepTier::Normal, EKWCreepTier::Normal, EKWCreepTier::Normal } };
	/** Brawl bonus: spawns a bonus Siege wave immediately after breaking an enemy tower to keep push momentum. */
	bool bPendingBonusSiegeWave[2] = { false, false };
	TArray<FVector> ThreeLanes[3];
};
