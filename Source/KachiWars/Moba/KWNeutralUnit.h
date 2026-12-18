// Kachi Wars — neutral creeps and the world boss (spec §6). Team 2. Spawned and driven by AKWArenaDirector
// (think every 0.2 s, no per-unit timers besides the attack hit).
//  Creep AI (neutralEcosystem.js updateCreepCamp): aggro the nearest hero within 6.8 m (or whoever damages it), chase while
//  the target stays within 11.5 m and the creep within 11.2 m of home, melee on a 1.25 s cadence; otherwise walk home and
//  regenerate 8 % max HP/s. Neutrals never fight minions.
//  World boss (AKWWorldBoss): aggro 9.5 m, leash 13.5 m, 1.45 s attacks, knockback x0.25, regen 5 %/s when leashing home,
//  signature telegraphed circle skill (NS_BossTelegraph_Circle fills over the charge time, then damage + NS_GroundSmash).
//  Rewards: creeps pay the killer (AKWGameMode::HandleUnitKilled); the boss pays the killer's whole team (gold split, XP each).
#pragma once

#include "CoreMinimal.h"
#include "KWUnitBase.h"
#include "KWNeutralUnit.generated.h"

class UNiagaraComponent;
class UAnimInstance;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
struct FBranchingPointNotifyPayload;

UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWNeutralUnit : public AKWUnitBase
{
	GENERATED_BODY()

public:
	AKWNeutralUnit();

	/** Set stats from a spec §6 row (HP, ATK, armour, MS m/s, range m). */
	UFUNCTION(BlueprintCallable, Category = "KW|Neutral")
	void InitNeutral(FName InCampId, int32 InTier, float HP, float ATK, float InArmor, float MoveSpeedMps, float RangeM, float Gold, float XpReward, float RespawnSeconds);
	/** Skeletal visual (GPU monster mesh by default, or the MonsterKind model) scaled to HeightCm and tinted. */
	void SetupNeutralVisual(float HeightCm, const FLinearColor& Tint, float CapsuleRadius, float CapsuleHalfHeight);
	/** Pick the jungle model before SetupNeutralVisual: CpuSpider, GpuTitan, RamChomper, SsdScorpion (None = GPU monster). */
	UFUNCTION(BlueprintCallable, Category = "KW|Neutral")
	void SetMonsterKind(FName InKind) { MonsterKind = InKind; }

	/** Configure this neutral unit as a Pokémon UNITE Tropical Arena Blu 3D Monster (loads UStaticMesh dynamically on Server & Clients,
	 *  falls back gracefully to tinted primitives if uncooked, grounds neatly on capsule bottom with hover/bob + attack lunge). */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite")
	void ConfigureBluMonster(const FText& InName, const FString& MeshAssetPath, float InScale, float InHp, float InAtk, float InArmor,
		float InGold, float InXp, int32 InEnergyDrop, EKWUniteObjKind InObjKind, bool bInIsBoss);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void OnDamaged(const FKWDamageEvent& Event) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float GetGoldBounty() const override { return GoldBounty; }
	virtual float GetXpBounty() const override { return XpBounty; }
	virtual float GetKnockbackScale() const override { return KnockbackScale; }

	/** Camp pooling (AKWArenaDirector): hide + unregister a corpse, and bring it back alive at a new spot (no respawn hitch). */
	void DeactivateToPool();
	void ReactivateAt(const FVector& Location, const FRotator& Rotation);

	/** AI step, called by AKWArenaDirector every 0.2 s. */
	virtual void ThinkNeutral(double Now, float Dt);
	/** Hero currently fighting this unit (nullptr = idle / leashing). */
	UFUNCTION(BlueprintCallable, Category = "KW|Neutral") AKWUnitBase* GetAggroTarget() const { return AggroTarget.Get(); }
	UFUNCTION(BlueprintCallable, Category = "KW|Neutral") bool IsBoss() const { return bBoss; }
	UFUNCTION(BlueprintCallable, Category = "KW|Neutral") FName GetCampId() const { return CampId; }
	UFUNCTION(BlueprintCallable, Category = "KW|Neutral") int32 GetTier() const { return Tier; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetEnergyDropCount() const { return EnergyDropCount; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") EKWUniteObjKind GetUniteObjKind() const { return UniteObjKind; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") FName GetCampLane() const { return CampLane; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsBluMonster() const { return bBluMonsterMode || !CustomMeshAssetPath.IsEmpty(); }
	FVector GetMouthLocation() const;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") FName CampId;
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") int32 Tier = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") FVector HomeLocation = FVector::ZeroVector;
	/** cm — beyond this distance from home the unit gives up and walks back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float LeashRadius = 1120.f;
	/** cm — acquires heroes within this radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float AggroRadius = 680.f;
	/** cm — drops a target farther than this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float ChaseRadius = 1150.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float GoldBounty = 280.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float XpBounty = 160.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float RespawnTime = 30.f;
	/** Knockback / pull multiplier (bosses 0.25). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float KnockbackScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float AttackCooldown = 1.25f;
	/** Laser beam attack range (cm) and cooldown (s) for GPU monster neutrals. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float LaserRange = 750.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float LaserCooldown = 4.8f;
	/** Fraction of max HP regenerated per second while walking home. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") float LeashRegenPct = 0.08f;
	UPROPERTY(ReplicatedUsing = OnRep_NeutralVisual, EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") FLinearColor CreepTint = FLinearColor(0.2f, 0.9f, 0.4f);
	/** PC-hardware jungle model (CpuSpider, GpuTitan, RamChomper, SsdScorpion); None keeps the GPU monster. */
	UPROPERTY(ReplicatedUsing = OnRep_MonsterKind, EditAnywhere, BlueprintReadWrite, Category = "KW|Neutral") FName MonsterKind = NAME_None;

	// ---- Pokémon UNITE / Blu's Monsters replicated properties ----
	UPROPERTY(ReplicatedUsing = OnRep_CustomMesh, EditAnywhere, BlueprintReadWrite, Category = "KW|Unite") FString CustomMeshAssetPath;
	UPROPERTY(ReplicatedUsing = OnRep_CustomMesh, EditAnywhere, BlueprintReadWrite, Category = "KW|Unite") float CustomMeshScale = 1.f;
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Unite") int32 EnergyDropCount = 4;
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Unite") EKWUniteObjKind UniteObjKind = EKWUniteObjKind::Wild;
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Unite") FName CampLane = NAME_None;

	/** Real seconds after death before the director removes the corpse. */
	double DiedAt = 0.0;

protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	virtual void ApplyReplicatedVisual();
	virtual void OnRep_Dead() override;
	virtual const TCHAR* GetAnimFolder() const;
	virtual const TCHAR* GetAnimPrefix() const;
	UFUNCTION() void OnRep_NeutralVisual();
	UFUNCTION() void OnRep_MonsterKind();
	UFUNCTION() void OnRep_CustomMesh();
	UFUNCTION(NetMulticast, Unreliable) void MulticastBluAttackLunge(bool bHeavyLunge);
	void ApplyCustomMeshVisual();
	void UpdateBluVisualPose(float DeltaSeconds);
	void ApplyBluDeathPose(bool bDeadPose);
	float ComputeBluTargetHeightCm() const;

	UPROPERTY(VisibleAnywhere, Category = "KW|Unite") TObjectPtr<UStaticMeshComponent> BluMonsterMesh;
	UPROPERTY(VisibleAnywhere, Category = "KW|Unite") TObjectPtr<UStaticMeshComponent> FallbackBodySphere;
	UPROPERTY(VisibleAnywhere, Category = "KW|Unite") TObjectPtr<UStaticMeshComponent> FallbackHeadSphere;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FallbackBodyMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FallbackHeadMid;
	UPROPERTY(ReplicatedUsing = OnRep_CustomMesh) bool bBluMonsterMode = false;
	FVector BluMeshBaseRelLoc = FVector::ZeroVector;
	FRotator BluMeshBaseRelRot = FRotator::ZeroRotator;
	FVector BluMeshBaseRelScale = FVector::OneVector;
	FVector FallbackBodyBaseLoc = FVector::ZeroVector;
	FVector FallbackHeadBaseLoc = FVector::ZeroVector;
	float BluAnimPhase = 0.f;
	float BluLungeElapsed = 0.f;
	float BluLungeDuration = 0.36f;
	bool bBluLungeActive = false;
	bool bBluLungeHeavy = false;
	bool bHasLoadedBluMesh = false;

	UPROPERTY(ReplicatedUsing = OnRep_NeutralVisual) float RepVisualHeight = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_NeutralVisual) float RepCapsuleRadius = 48.f;
	UPROPERTY(ReplicatedUsing = OnRep_NeutralVisual) float RepCapsuleHalfHeight = 75.f;
	bool bClientNeutralVisualApplied = false;
	AKWUnitBase* FindNearestHero(float Radius) const;
	/** Threat from units that hit us: damage halves every 4 s, a unit counts while it hit us in the last 5 s. */
	void AddThreat(AKWUnitBase* Source, float Amount, double Now);
	float GetThreat(const AKWUnitBase* Unit, double Now) const;
	/** Highest-threat recent attacker we can reach without leaving the leash (nullptr if none). */
	AKWUnitBase* PickThreatTarget(double Now) const;
	void MoveTowardsPoint(const FVector& Dest, float Acceptance);
	void StartAttack(AKWUnitBase* Target, double Now);
	void PerformHit();
	void StartLaserAttack(AKWUnitBase* Target, double Now);
	void PerformLaserFire();
	UFUNCTION() void HandleNeutralMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	TWeakObjectPtr<AKWUnitBase> AggroTarget;
	TWeakObjectPtr<AKWUnitBase> PendingHitTarget;
	TWeakObjectPtr<AKWUnitBase> PendingLaserTarget;
	TWeakObjectPtr<UAnimInstance> NotifyBoundAnim;
	double NextAttackTime = 0.0;
	double NextLaserTime = 0.0;
	double AttackLockUntil = 0.0;
	FVector LastMoveDest = FVector(BIG_NUMBER);
	FVector PendingLaserEnd = FVector::ZeroVector;
	FTimerHandle HitTimer;
	FTimerHandle LaserTimer;
	UPROPERTY(Replicated) bool bBoss = false;
	bool bReturning = false;
	struct FThreatRecord { TWeakObjectPtr<AKWUnitBase> Unit; float Damage = 0.f; double LastHit = -100.0; };
	FThreatRecord Threat[6];
};

/** Separated North & South Final Bosses — Boss Lisa (North Pit, Ryzen Crimson: Ryzen Overclock Beam + Chiplet Nova)
 *  and Boss Jensen (South Pit, RTX Emerald: Ray-Traced Beam + Leather Slam). Each boss upgrades (MK.II, MK.III...)
 *  every time it is resurrected with boosted HP/ATK/Armor/Skills, larger scale, overclock aura, evolving skills
 *  (Level 2+: EMP Shockwave Ring; Level 3+: Overclock Meteor Barrage), progressive pit drops (Aegis -> +Cheese -> +Refresher),
 *  and optional randomized 8-11 min respawn timer on the 3-lane map! */
UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWWorldBoss : public AKWNeutralUnit
{
	GENERATED_BODY()

public:
	AKWWorldBoss();

	UFUNCTION(BlueprintCallable, Category = "KW|Boss")
	void InitBoss(FName InBossId, int32 InUpgradeTier = 0);

	UFUNCTION(BlueprintCallable, Category = "KW|Boss")
	void SetupBossVisual(FName InBossId);

	virtual void ThinkNeutral(double Now, float Dt) override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float GetGoldBounty() const override { return 0.f; } // paid to the whole team in Die()
	virtual float GetXpBounty() const override { return 0.f; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Boss") FName GetBossId() const { return BossId; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Boss") int32 GetUpgradeTier() const { return UpgradeTier; }
	/** 1-based evolving boss level (= UpgradeTier + 1; starts at 1 and increments on every death/resurrection). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Boss") int32 GetBossLevel() const { return BossLevel; }
	/** Enable/disable randomized 8-11 minute (480..660s) respawn window for the 3-lane map (Classic Arena stays 120s). */
	UFUNCTION(BlueprintCallable, Category = "KW|Boss") void SetUseRandomizedRespawn(bool bEnable);
	/** Computes the respawn duration (480..660s when bUseRandomizedRespawn is true, otherwise 120s). */
	UFUNCTION(BlueprintCallable, Category = "KW|Boss") float ComputeNextRespawnTime() const;
	static FString GetTierRoman(int32 InTier);
	/** 0..1 while the telegraph charges (UI context bar), 0 otherwise. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Boss") float GetTelegraphProgress() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Boss") FText GetSkillName() const { return SkillName; }

	/** 1-based evolving boss level (= GetUpgradeTier() + 1; starts at 1, increments every death). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Boss")
	int32 BossLevel = 1;

	/** When true (3-lane map), respawns on a randomized 480..660s (8-11 min) window; Classic Arena stays 120s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Boss")
	bool bUseRandomizedRespawn = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Boss", meta = (ClampMin = "30.0"))
	float MinRespawnSeconds = 480.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Boss", meta = (ClampMin = "30.0"))
	float MaxRespawnSeconds = 660.f;

	float TeamGold = 7500.f;
	float TeamXp = 2000.f;
	float SkillRadiusM = 6.8f;
	float SkillCharge = 1.0f;
	float SkillDamage = 440.f;
	float LaserDamage = 380.f;
	float SkillCooldown = 6.5f;
	int32 KillCount = 0;

protected:
	virtual void ApplyReplicatedVisual() override;
	virtual const TCHAR* GetAnimFolder() const override;
	virtual const TCHAR* GetAnimPrefix() const override;
	UFUNCTION() void OnRep_BossId();
	void ReleaseUpgradeAura();
	void ClearBossTimers();
	void DetonateSkill();
	void FireBossLaser();
	/** Level 2+ ability: expanding EMP shockwave pulse (knockback + 1.5s stun). */
	void StartEmpShockwave(double Now);
	void DetonateEmpShockwave();
	/** Level 3+ ability: 3 delayed targeted plasma meteor strikes inside the pit. */
	void StartMeteorBarrage(double Now);
	void LaunchMeteorStrike(int32 StrikeIndex);
	void DetonateMeteorStrike(int32 StrikeIndex);
	/** Spawn progressive pit drops on Die(): Kill 1 -> Aegis; Kill 2 -> +Cheese; Kill 3+ -> +Refresher. */
	void SpawnProgressiveDrops();

	UPROPERTY(ReplicatedUsing = OnRep_BossId) FName BossId;
	UPROPERTY(ReplicatedUsing = OnRep_BossId) int32 UpgradeTier = 0;
	UPROPERTY(Replicated) FText SkillName;
	UPROPERTY() TObjectPtr<UNiagaraComponent> UpgradeAuraLoop;
	double NextSkillTime = 0.0;
	UPROPERTY(Replicated) double TelegraphStart = 0.0;
	UPROPERTY(Replicated) double TelegraphEnd = 0.0;
	FVector TelegraphCenter = FVector::ZeroVector;
	FVector BossLaserAim = FVector::ZeroVector;
	bool bNextSkillIsLaser = false;
	int32 SkillCycleIndex = 0;
	float EmpShockwaveRadiusCm = 820.f;
	FVector MeteorTargets[3] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	FTimerHandle SkillTimer;
	FTimerHandle BossLaserTimer;
	FTimerHandle EmpTimer;
	FTimerHandle MeteorLaunchTimers[3];
	FTimerHandle MeteorImpactTimers[3];
};
