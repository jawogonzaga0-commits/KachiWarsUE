// Kachi Wars - dev-only check that every skill and passive of the heroes of KWNewHeroes.cpp does what its data says.
// `kw.TestNewHeroes [shots] [basic] [shotat=0.2,0.35] [id ...]` (e.g. -KWExecAt=8:kw.TestNewHeroes; shots = one picture per cast in Saved/KWNewHeroShots) casts all six skills of each hero on two enemy heroes next to
// an ally and logs "KWNewHeroTest:" lines; a line that ends in MISSING names what did not happen.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCameraPawn.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWMinion.h"
#include "KWNewHeroes.h"
#include "KWPlayerController.h"
#include "KWSkillEffects.h"
#include "KWTeleportPad.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace KWNewHeroTest
{
	const EKWSkillSlot Slots[] = { EKWSkillSlot::Q, EKWSkillSlot::W, EKWSkillSlot::E, EKWSkillSlot::D, EKWSkillSlot::R, EKWSkillSlot::F };
	constexpr float CastSeconds = 2.2f;
	const FVector EnemyOffset(340.f, 0.f, 0.f), Enemy2Offset(420.f, 170.f, 0.f), AllyOffset(-250.f, -150.f, 0.f);

	FString Key(EKWSkillSlot Slot) { return FString::Chr(TEXT("QWEDRF")[KWSkillIndex(Slot)]); }

	void DropShield(AKWHeroCharacter* U)
	{
		U->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), 0.f);
	}

	struct FWatch
	{
		TWeakObjectPtr<AKWHeroCharacter> Unit;
		float LastHp = 0.f, LastMax = 0.f, Lost = 0.f, LateLost = 0.f, Gained = 0.f, MaxShield = 0.f, MaxMove = 0.f;
		bool bStunned = false;
		FVector Start = FVector::ZeroVector;
		TSet<FString> Badges;

		void Begin(AKWHeroCharacter* U)
		{
			*this = FWatch();
			Unit = U;
			if (U) { LastHp = U->GetHealth(); LastMax = U->GetMaxHealth(); Start = U->GetActorLocation(); }
		}
		void Sample(float SinceCast)
		{
			AKWHeroCharacter* U = Unit.Get();
			if (!U) return;
			// a stat refresh (team synergy, awakening) adds the new max health to the health: not a heal, and it must not hide a hit
			const float D = U->GetHealth() - LastHp - (LastMax > 0.f ? FMath::Max(0.f, U->GetMaxHealth() - LastMax) : 0.f);
			LastHp = U->GetHealth();
			LastMax = U->GetMaxHealth();
			if (D < 0.f) (Lost > 0.f && (U->IsBurning() || U->HasDamageOverTime()) ? LateLost : Lost) -= D;
			else if (D > U->GetMaxHealth() * 0.004f) Gained += D;
			MaxShield = FMath::Max(MaxShield, U->GetShield());
			MaxMove = FMath::Max(MaxMove, (float)FVector::Dist2D(U->GetActorLocation(), Start));
			bStunned |= U->IsStunned();
			TArray<AKWUnitBase::FStatusBadge> B;
			U->GetStatusBadges(B);
			U->GetBuffBadges(B);
			for (const AKWUnitBase::FStatusBadge& X : B)
			{
				// without the running seconds
				FString Text = X.Text;
				int32 At;
				if (Text.EndsWith(TEXT("s")) && Text.FindLastChar(TEXT(' '), At)) Text.LeftInline(At);
				Badges.Add(Text);
			}
		}
		bool Has(const TCHAR* Prefix) const
		{
			for (const FString& B : Badges) if (B.StartsWith(Prefix)) return true;
			return false;
		}
		FString BadgeText() const { return FString::Join(Badges.Array(), TEXT(", ")); }
	};

	struct FRun
	{
		TWeakObjectPtr<AKWPlayerController> PC;
		TWeakObjectPtr<AKWHeroCharacter> Enemy, Enemy2, Ally;
		TArray<FName> Ids;
		FTimerHandle Timer;
		FVector Spot = FVector::ZeroVector;
		int32 Hero = 0, Step = -1, Missing = 0;
		double T0 = 0.;
		FWatch W, WE, WE2, WA;
		float CdAtCast = 0.f;
		bool bBasic = false;	// `basic`: basic attacks instead of the skills
		bool bShots = false;
		float FarCm = 0.f;	// `far=12`: both enemies start this many metres away (magnet skills)
		TArray<float> ShotTimes = { 0.42f };	// seconds after the cast; `shotat=0.2,0.35` takes one picture at each
		int32 ShotsTaken = 0;
	};

	void Place(AKWHeroCharacter* U, const FVector& At, const FVector& Look)
	{
		U->ClearForcedMove();
		U->ClearStun();
		U->ClearStatusEffects();
		if (AKWHeroAIController* C = U->GetHeroController(); C && C->IsBrainEnabled()) C->SetBrainEnabled(false);
		if (AKWHeroAIController* C = U->GetHeroController()) C->IssueStop();
		const FVector P(At.X, At.Y, At.Z + U->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f);
		U->TeleportTo(P, (Look - P).GetSafeNormal2D().Rotation(), false, true);
		U->GroundMovementAfterTeleport();
	}

	/** Feet position with up to 9 m of free floor in every direction, far from towers, pads and other units. */
	FVector FindOpenSpot(UWorld* World, const FVector& Near)
	{
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(World);
		FVector Best = Near;
		float BestFree = -1.f, BestOpen = 0.f;
		const FVector2D C = UKWCombat::ArenaBounds.GetCenter(), Ext = UKWCombat::ArenaBounds.GetExtent();
		for (float X = -0.9f; Nav && Events && X <= 0.9f; X += 0.06f)
		{
			for (float Y = -0.9f; Y <= 0.9f; Y += 0.06f)
			{
				FNavLocation L;
				if (!Nav->ProjectPointToNavigation(FVector(C.X + X * Ext.X, C.Y + Y * Ext.Y, Near.Z), L, FVector(50.f, 50.f, 200.f))) continue;
				float Free = 4000.f;
				for (const TObjectPtr<AKWUnitBase>& U : Events->GetUnits()) if (U && !U->IsDead() && !U->IsHero()) Free = FMath::Min(Free, (float)FVector::Dist2D(U->GetActorLocation(), L.Location));
				for (TActorIterator<AKWTeleportPad> It(World); It; ++It) Free = FMath::Min(Free, (float)FVector::Dist2D(It->GetActorLocation(), L.Location));
				float Open = 900.f;
				for (int32 A = 0; A < 12; ++A)
				{
					FVector Hit = L.Location;
					if (UNavigationSystemV1::NavigationRaycast(World, L.Location, L.Location + FRotator(0.f, A * 30.f, 0.f).Vector() * 900.f, Hit)) Open = FMath::Min(Open, (float)FVector::Dist2D(Hit, L.Location));
				}
				const float Score = FMath::Min(Open, 700.f) * 4.f + FMath::Min(Free, 2500.f) + FMath::Min((float)L.Location.Size2D(), 1500.f);
				if (Score > BestFree) { Best = L.Location; BestFree = Score; BestOpen = Open; }
			}
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWNewHeroTest: spot %s, %.0f cm free floor"), *Best.ToCompactString(), BestOpen);
		return Best;
	}

	void Report(FRun& R, const FString& What, const TArray<FString>& Bad)
	{
		R.Missing += Bad.Num();
		UE_LOG(LogKachiWars, Display, TEXT("KWNewHeroTest: %s%s"), *What, Bad.Num() ? *(TEXT(" MISSING ") + FString::Join(Bad, TEXT(", "))) : TEXT(" ok"));
	}

	void FinishCast(FRun& R, AKWHeroCharacter* H, const FKWSkillDef& Def)
	{
		TArray<FString> Bad;
		auto Need = [&Bad](bool bWanted, bool bSeen, const TCHAR* Name) { if (bWanted && !bSeen) Bad.Add(Name); };
		const FWatch& E = R.WE;
		Need(Def.BaseDamage > 0.f, E.Lost > 0.f, TEXT("damage"));
		Need(Def.BaseDamage <= 0.f, E.Lost <= 0.f, TEXT("no-damage"));
		Need(Def.DotKind != EKWDotKind::None, E.LateLost > 0.f && E.Has(Def.DotKind == EKWDotKind::Burn ? TEXT("BURN") : Def.DotKind == EKWDotKind::Bleed ? TEXT("BLEED") : TEXT("POISON")), TEXT("dot"));
		Need(Def.SlowPct > 0.f, E.Has(TEXT("SLOW")), TEXT("slow"));
		Need(Def.Stun > 0.f, E.bStunned, TEXT("stun"));
		Need(Def.PullStrength > 0.f || Def.Knockback > 0.f, E.MaxMove > 40.f || R.WE2.MaxMove > 40.f, TEXT("displacement"));
		Need(Def.MarkHits > 0, E.Has(TEXT("MARKED")), TEXT("mark"));
		Need(Def.ResistShred > 0.f, E.Has(TEXT("MAGIC RES")), TEXT("shred"));
		Need(Def.DashDist > 0.f, R.W.MaxMove > 100.f, TEXT("move"));
		const bool bSelfHeal = Def.HealPerHeroHit > 0.f || Def.HealPctOfDamage > 0.f || (Def.HealAmount > 0.f && Def.HealScope != EKWAllyScope::Lowest);
		Need(bSelfHeal, R.W.Gained > 0.f, TEXT("heal"));
		Need(Def.HealAmount > 0.f && (Def.HealScope == EKWAllyScope::Lowest || Def.HealScope == EKWAllyScope::SelfAndNearby), R.WA.Gained > 0.f, TEXT("ally heal"));
		Need(Def.ShieldAmount > 0.f, R.W.MaxShield > 0.f, TEXT("shield"));
		Need(Def.ShieldAmount > 0.f && (Def.ShieldScope == EKWAllyScope::SelfAndLowest || Def.ShieldScope == EKWAllyScope::SelfAndNearby), R.WA.MaxShield > 0.f, TEXT("ally shield"));
		Need(Def.TeamDefenseBonus > 0.f, R.W.Has(TEXT("DEF +")) && R.WA.Has(TEXT("DEF +")), TEXT("team armor"));
		Need(Def.MoveSpeedPct > 0.f, R.W.Has(TEXT("SPEED +")) && (!Def.bMoveSpeedAllies || R.WA.Has(TEXT("SPEED +"))), TEXT("move speed"));
		Need(Def.AttackSpeedPct > 0.f, R.W.Has(TEXT("ATK SPEED")), TEXT("attack speed"));
		Need(Def.ForcedCrits > 0, R.W.Has(TEXT("CRIT x")), TEXT("crits"));
		Need(Def.bGrantsOverdrive, H->GetOverdriveRemaining() > 0.f, TEXT("overdrive"));
		Need(Def.AwakeningDuration > 0.f, H->GetAwakeningRemaining() > 0.f, TEXT("awakening"));
		Report(R, FString::Printf(TEXT("%s %s %s: dmg %.0f (2nd enemy %.0f) dot %.0f heal %.0f ally heal %.0f shield %.0f ally shield %.0f moved %.1fm enemy moved %.1fm stun %d enemy [%s] self [%s] ally [%s] cd %.1f"),
			*H->GetClassDef().Id.ToString(), *Key(Def.Slot), *Def.Id.ToString(), E.Lost, R.WE2.Lost, E.LateLost, R.W.Gained, R.WA.Gained, R.W.MaxShield, R.WA.MaxShield,
			R.W.MaxMove / 100.f, E.MaxMove / 100.f, E.bStunned ? 1 : 0, *E.BadgeText(), *R.W.BadgeText(), *R.WA.BadgeText(), R.CdAtCast), Bad);
	}

	/** One direct hit, returns the health and shield it cost. */
	float Hit(AKWHeroCharacter* From, AKWHeroCharacter* To, float Raw, EKWDamageType Type, bool bBasic, TFunctionRef<void(FKWDamageSpec&)> Edit)
	{
		To->SetHealth(To->GetMaxHealth());
		FKWDamageSpec S;
		S.RawAmount = Raw;
		S.Type = Type;
		S.bBasicAttack = bBasic;
		S.Slot = bBasic ? EKWSkillSlot::Basic : EKWSkillSlot::Q;
		Edit(S);
		const FKWDamageEvent Ev = UKWCombat::ApplyDamage(From, To, S);
		return Ev.Amount + Ev.ShieldAbsorbed;
	}

	void TestPassive(FRun& R, AKWHeroCharacter* H, AKWHeroCharacter* E, AKWHeroCharacter* Ally)
	{
		using namespace KWPassive;
		TArray<FString> Bad;
		FString Out;
		auto Check = [&Bad](bool bOk, const TCHAR* Name) { if (!bOk) Bad.Add(Name); };
		auto Plain = [](FKWDamageSpec&) {};
		auto Basic = [&](bool bCrit = false) { return Hit(H, E, 100.f, EKWDamageType::Physical, true, [bCrit](FKWDamageSpec& S) { S.bForceCrit = bCrit; }); };
		FKWDamageSpec Probe;
		E->ClearStatusEffects();
		if (H->GetClassDef().Passive != EKWHeroPassive::Ambush) H->SwapPreviewClass(H->GetClassDef().Id); // fresh counters
		switch (H->GetClassDef().Passive)
		{
		case EKWHeroPassive::BloodHarvest:
		{
			H->SetHealth(H->GetMaxHealth() * 0.6f);
			const float High = H->GetPassiveLifesteal(E);
			const float Before = H->GetHealth();
			Basic();
			const float Healed = H->GetHealth() - Before;
			H->SetHealth(H->GetMaxHealth() * 0.3f);
			Out = FString::Printf(TEXT("lifesteal %.2f, %.2f when low, healed %.0f"), High, H->GetPassiveLifesteal(E), Healed);
			Check(Healed > 0.f && H->GetPassiveLifesteal(E) > High, TEXT("lifesteal"));
			break;
		}
		case EKWHeroPassive::ReactorCore:
			DropShield(H);
			for (int32 i = 0; i < ReactorHits * 2; ++i) { H->SetHealth(H->GetMaxHealth()); Hit(E, H, 40.f, EKWDamageType::Physical, true, Plain); }
			Out = FString::Printf(TEXT("shield %.0f of max hp %.0f"), H->GetShield(), H->GetMaxHealth());
			Check(H->GetShield() > 0.f, TEXT("shield"));
			break;
		case EKWHeroPassive::SiegeShells:
		{
			R.Enemy2->TeleportTo(E->GetActorLocation() + FVector(0, 150, 0), FRotator::ZeroRotator, false, true);
			const float Before = R.Enemy2->GetHealth();
			Basic();
			Out = FString::Printf(TEXT("splash %.0f"), Before - R.Enemy2->GetHealth());
			Check(R.Enemy2->GetHealth() < Before, TEXT("splash"));
			break;
		}
		case EKWHeroPassive::RoyalOath:
		{
			const float With = Ally->GetAttributes()->GetArmor();
			Out = FString::Printf(TEXT("ally armor %.1f next to azure"), With);
			Check(Ally->HasRoyalOath(), TEXT("armor aura"));
			break;
		}
		case EKWHeroPassive::DragonSpirit:
			for (int32 i = 0; i < 7; ++i) H->OnTakedown();
			Out = FString::Printf(TEXT("after 7 takedowns x%.2f"), H->GetPassiveDamageMultiplier(E, Probe));
			Check(FMath::IsNearlyEqual(H->GetPassiveDamageMultiplier(E, Probe), 1.15f, 0.001f), TEXT("stacks"));
			break;
		case EKWHeroPassive::HuntersRhythm:
		{
			const float Before = H->GetAttributes()->GetAttackInterval();
			for (int32 i = 0; i < 7; ++i) Basic();
			Out = FString::Printf(TEXT("stacks %d, attack interval %.3f -> %.3f"), H->GetPassiveStacks(), Before, H->GetAttributes()->GetAttackInterval());
			Check(H->GetPassiveStacks() == RhythmMaxStacks && H->GetAttributes()->GetAttackInterval() < Before, TEXT("attack speed"));
			break;
		}
		case EKWHeroPassive::Frostbite:
		{
			E->ClearStun();
			int32 FrozenAt = 0;
			for (int32 i = 1; i <= 12; ++i) { Basic(); if (!FrozenAt && E->IsStunned()) FrozenAt = i; }
			Out = FString::Printf(TEXT("slow %.2f, speed %.0f, frozen at hit %d"), E->GetSlowPct(), E->GetAttributes()->GetMoveSpeed(), FrozenAt);
			Check(E->GetSlowPct() > 0.f, TEXT("slow"));
			Check(FrozenAt > 0, TEXT("freeze"));
			break;
		}
		case EKWHeroPassive::Ambush:
			Out = FString::Printf(TEXT("after the pause x%.2f"), H->GetPassiveDamageMultiplier(E, Probe));
			Check(H->GetPassiveDamageMultiplier(E, Probe) > 1.3f, TEXT("ambush"));
			Basic();
			Out += FString::Printf(TEXT(", after the hit x%.2f"), H->GetPassiveDamageMultiplier(R.Enemy2.Get(), Probe));
			Check(H->GetPassiveDamageMultiplier(R.Enemy2.Get(), Probe) < 1.01f, TEXT("single use"));
			break;
		case EKWHeroPassive::FeralWounds:
			for (int32 i = 0; i < FeralHits; ++i) Basic();
			Out = FString::Printf(TEXT("bleeding %d"), E->HasDamageOverTime());
			Check(E->HasDamageOverTime(), TEXT("bleed"));
			break;
		case EKWHeroPassive::LuckyRound:
		{
			int32 Crits = 0;
			while (H->ConsumeForcedCrit()) {}
			for (int32 i = 0; i < LuckyHits * 2; ++i) Crits += H->ConsumeForcedCrit() ? 1 : 0;
			Out = FString::Printf(TEXT("%d sure crits in %d shots, forced crit %.0f"), Crits, LuckyHits * 2, Basic(true));
			Check(Crits == 2, TEXT("crits"));
			break;
		}
		case EKWHeroPassive::IonCharge:
		{
			const FKWSkillDef Q = H->GetSkillDef(EKWSkillSlot::Q);
			for (int32 i = 0; i < IonCharges; ++i) H->OnPassiveSkillCast(Q);
			const float Before = H->GetPassiveDamageMultiplier(E, Probe);
			H->OnPassiveSkillCast(Q);
			Out = FString::Printf(TEXT("x%.2f while charging, x%.2f on the charged cast"), Before, H->GetPassiveDamageMultiplier(E, Probe));
			Check(Before < 1.01f && H->GetPassiveDamageMultiplier(E, Probe) > 1.2f, TEXT("charge"));
			break;
		}
		case EKWHeroPassive::Starlight:
		{
			const FKWSkillDef Q = H->GetSkillDef(EKWSkillSlot::Q);
			H->SetMana(100.f);
			H->StartCooldown(EKWSkillSlot::Q, 5.f);
			H->OnPassiveSkillResolved(Q, 2);
			Out = FString::Printf(TEXT("mana +%.0f, cooldown 5.0 -> %.1f"), H->GetMana() - 100.f, H->GetCooldownRemaining(EKWSkillSlot::Q));
			Check(H->GetMana() > 100.f && H->GetCooldownRemaining(EKWSkillSlot::Q) < 4.5f, TEXT("refund"));
			break;
		}
		case EKWHeroPassive::Kindle:
			H->OnPassiveSkillHit(E, H->GetSkillDef(EKWSkillSlot::Q), 400.f);
			Out = FString::Printf(TEXT("burning %d, x%.2f on it"), E->IsBurning(), H->GetPassiveDamageMultiplier(E, Probe));
			Check(E->IsBurning() && H->GetPassiveDamageMultiplier(E, Probe) > 1.05f, TEXT("burn bonus"));
			break;
		case EKWHeroPassive::SpiritBond:
		{
			const float Before = Ally->GetShield();
			H->OnPassiveAllyHealed(Ally, 400.f);
			Out = FString::Printf(TEXT("shield +%.0f from a 400 heal"), Ally->GetShield() - Before);
			Check(Ally->GetShield() > Before, TEXT("shield"));
			break;
		}
		case EKWHeroPassive::RavenCurse:
		{
			E->SetHealth(E->GetMaxHealth());
			for (int32 i = 0; i < 7; ++i) Basic();
			const float Total = E->GetMaxHealth() - E->GetHealth();
			const float Own = Hit(H, E, 100.f, EKWDamageType::Physical, true, [](FKWDamageSpec& S) { S.bSecondaryHit = true; });
			Out = FString::Printf(TEXT("magic res -%.2f, basic %.0f with the curse, %.0f without"), E->GetResistShred(), Total, Own);
			Check(FMath::IsNearlyEqual(E->GetResistShred(), RavenShredMax, 0.001f) && Total > Own * 1.05f, TEXT("curse"));
			break;
		}
		default: Bad.Add(TEXT("passive")); break;
		}
		Report(R, FString::Printf(TEXT("%s passive %s: %s"), *R.Ids[R.Hero].ToString(), *UKWHeroData::GetClassDef(R.Ids[R.Hero]).PassiveName.ToString(), *Out), Bad);
	}

	/** The shared effects, measured on their own. */
	void TestRules(FRun& R, AKWHeroCharacter* H, AKWHeroCharacter* E)
	{
		TArray<FString> Bad;
		auto Check = [&Bad](bool bOk, const TCHAR* Name) { if (!bOk) Bad.Add(Name); };
		H->SwapPreviewClass(TEXT("kachi"));
		E->ClearStatusEffects();
		E->ClearStun();
		auto Pure = [&](TFunctionRef<void(FKWDamageSpec&)> Edit) { return Hit(H, E, 100.f, EKWDamageType::Pure, false, Edit); };
		auto Plain = [](FKWDamageSpec&) {};
		const float Base = Pure(Plain);
		const float Controlled0 = Pure([](FKWDamageSpec& S) { S.ControlledBonusPct = 0.25f; });
		E->ApplySlow(0.35f, 3.f);
		const float Controlled1 = Pure([](FKWDamageSpec& S) { S.ControlledBonusPct = 0.25f; });
		Check(FMath::IsNearlyEqual(Controlled0, Base, 1.5f) && Controlled1 > Base * 1.2f, TEXT("controlled bonus"));
		E->ApplySlow(0.2f, 9.f);
		Check(FMath::IsNearlyEqual(E->GetSlowPct(), 0.35f, 0.001f), TEXT("stronger slow stays"));
		E->ApplyMark(2, 0.12f, 5.f);
		const float M1 = Pure(Plain), M2 = Pure(Plain), M3 = Pure(Plain);
		Check(M1 > Base * 1.1f && M2 > Base * 1.1f && M3 < Base * 1.03f, TEXT("mark"));
		E->SetHealth(E->GetMaxHealth() * 0.3f);
		FKWDamageSpec S;
		S.RawAmount = 100.f; S.Type = EKWDamageType::Pure; S.Slot = EKWSkillSlot::Q; S.ExecuteBonusPct = 0.4f; S.ExecuteHpPct = 0.35f;
		const FKWDamageEvent Ex = UKWCombat::ApplyDamage(H, E, S);
		Check(Ex.Amount + Ex.ShieldAbsorbed > Base * 1.35f, TEXT("execute"));
		const float Mr0 = Hit(H, E, 200.f, EKWDamageType::Magical, false, Plain);
		E->ApplyResistShred(0.12f, 0.12f, 4.f);
		const float Mr1 = Hit(H, E, 200.f, EKWDamageType::Magical, false, Plain);
		Check(Mr1 > Mr0 * 1.05f, TEXT("resist shred"));
		// a lethal damage over time credits its owner, and death clears every effect
		const int32 Kills = H->Kills;
		DropShield(E);
		E->ApplyDamageOverTime(EKWDotKind::Poison, 4000.f, 0.5f, H, EKWSkillSlot::W);
		E->SetHealth(1.f);
		const FString Line = FString::Printf(TEXT("rules: hit %.0f, on slowed +25%% %.0f, marked %.0f %.0f then %.0f, execute +40%% %.0f, magic %.0f -> %.0f after shred"), Base, Controlled1, M1, M2, M3, Ex.Amount + Ex.ShieldAbsorbed, Mr0, Mr1);
		Report(R, Line, Bad);
		TWeakObjectPtr<AKWHeroCharacter> WH = H, WE = E;
		FTimerHandle T;
		H->GetWorldTimerManager().SetTimer(T, FTimerDelegate::CreateLambda([WH, WE, Kills]()
		{
			if (!WH.IsValid() || !WE.IsValid()) return;
			const bool bOk = WE->IsDead() && WH->Kills == Kills + 1 && WE->GetSlowPct() <= 0.f && WE->GetMarkHits() == 0 && !WE->HasDamageOverTime();
			UE_LOG(LogKachiWars, Display, TEXT("KWNewHeroTest: rules: poison kill dead %d, credited %d, effects cleared %d%s"), WE->IsDead(), WH->Kills - Kills, !WE->HasDamageOverTime(), bOk ? TEXT(" ok") : TEXT(" MISSING kill"));
		}), 1.2f, false);
	}

	FAutoConsoleCommandWithWorldAndArgs Cmd(TEXT("kw.TestNewHeroes"), TEXT("Casts every skill of the new heroes and checks the result; see the log."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			UKWEventsSubsystem* Events = PC ? UKWEventsSubsystem::Get(PC) : nullptr;
			if (!H || !Events) return;
			TSharedRef<FRun> R = MakeShared<FRun>();
			R->PC = PC;
			for (AKWHeroCharacter* X : Events->GetHeroes())
			{
				if (!X || X == H) continue;
				if (AKWHeroAIController* C = X->GetHeroController()) C->SetBrainEnabled(false);
				if (X->GetTeam() == H->GetTeam()) { if (!R->Ally.IsValid()) R->Ally = X; }
				else if (!R->Enemy.IsValid()) R->Enemy = X;
				else if (!R->Enemy2.IsValid()) R->Enemy2 = X;
			}
			if (!R->Enemy2.IsValid() || !R->Ally.IsValid())
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWNewHeroTest: needs an ally and two enemy heroes"));
				return;
			}
			R->bShots = Args.Contains(TEXT("shots"));
			int32 Options = R->bShots ? 1 : 0;
			for (const FString& A : Args)
			{
				if (A.StartsWith(TEXT("far="))) { ++Options; R->FarCm = 100.f * FCString::Atof(*A.RightChop(4)); }
				if (!A.StartsWith(TEXT("shotat="))) continue;
				++Options;
				TArray<FString> Times;
				A.RightChop(7).ParseIntoArray(Times, TEXT(","));
				R->ShotTimes.Reset();
				for (const FString& T : Times) R->ShotTimes.Add(FCString::Atof(*T));
				R->ShotTimes.Sort();
			}
			if (Args.Contains(TEXT("basic"))) { ++Options; R->bBasic = true; }
			const bool bAll = Args.Num() == Options;
			for (const FKWHeroClassDef& D : UKWHeroData::GetClasses())
			{
				if ((bAll && D.Passive != EKWHeroPassive::None) || Args.Contains(D.Id.ToString())) R->Ids.Add(D.Id);
			}
			for (AKWHeroCharacter* X : { H, R->Enemy.Get(), R->Enemy2.Get(), R->Ally.Get() })
			{
				while (X->GetHeroLevel() < 18) X->AddXp((float)UKWHeroData::XpToNextLevel(X->GetHeroLevel()));
			}
			for (AKWHeroCharacter* X : { R->Enemy.Get(), R->Enemy2.Get(), R->Ally.Get() }) { X->SwapPreviewClass(TEXT("titan")); X->RecomputeStats(); }
			R->Spot = FindOpenSpot(World, H->GetActorLocation() - FVector(0.f, 0.f, H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			World->GetTimerManager().SetTimer(R->Timer, FTimerDelegate::CreateLambda([R]()
			{
				AKWPlayerController* P = R->PC.Get();
				AKWHeroCharacter* Me = P ? P->GetHero() : nullptr;
				AKWHeroCharacter* E = R->Enemy.Get(); AKWHeroCharacter* E2 = R->Enemy2.Get(); AKWHeroCharacter* A = R->Ally.Get();
				if (!Me || !E || !E2 || !A) return;
				const double Now = P->GetWorld()->GetTimeSeconds();
				for (AKWHeroCharacter* X : { Me, E, E2, A }) if (!R->bBasic || X != Me) X->StartCooldown(EKWSkillSlot::Basic, 1.f); // no basic attacks in the numbers
				for (AKWHeroCharacter* X : UKWEventsSubsystem::Get(P)->GetHeroes())
				{
					// the match start wakes the bots up: keep every one of them out of the measurement
					if (AKWHeroAIController* C = X ? X->GetHeroController() : nullptr; C && C->IsBrainEnabled()) { C->SetBrainEnabled(false); C->IssueStop(); }
					if (X) X->bAutoAttackEnabled = false;
				}
				for (TActorIterator<AKWMinion> It(P->GetWorld()); It; ++It)
				{
					if (!It->IsDead() && FVector::Dist2D(It->GetActorLocation(), R->Spot) < 2500.f) It->Destroy();
				}
				const bool bFirst = R->Step < 0;
				const bool bPassive = R->Step == 6;
				if (!bFirst)
				{
					const float Since = (float)(Now - R->T0);
					if (!bPassive)
					{
						if (R->bBasic && R->ShotTimes.Num() > 0 && R->ShotsTaken == 0 && Since > R->ShotTimes[R->Step % R->ShotTimes.Num()])
						{
							R->ShotsTaken = 100;	// one picture per attack, each at the next of the given times
							FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("KWNewHeroShots") / FString::Printf(TEXT("%s_basic_%03d.png"), *R->Ids[R->Hero].ToString(), FMath::RoundToInt(R->ShotTimes[R->Step % R->ShotTimes.Num()] * 1000.f)), false, false);
						}
						R->W.Sample(Since); R->WE.Sample(Since); R->WE2.Sample(Since); R->WA.Sample(Since);
						if (R->bShots && !R->bBasic && R->ShotTimes.IsValidIndex(R->ShotsTaken) && Since > R->ShotTimes[R->ShotsTaken])
						{
							const FString Suffix = R->ShotTimes.Num() > 1 ? FString::Printf(TEXT("_%03d"), FMath::RoundToInt(R->ShotTimes[R->ShotsTaken] * 1000.f)) : FString();
							++R->ShotsTaken;
							FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("KWNewHeroShots") / FString::Printf(TEXT("%s_%s%s.png"), *R->Ids[R->Hero].ToString(), *Key(Slots[R->Step]), *Suffix), false, false);
						}
						if (R->CdAtCast <= 0.f) R->CdAtCast = Me->GetCooldownRemaining(Slots[R->Step]);
					}
					if (Since < (bPassive ? 5.4f : CastSeconds)) return;
					if (R->bBasic)
					{
						if (!bPassive) UE_LOG(LogKachiWars, Display, TEXT("KWNewHeroTest: %s basic attack: enemy lost %.0f"), *R->Ids[R->Hero].ToString(), E->GetMaxHealth() - E->GetHealth());
					}
					else if (bPassive) TestPassive(*R, Me, E, A);
					else FinishCast(*R, Me, Me->GetSkillDef(Slots[R->Step]));
				}
				if (++R->Step > 6) { R->Step = 0; ++R->Hero; }
				if (!R->Ids.IsValidIndex(R->Hero))
				{
					TestRules(*R, Me, E);
					UE_LOG(LogKachiWars, Display, TEXT("KWNewHeroTest: done, %d heroes, %d missing"), R->Ids.Num(), R->Missing);
					P->GetWorldTimerManager().ClearTimer(R->Timer);
					return;
				}
				if (R->Step == 0) { Me->SwapPreviewClass(R->Ids[R->Hero]); Me->RecomputeStats(); }
				if (AKWHeroAIController* C = Me->GetHeroController(); C && C->IsBrainEnabled()) C->SetBrainEnabled(false);
				Place(Me, R->Spot, R->Spot + EnemyOffset);
				auto Far = [&R](const FVector& O) { return R->FarCm > 0.f ? O.GetSafeNormal2D() * R->FarCm : O; };
				Place(E, R->Spot + Far(EnemyOffset), R->Spot);
				Place(E2, R->Spot + Far(Enemy2Offset), R->Spot);
				Place(A, R->Spot + AllyOffset, R->Spot);
				for (AKWHeroCharacter* X : { Me, E, E2, A })
				{
					DropShield(X);
					X->SetHealth(X->GetMaxHealth() * (X == Me ? 0.5f : X == A ? 0.4f : 1.f));
					X->SetMana(99999.f);
				}
				if (AKWCameraPawn* Cam = P->GetCameraPawn())
				{
					if (R->bShots) Cam->SetZoom(AKWCameraPawn::MinZoom);
					Cam->CenterOnActor(Me, true);
				}
				R->T0 = Now;
				R->CdAtCast = 0.f;
				R->ShotsTaken = 0;
				R->W.Begin(Me); R->WE.Begin(E); R->WE2.Begin(E2); R->WA.Begin(A);
				if (R->Step < 6)
				{
					const EKWSkillSlot Slot = R->bBasic ? EKWSkillSlot::Basic : Slots[R->Step];
					Me->StartCooldown(Slot, 0.f);
					if (!Me->CastSlot(Slot, E->GetActorLocation(), E))
					{
						Report(*R, FString::Printf(TEXT("%s %s"), *R->Ids[R->Hero].ToString(), *Key(Slot)), { TEXT("cast refused") });
					}
				}
			}), 0.03f, true, 0.1f);
		}));

	// `kw.TestWings` (e.g. -KWExecAt=10:kw.TestWings): the wings worn by Azure (W, F) and Raven (E) from four sides, in Saved/KWNewHeroShots/wings_<id>_<slot>_<yaw>.png
	FAutoConsoleCommandWithWorldAndArgs WingCmd(TEXT("kw.TestWings"), TEXT("Pictures of the worn wings with the hero facing four directions."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			if (!H) return;
			struct FWingRun { int32 Step = -1; bool bShot = false; double T0 = 0.0; FVector Spot; FTimerHandle Timer; TWeakObjectPtr<AKWHeroCharacter> Hero; TWeakObjectPtr<AKWPlayerController> PC; };
			TSharedRef<FWingRun> R = MakeShared<FWingRun>();
			R->Hero = H; R->PC = PC;
			R->Spot = FindOpenSpot(World, H->GetActorLocation() - FVector(0.f, 0.f, H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			World->GetTimerManager().SetTimer(R->Timer, FTimerDelegate::CreateLambda([R]()
			{
				static const TPair<const TCHAR*, EKWSkillSlot> Worn[] = { { TEXT("azure"), EKWSkillSlot::W }, { TEXT("azure"), EKWSkillSlot::F }, { TEXT("raven"), EKWSkillSlot::E } };
				AKWHeroCharacter* Me = R->Hero.Get(); AKWPlayerController* P = R->PC.Get();
				UKWSkillEffectSubsystem* Fx = UKWSkillEffectSubsystem::Get(Me);
				if (!Me || !P || !Fx) return;
				const double Now = P->GetWorld()->GetTimeSeconds();
				if (R->Step >= 0)
				{
					const auto& Row = Worn[R->Step / 4];
					if (!R->bShot && Now - R->T0 > 1.2)
					{
						R->bShot = true;
						FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("KWNewHeroShots") / FString::Printf(TEXT("wings_%s_%s_%03d.png"), Row.Key, *Key(Row.Value), (R->Step % 4) * 90), false, false);
					}
					if (Now - R->T0 < 3.2) return;
				}
				if (++R->Step >= 4 * UE_ARRAY_COUNT(Worn))
				{
					UE_LOG(LogKachiWars, Display, TEXT("KWWingTest: done"));
					P->GetWorldTimerManager().ClearTimer(R->Timer);
					return;
				}
				const auto& Row = Worn[R->Step / 4];
				if (R->Step % 4 == 0) { Me->SwapPreviewClass(Row.Key); Me->RecomputeStats(); }
				if (AKWHeroAIController* C = Me->GetHeroController(); C && C->IsBrainEnabled()) C->SetBrainEnabled(false);
				const FVector Fwd = FRotator(0.f, (R->Step % 4) * 90.f, 0.f).Vector();
				Place(Me, R->Spot, R->Spot + Fwd * 300.f);
				if (AKWCameraPawn* Cam = P->GetCameraPawn()) { Cam->SetZoom(AKWCameraPawn::MinZoom); Cam->CenterOnActor(Me, true); }
				if (const FKWSkillEffectDef* Def = UKWSkillEffectSubsystem::Find(Row.Key, Row.Value)) Fx->PlayLocal(*Def, Me, R->Spot, R->Spot + Fwd * 100.f, Def->SizeM, 0.1f);
				R->T0 = Now; R->bShot = false;
			}), 0.03f, true, 0.1f);
		}));

	// `kw.TestAuras` (e.g. -KWExecAt=10:kw.TestAuras): a picture of every hero that carries an aura in Saved/KWNewHeroShots/aura_<id>.png, then checks that it goes when the hero is hidden or dead.
	FAutoConsoleCommandWithWorldAndArgs AuraCmd(TEXT("kw.TestAuras"), TEXT("Pictures of the hero auras and a check that they follow visibility and death; see the log."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			if (!H) return;
			struct FAuraRun { TArray<FName> Ids; int32 Step = -1; FVector Spot; FTimerHandle Timer; TWeakObjectPtr<AKWHeroCharacter> Hero; TWeakObjectPtr<AKWPlayerController> PC; };
			TSharedRef<FAuraRun> R = MakeShared<FAuraRun>();
			R->Hero = H; R->PC = PC;
			for (const FKWHeroClassDef& D : UKWHeroData::GetClasses()) if (UKWSkillEffectSubsystem::HasAura(D.Id)) R->Ids.Add(D.Id);
			R->Spot = FindOpenSpot(World, H->GetActorLocation() - FVector(0.f, 0.f, H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			World->GetTimerManager().SetTimer(R->Timer, FTimerDelegate::CreateLambda([R]()
			{
				AKWHeroCharacter* Me = R->Hero.Get(); AKWPlayerController* P = R->PC.Get();
				UKWSkillEffectSubsystem* Fx = UKWSkillEffectSubsystem::Get(Me);
				if (!Me || !P || !Fx) return;
				int32 Tracked = 0, Drawn = 0;
				Fx->CountAuras(Me, Tracked, Drawn);
				const int32 Hero = R->Step / 2, Last = R->Ids.Num() * 2;
				if (R->Step >= 0 && R->Step < Last && R->Step % 2 == 1)
				{
					UE_LOG(LogKachiWars, Display, TEXT("KWAuraTest: %s tracked %d drawn %d%s"), *R->Ids[Hero].ToString(), Tracked, Drawn, Tracked == 1 && Drawn == 1 ? TEXT(" ok") : TEXT(" MISSING"));
				}
				if (++R->Step < Last)
				{
					const FName Id = R->Ids[R->Step / 2];
					if (R->Step % 2 == 0)
					{
						Me->SwapPreviewClass(Id); Me->RecomputeStats(); Me->SetHealth(Me->GetMaxHealth());
						Place(Me, R->Spot, R->Spot + FVector(-300.f, 300.f, 0.f));
						if (AKWCameraPawn* Cam = P->GetCameraPawn()) { Cam->SetZoom(AKWCameraPawn::MinZoom); Cam->CenterOnActor(Me, true); }
					}
					else FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("KWNewHeroShots") / FString::Printf(TEXT("aura_%s.png"), *Id.ToString()), false, false);
					return;
				}
				switch (R->Step - Last)
				{
				case 0: Me->SetActorHiddenInGame(true); Fx->Tick(0.f); Fx->CountAuras(Me, Tracked, Drawn);
					UE_LOG(LogKachiWars, Display, TEXT("KWAuraTest: hidden hero: tracked %d%s"), Tracked, Tracked == 0 ? TEXT(" ok") : TEXT(" MISSING"));
					Me->SetActorHiddenInGame(false); break;
				case 1: UE_LOG(LogKachiWars, Display, TEXT("KWAuraTest: shown again: drawn %d%s"), Drawn, Drawn == 1 ? TEXT(" ok") : TEXT(" MISSING")); Me->Die(nullptr); break;
				case 2: UE_LOG(LogKachiWars, Display, TEXT("KWAuraTest: dead %d, tracked %d%s"), Me->IsDead(), Tracked, Tracked == 0 ? TEXT(" ok") : TEXT(" MISSING"));
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("KWNewHeroShots/aura_dead.png"), false, false); break;
				default: P->GetWorldTimerManager().ClearTimer(R->Timer);
				}
			}), 1.6f, true, 0.1f);
		}));
}

#endif
