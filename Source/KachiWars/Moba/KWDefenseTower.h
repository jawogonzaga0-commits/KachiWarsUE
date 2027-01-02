// Kachi Wars — 3-Lane Cyber Plasma Defense Tower (parent class for BP_DefenseTower).
// Implements authentic Dota 2 target priority (creeps first, immediate 3.5 s hero-aggro switch when an enemy hero
// damages an allied hero inside attack range), True-Sight ward/stealth reveal, tier 1-4 stat scaling,
// multi-part rotating cyber plasma-turret pylon visuals, and a reactive holographic ground range ring.
#pragma once

#include "CoreMinimal.h"
#include "KWStructures.h"
#include "KWDefenseTower.generated.h"

class AKWHeroCharacter;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWDefenseTower : public AKWStructureBase
{
	GENERATED_BODY()

public:
	AKWDefenseTower();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Bounty is distributed to the entire destroying team in Die() to prevent double payout. */
	virtual float GetGoldBounty() const override { return 0.f; }
	virtual float GetXpBounty() const override { return 0.f; }

	/**
	 * Initialize team, tier (1..4), and lane ("Top", "Mid", "Bot", "Core").
	 * Computes TierStatMultiplier and stats automatically:
	 *   Tier 1: 1.00x (50000 HP, 130 ATK, 16 ARM,  600 g)
	 *   Tier 2: 1.35x (50000 HP, 175 ATK, 22 ARM,  800 g)
	 *   Tier 3: 1.75x (50000 HP, 228 ATK, 28 ARM, 1000 g)
	 *   Tier 4: 2.00x (50000 HP, 260 ATK, 32 ARM, 1200 g)
	 */
	UFUNCTION(BlueprintCallable, Category = "KW|Tower")
	void InitTower(uint8 InTeam, int32 InTier, FName InLane);

	/** Hide procedural engine-primitive tower meshes when the level provides a sculpted 3D tower mesh (e.g. SM_KW_SkyTower), keeping range ring, fire, targeting, HP bar and VFX active. */
	UFUNCTION(BlueprintCallable, Category = "KW|Tower")
	void HideVisualMeshes();

	/** Every shot on a hero adds this share of the hero's current HP (applied in UKWCombat::ApplyDamage). */
	static constexpr float HeroCurrentHpDamagePct = 0.30f;
	/** Rise of the current-HP share for each consecutive shot on the same hero (0.30, 0.40 ... up to 0.80). */
	static constexpr float HeroCurrentHpRampPerHit = 0.10f;
	/** Share of Target's current HP this tower's shot burns: grows while it keeps shooting the same hero. */
	/** Counts a shot at Target for the same-target ramp (heroes everywhere, all units on Skybridge); returns the
	 *  Skybridge base-damage multiplier for non-heroes (1 otherwise). Called once per shot by FirePlasmaBolt. */
	float AdvanceTargetRamp(AKWUnitBase* Target);
	float GetHeroHpShare(const AKWUnitBase* Target) const
	{
		const int32 Stacks = (Target && LastRampTarget.Get() == Target) ? ConsecutiveHitStacks : 0;
		return FMath::Min(0.8f, HeroCurrentHpDamagePct + (float)Stacks * HeroCurrentHpRampPerHit);
	}

	/**
	 * Enable Skybridge ARAM tower combat rules:
	 *  - Consecutive-hit damage ramp on the same target (+40% per consecutive hit, up to 2.20x at 3 bonus stacks)
	 *  - 40% Defense Penetration (ignores 40% of positive target Armor/MR)
	 *  - Closest valid enemy targeting (heroes & minions prioritized purely by distance)
	 *  - Immediate sticky hero-aggro shift whenever an enemy hero attacks an allied hero near/under the tower
	 */
	UFUNCTION(BlueprintCallable, Category = "KW|Tower")
	void EnableSkybridgeRules(float InDefensePenPct = 0.40f, float InRampPerHit = 0.40f, int32 InMaxRampStacks = 3);

	/**
	 * True Dota 2 hero-aggro hook (called from KWCombat / AKWHeroCharacter::OnDamaged).
	 * Any enemy AKWDefenseTower within AttackRangeCm of both Attacker and Victim immediately
	 * switches target to Attacker for 3.5 s and triggers a warning alert pulse on its range ring.
	 */
	static void NotifyHeroDamagedByHero(UWorld* World, AKWHeroCharacter* Attacker, AKWHeroCharacter* Victim);

	/** Force this tower to lock onto Attacker for DurationSec with a crisp warning pulse. */
	void TriggerHeroAggro(AKWUnitBase* Attacker, float DurationSec = 3.5f);

	/** True if this tower is alive and covers WorldLocation with its 900 cm True-Sight aura. */
	UFUNCTION(BlueprintCallable, Category = "KW|Tower")
	bool HasTrueSightOver(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintCallable, Category = "KW|Tower") AKWUnitBase* GetCurrentTarget() const { return ReplicatedTarget.Get(); }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") bool IsHeroAggroActive() const { return bHeroAggroActive; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") bool IsSkybridgeRules() const { return bSkybridgeRules; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") int32 GetConsecutiveHitStacks() const { return ConsecutiveHitStacks; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") float GetCurrentRampMultiplier() const { return bSkybridgeRules ? (1.f + (float)ConsecutiveHitStacks * SameTargetRampPerHit) : 1.f; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") float GetDefensePenetrationPct() const { return DefensePenetrationPct; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") bool IsFortifiedNoMinions() const { return bFortifiedNoMinions; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") float GetNoMinionDamageMultiplier() const { return NoMinionDamageMultiplier; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") float GetNoMinionDamageReductionPct() const { return NoMinionDamageReductionPct; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") float GetTeamGoldBounty() const { return TeamGoldBounty; }
	UFUNCTION(BlueprintCallable, Category = "KW|Tower") FVector GetMuzzleWorldLocation() const;

	// ---------------- configurable properties ----------------
	/** 1 = Outer T1, 2 = Inner T2, 3 = Base High-Ground T3, 4 = Core Guardian */
	UPROPERTY(ReplicatedUsing = OnRep_TowerConfig, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	int32 TowerTier = 1;

	/** Top, Mid, Bot, Core */
	UPROPERTY(ReplicatedUsing = OnRep_TowerConfig, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	FName LaneId = TEXT("Mid");

	/** Attack range in cm (default 950 cm = 9.5 m). */
	UPROPERTY(ReplicatedUsing = OnRep_TowerConfig, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float AttackRangeCm = 950.f;

	/** True-Sight detection radius in cm (reveals enemy wards & stealth units within 9 m). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float TrueSightRadiusCm = 900.f;

	/** Seconds between plasma bolts. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float AttackInterval = 0.95f;

	/** Stat multiplier computed from TowerTier in InitTower(). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float TierStatMultiplier = 1.f;

	/** True on Skybridge ARAM towers: closest-target priority, sticky hero-aggro shift, defense penetration, and same-target damage ramp. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	bool bSkybridgeRules = false;

	/** 3-Lane towers only: from this match time (s) armor and magic resist drop to LateDefenseMult of their normal value. 0 = never. */
	float LateWeakenTime = 0.f;
	static constexpr float ThreeLaneWeakenTime = 600.f;
	static constexpr float LateDefenseMult = 0.25f;

	UPROPERTY(Replicated)
	bool bLateWeakened = false;

	/** Fractional defense penetration (0..1) applied to tower bolts (0.40 = 40% Armor/MR ignored on Skybridge ARAM). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float DefensePenetrationPct = 0.f;

	/** Bonus damage multiplier added per consecutive shot against the same target (0.40 = +40% per consecutive hit). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float SameTargetRampPerHit = 0.40f;

	/** Maximum consecutive-hit bonus stacks (3 stacks = 1.0x -> 1.4x -> 1.8x -> 2.2x damage). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	int32 MaxRampStacks = 3;
	static constexpr int32 HeroMaxRampStacks = 5;

	/** Radius in cm checked for live enemy minions; when zero live enemy minions are within range, Backdoor Fortification activates. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float NoMinionCheckRadiusCm = 1250.f;

	/** Outgoing plasma bolt damage multiplier while fortified with no enemy minions nearby (1.75 = +75% damage on top of base/ramp). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float NoMinionDamageMultiplier = 1.75f;

	/** Fractional incoming damage reduction (0..1) while fortified with no enemy minions nearby (0.70 = 70% reduced damage taken). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Tower")
	float NoMinionDamageReductionPct = 0.70f;

protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	virtual void OnRep_Dead() override;

	UFUNCTION() void OnRep_TowerConfig();
	UFUNCTION() void OnRep_HeroAggro();
	UFUNCTION() void OnRep_UseAuthoredVisuals();

	bool IsUnitInAttackRange(const AKWUnitBase* Unit) const;
	AKWUnitBase* AcquireTarget(double Now);
	void FirePlasmaBolt(AKWUnitBase* Target);
	void UpdateTrueSightScan();
	void UpdateNoMinionFortification();
	void ApplyTierScaleAndMaterials();
	void ApplyAuthoredVisualState();
	/** Three-lane map: one sculpted tower (cyan or orange) in place of the built-up turret. */
	void ApplySculptedBody();
	void UpdateRangeRingVisual(float DeltaSeconds);
	void ApplyDestroyedVisualState();

	// ---------------- multi-part cyber plasma-turret visuals ----------------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> BasePedestal;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> PedestalTrim;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> PylonColumn;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> TierEnergyCore;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> TierRingLow;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> TierRingHigh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<USceneComponent> TurretPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> TurretHead;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> TurretBarrel;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> MuzzleCrystal;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UStaticMeshComponent> RangeRing;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Tower") TObjectPtr<UPointLightComponent> TowerLight;

	UPROPERTY() TObjectPtr<UStaticMeshComponent> SculptedBody;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SculptedMid;
	/** Seconds since the sculpted tower fell; negative while it stands. It sinks to a stump. */
	float FallTime = -1.f;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ArmorMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ColumnMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CoreGlowMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TrimGlowMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MuzzleGlowMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RangeRingMid;

	// ---------------- combat / aggro state ----------------
	TWeakObjectPtr<AKWUnitBase> AggroHeroTarget;
	double HeroAggroUntil = 0.0;
	TWeakObjectPtr<AKWUnitBase> LastRampTarget;
	double LastRampShotTime = 0.0;

	UPROPERTY(Replicated)
	TObjectPtr<AKWUnitBase> ReplicatedTarget = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_HeroAggro)
	bool bHeroAggroActive = false;

	UPROPERTY(Replicated)
	bool bTargetingHero = false;

	UPROPERTY(Replicated)
	int32 ConsecutiveHitStacks = 0;

	/** True when no live enemy minions are within NoMinionCheckRadiusCm (Backdoor Fortification active). */
	UPROPERTY(Replicated)
	bool bFortifiedNoMinions = true;

	UPROPERTY(ReplicatedUsing = OnRep_UseAuthoredVisuals)
	bool bUseAuthoredVisuals = false;

	float TeamGoldBounty = 600.f;
	float TeamXpBounty = 200.f;
	double NextAttackTime = 0.0;
	double NextTrueSightScanTime = 0.0;
	float VisualPhase = 0.f;
	float MuzzleFlashAlpha = 0.f;
	float AggroPulseAlpha = 0.f;
	float CurrentTurretYaw = 0.f;
	bool bTowerInitialized = false;
	bool bRangeRingUsesHoloMesh = false;
};
