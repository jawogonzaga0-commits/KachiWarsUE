// Kachi Wars — dev-only check of the Wave 1 effect parts (KWItemEffects.cpp). `kw.TestItemEffects` (e.g. -KWExecAt=8:kw.TestItemEffects)
// runs every check in one frame on the local hero and the nearest enemy hero, then logs "KWItemFxTest: PASS <name>" or
// "KWItemFxTest: FAIL <name> ..." per check and a last line "KWItemFxTest: DONE pass=<n> fail=<m>".
// It changes both heroes' items, health and status, so use it in a throwaway match only.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWGameplayTags.h"
#include "KWHeroCharacter.h"
#include "KWItemComponent.h"
#include "KWItems.h"
#include "KWPlayerController.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace KWItemFxTest
{
	static int32 GPass = 0, GFail = 0;

	static void Check(bool bOk, const TCHAR* Name, const FString& Detail)
	{
		(bOk ? GPass : GFail)++;
		UE_LOG(LogKachiWars, Display, TEXT("KWItemFxTest: %s %s  %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), Name, *Detail);
	}

	/** Empties a hero's inventory (sold anywhere) and clears its status effects. */
	static void Strip(AKWHeroCharacter* H)
	{
		UKWItemComponent* Items = H->GetItems();
		const bool bRange = Items->bRequireShopRange;
		Items->bRequireShopRange = false;
		for (int32 i = 0; i < Items->GetSlots().Num(); ++i)
		{
			if (!Items->GetSlots()[i].IsNone())
			{
				Items->SellItem(i);
			}
		}
		Items->bRequireShopRange = bRange;
		H->ClearStatusEffects();
	}

	static void SetHp(AKWUnitBase* U, float Pct)
	{
		U->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), U->GetMaxHealth() * Pct);
		U->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), 0.f);
	}

	static float Hit(AKWUnitBase* From, AKWUnitBase* To, float Raw, EKWDamageType Type, EKWSkillSlot Slot, bool bBasic = false)
	{
		FKWDamageSpec Spec;
		Spec.RawAmount = Raw;
		Spec.Type = Type;
		Spec.Slot = Slot;
		Spec.bBasicAttack = bBasic;
		return UKWCombat::ApplyDamage(From, To, Spec).Amount;
	}
}

// `kw.GiveAllGold [amount]` (default 60000): every hero gets the gold, so a short bot match reaches the late items. Logs every
// effect-part item the bots own ("KWItemFxTest: owns ...") when called with a negative amount.
static FAutoConsoleCommandWithWorldAndArgs GKWGiveAllGold(TEXT("kw.GiveAllGold"), TEXT("Gives every hero gold (bot build checks)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(World);
		const float Amount = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 60000.f;
		for (AKWHeroCharacter* H : Ev ? Ev->GetHeroes() : TArray<AKWHeroCharacter*>())
		{
			if (!H || !H->GetItems()) continue;
			if (Amount > 0.f) { H->GetItems()->AddGold(Amount); continue; }
			FString Owned;
			const TArray<FName>& Slots = H->GetItems()->GetSlots();
			for (int32 i = 0; i < Slots.Num(); ++i)
			{
				if (!Slots[i].IsNone()) Owned += FString::Printf(TEXT("%s(L%d) "), *Slots[i].ToString(), H->GetItems()->GetSlotLevel(i));
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWItemFxTest: owns %s: %s"), *H->GetClassDef().Id.ToString(), *Owned);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GKWTestItemEffects(TEXT("kw.TestItemEffects"), TEXT("Checks the Wave 1 item effect parts"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		using namespace KWItemFxTest;
		GPass = GFail = 0;
		AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
		AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
		UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(World);
		AKWHeroCharacter* E = nullptr;
		if (H && Ev)
		{
			for (AKWHeroCharacter* O : Ev->GetHeroes())
			{
				if (O && O->GetTeam() != H->GetTeam() && !O->IsDead()) { E = O; break; }
			}
		}
		if (!H || !E || !H->HasAuthority())
		{
			UE_LOG(LogKachiWars, Warning, TEXT("KWItemFxTest: needs a local server hero and an enemy hero (hero=%d enemy=%d heroes=%d)"),
				H ? 1 : 0, E ? 1 : 0, Ev ? Ev->GetHeroes().Num() : -1);
			return;
		}
		UKWItemComponent* HI = H->GetItems();
		UKWItemComponent* EI = E->GetItems();
		const float T0 = H->GetStatusTime();
		Strip(H); Strip(E);
		// Keep both alive and hittable for the whole run; the bots stay in place for this one frame.
		E->SetActorLocation(H->GetActorLocation() + H->GetActorForwardVector() * 300.f, false, nullptr, ETeleportType::TeleportPhysics);

		// 1. THROTTLED math: source heals and shields cut, source-less (fountain) heals not cut, strongest counts.
		{
			SetHp(E, 0.5f);
			E->ApplyThrottle(0.20f, 3.f);
			E->ApplyThrottle(0.10f, 3.f);
			const float Hp0 = E->GetHealth();
			E->Heal(100.f, E, false);
			const float Healed = E->GetHealth() - Hp0;
			const float Hp1 = E->GetHealth();
			E->Heal(100.f, nullptr, false);
			const float Fountain = E->GetHealth() - Hp1;
			const float Sh0 = E->GetShield();
			E->AddShield(100.f, 3.f);
			const float Shield = E->GetShield() - Sh0;
			Check(FMath::IsNearlyEqual(Healed, 80.f, 0.6f) && FMath::IsNearlyEqual(Fountain, 100.f, 0.6f) && FMath::IsNearlyEqual(Shield, 80.f, 0.6f)
				&& FMath::IsNearlyEqual(E->GetThrottlePct(), 0.20f), TEXT("throttle-math"),
				FString::Printf(TEXT("heal=%.1f fountain=%.1f shield=%.1f pct=%.2f"), Healed, Fountain, Shield, E->GetThrottlePct()));
			E->ClearStatusEffects();
		}
		// 2. Dust-Clogged Filter: a physical hit throttles 20 % (Lv.1), 48 % at Lv.5.
		{
			HI->AddItem(TEXT("core_dust_filter"));
			SetHp(E, 1.f);
			Hit(H, E, 50.f, EKWDamageType::Physical, EKWSkillSlot::Q);
			const float P1 = E->GetThrottlePct();
			const FKWItemDef* D = UKWItemData::Find(TEXT("core_dust_filter"));
			const float P5 = D ? D->GetStatsAtLevel(5).ThrottleOnPhysical : 0.f;
			Check(FMath::IsNearlyEqual(P1, 0.20f) && FMath::IsNearlyEqual(P5, 0.48f, 0.001f), TEXT("dust-filter"), FString::Printf(TEXT("lv1=%.2f lv5=%.2f"), P1, P5));
			Strip(H); E->ClearStatusEffects();
		}
		// 3. Thermal Throttler: a magic skill hit overheats and throttles; a basic attack does not.
		{
			HI->AddItem(TEXT("core_thermal_throttler"));
			SetHp(E, 1.f);
			Hit(H, E, 50.f, EKWDamageType::Magical, EKWSkillSlot::Basic, true);
			const bool bBasicNone = E->GetThrottlePct() <= 0.f && E->GetStatus().OverheatEnd <= E->GetStatusTime();
			Hit(H, E, 50.f, EKWDamageType::Magical, EKWSkillSlot::Q);
			const bool bOverheat = E->GetStatus().OverheatEnd > E->GetStatusTime();
			Check(bBasicNone && bOverheat && FMath::IsNearlyEqual(E->GetThrottlePct(), 0.20f), TEXT("thermal-throttler"),
				FString::Printf(TEXT("basicNone=%d overheat=%d throttle=%.2f"), bBasicNone ? 1 : 0, bOverheat ? 1 : 0, E->GetThrottlePct()));
			Strip(H); E->ClearStatusEffects();
		}
		// 4. Chassis-Breaker Toolkit / Root Access Key: more damage through armor and magic resist.
		{
			SetHp(E, 1.f);
			const float P0 = Hit(H, E, 200.f, EKWDamageType::Physical, EKWSkillSlot::Q);
			const float M0 = Hit(H, E, 200.f, EKWDamageType::Magical, EKWSkillSlot::Q);
			HI->AddItem(TEXT("core_chassis_toolkit"));
			HI->AddItem(TEXT("core_root_access_key"));
			SetHp(E, 1.f);
			const float P1 = Hit(H, E, 200.f, EKWDamageType::Physical, EKWSkillSlot::Q);
			const float M1 = Hit(H, E, 200.f, EKWDamageType::Magical, EKWSkillSlot::Q);
			const float MR = E->GetAttributes()->GetMagicResist();
			const float MExpect = M0 * (1.f - MR * (1.f - 0.08f)) / FMath::Max(0.01f, 1.f - MR);
			Check(P1 > P0 * 1.02f && FMath::IsNearlyEqual(M1, MExpect, 1.5f), TEXT("penetration"),
				FString::Printf(TEXT("phys %.1f->%.1f  magic %.1f->%.1f (expect %.1f, mr=%.2f)"), P0, P1, M0, M1, MExpect, MR));
			Strip(H);
		}
		// 5. Adaptive Voltage Regulator: two magic hits taken = 2 stacks, 6 % less magic damage.
		{
			HI->AddItem(TEXT("tank_core_voltage_regulator"));
			SetHp(H, 1.f);
			Hit(E, H, 40.f, EKWDamageType::Magical, EKWSkillSlot::Q);
			Hit(E, H, 40.f, EKWDamageType::Magical, EKWSkillSlot::Q);
			Check(H->GetRegulatorStacks() == 2 && FMath::IsNearlyEqual(H->GetMagicStackMultiplier(), 0.94f, 0.001f), TEXT("regulator"),
				FString::Printf(TEXT("stacks=%d mult=%.3f"), H->GetRegulatorStacks(), H->GetMagicStackMultiplier()));
			Strip(H);
		}
		// 6. Thermal Failsafe: dropping below 35 % gives the shield once, then the slot is on cooldown.
		{
			HI->AddItem(TEXT("core_thermal_failsafe"));
			SetHp(H, 0.40f);
			Hit(E, H, H->GetMaxHealth() * 0.08f, EKWDamageType::Pure, EKWSkillSlot::Q);
			const float Sh1 = H->GetShield();
			const float Cd = HI->GetSlotCooldownRemaining(0);
			const float Dr = H->GetFailsafeDamageMult();
			H->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), 0.f);
			Hit(E, H, 20.f, EKWDamageType::Pure, EKWSkillSlot::Q);
			const float Sh2 = H->GetShield();
			Check(FMath::IsNearlyEqual(Sh1, 400.f, 1.f) && Cd > 70.f && FMath::IsNearlyEqual(Dr, 0.8f) && Sh2 <= 0.f, TEXT("failsafe"),
				FString::Printf(TEXT("shield=%.0f cd=%.0f dr=%.2f secondShield=%.0f"), Sh1, Cd, Dr, Sh2));
			Strip(H);
			H->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), 0.f);
		}
		// 7. Combo Macro Pad: a skill cast charges the next basic; the basic deals 40 pure extra and spends the charge.
		{
			HI->AddItem(TEXT("core_macro_pad"));
			SetHp(E, 1.f);
			H->OnItemSkillCast();
			const bool bCharged = H->HasChargedHit();
			const float Hp0 = E->GetHealth();
			const float Dealt = Hit(H, E, 30.f, EKWDamageType::Physical, EKWSkillSlot::Basic, true);
			const float Lost = Hp0 - E->GetHealth();
			Check(bCharged && !H->HasChargedHit() && FMath::IsNearlyEqual(Lost - Dealt, 40.f, 1.f), TEXT("macro-pad"),
				FString::Printf(TEXT("charged=%d after=%d bonus=%.1f"), bCharged ? 1 : 0, H->HasChargedHit() ? 1 : 0, Lost - Dealt));
			Strip(H);
		}
		// 8. Quick-Boot Chip: a takedown cuts 12 % of R's remaining cooldown.
		{
			HI->AddItem(TEXT("core_quickboot_chip"));
			H->StartCooldown(EKWSkillSlot::R, 50.f);
			const float R0 = H->GetCooldownRemaining(EKWSkillSlot::R);
			H->OnTakedown();
			const float R1 = H->GetCooldownRemaining(EKWSkillSlot::R);
			Check(FMath::IsNearlyEqual(R1, R0 * 0.88f, 0.3f), TEXT("quick-boot"), FString::Printf(TEXT("R %.2f -> %.2f"), R0, R1));
			H->StartCooldown(EKWSkillSlot::R, 0.f);
			Strip(H);
		}
		// 9. Sub-Ambient Chiller: an enemy within 6 m attacks slower and is throttled.
		{
			HI->AddItem(TEXT("tank_core_subambient_chiller"));
			const float Interval0 = E->GetAttributes()->GetAttackInterval();
			H->TickItemEffects(0.3f);
			const float Interval1 = E->GetAttributes()->GetAttackInterval();
			Check(FMath::IsNearlyEqual(E->GetAttackSlowPct(), 0.08f) && FMath::IsNearlyEqual(E->GetThrottlePct(), 0.12f) && Interval1 > Interval0 * 1.05f,
				TEXT("chiller-aura"), FString::Printf(TEXT("atkSlow=%.2f throttle=%.2f interval %.3f->%.3f"), E->GetAttackSlowPct(), E->GetThrottlePct(), Interval0, Interval1));
			Strip(H); E->ClearStatusEffects();
		}
		// 10. Hot-Swap Battery: the holder (an ally of itself) in a fight below 30 % gets the shield, once.
		{
			HI->AddItem(TEXT("sup_core_hotswap_battery"));
			SetHp(H, 0.25f);
			Hit(E, H, 20.f, EKWDamageType::Magical, EKWSkillSlot::W); // puts the holder "in a fight"
			H->TickItemEffects(0.3f);
			const float Sh1 = H->GetShield();
			H->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), 0.f);
			H->TickItemEffects(0.3f);
			Check(Sh1 >= 350.f && H->GetShield() <= 0.f, TEXT("hot-swap"), FString::Printf(TEXT("shield=%.0f again=%.0f"), Sh1, H->GetShield()));
			Strip(H);
			SetHp(H, 1.f);
		}
		// 11. Sleep Mode Switch: untouchable and unable to act for 2 s; cooldown 90 s.
		{
			HI->AddItem(TEXT("core_sleep_mode"));
			FText Msg;
			const bool bUsed = HI->TryUseItemSlotAt(0, H->GetActorLocation(), Msg);
			const bool bInvuln = H->GetAbilitySystemComponent()->HasMatchingGameplayTag(KWTags::State_Invulnerable);
			const float Hp0 = H->GetHealth();
			Hit(E, H, 100.f, EKWDamageType::Pure, EKWSkillSlot::Q);
			Check(bUsed && bInvuln && H->IsStunned() && H->GetHealth() >= Hp0 && HI->GetSlotCooldownRemaining(0) > 85.f, TEXT("sleep-mode"),
				FString::Printf(TEXT("used=%d invuln=%d stunned=%d lost=%.0f cd=%.0f"), bUsed ? 1 : 0, bInvuln ? 1 : 0, H->IsStunned() ? 1 : 0, Hp0 - H->GetHealth(), HI->GetSlotCooldownRemaining(0)));
			Strip(H);
		}
		// 12. Thornmail T2: a basic attacker is slowed 15 %.
		{
			EI->AddItem(TEXT("tank_t2_thornmail_chassis"));
			SetHp(E, 1.f);
			H->ClearStatusEffects();
			Hit(H, E, 30.f, EKWDamageType::Physical, EKWSkillSlot::Basic, true);
			Check(H->GetStatus().SlowPct >= 0.149f, TEXT("thornmail-slow"), FString::Printf(TEXT("slow=%.2f"), H->GetStatus().SlowPct));
			Strip(E); H->ClearStatusEffects();
		}
		// 13. Blue Screen Exploit: left at 5 % lives, left at 2 % is shut down; never through untouchable.
		{
			HI->AddItem(TEXT("core_blue_screen"));
			const float Max = E->GetMaxHealth();
			E->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), Max * 0.05f + 50.f);
			Hit(H, E, 50.f, EKWDamageType::Pure, EKWSkillSlot::Q);
			const bool bAliveAbove = !E->IsDead();
			E->SetInvulnerable(1.f);
			E->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), Max * 0.02f + 50.f);
			Hit(H, E, 50.f, EKWDamageType::Pure, EKWSkillSlot::Q);
			const bool bAliveInvuln = !E->IsDead();
			E->GetAbilitySystemComponent()->SetLooseGameplayTagCount(KWTags::State_Invulnerable, 0);
			Hit(H, E, 50.f, EKWDamageType::Pure, EKWSkillSlot::Q);
			const bool bDeadBelow = E->IsDead();
			Check(bAliveAbove && bAliveInvuln && bDeadBelow, TEXT("blue-screen"),
				FString::Printf(TEXT("aliveAt5%%=%d aliveInvuln=%d deadAt2%%=%d"), bAliveAbove ? 1 : 0, bAliveInvuln ? 1 : 0, bDeadBelow ? 1 : 0));
			Strip(H);
		}
		// 14. Every Wave 1 item is in the catalog as a Core Lv.1-5 item with an original name.
		{
			static const TCHAR* Ids[] = { TEXT("core_dust_filter"), TEXT("core_thermal_throttler"), TEXT("tank_core_subambient_chiller"), TEXT("core_chassis_toolkit"),
				TEXT("core_root_access_key"), TEXT("tank_core_voltage_regulator"), TEXT("core_thermal_failsafe"), TEXT("core_sleep_mode"), TEXT("core_macro_pad"),
				TEXT("core_blue_screen"), TEXT("sup_core_hotswap_battery"), TEXT("core_quickboot_chip") };
			int32 Ok = 0;
			for (const TCHAR* Id : Ids)
			{
				const FKWItemDef* D = UKWItemData::Find(Id);
				Ok += (D && D->bIsCoreUpgradeable && D->MaxUpgradeLevel == 5) ? 1 : 0;
			}
			Check(Ok == UE_ARRAY_COUNT(Ids), TEXT("catalog"), FString::Printf(TEXT("%d/%d"), Ok, (int32)UE_ARRAY_COUNT(Ids)));
		}
		H->ClearStatusEffects();
		SetHp(H, 1.f);
		UE_LOG(LogKachiWars, Display, TEXT("KWItemFxTest: DONE pass=%d fail=%d (%.1fs)"), GPass, GFail, H->GetStatusTime() - T0);
	}));

#endif
