// Kachi Wars — dev-only check that a world boss (Boss Jensen by default) fights back against the heroes hitting it.
// Run a match with -KWAutoPlay and call `kw.TestBoss [lisa]` (e.g. -KWExecAt=40:kw.TestBoss); results go to the log as "KWBossTest:".
//   Three allied heroes stop thinking and are placed around the boss pit (8 m, 10 m and 14 m out). The boss is healed and starts at home.
//   0-8 s:   only the RANGED hero (the one with the longest attack range) shoots the boss from outside its 9.5 m aggro radius.
//   8-16 s:  the melee hero joins in close (more damage, so more threat).
//   16-24 s: the melee hero walks away; the ranged hero keeps shooting.
// Every 0.5 s it logs the boss target and which heroes the boss hit; the summary lists, per hero, how many seconds it attacked
// the boss and how many boss hits it took. A hero that attacks and takes 0 hits = the bug.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "EngineUtils.h"
#include "KWEventsSubsystem.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWNeutralUnit.h"
#include "KWPlayerController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace KWBossAggroTest
{
	struct FHeroTrack
	{
		TWeakObjectPtr<AKWHeroCharacter> Hero;
		FString Role;
		float AttackSeconds = 0.f;
		int32 BossHits = 0;
		float LastHp = 0.f;
		float TargetedSeconds = 0.f;
	};

	struct FState
	{
		TWeakObjectPtr<AKWWorldBoss> Boss;
		TArray<FHeroTrack> Heroes; // 0 ranged, 1 melee, 2 bystander (player)
		FTimerHandle Timer;
		double T0 = 0.0;
		double NextLog = 0.0;
	};

	void Place(AKWHeroCharacter* H, const FVector& Home, float Dist, float AngDeg, UWorld* World)
	{
		const FVector Dir = FRotator(0.f, AngDeg, 0.f).Vector();
		FVector P = Home + Dir * Dist;
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			FNavLocation L;
			if (Nav->ProjectPointToNavigation(P, L, FVector(400.f, 400.f, 1500.f)))
			{
				P = L.Location;
			}
		}
		H->TeleportTo(P + FVector(0.f, 0.f, H->GetSimpleCollisionHalfHeight() + 5.f), (-Dir).Rotation(), false, true);
	}

	FAutoConsoleCommandWithWorldAndArgs BossCmd(TEXT("kw.TestBoss"), TEXT("Checks that a world boss hits back the heroes attacking it; see the log."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const bool bLisa = Args.Num() > 0 && Args[0].Equals(TEXT("lisa"), ESearchCase::IgnoreCase);
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* P = PC ? PC->GetHero() : nullptr;
			const UKWEventsSubsystem* Events = World ? UKWEventsSubsystem::Get(World) : nullptr;
			AKWWorldBoss* Boss = nullptr;
			for (TActorIterator<AKWWorldBoss> It(World); It; ++It)
			{
				if (It->IsTargetable() && It->GetDisplayName().ToString().Contains(bLisa ? TEXT("Lisa") : TEXT("Jensen")))
				{
					Boss = *It;
				}
			}
			if (!P || !Events || !Boss)
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWBossTest: missing player / boss"));
				return;
			}
			// The two allied bots with the longest and the shortest attack range.
			AKWHeroCharacter* Ranged = nullptr;
			AKWHeroCharacter* Melee = nullptr;
			for (AKWHeroCharacter* H : Events->GetHeroes())
			{
				if (!H || H == P || H->GetTeam() != P->GetTeam() || H->IsDead()) continue;
				if (!Ranged || H->GetAttackRangeCm() > Ranged->GetAttackRangeCm()) Ranged = H;
			}
			for (AKWHeroCharacter* H : Events->GetHeroes())
			{
				if (!H || H == P || H == Ranged || H->GetTeam() != P->GetTeam() || H->IsDead()) continue;
				if (!Melee || H->GetAttackRangeCm() < Melee->GetAttackRangeCm()) Melee = H;
			}
			if (!Ranged || !Melee)
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWBossTest: need two live allied bots"));
				return;
			}
			PC->DisableInput(PC);
			TSharedRef<FState> S = MakeShared<FState>();
			S->Boss = Boss;
			const FVector Home = Boss->HomeLocation;
			Boss->TeleportTo(Home + FVector(0.f, 0.f, Boss->GetSimpleCollisionHalfHeight() + 5.f), Boss->GetActorRotation(), false, true);
			Boss->Heal(Boss->GetMaxHealth(), Boss, false);
			const float Yaw0 = (FVector::ZeroVector - Home).GetSafeNormal2D().Rotation().Yaw; // toward the arena centre
			AKWHeroCharacter* List[3] = { Ranged, Melee, P };
			const TCHAR* Roles[3] = { TEXT("ranged"), TEXT("melee"), TEXT("bystander") };
			const float Dists[3] = { 1000.f, 800.f, 1400.f };
			const float Angs[3] = { Yaw0 - 25.f, Yaw0 + 25.f, Yaw0 };
			for (int32 i = 0; i < 3; ++i)
			{
				AKWHeroCharacter* H = List[i];
				if (AKWHeroAIController* C = H->GetHeroController())
				{
					C->SetBrainEnabled(false);
					C->IssueStop();
				}
				H->bAutoAttackEnabled = false;
				Place(H, Home, Dists[i], Angs[i], World);
				H->Heal(H->GetMaxHealth(), H, false);
				FHeroTrack T;
				T.Hero = H;
				T.Role = Roles[i];
				T.LastHp = H->GetHealth();
				S->Heroes.Add(T);
				UE_LOG(LogKachiWars, Display, TEXT("KWBossTest: %s = %s (range %.1f m) at %.1f m from %s"), Roles[i], *H->GetDisplayName().ToString(),
					H->GetAttackRangeCm() / 100.f, FVector::Dist2D(H->GetActorLocation(), Home) / 100.f, *Boss->GetDisplayName().ToString());
			}
			S->T0 = World->GetTimeSeconds();
			TWeakObjectPtr<UWorld> WeakWorld = World;
			World->GetTimerManager().SetTimer(S->Timer, FTimerDelegate::CreateLambda([S, WeakWorld]()
			{
				UWorld* W = WeakWorld.Get();
				AKWWorldBoss* B = S->Boss.Get();
				if (!W || !B)
				{
					return;
				}
				const double Now = W->GetTimeSeconds();
				const float Tm = (float)(Now - S->T0);
				const bool bDone = Tm >= 24.f || B->IsDead();
				// Orders by phase.
				for (int32 i = 0; i < S->Heroes.Num(); ++i)
				{
					FHeroTrack& T = S->Heroes[i];
					AKWHeroCharacter* H = T.Hero.Get();
					AKWHeroAIController* C = H ? H->GetHeroController() : nullptr;
					if (!H || !C || H->IsDead()) continue;
					const bool bAttack = (i == 0) || (i == 1 && Tm >= 8.f && Tm < 16.f);
					if (bAttack && C->GetOrderTarget() != B)
					{
						C->IssueAttack(B);
					}
					else if (!bAttack && i == 1 && Tm >= 16.f && C->GetOrder() != EKWOrder::Move)
					{
						C->IssueMove(B->HomeLocation + (H->GetActorLocation() - B->HomeLocation).GetSafeNormal2D() * 2600.f);
					}
					if (bAttack && C->GetOrderTarget() == B && H->EdgeDistanceTo(B) <= H->GetAttackRangeCm() + 30.f)
					{
						T.AttackSeconds += 0.25f;
					}
					if (B->GetAggroTarget() == H)
					{
						T.TargetedSeconds += 0.25f;
					}
					TArray<AKWUnitBase*> Atk;
					H->GetRecentAttackers(0.25f, Atk);
					if (Atk.Contains(B))
					{
						++T.BossHits;
					}
					if (H->GetHealthPct() < 0.5f)
					{
						H->Heal(H->GetMaxHealth(), H, false);
					}
				}
				if (Now >= S->NextLog || bDone)
				{
					S->NextLog = Now + 0.5;
					FString Line;
					for (const FHeroTrack& T : S->Heroes)
					{
						const AKWHeroCharacter* H = T.Hero.Get();
						if (!H) continue;
						Line += FString::Printf(TEXT(" | %s d=%.1f thr=%.0f hits=%d"), *T.Role, B->DistanceTo2D(H) / 100.f, 0.f, T.BossHits);
					}
					const AKWUnitBase* AT = B->GetAggroTarget();
					FString Who = TEXT("-");
					for (const FHeroTrack& T : S->Heroes) { if (AT && T.Hero.Get() == AT) Who = T.Role; }
					UE_LOG(LogKachiWars, Display, TEXT("KWBossTest: t=%.1f boss hp %.0f%% home %.1f m target=%s%s"), Tm, B->GetHealthPct() * 100.f,
						FVector::Dist2D(B->GetActorLocation(), B->HomeLocation) / 100.f, *Who, *Line);
				}
				if (!bDone)
				{
					return;
				}
				for (const FHeroTrack& T : S->Heroes)
				{
					const AKWHeroCharacter* H = T.Hero.Get();
					UE_LOG(LogKachiWars, Display, TEXT("KWBossTest: RESULT %s %s attacked %.1f s, targeted by boss %.1f s, boss hits %d -> %s"),
						*T.Role, H ? *H->GetDisplayName().ToString() : TEXT("?"), T.AttackSeconds, T.TargetedSeconds, T.BossHits,
						T.AttackSeconds > 2.f ? (T.BossHits > 0 ? TEXT("FIGHTS BACK") : TEXT("IGNORED (bug)")) : TEXT("did not attack"));
				}
				W->GetTimerManager().ClearTimer(S->Timer);
			}), 0.25f, true);
		}));
}

#endif
