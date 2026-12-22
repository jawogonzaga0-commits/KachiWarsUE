// Kachi Wars - passives and timed buffs of the heroes of KWNewHeroes.cpp. Everything runs on the server unless noted.
#include "KWHeroCharacter.h"
#include "KWAttributeSet.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWGameplayTags.h"
#include "KWNewHeroes.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"

int32 AKWHeroCharacter::GetPassiveStacks() const
{
	return PassiveEnd <= 0.f || GetStatusTime() < PassiveEnd ? PassiveStacks : 0;
}

void AKWHeroCharacter::SetPassiveStacks(int32 Stacks, float Seconds)
{
	PassiveStacks = Stacks;
	PassiveEnd = Seconds > 0.f ? GetStatusTime() + Seconds : 0.f;
}

void AKWHeroCharacter::ResetPassive()
{
	PassiveStacks = 0;
	PassiveEnd = PassiveReadyTime = 0.f;
	ForcedCrits = 0;
	bPassiveEmpowered = false;
	FrostbiteHits.Reset();
	ChargedHitEnd = ChargedHitReadyTime = RegulatorEnd = FailsafeDrEnd = 0.f;
	RegulatorStacks = 0;
	RoyalOathArmor = 0.f;
	TeamArmorBonus = TeamArmorRemaining = 0.f;
	MoveSpeedBuffPct = MoveSpeedBuffRemaining = 0.f;
	AttackSpeedBuffPct = AttackSpeedBuffRemaining = 0.f;
	BurnAmpPct = BurnAmpRemaining = 0.f;
	// A hero that just spawned or swapped has to wait for its first ambush.
	LastDamageDealtTime = PrevDamageDealtTime = GetStatusTime();
}

float AKWHeroCharacter::GetPassiveDamageMultiplier(const AKWUnitBase* Target, const FKWDamageSpec& Spec) const
{
	using namespace KWPassive;
	float Mult = 1.f;
	switch (ClassDef.Passive)
	{
	case EKWHeroPassive::DragonSpirit:
		Mult += DragonPerStack * PassiveStacks;
		break;
	case EKWHeroPassive::SiegeShells:
		if (Target->GetKind() == EKWUnitKind::Structure) Mult += SiegeStructurePct;
		break;
	case EKWHeroPassive::Ambush:
		if (Target->IsHero() && !Spec.bDamageOverTime && !Spec.bSecondaryHit)
		{
			const float Last = LastDamageDealtFrame == GFrameCounter ? PrevDamageDealtTime : LastDamageDealtTime;
			if (GetStatusTime() - Last >= AmbushSeconds) Mult += AmbushBonus;
		}
		break;
	case EKWHeroPassive::IonCharge:
		if (bPassiveEmpowered && !Spec.bBasicAttack && !Spec.bDamageOverTime) Mult += IonBonus;
		break;
	case EKWHeroPassive::Kindle:
		if (!Spec.bDamageOverTime && Target->IsBurning()) Mult += KindleBonus;
		break;
	default: break;
	}
	return Mult;
}

float AKWHeroCharacter::GetPassiveLifesteal(const AKWUnitBase* Target) const
{
	if (ClassDef.Passive != EKWHeroPassive::BloodHarvest || !Target || !Target->IsHero())
	{
		return 0.f;
	}
	return GetHealthPct() < KWPassive::BloodHarvestLowHp ? KWPassive::BloodHarvestLowPct : KWPassive::BloodHarvestPct;
}

void AKWHeroCharacter::OnPassiveHitDealt(AKWUnitBase* Target, const FVector& TargetLocation, const FKWDamageSpec& Spec, const FKWDamageEvent& Event)
{
	using namespace KWPassive;
	const float Now = GetStatusTime();
	if (LastDamageDealtFrame != GFrameCounter)
	{
		PrevDamageDealtTime = LastDamageDealtTime;
		LastDamageDealtFrame = GFrameCounter;
	}
	LastDamageDealtTime = Now;
	if (Target->IsHero())
	{
		PrevDamageDealtTime = Now; // the ambush is used up
	}
	if (!Spec.bBasicAttack || bDead)
	{
		return;
	}
	const bool bUnit = Target->GetKind() != EKWUnitKind::Structure;
	const bool bAlive = Target->IsTargetable();
	switch (ClassDef.Passive)
	{
	case EKWHeroPassive::SiegeShells:
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			TArray<AKWUnitBase*> Splash;
			Events->QueryEnemies(TeamId, TargetLocation, KW_M(SiegeSplashRadius), Splash, true);
			for (AKWUnitBase* U : Splash)
			{
				if (U && U != Target && U->IsTargetable() && U->GetKind() != EKWUnitKind::Structure)
				{
					FKWDamageSpec S;
					S.RawAmount = Attributes->GetAttackDamage() * SiegeSplashPct;
					S.Type = EKWDamageType::Physical;
					S.Slot = EKWSkillSlot::Basic;
					S.bSecondaryHit = true;
					UKWCombat::ApplyDamage(this, U, S);
				}
			}
			Events->SpawnVfx(TEXT("NS_HitImpact"), TargetLocation, FRotator::ZeroRotator, KWColors::Hex(TEXT("F59E0B")), 1.3f, KW_M(SiegeSplashRadius) * 0.6f);
		}
		break;
	case EKWHeroPassive::HuntersRhythm:
	{
		const int32 Old = GetPassiveStacks();
		SetPassiveStacks(FMath::Min(RhythmMaxStacks, Old + 1), RhythmSeconds);
		if (PassiveStacks != Old) RecomputeStats();
		break;
	}
	case EKWHeroPassive::Frostbite:
		if (bUnit && bAlive)
		{
			Target->ApplySlow(FrostSlowPct, FrostSlowSeconds);
			if (Target->IsHero())
			{
				FFrostbiteRecord& Rec = FrostbiteHits.FindOrAdd(Target);
				Rec.Hits = FMath::Min(Rec.Hits + 1, FrostHits);
				if (Rec.Hits >= FrostHits && Now >= Rec.ReadyTime && !Target->GetAbilitySystemComponent()->HasMatchingGameplayTag(KWTags::Buff_Unstoppable))
				{
					Rec.Hits = 0;
					Rec.ReadyTime = Now + FrostFreezeCooldown;
					Target->ApplyStun(UKWCombat::CcDuration(FrostFreezeSeconds, Target->GetAttributes()->GetTenacity()), true);
				}
				SetPassiveStacks(Rec.Hits, 6.f);
			}
		}
		break;
	case EKWHeroPassive::FeralWounds:
		SetPassiveStacks(PassiveStacks + 1);
		if (PassiveStacks >= FeralHits)
		{
			SetPassiveStacks(0);
			if (bUnit && bAlive)
			{
				Target->ApplyDamageOverTime(EKWDotKind::Bleed, Attributes->GetAttackDamage() * FeralBleedPct, FeralBleedSeconds, this, EKWSkillSlot::Basic);
			}
		}
		break;
	case EKWHeroPassive::RavenCurse:
		if (bUnit && bAlive)
		{
			Target->ApplyResistShred(RavenShredPerHit, RavenShredMax, RavenSeconds);
			FKWDamageSpec S;
			S.RawAmount = CurInt * RavenIntPct;
			S.Type = EKWDamageType::Magical;
			S.Slot = EKWSkillSlot::Basic;
			S.bSecondaryHit = true;
			UKWCombat::ApplyDamage(this, Target, S);
		}
		break;
	default: break;
	}
}

void AKWHeroCharacter::OnPassiveDamaged(const FKWDamageEvent& Event)
{
	using namespace KWPassive;
	if (!HasAuthority() || bDead || ClassDef.Passive != EKWHeroPassive::ReactorCore || Event.bDamageOverTime || Event.Type == EKWDamageType::Heal
		|| !Event.Instigator || Event.Instigator->GetTeam() == TeamId || Event.bKilled || Event.Amount + Event.ShieldAbsorbed <= 0.f)
	{
		return;
	}
	SetPassiveStacks(FMath::Min(PassiveStacks + 1, ReactorHits));
	if (PassiveStacks >= ReactorHits && GetStatusTime() >= PassiveReadyTime)
	{
		SetPassiveStacks(0);
		PassiveReadyTime = GetStatusTime() + ReactorCooldown;
		AddShield(GetMaxHealth() * ReactorShieldPct, ReactorShieldSeconds);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_Parry"), GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("38BDF8")), 0.8f, GetUnitRadius() * 2.5f);
		}
	}
}

void AKWHeroCharacter::OnPassiveSkillCast(const FKWSkillDef& Skill)
{
	OnItemSkillCast();
	bPassiveEmpowered = false;
	if (ClassDef.Passive != EKWHeroPassive::IonCharge)
	{
		return;
	}
	if (PassiveStacks < KWPassive::IonCharges)
	{
		SetPassiveStacks(PassiveStacks + 1);
	}
	else if (Skill.BaseDamage > 0.f)
	{
		SetPassiveStacks(0);
		bPassiveEmpowered = true;
	}
}

void AKWHeroCharacter::OnPassiveSkillHit(AKWUnitBase* Target, const FKWSkillDef& Skill, float RawDamage)
{
	if (ClassDef.Passive == EKWHeroPassive::Kindle && Target)
	{
		Target->ApplyDamageOverTime(EKWDotKind::Burn, RawDamage * KWPassive::KindleBurnPct, KWPassive::KindleSeconds, this, Skill.Slot);
	}
}

void AKWHeroCharacter::OnPassiveSkillResolved(const FKWSkillDef& Skill, int32 EnemiesHit)
{
	if (ClassDef.Passive == EKWHeroPassive::Starlight && EnemiesHit >= KWPassive::StarlightEnemies)
	{
		RestoreMana(GetManaCost(Skill.Slot) * KWPassive::StarlightManaPct);
		ReduceCooldownSeconds(Skill.Slot, KWPassive::StarlightCooldown);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_LevelUp"), GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("FDE68A")), 0.45f, GetUnitRadius() * 1.6f);
		}
	}
}

void AKWHeroCharacter::OnPassiveAllyHealed(AKWHeroCharacter* Ally, float Amount)
{
	if (ClassDef.Passive == EKWHeroPassive::SpiritBond && Ally && Ally != this)
	{
		Ally->AddShield(Amount * KWPassive::SpiritBondShieldPct, KWPassive::SpiritBondSeconds);
	}
}

void AKWHeroCharacter::OnTakedown()
{
	OnItemTakedown();
	if (HasAuthority() && !bDead && ClassDef.Passive == EKWHeroPassive::DragonSpirit)
	{
		SetPassiveStacks(FMath::Min(PassiveStacks + 1, KWPassive::DragonMaxStacks));
	}
}

bool AKWHeroCharacter::ConsumeForcedCrit()
{
	bool bCrit = false;
	if (ClassDef.Passive == EKWHeroPassive::LuckyRound)
	{
		SetPassiveStacks(PassiveStacks + 1);
		if (PassiveStacks >= KWPassive::LuckyHits)
		{
			SetPassiveStacks(0);
			bCrit = true;
		}
	}
	if (!bCrit && ForcedCrits > 0)
	{
		--ForcedCrits;
		bCrit = true;
	}
	return bCrit;
}

// =====================================================================================================================
// Timed buffs
// =====================================================================================================================

void AKWHeroCharacter::GrantMoveSpeed(float Pct, float Seconds)
{
	if (!bDead && Pct > 0.f && Seconds > 0.f)
	{
		MoveSpeedBuffPct = FMath::Max(MoveSpeedBuffPct, Pct);
		MoveSpeedBuffRemaining = FMath::Max(MoveSpeedBuffRemaining, Seconds);
		RecomputeStats();
	}
}

void AKWHeroCharacter::GrantAttackSpeed(float Pct, float Seconds)
{
	if (!bDead && Pct > 0.f && Seconds > 0.f)
	{
		AttackSpeedBuffPct = FMath::Max(AttackSpeedBuffPct, Pct);
		AttackSpeedBuffRemaining = FMath::Max(AttackSpeedBuffRemaining, Seconds);
		RecomputeStats();
	}
}

void AKWHeroCharacter::GrantBurnAmp(float Pct, float Seconds)
{
	if (!bDead && Pct > 0.f && Seconds > 0.f)
	{
		BurnAmpPct = FMath::Max(BurnAmpPct, Pct);
		BurnAmpRemaining = FMath::Max(BurnAmpRemaining, Seconds);
	}
}

void AKWHeroCharacter::GrantTeamArmor(float Bonus, float Seconds)
{
	if (bDead || Bonus <= 0.f || Seconds <= 0.f)
	{
		return;
	}
	TeamArmorBonus = FMath::Max(TeamArmorBonus, Bonus);
	TeamArmorRemaining = FMath::Max(TeamArmorRemaining, Seconds);
	RecomputeStats();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Shield"), GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("60A5FA")), GetVfxBodyScale() * 1.1f, GetUnitRadius() * 1.9f, nullptr, Seconds);
	}
}

float AKWHeroCharacter::GetPassiveAttackSpeed() const
{
	const float Stacks = ClassDef.Passive == EKWHeroPassive::HuntersRhythm ? KWPassive::RhythmPerStack * GetPassiveStacks() : 0.f;
	return Stacks + AttackSpeedBuffPct;
}

bool AKWHeroCharacter::UpdatePassive(float DeltaSeconds)
{
	bool bStats = false;
	auto Run = [&](float& Remaining, float& Value)
	{
		if (Remaining > 0.f)
		{
			Remaining -= DeltaSeconds;
			if (Remaining <= 0.f)
			{
				Remaining = Value = 0.f;
				bStats = true;
			}
		}
	};
	Run(TeamArmorRemaining, TeamArmorBonus);
	Run(MoveSpeedBuffRemaining, MoveSpeedBuffPct);
	Run(AttackSpeedBuffRemaining, AttackSpeedBuffPct);
	Run(BurnAmpRemaining, BurnAmpPct);
	if (PassiveStacks > 0 && PassiveEnd > 0.f && GetStatusTime() >= PassiveEnd)
	{
		SetPassiveStacks(0);
		bStats = true;
	}
	return bStats;
}

void AKWHeroCharacter::OnSlowChanged()
{
	RecomputeStats();
}

void AKWHeroCharacter::ReduceCooldownSeconds(EKWSkillSlot Slot, float Seconds)
{
	const int32 I = (int32)Slot;
	if (GetCooldownRemaining(Slot) > 0.f && CooldownEnd.IsValidIndex(I))
	{
		CooldownEnd[I] -= Seconds;
	}
}

void AKWHeroCharacter::GetBuffBadges(TArray<FStatusBadge>& Out) const
{
	using namespace KWPassive;
	const int32 Stacks = GetPassiveStacks();
	const FString Name = ClassDef.PassiveName.ToString().ToUpper();
	auto Counter = [&](int32 Max)
	{
		if (Stacks > 0) Out.Add({ FString::Printf(TEXT("%s %d/%d"), *Name, Stacks, Max), ClassDef.Color });
	};
	switch (ClassDef.Passive)
	{
	case EKWHeroPassive::ReactorCore: Counter(ReactorHits); break;
	case EKWHeroPassive::HuntersRhythm: Counter(RhythmMaxStacks); break;
	case EKWHeroPassive::Frostbite: Counter(FrostHits); break;
	case EKWHeroPassive::FeralWounds: Counter(FeralHits); break;
	case EKWHeroPassive::LuckyRound: Counter(LuckyHits); break;
	case EKWHeroPassive::IonCharge: Counter(IonCharges); break;
	case EKWHeroPassive::DragonSpirit:
		if (Stacks > 0) Out.Add({ FString::Printf(TEXT("%s +%s"), *Name, *KWNewHeroes::Pct(DragonPerStack * Stacks)), ClassDef.Color });
		break;
	case EKWHeroPassive::BloodHarvest:
		if (GetHealthPct() < BloodHarvestLowHp) Out.Add({ FString::Printf(TEXT("%s %s"), *Name, *KWNewHeroes::Pct(BloodHarvestLowPct)), ClassDef.Color });
		break;
	default: break;
	}
	if (TeamArmorRemaining > 0.f) Out.Add({ FString::Printf(TEXT("DEF +%d %.1fs"), FMath::RoundToInt(TeamArmorBonus), TeamArmorRemaining), KWColors::Hex(TEXT("60A5FA")) });
	if (MoveSpeedBuffRemaining > 0.f) Out.Add({ FString::Printf(TEXT("SPEED +%d%% %.1fs"), FMath::RoundToInt(MoveSpeedBuffPct * 100.f), MoveSpeedBuffRemaining), KWColors::Hex(TEXT("86EFAC")) });
	if (BurnAmpRemaining > 0.f) Out.Add({ FString::Printf(TEXT("BURN +%d%% %.1fs"), FMath::RoundToInt(BurnAmpPct * 100.f), BurnAmpRemaining), KWColors::Hex(TEXT("FB923C")) });
	if (AttackSpeedBuffRemaining > 0.f) Out.Add({ FString::Printf(TEXT("ATK SPEED %.1fs"), AttackSpeedBuffRemaining), KWColors::Hex(TEXT("FCA5A5")) });
	if (ForcedCrits > 0) Out.Add({ FString::Printf(TEXT("CRIT x%d"), ForcedCrits), KWColors::Hex(TEXT("FACC15")) });
	GetItemBadges(Out);
}
