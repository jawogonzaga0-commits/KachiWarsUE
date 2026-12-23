// Kachi Wars — dev-only check of the A / S key orders and the lane minion target priority.
// Run a match without autoplay and call `kw.TestOrders` (e.g. -KWExecAt=30:kw.TestOrders); results go to the log as "KWOrderTest:".
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCameraPawn.h"
#include "KWDefenseTower.h"
#include "EngineUtils.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWItemComponent.h"
#include "KWMinion.h"
#include "KWNewHeroes.h"
#include "KWPlayerController.h"
#include "KWGameState.h"
#include "KWStructures.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

namespace KWOrderTest
{
	struct FState
	{
		TWeakObjectPtr<AKWPlayerController> PC;
		TWeakObjectPtr<AKWUnitBase> Tower;
		TWeakObjectPtr<AKWUnitBase> Minion;
		int32 Step = 0;
		int32 Waits = 0;
		FTimerHandle Timer;
		FVector StopLoc = FVector::ZeroVector;
		float StopHp = 0.f;
	};

	FString Describe(const AKWUnitBase* U)
	{
		return U ? FString::Printf(TEXT("%s(%s hp %.0f)"), *U->GetName(), *UEnum::GetValueAsString(U->GetKind()).RightChop(13), U->GetHealth()) : FString(TEXT("none"));
	}

	void LogHero(const TCHAR* What, const AKWHeroCharacter* H)
	{
		const AKWHeroAIController* C = H->GetHeroController();
		const AKWUnitBase* Target = C && C->GetOrderTarget() ? C->GetOrderTarget() : H->PendingTargetUnit.Get();
		UE_LOG(LogKachiWars, Display, TEXT("KWOrderTest: %s order=%s target=%s speed=%.0f busy=%d hp=%.0f edge=%.0f range=%.0f ready=%d move=%d at=(%.0f,%.0f) tat=(%.0f,%.0f)"), What,
			C ? *UEnum::GetValueAsString(C->GetOrder()) : TEXT("-"), *Describe(Target), H->GetVelocity().Size2D(), H->IsBusy() ? 1 : 0, H->GetHealth(),
			Target ? H->EdgeDistanceTo(Target) : 0.f, H->GetAttackRangeCm(), H->IsBasicAttackReady() ? 1 : 0, C ? (int32)C->GetMoveStatus() : -1,
			H->GetActorLocation().X, H->GetActorLocation().Y, Target ? Target->GetActorLocation().X : 0.f, Target ? Target->GetActorLocation().Y : 0.f);
	}

	void LogMinions(UKWEventsSubsystem* Events)
	{
		int32 OnMinion = 0, OnHero = 0, OnStruct = 0, OnPlayer = 0, Idle = 0, Bad = 0;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWMinion* M = Cast<AKWMinion>(U);
			if (!M || !M->IsTargetable()) continue;
			const AKWUnitBase* T = M->GetCurrentTarget();
			if (!T) { ++Idle; }
			else if (T->GetKind() == EKWUnitKind::Minion) { ++OnMinion; }
			else if (T->IsHero())
			{
				++OnHero;
				const AKWHeroAIController* C = Cast<AKWHeroAIController>(T->GetController());
				if (C && !C->IsBrainEnabled()) ++OnPlayer;
				if (!M->IsSiegeCreep() && Events->FindNearestEnemy(M->GetTeam(), M->GetActorLocation(), 900.f, EKWUnitKind::Minion)) ++Bad;
			}
			else { ++OnStruct; }
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWOrderTest: minions -> minion %d, hero %d (player %d), structure %d, marching %d, hero-while-enemy-minion-near %d"),
			OnMinion, OnHero, OnPlayer, OnStruct, Idle, Bad);
	}

	// kw.TestMove [old]: walk, reverse, re-click nearby; logs how fast the hero reacts and how close it stops. "old" = previous tuning.
	struct FMoveTest { TWeakObjectPtr<AKWPlayerController> PC; FTimerHandle Timer; FVector Start, Goal; double T0 = 0.; int32 Phase = 0; bool bHit = false; };
	FAutoConsoleCommandWithWorldAndArgs MoveCmd(TEXT("kw.TestMove"), TEXT("Measures how the player hero answers move orders; see the log."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AKWPlayerController* PC0 = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H0 = PC0 ? PC0->GetHero() : nullptr;
			if (!H0) return;
			if (AKWHeroAIController* C = H0->GetHeroController(); C && C->IsBrainEnabled()) C->SetBrainEnabled(false);
			PC0->DisableInput(PC0);
			if (Args.Num() > 0)
			{
				UCharacterMovementComponent* M = H0->GetCharacterMovement();
				M->MaxAcceleration = M->BrakingDecelerationWalking = 4096.f;
				M->GroundFriction = 8.f;
			}
			TSharedRef<FMoveTest> S = MakeShared<FMoveTest>();
			S->PC = PC0;
			S->Start = H0->GetActorLocation();
			World->GetTimerManager().SetTimer(S->Timer, FTimerDelegate::CreateLambda([S]()
			{
				AKWPlayerController* PC = S->PC.Get();
				AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
				if (!H) return;
				const double Now = PC->GetWorld()->GetTimeSeconds();
				const float T = (float)(Now - S->T0);
				const float Along = (float)FVector::DotProduct(H->GetVelocity(), (S->Goal - H->GetActorLocation()).GetSafeNormal2D());
				auto Go = [&](const FVector& To) { S->Goal = To; S->T0 = Now; S->bHit = false; ++S->Phase; PC->RequestMoveTo(To); };
				const FVector Side(0.f, 700.f, 0.f);
				if (S->Phase == 0) { Go(S->Start + Side); return; }
				if (!S->bHit && S->Phase <= 2 && Along > 0.9f * H->GetCharacterMovement()->MaxWalkSpeed)
				{
					S->bHit = true;
					UE_LOG(LogKachiWars, Display, TEXT("KWMoveTest: %s: 90%% speed after %.3f s"), S->Phase == 1 ? TEXT("start") : TEXT("reverse"), T);
				}
				if (S->Phase == 1 && T > 0.7f) { Go(S->Start - Side * 0.5f); }
				else if (S->Phase == 2 && T > 0.7f) { Go(S->Goal + FVector(60.f, 0.f, 0.f)); } // a click 60 cm beside the last one
				else if (S->Phase == 3 && T > 0.3f && H->GetVelocity().Size2D() < 5.f)
				{
					UE_LOG(LogKachiWars, Display, TEXT("KWMoveTest: stopped %.0f cm from the last click after %.2f s"), FVector::Dist2D(H->GetActorLocation(), S->Goal), T);
					PC->EnableInput(PC);
					PC->GetWorldTimerManager().ClearTimer(S->Timer);
				}
			}), 0.01f, true);
		}));

	AKWUnitBase* NearestEnemy(UKWEventsSubsystem* Events, const AKWHeroCharacter* H, EKWUnitKind Kind)
	{
		AKWUnitBase* Best = nullptr;
		float BestD = BIG_NUMBER;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			if (U && U->IsTargetable() && U->GetTeam() != H->GetTeam() && U->GetTeam() <= KWTeam::Blue && U->GetKind() == Kind && H->DistanceTo2D(U) < BestD)
			{
				BestD = H->DistanceTo2D(U);
				Best = U;
			}
		}
		return Best;
	}

	void PlaceNextTo(AKWPlayerController* PC, AKWHeroCharacter* H, const AKWUnitBase* U, float Gap)
	{
		const FVector Dir = (H->GetActorLocation() - U->GetActorLocation()).GetSafeNormal2D();
		FVector Loc = U->GetActorLocation() + Dir * (U->GetUnitRadius() + H->GetUnitRadius() + Gap);
		Loc.Z = H->GetActorLocation().Z;
		H->TeleportTo(Loc, (-Dir).Rotation(), false, true);
		if (AKWCameraPawn* Cam = PC->GetCameraPawn()) Cam->CenterOnActor(H, true);
	}

	void Tick(TSharedRef<FState> S)
	{
		AKWPlayerController* PC = S->PC.Get();
		AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
		UKWEventsSubsystem* Events = PC ? UKWEventsSubsystem::Get(PC) : nullptr;
		if (!H || !Events || H->IsDead())
		{
			UE_LOG(LogKachiWars, Warning, TEXT("KWOrderTest: no live player hero at step %d"), S->Step);
			return;
		}
		H->Heal(H->GetMaxHealth(), H, false);
		if (AKWHeroAIController* C = H->GetHeroController(); C && C->IsBrainEnabled()) C->SetBrainEnabled(false);
		PC->DisableInput(PC); // clicks / keys in the test window must not give orders
		const int32 Step = S->Step++;
		LogMinions(Events);
		if (Step == 0)
		{
			S->Tower = NearestEnemy(Events, H, EKWUnitKind::Structure);
			if (S->Tower.IsValid()) PlaceNextTo(PC, H, S->Tower.Get(), 60.f);
		}
		else if (Step == 3 && S->Tower.IsValid())
		{
			const AKWUnitBase* T = S->Tower.Get();
			for (const float Up : { -0.7f, 0.f, 0.7f })
			{
				FVector2D Scr;
				const bool bOn = PC->ProjectWorldLocationToScreen(T->GetActorLocation() + FVector(0, 0, T->GetSimpleCollisionHalfHeight() * Up), Scr, true);
				UE_LOG(LogKachiWars, Display, TEXT("KWOrderTest: A pick on %s at height %.1f (on screen %d, %.0f,%.0f) -> %s"), *Describe(T), Up, bOn ? 1 : 0, Scr.X, Scr.Y, *Describe(PC->PickAttackTargetAtScreen(Scr)));
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWOrderTest: A near the tower base -> %s"), *Describe(PC->FindAttackTargetNear(T->GetActorLocation(), 450.f)));
			PC->RequestAttackTarget(S->Tower.Get(), true);
		}
		else if (Step > 3 && Step < 10) { LogHero(TEXT("A on tower"), H); }
		else if (Step == 10)
		{
			S->StopLoc = H->GetActorLocation();
			S->StopHp = S->Tower.IsValid() ? S->Tower->GetHealth() : 0.f;
			PC->RequestStop();
			LogHero(TEXT("S pressed while attacking"), H);
		}
		else if (Step > 10 && Step < 18) { LogHero(TEXT("after S"), H); }
		else if (Step == 18)
		{
			UE_LOG(LogKachiWars, Display, TEXT("KWOrderTest: S result: moved %.0f cm, tower hp %.0f -> %.0f"), FVector::Dist2D(S->StopLoc, H->GetActorLocation()), S->StopHp, S->Tower.IsValid() ? S->Tower->GetHealth() : 0.f);
			PC->RequestMoveTo(H->GetActorLocation() + FVector(0, 1500, 0));
		}
		else if (Step == 20) { LogHero(TEXT("walking"), H); PC->RequestStop(); }
		else if (Step == 21) { LogHero(TEXT("S while walking"), H); }
		else if (Step == 22)
		{
			// Bring an enemy minion to the tower: A on it must kill it and then go on to the tower.
			if (S->Tower.IsValid()) PlaceNextTo(PC, H, S->Tower.Get(), 60.f);
			S->Minion = NearestEnemy(Events, H, EKWUnitKind::Minion);
			if (!S->Minion.IsValid() && ++S->Waits < 100) { --S->Step; return; } // between waves
			if (S->Minion.IsValid()) S->Minion->TeleportTo(H->GetActorLocation() + FVector(0, 180, 0), FRotator::ZeroRotator, false, true);
			UE_LOG(LogKachiWars, Display, TEXT("KWOrderTest: next A target %s"), *Describe(S->Minion.Get()));
		}
		else if (Step == 23 && S->Minion.IsValid()) { PC->RequestAttackTarget(S->Minion.Get(), true); }
		else if (Step > 23 && Step < 60) { LogHero(TEXT("A on minion"), H); }
		else if (Step >= 60)
		{
			UE_LOG(LogKachiWars, Display, TEXT("KWOrderTest: done"));
			PC->EnableInput(PC);
			PC->GetWorldTimerManager().ClearTimer(S->Timer);
		}
	}

	FAutoConsoleCommandWithWorld Cmd(TEXT("kw.TestOrders"), TEXT("Checks A / S key orders and minion target priority; see the log."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			if (!PC) return;
			TSharedRef<FState> S = MakeShared<FState>();
			S->PC = PC;
			World->GetTimerManager().SetTimer(S->Timer, FTimerDelegate::CreateLambda([S]() { Tick(S); }), 0.4f, true);
		}));

	FString BuildText(const UKWItemComponent* Items)
	{
		TArray<int32> Idx;
		FString S;
		const TArray<FKWBuildGuideStage> Stages = Items->GetSuggestedBuild(3, Idx);
		for (int32 i = 0; i < Stages.Num(); ++i)
		{
			S += FString::Printf(TEXT(" T%d["), Idx[i] + 1);
			for (const FName& Id : Stages[i].ItemIds) S += Id.ToString() + TEXT(" ");
			S += TEXT("]");
		}
		return S.IsEmpty() ? FString(TEXT(" complete")) : S;
	}

	// kw.TestBuild [purchases]: buy the first suggestion again and again and log what the panel suggests next.
	FAutoConsoleCommandWithWorldAndArgs BuildCmd(TEXT("kw.TestBuild"), TEXT("Buys the recommended build step by step; see the log."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			UKWItemComponent* Items = H ? H->GetItems() : nullptr;
			if (!Items) return;
			Items->bRequireShopRange = false;
			const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 40;
			UE_LOG(LogKachiWars, Display, TEXT("KWBuildTest: start%s"), *BuildText(Items));
			for (int32 i = 0; i < Count; ++i)
			{
				Items->SpendGold(Items->GetGold()); // broke: owned Core items must be hidden
				TArray<int32> Idx;
				const TArray<FKWBuildGuideStage> Stages = Items->GetSuggestedBuild(3, Idx);
				if (Stages.Num() == 0) break;
				const FName Id = Stages[0].ItemIds[0];
				Items->AddGold(Items->GetPurchaseCost(Id) + 1);
				const FString Why = Items->GetBuyBlocker(Id).ToString();
				const bool bOk = Items->BuyItem(Id);
				UE_LOG(LogKachiWars, Display, TEXT("KWBuildTest: buy %s %s free slots %d ->%s"), *Id.ToString(), bOk ? TEXT("ok") : *Why, Items->GetFreeSlotCount(), *BuildText(Items));
				if (!bOk) break;
			}
			Items->AddGold(2500.f);
			UE_LOG(LogKachiWars, Display, TEXT("KWBuildTest: with 2500 g%s"), *BuildText(Items));
		}));

	// kw.TestSwap [last class]: switch the player hero through every class twice and check that each body wears its own materials.
	FAutoConsoleCommandWithWorldAndArgs SwapCmd(TEXT("kw.TestSwap"), TEXT("Switches through all hero bodies; see the log."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			if (!H) return;
			TArray<FName> Ids;
			for (const FKWHeroClassDef& D : UKWHeroData::GetClasses()) Ids.Add(D.Id);
			for (int32 i = Ids.Num() - 1; i >= 0; --i) Ids.Add(FName(Ids[i]));
			if (Args.Num() > 0) Ids.Add(FName(*Args[0]));
			int32 Bad = 0;
			for (const FName Id : Ids)
			{
				H->SwapPreviewClass(Id);
				const USkeletalMeshComponent* Mesh = H->GetMesh();
				const TArray<FSkeletalMaterial>& Own = Mesh->GetSkeletalMeshAsset()->GetMaterials();
				for (int32 i = 0; i < Own.Num(); ++i)
				{
					const UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(i));
					const UMaterialInterface* Worn = Mid ? Mid->Parent.Get() : Mesh->GetMaterial(i);
					if (Worn != Own[i].MaterialInterface)
					{
						++Bad;
						UE_LOG(LogKachiWars, Warning, TEXT("KWSwapTest: %s slot %d wears %s, expected %s"), *Id.ToString(), i, *GetNameSafe(Worn), *GetNameSafe(Own[i].MaterialInterface));
					}
				}
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWSwapTest: %d switches, %d wrong materials"), Ids.Num(), Bad);
		}));

	// kw.TestInhibitor: stand next to the enemy inhibitor (alone, then with a minion, then attacking one of its heroes).
	FAutoConsoleCommandWithWorld InhibCmd(TEXT("kw.TestInhibitor"), TEXT("Checks inhibitor damage, ramp and target priority; see the log."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			if (!PC) return;
			TSharedRef<FState> S = MakeShared<FState>();
			S->PC = PC;
			World->GetTimerManager().SetTimer(S->Timer, FTimerDelegate::CreateLambda([S]()
			{
				AKWPlayerController* P = S->PC.Get();
				AKWHeroCharacter* H = P ? P->GetHero() : nullptr;
				UKWEventsSubsystem* Events = P ? UKWEventsSubsystem::Get(P) : nullptr;
				if (!H || !Events || H->IsDead()) return;
				H->Heal(H->GetMaxHealth(), H, false);
				if (AKWHeroAIController* C = H->GetHeroController(); C && C->IsBrainEnabled()) C->SetBrainEnabled(false);
				AKWInhibitor* Inhib = nullptr;
				for (AKWUnitBase* U : Events->GetUnits())
				{
					if (AKWInhibitor* I = Cast<AKWInhibitor>(U); I && I->GetTeam() != H->GetTeam()) Inhib = I;
				}
				if (!Inhib) { UE_LOG(LogKachiWars, Warning, TEXT("KWInhibTest: no enemy inhibitor")); P->GetWorldTimerManager().ClearTimer(S->Timer); return; }
				const int32 Step = S->Step++;
				const FVector Side = H->GetTeam() == KWTeam::Red ? FVector(-1, 0, 0) : FVector(1, 0, 0);
				FVector Spot = Inhib->GetActorLocation() + Side * 700.f; Spot.Z = H->GetActorLocation().Z;
				if (FVector::Dist2D(Spot, H->GetActorLocation()) > 150.f) { H->TeleportTo(Spot, FRotator::ZeroRotator, false, true); if (AKWCameraPawn* Cam = P->GetCameraPawn()) Cam->CenterOnActor(H, true); }
				if (Step == 50 || Step == 60)
				{
					H->GetAbilitySystemComponent()->SetLooseGameplayTagCount(KWTags::State_Guarding, Step == 50 ? 1 : 0);
					UE_LOG(LogKachiWars, Display, TEXT("KWInhibTest: guard %s"), Step == 50 ? TEXT("on") : TEXT("off"));
				}
				if (Step >= 28)
				{
					if (!S->Minion.IsValid() || !S->Minion->IsTargetable() || S->Minion->GetTeam() != H->GetTeam())
					{
						S->Minion = nullptr;
						for (AKWUnitBase* U : Events->GetUnits())
						{
							if (U && U->GetKind() == EKWUnitKind::Minion && U->GetTeam() == H->GetTeam() && U->IsTargetable()) { S->Minion = U; break; }
						}
					}
					if (S->Minion.IsValid())
					{
						S->Minion->Heal(S->Minion->GetMaxHealth(), S->Minion.Get(), false);
						S->Minion->TeleportTo(Inhib->GetActorLocation() + FVector(0, 600, 0), FRotator::ZeroRotator, false, true);
					}
				}
				if (Step == 40)
				{
					if (AKWUnitBase* Enemy = NearestEnemy(Events, H, EKWUnitKind::Hero))
					{
						FKWDamageSpec Hit;
						Hit.RawAmount = 10.f;
						Hit.Type = EKWDamageType::Pure;
						UKWCombat::ApplyDamage(H, Enemy, Hit);
						UE_LOG(LogKachiWars, Display, TEXT("KWInhibTest: hero hits allied hero %s of the inhibitor"), *Enemy->GetDisplayName().ToString());
					}
				}
				UE_LOG(LogKachiWars, Display, TEXT("KWInhibTest: step %d phase %s hp %.0f/%.0f target %s stacks %d x%.1f"), Step, Step < 28 ? TEXT("alone") : (Step < 40 ? TEXT("with-minion") : TEXT("hero-attack")),
					Inhib->GetHealth(), Inhib->GetMaxHealth(), *Describe(Inhib->GetCurrentTarget()), Inhib->GetHitStacks(), AKWInhibitor::DamageMultiplier(Inhib->GetHitStacks()));
				if (Step >= 60) { UE_LOG(LogKachiWars, Display, TEXT("KWInhibTest: done")); P->GetWorldTimerManager().ClearTimer(S->Timer); }
			}), 0.5f, true);
		}));

	// kw.TestItems: buy the lifesteal / tank cores to Lv.5 and measure one 400-damage hit of each type in both directions.
	FAutoConsoleCommandWithWorld ItemCmd(TEXT("kw.TestItems"), TEXT("Measures lifesteal, magic shield and physical reduction; see the log."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			UKWEventsSubsystem* Events = PC ? UKWEventsSubsystem::Get(PC) : nullptr;
			AKWUnitBase* Enemy = H && Events ? NearestEnemy(Events, H, EKWUnitKind::Hero) : nullptr;
			UKWItemComponent* Items = H ? H->GetItems() : nullptr;
			if (!Items || !Enemy) return;
			Items->bRequireShopRange = false;
			auto Measure = [&](const FString& What)
			{
				FString Out;
				for (const EKWDamageType Type : { EKWDamageType::Physical, EKWDamageType::Magical, EKWDamageType::Pure })
				{
					FKWDamageSpec Hit;
					Hit.RawAmount = 400.f;
					Hit.Type = Type;
					H->Heal(H->GetMaxHealth(), H, false);
					const FKWDamageEvent In = UKWCombat::ApplyDamage(Enemy, H, Hit);
					H->SetHealth(H->GetMaxHealth() * 0.55f);
					Enemy->Heal(Enemy->GetMaxHealth(), Enemy, false);
					const float Before = H->GetHealth();
					const FKWDamageEvent OutEv = UKWCombat::ApplyDamage(H, Enemy, Hit);
					Out += FString::Printf(TEXT(" | %s: taken %.0f (shield %.0f), dealt %.0f healed %.0f"), *UEnum::GetValueAsString(Type).RightChop(15),
						In.Amount, In.ShieldAbsorbed, OutEv.Amount, H->GetHealth() - Before);
				}
				UE_LOG(LogKachiWars, Display, TEXT("KWItemTest: %s%s | shield left %.0f"), *What, *Out, H->GetMagicShield());
			};
			Measure(TEXT("no item"));
			for (const FName Id : { FName("core_blood_loop_gpu"), FName("core_soul_drain_chip"), FName("tank_core_arcane_firewall"), FName("tank_core_blast_plate") })
			{
				for (int32 Lv = 1; Lv <= 5; ++Lv)
				{
					Items->AddGold(60000.f);
					const bool bOk = Items->BuyItem(Id);
					if (Lv == 1 || Lv == 5 || !bOk) Measure(FString::Printf(TEXT("%s Lv%d %s"), *Id.ToString(), Lv, bOk ? TEXT("ok") : *Items->GetBuyBlocker(Id).ToString()));
				}
			}
			H->Heal(H->GetMaxHealth(), H, false);
		}));

	// kw.TestTower: five shots of one enemy tower on the player's hero, from full health down.
	FAutoConsoleCommandWithWorld TowerCmd(TEXT("kw.TestTower"), TEXT("Measures tower shots on the player's hero; see the log."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			if (!H) return;
			for (TActorIterator<AKWDefenseTower> It(World); It; ++It)
			{
				if (It->GetTeam() == H->GetTeam()) continue;
				H->Heal(H->GetMaxHealth(), H, false);
				for (int32 I = 0; I < 6; ++I)
				{
					// full health before each shot, so the share of current HP shows the same-target ramp (30%, 40% ... 80%)
					H->Heal(H->GetMaxHealth(), H, false);
					It->AdvanceTargetRamp(H);
					FKWDamageSpec Hit;
					Hit.RawAmount = 130.f;
					Hit.Type = EKWDamageType::Physical;
					const float Before = H->GetHealth();
					UKWCombat::ApplyDamage(*It, H, Hit);
					UE_LOG(LogKachiWars, Display, TEXT("KWTowerTest: shot %d hp %.0f -> %.0f, lost %.0f (%.0f%% of current hp, tower share %.0f%%)"), I + 1, Before, H->GetHealth(),
						Before - H->GetHealth(), 100.f * (Before - H->GetHealth()) / FMath::Max(1.f, Before), 100.f * It->GetHeroHpShare(H));
				}
				return;
			}
		}));

	// kw.TestDamage: every class at Lv 1 / 10 / 20 / 30 with a typical build against a same-level agility hero, then a tank, also with their builds.
	// % of the target's full health: one hit of Q W E D R F, the sum of all six, one attack, one critical attack. kill: seconds of attacking only.
	// ehp: raw physical / magical damage the hero itself can take. Skills with damage over time include all of it. Passives that need
	// stacks, marks or low health are not in the numbers.
	FAutoConsoleCommandWithWorld DamageCmd(TEXT("kw.TestDamage"), TEXT("Measures skills, combo, attack speed kill time and toughness of every hero; see the log."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			UKWEventsSubsystem* Events = PC ? UKWEventsSubsystem::Get(PC) : nullptr;
			AKWHeroCharacter* Enemy = H && Events ? Cast<AKWHeroCharacter>(NearestEnemy(Events, H, EKWUnitKind::Hero)) : nullptr;
			if (!Enemy || !H->GetItems() || !Enemy->GetItems()) return;
			struct FTier { int32 Level; int32 Buys; int32 Ranks[6]; };
			const FTier Tiers[] = { { 1, 0, { 1, 1, 1, 1, 1, 1 } }, { 10, 4, { 3, 3, 2, 3, 2, 1 } }, { 20, 12, { 5, 5, 5, 5, 4, 3 } }, { 30, 40, { 6, 6, 6, 5, 4, 3 } } };
			const EKWSkillSlot Slots[] = { EKWSkillSlot::Q, EKWSkillSlot::W, EKWSkillSlot::E, EKWSkillSlot::D, EKWSkillSlot::R, EKWSkillSlot::F };
			auto Equip = [](AKWHeroCharacter* Who, FName Id, const FTier& Tier)
			{
				UKWItemComponent* Items = Who->GetItems();
				Items->bRequireShopRange = false;
				while (Who->GetHeroLevel() < Tier.Level) Who->AddXp((float)UKWHeroData::XpToNextLevel(Who->GetHeroLevel()));
				for (int32 i = 0; i < UKWItemComponent::NumSlots; ++i) Items->SellItem(i);
				Who->SwapPreviewClass(Id);
				for (int32 i = 0; i < Tier.Buys; ++i)
				{
					TArray<int32> Idx;
					Items->AddGold(400000.f);
					const TArray<FKWBuildGuideStage> Stages = Items->GetSuggestedBuild(3, Idx);
					if (Stages.Num() == 0 || !Items->BuyItem(Stages[0].ItemIds[0])) break;
				}
				Who->RecomputeStats();
			};
			for (const FTier& Tier : Tiers)
			{
				for (const FName Victim : { FName("nova"), FName("aegis") })
				{
					Equip(Enemy, Victim, Tier);
					for (const FKWHeroClassDef& Class : UKWHeroData::GetClasses())
					{
						const FName Id = Class.Id;
						Equip(H, Id, Tier);
						auto Hit = [&](float Raw, EKWDamageType Type, EKWSkillSlot Slot, bool bOverTime = false)
						{
							Enemy->ClearStatusEffects();
							Enemy->SetHealth(Enemy->GetMaxHealth());
							FKWDamageSpec Spec;
							Spec.RawAmount = Raw;
							Spec.Type = Type;
							Spec.Slot = Slot;
							Spec.bDamageOverTime = bOverTime;
							const FKWDamageEvent Ev = UKWCombat::ApplyDamage(H, Enemy, Spec);
							Enemy->SetHealth(Enemy->GetMaxHealth());
							return 100.f * (Ev.Amount + Ev.ShieldAbsorbed) / Enemy->GetMaxHealth();
						};
						FString Out;
						float Combo = 0.f;
						for (int32 i = 0; i < 6; ++i)
						{
							const FKWSkillDef Skill = H->GetSkillDef(Slots[i]);
							const float Raw = H->ComputeSkillDamage(Slots[i], Tier.Ranks[i]);
							float Pct = Skill.DamageType == EKWDamageType::Heal && Class.Passive != EKWHeroPassive::None ? 0.f : Hit(Raw, Skill.DamageType, Slots[i]);
							// burn, bleed and poison of the skill (and of the Kindle passive) with their full length
							if (Skill.DotKind != EKWDotKind::None) Pct += Hit(Raw * Skill.DotPct, Skill.DotKind == EKWDotKind::Burn ? EKWDamageType::Magical : EKWDamageType::Physical, Slots[i], true);
							if (Class.Passive == EKWHeroPassive::Kindle && Pct > 0.f) Pct += Hit(Raw * KWPassive::KindleBurnPct, EKWDamageType::Magical, Slots[i], true);
							Combo += Pct;
							Out += FString::Printf(TEXT(" %c %.0f"), TEXT("QWEDRF")[i], Pct);
						}
						const UKWAttributeSet* A = H->GetAttributes();
						const float Basic = Hit(A->GetAttackDamage(), EKWDamageType::Physical, EKWSkillSlot::Basic);
						const float Crit = Hit(A->GetAttackDamage() * A->GetCritMultiplier(), EKWDamageType::Physical, EKWSkillSlot::Basic);
						const float Dps = FMath::Lerp(Basic, Crit, A->GetCritChance()) / FMath::Max(0.05f, A->GetAttackInterval());
						UE_LOG(LogKachiWars, Display, TEXT("KWDamageTest: Lv%d %s vs %s:%s combo %.0f | basic %.1f crit %.1f kill %.1fs | atk %.0f int %.2f cc %.0f cm %.2f amp %.0f hp %.0f arm %.0f mr %.0f ehp %.0f/%.0f | target hp %.0f"),
							Tier.Level, *Id.ToString(), *Victim.ToString(), *Out, Combo, Basic, Crit, 100.f / FMath::Max(0.01f, Dps),
							A->GetAttackDamage(), A->GetAttackInterval(), A->GetCritChance() * 100.f, A->GetCritMultiplier(), A->GetSpellAmp() * 100.f, H->GetMaxHealth(), A->GetArmor(), A->GetMagicResist() * 100.f,
							H->GetMaxHealth() / UKWCombat::ArmorMultiplier(A->GetArmor()), H->GetMaxHealth() / FMath::Max(0.05f, 1.f - A->GetMagicResist()), Enemy->GetMaxHealth());
					}
				}
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWDamageTest: done"));
		}));

	// kw.TestKill: the player's hero kills the nearest enemy hero (kill announcement card screenshots).
	FAutoConsoleCommandWithWorld KillCmd(TEXT("kw.TestKill"), TEXT("Kills the nearest enemy hero as the player's hero."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* H = PC ? PC->GetHero() : nullptr;
			UKWEventsSubsystem* Events = PC ? UKWEventsSubsystem::Get(PC) : nullptr;
			AKWUnitBase* Enemy = H && Events ? NearestEnemy(Events, H, EKWUnitKind::Hero) : nullptr;
			if (!Enemy) return;
			Enemy->SetHealth(1.f); // one hit cannot kill from full health
			FKWDamageSpec Hit;
			Hit.RawAmount = 100000.f;
			Hit.Type = EKWDamageType::Pure;
			UKWCombat::ApplyDamage(H, Enemy, Hit);
		}));
}

	// Jumps the match clock (server / offline): kw.SetMatchTime 598
	static FAutoConsoleCommandWithWorldAndArgs GSetMatchTime(TEXT("kw.SetMatchTime"), TEXT("Sets the match clock in seconds"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
			if (GS && GS->HasAuthority() && Args.Num() > 0)
			{
				GS->MatchStartTime = GS->GetServerWorldTimeSeconds() - FCString::Atod(*Args[0]);
			}
		}));

#endif
