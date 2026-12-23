// Kachi Wars — static gameplay structures spawned at Contracts §4 markers.
//  AKWCore   : Ancient Core / Reactor Nexus, 25,000 HP, only Siege damage hurts it (Siege mode); destroyed => match end.
//  AKWPillar : centre wall-slam pillar, 2,500 HP, destructible (hit by AoE / attacks), respawns after 90 s,
//              its blocking cylinder is what knockbacks slam into (+15 % damage, 1.0 s stun).
// Visuals are simple engine shapes tinted by team; the arena/vfx areas can dress them (attach meshes at the markers).
#pragma once

#include "CoreMinimal.h"
#include "KWUnitBase.h"
#include "KWStructures.generated.h"

class AKWHeroCharacter;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS(Abstract)
class KACHIWARS_API AKWStructureBase : public AKWUnitBase
{
	GENERATED_BODY()
public:
	AKWStructureBase();
	virtual void BeginPlay() override;
protected:
	void InitStructure(float MaxHP, float InArmor);
	UStaticMeshComponent* MakeShape(FName Name, const TCHAR* ShapePath, const FVector& RelLoc, const FVector& Scale, bool bCollide);
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ShapeMids;
};

UCLASS()
class KACHIWARS_API AKWCore : public AKWStructureBase
{
	GENERATED_BODY()
public:
	AKWCore();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool CanBeDamagedBy(EKWDamageType Type) const override { return Type == EKWDamageType::Siege; }
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void Tick(float DeltaSeconds) override;
	/** Hide placeholder engine cylinder/orb when the map already provides a custom 3D Energy Core mesh. */
	void HideFallbackMeshes();
protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	UFUNCTION() void OnRep_FallbackHidden();
	void ApplyFallbackHiddenState();
	UPROPERTY(ReplicatedUsing = OnRep_FallbackHidden) bool bFallbackHidden = false;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Orb;
	float Phase = 0.f;
};

/**
 * Crystal inhibitor that replaces the Ancient Core in the Classic Coliseum (same spot, destroying it still wins the match).
 *  - 50,000 HP. One hit per second, pure damage: armour, magic resist, team-defence buffs, guard and
 *    damage-reduction items are ignored (shields still absorb).
 *  - Target order: enemy hero who is attacking an allied hero, then minions, then (no enemy minions left) the closest hero.
 *  - Heroes are burned by a continuous beam; every further hit on the same target adds +20 % damage, up to +200 %.
 *  - Heroes take +10 % of the base hit per hero level above 1.
 *  - A hero with no allied hero or minion near is executed: hits of at least 25 / 50 / 75 / 100 % max HP, through shields.
 */
UCLASS()
class KACHIWARS_API AKWInhibitor : public AKWCore
{
	GENERATED_BODY()
public:
	AKWInhibitor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** An enemy hero in range who damages an allied hero becomes the target at once, and stays it until dead or out of range. */
	static void NotifyHeroDamagedByHero(UWorld* World, AKWHeroCharacter* Attacker, AKWHeroCharacter* Victim);
	AKWUnitBase* GetCurrentTarget() const { return Target; }
	int32 GetHitStacks() const { return HitStacks; }
	static float DamageMultiplier(int32 Stacks) { return 1.f + RampPerHit * (float)Stacks; }
	static constexpr float MaxHP = 50000.f;
	static constexpr float HitDamage = 195.f;	// was 130, +50% (2026-12-23)
	static constexpr float HitInterval = 1.f;
	static constexpr float RangeCm = 950.f;
	static constexpr float RampPerHit = 0.20f;
	static constexpr int32 MaxStacks = 10;
	/** Extra damage to heroes per level above 1. */
	static constexpr float HeroLevelBonus = 0.10f;
	static float HeroLevelMultiplier(int32 HeroLevel) { return 1.f + HeroLevelBonus * (float)FMath::Max(0, HeroLevel - 1); }
	/** Lone heroes: share of max HP added per hit in a row (4th hit = 100 %), so no healing outlasts it. */
	static constexpr float LoneHeroHpStep = 0.25f;
	/** The lone-hero count survives a dash or a step out of range for this long. */
	static constexpr float LoneMemorySeconds = 5.f;
	/** Living allies this close to the inhibitor count as support (a bit past its range, so ranged allies count). */
	static constexpr float SupportRangeCm = 1400.f;
protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	bool HasSupport(const AKWUnitBase* Hero) const;
	bool IsInRange(const AKWUnitBase* Unit) const;
	AKWUnitBase* AcquireTarget();
	void HitTarget();
	void UpdateBeam();
	FVector GetBeamOrigin() const { return GetActorLocation() + FVector(0.f, 0.f, 260.f); }
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RangeRing;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BeamMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RangeMid;
	UPROPERTY(Replicated) TObjectPtr<AKWUnitBase> Target;
	UPROPERTY(Replicated) int32 HitStacks = 0;
	TWeakObjectPtr<AKWUnitBase> AggroHero;
	TWeakObjectPtr<AKWUnitBase> LastHit;
	/** Hits in a row on a hero without support; separate from HitStacks so losing the last minion does not one-shot. */
	int32 LoneHits = 0;
	TWeakObjectPtr<AKWUnitBase> LoneHero;
	double LastLoneHitTime = 0.0;
	double NextHitTime = 0.0;
};

UCLASS()
class KACHIWARS_API AKWPillar : public AKWStructureBase
{
	GENERATED_BODY()
public:
	AKWPillar();
	virtual void BeginPlay() override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void OnDamaged(const FKWDamageEvent& Event) override;
	UFUNCTION(BlueprintCallable, Category = "KW|Pillar") float GetRespawnRemaining() const;
	static constexpr float RespawnSeconds = 90.f;
protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	void Rebuild();
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Column;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BandLow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BandHigh;
	UPROPERTY() TObjectPtr<UMaterialInterface> PillarBodyMaterial;
	void UpdateBandColor();
	FTimerHandle RespawnTimer;
	double RespawnAt = 0.0;
};
