// Kachi Wars - effect parts (Wave 1 equipment): the item effects that are more than stats. Everything runs on the server unless noted.
//  * THROTTLED anti-heal: Dust-Clogged Filter (physical hits), Thermal Throttler (magical skill hits + Overheat burn),
//    Sub-Ambient Chiller (aura, also slows attacks).
//  * Penetration: Chassis-Breaker Toolkit (armor), Root Access Key (magic resist)  -> KWCombat mitigation.
//  * Adaptive Voltage Regulator (magic damage stacks), Thermal Failsafe (low-HP shield + 20 % DR), Blue Screen Exploit (execute,
//    KWCombat), Combo Macro Pad (charged basic after a skill), Hot-Swap Battery (ally rescue shield), Quick-Boot Chip (R/F cut on
//    takedown). Sleep Mode Switch is an item active (KWItemComponent).
// Rules: the strongest item of a kind counts; item damage is a secondary hit and never triggers another item.
#include "KWHeroCharacter.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWItemComponent.h"
#include "KWItems.h"
#include "Engine/World.h"

namespace KWItemFx
{
	constexpr float ThrottleSeconds = 3.f;
	constexpr float OverheatSeconds = 3.f;
	/** Overheat total on minions, camps and bosses (a % max-HP burn would melt a boss). */
	constexpr float OverheatNonHeroCap = 160.f;
	constexpr float AuraRadiusM = 6.f;
	constexpr float AuraRefreshSeconds = 0.6f;
	constexpr float ChargeSeconds = 5.f;
	constexpr float ChargeLockout = 1.5f;
	constexpr float ChargeMoveSpeedPct = 0.10f;
	constexpr float ChargeMoveSpeedSeconds = 2.f;
	constexpr float RegulatorSeconds = 4.f;
	constexpr int32 RegulatorMaxStacks = 4;
	constexpr float FailsafeHpPct = 0.35f;
	constexpr float FailsafeShieldSeconds = 5.f;
	constexpr float FailsafeDrSeconds = 3.f;
	constexpr float FailsafeCooldown = 75.f;
	constexpr float RescueRadiusM = 12.f;
	constexpr float RescueHpPct = 0.30f;
	constexpr float RescueShieldSeconds = 5.f;
	constexpr float RescueCooldown = 45.f;
	/** An ally counts as "in a fight" this long after it last took damage. */
	constexpr double RescueCombatWindow = 2.0;
}

static FKWItemStats ItemFxStats(const UKWItemComponent* Items)
{
	return Items ? Items->GetItemStats() : FKWItemStats();
}

float AKWHeroCharacter::GetItemArmorPen() const
{
	return ItemFxStats(Items).ArmorPen;
}

float AKWHeroCharacter::GetItemMagicPen() const
{
	return ItemFxStats(Items).MagicPen;
}

float AKWHeroCharacter::GetItemExecutePct() const
{
	return ItemFxStats(Items).ExecuteHpPct;
}

float AKWHeroCharacter::GetMagicStackMultiplier() const
{
	const int32 Stacks = GetRegulatorStacks();
	if (Stacks <= 0)
	{
		return 1.f;
	}
	return FMath::Max(0.5f, 1.f - ItemFxStats(Items).MagicStackReduction * (float)Stacks);
}

void AKWHeroCharacter::OnItemHitDealt(AKWUnitBase* Target, const FKWDamageSpec& Spec, const FKWDamageEvent& Event)
{
	using namespace KWItemFx;
	if (!HasAuthority() || bDead || !Target || !Items || Spec.bSecondaryHit || Spec.bIsReflectedDamage || Spec.bDamageOverTime
		|| Target->GetTeam() == TeamId || Target->GetKind() == EKWUnitKind::Structure)
	{
		return;
	}
	const FKWItemStats& S = Items->GetItemStats();
	const bool bAlive = Target->IsTargetable();
	const bool bSkill = Spec.Slot != EKWSkillSlot::Basic;
	if (bAlive && Target->IsHero())
	{
		if (Spec.Type == EKWDamageType::Physical && S.ThrottleOnPhysical > 0.f)
		{
			Target->ApplyThrottle(S.ThrottleOnPhysical, ThrottleSeconds);
		}
		if (Spec.Type == EKWDamageType::Magical && bSkill && S.ThrottleOnMagic > 0.f)
		{
			Target->ApplyThrottle(S.ThrottleOnMagic, ThrottleSeconds);
		}
	}
	// Thermal Throttler: magical skill hits burn a share of the target's max HP.
	if (bAlive && bSkill && Spec.Type == EKWDamageType::Magical && S.OverheatPctMaxHp > 0.f)
	{
		float Total = Target->GetMaxHealth() * S.OverheatPctMaxHp;
		if (!Target->IsHero())
		{
			Total = FMath::Min(Total, OverheatNonHeroCap);
		}
		Target->ApplyDamageOverTime(EKWDotKind::Overheat, Total, OverheatSeconds, this, Spec.Slot);
	}
	// Combo Macro Pad: the charged basic attack.
	if (Spec.bBasicAttack && S.ChargedHitDamage > 0.f && HasChargedHit())
	{
		const float Now = GetStatusTime();
		ChargedHitEnd = 0.f;
		ChargedHitReadyTime = Now + ChargeLockout;
		if (bAlive)
		{
			FKWDamageSpec Bonus;
			Bonus.RawAmount = S.ChargedHitDamage;
			Bonus.Type = EKWDamageType::Pure;
			Bonus.Slot = EKWSkillSlot::Basic;
			Bonus.bSecondaryHit = true;
			UKWCombat::ApplyDamage(this, Target, Bonus);
		}
		GrantMoveSpeed(ChargeMoveSpeedPct, ChargeMoveSpeedSeconds);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_CritImpact"), Target->GetActorLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("A78BFA")), 0.8f, 80.f);
		}
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::OnItemSkillCast()
{
	if (!HasAuthority() || bDead || !Items || Items->GetItemStats().ChargedHitDamage <= 0.f)
	{
		return;
	}
	const float Now = GetStatusTime();
	if (Now >= ChargedHitReadyTime)
	{
		ChargedHitEnd = Now + KWItemFx::ChargeSeconds;
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::OnItemTakedown()
{
	if (!HasAuthority() || bDead || !Items)
	{
		return;
	}
	const float Cut = Items->GetItemStats().TakedownUltCut;
	if (Cut > 0.f)
	{
		ReduceCooldown(EKWSkillSlot::R, Cut);
		ReduceCooldown(EKWSkillSlot::F, Cut);
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::OnItemDamageTaken(const FKWDamageSpec& Spec, const FKWDamageEvent& Event)
{
	using namespace KWItemFx;
	if (!HasAuthority() || bDead || !Items)
	{
		return;
	}
	const FKWItemStats& S = Items->GetItemStats();
	const float Now = GetStatusTime();
	// Adaptive Voltage Regulator: each direct magical hit adds a stack (this hit was already reduced by the old stacks).
	if (S.MagicStackReduction > 0.f && Spec.Type == EKWDamageType::Magical && !Spec.bDamageOverTime)
	{
		RegulatorStacks = FMath::Min(RegulatorMaxStacks, GetRegulatorStacks() + 1);
		RegulatorEnd = Now + RegulatorSeconds;
	}
	// Thermal Failsafe: low HP -> shield + damage reduction, then a long cooldown (shown on the item slot).
	if (S.LowHpShield > 0.f && GetHealthPct() < FailsafeHpPct)
	{
		const int32 Slot = Items->FindReadyEffectSlot([](const FKWItemStats& St) { return St.LowHpShield; });
		if (Slot != INDEX_NONE)
		{
			Items->StartEffectCooldown(Slot, FailsafeCooldown);
			AddShield(S.LowHpShield, FailsafeShieldSeconds);
			FailsafeDrEnd = Now + FailsafeDrSeconds;
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				Events->SpawnVfx(TEXT("NS_Parry"), GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("FB923C")), 1.1f, GetUnitRadius() * 2.4f);
			}
			NotifyOwnerToast(NSLOCTEXT("KW", "FailsafeOn", "THERMAL FAILSAFE: shield up, 20% less damage"));
			UE_LOG(LogKachiWars, Display, TEXT("KWItemFx: %s Thermal Failsafe shield %.0f"), *GetDisplayName().ToString(), S.LowHpShield);
		}
	}
	ForceNetUpdate();
}

void AKWHeroCharacter::TickItemEffects(float DeltaSeconds)
{
	using namespace KWItemFx;
	if (!HasAuthority() || bDead || !Items)
	{
		return;
	}
	ItemEffectAccum += DeltaSeconds;
	if (ItemEffectAccum < 0.25f)
	{
		return;
	}
	ItemEffectAccum = 0.f;
	const FKWItemStats& S = Items->GetItemStats();
	if (S.AuraAttackSlow <= 0.f && S.AuraThrottle <= 0.f && S.AllyRescueShield <= 0.f)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}
	const FVector MyLoc = GetActorLocation();
	const float AuraRadSq = FMath::Square(KW_M(AuraRadiusM));
	const float RescueRadSq = FMath::Square(KW_M(RescueRadiusM));
	const double WorldNow = GetWorld()->GetTimeSeconds();
	for (AKWHeroCharacter* H : Events->GetHeroes())
	{
		if (!H || H->IsDead() || !H->IsTargetable())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(MyLoc, H->GetActorLocation());
		if (H->GetTeam() != TeamId)
		{
			// Sub-Ambient Chiller aura on enemy heroes.
			if (DistSq <= AuraRadSq)
			{
				if (S.AuraAttackSlow > 0.f) H->ApplyAttackSlow(S.AuraAttackSlow, AuraRefreshSeconds);
				if (S.AuraThrottle > 0.f) H->ApplyThrottle(S.AuraThrottle, AuraRefreshSeconds);
			}
			continue;
		}
		// Hot-Swap Battery: an ally (or this hero) in a fight drops below 30 % HP.
		if (S.AllyRescueShield > 0.f && DistSq <= RescueRadSq && H->GetHealthPct() < RescueHpPct && WorldNow - H->LastCombatTime <= RescueCombatWindow)
		{
			const int32 Slot = Items->FindReadyEffectSlot([](const FKWItemStats& St) { return St.AllyRescueShield; });
			if (Slot == INDEX_NONE)
			{
				break;
			}
			Items->StartEffectCooldown(Slot, RescueCooldown);
			H->AddShield(S.AllyRescueShield * (1.f + GetTotalHealPowerBonus()), RescueShieldSeconds);
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), H->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("34D399")), 1.0f, H->GetUnitRadius() * 2.4f);
			UE_LOG(LogKachiWars, Display, TEXT("KWItemFx: %s Hot-Swap Battery shields %s"), *GetDisplayName().ToString(), *H->GetDisplayName().ToString());
		}
	}
}

void AKWHeroCharacter::OnAttackSlowChanged()
{
	if (HasAuthority() && !bDead)
	{
		RecomputeStats();
	}
}

void AKWHeroCharacter::GetItemBadges(TArray<FStatusBadge>& Out) const
{
	const float Now = GetStatusTime();
	if (HasChargedHit())
	{
		Out.Add({ FString::Printf(TEXT("MACRO READY %.1fs"), ChargedHitEnd - Now), KWColors::Hex(TEXT("A78BFA")) });
	}
	if (const int32 Stacks = GetRegulatorStacks(); Stacks > 0)
	{
		Out.Add({ FString::Printf(TEXT("REGULATOR x%d"), Stacks), KWColors::Hex(TEXT("38BDF8")) });
	}
	if (Now < FailsafeDrEnd)
	{
		Out.Add({ FString::Printf(TEXT("FAILSAFE -20%% DMG %.1fs"), FailsafeDrEnd - Now), KWColors::Hex(TEXT("FB923C")) });
	}
}
