// Kachi Wars — dev-only check of the skill mana rise and the Breach Leech Exploit item (minus armor + physical & magic lifesteal).
// `kw.TestShred` (e.g. -KWExecAt=10:kw.TestShred): logs every hero's Q..F mana, then gives the local hero the item, hits the nearest
// enemy hero once with physical and once with magical damage, and logs armor shred and the heals. Lines start "KWShredTest:".
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCameraPawn.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWHeroCharacter.h"
#include "KWHeroAIController.h"
#include "KWHeroData.h"
#include "KWItemComponent.h"
#include "KWPlayerController.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "InputAction.h"

// `kw.DumpKeys`: every key mapped in the player's input context, one log line "KWKeys: <key> -> <action>".
static FAutoConsoleCommandWithWorldAndArgs GKWDumpKeys(TEXT("kw.DumpKeys"), TEXT("Logs the live key -> action mappings"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		const AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (!PC || !PC->MappingContext)
		{
			return;
		}
		for (const FEnhancedActionKeyMapping& M : PC->MappingContext->GetMappings())
		{
			UE_LOG(LogKachiWars, Display, TEXT("KWKeys: %s -> %s"), *M.Key.ToString(), M.Action ? *M.Action->GetName() : TEXT("-"));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GKWTestShred(TEXT("kw.TestShred"), TEXT("Mana costs + Breach Leech Exploit check"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		for (const FKWHeroClassDef& C : UKWHeroData::GetClasses())
		{
			const TArray<FKWSkillDef>& K = UKWHeroData::GetClassSkills(C.Id);
			FString M;
			for (const FKWSkillDef& S : K) { M += FString::Printf(TEXT("%.0f "), S.Mana); }
			UE_LOG(LogKachiWars, Display, TEXT("KWShredTest: mana %-10s %s mp=%.0f  %s"), *C.Id.ToString(),
				*UEnum::GetValueAsString(C.Classification).RightChop(14), C.BaseMP, *M);
		}
		AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
		AKWHeroCharacter* Hero = PC ? PC->GetHero() : nullptr;
		UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(World);
		UKWItemComponent* Items = Hero ? Hero->FindComponentByClass<UKWItemComponent>() : nullptr;
		AKWUnitBase* Enemy = (Hero && Ev) ? Ev->FindNearestEnemy(Hero->GetTeam(), Hero->GetActorLocation(), 1000000.f, EKWUnitKind::Hero, true) : nullptr;
		if (!Hero || !Items || !Enemy)
		{
			UE_LOG(LogKachiWars, Warning, TEXT("KWShredTest: needs a local hero and an enemy hero"));
			return;
		}
		const bool bAdded = Items->AddItem(TEXT("core_breach_leech"));
		UE_LOG(LogKachiWars, Display, TEXT("KWShredTest: item added=%d shredStat=%.0f lifesteal=%.2f spell=%.2f"), bAdded ? 1 : 0,
			Hero->GetItemArmorShred(), Hero->GetAttributes()->GetLifesteal(), Hero->GetAttributes()->GetSpellLifesteal());

		const float ArmorBefore = Enemy->GetAttributes()->GetArmor();
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), Hero->GetMaxHealth() * 0.5f);
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const float HpBefore = Hero->GetHealth();
			FKWDamageSpec Spec;
			Spec.RawAmount = 400.f;
			Spec.Type = Pass == 0 ? EKWDamageType::Physical : EKWDamageType::Magical;
			Spec.Slot = Pass == 0 ? EKWSkillSlot::Basic : EKWSkillSlot::Q;
			const FKWDamageEvent E = UKWCombat::ApplyDamage(Hero, Enemy, Spec);
			UE_LOG(LogKachiWars, Display, TEXT("KWShredTest: %s hit dealt=%.0f enemyArmor=%.0f shred=%.0f heal=%.0f"),
				Pass == 0 ? TEXT("physical") : TEXT("magical"), E.Amount, ArmorBefore, Enemy->GetArmorShred(), Hero->GetHealth() - HpBefore);
		}
		// camera lock on the hero, as the Y key does: the HUD should draw the attack range ring
		if (AKWCameraPawn* Cam = PC->GetCameraPawn())
		{
			Cam->SetFollowTarget(Hero);
			Cam->SetLocked(true);
			PC->SelectUnit(Hero);
		}
	}));


// `kw.TestBurn a|b|c` (run with -KWHero=ember, about 10 s apart): a = burn the nearest enemy hero (bots off), b = log that
// burn's damage, cast Searing Heat (E) and burn again, c = log the amped damage and the ratio. Lines start "KWBurnTest:".
namespace KWBurnTestPrivate
{
	static TWeakObjectPtr<AKWHeroCharacter> GTarget;
	static float GHpBefore = 0.f, GFirstLoss = 0.f;
}
static FAutoConsoleCommandWithWorldAndArgs GKWTestBurn(TEXT("kw.TestBurn"), TEXT("Checks Kachi Ember's Searing Heat burn buff"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		using namespace KWBurnTestPrivate;
		AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
		AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
		UKWEventsSubsystem* Events = PC ? UKWEventsSubsystem::Get(PC) : nullptr;
		if (!H || !Events) return;
		const FString Step = Args.Num() > 0 ? Args[0] : TEXT("a");
		const float Burn = 900.f;
		auto Start = [&](AKWHeroCharacter* T)
		{
			T->SetHealth(T->GetMaxHealth());
			GHpBefore = T->GetHealth();
			T->ApplyDamageOverTime(EKWDotKind::Burn, Burn, 2.f, H, EKWSkillSlot::Q);
		};
		if (Step == TEXT("a"))
		{
			AKWHeroCharacter* Best = nullptr;
			for (AKWHeroCharacter* X : Events->GetHeroes())
			{
				if (!X || X == H) continue;
				if (AKWHeroAIController* C = X->GetHeroController()) C->SetBrainEnabled(false);
				if (X->GetTeam() != H->GetTeam() && !Best) Best = X;
			}
			if (!Best) return;
			GTarget = Best;
			// away from both fountains: the middle of the two heroes
			const FVector Mid = (H->GetActorLocation() + Best->GetActorLocation()) * 0.5f;
			H->SetActorLocation(Mid + FVector(-300.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			Best->SetActorLocation(Mid + FVector(300.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			const FKWSkillDef Def = H->GetSkillDef(EKWSkillSlot::E);
			const FKWSkillDef* E = &Def;
			UE_LOG(LogKachiWars, Display, TEXT("KWBurnTest: hero=%s E=%s dash=%.1f dmg=%.0f burnAmp=%.2f/%.1fs"), *H->GetClassDef().Id.ToString(),
				E ? *E->Id.ToString() : TEXT("-"), E ? E->DashDist : -1.f, E ? E->BaseDamage : -1.f, E ? E->BurnAmpPct : -1.f, E ? E->BurnAmpSeconds : -1.f);
			Start(Best);
		}
		else if (AKWHeroCharacter* T = GTarget.Get())
		{
			const float Loss = GHpBefore - T->GetHealth();
			if (Step == TEXT("b"))
			{
				GFirstLoss = Loss;
				H->SetMana(99999.f);
				H->StartCooldown(EKWSkillSlot::E, 0.f);
				const FVector Before = H->GetActorLocation();
				const bool bCast = H->CastSlot(EKWSkillSlot::E, T->GetActorLocation(), T);
				UE_LOG(LogKachiWars, Display, TEXT("KWBurnTest: plain burn loss=%.0f cast=%d"), Loss, bCast ? 1 : 0);
				TWeakObjectPtr<AKWHeroCharacter> WH = H;
				FTimerHandle Tmp;
				World->GetTimerManager().SetTimer(Tmp, [WH, Before, Burn]()
				{
					AKWHeroCharacter* Me = WH.Get();
					AKWHeroCharacter* Tg = GTarget.Get();
					if (!Me || !Tg) return;
					UE_LOG(LogKachiWars, Display, TEXT("KWBurnTest: after cast mult=%.2f moved=%.0fcm"), Me->GetBurnDamageMult(), FVector::Dist2D(Before, Me->GetActorLocation()));
					Tg->SetHealth(Tg->GetMaxHealth());
					GHpBefore = Tg->GetHealth();
					Tg->ApplyDamageOverTime(EKWDotKind::Burn, Burn, 2.f, Me, EKWSkillSlot::Q);
				}, 1.0f, false);
			}
			else
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWBurnTest: amped burn loss=%.0f ratio=%.2f mult=%.2f"), Loss, GFirstLoss > 0.f ? Loss / GFirstLoss : 0.f, H->GetBurnDamageMult());
			}
		}
	}));

#endif
