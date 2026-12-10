#include "KWAttributeSet.h"

UKWAttributeSet::UKWAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitMana(0.f);
	InitMaxMana(0.f);
	InitHealthRegen(0.f);
	InitManaRegen(0.f);
	InitShield(0.f);
	InitAttackDamage(10.f);
	InitAttackInterval(1.f);
	InitAttackRange(300.f);
	InitCritChance(0.f);
	InitCritMultiplier(1.75f);
	InitCooldownReduction(0.f);
	InitSpellAmp(0.f);
	InitLifesteal(0.f);
	InitSpellLifesteal(0.f);
	InitArmor(0.f);
	InitMagicResist(0.25f);
	InitTenacity(0.f);
	InitMoveSpeed(600.f);
}

void UKWAttributeSet::ClampValue(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxMana());
	}
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Max(0.f, NewValue);
	}
	else if (Attribute == GetCritChanceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 0.85f);
	}
	else if (Attribute == GetCritMultiplierAttribute())
	{
		NewValue = FMath::Max(1.75f, NewValue);
	}
	else if (Attribute == GetCooldownReductionAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 0.45f);
	}
	else if (Attribute == GetMagicResistAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 0.80f);
	}
	else if (Attribute == GetTenacityAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 0.65f);
	}
	else if (Attribute == GetAttackIntervalAttribute())
	{
		NewValue = FMath::Max(0.20f, NewValue);
	}
	else if (Attribute == GetLifestealAttribute() || Attribute == GetSpellLifestealAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 0.50f);
	}
}

void UKWAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampValue(Attribute, NewValue);
}

void UKWAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampValue(Attribute, NewValue);
}
