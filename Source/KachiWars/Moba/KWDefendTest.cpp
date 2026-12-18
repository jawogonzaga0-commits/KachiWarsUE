// Kachi Wars — dev-only check of the bots' defend-ally behaviour (answer an attack on the player, help on a boss).
// Run a match with -KWAutoPlay and call `kw.TestDefend` (e.g. -KWExecAt=40:kw.TestDefend); results go to the log as "KWDefendTest:".
//   Phase 1 (15 s): the player's hero stops (brain off), an enemy bot is teleported 4 m away and ordered to attack it. Every allied
//                   bot within 42 m is timed: seconds until it takes the Defend goal, seconds until the attacker is in its attack
//                   range, metres walked vs straight-line distance (detours around walls), and stalls (< 0.6 m in 1 s while moving).
//   Phase 2 (15 s): the player's hero is placed 7 m from the nearest world boss and attacks it; same timings for the boss.
// The player's hero is kept at full health so each phase runs its full length.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWArenaDirector.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWNeutralUnit.h"
#include "KWPlayerController.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

namespace KWDefendTest
{
	struct FTrack
	{
		TWeakObjectPtr<AKWHeroCharacter> Bot;
		float StartDist = 0.f;
		float PlayerDist = 0.f;
		float Respond = -1.f;
		float Reach = -1.f;
		float Walked = 0.f;
		int32 Stalls = 0;
		FVector Last = FVector::ZeroVector;
		FVector StallLoc = FVector::ZeroVector;
		double StallTime = 0.0;
	};

	struct FState
	{
		TWeakObjectPtr<AKWHeroCharacter> Player;
		TWeakObjectPtr<AKWHeroCharacter> Attacker;
		TWeakObjectPtr<AKWUnitBase> Target; // unit the bots should fight
		TArray<FTrack> Tracks;
		FTimerHandle Timer;
		double T0 = 0.0;
		int32 Phase = 0;
		double NextLog = 0.0;
	};

	void BeginTracks(FState& S, UWorld* World, const TCHAR* What)
	{
		S.Tracks.Reset();
		S.T0 = World->GetTimeSeconds();
		S.NextLog = 0.0;
		AKWHeroCharacter* P = S.Player.Get();
		const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(World);
		if (!P || !Events)
		{
			return;
		}
		for (AKWHeroCharacter* H : Events->GetHeroes())
		{
			if (!H || H == P || H->GetTeam() != P->GetTeam() || H->IsDead())
			{
				continue;
			}
			FTrack T;
			T.Bot = H;
			T.StartDist = H->DistanceTo2D(S.Target.Get());
			T.PlayerDist = H->DistanceTo2D(P);
			T.Last = T.StallLoc = H->GetActorLocation();
			T.StallTime = S.T0;
			S.Tracks.Add(T);
			UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: [%s] ally %s starts %.0f m from the target (%s, hp %.0f%%)"), What,
				*H->GetDisplayName().ToString(), T.StartDist / 100.f, T.PlayerDist <= 4200.f ? TEXT("in 42 m response radius") : TEXT("outside radius"),
				H->GetHealthPct() * 100.f);
		}
	}

	/** Returns true when the phase is over. */
	bool TickTracks(FState& S, UWorld* World, const TCHAR* What, float Duration)
	{
		const double Now = World->GetTimeSeconds();
		const float Elapsed = (float)(Now - S.T0);
		AKWUnitBase* Target = S.Target.Get();
		const bool bTargetGone = !Target || Target->IsDead();
		for (FTrack& T : S.Tracks)
		{
			AKWHeroCharacter* B = T.Bot.Get();
			if (!B || B->IsDead())
			{
				continue;
			}
			const FVector L = B->GetActorLocation();
			T.Walked += FVector::Dist2D(L, T.Last);
			T.Last = L;
			const AKWHeroAIController* C = B->GetHeroController();
			if (T.Respond < 0.f && C && C->GetGoal() == EKWBotGoal::Defend)
			{
				T.Respond = Elapsed;
			}
			if (T.Reach < 0.f && Target && B->EdgeDistanceTo(Target) <= B->GetAttackRangeCm() + 60.f)
			{
				T.Reach = Elapsed;
			}
			// A stall = wants to walk (Move order, or Attack on a unit out of range) but made < 0.6 m in 1 s.
			const AKWUnitBase* OT = C ? C->GetOrderTarget() : nullptr;
			const bool bMoving = C && !B->IsBusy() && !B->IsStunned() && (C->GetOrder() == EKWOrder::Move
				|| (C->GetOrder() == EKWOrder::Attack && OT && B->EdgeDistanceTo(OT) > B->GetAttackRangeCm() + 60.f));
			if (!bMoving || FVector::Dist2D(L, T.StallLoc) > 60.f)
			{
				T.StallLoc = L;
				T.StallTime = Now;
			}
			else if (Now - T.StallTime >= 1.0)
			{
				++T.Stalls;
				T.StallLoc = L;
				T.StallTime = Now;
				UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: [%s] %s stalled at (%.1f, %.1f) m"), What, *B->GetDisplayName().ToString(), L.X / 100.f, L.Y / 100.f);
			}
			if (Now >= S.NextLog)
			{
				UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: [%s] t=%.1f %s goal=%s order=%s tgt=%s tgtEdge=%.1f range=%.1f vel=%.0f busy=%d d=%.1f m at=(%.1f, %.1f)"), What, Elapsed,
					*B->GetDisplayName().ToString(), C ? *UEnum::GetValueAsString(C->GetGoal()) : TEXT("-"),
					C ? *UEnum::GetValueAsString(C->GetOrder()) : TEXT("-"), C && C->GetOrderTarget() ? *C->GetOrderTarget()->GetName() : TEXT("-"),
					OT ? B->EdgeDistanceTo(OT) / 100.f : -1.f, B->GetAttackRangeCm() / 100.f, B->GetVelocity().Size2D(), B->IsBusy() ? 1 : 0,
					Target ? B->DistanceTo2D(Target) / 100.f : -1.f, L.X / 100.f, L.Y / 100.f);
			}
		}
		if (Now >= S.NextLog)
		{
			S.NextLog = Now + 1.0;
		}
		if (Elapsed < Duration && !bTargetGone)
		{
			return false;
		}
		int32 InRadius = 0, Responded = 0, Reached = 0, Stalls = 0;
		float SumResp = 0.f, SumReach = 0.f;
		for (const FTrack& T : S.Tracks)
		{
			const AKWHeroCharacter* B = T.Bot.Get();
			UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: [%s] RESULT %s start %.0f m, respond %.1f s, reach %.1f s, walked %.0f m (%.2fx straight), stalls %d"),
				What, B ? *B->GetDisplayName().ToString() : TEXT("?"), T.StartDist / 100.f, T.Respond, T.Reach, T.Walked / 100.f,
				T.StartDist > 1.f ? T.Walked / T.StartDist : 0.f, T.Stalls);
			if (T.PlayerDist <= 4200.f)
			{
				++InRadius;
				if (T.Respond >= 0.f) { ++Responded; SumResp += T.Respond; }
				if (T.Reach >= 0.f) { ++Reached; SumReach += T.Reach; }
				Stalls += T.Stalls;
			}
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: [%s] SUMMARY %d allies in radius, %d responded (avg %.1f s), %d reached the fight (avg %.1f s), %d stalls, target %s after %.1f s"),
			What, InRadius, Responded, Responded ? SumResp / Responded : 0.f, Reached, Reached ? SumReach / Reached : 0.f, Stalls,
			bTargetGone ? TEXT("dead") : TEXT("alive"), Elapsed);
		return true;
	}

	FAutoConsoleCommandWithWorld DefendCmd(TEXT("kw.TestDefend"), TEXT("Times how allied bots answer an attack on the player and join a boss fight; see the log."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			AKWHeroCharacter* P = PC ? PC->GetHero() : nullptr;
			const UKWEventsSubsystem* Events = World ? UKWEventsSubsystem::Get(World) : nullptr;
			if (!P || !Events)
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWDefendTest: no player hero"));
				return;
			}
			AKWHeroCharacter* Enemy = nullptr;
			float BestD = BIG_NUMBER;
			for (AKWHeroCharacter* H : Events->GetHeroes())
			{
				if (H && H->GetTeam() != P->GetTeam() && !H->IsDead() && H->DistanceTo2D(P) < BestD)
				{
					BestD = H->DistanceTo2D(P);
					Enemy = H;
				}
			}
			if (!Enemy)
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KWDefendTest: no live enemy hero"));
				return;
			}
			if (AKWHeroAIController* C = P->GetHeroController())
			{
				C->SetBrainEnabled(false);
				C->IssueStop();
			}
			P->bAutoAttackEnabled = false; // the player stands still and lets the allies do the fighting
			// Everyone starts at full health so the retreat rule (< 22 %) does not hide the response being measured.
			for (AKWHeroCharacter* H : Events->GetHeroes())
			{
				if (H && !H->IsDead())
				{
					H->Heal(H->GetMaxHealth(), H, false);
				}
			}
			PC->DisableInput(PC);
			// Stage the fight in the middle of the map (Classic: the centre dais and its pillars; lane maps: mid lane), so allies
			// have to path around walls and obstacles to get there.
			if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
			{
				FNavLocation Mid;
				if (Nav->ProjectPointToNavigation(FVector(0.f, 0.f, P->GetActorLocation().Z), Mid, FVector(1500.f, 1500.f, 2000.f)))
				{
					P->TeleportTo(Mid.Location + FVector(0.f, 0.f, P->GetSimpleCollisionHalfHeight() + 5.f), P->GetActorRotation(), false, true);
				}
			}
			const FVector PL = P->GetActorLocation();
			const FVector Side = P->GetActorForwardVector().GetSafeNormal2D();
			Enemy->TeleportTo(PL + Side * 400.f + FVector(0.f, 0.f, 10.f), (-Side).Rotation(), false, true);
			if (AKWHeroAIController* EC = Enemy->GetHeroController())
			{
				EC->SetBrainEnabled(false);
				EC->IssueAttack(P);
			}
			TSharedRef<FState> S = MakeShared<FState>();
			S->Player = P;
			S->Attacker = Enemy;
			S->Target = Enemy;
			UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: phase 1 — %s attacks the player at (%.1f, %.1f) m"), *Enemy->GetDisplayName().ToString(), PL.X / 100.f, PL.Y / 100.f);
			BeginTracks(*S, World, TEXT("hero"));
			TWeakObjectPtr<UWorld> WeakWorld = World;
			World->GetTimerManager().SetTimer(S->Timer, FTimerDelegate::CreateLambda([S, WeakWorld]()
			{
				UWorld* W = WeakWorld.Get();
				AKWHeroCharacter* Pl = S->Player.Get();
				if (!W || !Pl)
				{
					return;
				}
				if (!Pl->IsDead())
				{
					Pl->Heal(Pl->GetMaxHealth(), Pl, false);
				}
				if (S->Phase == 0)
				{
					if (AKWHeroCharacter* E = S->Attacker.Get(); E && !E->IsDead())
					{
						// Keep the attacker alive until the first ally reaches it, so arrival times can be measured.
						bool bAnyReached = false;
						for (const FTrack& T : S->Tracks) { bAnyReached |= T.Reach >= 0.f; }
						if (!bAnyReached)
						{
							E->Heal(E->GetMaxHealth(), E, false);
						}
						if (AKWHeroAIController* EC = E->GetHeroController(); EC && EC->GetOrderTarget() != Pl)
						{
							EC->IssueAttack(Pl);
						}
					}
					if (!TickTracks(*S, W, TEXT("hero"), 15.f))
					{
						return;
					}
					if (AKWHeroCharacter* E = S->Attacker.Get())
					{
						if (AKWHeroAIController* EC = E->GetHeroController()) EC->SetBrainEnabled(true);
					}
					// Phase 2: the player attacks the nearest world boss.
					const AKWGameMode* GM = W->GetAuthGameMode<AKWGameMode>();
					AKWArenaDirector* Dir = GM ? GM->GetArenaDirector() : nullptr;
					AKWWorldBoss* Boss = Dir ? Dir->GetNearestBoss(Pl->GetActorLocation()) : nullptr;
					if (!Boss || !Boss->IsTargetable())
					{
						UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: no world boss on this map — boss phase skipped"));
						W->GetTimerManager().ClearTimer(S->Timer);
						return;
					}
					const FVector BL = Boss->GetActorLocation();
					const FVector Dir2 = (FVector(0.f, 0.f, BL.Z) - BL).GetSafeNormal2D();
					Pl->TeleportTo(BL + Dir2 * 700.f + FVector(0.f, 0.f, 20.f), (-Dir2).Rotation(), false, true);
					if (AKWHeroAIController* C = Pl->GetHeroController())
					{
						C->IssueAttack(Boss);
					}
					S->Target = Boss;
					S->Phase = 1;
					UE_LOG(LogKachiWars, Display, TEXT("KWDefendTest: phase 2 — the player attacks %s at (%.1f, %.1f) m"), *Boss->GetName(), BL.X / 100.f, BL.Y / 100.f);
					BeginTracks(*S, W, TEXT("boss"));
					return;
				}
				if (AKWUnitBase* B = S->Target.Get())
				{
					if (AKWHeroAIController* C = Pl->GetHeroController(); C && C->GetOrderTarget() != B && !B->IsDead())
					{
						C->IssueAttack(B);
					}
				}
				if (TickTracks(*S, W, TEXT("boss"), 15.f))
				{
					W->GetTimerManager().ClearTimer(S->Timer);
				}
			}), 0.25f, true);
		}));
}

#endif
