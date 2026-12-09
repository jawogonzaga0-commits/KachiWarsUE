#include "KWHeroAIController.h"
#include "KachiWars.h"
#include "KWArenaDirector.h"
#include "KWEnergyOrb.h"
#include "KWEventsSubsystem.h"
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
#include "NavigationSystem.h"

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
	TM.SetTimer(OrderTimer, this, &AKWHeroAIController::UpdateOrder, 0.1f, true, FMath::FRandRange(0.f, 0.1f));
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
	if (bEnabled)
	{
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
	// Forget the previous projected goal so a hero standing on it does not finish the new order at once.
	LastNavDest = FVector(BIG_NUMBER);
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
	if (AKWHeroCharacter* Hero = GetHero())
	{
		Hero->CancelScoreChannel(false);
	}
	const bool bSame = Order == EKWOrder::Attack && OrderTarget.Get() == Target;
	Order = EKWOrder::Attack;
	OrderTarget = Target;
	if (!bSame)
	{
		UpdateOrder();
	}
}

void AKWHeroAIController::IssueStop()
{
	Order = EKWOrder::None;
	OrderTarget = nullptr;
	StopMovement();
	LastMoveDest = FVector(BIG_NUMBER);
	LastNavDest = FVector(BIG_NUMBER);
	if (AKWHeroCharacter* Hero = GetHero())
	{
		Hero->ClearDirectMove();
	}
}

void AKWHeroAIController::ClearMoveOrder()
{
	if (Order != EKWOrder::Move)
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
	// Old web game: casting clears both the move and the attack order, the player's hero stands still afterwards.
	if (!bBrainEnabled)
	{
		IssueStop();
	}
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
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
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
			MoveTowards(OrderLocation, 22.f, false);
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
		// Old game measured attack range centre-to-centre (Kachi 3.4 m); edge-to-edge made melee heroes punch the air ~0.9 m
		// short. Keep a small edge floor so big targets (boss, structures) stay hittable.
		const float RadiiCm = Hero->GetUnitRadius() + T->GetUnitRadius() + 30.f;
		const float CentreRange = FMath::Max(Range, RadiiCm);
		if (FVector::Dist2D(Hero->GetActorLocation(), T->GetActorLocation()) <= CentreRange)
		{
			if (GetMoveStatus() != EPathFollowingStatus::Idle || Hero->HasDirectMoveTarget())
			{
				StopMovement();
				Hero->ClearDirectMove();
				LastMoveDest = FVector(BIG_NUMBER);
			}
			Hero->FaceLocation(T->GetActorLocation());
			Hero->TryBasicAttack(T);
		}
		else
		{
			// No overlap stop: with it UE stops at 0.85 x range + ~53 cm, which is outside CentreRange for ranges < ~3.5 m
			// (Kachi / Viper) and the order would idle short of the target forever.
			MoveTowards(T->GetActorLocation(), FMath::Max(40.f, CentreRange * 0.85f), false);
		}
		break;
	}
	default:
		// Idle player hero: auto-attack anything hostile in range (respects Options -> Game -> Auto attack). Never while channelling recall or scoring.
		if (!bBrainEnabled && Hero->bAutoAttackEnabled && !Hero->IsRecalling() && !Hero->IsScoring() && Hero->IsBasicAttackReady())
		{
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
				Scratch.Reset();
				// Old game: range + 0.35 m centre distance.
				Events->QueryEnemies(Hero->GetTeam(), Hero->GetActorLocation(), FMath::Max(Hero->GetAttackRangeCm() + 35.f, Hero->GetUnitRadius() + 90.f), Scratch, false);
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
// Zone = the base deck and its approach (|x| > 27 m, |y| < 15 m); the T1 camps at (+-24, +-18) stay outside it.
static constexpr float KWEnemyBaseDepthCm = 2700.f; // entry ramp is at x = +-30.6 m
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
	return Location.X * KWTeam::MarchSign(MyTeam) > KWEnemyBaseDepthCm && FMath::Abs(Location.Y) < KW_M(15.f);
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
		if (bBrainEnabled && IsInEnemyBase(Hero->GetTeam(), H->GetActorLocation()))
		{
			continue;
		}
		const float D = Hero->DistanceTo2D(H);
		if (D > RadiusCm)
		{
			continue;
		}
		// spec §4: (1 - targetHP%) x 35 + (22 - dist m) x 1.4 — focuses low targets.
		const float Score = (1.f - H->GetHealthPct()) * 35.f + (22.f - D / 100.f) * 1.4f;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = H;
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

bool AKWHeroAIController::TryUseSkills(AKWUnitBase* Target, bool bHeroTarget)
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero || !Target || Hero->IsBusy() || FMath::FRand() > Profile.SkillCastChance)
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
		const bool bSelf = Def.Range <= 0.f;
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

bool AKWHeroAIController::TrySupportSkills()
{
	AKWHeroCharacter* Hero = GetHero();
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Hero || !Events || Hero->IsBusy())
	{
		return false;
	}
	const bool bSupport = UKWHeroData::IsSupportClass(Hero->GetClassDef().Id);
	const bool bThreat = PickHeroTarget(KW_M(9.f)) != nullptr;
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
		if (Def.Range > 0.f && !bSupport)
		{
			continue; // damage + heal ground skills are cast at enemies by TryUseSkills
		}
		// Heal radius = max(radius, 6.5 m) around the caster (spec §3).
		const float HealR = FMath::Max(KW_M(Def.Radius), KW_M(6.5f));
		int32 Hurt = Hero->GetHealthPct() < 0.6f ? 1 : 0;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			if (U && U != Hero && U->IsHero() && U->GetTeam() == Hero->GetTeam() && U->IsTargetable() && U->GetHealthPct() < 0.65f && Hero->DistanceTo2D(U) <= HealR)
			{
				++Hurt;
			}
		}
		const bool bShieldOnly = Def.HealAmount <= 0.f;
		if (Hurt > 0 || (bShieldOnly && bThreat && Hero->GetHealthPct() < 0.85f))
		{
			const FVector At = Def.Range > 0.f ? Hero->GetActorLocation() + Hero->GetActorForwardVector() * 200.f : Hero->GetActorLocation();
			if (Hero->CastSlot(Slot, At, nullptr))
			{
				return true;
			}
		}
	}
	return false;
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

void AKWHeroAIController::Think()
{
	AKWHeroCharacter* Hero = GetHero();
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!bBrainEnabled || bFrozen || !Hero || !Events || Hero->IsDead() || Hero->IsStunned() || Hero->IsJumpingFromPad())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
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

	// 0. Shopping (in range) and potions.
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
	if (!NextItem.IsNone() && Items && !Threat && Now >= NextRecallCheck && FVector::Dist2D(Loc, Fountain) > KW_M(30.f) && Hero->IsSlotReady(EKWSkillSlot::Recall))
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
			: FVector(KWTeam::MarchSign(Team) * KW_M(22.f), FMath::Clamp(Loc.Y, -KW_M(8.f), KW_M(8.f)), Loc.Z);
		MoveGoal(OutPt, EKWBotGoal::Advance);
		return;
	}

	// Regroup after a lost fight: a bot standing in its own base waits at the fountain while two or more allies are about
	// to respawn (< 9 s), so the team walks out together instead of trickling one by one into a stronger group.
	if (FVector::Dist2D(Loc, Fountain) < KW_M(9.f) && !Threat)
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

	// Leaving the base (Classic 1-lane arena): if a stronger enemy group waits in front of it, hold at fountain.
	if (!bThreeLaneMode && !bSkybridgeMode)
	{
		const float S = KWTeam::MarchSign(Team);
		if (Loc.X * S < -KW_M(26.f) && !Threat && !bRetreating)
		{
			const FVector Exit(-S * KW_M(19.f), 0.f, Loc.Z);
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

	// 3. Engage an enemy hero in range (focus low HP) when the local fight is winnable. "Power" = (level + 4) x HP factor x
	//    item factor of every hero that will be in the fight (allies within 13 m of the target + me vs enemies within 11 m of
	//    it), so a lone or under-levelled bot does not feed into a group; it backs off toward its allies instead.
	AKWHeroCharacter* HeroTarget = PickHeroTarget(KW_M(19.f) * Profile.Aggression);
	if (HeroTarget)
	{
		const float D0 = Hero->DistanceTo2D(HeroTarget);
		const float Ours = TeamPowerNear(Team, HeroTarget->GetActorLocation(), KW_M(13.f), Hero);
		const float Theirs = TeamPowerNear(HeroTarget->GetTeam(), HeroTarget->GetActorLocation(), KW_M(11.f), nullptr);
		const bool bKillable = HeroTarget->GetHealthPct() < 0.25f && Hp > 0.4f && D0 < KW_M(10.f);
		// Kill Race tuning (autoplay runs): 0.8 / 1.3 made both sides too timid (2-9 kills in 5 min); the original
		// brain had no check at all and fed lone / under-levelled bots (2-79). Fight unless clearly outnumbered.
		bool bFavourable = bKillable || Ours >= Theirs * 0.62f;
		const bool bUnderFire = Hero->GetSecondsSinceHeroDamage() < 1.5f;
		// Already engaged (being hit, enemy in melee reach): turning around rarely escapes a faster chaser and deals no
		// damage — autoplay logs showed the side that backed off dealing ~0 hero damage while losing 0/41. Fight back
		// unless hopelessly outnumbered; the HP < 22 % retreat (with Flash Step / Blink) still applies.
		const bool bEngaged = bUnderFire && D0 < KW_M(7.f);
		if (!bFavourable && bEngaged && Theirs <= Ours * 2.2f)
		{
			bFavourable = true;
		}
		if (!bFavourable && (Theirs > Ours * 1.6f || Hp < 0.5f || bEngaged))
		{
			// Fall back toward the nearest ally group (or the fountain); flash / blink out if they are on top of us.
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
			HeroTarget = nullptr; // mildly unfavourable and not threatened: keep farming / objectives, do not start the fight
		}
	}
	if (HeroTarget)
	{
		Goal = EKWBotGoal::FightHero;
		ClaimedCamp = INDEX_NONE;
		const float D = Hero->DistanceTo2D(HeroTarget);
		if (Hp < 0.3f && D < KW_M(6.f) && HeroTarget->GetHealthPct() > Hp + 0.15f && TryEscape(HeroTarget->GetActorLocation()))
		{
			bRetreating = true;
			return;
		}
		if (D < KW_M(4.5f) && Hero->IsSlotReady(EKWSkillSlot::Guard) && FMath::FRand() < Profile.ParryChance * 0.5f)
		{
			Hero->CastSlot(EKWSkillSlot::Guard, HeroTarget->GetActorLocation());
		}
		if (Hero->GetLimitBreak() >= 100.f && D < KW_M(7.f))
		{
			Hero->CastSlot(EKWSkillSlot::LimitBurst, HeroTarget->GetActorLocation(), HeroTarget);
		}
		if (!TrySupportSkills())
		{
			TryUseSkills(HeroTarget, true);
		}
		IssueAttack(HeroTarget);
		return;
	}
	TrySupportSkills();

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
				Goal = EKWBotGoal::Boss;
				ClaimedCamp = INDEX_NONE;
				// Dodge the Whirlwind Cleave telegraph: step out of the circle while it charges.
				if (Boss->GetTelegraphProgress() > 0.f && BD < KW_M(Boss->SkillRadiusM + 0.8f))
				{
					const FVector Out = Boss->GetActorLocation() + (Loc - Boss->GetActorLocation()).GetSafeNormal2D() * KW_M(Boss->SkillRadiusM + 1.8f);
					IssueMove(Out);
					return;
				}
				TryUseSkills(Boss, false);
				IssueAttack(Boss);
				return;
			}
		}
	}

	// 5. Neutral camps (tier 1) within 26 m, max 2 bots per camp.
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
				Goal = EKWBotGoal::Camp;
				if (Director->GetAliveCount(Director->GetCamps()[Camp]) >= 2 && Hero->DistanceTo2D(Creep) < KW_M(8.f))
				{
					TryUseSkills(Creep, false);
				}
				IssueAttack(Creep);
				return;
			}
		}
	}

	// 6. Skirmish (spec §4 g): healthy bot with its group nearby hunts the nearest enemy hero within 26 m when the
	//    fight is favourable — this is what turns farming into Kill Race team fights.
	if (Hp >= 0.6f && !Hero->IsInFountain())
	{
		AKWHeroCharacter* Prey = PickHeroTarget(KW_M(26.f));
		// Do not hunt deep into the enemy half (their mid pad / base approach) unless the prey is nearly dead.
		if (!bThreeLaneMode && !bSkybridgeMode && Prey && Prey->GetActorLocation().X * KWTeam::MarchSign(Team) > KW_M(16.f) && Prey->GetHealthPct() > 0.35f)
		{
			Prey = nullptr;
		}
		if (Prey)
		{
			const float Ours = TeamPowerNear(Team, Loc, KW_M(14.f), Hero);
			const float Theirs = TeamPowerNear(Prey->GetTeam(), Prey->GetActorLocation(), KW_M(12.f), nullptr);
			if (Ours >= Theirs * 0.9f)
			{
				Goal = EKWBotGoal::FightHero;
				ClaimedCamp = INDEX_NONE;
				IssueAttack(Prey);
				return;
			}
		}
	}

	// 7. Farm minions.
	AKWUnitBase* Minion = Events->FindNearestEnemy(Team, Loc, KW_M(18.f), EKWUnitKind::Minion);
	if (Minion && IsInEnemyBase(Team, Minion->GetActorLocation()))
	{
		Minion = nullptr;
	}
	if (Minion)
	{
		Goal = EKWBotGoal::Minions;
		Scratch.Reset();
		Events->QueryEnemies(Team, Minion->GetActorLocation(), KW_M(5.f), Scratch);
		if (Scratch.Num() >= 3)
		{
			TryUseSkills(Minion, false);
		}
		IssueAttack(Minion);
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
				if (bAlliedCreepNear || Hp > (bIsCore ? 0.55f : 0.70f))
				{
					Goal = EKWBotGoal::Advance;
					IssueAttack(Struct);
					return;
				}
			}
		}
	}

	// 8. Leave the base through the teleport pad (Classic arena base pad -> mid outpost).
	const float Sign = KWTeam::MarchSign(Team);
	FVector Pad;
	if (!bThreeLaneMode && !bSkybridgeMode && Director && Hero->GetTeleportCooldownRemaining() <= 0.f && Director->GetPad(Team, true, Pad) && Loc.X * Sign < -KW_M(30.f))
	{
		MoveGoal(Pad, EKWBotGoal::Teleport);
		return;
	}

	// 9. Advance along assigned lane (3-lane waypoints on Cyber Rift; single-lane siege on Skybridge ARAM; centre patrol on Classic Coliseum).
	if (bThreeLaneMode && ThreeLanePath.Num() >= 2)
	{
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
		int32 AlliesAlive = 0, AlliesNear = 0;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H != Hero && H->GetTeam() == Team && !H->IsDead())
			{
				++AlliesAlive;
				AlliesNear += FVector::DistSquared2D(H->GetActorLocation(), Loc) < FMath::Square(KW_M(14.f)) ? 1 : 0;
			}
		}
		const bool bAlone = AlliesAlive > 0 && AlliesNear == 0;
		const float SafeLaneY = FMath::Clamp(LaneY, -KW_M(13.5f), KW_M(13.5f));
		// Push smoothly down the skybridge toward the nearest alive enemy Tower or Nexus, staging cleanly outside tower range if alone.
		float TargetX = Sign * (bAlone ? -KW_M(10.f) : KW_M(4.f));
		if (!bAlone)
		{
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
				TargetX = FMath::Clamp(NextStruct->GetActorLocation().X - Sign * StandOff, -KW_M(54.f), KW_M(54.f));
			}
		}
		const FVector Front(TargetX, SafeLaneY, Loc.Z);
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
	//    allies are alive rallies on its own side first (autoplay: the first lone hero at the centre died to a group of
	//    four and started a 0/41 snowball).
	int32 AlliesAlive = 0, AlliesNear = 0;
	for (AKWUnitBase* U : Events->GetUnits())
	{
		const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
		if (H && H != Hero && H->GetTeam() == Team && !H->IsDead())
		{
			++AlliesAlive;
			AlliesNear += FVector::DistSquared2D(H->GetActorLocation(), Loc) < FMath::Square(KW_M(12.f)) ? 1 : 0;
		}
	}
	const bool bAlone = AlliesAlive > 0 && AlliesNear == 0;
	const FVector Front(Sign * (bAlone ? -KW_M(12.f) : KW_M(2.f)), LaneY, Loc.Z);
	if (FVector::Dist2D(Loc, Front) > KW_M(3.f))
	{
		MoveGoal(Front, EKWBotGoal::Advance);
	}
	else
	{
		Goal = EKWBotGoal::Idle;
	}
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

	// 2. If standing on own Base Jump Pad & healthy -> launch straight into the active lane!
	if (Director && Hero->IsOnJumpPad() && !Hero->IsJumpingFromPad() && Hero->GetJumpPadCooldownRemaining() <= 0.f && Hp >= 0.72f)
	{
		TArray<FKWJumpPadTarget> Targets;
		if (Director->GetJumpPadTargetsForTeam(Team, Targets) && Targets.Num() >= 3)
		{
			int32 LaneIdx = (LaneY < -400.f) ? 0 : ((LaneY > 400.f) ? 2 : 1);
			if (Director->GetUniteCenterLegendary())       { LaneIdx = 1; }
			else if (Director->GetUniteTopObjective())     { LaneIdx = 0; }
			else if (Director->GetUniteBotObjective())     { LaneIdx = 2; }
			if (Hero->LaunchFromJumpPad(Targets[LaneIdx].Location))
			{
				Goal = EKWBotGoal::Teleport;
				return;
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
			Goal = EKWBotGoal::Boss;
			ClaimedCamp = INDEX_NONE;
			TrySupportSkills();
			TryUseSkills(ObjTarget, true);
			IssueAttack(ObjTarget);
			return;
		}
	}

	// 6. Skirmish nearby Enemy Hero when local fight is winnable
	AKWHeroCharacter* HeroTarget = PickHeroTarget(KW_M(17.f) * Profile.Aggression);
	if (HeroTarget)
	{
		const float D0 = Hero->DistanceTo2D(HeroTarget);
		const float Ours = TeamPowerNear(Team, HeroTarget->GetActorLocation(), KW_M(13.f), Hero);
		const float Theirs = TeamPowerNear(HeroTarget->GetTeam(), HeroTarget->GetActorLocation(), KW_M(11.f), nullptr);
		const bool bKillable = HeroTarget->GetHealthPct() < 0.25f && Hp > 0.38f && D0 < KW_M(10.f);
		if (bKillable || Ours >= Theirs * 0.68f)
		{
			Goal = EKWBotGoal::FightHero;
			ClaimedCamp = INDEX_NONE;
			if (D0 < KW_M(4.5f) && Hero->IsSlotReady(EKWSkillSlot::Guard) && FMath::FRand() < Profile.ParryChance * 0.5f)
			{
				Hero->CastSlot(EKWSkillSlot::Guard, HeroTarget->GetActorLocation());
			}
			if (Hero->GetLimitBreak() >= 100.f && D0 < KW_M(7.f))
			{
				Hero->CastSlot(EKWSkillSlot::LimitBurst, HeroTarget->GetActorLocation(), HeroTarget);
			}
			if (!TrySupportSkills())
			{
				TryUseSkills(HeroTarget, true);
			}
			IssueAttack(HeroTarget);
			return;
		}
		else if (D0 < KW_M(7.f))
		{
			MoveGoal(FallbackPoint(HeroTarget->GetActorLocation()), EKWBotGoal::Retreat);
			return;
		}
	}
	TrySupportSkills();

	// 7. Farm nearby Blu Wild Monster Camps for Aeos Energy, XP & Gold (max 2 allies per camp)
	if (Director && Hp >= 0.35f)
	{
		int32 Camp = ClaimedCamp;
		if (Camp != INDEX_NONE && (!Director->GetCamps().IsValidIndex(Camp) || Director->GetAliveCount(Director->GetCamps()[Camp]) == 0))
		{
			Camp = INDEX_NONE;
		}
		if (Camp == INDEX_NONE)
		{
			const int32 Candidate = Director->FindCamp(Loc, KW_M(42.f), 5);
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
				Goal = EKWBotGoal::Camp;
				if (Hero->DistanceTo2D(Creep) < KW_M(8.5f))
				{
					TryUseSkills(Creep, false);
				}
				IssueAttack(Creep);
				return;
			}
		}
	}

	// 8. If healthy inside own base dome & Jump Pad ready -> step onto Base Jump Pad to launch into action!
	if (Director && Hero->GetJumpPadCooldownRemaining() <= 0.f && Hp >= 0.78f && FVector::Dist2D(Loc, Fountain) < KW_M(12.f))
	{
		const FVector PadLoc = Director->GetJumpPadLocationForTeam(Team);
		if (!PadLoc.IsZero() && FVector::Dist2D(Loc, PadLoc) > 150.f)
		{
			MoveGoal(PadLoc, EKWBotGoal::Teleport);
			return;
		}
	}

	// 9. Patrol along assigned lane (Top -2700 / Mid 0 / Bot +2700) toward mid-lane or active enemy goal
	const float Sign = KWTeam::MarchSign(Team);
	const float PatrolY = (LaneY < -400.f) ? -2700.f : ((LaneY > 400.f) ? 2700.f : 0.f);
	const FVector PatrolDest(Sign * 450.f, PatrolY, Loc.Z);
	if (FVector::Dist2D(Loc, PatrolDest) > KW_M(3.5f))
	{
		MoveGoal(PatrolDest, EKWBotGoal::Advance);
	}
	else
	{
		Goal = EKWBotGoal::Idle;
	}
}
