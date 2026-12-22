// Kachi Wars — dev-only check of every shop item on every hero.
// Run a match and call `kw.TestItemUse` (e.g. -KWExecAt=6:kw.TestItemUse); results go to the log as "KWItemUse:".
// `kw.TestItemUseOnline` runs on a client (-ExecCmds): it waits for its hero, buys a potion, a ticket and a chassis from the server and
// presses their keys; run with -LogCmds="LogKachiWars Verbose" to see the "KWToast:" answers.
// 1) passives: each listed stat of each item must move the hero's attribute. 2) actives: each one must work standing, walking,
// casting and recalling, and must keep its charge when it cannot do anything. 3) blink: from many points of the map.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWItemComponent.h"
#include "KWItems.h"
#include "KWPlayerController.h"
#include "KWGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"

namespace KWItemUseTest
{
	void Empty(AKWHeroCharacter* H)
	{
		UKWItemComponent* Items = H->GetItems();
		Items->bRequireShopRange = false;
		for (int32 i = 0; i < UKWItemComponent::NumSlots; ++i) if (!Items->GetItemInSlot(i).IsNone()) Items->SellItem(i);
	}

	float Attr(const AKWHeroCharacter* H, const FGameplayAttribute& A)
	{
		return H->GetAbilitySystemComponent()->GetNumericAttribute(A);
	}

	/** Stats that the item lists but that change nothing on this hero. */
	FString DeadStats(AKWHeroCharacter* H, const FKWItemDef& D)
	{
		struct FRow { const TCHAR* Name; float Listed; FGameplayAttribute A; };
		const FKWItemStats& S = D.Stats;
		using U = UKWAttributeSet;
		const FRow Rows[] = {
			{ TEXT("atk"), S.Atk, U::GetAttackDamageAttribute() }, { TEXT("attack speed"), S.AttackSpeed + S.Agi, U::GetAttackIntervalAttribute() },
			{ TEXT("armor"), S.Armor + S.Agi, U::GetArmorAttribute() }, { TEXT("move speed"), S.MoveSpeed, U::GetMoveSpeedAttribute() },
			{ TEXT("crit"), S.Crit, U::GetCritChanceAttribute() }, { TEXT("cdr"), S.Cdr, U::GetCooldownReductionAttribute() },
			{ TEXT("spell amp"), S.SpellAmp + S.Int, U::GetSpellAmpAttribute() }, { TEXT("hp"), S.Hp + S.Str, U::GetMaxHealthAttribute() },
			{ TEXT("hp regen"), S.HpRegen, U::GetHealthRegenAttribute() }, { TEXT("mp"), S.Mp + S.Int, U::GetMaxManaAttribute() },
			{ TEXT("mp regen"), S.MpRegen, U::GetManaRegenAttribute() }, { TEXT("magic resist"), S.MagicResist, U::GetMagicResistAttribute() },
			{ TEXT("tenacity"), S.Tenacity, U::GetTenacityAttribute() }, { TEXT("lifesteal"), S.Lifesteal, U::GetLifestealAttribute() },
			{ TEXT("spell lifesteal"), S.SpellLifesteal, U::GetSpellLifestealAttribute() },
		};
		Empty(H);
		H->RecomputeStats();
		TArray<float> Before;
		for (const FRow& R : Rows) Before.Add(Attr(H, R.A));
		if (!H->GetItems()->AddItem(D.Id)) return TEXT("not added");
		FString Out;
		for (int32 i = 0; i < UE_ARRAY_COUNT(Rows); ++i)
		{
			if (Rows[i].Listed > 0.f && FMath::IsNearlyEqual(Before[i], Attr(H, Rows[i].A), 0.0005f)) Out += FString(Out.IsEmpty() ? TEXT("") : TEXT(", ")) + Rows[i].Name;
		}
		return Out;
	}

	enum class ESituation : uint8 { Standing, Walking, Casting, Recalling, FullBars, Num };

	const TCHAR* Name(ESituation S)
	{
		static const TCHAR* N[] = { TEXT("standing"), TEXT("walking"), TEXT("casting"), TEXT("recalling"), TEXT("full bars") };
		return N[(int32)S];
	}

	FAutoConsoleCommandWithWorld Cmd(TEXT("kw.TestItemUse"), TEXT("Tries every item on every hero; see the log."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			UKWItemComponent* Items = H ? H->GetItems() : nullptr;
			UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
			if (!Items || !Nav) { UE_LOG(LogKachiWars, Warning, TEXT("KWItemUse: no player hero or navmesh")); return; }
			const FName OldClass = H->GetClassDef().Id;
			const FVector Home = H->GetActorLocation();
			int32 PassiveChecks = 0, PassiveBad = 0, ActiveChecks = 0, ActiveBad = 0;
			TMap<FString, int32> Seen;

			for (const FKWHeroClassDef& Class : UKWHeroData::GetClasses())
			{
				Empty(H);
				H->SwapPreviewClass(Class.Id);
				for (const FKWItemDef& D : UKWItemData::GetItems())
				{
					++PassiveChecks;
					const FString Dead = DeadStats(H, D);
					if (!Dead.IsEmpty()) { ++PassiveBad; Seen.FindOrAdd(FString::Printf(TEXT("passive %s: %s"), *D.Id.ToString(), *Dead))++; }
					if (D.ActiveId.IsNone()) continue;
					for (int32 s = 0; s < (int32)ESituation::Num; ++s)
					{
						const ESituation Sit = (ESituation)s;
						const bool bPotion = D.ActiveId == TEXT("heal_potion") || D.ActiveId == TEXT("mana_drink");
						if (Sit == ESituation::FullBars && !bPotion) continue;
						Empty(H);
						H->CancelRecall();
						H->ClearStun(); // Sleep Mode Switch stuns its user for 2 s; every case here starts able to act
						H->TeleportTo(Home, FRotator::ZeroRotator, false, true);
						Items->AddItem(D.Id);
						const float Part = Sit == ESituation::FullBars ? 1.f : 0.4f;
						H->SetHealth(H->GetMaxHealth() * Part);
						H->SetMana(H->GetMaxMana() * Part);
						if (Sit == ESituation::Walking && H->GetHeroController()) H->GetHeroController()->IssueMove(Home + FVector(600, 0, 0));
						if (Sit == ESituation::Casting) H->CastSlot(EKWSkillSlot::Q, Home + FVector(400, 0, 0));
						if (Sit == ESituation::Recalling) H->BeginRecall(4.f);
						const float Hp = H->GetHealth(), Mp = H->GetMana();
						const int32 Charges = Items->GetSlotCharges(0);
						const bool bOk = Items->UseItemSlotAt(0, Home + FVector(500, 300, 0));
						const bool bKept = Items->GetItemInSlot(0) == D.Id && Items->GetSlotCharges(0) == Charges;
						FString Why;
						if (Sit == ESituation::FullBars) { if (!bKept) Why = TEXT("used up a charge without any effect"); }
						else if (!bOk) Why = TEXT("refused");
						else if (D.ActiveId == TEXT("heal_potion") && H->GetHealth() <= Hp) Why = TEXT("no heal");
						else if (D.ActiveId == TEXT("mana_drink") && H->GetMana() <= Mp) Why = TEXT("no mana");
						else if (D.ActiveId == TEXT("overclock") && H->GetOverdriveRemaining() <= 0.f) Why = TEXT("no overdrive");
						else if (D.ActiveId == TEXT("fortress_stance") && !H->HasFortressStance()) Why = TEXT("no fortress");
						else if (D.ActiveId == TEXT("blink") && FVector::Dist2D(H->GetActorLocation(), Home) < 100.f) Why = TEXT("did not move");
						else if (D.ActiveId == TEXT("sleep_mode") && !(H->IsStunned() && H->GetAbilitySystemComponent()->HasMatchingGameplayTag(KWTags::State_Invulnerable))) Why = TEXT("no stasis");
						else if (D.ActiveId == TEXT("town_portal"))
						{
							if (!H->IsRecalling()) Why = TEXT("not recalling");
							H->CancelRecall(); // what a hit or a step does
							if (Items->GetItemInSlot(0) != D.Id) Why = TEXT("ticket lost when the recall is interrupted");
						}
						++ActiveChecks;
						if (!Why.IsEmpty()) { ++ActiveBad; Seen.FindOrAdd(FString::Printf(TEXT("active %s, %s: %s"), *D.Id.ToString(), Name(Sit), *Why))++; }
					}
				}
			}

			H->ClearStun();
			// Blink from random walkable points, the way heroes stand next to walls, towers and map edges.
			int32 Tries = 0, Refused = 0, Off = 0, OffRefused = 0, BadLanding = 0;
			FRandomStream Rng(7);
			Empty(H);
			const FVector2D C = UKWCombat::ArenaBounds.GetCenter(), Ext = UKWCombat::ArenaBounds.GetExtent();
			const float Half = H->GetSimpleCollisionHalfHeight();
			for (int32 i = 0; i < 3000 && Tries < 800; ++i)
			{
				FNavLocation L;
				if (!Nav->ProjectPointToNavigation(FVector(C.X + Rng.FRandRange(-0.95f, 0.95f) * Ext.X, C.Y + Rng.FRandRange(-0.95f, 0.95f) * Ext.Y, Home.Z), L, FVector(300.f, 300.f, 300.f))) continue;
				const FVector Dir = FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f).Vector();
				// every second try stands pushed off the navmesh edge, as knockbacks and crowds do
				const bool bOff = i % 2 == 1;
				const FVector Stand = L.Location + (bOff ? FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f).Vector() * 110.f : FVector::ZeroVector) + FVector(0, 0, Half);
				H->SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);
				++Tries;
				Off += bOff ? 1 : 0;
				const bool bMoved = H->BlinkTo(Stand + Dir * 1000.f, 1400.f, false);
				if (!bMoved) { ++Refused; OffRefused += bOff ? 1 : 0; }
				FNavLocation Land;
				if (bMoved && !Nav->ProjectPointToNavigation(H->GetActorLocation() - FVector(0, 0, Half), Land, FVector(30.f, 30.f, 120.f))) ++BadLanding;
			}
			H->TeleportTo(Home, FRotator::ZeroRotator, false, true);
			H->SwapPreviewClass(OldClass);

			// Every refusal must say why.
			int32 Silent = 0;
			auto Refuse = [&](const TCHAR* What)
			{
				FText Msg;
				const bool bOk = Items->TryUseItemSlotAt(0, Home + FVector(500, 0, 0), Msg);
				if (bOk || Msg.IsEmpty()) ++Silent;
				UE_LOG(LogKachiWars, Display, TEXT("KWItemUse: %s: %s \"%s\""), What, bOk ? TEXT("USED") : TEXT("refused"), *Msg.ToString());
			};
			Empty(H);
			Items->AddItem(TEXT("champion_belt"));
			Refuse(TEXT("passive item"));
			Empty(H);
			Items->AddItem(TEXT("greater_healing_potion"));
			H->SetHealth(H->GetMaxHealth());
			Refuse(TEXT("potion at full health"));
			H->SetHealth(H->GetMaxHealth() * 0.3f);
			Items->UseItemSlotAt(0, Home);
			Refuse(TEXT("potion on cooldown"));
			Empty(H);
			Items->AddItem(TEXT("blink_charm"));
			for (AKWUnitBase* U : UKWEventsSubsystem::Get(World)->GetUnits())
			{
				if (!U || !U->IsHero() || U->GetTeam() == H->GetTeam() || U->IsDead()) continue;
				FKWDamageSpec Hit;
				Hit.RawAmount = 20.f;
				UKWCombat::ApplyDamage(U, H, Hit);
				Refuse(TEXT("blink after a hero hit"));
				break;
			}

			// A ticket that runs its whole channel brings the hero home and is used up.
			Empty(H);
			Items->AddItem(TEXT("town_portal_scroll"));
			Items->UseItemSlotAt(0, Home);
			FTimerHandle T;
			World->GetTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(H, [H, Home]()
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWItemUse: ticket channel finished: moved %.0f m, ticket %s"), FVector::Dist2D(H->GetActorLocation(), Home) / 100.f,
					H->GetItems()->HasItem(TEXT("town_portal_scroll")) ? TEXT("STILL THERE") : TEXT("used up"));
			}), 3.5f, false);
			Seen.ValueSort([](int32 A, int32 B) { return A > B; });
			for (const TPair<FString, int32>& P : Seen) UE_LOG(LogKachiWars, Display, TEXT("KWItemUse: %s (%d heroes)"), *P.Key, P.Value);
			UE_LOG(LogKachiWars, Display, TEXT("KWItemUse: done, passives %d/%d bad, actives %d/%d bad, blink refused %d/%d (%d/%d next to edges), landed off the floor %d, silent refusals %d"),
				PassiveBad, PassiveChecks, ActiveBad, ActiveChecks, Refused, Tries, OffRefused, Off, BadLanding, Silent);
		}));

	FAutoConsoleCommand OnlineCmd(TEXT("kw.TestItemUseOnline"), TEXT("Client side: buys items and presses their keys; see the log."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			TSharedRef<int32> Step = MakeShared<int32>(0);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
			{
				AKWPlayerController* PC = nullptr;
				for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
				{
					if (Ctx.World() && Ctx.World()->GetNetMode() == NM_Client) PC = Cast<AKWPlayerController>(Ctx.World()->GetFirstPlayerController());
				}
				AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
				UKWItemComponent* Items = H ? H->GetItems() : nullptr;
				if (!Items) return true;
				static const FName Buys[] = { TEXT("greater_healing_potion"), TEXT("town_portal_scroll"), TEXT("mana_crystal") };
				const int32 S = (*Step)++;
				if (S < 3) PC->RequestBuyItem(Buys[S]);
				else if (S < 6) PC->RequestUseItemSlotAt(S - 3, false, FVector::ZeroVector);
				UE_LOG(LogKachiWars, Display, TEXT("KWItemUse online: step %d hp %.0f/%.0f gold %.0f recalling %d slots [%s]"), S, H->GetHealth(), H->GetMaxHealth(), Items->GetGold(), H->IsRecalling() ? 1 : 0,
					*FString::JoinBy(Items->GetSlots(), TEXT(","), [](const FName& N) { return N.IsNone() ? FString(TEXT("-")) : N.ToString(); }));
				return S < 9;
			}), 1.f);
		}));
}

#endif
