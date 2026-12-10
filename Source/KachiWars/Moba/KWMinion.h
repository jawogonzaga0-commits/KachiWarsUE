// Kachi Wars — robot minions (spec §5) and the pooled wave manager.
// 340 HP, 24 ATK (flat), 4.15 m/s, range 2.55 m, aggro 10.5 m, attack CD 1.18-1.40 s (lock 0.72 s), 220 g / 120 XP.
// Waves every 18 s, robots per team = min(7, 4 + floor(t/35)), cap 18 active per team. Straight march to KW.MinionGoal.
// Minions target enemy minions and the enemy team's *player* hero (blue minions vs Kachi), never AI bots (spec §5).
#pragma once

#include "CoreMinimal.h"
#include "KWUnitBase.h"
#include "GameFramework/Actor.h"
#include "KWMinion.generated.h"

struct FBranchingPointNotifyPayload;
class UAnimInstance;

UCLASS()
class KACHIWARS_API AKWMinion : public AKWUnitBase
{
	GENERATED_BODY()

public:
	AKWMinion();

	virtual void BeginPlay() override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float GetGoldBounty() const override { return bGpuMonster ? 420.f : 220.f; }
	virtual float GetXpBounty() const override { return bGpuMonster ? 240.f : 120.f; }
	virtual float GetKnockbackScale() const override
	{
		const float BaseKb = bGpuMonster ? 0.65f : 1.f;
		return BaseKb / FMath::Sqrt(FMath::Max(1.f, RepMinionScale));
	}

	/** Configure this minion as an elite GPU Monster (quadruped + mouth laser attack, spec §5). Call before Activate. */
	void InitAsGpuMonster();
	bool IsGpuMonster() const { return bGpuMonster; }
	FVector GetMouthLocation() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") float GetMinionScale() const { return RepMinionScale; }
	UFUNCTION(BlueprintCallable, Category = "KW|Minion") int32 GetTowerEmpowerTier() const { return TowerEmpowerTier; }
	int32 GetActiveWaveIndex() const { return ActiveWaveIndex; }

	/** Scale up size & combat stats when an enemy tower is destroyed on Skybridge ARAM (safe on active or spawning minions). */
	void SetTowerEmpowerment(int32 InTowerTier, float InScale, bool bPlayGrowVfx = false);

	/** Pool hooks. */
	void Activate(uint8 InTeam, const FVector& Location, float InLaneY, float InGoalX, int32 WaveIndex = 0, int32 InTowerEmpowerTier = 0, float InMinionScale = 1.f);
	/** Optional 3-lane waypoint path (Top / Mid / Bot lanes on L_Arena_3Lane). */
	void SetLaneWaypoints(const TArray<FVector>& InWaypoints);
	void ReturnToPool();
	bool IsPooled() const { return bPooled; }

	/** Called by AKWWaveManager every 0.2 s. */
	void Think(double Now);

protected:
	void PerformHit();
	void StartLaserAttack(AKWUnitBase* InTarget, double Now);
	void PerformLaserFire();
	/** AM_MinionRobot_Attack / AM_GpuMonster_Attack "Hit" and AM_GpuMonster_Laser "Fire" notifies. */
	UFUNCTION() void HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload);
	TWeakObjectPtr<UAnimInstance> NotifyBoundAnim;
	void MoveTowards(const FVector& Dest, float Acceptance);

	UPROPERTY(ReplicatedUsing = OnRep_GpuMonster) bool bGpuMonster = false;
	UPROPERTY(ReplicatedUsing = OnRep_MinionScale) float RepMinionScale = 1.f;
	UPROPERTY(ReplicatedUsing = OnRep_TowerEmpowerTier) int32 TowerEmpowerTier = 0;
	UFUNCTION() void OnRep_GpuMonster();
	UFUNCTION() void OnRep_MinionScale();
	UFUNCTION() void OnRep_TowerEmpowerTier();
	void ApplyGpuMonsterVisuals();
	void ApplyMinionScale(float NewScale, bool bAdjustGroundZ);
	void UpdateEmpoweredDisplayName();
	int32 ActiveWaveIndex = 0;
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
	/** Skybridge ARAM mode: single straight lane with initial wave safely in front of Outer Towers (±17.5 m) and tight centerline routing. */
	void ConfigureSkybridge(float InRedSpawnX, float InBlueSpawnX, float InRedGoalX, float InBlueGoalX, float InGroundZ);
	/** 3-Lane Cyber Rift mode: spawns waves down Top, Mid, and Bot waypoint paths simultaneously. */
	void ConfigureThreeLanes(const TArray<FVector>& TopPts, const TArray<FVector>& MidPts, const TArray<FVector>& BotPts, float InGroundZ);
	void StartWaves();
	void StopWaves();

	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetActiveCount(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetActiveGpuCount(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetActiveTotal() const { return GetActiveCount(0) + GetActiveCount(1); }
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetWaveCount() const { return WaveCount; }
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") float GetNextWaveIn() const;
	/** True until the first wave of this match has spawned (League-style "minions spawn in Ns" phase). */
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") bool IsWaitingForFirstWave() const { return bWaitingForFirstWave; }
	void NotifyMinionPooled(AKWMinion* Minion);
	/** Skybridge ARAM: called when a team scores a hero kill (doubles wave size every 5 kills). */
	void NotifyTeamKillCountChanged(uint8 Team, int32 NewTeamKills);
	/** Skybridge ARAM: called when an enemy tower is destroyed (enlarges existing & future minions of EmpoweringTeam). */
	void NotifyEnemyTowerDestroyed(uint8 EmpoweringTeam, int32 DestroyedTowerTier);
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetEnemyTowersDestroyed(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") float GetSkybridgeMinionScale(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Waves") int32 GetSkybridgeWaveMultiplier(uint8 Team) const;

	/** Skybridge ARAM: seconds after FIGHT before the first wave spawns (League-style minion timer). Override with -KWMinionDelay=N. */
	static constexpr float SkybridgeFirstWaveDelay = 20.f;
	/** Skybridge ARAM: waves ALWAYS respawn every 20 seconds (recycling oldest surplus minions if cap is full). */
	static constexpr float SkybridgeWaveInterval = 20.f;
	/** Skybridge ARAM: minion wave doubles for every 5 kills added to that team (1x -> 2x -> 4x -> max surge). */
	static constexpr int32 SkybridgeKillsPerDouble = 5;
	static constexpr int32 SkybridgeBaseRobotsPerWave = 4;
	static constexpr int32 SkybridgeBaseGpusPerWave = 1;
	static constexpr int32 SkybridgeMaxDoubleSteps = 3;
	static constexpr int32 SkybridgeMaxRobotsPerWave = 24;
	static constexpr int32 SkybridgeMaxGpusPerWave = 6;
	static constexpr int32 SkybridgeMaxActivePerTeam = 48;
	static constexpr int32 SkybridgeMaxGpuPerTeam = 14;
	/** Skybridge ARAM: minion physical & combat scale increase per destroyed enemy tower (+35% per tower: 1.0x -> 1.35x -> 1.70x). */
	static constexpr float SkybridgeTowerSizeStep = 0.35f;
	static constexpr float SkybridgeMaxMinionScale = 1.85f;

	float GetWaveInterval() const { return bSkybridgeMode ? SkybridgeWaveInterval : WaveInterval; }

	static constexpr float WaveInterval = 18.f;
	static constexpr float EscalationInterval = 35.f;
	static constexpr float ClassicEscalationInterval = 60.f;
	static constexpr int32 MaxActivePerTeam = 18;
	static constexpr int32 MaxGpuPerTeam = 6;
	static constexpr int32 ClassicMaxActivePerTeam = 36;
	static constexpr int32 ClassicMaxGpuPerTeam = 12;
	static constexpr int32 ClassicMaxRobotsPerWave = 14;
	static constexpr int32 ClassicMaxGpusPerWave = 6;

protected:
	void SpawnWave();
	void ThinkAll();
	void AnnounceMinionsSoon();
	void EnsureSkybridgeWaveCapacity(uint8 Team, int32 NeededRobots, int32 NeededGpus);
	AKWMinion* Acquire(bool bGpu = false);

	UPROPERTY() TArray<TObjectPtr<AKWMinion>> Pool;
	UPROPERTY() TArray<TObjectPtr<AKWMinion>> GpuPool;
	UPROPERTY() TArray<TObjectPtr<AKWMinion>> Active;
	FTimerHandle WaveTimer;
	FTimerHandle ThinkTimer;
	FTimerHandle MinionsSoonTimer;
	int32 WaveCount = 0;
	/** Delay before the first wave (0 = spawn the first wave immediately, as on the other maps). */
	float FirstWaveDelay = 0.f;
	bool bWaitingForFirstWave = false;
	double StartTime = 0.0;
	double NextWaveTime = 0.0;
	float RedSpawnX = -3250.f, BlueSpawnX = 3250.f, RedGoalX = 3750.f, BlueGoalX = -3750.f, GroundZ = 0.f;
	bool bThreeLaneMode = false;
	bool bSkybridgeMode = false;
	int32 EnemyTowersDestroyed[2] = { 0, 0 };
	int32 LastAnnouncedKillTier[2] = { 0, 0 };
	TArray<FVector> ThreeLanes[3];
};
