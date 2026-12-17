// Kachi Wars — unit attributes (GAS). Values are written by the unit's stat recompute (AKWHeroCharacter::RecomputeStats)
// and by the damage pipeline (UKWCombat). Distances are in cm, speeds in cm/s, fractions are 0..1.
#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "KWAttributeSet.generated.h"

UCLASS()
class KACHIWARS_API UKWAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UKWAttributeSet();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals") FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, Health)
	UPROPERTY(BlueprintReadOnly, Category = "Vitals") FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, MaxHealth)
	UPROPERTY(BlueprintReadOnly, Category = "Vitals") FGameplayAttributeData Mana;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, Mana)
	UPROPERTY(BlueprintReadOnly, Category = "Vitals") FGameplayAttributeData MaxMana;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, MaxMana)
	/** per second */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals") FGameplayAttributeData HealthRegen;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, HealthRegen)
	/** per second */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals") FGameplayAttributeData ManaRegen;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, ManaRegen)
	/** Damage-absorbing shield pool (decays when its timer ends). */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals") FGameplayAttributeData Shield;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, Shield)

	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData AttackDamage;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, AttackDamage)
	/** seconds between basic attacks (min 0.20) */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData AttackInterval;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, AttackInterval)
	/** cm */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData AttackRange;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, AttackRange)
	/** 0..0.85 */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData CritChance;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, CritChance)
	/** >= 1.75 */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData CritMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, CritMultiplier)
	/** 0..0.45 */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData CooldownReduction;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, CooldownReduction)
	/** fraction, INT x 0.15 % */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData SpellAmp;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, SpellAmp)
	/** physical-damage lifesteal fraction 0..0.50 (taxed -40% against lane creeps) */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData Lifesteal;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, Lifesteal)
	/** magical / pure damage lifesteal fraction 0..0.50 (taxed -80% against lane creeps) */
	UPROPERTY(BlueprintReadOnly, Category = "Offense") FGameplayAttributeData SpellLifesteal;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, SpellLifesteal)

	UPROPERTY(BlueprintReadOnly, Category = "Defense") FGameplayAttributeData Armor;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, Armor)
	/** fraction 0.25..0.80 */
	UPROPERTY(BlueprintReadOnly, Category = "Defense") FGameplayAttributeData MagicResist;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, MagicResist)
	/** fraction 0..0.65 */
	UPROPERTY(BlueprintReadOnly, Category = "Defense") FGameplayAttributeData Tenacity;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, Tenacity)

	/** cm/s */
	UPROPERTY(BlueprintReadOnly, Category = "Movement") FGameplayAttributeData MoveSpeed;
	ATTRIBUTE_ACCESSORS_BASIC(UKWAttributeSet, MoveSpeed)

private:
	void ClampValue(const FGameplayAttribute& Attribute, float& NewValue) const;
};
