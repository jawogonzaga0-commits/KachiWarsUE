// Kachi Wars — damage pipeline (spec §7) and combat math helpers.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KWTypes.h"
#include "KWCombat.generated.h"

class AKWUnitBase;

UCLASS()
class KACHIWARS_API UKWCombat : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Resolve and apply one damage instance (spec §7 order):
	 * i-frames dodge -> invulnerable -> perfect parry (block + 0.8 s stun on attacker, 50 % guard CD refund, +25 LB) / guard (-60 %)
	 * -> crit (PRD, basic attacks) -> pre-mitigation (siege x0.75 vs heroes, Limit Break +30 % on F) -> wall slam (+15 %, 1.0 s stun)
	 * -> armour / magic resist / pure -> shield absorb -> health -> Limit Break gains -> events -> death or CC (stun/knockback/pull).
	 */
	UFUNCTION(BlueprintCallable, Category = "KW|Combat")
	static FKWDamageEvent ApplyDamage(AKWUnitBase* Source, AKWUnitBase* Target, const FKWDamageSpec& Spec);

	/** Warcraft-style armour multiplier: 1 - 0.05A / (1 + 0.05|A|), A clamped to >= -20. */
	UFUNCTION(BlueprintPure, Category = "KW|Combat") static float ArmorMultiplier(float Armor);
	/** PRD constant C for a nominal probability P (cached, exact bisection as the web build). */
	UFUNCTION(BlueprintPure, Category = "KW|Combat") static float PrdC(float P);
	/** One PRD roll; Misses is the per-unit miss counter. */
	static bool RollPrd(float P, int32& Misses);
	/** CC duration after tenacity (cap 65 %), min(dur, 0.2) floor. */
	UFUNCTION(BlueprintPure, Category = "KW|Combat") static float CcDuration(float BaseSeconds, float Tenacity);
	/** Spec §7 popup colours. */
	UFUNCTION(BlueprintPure, Category = "KW|Combat") static FLinearColor PopupColor(EKWDamageType Type, bool bCrit);
	/** Multiplicative CDR: 1 - prod(1 - src), soft cap 45 %. */
	static float CombineCdr(std::initializer_list<float> Sources);
	/** Dota 2 creep sustain tax: -40% (0.60x) attack lifesteal and -80% (0.20x) spell lifesteal against creeps/minions. */
	UFUNCTION(BlueprintPure, Category = "KW|Combat") static float GetCreepLifestealMultiplier(const AKWUnitBase* Target, bool bIsSpellLifesteal);

	/**
	 * Knockback trajectory test vs pillars / walls (sphere sweep against static geometry) and the arena bounds.
	 * Returns true on a wall slam; OutTravel is the distance (cm) the unit can travel before impact.
	 */
	static bool CheckWallSlam(const AKWUnitBase* Target, const FVector& Dir2D, float DistCm, float& OutTravel);
	/** Same, also returning the actor slammed into (pillar / wall; nullptr for the arena edge) and the impact point. */
	static bool CheckWallSlam(const AKWUnitBase* Target, const FVector& Dir2D, float DistCm, float& OutTravel, AActor*& OutHitActor, FVector& OutImpact);

	/** Arena gameplay bounds (cm) used by the wall-slam edge check. Set by AKWGameMode from markers (default ±48 x ±35.5 m). */
	static FBox2D ArenaBounds;
};
