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

#endif
