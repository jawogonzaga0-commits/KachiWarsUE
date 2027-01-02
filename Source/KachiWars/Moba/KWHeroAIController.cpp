#include "KWHeroAIController.h"
#include "KachiWars.h"
#include "KWArenaDirector.h"
#include "KWEnergyOrb.h"
#include "KWEventsSubsystem.h"
#include "KWAttributeSet.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWGoalZone.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWItemComponent.h"
#include "KWItems.h"
#include "KWNeutralUnit.h"
#include "KWDefenseTower.h"
#include "KWStructures.h"
#include "KWFogOfWar.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "NavigationData.h"

namespace
{
	/** Walkable half-width |Y| (cm) of the extended Skybridge ARAM deck at X (matches kwsky_common.py DECK_HALF_TOP). */
	float SkybridgeWalkHalfY(float XCm)
	{
		const float AX = FMath::Abs(XCm);
		if (AX <= 1850.f) { return 2320.f; }
		if (AX <= 2400.f)
		{
			const float T = (AX - 1850.f) / (2400.f - 1850.f);
			return FMath::Lerp(2320.f, 1080.f, T);
		}
		if (AX <= 4800.f) { return 1080.f; }
		return 1200.f;
	}
}
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"

AKWHeroAIController::AKWHeroAIController()
{
	PrimaryActorTick.bCanEverTick = false;
	bWantsPlayerState = false;
	Scratch.Reserve(64);
}

AKWHeroCharacter* AKWHeroAIController::GetHero() const
{
	return Cast<AKWHeroCharacter>(GetPawn());
}

AKWArenaDirector* AKWHeroAIController::GetDirector() const
{
	const AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr;
	return GM ? GM->GetArenaDirector() : nullptr;
}

void AKWHeroAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	FTimerManager& TM = GetWorldTimerManager();
	const float OrderTick = bBrainEnabled ? 0.1f : 0.05f;
	TM.SetTimer(OrderTimer, this, &AKWHeroAIController::UpdateOrder, OrderTick, true, FMath::FRandRange(0.f, OrderTick));
	TM.SetTimer(ThinkTimer, this, &AKWHeroAIController::Think, Profile.ThinkInterval, true, FMath::FRandRange(0.f, Profile.ThinkInterval));
}

void AKWHeroAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(OrderTimer);
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	Super::OnUnPossess();
}

void AKWHeroAIController::SetBrainEnabled(bool bEnabled)
{
	bBrainEnabled = bEnabled;
	if (GetWorld() && GetPawn())
	{
		const float OrderTick = bBrainEnabled ? 0.1f : 0.05f;
		GetWorldTimerManager().SetTimer(OrderTimer, this, &AKWHeroAIController::UpdateOrder, OrderTick, true, OrderTick);
	}
	if (bEnabled)
	{
		bHoldPosition = false;
		if (AKWHeroCharacter* Hero = GetHero())
		{
			Hero->AutoLevelSkills();
		}
	}
}

FKWBotProfile AKWHeroAIController::MakeProfile(EKWAiDifficulty Difficulty)
{
	FKWBotProfile P;
	switch (Difficulty)
	{
	case EKWAiDifficulty::Easy:
		P.ThinkInterval = 0.72f;
		P.SkillCastChance = 0.38f;
		P.FlashDodgeChance = 0.14f;
		P.ParryChance = 0.06f;
		P.RetreatHpPct = 0.34f;
		P.Aggression = 0.72f;
		P.PassiveGoldPerSec = 20.f;
		P.PassiveXpPerSec = 9.f;
		P.ShopInterval = 9.0f;
		break;
	case EKWAiDifficulty::Hard:
		P.ThinkInterval = 0.26f;
		P.SkillCastChance = 0.90f;
		P.FlashDodgeChance = 0.76f;
		P.ParryChance = 0.48f;
		P.RetreatHpPct = 0.26f;
		P.Aggression = 1.22f;
		P.PassiveGoldPerSec = 38.f;
		P.PassiveXpPerSec = 17.5f;
		P.ShopInterval = 3.5f;
		break;
	case EKWAiDifficulty::Extreme:
		P.ThinkInterval = 0.16f;
		P.SkillCastChance = 0.98f;
		P.FlashDodgeChance = 0.92f;
		P.ParryChance = 0.74f;
		P.RetreatHpPct = 0.28f;
		P.Aggression = 1.40f;
		P.PassiveGoldPerSec = 52.f;
		P.PassiveXpPerSec = 23.f;
		P.ShopInterval = 2.0f;
		break;
	case EKWAiDifficulty::Normal:
	default:
		P.ThinkInterval = 0.42f;
		P.SkillCastChance = 0.72f;
		P.FlashDodgeChance = 0.48f;
		P.ParryChance = 0.22f;
		P.RetreatHpPct = 0.22f;
		P.Aggression = 1.00f;
		P.PassiveGoldPerSec = 28.f;
		P.PassiveXpPerSec = 13.f;
		P.ShopInterval = 5.5f;
		break;
	}
	return P;
}

void AKWHeroAIController::ApplyDifficulty(EKWAiDifficulty Difficulty)
{
	AiDifficulty = Difficulty;
	Profile = MakeProfile(Difficulty);
	if (GetWorld() && GetPawn())
	{
		FTimerManager& TM = GetWorldTimerManager();
		TM.SetTimer(ThinkTimer, this, &AKWHeroAIController::Think, Profile.ThinkInterval, true, FMath::FRandRange(0.f, Profile.ThinkInterval));
	}
}

void AKWHeroAIController::SetFrozen(bool bInFrozen)
{
	bFrozen = bInFrozen;
	if (bFrozen)
	{
		IssueStop();
	}
}

void AKWHeroAIController::SetThreeLanePath(const TArray<FVector>& InWaypoints, const FVector& InEnemyFountain)
{
	bThreeLaneMode = InWaypoints.Num() >= 2;
	bSkybridgeMode = false;
	ThreeLanePath = InWaypoints;
	ThreeLaneWpIdx = 0;
	EnemyFountainLoc = InEnemyFountain;
}

void AKWHeroAIController::SetSkybridgeMode(const FVector& InEnemyFountain)
{
	bSkybridgeMode = true;
	bThreeLaneMode = false;
	ThreeLanePath.Reset();
	ThreeLaneWpIdx = 0;
	EnemyFountainLoc = InEnemyFountain;
}

void AKWHeroAIController::OnHeroRespawned()
{
	Order = EKWOrder::None;
	OrderTarget = nullptr;
	bHoldPosition = false;
	bAttackMoveHeroesOnly = false;
	bRetargetAfterKill = false;
	bRetreating = false;
	ClaimedCamp = INDEX_NONE;
	ThreeLaneWpIdx = 0;
	LastMoveDest = FVector(BIG_NUMBER);
	LastNavDest = FVector(BIG_NUMBER);
	NextShopTime = 0.0;
}

void AKWHeroAIController::IssueMove(FVector Destination)
{
	Order = EKWOrder::Move;
	OrderLocation = Destination;
	OrderTarget = nullptr;
	bHoldPosition = false;
	bRetargetAfterKill = false;
	// Forget the previous projected goal so a hero standing on it does not finish the new order at once.
	LastNavDest = FVector(BIG_NUMBER);
	if (!bBrainEnabled)
	{
		LastMoveDest = FVector(BIG_NUMBER); // a player's click always counts, also right next to the previous one
	}
	if (AKWHeroCharacter* Hero = GetHero())
	{
		Hero->CancelRecall();
		Hero->CancelScoreChannel(false);
	}
	UpdateOrder();
}

void AKWHeroAIController::IssueAttack(AKWUnitBase* Target)
{
	if (!Target)
	{
		return;
	}
	bHoldPosition = false;
	bRetargetAfterKill = false;
	AKWHeroCharacter* Hero = GetHero();
	if (Hero)
	{
		Hero->CancelScoreChannel(false);
		// Slight crisp stop when locking an attack target (eliminates sliding momentum before pivoting / attacking).
		// A target out of range is chased without stopping first.
		if (!bBrainEnabled && Hero->EdgeDistanceTo(Target) <= Hero->GetAttackRangeCm())
		{
			StopMovement();
			Hero->ClearDirectMove();
			if (UCharacterMovementComponent* Move = Hero->GetCharacterMovement())
			{
				Move->StopMovementImmediately();
			}
			LastMoveDest = FVector(BIG_NUMBER);
		}
	}
	const bool bSame = Order == EKWOrder::Attack && OrderTarget.Get() == Target;
	if (!bSame && !bBrainEnabled)
	{
		LastMoveDest = FVector(BIG_NUMBER); // path to the new target now, even when it stands near the old goal
	}
	Order = EKWOrder::Attack;
	OrderTarget = Target;
	if (!bSame || !bBrainEnabled)
	{
		UpdateOrder();
	}
}

void AKWHeroAIController::IssueAttackAndRetarget(AKWUnitBase* Target, bool bHeroesOnly)
{
	if (!Target)
	{
		return;
	}
	IssueAttack(Target);
	bAttackMoveHeroesOnly = bHeroesOnly;
	bRetargetAfterKill = true;
}

void AKWHeroAIController::IssueAttackMove(FVector Destination, bool bHeroesOnly)
{
	Order = EKWOrder::AttackMove;
	OrderLocation = Destination;
	OrderTarget = nullptr;
	bHoldPosition = false;
	bAttackMoveHeroesOnly = bHeroesOnly;
	bRetargetAfterKill = false;
	LastMoveDest = FVector(BIG_NUMBER);
	LastNavDest = FVector(BIG_NUMBER);
	if (AKWHeroCharacter* Hero = GetHero())
	{
		Hero->CancelRecall();
		Hero->CancelScoreChannel(false);
	}
	UpdateOrder();
}

void AKWHeroAIController::IssueStop(bool bInHoldPosition)
{
	Order = EKWOrder::None;
	OrderTarget = nullptr;
	bHoldPosition = bInHoldPosition;
	bRetargetAfterKill = false;
	StopMovement();
	LastMoveDest = FVector(BIG_NUMBER);
	LastNavDest = FVector(BIG_NUMBER);
	if (AKWHeroCharacter* Hero = GetHero())
	{
		Hero->ClearDirectMove();
		if (UCharacterMovementComponent* Move = Hero->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}
}

void AKWHeroAIController::IssueStopKeepAttack()
{
	AKWHeroCharacter* Hero = GetHero();
	AKWUnitBase* Engaged = nullptr;
	if (Hero)
	{
		if (Order == EKWOrder::Attack)
		{
			Engaged = OrderTarget.Get();
		}
		else if (Order != EKWOrder::Move && !Hero->IsBasicAttackReady())
		{
			// Attack-move / idle auto-attack: the unit of the swing that is playing or reloading.
			Engaged = Hero->PendingTargetUnit.Get();
		}
		if (Engaged && (!Engaged->IsTargetable() || Engaged->GetTeam() == Hero->GetTeam()
			|| Hero->EdgeDistanceTo(Engaged) > Hero->GetAttackRangeCm()))
		{
			Engaged = nullptr;
		}
	}
	IssueStop(true);
	if (Engaged)
	{
		Order = EKWOrder::Attack;
		OrderTarget = Engaged;
	}
}

void AKWHeroAIController::ClearMoveOrder()
{
	if (Order != EKWOrder::Move && Order != EKWOrder::AttackMove)
	{
		return;
	}
	Order = EKWOrder::None;
	StopMovement();
	LastMoveDest = FVector(BIG_NUMBER);
	LastNavDest = FVector(BIG_NUMBER);
	if (AKWHeroCharacter* Hero = GetHero())
	{
		Hero->ClearDirectMove();
	}
}

void AKWHeroAIController::StopAfterSkillCast()
{
	// Drop stale Move orders after casting a skill while preserving Attack orders so heroes smoothly resume normal attacks (v1.3.8 feel).
	if (!bBrainEnabled && !(Order == EKWOrder::AttackMove && bRetargetAfterKill))
	{
		ClearMoveOrder();
	}
}

void AKWHeroAIController::ApproachToAttack(AKWHeroCharacter* Hero, const AKWUnitBase* Target, float Range)
{
	// Walk until the edges are inside weapon reach. The stop point is measured centre to centre without the capsule-overlap
	// allowance: with melee reach cut to 0.6-1.3 m, that allowance (plus a 0.85 factor) stopped heroes just out of reach of
	// small units such as minions, so an A / right-click order on them stood still and never swung.
	const float Margin = FMath::Min(40.f, Range * 0.5f);
	MoveTowards(Target->GetActorLocation(), FMath::Max(20.f, Range - Margin + Hero->GetUnitRadius() + Target->GetUnitRadius()), false);
}

void AKWHeroAIController::MoveTowards(const FVector& Dest, float Acceptance, bool bStopOnOverlap)
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero)
	{
		return;
	}
	if (FVector::Dist2D(Hero->GetActorLocation(), Dest) <= Acceptance)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bMoving = GetMoveStatus() == EPathFollowingStatus::Moving || Hero->HasDirectMoveTarget();
	if (bMoving && FVector::DistSquared2D(Dest, LastMoveDest) < FMath::Square(90.f) && Now - LastMoveTime < 2.0)
	{
		return;
	}
	LastMoveDest = Dest;
	LastMoveTime = Now;
	FVector NavDest = Dest;
	if (bSkybridgeMode)
	{
		NavDest.X = FMath::Clamp(NavDest.X, -KW_M(64.f), KW_M(64.f));
		const float MaxY = SkybridgeWalkHalfY((float)NavDest.X);
		NavDest.Y = FMath::Clamp(NavDest.Y, -MaxY, MaxY);
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (bBrainEnabled && NavSys && NavSys->IsNavigationBuildInProgress())
	{
		// Bots wait for the runtime navmesh (a few seconds at match start) instead of walking straight into walls.
		LastMoveDest = FVector(BIG_NUMBER);
		return;
	}
	if (NavSys)
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(NavDest, Projected, FVector(650.f, 650.f, 1600.f)))
		{
			NavDest = Projected.Location;
		}
	}
	LastNavDest = NavDest;
	const EPathFollowingRequestResult::Type R = MoveToLocation(NavDest, Acceptance, bStopOnOverlap, true, true, false, nullptr, true);
	if (R == EPathFollowingRequestResult::Failed)
	{
		// No path could be built (usually the hero stands just off the navmesh after a knockback / dash). Bots never steer in a
		// straight line across the map — that is what ran them into walls: step back onto the nearest navmesh point first and
		// request the real path again on the next order tick. Short hops and player clicks may still go straight.
		if (bBrainEnabled && NavSys && FVector::Dist2D(Hero->GetActorLocation(), NavDest) > 450.f)
		{
			FNavLocation Back;
			if (NavSys->ProjectPointToNavigation(Hero->GetActorLocation(), Back, FVector(900.f, 900.f, 600.f))
				&& FVector::Dist2D(Back.Location, Hero->GetActorLocation()) > 25.f)
			{
				Hero->SetDirectMoveTarget(Back.Location, 20.f);
			}
			LastMoveDest = FVector(BIG_NUMBER);
			return;
		}
		Hero->SetDirectMoveTarget(NavDest, Acceptance);
	}
	else
	{
		Hero->ClearDirectMove();
		// Unreachable goal (other side of a wall, blocker island): the follower stops at the partial path end, so the
		// player's Move order finishes there instead of re-pathing every 0.1 s.
		const UPathFollowingComponent* PFC = GetPathFollowingComponent();
		FNavPathSharedPtr FollowedPath;
		if (PFC)
		{
			FollowedPath = PFC->GetPath();
		}
		if (R == EPathFollowingRequestResult::RequestSuccessful && FollowedPath.IsValid() && FollowedPath->IsPartial()
			&& FollowedPath->GetPathPoints().Num() > 0)
		{
			LastNavDest = FollowedPath->GetPathPoints().Last().Location;
		}
	}
}

void AKWHeroAIController::UpdateOrder()
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero || Hero->IsDead() || bFrozen || Hero->IsStunned() || Hero->IsInForcedMove() || Hero->IsBusy() || Hero->IsScoring() || Hero->IsJumpingFromPad())
	{
		return;
	}
	switch (Order)
	{
	case EKWOrder::Move:
		if (bBrainEnabled)
		{
			// Bots: unchanged (the brain re-issues its goals every think).
			if (FVector::Dist2D(Hero->GetActorLocation(), OrderLocation) <= 60.f)
			{
				Order = EKWOrder::None;
			}
			else
			{
				MoveTowards(OrderLocation, 40.f);
			}
		}
		else if (FVector::Dist2D(Hero->GetActorLocation(), OrderLocation) <= 60.f
			|| (GetMoveStatus() == EPathFollowingStatus::Idle && !Hero->HasDirectMoveTarget()
				&& FVector::Dist2D(Hero->GetActorLocation(), LastNavDest) <= 60.f))
		{
			// Player hero (old game: stops 0.22 m from the click): done at the click or at its nav-projected point (click
			// inside a wall), so the order clears and the idle auto-attack below takes over.
			Order = EKWOrder::None;
		}
		else
		{
			// No overlap stop: UE would count the goal reached at acceptance + ~1.1 x capsule radius (~93 cm).
			MoveTowards(OrderLocation, 8.f, false);
		}
		break;
	case EKWOrder::Attack:
	{
		AKWUnitBase* T = OrderTarget.Get();
		const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
		if (!T || !T->IsTargetable() || (Fow && !Fow->IsUnitVisibleToTeam(T, Hero->GetTeam())))
		{
			Order = EKWOrder::None;
			OrderTarget = nullptr;
			StopMovement();
			Hero->ClearDirectMove();
			if (bRetargetAfterKill)
			{
				// A key: carry on with the next minion / tower / building / hero around the hero (ends when there is none).
				Order = EKWOrder::AttackMove;
				OrderLocation = Hero->GetActorLocation();
				LastMoveDest = FVector(BIG_NUMBER);
				LastNavDest = FVector(BIG_NUMBER);
			}
			break;
		}
		const float Range = Hero->GetAttackRangeCm();
		const float Edge = Hero->EdgeDistanceTo(T);
		// Kiting (bots / autoplay, ranged forms vs melee heroes): step away while the next shot reloads.
		if (bBrainEnabled && Range >= 600.f && T->IsHero() && !Hero->IsBasicAttackReady() && Edge < Range * 0.45f)
		{
			const AKWHeroCharacter* TH = Cast<AKWHeroCharacter>(T);
			if (TH && TH->GetAttackRangeCm() < 600.f)
			{
				const FVector Away = (Hero->GetActorLocation() - T->GetActorLocation()).GetSafeNormal2D();
				MoveTowards(Hero->GetActorLocation() + Away * 320.f, 30.f);
				LastKiteTime = GetWorld()->GetTimeSeconds();
				break;
			}
		}
		// Match v1.3.8: edge-to-edge attack engagement keeps clean melee/ranged spacing without heroes overlapping inside targets.
		if (Edge <= Range)
		{
			if (GetMoveStatus() != EPathFollowingStatus::Idle || Hero->HasDirectMoveTarget()
				|| (Hero->GetCharacterMovement() && Hero->GetCharacterMovement()->Velocity.SizeSquared2D() > 16.f))
			{
				StopMovement();
				Hero->ClearDirectMove();
				if (UCharacterMovementComponent* Move = Hero->GetCharacterMovement())
				{
					Move->StopMovementImmediately();
				}
				LastMoveDest = FVector(BIG_NUMBER);
			}
			Hero->FaceLocation(T->GetActorLocation());
			Hero->TryBasicAttack(T);
		}
		else if (bHoldPosition)
		{
			// S was pressed while attacking: never chase a target that walked out of range.
			Order = EKWOrder::None;
			OrderTarget = nullptr;
		}
		else
		{
			ApproachToAttack(Hero, T, Range);
		}
		break;
	}
	case EKWOrder::AttackMove:
	{
		// Attack-Move: advance toward OrderLocation, stopping cleanly the moment any visible enemy enters attack/acquire range.
		const float Range = Hero->GetAttackRangeCm();
		// Wide enough for melee heroes to step to the next minion / building instead of stopping beside it.
		const float AcquireRange = FMath::Max(Range + Hero->GetUnitRadius() + 140.f, 650.f);
		AKWUnitBase* Best = nullptr;
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
			Scratch.Reset();
			Events->QueryEnemies(Hero->GetTeam(), Hero->GetActorLocation(), AcquireRange, Scratch, !bAttackMoveHeroesOnly);
			bool bBestInRange = false;
			bool bBestIsStruct = true;
			float BestEdge = BIG_NUMBER;
			for (AKWUnitBase* Cand : Scratch)
			{
				if (!Cand || !Cand->IsTargetable() || Cand->GetKind() == EKWUnitKind::Pillar || (bAttackMoveHeroesOnly && !Cand->IsHero()))
				{
					continue;
				}
				if (Fow && !Fow->IsUnitVisibleToTeam(Cand, Hero->GetTeam()))
				{
					continue;
				}
				const bool bIsStruct = Cand->GetKind() == EKWUnitKind::Structure;
				const float Edge = Hero->EdgeDistanceTo(Cand);
				const bool bInRange = Edge <= Range;
				// Already in reach first, then heroes/minions/neutrals over towers/cores, then the closest edge.
				const bool bBetter = !Best
					|| (bInRange != bBestInRange ? bInRange
						: (bIsStruct != bBestIsStruct ? !bIsStruct : Edge < BestEdge));
				if (bBetter)
				{
					Best = Cand;
					bBestInRange = bInRange;
					bBestIsStruct = bIsStruct;
					BestEdge = Edge;
				}
			}
		}
		if (Best)
		{
			if (bRetargetAfterKill)
			{
				OrderLocation = Hero->GetActorLocation(); // end here after the last target instead of walking back
			}
			const float Edge = Hero->EdgeDistanceTo(Best);
			if (Edge <= Range)
			{
				// Clean slight stop to attack the acquired target
				StopMovement();
				Hero->ClearDirectMove();
				if (UCharacterMovementComponent* Move = Hero->GetCharacterMovement())
				{
					Move->StopMovementImmediately();
				}
				LastMoveDest = FVector(BIG_NUMBER);
				Hero->FaceLocation(Best->GetActorLocation());
				Hero->TryBasicAttack(Best);
			}
			else
			{
				ApproachToAttack(Hero, Best, Range);
			}
			break;
		}
		// No visible enemy in acquire range yet: continue advancing toward OrderLocation.
		if (FVector::Dist2D(Hero->GetActorLocation(), OrderLocation) <= 60.f
			|| (GetMoveStatus() == EPathFollowingStatus::Idle && !Hero->HasDirectMoveTarget()
				&& FVector::Dist2D(Hero->GetActorLocation(), LastNavDest) <= 60.f))
		{
			Order = EKWOrder::None;
		}
		else
		{
			MoveTowards(OrderLocation, 8.f, false);
		}
		break;
	}
	default:
		// Idle player hero: auto-attack anything hostile in range (respects Options -> Game -> Auto attack and S-Stop hold). Never while channelling recall or scoring.
		if (!bBrainEnabled && !bHoldPosition && Hero->bAutoAttackEnabled && Hero->GetInvisibleRemaining() <= 0.f && !Hero->IsRecalling() && !Hero->IsScoring() && Hero->IsBasicAttackReady())
		{
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
				Scratch.Reset();
				// Match v1.3.8: responsive idle auto-attack acquire radius across Coliseum, ARAM, 3-Lane & Tropical.
				Events->QueryEnemies(Hero->GetTeam(), Hero->GetActorLocation(), Hero->GetAttackRangeCm() + Hero->GetUnitRadius() + 60.f, Scratch, false);
				AKWUnitBase* BestVisible = nullptr;
				float BestDistSq = BIG_NUMBER;
				for (AKWUnitBase* Cand : Scratch)
				{
					if (!Cand || (Fow && !Fow->IsUnitVisibleToTeam(Cand, Hero->GetTeam())))
					{
						continue;
					}
					const float DSq = FVector::DistSquared2D(Hero->GetActorLocation(), Cand->GetActorLocation());
					if (DSq < BestDistSq)
					{
						BestDistSq = DSq;
						BestVisible = Cand;
					}
				}
				if (BestVisible)
				{
					Hero->FaceLocation(BestVisible->GetActorLocation());
					Hero->TryBasicAttack(BestVisible);
				}
			}
		}
		break;
	}
}

// Kill Race has no reason to enter the enemy base (the core only takes damage in Siege, the fountain heals its owners 15 %/s),
// and autoplay runs showed the winning side spawn-camping the loser's fountain (1/107). Bots never chase into the enemy deck.
// Zone = the base deck and its approach (|x| > 40 m, |y| < 19 m); the T1 camps at (+-33.2, +-25.6) stay outside it.
static constexpr float KWEnemyBaseDepthCm = 4000.f; // expanded Classic Coliseum base entrance bulkheads sit at x = +-42..48.3 m
bool AKWHeroAIController::IsInEnemyBase(uint8 MyTeam, const FVector& Location) const
{
	if (const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr; GS && GS->IsUniteMode())
	{
		// Allow bots to reach the Enemy Base Goal Zone (±45.5 m) while staying out of the Enemy Base Sanctuary spawn dome (> 52.5 m).
		return Location.X * KWTeam::MarchSign(MyTeam) > KW_M(52.5f) && FMath::Abs(Location.Y) < KW_M(10.5f);
	}
	if (bThreeLaneMode)
	{
		return FVector::Dist2D(Location, EnemyFountainLoc) < 1750.f;
	}
	if (bSkybridgeMode)
	{
		// Keep bots out of the enemy fountain heal arc behind the Core (|X| > 58.5 m) while allowing full tower & Core sieging.
		return Location.X * KWTeam::MarchSign(MyTeam) > KW_M(58.5f);
	}
	return Location.X * KWTeam::MarchSign(MyTeam) > KWEnemyBaseDepthCm && FMath::Abs(Location.Y) < KW_M(19.f);
}

bool AKWHeroAIController::IsHumanControlledHero(const AKWHeroCharacter* H)
{
	if (!H || !H->IsPlayerHero())
	{
		return false;
	}
	const AKWHeroAIController* C = H->GetHeroController();
	return !C || !C->IsBrainEnabled();
}

bool AKWHeroAIController::IsUnderUntankedEnemyTower(uint8 MyTeam, const FVector& Location) const
{
	if (!bThreeLaneMode && !bSkybridgeMode)
	{
		return false;
	}
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return false;
	}
	for (AKWUnitBase* U : Events->GetUnits())
	{
		const AKWDefenseTower* Tower = Cast<AKWDefenseTower>(U);
		if (!Tower || Tower->GetTeam() == MyTeam || !Tower->IsTargetable())
		{
			continue;
		}
		const float SafeRadius = Tower->AttackRangeCm + 60.f;
		if (FVector::DistSquared2D(Location, Tower->GetActorLocation()) > SafeRadius * SafeRadius)
		{
			continue;
		}
		// If the tower is already locked onto an allied minion or allied minions are inside its range, it's tanked.
		if (AKWUnitBase* TowerTarget = Tower->GetCurrentTarget();
			TowerTarget && TowerTarget->GetTeam() == MyTeam && TowerTarget->GetKind() == EKWUnitKind::Minion && TowerTarget->IsTargetable())
		{
			continue;
		}
		bool bAlliedCreepTanking = false;
		const float CreepR = Tower->AttackRangeCm + 30.f;
		for (AKWUnitBase* M : Events->GetUnits())
		{
			if (M && M->GetTeam() == MyTeam && M->GetKind() == EKWUnitKind::Minion && M->IsTargetable()
				&& FVector::DistSquared2D(M->GetActorLocation(), Tower->GetActorLocation()) <= CreepR * CreepR)
			{
				bAlliedCreepTanking = true;
				break;
			}
		}
		if (!bAlliedCreepTanking)
		{
			return true;
		}
	}
	return false;
}

float AKWHeroAIController::ScoreHeroTarget(const AKWHeroCharacter* Me, const AKWHeroCharacter* Enemy, const UKWEventsSubsystem* Events, const AKWHeroCharacter* PriorityAlly) const
{
	if (!Me || !Enemy || !Events)
	{
		return -BIG_NUMBER;
	}
	const float D = Me->DistanceTo2D(Enemy);
	const float EnemyHp = Enemy->GetHealthPct();
	// Base kill focus: low-HP enemies + proximity + execute bonus + CC follow-up.
	float Score = (1.f - EnemyHp) * 40.f + (24.f - D / 100.f) * 1.25f;
	if (EnemyHp < 0.30f)
	{
		Score += 22.f;
	}
	if (Enemy->IsStunned())
	{
		Score += 22.f;
	}

	// Shared team focus-fire & ally peel bonuses:
	// Count allies already targeting/damaging this enemy, and detect if this enemy is attacking you or an injured ally.
	TArray<AKWHeroCharacter*> EnemyDamagers;
	Enemy->GetRecentHeroDamagers(4.5f, EnemyDamagers);
	int32 AlliesFocusing = 0;
	bool bHumanTargeting = false;
	bool bAttackingHuman = false;
	bool bAttackingHurtAlly = false;
	bool bEngagingPriorityAlly = false;

	const uint8 MyTeam = Me->GetTeam();
	for (AKWUnitBase* U : Events->GetUnits())
	{
		const AKWHeroCharacter* Ally = Cast<AKWHeroCharacter>(U);
		if (!Ally || Ally == Me || Ally->GetTeam() != MyTeam || !Ally->IsTargetable())
		{
			continue;
		}
		const bool bHuman = IsHumanControlledHero(Ally);
		const AKWHeroAIController* AC = Ally->GetHeroController();
		const bool bAllyOrderOnEnemy = AC && AC->GetOrder() == EKWOrder::Attack && AC->GetOrderTarget() == Enemy;
		const bool bAllyHitEnemy = EnemyDamagers.Contains(const_cast<AKWHeroCharacter*>(Ally));
		if (bAllyOrderOnEnemy || bAllyHitEnemy)
		{
			++AlliesFocusing;
			if (bHuman)
			{
				bHumanTargeting = true;
			}
			if (Ally == PriorityAlly)
			{
				bEngagingPriorityAlly = true;
			}
		}

		// Did this enemy hero recently damage Ally?
		if (Ally->GetSecondsSinceHeroDamage() < 3.5f)
		{
			TArray<AKWHeroCharacter*> AllyAttackers;
			Ally->GetRecentHeroDamagers(3.5f, AllyAttackers);
			if (AllyAttackers.Contains(const_cast<AKWHeroCharacter*>(Enemy)))
			{
				if (bHuman)
				{
					bAttackingHuman = true;
				}
				if (Ally->GetHealthPct() < 0.62f)
				{
					bAttackingHurtAlly = true;
				}
				if (Ally == PriorityAlly)
				{
					bEngagingPriorityAlly = true;
				}
			}
		}
	}

	if (bHumanTargeting)       { Score += 28.f; }
	if (bAttackingHuman)       { Score += 26.f; }
	if (bAttackingHurtAlly)    { Score += 18.f; }
	if (bEngagingPriorityAlly) { Score += 14.f; }
	Score += FMath::Min(AlliesFocusing, 3) * 16.f;
	return Score;
}

AKWHeroCharacter* AKWHeroAIController::PickHeroTarget(float RadiusCm) const
{
	const AKWHeroCharacter* Hero = GetHero();
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Hero || !Events)
	{
		return nullptr;
	}
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	AKWHeroCharacter* Best = nullptr;
	float BestScore = -BIG_NUMBER;
	for (AKWUnitBase* U : Events->GetUnits())
	{
		AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
		if (!H || H->GetTeam() == Hero->GetTeam() || !H->IsTargetable())
		{
			continue;
		}
		if (Fow && !Fow->IsUnitVisibleToTeam(H, Hero->GetTeam()))
		{
			continue;
		}
		if (bBrainEnabled && (IsInEnemyBase(Hero->GetTeam(), H->GetActorLocation()) || IsUnreachable(H)))
		{
			continue;
		}
		const float D = Hero->DistanceTo2D(H);
		if (D > RadiusCm)
		{
			continue;
		}
		// Avoid diving an untanked enemy Defense Tower unless it is an immediate execute.
		if (bBrainEnabled && IsUnderUntankedEnemyTower(Hero->GetTeam(), H->GetActorLocation())
			&& !(H->GetHealthPct() < 0.22f && Hero->GetHealthPct() > 0.50f && D < KW_M(10.f)))
		{
			continue;
		}
		const float Score = ScoreHeroTarget(Hero, H, Events, nullptr);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = H;
		}
	}
	return Best;
}

AKWHeroCharacter* AKWHeroAIController::FindAllyAssistTarget(float MaxAssistDistCm, AKWHeroCharacter*& OutAssistedAlly, bool& bOutUrgentRescue) const
{
	OutAssistedAlly = nullptr;
	bOutUrgentRescue = false;
	const AKWHeroCharacter* Me = GetHero();
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Me || !Events)
	{
		return nullptr;
	}
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	const uint8 MyTeam = Me->GetTeam();
	const FVector MyLoc = Me->GetActorLocation();
	const float MyHp = Me->GetHealthPct();

	auto IsValidEnemyHero = [&](AKWHeroCharacter* Enemy, float MaxDistFromMe) -> bool
	{
		if (!Enemy || Enemy->GetTeam() == MyTeam || !Enemy->IsTargetable())
		{
			return false;
		}
		if (Fow && !Fow->IsUnitVisibleToTeam(Enemy, MyTeam))
		{
			return false;
		}
		if (IsInEnemyBase(MyTeam, Enemy->GetActorLocation()))
		{
			return false;
		}
		const float DistFromMe = FVector::Dist2D(MyLoc, Enemy->GetActorLocation());
		if (DistFromMe > MaxDistFromMe)
		{
			return false;
		}
		if (IsUnderUntankedEnemyTower(MyTeam, Enemy->GetActorLocation())
			&& !(Enemy->GetHealthPct() < 0.22f && MyHp > 0.50f && DistFromMe < KW_M(10.f)))
		{
			return false;
		}
		return true;
	};

	AKWHeroCharacter* BestEnemy = nullptr;
	AKWHeroCharacter* BestAlly = nullptr;
	bool bBestUrgent = false;
	float BestScore = -BIG_NUMBER;

	for (AKWUnitBase* U : Events->GetUnits())
	{
		AKWHeroCharacter* Ally = Cast<AKWHeroCharacter>(U);
		if (!Ally || Ally == Me || Ally->GetTeam() != MyTeam || !Ally->IsTargetable())
		{
			continue;
		}
		const bool bHuman = IsHumanControlledHero(Ally);
		// Give extra assist reach when backing up a human teammate; bots still collapse for each other cleanly.
		const float AllyAssistLimit = bHuman ? MaxAssistDistCm : FMath::Min(MaxAssistDistCm, KW_M(34.f));
		if (FVector::Dist2D(MyLoc, Ally->GetActorLocation()) > AllyAssistLimit + KW_M(8.f))
		{
			continue;
		}

		TArray<AKWHeroCharacter*> Candidates;
		bool bAllyUrgent = false;

		// Signal A: Ally's current active Attack order is an enemy hero.
		if (const AKWHeroAIController* AC = Ally->GetHeroController())
		{
			if (AC->GetOrder() == EKWOrder::Attack)
			{
				if (AKWHeroCharacter* T = Cast<AKWHeroCharacter>(AC->GetOrderTarget()))
				{
					if (IsValidEnemyHero(T, AllyAssistLimit))
					{
						Candidates.AddUnique(T);
					}
				}
			}
		}

		// Signal B: Enemy hero(es) currently attacking/damaging Ally (peel & rescue!).
		if (Ally->GetSecondsSinceHeroDamage() < 3.5f)
		{
			TArray<AKWHeroCharacter*> Attackers;
			Ally->GetRecentHeroDamagers(4.0f, Attackers);
			for (AKWHeroCharacter* Atk : Attackers)
			{
				if (IsValidEnemyHero(Atk, AllyAssistLimit))
				{
					Candidates.AddUnique(Atk);
					if (Ally->GetHealthPct() < 0.62f || (bHuman && Ally->GetSecondsSinceHeroDamage() < 2.2f))
					{
						bAllyUrgent = true;
					}
				}
			}
		}

		// Signal C: Visible enemy hero near Ally that Ally recently damaged (catches player Q/W/E/R combos without RMB Attack order!)
		// or enemy right next to an endangered/fighting human ally outside fountain.
		const bool bHumanOut = bHuman && !Ally->IsInFountain();
		for (AKWUnitBase* EU : Events->GetUnits())
		{
			AKWHeroCharacter* Enemy = Cast<AKWHeroCharacter>(EU);
			if (!IsValidEnemyHero(Enemy, AllyAssistLimit))
			{
				continue;
			}
			const float DToAlly = Ally->DistanceTo2D(Enemy);
			if (DToAlly > KW_M(18.f))
			{
				continue;
			}
			TArray<AKWHeroCharacter*> EnemyDamagers;
			Enemy->GetRecentHeroDamagers(4.5f, EnemyDamagers);
			if (EnemyDamagers.Contains(Ally))
			{
				Candidates.AddUnique(Enemy);
			}
			else if (bHumanOut && DToAlly < KW_M(10.5f) && (Enemy->GetHealthPct() < 0.50f || Ally->GetHealthPct() < 0.68f))
			{
				Candidates.AddUnique(Enemy);
				if (Ally->GetHealthPct() < 0.55f)
				{
					bAllyUrgent = true;
				}
			}
		}

		for (AKWHeroCharacter* Enemy : Candidates)
		{
			float Score = ScoreHeroTarget(Me, Enemy, Events, Ally);
			if (bHuman)      { Score += 32.f; }
			if (bAllyUrgent) { Score += 26.f; }
			if (Score > BestScore)
			{
				BestScore = Score;
				BestEnemy = Enemy;
				BestAlly = Ally;
				bBestUrgent = bAllyUrgent;
			}
		}
	}

	OutAssistedAlly = BestAlly;
	bOutUrgentRescue = bBestUrgent;
	return BestEnemy;
}

AKWUnitBase* AKWHeroAIController::FindDefendTarget(AKWHeroCharacter*& OutAlly) const
{
	OutAlly = nullptr;
	const AKWHeroCharacter* Me = GetHero();
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Me || !Events)
	{
		return nullptr;
	}
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	const uint8 MyTeam = Me->GetTeam();
	const FVector MyLoc = Me->GetActorLocation();
	constexpr float PlayerRadius = 4200.f;   // 42 m: the player gets help from across the arena half
	constexpr float BotAllyRadius = 2400.f;  // 24 m for allied bots
	constexpr float Leash = 1600.f;          // the attacker must stay within 16 m of the defended ally
	constexpr float AttackWindow = 4.0f;     // seconds an attack on an ally stays "live"

	AKWUnitBase* Best = nullptr;
	AKWHeroCharacter* BestAlly = nullptr;
	float BestScore = -BIG_NUMBER;

	auto Consider = [&](AKWUnitBase* Enemy, AKWHeroCharacter* Ally, bool bPlayer, bool bAllyIsTargeting)
	{
		if (!Enemy || Enemy->GetTeam() == MyTeam || !Enemy->IsTargetable() || IsUnreachable(Enemy))
		{
			return;
		}
		const EKWUnitKind Kind = Enemy->GetKind();
		if (Kind == EKWUnitKind::Structure || Kind == EKWUnitKind::Pillar)
		{
			return; // never dive towers / cores; the player retreats from those
		}
		if (IsInEnemyBase(MyTeam, Enemy->GetActorLocation()) || FVector::Dist2D(Enemy->GetActorLocation(), Ally->GetActorLocation()) > Leash)
		{
			return;
		}
		if (Kind == EKWUnitKind::Hero && Fow && !Fow->IsUnitVisibleToTeam(Enemy, MyTeam))
		{
			return;
		}
		const AKWNeutralUnit* Neutral = Cast<AKWNeutralUnit>(Enemy);
		const bool bBoss = Neutral && (Neutral->IsBoss() || Enemy->IsA<AKWWorldBoss>());
		const float DMe = FVector::Dist2D(MyLoc, Enemy->GetActorLocation());
		// Small fry (camp creeps, minions) only pulls the closest helpers, and only off the player.
		if (!bBoss && Kind != EKWUnitKind::Hero)
		{
			if (!bPlayer || DMe > KW_M(22.f))
			{
				return;
			}
			int32 Helpers = 0;
			for (AKWHeroCharacter* H : Events->GetHeroes())
			{
				const AKWHeroAIController* C = H && H != Me && H->GetTeam() == MyTeam ? H->GetHeroController() : nullptr;
				if (C && C->GetGoal() == EKWBotGoal::Defend && C->GetOrderTarget() == Enemy)
				{
					++Helpers;
				}
			}
			if (Helpers >= 2)
			{
				return;
			}
		}
		float Score = (Kind == EKWUnitKind::Hero) ? 100.f : bBoss ? 90.f : (Kind == EKWUnitKind::Neutral ? 45.f : 30.f);
		if (bPlayer) { Score += 40.f; }
		if (bAllyIsTargeting) { Score += 10.f; }
		if (Enemy == DefendTarget.Get()) { Score += 25.f; } // stick to the current fight instead of flip-flopping between attackers
		Score += (1.f - Ally->GetHealthPct()) * 30.f + (1.f - Enemy->GetHealthPct()) * 15.f - DMe / 100.f * 0.8f;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Enemy;
			BestAlly = Ally;
		}
	};

	TArray<AKWUnitBase*> Attackers;
	for (AKWHeroCharacter* Ally : Events->GetHeroes())
	{
		if (!Ally || Ally == Me || Ally->GetTeam() != MyTeam || !Ally->IsTargetable() || Ally->IsInFountain())
		{
			continue;
		}
		const bool bPlayer = Ally->IsPlayerHero();
		if (FVector::Dist2D(MyLoc, Ally->GetActorLocation()) > (bPlayer ? PlayerRadius : BotAllyRadius))
		{
			continue;
		}
		// 1. Whoever is hitting the ally right now (heroes, bosses, camps, minions).
		Attackers.Reset();
		Ally->GetRecentAttackers(AttackWindow, Attackers);
		for (AKWUnitBase* A : Attackers)
		{
			Consider(A, Ally, bPlayer, false);
		}
		// 2. Help the player finish what they started: their attack target when it is an enemy hero or a boss.
		if (bPlayer)
		{
			AKWUnitBase* PT = nullptr;
			if (const AKWHeroAIController* AC = Ally->GetHeroController())
			{
				PT = AC->GetOrderTarget();
			}
			const AKWNeutralUnit* PN = Cast<AKWNeutralUnit>(PT);
			if (PT && (PT->IsHero() || (PN && (PN->IsBoss() || PT->IsA<AKWWorldBoss>()))))
			{
				Consider(PT, Ally, true, true);
			}
		}
	}
	// 3. A boss the player damaged in the last few seconds (skill hits without an Attack order).
	if (const AKWArenaDirector* Director = GetDirector())
	{
		for (AKWHeroCharacter* Ally : Events->GetHeroes())
		{
			if (!Ally || !Ally->IsPlayerHero() || Ally->GetTeam() != MyTeam || !Ally->IsTargetable()
				|| FVector::Dist2D(MyLoc, Ally->GetActorLocation()) > PlayerRadius)
			{
				continue;
			}
			if (AKWWorldBoss* Boss = Director->GetNearestBoss(Ally->GetActorLocation()))
			{
				TArray<AKWHeroCharacter*> Hitters;
				Boss->GetRecentHeroDamagers(AttackWindow, Hitters);
				if (Hitters.Contains(Ally))
				{
					Consider(Boss, Ally, true, true);
				}
			}
		}
	}
	OutAlly = BestAlly;
	return Best;
}

bool AKWHeroAIController::TryDefendAlly(AKWHeroCharacter* Hero, double Now)
{
	const float Hp = Hero->GetHealthPct();
	if (Hp < FMath::Max(0.30f, Profile.RetreatHpPct + 0.06f))
	{
		DefendTarget = nullptr;
		return false;
	}
	AKWHeroCharacter* Ally = nullptr;
	AKWUnitBase* Target = FindDefendTarget(Ally);
	if (!Target || !Ally)
	{
		if (DefendTarget.IsValid() && Goal == EKWBotGoal::Defend)
		{
			UE_LOG(LogKachiWars, Log, TEXT("KWDefend: %s stops defending %s"), *Hero->GetDisplayName().ToString(),
				DefendAllyHero.IsValid() ? *DefendAllyHero->GetDisplayName().ToString() : TEXT("-"));
		}
		DefendTarget = nullptr;
		return false;
	}
	AKWHeroCharacter* EnemyHero = Cast<AKWHeroCharacter>(Target);
	const uint8 Team = Hero->GetTeam();
	if (EnemyHero)
	{
		// Only refuse a hopeless fight (the player is counted with converging allies).
		const float Ours = TeamPowerConverging(Team, EnemyHero->GetActorLocation(), KW_M(16.f), KW_M(36.f), Hero);
		const float Theirs = TeamPowerNear(EnemyHero->GetTeam(), EnemyHero->GetActorLocation(), KW_M(12.f), EnemyHero);
		if (Theirs > Ours * 2.2f && EnemyHero->GetHealthPct() > 0.3f)
		{
			if (DefendTarget.Get() != Target || Now >= NextDefendRefuseLog)
			{
				NextDefendRefuseLog = Now + 3.0;
				UE_LOG(LogKachiWars, Log, TEXT("KWDefend: %s holds off helping %s vs %s — outnumbered (ours %.1f, theirs %.1f)"),
					*Hero->GetDisplayName().ToString(), *Ally->GetDisplayName().ToString(), *Target->GetName(), Ours, Theirs);
			}
			DefendTarget = nullptr;
			return false;
		}
	}
	if (DefendTarget.Get() != Target)
	{
		UE_LOG(LogKachiWars, Log, TEXT("KWDefend: %s defends %s vs %s (%.0f m away, ally hp %.0f%%)"),
			*Hero->GetDisplayName().ToString(), *Ally->GetDisplayName().ToString(), *Target->GetName(),
			Hero->DistanceTo2D(Target) / 100.f, Ally->GetHealthPct() * 100.f);
		DefendTarget = Target;
	}
	DefendAllyHero = Ally;
	ClaimedCamp = INDEX_NONE;
	if (EnemyHero)
	{
		ExecuteHeroCombat(Hero, EnemyHero, Ally, true);
		Goal = EKWBotGoal::Defend;
		return true;
	}
	if (AKWWorldBoss* Boss = Cast<AKWWorldBoss>(Target))
	{
		const float BD = Hero->DistanceTo2D(Boss);
		if (Boss->GetTelegraphProgress() > 0.f && BD < KW_M(Boss->SkillRadiusM + 0.8f))
		{
			const FVector Out = Boss->GetActorLocation() + (Hero->GetActorLocation() - Boss->GetActorLocation()).GetSafeNormal2D() * KW_M(Boss->SkillRadiusM + 1.8f);
			MoveGoal(Out, EKWBotGoal::Defend);
			return true;
		}
	}
	if (Hero->DistanceTo2D(Target) < KW_M(12.f))
	{
		TryUseSkills(Target, false, true);
	}
	IssueAttackOrApproach(Target, EKWBotGoal::Defend);
	return true;
}

AKWHeroCharacter* AKWHeroAIController::FindActiveRallyAlly(float MaxDistCm) const
{
	const AKWHeroCharacter* Me = GetHero();
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Me || !Events)
	{
		return nullptr;
	}
	const uint8 MyTeam = Me->GetTeam();
	const FVector MyLoc = Me->GetActorLocation();
	const FVector Fountain = Me->GetFountainLocation();
	const float Sign = KWTeam::MarchSign(MyTeam);

	AKWHeroCharacter* Best = nullptr;
	float BestScore = -BIG_NUMBER;
	for (AKWUnitBase* U : Events->GetUnits())
	{
		AKWHeroCharacter* Ally = Cast<AKWHeroCharacter>(U);
		if (!Ally || Ally == Me || Ally->GetTeam() != MyTeam || !Ally->IsTargetable() || Ally->IsRecalling())
		{
			continue;
		}
		// Never rally to an ally sitting/idle in own fountain or retreating to heal.
		if (Ally->IsInFountain() || FVector::Dist2D(Ally->GetActorLocation(), Fountain) < KW_M(14.f))
		{
			continue;
		}
		if (const AKWHeroAIController* AC = Ally->GetHeroController(); AC && AC->IsBrainEnabled() && AC->bRetreating)
		{
			continue;
		}
		const float Dist = FVector::Dist2D(MyLoc, Ally->GetActorLocation());
		if (Dist > MaxDistCm)
		{
			continue;
		}
		const bool bHuman = IsHumanControlledHero(Ally);
		const float ForwardProgress = (Ally->GetActorLocation().X * Sign) / 100.f; // meters pushed forward
		float Score = ForwardProgress * 1.2f - (Dist / 100.f) * 0.9f;
		if (bHuman)
		{
			Score += 45.f;
		}
		if (Ally->GetSecondsSinceHeroDamage() < 4.f)
		{
			Score += 20.f;
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Ally;
		}
	}
	return Best;
}

int32 AKWHeroAIController::CountHeroesNear(uint8 Team, const FVector& Center, float Radius) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	int32 N = 0;
	if (Events)
	{
		for (AKWUnitBase* U : Events->GetUnits())
		{
			if (U && U->IsHero() && U->GetTeam() == Team && U->IsTargetable() && FVector::DistSquared2D(U->GetActorLocation(), Center) <= Radius * Radius)
			{
				++N;
			}
		}
	}
	return N;
}

float AKWHeroAIController::HeroPower(const AKWHeroCharacter* H)
{
	if (!H)
	{
		return 0.f;
	}
	const float ItemValue = H->GetItems() ? (float)H->GetItems()->GetItemValue() : 0.f;
	// Durability matters in bot brawls: scale by sqrt(max HP / 1800) so a 2,700 HP tank counts more than a 1,400 HP sniper.
	const float Bulk = FMath::Sqrt(FMath::Max(400.f, H->GetMaxHealth()) / 1800.f);
	return (H->GetHeroLevel() + 4.f) * (0.3f + 0.7f * H->GetHealthPct()) * Bulk * (1.f + ItemValue / 40000.f);
}

float AKWHeroAIController::TeamPowerNear(uint8 Team, const FVector& Center, float Radius, const AKWHeroCharacter* AlwaysInclude) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	float Sum = 0.f;
	bool bIncluded = false;
	if (Events)
	{
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H->GetTeam() == Team && H->IsTargetable() && (H == AlwaysInclude || FVector::DistSquared2D(H->GetActorLocation(), Center) <= Radius * Radius))
			{
				Sum += HeroPower(H);
				bIncluded |= H == AlwaysInclude;
			}
		}
	}
	if (AlwaysInclude && !bIncluded)
	{
		Sum += HeroPower(AlwaysInclude);
	}
	return Sum;
}

float AKWHeroAIController::TeamPowerConverging(uint8 Team, const FVector& Center, float FightRadius, float ConvergeRadius, const AKWHeroCharacter* AlwaysInclude) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	float Sum = 0.f;
	bool bIncluded = false;
	if (Events)
	{
		const float FightSq = FightRadius * FightRadius;
		const float ConvSq = ConvergeRadius * ConvergeRadius;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (!H || H->GetTeam() != Team || !H->IsTargetable())
			{
				continue;
			}
			if (H == AlwaysInclude)
			{
				Sum += HeroPower(H);
				bIncluded = true;
				continue;
			}
			const float DSq = FVector::DistSquared2D(H->GetActorLocation(), Center);
			if (DSq <= FightSq)
			{
				Sum += HeroPower(H);
			}
			else if (DSq <= ConvSq && H->GetHealthPct() >= 0.32f)
			{
				const AKWHeroAIController* HC = H->GetHeroController();
				if (!HC || !HC->IsBrainEnabled() || !HC->bRetreating)
				{
					Sum += HeroPower(H) * 0.65f;
				}
			}
		}
	}
	if (AlwaysInclude && !bIncluded)
	{
		Sum += HeroPower(AlwaysInclude);
	}
	return Sum;
}

FVector AKWHeroAIController::FallbackPoint(const FVector& Danger) const
{
	const AKWHeroCharacter* Me = GetHero();
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Me)
	{
		return Danger;
	}
	const FVector Loc = Me->GetActorLocation();
	// Nearest living ally that is farther from the danger than we are (regroup), else 9 m toward the fountain.
	const AKWHeroCharacter* Best = nullptr;
	float BestD = KW_M(28.f);
	const float MyDanger = FVector::Dist2D(Loc, Danger);
	if (Events)
	{
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H != Me && H->GetTeam() == Me->GetTeam() && H->IsTargetable() && FVector::Dist2D(H->GetActorLocation(), Danger) > MyDanger + KW_M(3.f))
			{
				const float D = FVector::Dist2D(H->GetActorLocation(), Loc);
				if (D < BestD)
				{
					BestD = D;
					Best = H;
				}
			}
		}
	}
	if (Best && BestD > KW_M(3.f))
	{
		return Best->GetActorLocation();
	}
	return Loc + (Me->GetFountainLocation() - Loc).GetSafeNormal2D() * KW_M(9.f);
}

int32 AKWHeroAIController::CountAlliesOnCamp(int32 CampIndex) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	const AKWHeroCharacter* Me = GetHero();
	int32 N = 0;
	if (Events && Me)
	{
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H != Me && H->GetTeam() == Me->GetTeam() && !H->IsDead())
			{
				const AKWHeroAIController* C = H->GetHeroController();
				if (C && C->GetClaimedCamp() == CampIndex)
				{
					++N;
				}
			}
		}
	}
	return N;
}

bool AKWHeroAIController::IsAllyFightingBoss(const FVector& BossLoc) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	const AKWHeroCharacter* Me = GetHero();
	if (Events && Me)
	{
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H != Me && H->GetTeam() == Me->GetTeam() && H->IsTargetable())
			{
				const AKWHeroAIController* C = H->GetHeroController();
				if (C && C->GetGoal() == EKWBotGoal::Boss && FVector::Dist2D(H->GetActorLocation(), BossLoc) < KW_M(12.f))
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool AKWHeroAIController::TryUseSkills(AKWUnitBase* Target, bool bHeroTarget, bool bTeamFocus)
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero || !Target || Hero->IsBusy())
	{
		return false;
	}
	// Reliably chain skills & ultimates onto team-focused, stunned, or low-HP hero kill targets.
	const bool bHighPriorityKill = bHeroTarget && (bTeamFocus || Target->GetHealthPct() < 0.35f || Target->IsStunned());
	const float CastChance = bHighPriorityKill ? FMath::Max(Profile.SkillCastChance, 0.92f) : Profile.SkillCastChance;
	if (FMath::FRand() > CastChance)
	{
		return false;
	}
	static const EKWSkillSlot Priority[] = { EKWSkillSlot::F, EKWSkillSlot::R, EKWSkillSlot::D, EKWSkillSlot::Q, EKWSkillSlot::W, EKWSkillSlot::E };
	const float Dist = Hero->DistanceTo2D(Target);
	const bool bBossTarget = Target->GetKind() == EKWUnitKind::Neutral && Cast<AKWWorldBoss>(Target) != nullptr;
	for (EKWSkillSlot Slot : Priority)
	{
		if (!Hero->IsSlotReady(Slot))
		{
			continue;
		}
		// spec §4: R / F reserved for heroes, bosses or duels.
		if ((Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F) && !bHeroTarget && !bBossTarget)
		{
			continue;
		}
		const FKWSkillDef Def = Hero->GetSkillDef(Slot);
		// Escape / approach skills without damage: ranged heroes step away from a close enemy, melee heroes close the gap.
		if (Def.Shape == EKWSkillShape::DashCorridor && Def.BaseDamage <= 0.f)
		{
			const bool bRanged = Hero->GetAttackRangeCm() >= 600.f;
			const bool bUse = bHeroTarget && (bRanged ? Dist < KW_M(5.f) : (Dist > Hero->GetAttackRangeCm() + KW_M(1.5f) && Dist < KW_M(Def.DashDist + 5.f)));
			if (!bUse)
			{
				continue;
			}
			const FVector Me = Hero->GetActorLocation();
			const FVector Aim = bRanged && Def.MoveMode != EKWSkillMove::DashBack ? Me * 2.f - Target->GetActorLocation() : Target->GetActorLocation();
			if (Hero->CastSlot(Slot, Aim, nullptr))
			{
				return true;
			}
			continue;
		}
		const bool bSelf = Def.Range <= 0.f;
		// Pure attack buffs (Overdrive, sure crits, attack speed): as soon as a hero is in reach of the weapon.
		if (bSelf && Def.BaseDamage <= 0.f && Def.HealAmount <= 0.f && Def.ShieldAmount <= 0.f
			&& (Def.bGrantsOverdrive || Def.ForcedCrits > 0 || Def.AttackSpeedPct > 0.f || Def.BurnAmpPct > 0.f))
		{
			if (bHeroTarget && Dist <= Hero->GetAttackRangeCm() + KW_M(1.5f) && Hero->CastSlot(Slot, Target->GetActorLocation(), Target))
			{
				return true;
			}
			continue;
		}
		// Pure heal / shield self skills are handled by TrySupportSkills (they would waste their value on a full-HP team).
		if (bSelf && Def.BaseDamage <= 0.f)
		{
			continue;
		}
		if (bSelf ? Dist > KW_M(Def.Radius) + Target->GetUnitRadius() : Dist > KW_M(Def.Range + 1.2f))
		{
			continue;
		}
		if (Hero->CastSlot(Slot, Target->GetActorLocation(), Target))
		{
			return true;
		}
	}
	return false;
}

bool AKWHeroAIController::TrySupportSkills(AKWHeroCharacter* PriorityAlly)
{
	AKWHeroCharacter* Hero = GetHero();
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Hero || !Events || Hero->IsBusy())
	{
		return false;
	}
	const bool bSupport = UKWHeroData::IsSupportClass(Hero->GetClassDef().Id);
	const bool bThreat = PickHeroTarget(KW_M(11.f)) != nullptr || (PriorityAlly && PriorityAlly->GetSecondsSinceHeroDamage() < 3.0f);
	static const EKWSkillSlot Slots[] = { EKWSkillSlot::F, EKWSkillSlot::R, EKWSkillSlot::D, EKWSkillSlot::Q, EKWSkillSlot::W, EKWSkillSlot::E };
	for (EKWSkillSlot Slot : Slots)
	{
		if (!Hero->IsSlotReady(Slot) || ((Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F) && !bThreat))
		{
			continue;
		}
		const FKWSkillDef Def = Hero->GetSkillDef(Slot);
		if (Def.HealAmount <= 0.f && Def.ShieldAmount <= 0.f)
		{
			continue;
		}
		if (Def.Shape == EKWSkillShape::DashCorridor)
		{
			continue; // Opener dash skills (e.g. Seraphina E Radiant Dash) are cast offensively at enemies, not toward allies.
		}
		if (Def.Range > 0.f && !bSupport)
		{
			continue; // damage + heal ground skills are cast at enemies by TryUseSkills
		}
		const float HealR = Def.bGlobalHeal ? BIG_NUMBER : Def.AllyRadius > 0.f ? KW_M(Def.AllyRadius) : (Def.Range > 0.f ? KW_M(Def.Range + 0.5f) : FMath::Max(KW_M(Def.Radius), KW_M(6.5f)));
		AKWHeroCharacter* BestAlly = nullptr;
		float BestNeed = 0.f;
		auto ConsiderAlly = [&](AKWHeroCharacter* Cand)
		{
			if (!Cand || !Cand->IsTargetable() || (Cand != Hero && Hero->DistanceTo2D(Cand) > HealR))
			{
				return;
			}
			const float CHp = Cand->GetHealthPct();
			const bool bHuman = IsHumanControlledHero(Cand);
			const float Thresh = (Cand == PriorityAlly || bHuman) ? 0.74f : (Cand == Hero ? 0.62f : 0.66f);
			const bool bShieldUrgent = Def.HealAmount <= 0.f && bThreat && CHp < 0.88f && (Cand == Hero || Cand == PriorityAlly || bHuman);
			if (CHp < Thresh || bShieldUrgent)
			{
				const float Need = (1.f - CHp) + (Cand == PriorityAlly ? 0.45f : 0.f) + (bHuman ? 0.30f : 0.f) + (Cand->GetSecondsSinceHeroDamage() < 2.5f ? 0.25f : 0.f);
				if (Need > BestNeed)
				{
					BestNeed = Need;
					BestAlly = Cand;
				}
			}
		};
		ConsiderAlly(Hero);
		if (PriorityAlly && PriorityAlly != Hero)
		{
			ConsiderAlly(PriorityAlly);
		}
		for (AKWUnitBase* U : Events->GetUnits())
		{
			AKWHeroCharacter* Ally = Cast<AKWHeroCharacter>(U);
			if (Ally && Ally != Hero && Ally != PriorityAlly && Ally->GetTeam() == Hero->GetTeam())
			{
				ConsiderAlly(Ally);
			}
		}
		if (BestAlly)
		{
			FVector At = Def.Range > 0.f ? BestAlly->GetActorLocation() : Hero->GetActorLocation();
			AKWUnitBase* CastUnit = (Def.Range > 0.f && !Def.bGlobalHeal && Def.HealScope == EKWAllyScope::Default) ? BestAlly : nullptr;
			const bool bHealFollowsAllies = Def.bGlobalHeal || Def.HealScope != EKWAllyScope::Default; // the heal does not depend on the aim
			if (bHealFollowsAllies && Def.Range > 0.f)
			{
				// Global heal + nearby enemy damage: aim at a nearby enemy in range if one exists so both damage and global heal land!
				if (AKWHeroCharacter* NearEnemy = PickHeroTarget(KW_M(Def.Range)))
				{
					At = NearEnemy->GetActorLocation();
					CastUnit = NearEnemy;
				}
				else
				{
					At = Hero->GetActorLocation() + Hero->GetActorForwardVector() * KW_M(2.f);
				}
			}
			if (Hero->CastSlot(Slot, At, CastUnit))
			{
				return true;
			}
		}
	}
	return false;
}

void AKWHeroAIController::ExecuteHeroCombat(AKWHeroCharacter* Hero, AKWHeroCharacter* Target, AKWHeroCharacter* PriorityAlly, bool bTeamFocus)
{
	if (!Hero || !Target)
	{
		return;
	}
	Goal = EKWBotGoal::FightHero;
	ClaimedCamp = INDEX_NONE;
	const float D = Hero->DistanceTo2D(Target);
	const float Hp = Hero->GetHealthPct();
	if (!bTeamFocus && Hp < 0.30f && D < KW_M(6.f) && Target->GetHealthPct() > Hp + 0.15f && TryEscape(Target->GetActorLocation()))
	{
		bRetreating = true;
		return;
	}
	if (D < KW_M(4.5f) && Hero->IsSlotReady(EKWSkillSlot::Guard) && FMath::FRand() < Profile.ParryChance * 0.55f)
	{
		Hero->CastSlot(EKWSkillSlot::Guard, Target->GetActorLocation());
	}
	if (Hero->GetLimitBreak() >= 100.f && D < KW_M(8.5f))
	{
		Hero->CastSlot(EKWSkillSlot::LimitBurst, Target->GetActorLocation(), Target);
	}
	// Offensive kill-secure gap-closer: Flash onto a fleeing low-HP focused target when healthy and safe.
	if (bTeamFocus && Target->GetHealthPct() < 0.25f && Hp > 0.55f
		&& D > Hero->GetAttackRangeCm() + 180.f && D < KW_M(9.5f)
		&& !IsInEnemyBase(Hero->GetTeam(), Target->GetActorLocation())
		&& !IsUnderUntankedEnemyTower(Hero->GetTeam(), Target->GetActorLocation())
		&& Hero->IsSlotReady(EKWSkillSlot::FlashStep) && FMath::FRand() < FMath::Max(Profile.FlashDodgeChance, 0.55f))
	{
		Hero->CastSlot(EKWSkillSlot::FlashStep, Target->GetActorLocation(), Target);
	}
	if (!TrySupportSkills(PriorityAlly))
	{
		TryUseSkills(Target, true, bTeamFocus);
	}
	// If a support bot is helping a badly injured ally just outside heal range, step up to heal them while fighting.
	if (PriorityAlly && PriorityAlly != Hero && UKWHeroData::IsSupportClass(Hero->GetClassDef().Id)
		&& PriorityAlly->GetHealthPct() < 0.52f && Hero->DistanceTo2D(PriorityAlly) > KW_M(6.5f) && Hero->DistanceTo2D(PriorityAlly) < KW_M(15.f))
	{
		bool bHasHealReady = false;
		static const EKWSkillSlot SuppSlots[] = { EKWSkillSlot::Q, EKWSkillSlot::W, EKWSkillSlot::E, EKWSkillSlot::D, EKWSkillSlot::R };
		for (EKWSkillSlot S : SuppSlots)
		{
			if (Hero->IsSlotReady(S))
			{
				const FKWSkillDef Def = Hero->GetSkillDef(S);
				if (Def.HealAmount > 0.f || Def.ShieldAmount > 0.f)
				{
					bHasHealReady = true;
					break;
				}
			}
		}
		if (bHasHealReady)
		{
			MoveGoal(PriorityAlly->GetActorLocation(), EKWBotGoal::FightHero);
			return;
		}
	}
	IssueAttack(Target);
}

static bool HasConsumableSlot(const UKWItemComponent* Items)
{
	for (int32 s = 0; s < UKWItemComponent::NumSlots; ++s)
	{
		const FKWItemDef* D = UKWItemData::Find(Items->GetItemInSlot(s));
		if (D && D->Charges > 0)
		{
			return true;
		}
	}
	return false;
}

FName AKWHeroAIController::NextBuildItem() const
{
	const AKWHeroCharacter* Hero = GetHero();
	const UKWItemComponent* Items = Hero ? Hero->GetItems() : nullptr;
	if (!Items)
	{
		return NAME_None;
	}
	// Counter-buy: enemies that heal (a support, or real lifesteal) get THROTTLED. One anti-heal part, once the core build has started.
	if (Items->GetFreeSlotCount() > 0)
	{
		const FKWItemStats Own = Items->GetItemStats();
		int32 Gear = 0;
		for (const FName& Owned : Items->GetSlots())
		{
			const FKWItemDef* D = UKWItemData::Find(Owned);
			Gear += (D && D->Charges <= 0) ? 1 : 0;
		}
		const bool bHasAntiHeal = Own.ThrottleOnPhysical > 0.f || Own.ThrottleOnMagic > 0.f || Own.AuraThrottle > 0.f;
		const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
		if (!bHasAntiHeal && Gear >= 2 && Events)
		{
			bool bEnemyHeals = false;
			for (const AKWHeroCharacter* E : Events->GetHeroes())
			{
				if (E && E->GetTeam() != Hero->GetTeam() && (UKWHeroData::IsSupportClass(E->GetClassDef().Id)
					|| E->GetAttributes()->GetLifesteal() >= 0.15f || E->GetAttributes()->GetSpellLifesteal() >= 0.15f))
				{
					bEnemyHeals = true;
					break;
				}
			}
			const FKWHeroClassDef& C = Hero->GetClassDef();
			if (bEnemyHeals && !UKWHeroData::IsSupportClass(C.Id))
			{
				return C.Classification == EKWHeroAttr::Intelligence ? FName(TEXT("core_thermal_throttler"))
					: C.Classification == EKWHeroAttr::Strength && C.BuildRole == EKWBuildRole::Tank ? FName(TEXT("tank_core_subambient_chiller"))
					: FName(TEXT("core_dust_filter"));
			}
		}
	}
	for (const FName& Id : UKWItemData::GetBotBuild(Hero->GetClassDef().Id))
	{
		if (Items->HasItem(Id))
		{
			continue;
		}
		// A component already forged into an owned fusion counts as owned.
		bool bForged = false;
		for (const FName& Owned : Items->GetSlots())
		{
			const FKWItemDef* D = UKWItemData::Find(Owned);
			if (D && D->Components.Contains(Id))
			{
				bForged = true;
				break;
			}
		}
		if (bForged)
		{
			continue;
		}
		const FKWItemDef* D = UKWItemData::Find(Id);
		if (!D || (D->Charges > 0 && Items->GetFreeSlotCount() <= 1))
		{
			continue; // keep the last slot for gear
		}
		// Must fit: a free slot, or a fusion whose owned components free one.
		bool bFits = Items->GetFreeSlotCount() > 0 || (D->Charges <= 0 && Items->GetGold() >= 8000.f && HasConsumableSlot(Items));
		for (const FName& C : D->Components)
		{
			bFits |= Items->HasItem(C);
		}
		if (!bFits)
		{
			continue;
		}
		return Id;
	}
	return NAME_None;
}

void AKWHeroAIController::TryShop(double Now)
{
	AKWHeroCharacter* Hero = GetHero();
	UKWItemComponent* Items = Hero ? Hero->GetItems() : nullptr;
	if (!Items || Now < NextShopTime)
	{
		return;
	}
	NextShopTime = Now + Profile.ShopInterval;
	if (!Items->IsInShopRange())
	{
		return;
	}
	// Late game: a full inventory still carrying a consumable trades it for gear when the bot is rich.
	if (Items->GetFreeSlotCount() == 0 && Items->GetGold() >= 8000.f)
	{
		for (int32 s = 0; s < UKWItemComponent::NumSlots; ++s)
		{
			const FKWItemDef* D = UKWItemData::Find(Items->GetItemInSlot(s));
			if (D && D->Charges > 0)
			{
				Items->SellItem(s);
				break;
			}
		}
	}
	// Buy down the build list while affordable (several purchases per visit, like the web auto-shop).
	for (int32 Guard = 0; Guard < 4; ++Guard)
	{
		const FName Next = NextBuildItem();
		if (Next.IsNone() || !Items->CanBuyItem(Next) || !Items->BuyItem(Next))
		{
			break;
		}
	}
	// Upgrade any owned upgradeable Core items (Lv.1 -> Lv.5) when affordable inside shop range.
	for (int32 s = 0; s < UKWItemComponent::NumSlots; ++s)
	{
		if (Items->CanUpgradeSlot(s))
		{
			Items->UpgradeSlot(s);
		}
	}
}

bool AKWHeroAIController::TryEscape(const FVector& AwayFrom)
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero)
	{
		return false;
	}
	const FVector Loc = Hero->GetActorLocation();
	const FVector Fountain = Hero->GetFountainLocation();
	FVector Dir = (Fountain - Loc).GetSafeNormal2D() * 0.7f + (Loc - AwayFrom).GetSafeNormal2D() * 0.3f;
	Dir = Dir.GetSafeNormal2D();
	auto ClampSkyDest = [this](FVector P) -> FVector
	{
		if (bSkybridgeMode)
		{
			P.X = FMath::Clamp(P.X, -KW_M(64.f), KW_M(64.f));
			const float MaxY = SkybridgeWalkHalfY((float)P.X) - 40.f;
			P.Y = FMath::Clamp(P.Y, -MaxY, MaxY);
		}
		return P;
	};
	if (Hero->IsSlotReady(EKWSkillSlot::FlashStep) && FMath::FRand() < Profile.FlashDodgeChance)
	{
		if (Hero->CastSlot(EKWSkillSlot::FlashStep, ClampSkyDest(Loc + Dir * KW_M(6.2f))))
		{
			UE_LOG(LogKachiWars, Verbose, TEXT("KWBot: %s Flash Step escape"), *Hero->GetDisplayName().ToString());
			return true;
		}
	}
	if (UKWItemComponent* Items = Hero->GetItems())
	{
		const int32 BlinkSlot = Items->FindActiveSlot(TEXT("blink"));
		if (BlinkSlot != INDEX_NONE && Items->UseItemSlotAt(BlinkSlot, ClampSkyDest(Loc + Dir * KW_M(14.f))))
		{
			return true;
		}
	}
	return false;
}

void AKWHeroAIController::MoveGoal(const FVector& Dest, EKWBotGoal InGoal)
{
	Goal = InGoal;
	if (Order != EKWOrder::Move || FVector::DistSquared2D(OrderLocation, Dest) > FMath::Square(150.f))
	{
		IssueMove(Dest);
	}
}

void AKWHeroAIController::IssueAttackOrApproach(AKWUnitBase* Target, EKWBotGoal InGoal)
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero || !Target)
	{
		return;
	}
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	if (Fow && !Fow->IsUnitVisibleToTeam(Target, Hero->GetTeam()))
	{
		MoveGoal(Target->GetActorLocation(), InGoal);
		return;
	}
	Goal = InGoal;
	IssueAttack(Target);
}

void AKWHeroAIController::Think()
{
	AKWHeroCharacter* Hero = GetHero();
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!bBrainEnabled || bFrozen || !Hero || !Events || Hero->IsDead() || Hero->IsStunned() || Hero->IsJumpingFromPad())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	// -KWBotTrace: one line per bot every 3 s (goal, order, position, speed, target) for diagnosing stuck / idle bots.
	static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("KWBotTrace"));
	if (bTrace && Now >= NextTraceTime)
	{
		NextTraceTime = Now + 3.0;
		const FVector L = Hero->GetActorLocation();
		const AKWUnitBase* TT = OrderTarget.Get();
		UE_LOG(LogKachiWars, Display, TEXT("KWBotTrace t=%.0f %s team=%d goal=%s order=%d hp=%.0f%% at=(%.0f,%.0f) vel=%.0f path=%d direct=%d dest=(%.0f,%.0f) tgt=%s thp=%.0f%% edge=%.0f range=%.0f atkReady=%d tat=(%.0f,%.0f) navDest=(%.0f,%.0f)"),
			Now, *Hero->GetDisplayName().ToString(), (int32)Hero->GetTeam(), *UEnum::GetValueAsString(Goal), (int32)Order,
			Hero->GetHealthPct() * 100.f, L.X / 100.f, L.Y / 100.f, Hero->GetVelocity().Size2D(),
			(int32)GetMoveStatus(), Hero->HasDirectMoveTarget() ? 1 : 0, OrderLocation.X / 100.f, OrderLocation.Y / 100.f,
			TT ? *TT->GetName() : TEXT("-"), TT ? TT->GetHealthPct() * 100.f : 0.f, TT ? Hero->EdgeDistanceTo(TT) : 0.f,
			Hero->GetAttackRangeCm(), Hero->IsBasicAttackReady() ? 1 : 0,
			TT ? TT->GetActorLocation().X / 100.f : 0.f, TT ? TT->GetActorLocation().Y / 100.f : 0.f, LastNavDest.X / 100.f, LastNavDest.Y / 100.f);
	}
	CheckStuck(Hero, Now);
	AKWArenaDirector* Director = GetDirector();
	if (AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr; GS && GS->IsUniteMode())
	{
		ThinkUnite(Hero, GS, Director, Events, Now);
		return;
	}
	const FVector Loc = Hero->GetActorLocation();
	const uint8 Team = Hero->GetTeam();
	const float Hp = Hero->GetHealthPct();
	const FVector Fountain = Hero->GetFountainLocation();
	UKWItemComponent* Items = Hero->GetItems();

	// 0. Shopping (in range), healing potions & Support/Tank item actives.
	TryShop(Now);
	if (Items && !Hero->IsInFountain())
	{
		if (Hp < 0.45f)
		{
			const int32 Potion = Items->FindActiveSlot(TEXT("heal_potion"));
			if (Potion != INDEX_NONE)
			{
				Items->UseItemSlot(Potion);
			}
		}
		if (Hero->GetSecondsSinceHeroDamage() < 2.5f)
		{
			// Sleep Mode Switch: 2 s untouchable when an enemy hero is about to finish us (lets a tower, ally or the Failsafe catch up).
			if (Hp < 0.22f && Hero->GetSecondsSinceHeroDamage() < 1.0f)
			{
				const int32 SleepSlot = Items->FindActiveSlot(TEXT("sleep_mode"));
				if (SleepSlot != INDEX_NONE && Items->GetSlotCooldownRemaining(SleepSlot) <= 0.f)
				{
					Items->UseItemSlot(SleepSlot);
				}
			}
			if (Hp < 0.72f)
			{
				const int32 FortSlot = Items->FindActiveSlot(TEXT("fortress_stance"));
				if (FortSlot != INDEX_NONE)
				{
					Items->UseItemSlot(FortSlot);
				}
			}
			const int32 BarrSlot = Items->FindActiveSlot(TEXT("team_barrier"));
			if (BarrSlot != INDEX_NONE)
			{
				bool bNeedTeamBarrier = (Hp < 0.70f);
				if (!bNeedTeamBarrier)
				{
					for (AKWHeroCharacter* Ally : Events->GetHeroes())
					{
						if (Ally && Ally != Hero && Ally->GetTeam() == Team && !Ally->IsDead()
							&& Ally->GetHealthPct() < 0.72f && Hero->DistanceTo2D(Ally) <= KW_M(12.f))
						{
							bNeedTeamBarrier = true;
							break;
						}
					}
				}
				if (bNeedTeamBarrier)
				{
					Items->UseItemSlot(BarrSlot);
				}
			}
			if (Hp < 0.65f || Hero->GetDefenseBreakStacks() > 0)
			{
				const int32 CleanseSlot = Items->FindActiveSlot(TEXT("cleanse_haste"));
				if (CleanseSlot != INDEX_NONE)
				{
					Items->UseItemSlot(CleanseSlot);
				}
			}
		}
	}
	if (Hero->IsRecalling())
	{
		Goal = EKWBotGoal::Recall;
		return;
	}

	// 1. Retreat (HP < 22 %) to the fountain, heal there until 82 %.
	if (!bRetreating && Hp < Profile.RetreatHpPct)
	{
		bRetreating = true;
		ClaimedCamp = INDEX_NONE;
	}
	if (bRetreating && Hp >= 0.82f)
	{
		bRetreating = false;
	}
	AKWHeroCharacter* Threat = PickHeroTarget(KW_M(14.f));
	if (bRetreating)
	{
		Goal = EKWBotGoal::Retreat;
		if (Threat && Hero->DistanceTo2D(Threat) < KW_M(9.5f))
		{
			TryEscape(Threat->GetActorLocation());
		}
		if (!Threat && FVector::Dist2D(Loc, Fountain) > KW_M(25.f) && Hero->IsSlotReady(EKWSkillSlot::Recall))
		{
			IssueStop();
			Hero->CastSlot(EKWSkillSlot::Recall, Loc);
			return;
		}
		if (Hero->IsInFountain() && FVector::Dist2D(Loc, Fountain) < KW_M(4.f))
		{
			if (Order != EKWOrder::None) IssueStop();
			return;
		}
		// Blink Charm home: it is disabled for 3 s after hero damage (spec), so TryEscape's under-fire blink rarely works;
		// once the chase breaks off, blink toward the fountain (logs showed 0 Blink uses in 8-minute matches).
		if (Items && FVector::Dist2D(Loc, Fountain) > KW_M(16.f))
		{
			const int32 BlinkSlot = Items->FindActiveSlot(TEXT("blink"));
			if (BlinkSlot != INDEX_NONE)
			{
				const FVector Dir = (Fountain - Loc).GetSafeNormal2D();
				if (Items->UseItemSlotAt(BlinkSlot, Loc + Dir * KW_M(14.f)))
				{
					return;
				}
			}
		}
		// The mid outpost pad is a shortcut home when it is much closer than the fountain.
		FVector MidPad;
		if (Director && Hero->GetTeleportCooldownRemaining() <= 0.f && Director->GetPad(Team, false, MidPad)
			&& FVector::Dist2D(Loc, MidPad) < FVector::Dist2D(Loc, Fountain) * 0.45f)
		{
			MoveGoal(MidPad, EKWBotGoal::Retreat);
			return;
		}
		MoveGoal(Fountain, EKWBotGoal::Retreat);
		return;
	}

	// Recall trip to shop when rich and safe.
	const FName NextItem = NextBuildItem();
	if (!NextItem.IsNone() && Items && !Threat && !DefendTarget.IsValid() && Now >= NextRecallCheck && FVector::Dist2D(Loc, Fountain) > KW_M(30.f) && Hero->IsSlotReady(EKWSkillSlot::Recall))
	{
		NextRecallCheck = Now + 4.0;
		const int32 Cost = Items->GetPurchaseCost(NextItem);
		if (Items->GetGold() >= Cost && (Hp < 0.7f || Items->GetGold() >= Cost + 5000 || FMath::FRand() < 0.2f))
		{
			IssueStop();
			if (Hero->CastSlot(EKWSkillSlot::Recall, Loc))
			{
				Goal = EKWBotGoal::Recall;
				ClaimedCamp = INDEX_NONE;
				UE_LOG(LogKachiWars, Log, TEXT("KWBot: %s recalls to shop (%.0f g, next %s %d g)"), *Hero->GetDisplayName().ToString(), Items->GetGold(), *NextItem.ToString(), Cost);
				return;
			}
		}
	}

	// Never fight inside the enemy base: drop a chase that went in there and walk back out to the centre side.
	if (Order == EKWOrder::Attack && OrderTarget.IsValid() && IsInEnemyBase(Team, OrderTarget->GetActorLocation()))
	{
		IssueStop();
	}
	if (IsInEnemyBase(Team, Loc))
	{
		ClaimedCamp = INDEX_NONE;
		const FVector OutPt = (bThreeLaneMode || bSkybridgeMode)
			? Loc + (Fountain - Loc).GetSafeNormal2D() * KW_M(12.f)
			: FVector(KWTeam::MarchSign(Team) * KW_M(34.f), FMath::Clamp(Loc.Y, -KW_M(10.f), KW_M(10.f)), Loc.Z);
		MoveGoal(OutPt, EKWBotGoal::Advance);
		return;
	}

	// 1.2. DEFEND ALLY: answer an attack on the player (42 m) or an allied bot (24 m) — hero, boss, camp or minion attacker
	// within a 16 m leash of the ally — and join the player on the hero / boss they are attacking.
	if (TryDefendAlly(Hero, Now))
	{
		return;
	}

	// Regroup after a lost fight: a bot standing in its own base waits at the fountain while two or more allies are about
	// to respawn (< 9 s), UNLESS an active ally is fighting right outside our base and needs immediate backup.
	AKWHeroCharacter* UrgentBaseAlly = nullptr;
	bool bUrgentBaseRescue = false;
	AKWHeroCharacter* BaseFightTarget = (Hp >= FMath::Max(0.32f, Profile.RetreatHpPct + 0.08f))
		? FindAllyAssistTarget(KW_M(34.f), UrgentBaseAlly, bUrgentBaseRescue)
		: nullptr;
	if (FVector::Dist2D(Loc, Fountain) < KW_M(9.f) && !Threat && !BaseFightTarget)
	{
		int32 Soon = 0;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H != Hero && H->GetTeam() == Team && H->IsDead() && H->GetRespawnRemaining() < 9.f)
			{
				++Soon;
			}
		}
		if (Soon >= 2)
		{
			Goal = EKWBotGoal::Idle;
			if (Order != EKWOrder::None) IssueStop();
			return;
		}
	}

	// Leaving the base (Classic 1-lane arena): if a stronger enemy group waits in front of it, hold at fountain
	// (unless an ally outside is actively fighting and we have a real chance to help them).
	if (!bThreeLaneMode && !bSkybridgeMode && !BaseFightTarget)
	{
		const float S = KWTeam::MarchSign(Team);
		if (Loc.X * S < -KW_M(42.f) && !Threat && !bRetreating)
		{
			const FVector Exit(-S * KW_M(32.f), 0.f, Loc.Z);
			const float Theirs = TeamPowerNear((uint8)(1 - Team), Exit, KW_M(16.f), nullptr);
			if (Theirs > 0.f)
			{
				const float Ours = TeamPowerNear(Team, Fountain, KW_M(26.f), Hero);
				if (Theirs > Ours * 1.15f)
				{
					ClaimedCamp = INDEX_NONE;
					const FVector Hold = Fountain + FVector(S * KW_M(3.f), LaneY * 0.3f, 0.f);
					if (FVector::Dist2D(Loc, Hold) > KW_M(2.5f))
					{
						MoveGoal(Hold, EKWBotGoal::Idle);
					}
					else
					{
						Goal = EKWBotGoal::Idle;
					}
					return;
				}
			}
		}
	}

	// 1.5. TEAMWORK & ALLY ASSIST (highest combat priority after survival):
	// Collapse immediately whenever YOU (human player) or an allied bot are fighting, attacking, or getting jumped
	// so the squad focus-fires the same target and chains kills together instead of farming nearby camps/minions.
	if (Hp >= FMath::Max(0.28f, Profile.RetreatHpPct + 0.06f))
	{
		const float AssistDist = bThreeLaneMode ? KW_M(38.f) : KW_M(48.f);
		AKWHeroCharacter* AssistedAlly = nullptr;
		bool bUrgentRescue = false;
		if (AKWHeroCharacter* AssistTarget = FindAllyAssistTarget(AssistDist, AssistedAlly, bUrgentRescue))
		{
			const bool bHelpingHuman = IsHumanControlledHero(AssistedAlly);
			const float DAssist = Hero->DistanceTo2D(AssistTarget);
			const float Ours = TeamPowerConverging(Team, AssistTarget->GetActorLocation(), KW_M(16.f), KW_M(30.f), Hero);
			const float Theirs = TeamPowerNear(AssistTarget->GetTeam(), AssistTarget->GetActorLocation(), KW_M(12.f), AssistTarget);
			const bool bKillable = AssistTarget->GetHealthPct() < 0.34f && Hp > 0.34f;
			const bool bTakeAssist = bKillable
				|| (bUrgentRescue && Theirs <= Ours * (bHelpingHuman ? 2.0f : 1.75f))
				|| (bHelpingHuman && Ours >= Theirs * 0.50f)
				|| (Ours >= Theirs * 0.58f);
			if (bTakeAssist)
			{
				// Even while sprinting in, use base corner teleport pad on Classic Coliseum only if the outer corner destination genuinely cuts distance to the fight.
				const float Sign = KWTeam::MarchSign(Team);
				FVector Pad, DestPad;
				if (!bThreeLaneMode && !bSkybridgeMode && Director && DAssist > KW_M(26.f)
					&& Hero->GetTeleportCooldownRemaining() <= 0.f && Director->GetPad(Team, true, Pad) && Director->GetPad(Team, false, DestPad)
					&& Loc.X * Sign < -KW_M(44.f)
					&& FVector::Dist2D(DestPad, AssistTarget->GetActorLocation()) + KW_M(10.f) < DAssist)
				{
					MoveGoal(Pad, EKWBotGoal::Teleport);
					return;
				}
				ExecuteHeroCombat(Hero, AssistTarget, AssistedAlly, true);
				return;
			}
		}
	}

	// 2. Power rune within 22 m.
	if (Director)
	{
		for (AKWPowerRune* R : Director->GetActiveRunes())
		{
			if (FVector::Dist2D(R->GetActorLocation(), Loc) < KW_M(22.f) && !(Threat && Hero->DistanceTo2D(Threat) < KW_M(6.f)))
			{
				ClaimedCamp = INDEX_NONE;
				MoveGoal(R->GetActorLocation(), EKWBotGoal::Rune);
				return;
			}
		}
	}

	// 3. Engage an enemy hero in range (shared team focus-fire) when the local fight is winnable.
	//    Uses TeamPowerConverging so incoming teammates are counted and bots don't abandon an ally mid-fight.
	AKWHeroCharacter* HeroTarget = PickHeroTarget(KW_M(21.f) * Profile.Aggression);
	AKWHeroCharacter* NearbyFightAlly = nullptr;
	if (HeroTarget)
	{
		const float D0 = Hero->DistanceTo2D(HeroTarget);
		const float Ours = TeamPowerConverging(Team, HeroTarget->GetActorLocation(), KW_M(16.f), KW_M(28.f), Hero);
		const float Theirs = TeamPowerNear(HeroTarget->GetTeam(), HeroTarget->GetActorLocation(), KW_M(12.f), HeroTarget);
		const bool bKillable = HeroTarget->GetHealthPct() < 0.30f && Hp > 0.36f && D0 < KW_M(12.f);
		// Check if an ally is already engaged with HeroTarget right here (don't leave them to die!).
		bool bAllyAlreadyFighting = false;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			AKWHeroCharacter* Ally = Cast<AKWHeroCharacter>(U);
			if (Ally && Ally != Hero && Ally->GetTeam() == Team && Ally->IsTargetable()
				&& Ally->DistanceTo2D(HeroTarget) < KW_M(14.f))
			{
				const AKWHeroAIController* AC = Ally->GetHeroController();
				if ((AC && AC->GetOrder() == EKWOrder::Attack && AC->GetOrderTarget() == HeroTarget)
					|| Ally->GetSecondsSinceHeroDamage() < 2.5f)
				{
					bAllyAlreadyFighting = true;
					if (!NearbyFightAlly || IsHumanControlledHero(Ally))
					{
						NearbyFightAlly = Ally;
					}
				}
			}
		}
		bool bFavourable = bKillable || Ours >= Theirs * (bAllyAlreadyFighting ? 0.54f : 0.62f);
		const bool bUnderFire = Hero->GetSecondsSinceHeroDamage() < 1.5f;
		const bool bEngaged = bUnderFire && D0 < KW_M(7.f);
		if (!bFavourable && (bEngaged || bAllyAlreadyFighting) && Theirs <= Ours * 2.1f)
		{
			bFavourable = true;
		}
		if (!bFavourable && (Theirs > Ours * 1.65f || Hp < 0.45f || bEngaged))
		{
			if (D0 < KW_M(6.f) && (Hp < 0.45f || bUnderFire))
			{
				TryEscape(HeroTarget->GetActorLocation());
			}
			ClaimedCamp = INDEX_NONE;
			MoveGoal(FallbackPoint(HeroTarget->GetActorLocation()), EKWBotGoal::Retreat);
			return;
		}
		if (!bFavourable)
		{
			HeroTarget = nullptr;
		}
	}
	if (HeroTarget)
	{
		ExecuteHeroCombat(Hero, HeroTarget, NearbyFightAlly, NearbyFightAlly != nullptr);
		return;
	}
	TrySupportSkills(nullptr);

	// 4. North (Boss Lisa) or South (Boss Jensen) world boss (Lv >= 10 and HP >= 65 %, within 34 m) or join allies already on it.
	if (Director)
	{
		if (AKWWorldBoss* Boss = Director->GetNearestBoss(Loc))
		{
			const float BD = FVector::Dist2D(Boss->GetActorLocation(), Loc);
			const bool bWants = (Hero->GetHeroLevel() >= 10 && Hp >= 0.65f && BD < KW_M(34.f))
				|| (Goal == EKWBotGoal::Boss && Hp >= 0.35f && BD < KW_M(30.f))
				|| (Hp >= 0.5f && BD < KW_M(34.f) && IsAllyFightingBoss(Boss->GetActorLocation()));
			if (bWants)
			{
				ClaimedCamp = INDEX_NONE;
				// Dodge the Whirlwind Cleave telegraph: step out of the circle while it charges.
				if (Boss->GetTelegraphProgress() > 0.f && BD < KW_M(Boss->SkillRadiusM + 0.8f))
				{
					const FVector Out = Boss->GetActorLocation() + (Loc - Boss->GetActorLocation()).GetSafeNormal2D() * KW_M(Boss->SkillRadiusM + 1.8f);
					MoveGoal(Out, EKWBotGoal::Boss);
					return;
				}
				if (BD < KW_M(14.f))
				{
					TryUseSkills(Boss, false);
				}
				IssueAttackOrApproach(Boss, EKWBotGoal::Boss);
				return;
			}
		}
	}

	// 4.5. Leave the base through the corner teleport pad for flank-assigned bots (base corner -> outer corner flank),
	//      while mid-assigned bots march directly out the center gateway.
	const float Sign = KWTeam::MarchSign(Team);
	FVector Pad;
	if (!bThreeLaneMode && !bSkybridgeMode && Director && Hero->GetTeleportCooldownRemaining() <= 0.f && Director->GetPad(Team, true, Pad)
		&& Loc.X * Sign < -KW_M(44.f) && FMath::Abs(LaneY) >= KW_M(4.f))
	{
		ClaimedCamp = INDEX_NONE;
		MoveGoal(Pad, EKWBotGoal::Teleport);
		return;
	}

	// 5. Skirmish (prioritized over passive camp farming!): healthy bot with its group converging hunts the best visible
	//    enemy hero within 30 m when the fight AT THE TARGET is favourable — turns the map into active team kills.
	if (Hp >= 0.52f && !Hero->IsInFountain())
	{
		AKWHeroCharacter* Prey = PickHeroTarget(KW_M(30.f));
		// Do not hunt deep into the enemy half (their base approach) unless the prey is nearly dead.
		if (!bThreeLaneMode && !bSkybridgeMode && Prey && Prey->GetActorLocation().X * KWTeam::MarchSign(Team) > KW_M(28.f) && Prey->GetHealthPct() > 0.38f)
		{
			Prey = nullptr;
		}
		if (Prey)
		{
			const float Ours = TeamPowerConverging(Team, Prey->GetActorLocation(), KW_M(16.f), KW_M(28.f), Hero);
			const float Theirs = TeamPowerNear(Prey->GetTeam(), Prey->GetActorLocation(), KW_M(12.f), Prey);
			if (Ours >= Theirs * 0.80f || Prey->GetHealthPct() < 0.30f)
			{
				ExecuteHeroCombat(Hero, Prey, nullptr, true);
				return;
			}
		}
	}

	// 5.5. Kill Race: a squad hunt on a beatable visible enemy outranks farming camps and minions (bots join the team fight).
	if (!bThreeLaneMode && !bSkybridgeMode && Hp >= 0.5f && ExecuteTeamPlan(Hero, Events, Director, Now, true))
	{
		return;
	}

	// 6. Neutral camps (tier 1) within 26 m, max 2 bots per camp (walks into Fog of War vision before attacking).
	if (Director)
	{
		int32 Camp = ClaimedCamp;
		if (Camp != INDEX_NONE && (!Director->GetCamps().IsValidIndex(Camp) || Director->GetAliveCount(Director->GetCamps()[Camp]) == 0))
		{
			Camp = INDEX_NONE;
		}
		if (Camp == INDEX_NONE && Hp >= 0.45f)
		{
			const int32 Candidate = Director->FindCamp(Loc, KW_M(26.f), 1);
			const double* CampBlocked = UnreachableCampUntil.Find(Candidate);
			if (Candidate != INDEX_NONE && CountAlliesOnCamp(Candidate) < 2 && !(CampBlocked && Now < *CampBlocked))
			{
				Camp = Candidate;
			}
		}
		ClaimedCamp = Camp;
		if (Camp != INDEX_NONE)
		{
			AKWNeutralUnit* Creep = Director->GetCampTarget(Camp, Loc);
			if (Creep && IsUnreachable(Creep))
			{
				UnreachableCampUntil.Add(Camp, Now + 10.0);
				ClaimedCamp = INDEX_NONE;
				Creep = nullptr;
			}
			if (Creep)
			{
				if (Director->GetAliveCount(Director->GetCamps()[Camp]) >= 2 && Hero->DistanceTo2D(Creep) < KW_M(8.f))
				{
					TryUseSkills(Creep, false);
				}
				IssueAttackOrApproach(Creep, EKWBotGoal::Camp);
				return;
			}
		}
	}

	// 7. Farm minions.
	AKWUnitBase* Minion = FindNearestReachableEnemy(Team, Loc, KW_M(18.f), EKWUnitKind::Minion);
	if (Minion)
	{
		Scratch.Reset();
		Events->QueryEnemies(Team, Minion->GetActorLocation(), KW_M(5.f), Scratch);
		if (Scratch.Num() >= 3 && Hero->DistanceTo2D(Minion) < KW_M(10.f))
		{
			TryUseSkills(Minion, false);
		}
		IssueAttackOrApproach(Minion, EKWBotGoal::Minions);
		return;
	}

	// 7b. On 3-Lane Cyber Rift & Skybridge ARAM: siege enemy Defense Towers (and enemy Core on Skybridge) when minions are tanking or hero is healthy.
	if (bThreeLaneMode || bSkybridgeMode)
	{
		if (AKWUnitBase* Struct = Events->FindNearestEnemy(Team, Loc, KW_M(13.5f), EKWUnitKind::Structure))
		{
			const bool bIsTower = Cast<AKWDefenseTower>(Struct) != nullptr;
			const bool bIsCore = bSkybridgeMode && Cast<AKWCore>(Struct) != nullptr;
			if (bIsTower || bIsCore)
			{
				bool bAlliedCreepNear = false;
				for (AKWUnitBase* U : Events->GetUnits())
				{
					if (U && U->GetTeam() == Team && U->GetKind() == EKWUnitKind::Minion && U->IsTargetable()
						&& FVector::Dist2D(U->GetActorLocation(), Struct->GetActorLocation()) < 980.f)
					{
						bAlliedCreepNear = true;
						break;
					}
				}
				// Only siege a Defense Tower when allied minions are tanking (avoid fortified no-minion tower shots); Core can be finished when healthy.
				if (bAlliedCreepNear || (bIsCore && Hp > 0.55f))
				{
					Goal = EKWBotGoal::Advance;
					IssueAttack(Struct);
					return;
				}
			}
		}
	}

	// 9. Advance & Squad Rally (escort active human teammates / group up instead of sitting behind alone!).
	if ((bThreeLaneMode || bSkybridgeMode) && Hp >= 0.5f && ExecuteTeamPlan(Hero, Events, Director, Now, true))
	{
		return;
	}
	if (bThreeLaneMode && ThreeLanePath.Num() >= 2)
	{
		// In mid/late game (or when an active human ally pushes nearby), group up with them for kills & tower pushes.
		const float RallyReach = Hero->GetHeroLevel() >= 7 ? KW_M(55.f) : KW_M(38.f);
		if (AKWHeroCharacter* RallyAlly = FindActiveRallyAlly(RallyReach); RallyAlly && IsHumanControlledHero(RallyAlly))
		{
			const FVector EscortPt = RallyAlly->GetActorLocation() + FVector(-Sign * 240.f, FMath::Clamp(LaneY * 0.25f, -450.f, 450.f), 0.f);
			if (!IsInEnemyBase(Team, EscortPt) && !IsUnderUntankedEnemyTower(Team, EscortPt) && FVector::Dist2D(Loc, EscortPt) > KW_M(3.5f))
			{
				MoveGoal(EscortPt, EKWBotGoal::Advance);
				return;
			}
		}
		// Advance waypoint index as we pass points along our Top/Mid/Bot lane; stop near river/mid-lane enemy front.
		const int32 MaxIdx = FMath::Max(1, ThreeLanePath.Num() - 2);
		while (ThreeLaneWpIdx < MaxIdx && FVector::Dist2D(Loc, ThreeLanePath[ThreeLaneWpIdx]) < 560.f)
		{
			++ThreeLaneWpIdx;
		}
		const FVector DestPt = ThreeLanePath[FMath::Clamp(ThreeLaneWpIdx, 0, MaxIdx)];
		if (FVector::Dist2D(Loc, DestPt) > 260.f)
		{
			MoveGoal(DestPt, EKWBotGoal::Advance);
		}
		else
		{
			Goal = EKWBotGoal::Idle;
		}
		return;
	}
	if (bSkybridgeMode)
	{
		const float SafeLaneY = FMath::Clamp(LaneY, -KW_M(13.5f), KW_M(13.5f));
		// Always find an active ally ahead on the bridge (preferring YOU!) instead of walking backwards when an ally is >14 m ahead.
		AKWHeroCharacter* RallyAlly = FindActiveRallyAlly(KW_M(120.f));
		int32 AlliesAlive = 0, AlliesNear = 0;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H != Hero && H->GetTeam() == Team && !H->IsDead())
			{
				++AlliesAlive;
				AlliesNear += FVector::DistSquared2D(H->GetActorLocation(), Loc) < FMath::Square(KW_M(18.f)) ? 1 : 0;
			}
		}
		// Compute safe forward tower clamp so bots never suicide under untanked towers while rallying.
		float MaxSafeX = Sign * KW_M(54.f);
		if (AKWUnitBase* NextStruct = Events->FindNearestEnemy(Team, Loc, KW_M(140.f), EKWUnitKind::Structure))
		{
			const bool bIsTower = Cast<AKWDefenseTower>(NextStruct) != nullptr;
			bool bCreepTanking = false;
			for (AKWUnitBase* U : Events->GetUnits())
			{
				if (U && U->GetTeam() == Team && U->GetKind() == EKWUnitKind::Minion && U->IsTargetable()
					&& FVector::Dist2D(U->GetActorLocation(), NextStruct->GetActorLocation()) < 980.f)
				{
					bCreepTanking = true;
					break;
				}
			}
			const float StandOff = (bIsTower && !bCreepTanking) ? KW_M(10.5f) : KW_M(4.5f);
			MaxSafeX = FMath::Clamp(NextStruct->GetActorLocation().X - Sign * StandOff, -KW_M(54.f), KW_M(54.f));
		}
		FVector Front;
		if (RallyAlly && (IsHumanControlledHero(RallyAlly) || (AlliesAlive > 0 && AlliesNear == 0)))
		{
			const float AllyX = RallyAlly->GetActorLocation().X - Sign * 180.f;
			const float ClampedX = (Sign > 0.f) ? FMath::Min(AllyX, MaxSafeX) : FMath::Max(AllyX, MaxSafeX);
			const float ClampedY = FMath::Clamp(RallyAlly->GetActorLocation().Y + LaneY * 0.28f, -KW_M(10.f), KW_M(10.f));
			Front = FVector(ClampedX, ClampedY, Loc.Z);
		}
		else
		{
			const bool bAlone = AlliesAlive > 0 && AlliesNear == 0;
			const float TargetX = bAlone ? (Sign * -KW_M(10.f)) : MaxSafeX;
			Front = FVector(TargetX, SafeLaneY, Loc.Z);
		}
		if (FVector::Dist2D(Loc, Front) > KW_M(3.f))
		{
			MoveGoal(Front, EKWBotGoal::Advance);
		}
		else
		{
			Goal = EKWBotGoal::Idle;
		}
		return;
	}
	// Classic Coliseum: escort an active human teammate; otherwise follow the shared team plan (hunt together, regroup
	// together, or sweep camps / runes / centre / flanks as a squad) - bots never park at a fixed front point.
	if (AKWHeroCharacter* RallyAlly = FindActiveRallyAlly(KW_M(90.f)); RallyAlly && IsHumanControlledHero(RallyAlly))
	{
		const FVector Cand = RallyAlly->GetActorLocation() + FVector(-Sign * 220.f, FMath::Clamp(LaneY * 0.30f, -550.f, 550.f), 0.f);
		if (!IsInEnemyBase(Team, Cand) && FVector::Dist2D(Loc, Cand) > KW_M(3.f))
		{
			MoveGoal(Cand, EKWBotGoal::Advance);
			return;
		}
	}
	ExecuteTeamPlan(Hero, Events, Director, Now, false);
}

// =====================================================================================================================
// Pokémon UNITE Tropical Arena AI Brain (Orbs -> Goal Dunking -> Objectives -> Skirmish -> Wild Camps -> Jump Pad)
// =====================================================================================================================

bool AKWHeroAIController::IsGoalUnlockedForAttack(const AKWGoalZone* TargetGoal, const AKWArenaDirector* Director) const
{
	if (!TargetGoal || !Director || TargetGoal->IsBroken())
	{
		return false;
	}
	const int32 Tier = TargetGoal->GetGoalTier();
	if (Tier <= 1)
	{
		return true;
	}
	const TArray<TObjectPtr<AKWGoalZone>>& AllGoals = Director->GetGoalZones();
	const uint8 GoalTeam = TargetGoal->GetTeam();
	if (Tier == 2)
	{
		for (AKWGoalZone* Other : AllGoals)
		{
			if (Other && IsValid(Other) && Other->GetTeam() == GoalTeam && Other->GetLaneId() == TargetGoal->GetLaneId()
				&& Other->GetGoalTier() == 1 && !Other->IsBroken())
			{
				return false;
			}
		}
		return true;
	}
	// Base (Tier 3): requires at least one enemy Tier 2 broken
	int32 TotalT2 = 0, BrokenT2 = 0;
	for (AKWGoalZone* Other : AllGoals)
	{
		if (Other && IsValid(Other) && Other->GetTeam() == GoalTeam && Other->GetGoalTier() == 2)
		{
			++TotalT2;
			if (Other->IsBroken()) ++BrokenT2;
		}
	}
	return TotalT2 == 0 || BrokenT2 > 0;
}

AKWGoalZone* AKWHeroAIController::FindBestScorableEnemyGoal(const AKWHeroCharacter* Hero, const AKWArenaDirector* Director, bool& bOutWeakened) const
{
	bOutWeakened = false;
	if (!Hero || !Director)
	{
		return nullptr;
	}
	const FVector Loc = Hero->GetActorLocation();
	const uint8 MyTeam = Hero->GetTeam();
	AKWGoalZone* Best = nullptr;
	float BestScore = BIG_NUMBER;
	for (AKWGoalZone* G : Director->GetGoalZones())
	{
		if (!G || !IsValid(G) || G->IsBroken() || G->GetTeam() == MyTeam || !IsGoalUnlockedForAttack(G, Director))
		{
			continue;
		}
		const bool bWeak = G->IsWeakenedNow();
		const float Dist = FVector::Dist2D(Loc, G->GetActorLocation());
		// Strongly prefer weakened goals and nearby goals
		const float Score = Dist - (bWeak ? 2400.f : 0.f);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = G;
			bOutWeakened = bWeak;
		}
	}
	return Best;
}

void AKWHeroAIController::ThinkUnite(AKWHeroCharacter* Hero, AKWGameState* GS, AKWArenaDirector* Director, UKWEventsSubsystem* Events, double Now)
{
	const FVector Loc = Hero->GetActorLocation();
	const uint8 Team = Hero->GetTeam();
	const float Hp = Hero->GetHealthPct();
	const FVector Fountain = Hero->GetFountainLocation();
	UKWItemComponent* Items = Hero->GetItems();

	// Keep channeling an active score unless critically low & actively under enemy fire
	if (Hero->IsScoring())
	{
		if (Hp < 0.18f && Hero->GetSecondsSinceHeroDamage() < 0.8f)
		{
			Hero->CancelScoreChannel(false);
		}
		else
		{
			Goal = EKWBotGoal::Score;
			return;
		}
	}

	// 0. Shopping (in base range) + Healing Potion + active Recall
	TryShop(Now);
	if (Items && Hp < 0.45f && !Hero->IsInFountain())
	{
		const int32 Potion = Items->FindActiveSlot(TEXT("heal_potion"));
		if (Potion != INDEX_NONE)
		{
			Items->UseItemSlot(Potion);
		}
	}
	if (Hero->IsRecalling())
	{
		Goal = EKWBotGoal::Recall;
		return;
	}

	// 1. Retreat when low HP -> heal at Base Fountain (or nearby safe friendly Goal Zone) until 82%
	if (!bRetreating && Hp < Profile.RetreatHpPct)
	{
		bRetreating = true;
		ClaimedCamp = INDEX_NONE;
	}
	if (bRetreating && Hp >= 0.82f)
	{
		bRetreating = false;
	}
	AKWHeroCharacter* Threat = PickHeroTarget(KW_M(13.f));
	if (bRetreating)
	{
		Goal = EKWBotGoal::Retreat;
		if (Threat && Hero->DistanceTo2D(Threat) < KW_M(9.5f))
		{
			TryEscape(Threat->GetActorLocation());
		}
		if (!Threat && FVector::Dist2D(Loc, Fountain) > KW_M(28.f) && Hero->IsSlotReady(EKWSkillSlot::Recall))
		{
			IssueStop();
			Hero->CastSlot(EKWSkillSlot::Recall, Loc);
			return;
		}
		if (Hero->IsInFountain() && FVector::Dist2D(Loc, Fountain) < KW_M(4.5f))
		{
			if (Order != EKWOrder::None) IssueStop();
			return;
		}
		MoveGoal(Fountain, EKWBotGoal::Retreat);
		return;
	}

	// 2. If standing on own Base Jump Pad & healthy -> launch straight into the active teamfight lane or objective lane!
	if (Director && Hero->IsOnJumpPad() && !Hero->IsJumpingFromPad() && Hero->GetJumpPadCooldownRemaining() <= 0.f && Hp >= 0.72f)
	{
		TArray<FKWJumpPadTarget> Targets;
		if (Director->GetJumpPadTargetsForTeam(Team, Targets) && Targets.Num() >= 3)
		{
			int32 LaneIdx = (LaneY < -400.f) ? 0 : ((LaneY > 400.f) ? 2 : 1);
			AKWHeroCharacter* JumpAlly = nullptr;
			bool bJumpUrgent = false;
			if (AKWHeroCharacter* FightEnemy = FindAllyAssistTarget(KW_M(130.f), JumpAlly, bJumpUrgent))
			{
				const float FY = FightEnemy->GetActorLocation().Y;
				LaneIdx = (FY < -950.f) ? 0 : ((FY > 950.f) ? 2 : 1);
			}
			else if (Director->GetUniteCenterLegendary())  { LaneIdx = 1; }
			else if (Director->GetUniteTopObjective())     { LaneIdx = 0; }
			else if (Director->GetUniteBotObjective())     { LaneIdx = 2; }
			if (Hero->LaunchFromJumpPad(Targets[LaneIdx].Location))
			{
				Goal = EKWBotGoal::Teleport;
				return;
			}
		}
	}

	// 2.5. TEAMWORK & ALLY ASSIST in Tropical Unite:
	// Back up allies (especially human players) fighting enemies BEFORE farming orbs/camps so teams secure kills & energy drops together.
	// Only yield if we're already standing right at a weakened goal with a huge dunk (>= 25 energy).
	if (Hp >= FMath::Max(0.28f, Profile.RetreatHpPct + 0.06f))
	{
		bool bInstantBigDunk = false;
		if (Director && Hero->GetCarriedEnergy() >= 25)
		{
			bool bGoalWeak = false;
			if (AKWGoalZone* G = FindBestScorableEnemyGoal(Hero, Director, bGoalWeak))
			{
				if (bGoalWeak && FVector::Dist2D(Loc, G->GetActorLocation()) < KW_M(12.f))
				{
					bInstantBigDunk = true;
				}
			}
		}
		if (!bInstantBigDunk)
		{
			AKWHeroCharacter* AssistedAlly = nullptr;
			bool bUrgentRescue = false;
			if (AKWHeroCharacter* AssistTarget = FindAllyAssistTarget(KW_M(44.f), AssistedAlly, bUrgentRescue))
			{
				const bool bHelpingHuman = IsHumanControlledHero(AssistedAlly);
				const float Ours = TeamPowerConverging(Team, AssistTarget->GetActorLocation(), KW_M(16.f), KW_M(30.f), Hero);
				const float Theirs = TeamPowerNear(AssistTarget->GetTeam(), AssistTarget->GetActorLocation(), KW_M(12.f), AssistTarget);
				const bool bKillable = AssistTarget->GetHealthPct() < 0.34f && Hp > 0.34f;
				if (bKillable || (bUrgentRescue && Theirs <= Ours * 1.95f) || (bHelpingHuman && Ours >= Theirs * 0.52f) || Ours >= Theirs * 0.60f)
				{
					ExecuteHeroCombat(Hero, AssistTarget, AssistedAlly, true);
					return;
				}
			}
		}
	}

	// 3. Collect nearby Aeos Energy Orbs first when below carrying capacity
	if (Hero->GetCarriedEnergy() < Hero->GetMaxEnergyCapacity())
	{
		AKWEnergyOrb* BestOrb = nullptr;
		float BestOrbDistSq = FMath::Square(1150.f);
		for (TActorIterator<AKWEnergyOrb> It(GetWorld()); It; ++It)
		{
			AKWEnergyOrb* Orb = *It;
			if (!Orb || !IsValid(Orb) || Orb->IsConsumed() || IsInEnemyBase(Team, Orb->GetActorLocation()))
			{
				continue;
			}
			const float DSq = FVector::DistSquared2D(Loc, Orb->GetActorLocation());
			if (DSq < BestOrbDistSq)
			{
				BestOrbDistSq = DSq;
				BestOrb = Orb;
			}
		}
		if (BestOrb && (!Threat || Hero->DistanceTo2D(Threat) > KW_M(6.f)))
		{
			MoveGoal(BestOrb->GetActorLocation(), EKWBotGoal::EnergyOrb);
			return;
		}
	}

	// 4. Score Aeos Energy into nearest unlocked enemy Goal Zone (>= 14, or >= 8 in Final 2 Min / Weakened Goal)
	if (Director && Hero->GetCarriedEnergy() > 0)
	{
		bool bGoalWeakened = false;
		if (AKWGoalZone* BestGoal = FindBestScorableEnemyGoal(Hero, Director, bGoalWeakened))
		{
			const bool bInsideGoal = BestGoal->IsPointInside(Loc);
			const int32 Threshold = bInsideGoal ? 5 : ((GS->IsFinalTwoMinutes() || bGoalWeakened) ? 8 : 14);
			if (Hero->GetCarriedEnergy() >= Threshold)
			{
				if (bInsideGoal)
				{
					// Dunk immediately unless an enemy hero is right on top of us & not weakened
					if (Threat && !bGoalWeakened && Hero->DistanceTo2D(Threat) < KW_M(5.2f))
					{
						Goal = EKWBotGoal::FightHero;
						TryUseSkills(Threat, true);
						IssueAttack(Threat);
						return;
					}
					IssueStop();
					if (Hero->StartScoreChannel())
					{
						Goal = EKWBotGoal::Score;
						ClaimedCamp = INDEX_NONE;
						return;
					}
				}
				else
				{
					// Skirmish briefly if an enemy directly blocks our scoring path, else sprint to the goal
					if (Threat && Hero->DistanceTo2D(Threat) < KW_M(6.f) && !bGoalWeakened)
					{
						const float Ours = TeamPowerNear(Team, Threat->GetActorLocation(), KW_M(12.f), Hero);
						const float Theirs = TeamPowerNear(Threat->GetTeam(), Threat->GetActorLocation(), KW_M(10.f), nullptr);
						if (Ours >= Theirs * 0.75f)
						{
							Goal = EKWBotGoal::FightHero;
							TryUseSkills(Threat, true);
							IssueAttack(Threat);
							return;
						}
					}
					MoveGoal(BestGoal->GetActorLocation(), EKWBotGoal::Score);
					return;
				}
			}
		}
	}

	// 5. Contest active Major Objectives (Center Legendary Blue Screen Titan -> Top Firewall Colossus / Bot Overclock Dragon)
	if (Director)
	{
		AKWNeutralUnit* ObjTarget = nullptr;
		if (AKWNeutralUnit* CenterBoss = Director->GetUniteCenterLegendary())
		{
			if (Hp >= 0.38f)
			{
				ObjTarget = CenterBoss;
			}
		}
		if (!ObjTarget && Hp >= 0.45f)
		{
			AKWNeutralUnit* TopObj = Director->GetUniteTopObjective();
			AKWNeutralUnit* BotObj = Director->GetUniteBotObjective();
			const float DTop = TopObj ? FVector::Dist2D(Loc, TopObj->GetActorLocation()) : BIG_NUMBER;
			const float DBot = BotObj ? FVector::Dist2D(Loc, BotObj->GetActorLocation()) : BIG_NUMBER;
			const bool bPreferTop = TopObj && (DTop < KW_M(38.f) || LaneY < -400.f);
			const bool bPreferBot = BotObj && (DBot < KW_M(38.f) || LaneY > 400.f);
			if (bPreferTop && (!bPreferBot || DTop <= DBot))      { ObjTarget = TopObj; }
			else if (bPreferBot)                                   { ObjTarget = BotObj; }
		}
		if (ObjTarget)
		{
			ClaimedCamp = INDEX_NONE;
			TrySupportSkills(nullptr);
			if (Hero->DistanceTo2D(ObjTarget) < KW_M(14.f))
			{
				TryUseSkills(ObjTarget, true);
			}
			IssueAttackOrApproach(ObjTarget, EKWBotGoal::Boss);
			return;
		}
	}

	// 6. Skirmish nearby Enemy Hero (shared team focus-fire) when local fight is winnable
	AKWHeroCharacter* HeroTarget = PickHeroTarget(KW_M(26.f) * Profile.Aggression);
	if (HeroTarget)
	{
		const float D0 = Hero->DistanceTo2D(HeroTarget);
		const float Ours = TeamPowerConverging(Team, HeroTarget->GetActorLocation(), KW_M(16.f), KW_M(28.f), Hero);
		const float Theirs = TeamPowerNear(HeroTarget->GetTeam(), HeroTarget->GetActorLocation(), KW_M(12.f), HeroTarget);
		const bool bKillable = HeroTarget->GetHealthPct() < 0.30f && Hp > 0.36f && D0 < KW_M(14.f);
		if (bKillable || Ours >= Theirs * 0.62f)
		{
			ExecuteHeroCombat(Hero, HeroTarget, nullptr, true);
			return;
		}
		else if (D0 < KW_M(7.f))
		{
			MoveGoal(FallbackPoint(HeroTarget->GetActorLocation()), EKWBotGoal::Retreat);
			return;
		}
	}
	TrySupportSkills(nullptr);

	// 6.5. If healthy inside own base dome & Jump Pad ready -> step onto Base Jump Pad BEFORE searching for wild camps!
	if (Director && Hero->GetJumpPadCooldownRemaining() <= 0.f && Hp >= 0.78f && FVector::Dist2D(Loc, Fountain) < KW_M(12.f))
	{
		const FVector PadLoc = Director->GetJumpPadLocationForTeam(Team);
		if (!PadLoc.IsZero() && FVector::Dist2D(Loc, PadLoc) > 150.f)
		{
			ClaimedCamp = INDEX_NONE;
			MoveGoal(PadLoc, EKWBotGoal::Teleport);
			return;
		}
	}

	// 7. Farm nearby Blu Wild Monster Camps for Aeos Energy, XP & Gold (walks into Fog of War vision before attacking, max 2 allies per camp).
	if (Director && Hp >= 0.35f)
	{
		int32 Camp = ClaimedCamp;
		if (Camp != INDEX_NONE && (!Director->GetCamps().IsValidIndex(Camp) || Director->GetAliveCount(Director->GetCamps()[Camp]) == 0))
		{
			Camp = INDEX_NONE;
		}
		if (Camp == INDEX_NONE)
		{
			const int32 Candidate = Director->FindCamp(Loc, KW_M(26.f), 5);
			if (Candidate != INDEX_NONE && CountAlliesOnCamp(Candidate) < 2)
			{
				Camp = Candidate;
			}
		}
		ClaimedCamp = Camp;
		if (Camp != INDEX_NONE)
		{
			if (AKWNeutralUnit* Creep = Director->GetCampTarget(Camp, Loc))
			{
				if (Hero->DistanceTo2D(Creep) < KW_M(8.5f))
				{
					TryUseSkills(Creep, false);
				}
				IssueAttackOrApproach(Creep, EKWBotGoal::Camp);
				return;
			}
		}
	}

	// 9. Patrol along assigned lane — or escort an active human teammate pushing nearby so you win fights & dunk together!
	const float Sign = KWTeam::MarchSign(Team);
	const float PatrolY = (LaneY < -400.f) ? -2700.f : ((LaneY > 400.f) ? 2700.f : 0.f);
	FVector PatrolDest(Sign * 450.f, PatrolY, Loc.Z);
	if (AKWHeroCharacter* RallyAlly = FindActiveRallyAlly(KW_M(42.f)); RallyAlly && IsHumanControlledHero(RallyAlly))
	{
		const FVector EscortPt = RallyAlly->GetActorLocation() + FVector(-Sign * 220.f, FMath::Clamp(LaneY * 0.25f, -500.f, 500.f), 0.f);
		if (!IsInEnemyBase(Team, EscortPt))
		{
			PatrolDest = EscortPt;
		}
	}
	if (FVector::Dist2D(Loc, PatrolDest) > KW_M(3.5f))
	{
		MoveGoal(PatrolDest, EKWBotGoal::Advance);
	}
	else
	{
		Goal = EKWBotGoal::Idle;
	}
}

// =====================================================================================================================
// Stuck recovery & shared team plan (bots keep moving and act as a squad instead of parking at a front point)
// =====================================================================================================================

namespace
{
	enum class EKWTeamPlanMode : uint8 { Sweep, Hunt, Regroup };

	struct FKWTeamPlan
	{
		TWeakObjectPtr<UWorld> World;
		double NextUpdate = 0.0;
		double WaypointSince = 0.0;
		EKWTeamPlanMode Mode = EKWTeamPlanMode::Sweep;
		FVector Rally = FVector::ZeroVector;
		FVector Centroid = FVector::ZeroVector;
		int32 ActiveCount = 0;
		TWeakObjectPtr<AKWHeroCharacter> Focus;
		FVector LastSeenEnemy = FVector::ZeroVector;
		double LastSeenTime = -100.0;
		FVector Waypoint = FVector(BIG_NUMBER);
		FVector PrevWaypoint = FVector(BIG_NUMBER);
	};

	FKWTeamPlan GTeamPlans[2];

	FKWTeamPlan& TeamPlanFor(UWorld* World, uint8 Team)
	{
		FKWTeamPlan& P = GTeamPlans[Team & 1];
		if (P.World.Get() != World)
		{
			P = FKWTeamPlan();
			P.World = World;
		}
		return P;
	}
}

bool AKWHeroAIController::IsUnreachable(const AActor* A) const
{
	if (!A)
	{
		return false;
	}
	const double* Until = UnreachableUntil.Find(TWeakObjectPtr<AActor>(const_cast<AActor*>(A)));
	return Until && GetWorld() && GetWorld()->GetTimeSeconds() < *Until;
}

AKWUnitBase* AKWHeroAIController::FindNearestReachableEnemy(uint8 Team, const FVector& Center, float Radius, EKWUnitKind Kind) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return nullptr;
	}
	AKWUnitBase* Best = nullptr;
	float BestD = Radius;
	for (AKWUnitBase* U : Events->GetUnits())
	{
		if (!U || U->GetTeam() == Team || U->GetKind() != Kind || !U->IsTargetable() || IsUnreachable(U) || IsInEnemyBase(Team, U->GetActorLocation()))
		{
			continue;
		}
		const float D = FVector::Dist2D(U->GetActorLocation(), Center);
		if (D < BestD)
		{
			BestD = D;
			Best = U;
		}
	}
	return Best;
}

void AKWHeroAIController::CheckStuck(AKWHeroCharacter* Hero, double Now)
{
	const FVector Loc = Hero->GetActorLocation();
	bool bWantsToMove = false;
	AKWUnitBase* T = OrderTarget.Get();
	if (Order == EKWOrder::Move)
	{
		bWantsToMove = FVector::Dist2D(Loc, OrderLocation) > 150.f;
	}
	else if (Order == EKWOrder::Attack && T)
	{
		bWantsToMove = Hero->EdgeDistanceTo(T) > Hero->GetAttackRangeCm() + 20.f;
	}
	else if (Order == EKWOrder::AttackMove)
	{
		bWantsToMove = FVector::Dist2D(Loc, OrderLocation) > 150.f;
	}
	if (!bWantsToMove || Hero->IsBusy() || Hero->IsRecalling() || Hero->IsInForcedMove() || FVector::Dist2D(Loc, StuckCheckLoc) > 60.f)
	{
		StuckCheckLoc = Loc;
		StuckCheckTime = Now;
		bRepathTried = false;
		return;
	}
	if (Now - StuckCheckTime < 1.6)
	{
		// Blocked for ~0.8 s (a unit or a wall corner in the way): drop the current path and any straight-line steering and
		// request a fresh navmesh path once before the heavier recovery below.
		if (!bRepathTried && Now - StuckCheckTime >= 0.7)
		{
			bRepathTried = true;
			StopMovement();
			Hero->ClearDirectMove();
			LastMoveDest = FVector(BIG_NUMBER);
			UE_LOG(LogKachiWars, Log, TEXT("KWBot: %s blocked — re-pathing"), *Hero->GetDisplayName().ToString());
		}
		return;
	}
	StuckCheckLoc = Loc;
	StuckCheckTime = Now;
	bRepathTried = false;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys || NavSys->IsNavigationBuildInProgress())
	{
		return;
	}
	FNavLocation Here;
	if (!NavSys->ProjectPointToNavigation(Loc, Here, FVector(90.f, 90.f, 500.f)))
	{
		// Wedged off the navmesh (a straight-line move pushed it into geometry): step back onto the nearest walkable point.
		FNavLocation Out;
		if (NavSys->ProjectPointToNavigation(Loc, Out, FVector(1600.f, 1600.f, 800.f)))
		{
			const float HalfH = Hero->GetSimpleCollisionHalfHeight();
			Hero->TeleportTo(Out.Location + FVector(0.f, 0.f, HalfH + 2.f), Hero->GetActorRotation(), false, true);
			Hero->ClearDirectMove();
			StopMovement();
			LastMoveDest = FVector(BIG_NUMBER);
			UE_LOG(LogKachiWars, Log, TEXT("KWBot: %s unstuck (off navmesh) -> (%.0f,%.0f)"), *Hero->GetDisplayName().ToString(), Out.Location.X, Out.Location.Y);
		}
		return;
	}
	// On the navmesh but no progress: the goal is unreachable from here (partial path) — drop it for a while.
	if (T)
	{
		UnreachableUntil.Add(TWeakObjectPtr<AActor>(T), Now + 8.0);
	}
	if (ClaimedCamp != INDEX_NONE)
	{
		UnreachableCampUntil.Add(ClaimedCamp, Now + 10.0);
		ClaimedCamp = INDEX_NONE;
	}
	UE_LOG(LogKachiWars, Log, TEXT("KWBot: %s no progress toward %s — dropping it"), *Hero->GetDisplayName().ToString(), T ? *T->GetName() : TEXT("move goal"));
	IssueStop();
	FKWTeamPlan& P = TeamPlanFor(GetWorld(), Hero->GetTeam());
	if (Order == EKWOrder::None && FVector::Dist2D(P.Waypoint, LastNavDest) < KW_M(6.f))
	{
		P.NextUpdate = 0.0; // pick another sweep waypoint
		P.PrevWaypoint = P.Waypoint;
		P.Waypoint = FVector(BIG_NUMBER);
	}
}

FVector AKWHeroAIController::FormationOffset(const AKWHeroCharacter* Hero) const
{
	const uint32 Seed = GetTypeHash(Hero->GetFName());
	const float Angle = (float)(Seed % 5) * (2.f * PI / 5.f) + (Hero->GetTeam() == KWTeam::Red ? 0.f : PI / 5.f);
	return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * KW_M(3.4f);
}

void AKWHeroAIController::UpdateTeamPlan(AKWHeroCharacter* Hero, UKWEventsSubsystem* Events, AKWArenaDirector* Director, double Now)
{
	const uint8 Team = Hero->GetTeam();
	const uint8 Foe = (uint8)(1 - Team);
	FKWTeamPlan& P = TeamPlanFor(GetWorld(), Team);
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	const FVector Fountain = Hero->GetFountainLocation();
	const float Sign = KWTeam::MarchSign(Team);

	// Squad: live allies out of the fountain and not running home.
	FVector Sum = FVector::ZeroVector;
	int32 N = 0;
	float OursTotal = 0.f;
	for (AKWHeroCharacter* H : Events->GetHeroes())
	{
		if (!H || H->GetTeam() != Team || H->IsDead() || !H->IsTargetable())
		{
			continue;
		}
		const AKWHeroAIController* AC = H->GetHeroController();
		if (FVector::Dist2D(H->GetActorLocation(), Fountain) < KW_M(14.f) || (AC && AC->IsBrainEnabled() && AC->bRetreating) || H->IsRecalling())
		{
			continue;
		}
		Sum += H->GetActorLocation();
		OursTotal += HeroPower(H);
		++N;
	}
	P.ActiveCount = N;
	P.Centroid = N > 0 ? Sum / (float)N : Fountain + FVector(Sign * KW_M(20.f), 0.f, 0.f);

	// Visible enemies: remember where we last saw one, pick a focus the squad can beat.
	float TheirsVisible = 0.f;
	AKWHeroCharacter* BestFocus = nullptr;
	float BestScore = -BIG_NUMBER;
	bool bOutpoweredNearSquad = false;
	for (AKWHeroCharacter* E : Events->GetHeroes())
	{
		if (!E || E->GetTeam() != Foe || E->IsDead() || !E->IsTargetable() || (Fow && !Fow->IsUnitVisibleToTeam(E, Team)))
		{
			continue;
		}
		const FVector EL = E->GetActorLocation();
		TheirsVisible += HeroPower(E);
		if (IsInEnemyBase(Team, EL))
		{
			continue;
		}
		if (FVector::Dist2D(EL, P.Centroid) < FVector::Dist2D(P.LastSeenEnemy, P.Centroid) || Now - P.LastSeenTime > 3.0)
		{
			P.LastSeenEnemy = EL;
			P.LastSeenTime = Now;
		}
		const float Ours = TeamPowerConverging(Team, EL, KW_M(16.f), KW_M(40.f), nullptr);
		const float Theirs = TeamPowerNear(Foe, EL, KW_M(14.f), E);
		const float DCentroid = FVector::Dist2D(EL, P.Centroid);
		if (Theirs > Ours * 1.3f && DCentroid < KW_M(22.f))
		{
			bOutpoweredNearSquad = true;
		}
		if (Ours < Theirs * 0.85f && E->GetHealthPct() > 0.30f)
		{
			continue;
		}
		if (IsUnderUntankedEnemyTower(Team, EL) && E->GetHealthPct() > 0.25f)
		{
			continue;
		}
		const float Score = (Ours / FMath::Max(Theirs, 1.f)) * 10.f + (1.f - E->GetHealthPct()) * 18.f - DCentroid / 100.f * 0.45f
			+ (P.Focus.Get() == E ? 6.f : 0.f); // sticky focus: the squad does not flip targets every refresh
		if (Score > BestScore)
		{
			BestScore = Score;
			BestFocus = E;
		}
	}

	if (BestFocus && N > 0)
	{
		P.Mode = EKWTeamPlanMode::Hunt;
		P.Focus = BestFocus;
		P.Rally = BestFocus->GetActorLocation();
	}
	else if (bOutpoweredNearSquad)
	{
		P.Mode = EKWTeamPlanMode::Regroup;
		P.Focus = nullptr;
		P.Rally = P.Centroid + (Fountain - P.Centroid).GetSafeNormal2D() * KW_M(10.f);
	}
	else
	{
		P.Mode = EKWTeamPlanMode::Sweep;
		P.Focus = nullptr;
		const bool bReached = P.Waypoint.X < BIG_NUMBER * 0.5f && FVector::Dist2D(P.Centroid, P.Waypoint) < KW_M(7.f);
		const bool bStale = Now - P.WaypointSince > 24.0;
		if (P.Waypoint.X >= BIG_NUMBER * 0.5f || bReached || bStale)
		{
			// Candidate sweep points, scored by value minus travel from the squad.
			struct FCand { FVector Loc; float Value; };
			TArray<FCand> Cands;
			if (Director)
			{
				const TArray<FKWCampState>& Camps = Director->GetCamps();
				for (int32 i = 0; i < Camps.Num(); ++i)
				{
					const double* Until = UnreachableCampUntil.Find(i);
					if (Director->GetAliveCount(Camps[i]) > 0 && Camps[i].Tier <= 2 && !IsInEnemyBase(Team, Camps[i].Center) && !(Until && Now < *Until))
					{
						Cands.Add({ Camps[i].Center, 30.f + Camps[i].Tier * 4.f + (Camps[i].Center.X * Sign > 0.f ? 6.f : 0.f) });
					}
				}
				for (AKWPowerRune* R : Director->GetActiveRunes())
				{
					Cands.Add({ R->GetActorLocation(), 42.f });
				}
			}
			if (Now - P.LastSeenTime < 20.0 && OursTotal >= TheirsVisible * 0.9f)
			{
				Cands.Add({ P.LastSeenEnemy, 46.f });
			}
			if (bThreeLaneMode && ThreeLanePath.Num() >= 2)
			{
				Cands.Add({ ThreeLanePath[FMath::Clamp(ThreeLaneWpIdx, 0, ThreeLanePath.Num() - 2)], 20.f });
			}
			else if (bSkybridgeMode)
			{
				Cands.Add({ FVector(Sign * KW_M(12.f), 0.f, P.Centroid.Z), 20.f });
			}
			else
			{
				Cands.Add({ FVector(0.f, 0.f, P.Centroid.Z), 18.f });
				Cands.Add({ FVector(Sign * KW_M(8.f), -KW_M(30.f), P.Centroid.Z), 14.f });
				Cands.Add({ FVector(Sign * KW_M(8.f), KW_M(30.f), P.Centroid.Z), 14.f });
			}
			float Best = -BIG_NUMBER;
			FVector Pick = P.Centroid;
			for (const FCand& C : Cands)
			{
				if (FVector::Dist2D(C.Loc, P.Waypoint) < KW_M(5.f) || FVector::Dist2D(C.Loc, P.PrevWaypoint) < KW_M(5.f))
				{
					continue; // keep moving: never re-pick the spot we just swept
				}
				const float Score = C.Value - FVector::Dist2D(C.Loc, P.Centroid) / 100.f * 0.6f + FMath::FRandRange(0.f, 8.f);
				if (Score > Best)
				{
					Best = Score;
					Pick = C.Loc;
				}
			}
			P.PrevWaypoint = P.Waypoint;
			P.Waypoint = Pick;
			P.WaypointSince = Now;
		}
		P.Rally = P.Waypoint;
	}
	P.NextUpdate = Now + 1.5;
}

bool AKWHeroAIController::ExecuteTeamPlan(AKWHeroCharacter* Hero, UKWEventsSubsystem* Events, AKWArenaDirector* Director, double Now, bool bHuntOnly)
{
	FKWTeamPlan& P = TeamPlanFor(GetWorld(), Hero->GetTeam());
	if (Now >= P.NextUpdate)
	{
		UpdateTeamPlan(Hero, Events, Director, Now);
	}
	const FVector Loc = Hero->GetActorLocation();
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	if (P.Mode == EKWTeamPlanMode::Hunt)
	{
		AKWHeroCharacter* Focus = P.Focus.Get();
		if (Focus && Focus->IsTargetable() && !Focus->IsDead() && Hero->GetHealthPct() >= 0.35f
			&& !(Fow && !Fow->IsUnitVisibleToTeam(Focus, Hero->GetTeam())))
		{
			const float DFocus = Hero->DistanceTo2D(Focus);
			const float DSquad = FVector::Dist2D(Loc, P.Centroid);
			// Regroup before engaging: a straggler far behind the squad joins it first unless the focus is already close.
			if (DFocus > KW_M(30.f) && DSquad > KW_M(16.f) && P.ActiveCount > 1)
			{
				MoveGoal(P.Centroid + FormationOffset(Hero), EKWBotGoal::Advance);
				return true;
			}
			ExecuteHeroCombat(Hero, Focus, nullptr, true);
			return true;
		}
	}
	if (bHuntOnly)
	{
		return false;
	}
	FVector Dest = P.Rally;
	if (P.Mode == EKWTeamPlanMode::Sweep && P.ActiveCount > 1 && FVector::Dist2D(Loc, P.Centroid) > KW_M(22.f)
		&& FVector::Dist2D(Loc, P.Rally) > FVector::Dist2D(P.Centroid, P.Rally))
	{
		Dest = P.Centroid; // stragglers catch up with the squad on the way
	}
	Dest += FormationOffset(Hero);
	if (FVector::Dist2D(Loc, Dest) < KW_M(2.5f))
	{
		// Arrived at our slot: drift around the point (keeps vision moving and never stands frozen).
		const float A = (float)FMath::Fmod(Now * 0.6, 2.0 * PI);
		Dest = P.Rally + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * KW_M(5.f);
		P.NextUpdate = FMath::Min(P.NextUpdate, Now + 0.3); // squad reached the point: pick the next one soon
	}
	if (IsInEnemyBase(Hero->GetTeam(), Dest))
	{
		Dest = P.Centroid;
	}
	MoveGoal(Dest, P.Mode == EKWTeamPlanMode::Regroup ? EKWBotGoal::Retreat : EKWBotGoal::Advance);
	return true;
}
