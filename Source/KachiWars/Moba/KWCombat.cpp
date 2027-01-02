#include "KWCombat.h"
#include "KWUnitBase.h"
#include "KWHeroCharacter.h"
#include "KWItemComponent.h"
#include "KWHeroData.h"
#include "KWAttributeSet.h"
#include "KWGameplayTags.h"
#include "KWEventsSubsystem.h"
#include "KWDefenseTower.h"
#include "KWStructures.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

FBox2D UKWCombat::ArenaBounds(FVector2D(-5400.f, -3800.f), FVector2D(5400.f, 3800.f));

namespace
{
	float PrdExpectedProbability(float C)
	{
		double SumN = 0.0;
		double ProbFailSoFar = 1.0;
		const int32 MaxN = FMath::CeilToInt(1.0 / FMath::Max(C, 1e-6f));
		for (int32 N = 1; N <= MaxN; ++N)
		{
			const double PHit = FMath::Min(1.0, (double)C * N);
			SumN += N * ProbFailSoFar * PHit;
			ProbFailSoFar *= 1.0 - PHit;
			if (ProbFailSoFar <= 1e-12)
			{
				break;
			}
		}
		return (float)(1.0 / FMath::Max(SumN, 1.0));
	}
}

float UKWCombat::ArmorMultiplier(float Armor)
{
	// Dota 2: each point adds 6 % effective health; negative armor amplifies, approaching 2x.
	return 1.f - (0.06f * Armor) / (1.f + 0.06f * FMath::Abs(Armor));
}

float UKWCombat::PrdC(float P)
{
	P = FMath::Clamp(P, 0.f, 1.f);
	if (P <= 0.f) return 0.f;
	if (P >= 1.f) return 1.f;
	static float Cache[1001];
	static bool bInit = false;
	if (!bInit)
	{
		for (float& V : Cache) V = -1.f;
		bInit = true;
	}
	const int32 Key = FMath::RoundToInt(P * 1000.f);
	if (Cache[Key] >= 0.f)
	{
		return Cache[Key];
	}
	float Lo = 0.f, Hi = P;
	for (int32 i = 0; i < 24; ++i)
	{
		const float Mid = 0.5f * (Lo + Hi);
		if (PrdExpectedProbability(Mid) < P) Lo = Mid; else Hi = Mid;
	}
	Cache[Key] = 0.5f * (Lo + Hi);
	return Cache[Key];
}

bool UKWCombat::RollPrd(float P, int32& Misses)
{
	P = FMath::Clamp(P, 0.f, 1.f);
	if (P <= 0.f) return false;
	if (P >= 1.f) { Misses = 0; return true; }
	const float Chance = FMath::Min(1.f, PrdC(P) * (Misses + 1));
	const bool bHit = FMath::FRand() < Chance;
	Misses = bHit ? 0 : Misses + 1;
	return bHit;
}

float UKWCombat::CcDuration(float BaseSeconds, float Tenacity)
{
	if (BaseSeconds <= 0.f) return 0.f;
	const float Ten = FMath::Clamp(Tenacity, 0.f, 0.65f);
	return FMath::Max(FMath::Min(BaseSeconds, 0.2f), BaseSeconds * (1.f - Ten));
}

float UKWCombat::CombineCdr(std::initializer_list<float> Sources)
{
	float Keep = 1.f;
	for (float S : Sources) Keep *= 1.f - FMath::Clamp(S, 0.f, 1.f);
	return FMath::Min(0.45f, 1.f - Keep);
}

FLinearColor UKWCombat::PopupColor(EKWDamageType Type, bool bCrit)
{
	if (bCrit) return KWColors::Hex(TEXT("FFC83D"));
	switch (Type)
	{
	case EKWDamageType::Magical: return KWColors::Hex(TEXT("00E5FF"));
	case EKWDamageType::Pure: return KWColors::Hex(TEXT("E879F9"));
	case EKWDamageType::Siege: return KWColors::Hex(TEXT("F59E0B"));
	case EKWDamageType::Heal: return KWColors::Hex(TEXT("34D399"));
	default: return FLinearColor::White;
	}
}

float UKWCombat::GetCreepLifestealMultiplier(const AKWUnitBase* Target, bool bIsSpellLifesteal)
{
	if (!Target)
	{
		return 1.f;
	}
	const EKWUnitKind Kind = Target->GetKind();
	// Dota 2 creep sustain tax: cut basic-attack lifesteal by 40% (0.60x) and spell lifesteal by 80% (0.20x) against creeps/minions.
	if (Kind == EKWUnitKind::Minion || Kind == EKWUnitKind::Neutral)
	{
		return bIsSpellLifesteal ? 0.20f : 0.60f;
	}
	return 1.f;
}

bool UKWCombat::CheckWallSlam(const AKWUnitBase* Target, const FVector& Dir2D, float DistCm, float& OutTravel)
{
	AActor* Ignored = nullptr;
	FVector Impact;
	return CheckWallSlam(Target, Dir2D, DistCm, OutTravel, Ignored, Impact);
}

bool UKWCombat::CheckWallSlam(const AKWUnitBase* Target, const FVector& Dir2D, float DistCm, float& OutTravel, AActor*& OutHitActor, FVector& OutImpact)
{
	OutHitActor = nullptr;
	OutImpact = Target ? Target->GetActorLocation() : FVector::ZeroVector;
	OutTravel = DistCm;
	if (!Target || DistCm <= 1.f || Dir2D.IsNearlyZero())
	{
		return false;
	}
	UWorld* World = Target->GetWorld();
	const FVector Dir = Dir2D.GetSafeNormal2D();
	const float Radius = FMath::Max(20.f, Target->GetUnitRadius() * 0.8f);
	// Sweep above step height so dais edges / ramps never count as walls.
	const FVector Start = Target->GetActorLocation() + FVector(0, 0, 40.f);
	const FVector End = Start + Dir * DistCm;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KWWallSlam), false, Target);
	// Structure capsules are WorldDynamic (so the core blocks heroes) but never were walls: towers / hidden cores do not even
	// block units. Pillar meshes (BlockAll) still count.
	if (World)
	{
		for (TActorIterator<AKWStructureBase> It(World); It; ++It)
		{
			Params.AddIgnoredComponent(It->GetCapsuleComponent());
		}
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FHitResult Hit;
	bool bSlam = false;
	if (World && World->SweepSingleByObjectType(Hit, Start, End, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Radius), Params))
	{
		if (!Hit.bStartPenetrating && FMath::Abs(Hit.ImpactNormal.Z) < 0.5f)
		{
			OutTravel = FMath::Max(0.f, Hit.Distance - 5.f);
			OutHitActor = Hit.GetActor();
			OutImpact = Hit.ImpactPoint;
			bSlam = true;
		}
	}
	// Arena edge
	const FVector2D EndP(Start.X + Dir.X * OutTravel, Start.Y + Dir.Y * OutTravel);
	const FBox2D Inner(ArenaBounds.Min + FVector2D(Radius), ArenaBounds.Max - FVector2D(Radius));
	if (!Inner.IsInside(EndP))
	{
		// travel until the bound
		float T = OutTravel;
		const FVector2D S(Start.X, Start.Y);
		if (Dir.X > KINDA_SMALL_NUMBER) T = FMath::Min(T, (Inner.Max.X - S.X) / Dir.X);
		if (Dir.X < -KINDA_SMALL_NUMBER) T = FMath::Min(T, (Inner.Min.X - S.X) / Dir.X);
		if (Dir.Y > KINDA_SMALL_NUMBER) T = FMath::Min(T, (Inner.Max.Y - S.Y) / Dir.Y);
		if (Dir.Y < -KINDA_SMALL_NUMBER) T = FMath::Min(T, (Inner.Min.Y - S.Y) / Dir.Y);
		OutTravel = FMath::Max(0.f, T);
		OutHitActor = nullptr;
		OutImpact = FVector(S.X + Dir.X * OutTravel, S.Y + Dir.Y * OutTravel, Start.Z);
		bSlam = true;
	}
	return bSlam;
}

FKWDamageEvent UKWCombat::ApplyDamage(AKWUnitBase* Source, AKWUnitBase* Target, const FKWDamageSpec& Spec)
{
	FKWDamageEvent Ev;
	Ev.Instigator = Source;
	Ev.Target = Target;
	Ev.Type = Spec.Type;
	Ev.Slot = Spec.Slot;
	Ev.bDamageOverTime = Spec.bDamageOverTime || Spec.bSecondaryHit;
	const bool bTick = Spec.bDamageOverTime;
	if (!Target || !Target->IsTargetable() || !Target->CanBeDamagedBy(Spec.Type) || Spec.RawAmount <= 0.f)
	{
		return Ev;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Target);
	UAbilitySystemComponent* TASC = Target->GetAbilitySystemComponent();
	UKWAttributeSet* TA = Target->GetAttributes();
	Ev.Location = Target->GetPopupLocation();
	AKWHeroCharacter* SourceHero = Cast<AKWHeroCharacter>(Source);
	AKWHeroCharacter* TargetHero = Cast<AKWHeroCharacter>(Target);

	// Who-hits-whom record for every enemy source (bosses, camps, minions, towers too): bots defend allies with it.
	if (!bTick && Source && Source != Target && Source->GetTeam() != Target->GetTeam() && Spec.Type != EKWDamageType::Heal)
	{
		Target->RecordAttacker(Source);
	}
	// Alert allied defense towers immediately whenever an enemy hero attacks an allied hero (including shielded/parried hits).
	if (!bTick && SourceHero && TargetHero && SourceHero != TargetHero && SourceHero->GetTeam() != TargetHero->GetTeam())
	{
		AKWDefenseTower::NotifyHeroDamagedByHero(TargetHero->GetWorld(), SourceHero, TargetHero);
	}

	// Battle visibility: attacking or clashing in battle reveals combatants out of Stealth Grass & near Fog edges.
	if (!bTick && Source && Source != Target && Source->GetTeam() != Target->GetTeam())
	{
		if (SourceHero)
		{
			SourceHero->EndInvisibility();
		}
		Source->NotifyBattleReveal(2.5f);
		if (Target->IsHero())
		{
			Target->NotifyBattleReveal(1.25f);
		}
	}

	auto Broadcast = [&]()
	{
		if (Events)
		{
			Events->BroadcastDamage(Ev);
		}
	};

	// A burn, bleed or poison tick cannot be dodged, blocked or parried, it just does nothing while the target is untouchable.
	if (bTick && (TASC->HasMatchingGameplayTag(KWTags::State_IFrames) || TASC->HasMatchingGameplayTag(KWTags::State_Invulnerable)))
	{
		return Ev;
	}
	// 1. Flash-step i-frames
	if (TASC->HasMatchingGameplayTag(KWTags::State_IFrames))
	{
		Ev.bDodged = true;
		Ev.PopupText = NSLOCTEXT("KW", "Dodge", "DODGE");
		Ev.PopupColor = KWColors::Hex(TEXT("94A3B8"));
		Broadcast();
		return Ev;
	}
	// 2. Invulnerable / stasis
	if (TASC->HasMatchingGameplayTag(KWTags::State_Invulnerable))
	{
		Ev.PopupText = NSLOCTEXT("KW", "Immune", "IMMUNE");
		Ev.PopupColor = KWColors::Hex(TEXT("94A3B8"));
		Broadcast();
		return Ev;
	}
	// 3. Perfect parry / guard
	float PostMitigationMult = 1.f;
	if (!bTick && TASC->HasMatchingGameplayTag(KWTags::State_PerfectParry))
	{
		Ev.bParried = true;
		Ev.PopupText = NSLOCTEXT("KW", "Parry", "PARRY!");
		Ev.PopupColor = KWColors::Hex(TEXT("FACC15"));
		if (TargetHero)
		{
			TargetHero->OnPerfectParry(Source);
		}
		if (Source && Source != Target && Source->IsTargetable())
		{
			Source->ApplyStun(0.8f);
		}
		Broadcast();
		return Ev;
	}
	if (!Spec.bIgnoreReductions && TASC->HasMatchingGameplayTag(KWTags::State_Guarding))
	{
		Ev.bGuarded = true;
		PostMitigationMult *= 0.4f;
	}
	// Tank Item Active — Fortress Mode: 35% Damage Reduction while Unstoppable Fortress Stance is active.
	if (!Spec.bIgnoreReductions && TargetHero && TargetHero->HasFortressStance())
	{
		PostMitigationMult *= 0.65f;
	}
	// Thermal Failsafe: 20 % less damage for 3 s after it triggers.
	if (!Spec.bIgnoreReductions && TargetHero)
	{
		PostMitigationMult *= TargetHero->GetFailsafeDamageMult();
	}
	// Tower No-Minion Backdoor Fortification: 70% reduced damage taken from all sources when no live enemy minions are nearby.
	if (const AKWDefenseTower* TargetTower = Cast<AKWDefenseTower>(Target))
	{
		if (TargetTower->IsFortifiedNoMinions())
		{
			PostMitigationMult *= (1.f - FMath::Clamp(TargetTower->NoMinionDamageReductionPct, 0.f, 0.95f));
		}
	}

	float Amount = Spec.RawAmount;

	if (Spec.bBasicAttack && SourceHero && !TargetHero)
	{
		Amount *= SourceHero->NonHeroAttackScale;
	}

	// 5. Crit (PRD, basic attacks)
	if (Spec.bBasicAttack && Source && Source->GetAttributes())
	{
		const UKWAttributeSet* SA = Source->GetAttributes();
		if (Spec.bForceCrit || RollPrd(SA->GetCritChance(), Source->PrdCritMisses))
		{
			Ev.bCrit = true;
			Amount *= FMath::Max(1.75f, SA->GetCritMultiplier());
		}
	}

	// 7. Pre-mitigation
	if (Spec.Type == EKWDamageType::Siege && Target->IsHero())
	{
		Amount *= 0.75f;
	}
	else if (Spec.Type == EKWDamageType::Siege && Target->GetKind() == EKWUnitKind::Structure)
	{
		// Siege creeps deal heavy bonus damage (2.5x) to Defense Towers & Cores to break brawl stalemates.
		Amount *= 2.5f;
	}
	if (!bTick && SourceHero && Spec.Slot == EKWSkillSlot::F && SourceHero->IsLimitBreakActive())
	{
		Amount *= 1.30f;
	}
	// Kachi Brutus Passive — Executioner's Bloodlust: +15% bonus execute damage (+25% on D/R) vs targets below 40% HP!
	if (SourceHero && SourceHero->GetClassDef().Id == TEXT("brutus")
		&& Target->GetKind() != EKWUnitKind::Structure && Target->GetHealthPct() <= 0.40f)
	{
		const float ExecMult = (Spec.Slot == EKWSkillSlot::D || Spec.Slot == EKWSkillSlot::R) ? 1.25f : 1.15f;
		Amount *= ExecMult;
	}

	// Skill bonuses against weak or controlled targets, hero passives and marks (KWNewHeroes.cpp)
	if (Spec.ExecuteBonusPct > 0.f && Target->GetKind() != EKWUnitKind::Structure && Target->GetHealthPct() < Spec.ExecuteHpPct)
	{
		Amount *= 1.f + Spec.ExecuteBonusPct;
	}
	if (Spec.ControlledBonusPct > 0.f && Target->IsControlled())
	{
		Amount *= 1.f + Spec.ControlledBonusPct;
	}
	if (SourceHero && SourceHero != Target && !Spec.bIsReflectedDamage)
	{
		Amount *= SourceHero->GetPassiveDamageMultiplier(Target, Spec);
		if (!bTick && !Spec.bSecondaryHit)
		{
			Amount *= Target->ConsumeMark();
		}
	}

	// Wall slam (+15 % damage, 1.0 s stun)
	const bool bCanBeDisplaced = Target->GetKind() == EKWUnitKind::Hero || Target->GetKind() == EKWUnitKind::Minion || Target->GetKind() == EKWUnitKind::Neutral;
	FVector KnockDir = FVector::ZeroVector;
	float KnockTravel = 0.f;
	AKWPillar* SlamPillar = nullptr;
	if (Spec.Knockback > 0.f && bCanBeDisplaced)
	{
		KnockDir = (Target->GetActorLocation() - Spec.KnockOrigin).GetSafeNormal2D();
		if (KnockDir.IsNearlyZero() && Source)
		{
			KnockDir = Source->GetActorForwardVector().GetSafeNormal2D();
		}
		AActor* SlamActor = nullptr;
		FVector SlamPoint;
		if (CheckWallSlam(Target, KnockDir, KW_M(Spec.Knockback) * Target->GetKnockbackScale(), KnockTravel, SlamActor, SlamPoint))
		{
			Ev.bWallSlam = true;
			Ev.PopupText = NSLOCTEXT("KW", "WallSlam", "WALL SLAM!");
			Amount *= 1.15f;
			SlamPillar = Cast<AKWPillar>(SlamActor);
			if (Events)
			{
				Events->SpawnVfx(TEXT("NS_CritImpact"), SlamPoint, KnockDir.Rotation(), KWColors::Hex(TEXT("FFC83D")), 1.2f, 120.f);
			}
		}
	}

	// 11. Mitigation (with optional fractional defense penetration + stacking Defense Break on positive Armor / Magic Resist)
	const float DefBreak = Target->GetDefenseBreakPct();
	// Item penetration (Chassis-Breaker Toolkit / Root Access Key): the hero's strongest item, combined with the skill's own.
	float ItemPen = 0.f;
	if (SourceHero && !Spec.bIsReflectedDamage)
	{
		ItemPen = Spec.Type == EKWDamageType::Magical ? SourceHero->GetItemMagicPen()
			: (Spec.Type == EKWDamageType::Physical || Spec.Type == EKWDamageType::Siege) ? SourceHero->GetItemArmorPen() : 0.f;
	}
	const float Pen = FMath::Clamp(1.f - (1.f - FMath::Clamp(Spec.ArmorPenPct, 0.f, 1.f)) * (1.f - DefBreak) * (1.f - FMath::Clamp(ItemPen, 0.f, 0.5f)), 0.f, 1.f);
	switch (Spec.Type)
	{
	case EKWDamageType::Physical:
	case EKWDamageType::Siege:
	{
		const bool bFromCreep = Source && (Source->GetKind() == EKWUnitKind::Minion || Source->GetKind() == EKWUnitKind::Neutral);
		const float RawArmor = TA->GetArmor() + (TargetHero && bFromCreep ? TargetHero->CreepArmorBonus : 0.f) - Target->GetArmorShred();
		const float EffArmor = RawArmor > 0.f ? RawArmor * (1.f - Pen) : RawArmor;
		Amount *= ArmorMultiplier(EffArmor);
		if (TargetHero)
		{
			Amount *= 1.f - TargetHero->GetPhysicalReduction();	// Titanium Blast Plate
		}
		break;
	}
	case EKWDamageType::Magical:
	{
		if (TargetHero && TargetHero->HasDivineDefense())
		{
			// Seraphina Ult +9999 Team Defense protects against both Physical and Magical damage for 3 seconds.
			const float EffDivDef = TargetHero->GetDivineDefenseBonus() * (1.f - Pen);
			Amount *= ArmorMultiplier(EffDivDef);
		}
		else
		{
			const float RawMR = FMath::Clamp(TA->GetMagicResist() - Target->GetResistShred(), 0.f, 0.8f);
			Amount *= 1.f - RawMR * (1.f - Pen);
			if (TargetHero && TargetHero->GetSeraphinaDefStacks() > 0)
			{
				Amount /= (1.f + 0.03f * (float)TargetHero->GetSeraphinaDefStacks());
			}
			if (TargetHero)
			{
				Amount *= TargetHero->GetMagicStackMultiplier(); // Adaptive Voltage Regulator
			}
		}
		break;
	}
	default:
		break; // pure
	}
	// Tower shots also burn a share of the hero's current HP (30%, +10 points per consecutive shot on the same hero);
	// armor does not reduce that part (guard and Fortress do).
	if (const AKWDefenseTower* SrcTower = TargetHero ? Cast<AKWDefenseTower>(Source) : nullptr)
	{
		Amount += SrcTower->GetHeroHpShare(TargetHero) * FMath::Max(0.f, TA->GetHealth());
	}
	Amount *= PostMitigationMult;
	Amount = FMath::Max(0.f, Amount);
	// No one-hit kills between heroes: a single hit is limited to a share of the target's full health.
	if (!bTick && SourceHero && TargetHero && SourceHero != TargetHero)
	{
		Amount = FMath::Min(Amount, TA->GetMaxHealth() * UKWHeroData::MaxHeroHitPct(Spec.Slot));
	}

	// 12. Shield (Arcane Firewall soaks magical damage before the normal shield)
	if (TargetHero && Spec.Type == EKWDamageType::Magical && Amount > 0.f)
	{
		Ev.ShieldAbsorbed = TargetHero->AbsorbMagicDamage(Amount);
		Amount -= Ev.ShieldAbsorbed;
	}
	const float Shield = TA->GetShield();
	if (Shield > 0.f && Amount > 0.f)
	{
		const float Absorbed = FMath::Min(Shield, Amount);
		TASC->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), Shield - Absorbed);
		Amount -= Absorbed;
		Ev.ShieldAbsorbed += Absorbed;
	}

	// Health (Kachi Seraphina Passive — Divine Grace: 1-hit or fatal attack leaves 1 HP + 20% regen surge for 3s)
	const float OldHealth = TA->GetHealth();
	float NewHealth = FMath::Max(0.f, OldHealth - Amount);
	// Blue Screen Exploit: a direct hit that leaves an enemy hero below the line shuts it down. Untouchable heroes never got here;
	// Seraphina's 1 HP save (below) and the Aegis revive (Die) still apply.
	if (!bTick && !Spec.bIsReflectedDamage && SourceHero && TargetHero && SourceHero != TargetHero && SourceHero->GetTeam() != TargetHero->GetTeam()
		&& NewHealth > 0.f && Amount > 0.f)
	{
		const float ExecPct = SourceHero->GetItemExecutePct();
		if (ExecPct > 0.f && NewHealth <= TA->GetMaxHealth() * ExecPct)
		{
			NewHealth = 0.f;
			Amount = OldHealth;
			Ev.PopupText = NSLOCTEXT("KW", "BlueScreen", "BLUE SCREEN!");
			Ev.PopupColor = KWColors::Hex(TEXT("3B82F6"));
		}
	}
	bool bDivineGraceSaved = false;
	if (TargetHero && TargetHero->GetClassDef().Id == TEXT("seraphina") && NewHealth <= 0.f)
	{
		if (TargetHero->IsSeraphinaFatalGraceActive())
		{
			NewHealth = 1.f;
			bDivineGraceSaved = true;
		}
		else if (TargetHero->CanTriggerSeraphinaFatalSurvive())
		{
			NewHealth = 1.f;
			bDivineGraceSaved = true;
			Ev.PopupText = NSLOCTEXT("KW", "DivineGrace", "DIVINE GRACE! 1 HP");
			Ev.PopupColor = KWColors::Hex(TEXT("FFE27A"));
			TargetHero->TriggerSeraphinaFatalSurvive();
		}
	}
	Target->SetHealth(NewHealth);
	Ev.Amount = FMath::Max(0.f, OldHealth - NewHealth);
	Ev.bKilled = NewHealth <= 0.f;
	if (TargetHero && !Ev.bKilled && Ev.Amount > 0.f && TargetHero->CanTriggerBlazeEmber())
	{
		TargetHero->TriggerBlazeEmber();
	}
	if (!bDivineGraceSaved)
	{
		if (!Ev.bParried && !bTick && Ev.PopupText.IsEmpty() && Ev.bGuarded)
		{
			Ev.PopupText = NSLOCTEXT("KW", "Guard", "GUARD");
		}
		Ev.PopupColor = Ev.bGuarded ? KWColors::Hex(TEXT("94A3B8")) : PopupColor(Spec.Type, Ev.bCrit);
	}

	// 14. Limit Break gains + creep-taxed lifesteal + Brutus Bloodlust + bookkeeping
	const float Dealt = Ev.Amount + Ev.ShieldAbsorbed;
	if (!Spec.bIsReflectedDamage && !bTick && SourceHero && SourceHero->GetAttributes() && Ev.Amount > 0.f && Target->GetKind() != EKWUnitKind::Structure)
	{
		const UKWAttributeSet* SA = SourceHero->GetAttributes();
		const bool bSpellDamage = Spec.Type == EKWDamageType::Magical || Spec.Type == EKWDamageType::Pure;
		float RawRate = bSpellDamage ? SA->GetSpellLifesteal() : SA->GetLifesteal();
		if (SourceHero->GetClassDef().Id == TEXT("brutus") && Target->IsHero())
		{
			RawRate += 0.08f; // Executioner's Bloodlust: 8% hero-damage siphon
		}
		RawRate += SourceHero->GetPassiveLifesteal(Target);
		if (SourceHero->IsBlazeEmberLow())
		{
			RawRate += AKWHeroCharacter::BlazeEmberLifesteal;
		}
		if (RawRate > 0.f)
		{
			const float CreepMult = GetCreepLifestealMultiplier(Target, bSpellDamage);
			const float HealAmt = Ev.Amount * RawRate * CreepMult;
			if (HealAmt >= 1.f)
			{
				SourceHero->Heal(HealAmt, SourceHero, false);
			}
		}
	}
	if (SourceHero)
	{
		SourceHero->AddLimitBreakFromDamage(Dealt, true);
		if (TargetHero)
		{
			SourceHero->HeroDamageDealt += Dealt;
		}
		Target->RecordDamager(SourceHero);
	}
	if (TargetHero)
	{
		TargetHero->AddLimitBreakFromDamage(Dealt, false);
		TargetHero->DamageTaken += Dealt;
	}

	Broadcast();
	Target->OnDamaged(Ev);

	// Tank Item Passive — Thornmail Reflection: reflects a percentage of incoming Physical / Basic damage back to attackers as Magical damage.
	if (!Spec.bIsReflectedDamage && !Ev.bDamageOverTime && TargetHero && !TargetHero->IsDead()
		&& Source && Source != Target && Source->GetTeam() != Target->GetTeam()
		&& Source->IsTargetable() && Source->GetKind() != EKWUnitKind::Structure
		&& (Spec.bBasicAttack || Spec.Type == EKWDamageType::Physical))
	{
		if (Spec.bBasicAttack && TargetHero->GetItems())
		{
			const float SlowPct = TargetHero->GetItems()->GetItemStats().AttackerSlow;
			if (SlowPct > 0.f)
			{
				Source->ApplySlow(SlowPct, 1.f); // Thornmail T2+: basic attackers are slowed
			}
		}
		const float ReflectPct = TargetHero->GetDamageReflectPct();
		if (ReflectPct > 0.f)
		{
			const float ArmorBonus = TargetHero->GetAttributes() ? TargetHero->GetAttributes()->GetArmor() * 0.55f : 0.f;
			const float ReflectAmt = Spec.RawAmount * ReflectPct + ArmorBonus;
			if (ReflectAmt >= 5.f)
			{
				FKWDamageSpec ThornSpec;
				ThornSpec.RawAmount = ReflectAmt;
				ThornSpec.Type = EKWDamageType::Magical;
				ThornSpec.Slot = EKWSkillSlot::Basic;
				ThornSpec.bIsReflectedDamage = true;
				UKWCombat::ApplyDamage(TargetHero, Source, ThornSpec);
				if (Events)
				{
					Events->SpawnVfx(TEXT("NS_HitImpact"), Source->GetActorLocation() + FVector(0.f, 0.f, 25.f),
						FRotator::ZeroRotator, KWColors::Hex(TEXT("EF4444")), 0.55f, 55.f);
				}
			}
		}
	}

	// Wall slam into a destructible pillar: the pillar takes part of the impact (pure) — pillars crack under repeated slams.
	if (SlamPillar && SlamPillar->IsTargetable() && Source)
	{
		FKWDamageSpec PillarSpec;
		PillarSpec.RawAmount = 120.f + Dealt * 0.15f;
		PillarSpec.Type = EKWDamageType::Pure;
		PillarSpec.Slot = Spec.Slot;
		UKWCombat::ApplyDamage(Source, SlamPillar, PillarSpec);
	}

	const bool bPassiveHit = SourceHero && !Spec.bIsReflectedDamage && !Ev.bDamageOverTime && Dealt > 0.f && Target->GetTeam() != SourceHero->GetTeam();
	const FVector HitLocation = Target->GetActorLocation();
	if (Ev.bKilled)
	{
		Target->Die(Source);
		if (bPassiveHit)
		{
			SourceHero->OnPassiveHitDealt(Target, HitLocation, Spec, Ev);
			SourceHero->OnItemHitDealt(Target, Spec, Ev);
		}
		return Ev;
	}

	// Minus-armor items (Breach Leech Exploit): every hit from the hero takes armor away from the enemy for 4 s,
	// so the whole team's physical damage lands harder on that target.
	if (SourceHero && !Spec.bIsReflectedDamage && Dealt > 0.f && Target->GetTeam() != SourceHero->GetTeam() && Target->GetKind() != EKWUnitKind::Structure)
	{
		const float Shred = SourceHero->GetItemArmorShred();
		if (Shred > 0.f)
		{
			Target->ApplyArmorShred(Shred, 4.f);
		}
	}

	// Kachi Seraphina Defense Break (-4% Defense each hit): Radiant Dash (E) & Purifier Beam (D) open Defense Break,
	// and every follow-up hit from Seraphina on a Defense-Broken target adds another -4% stack (up to 15 stacks / -60%, 6s).
	if (SourceHero && SourceHero->GetClassDef().Id == TEXT("seraphina")
		&& Target->GetTeam() != SourceHero->GetTeam() && Target->GetKind() != EKWUnitKind::Structure)
	{
		const bool bOpensDefBreak = (Spec.Slot == EKWSkillSlot::E || Spec.Slot == EKWSkillSlot::D);
		if (bOpensDefBreak || Target->GetDefenseBreakStacks() > 0)
		{
			Target->ApplyDefenseBreak(1, 6.0f);
			if (Events)
			{
				Events->SpawnVfx(TEXT("NS_HitImpact"), Target->GetActorLocation() + FVector(0, 0, 30.f),
					FRotator::ZeroRotator, KWColors::Hex(TEXT("F59E0B")), 0.65f, 65.f);
			}
		}
	}

	// CC
	if (bCanBeDisplaced)
	{
		const float Tenacity = TA->GetTenacity();
		const bool bUnstoppable = TASC->HasMatchingGameplayTag(KWTags::Buff_Unstoppable);
		float StunSeconds = Spec.Stun;
		if (Ev.bWallSlam)
		{
			StunSeconds = FMath::Max(StunSeconds, 1.0f);
		}
		if (!bUnstoppable)
		{
			if (KnockTravel > 1.f)
			{
				Target->StartForcedMove(KnockDir * KnockTravel, 0.22f);
			}
			else if (Spec.PullStrength > 0.f)
			{
				const FVector ToCenter = (Spec.PullCenter - Target->GetActorLocation()) * FVector(1, 1, 0);
				const float Dist = FMath::Min(KW_M(Spec.PullStrength) * Target->GetKnockbackScale(), FMath::Max(0.f, ToCenter.Size() - KW_M(0.6f)));
				if (Dist > 1.f)
				{
					Target->StartForcedMove(ToCenter.GetSafeNormal() * Dist, 0.25f);
				}
			}
			if (StunSeconds > 0.f)
			{
				Target->ApplyStun(CcDuration(StunSeconds, Tenacity), true);
			}
		}
	}
	if (bPassiveHit)
	{
		SourceHero->OnPassiveHitDealt(Target, HitLocation, Spec, Ev);
		SourceHero->OnItemHitDealt(Target, Spec, Ev);
	}
	if (TargetHero && !TargetHero->IsDead() && Source && Source != Target && Source->GetTeam() != Target->GetTeam() && Dealt > 0.f)
	{
		TargetHero->OnItemDamageTaken(Spec, Ev);
	}
	return Ev;
}
