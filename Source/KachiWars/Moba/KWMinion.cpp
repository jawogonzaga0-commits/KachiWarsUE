#include "KWMinion.h"
#include "Algo/Reverse.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "KWFogOfWar.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	constexpr float MinionRange = 255.f;
	constexpr float MinionAggro = 1050.f;
	constexpr float MinionHeight = 170.f;
	constexpr float GpuRange = 300.f;
	constexpr float GpuLaserRange = 760.f;
	constexpr float GpuAggro = 1150.f;
	constexpr float GpuHeight = 185.f;
	constexpr float GpuLaserCooldown = 4.2f;
	constexpr float GpuLaserCharge = 0.45f;
	const TCHAR* RobotFolder = TEXT("/Game/KachiWars/Characters/MinionRobot");
	const TCHAR* GpuFolder = TEXT("/Game/KachiWars/Characters/GpuMonster");
}

AKWMinion::AKWMinion()
{
	Kind = EKWUnitKind::Minion;
	SetNetUpdateFrequency(18.f);
	SetMinNetUpdateFrequency(4.f);
	NetPriority = 1.0f;
	RingRadiusCm = 48.f;
	DisplayName = NSLOCTEXT("KW", "RobotMinion", "AI Robot Minion");
	GetCapsuleComponent()->InitCapsuleSize(36.f, MinionHeight * 0.5f);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 415.f;
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 140.f;
	Move->AvoidanceWeight = 0.5f;
	Move->RotationRate = FRotator(0.f, 720.f, 0.f);
}

void AKWMinion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWMinion, bGpuMonster);
}

void AKWMinion::BeginPlay()
{
	Super::BeginPlay();
	if (bGpuMonster)
	{
		ApplyGpuMonsterVisuals();
	}
	else
	{
		// Robot meshes are authored facing +X (AssetYawOffset = 0; fallback mannequin stays -90).
		SetupVisual(TEXT("/Game/KachiWars/Characters/MinionRobot/SKM_MinionRobot.SKM_MinionRobot"),
			TEXT("/Game/KachiWars/Characters/MinionRobot/ABP_MinionRobot.ABP_MinionRobot_C"), MinionHeight, KWTeam::Color(TeamId),
			TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"), 0.f);
		if (HasAuthority())
		{
			UAbilitySystemComponent* A = AbilitySystem;
			A->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), 340.f);
			A->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), 340.f);
			A->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), 24.f);
			A->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), 0.f);
			A->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), 0.25f);
			A->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), 415.f);
			A->SetNumericAttributeBase(UKWAttributeSet::GetAttackRangeAttribute(), MinionRange);
			A->SetNumericAttributeBase(UKWAttributeSet::GetAttackIntervalAttribute(), 1.29f);
			A->SetNumericAttributeBase(UKWAttributeSet::GetCritChanceAttribute(), 0.f);
			SyncReplicatedVitals();
		}
	}
}

void AKWMinion::OnRep_GpuMonster()
{
	if (bGpuMonster)
	{
		ApplyGpuMonsterVisuals();
	}
}

void AKWMinion::ApplyGpuMonsterVisuals()
{
	RingRadiusCm = 72.f;
	DisplayName = NSLOCTEXT("KW", "GpuMonsterMinion", "GPU Monster");
	GetCapsuleComponent()->SetCapsuleSize(52.f, GpuHeight * 0.5f);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 375.f;
	Move->AvoidanceConsiderationRadius = 180.f;
	Move->RotationRate = FRotator(0.f, 600.f, 0.f);
	const FLinearColor Tint = TeamId == KWTeam::Red ? KWColors::Hex(TEXT("FF5A1F")) : KWColors::Hex(TEXT("00E5FF"));
	SetupVisual(TEXT("/Game/KachiWars/Characters/GpuMonster/SKM_GpuMonster.SKM_GpuMonster"),
		TEXT("/Game/KachiWars/Characters/GpuMonster/ABP_GpuMonster.ABP_GpuMonster_C"), GpuHeight, Tint,
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"), 0.f);
	if (TeamRing)
	{
		TeamRing->SetRelativeLocation(FVector(0, 0, -GpuHeight * 0.5f + 3.f));
		TeamRing->SetRelativeScale3D(FVector(RingRadiusCm / 50.f, RingRadiusCm / 50.f, 0.015f));
	}
	ApplyTint(Tint);
}

void AKWMinion::InitAsGpuMonster()
{
	bGpuMonster = true;
	ApplyGpuMonsterVisuals();
	UAbilitySystemComponent* A = AbilitySystem;
	A->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), 760.f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), 760.f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), 48.f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), 4.f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), 0.25f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), 375.f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetAttackRangeAttribute(), GpuRange);
	A->SetNumericAttributeBase(UKWAttributeSet::GetAttackIntervalAttribute(), 1.43f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetCritChanceAttribute(), 0.f);
	SyncReplicatedVitals();
}

FVector AKWMinion::GetMouthLocation() const
{
	static const FName MouthBone(TEXT("fx_mouth"));
	const USkeletalMeshComponent* SkMesh = GetMesh();
	if (SkMesh && !bUsingFallbackMesh && SkMesh->DoesSocketExist(MouthBone))
	{
		return SkMesh->GetSocketLocation(MouthBone);
	}
	return GetActorLocation() + GetActorForwardVector() * 90.f + FVector(0.f, 0.f, 18.f);
}

void AKWMinion::Activate(uint8 InTeam, const FVector& Location, float InLaneY, float InGoalX, int32 WaveIndex)
{
	if (HasAuthority())
	{
		SetNetDormancy(DORM_Awake);
	}
	bPooled = false;
	LaneY = InLaneY;
	GoalX = InGoalX;
	Target = nullptr;
	PendingHitTarget = nullptr;
	PendingLaserTarget = nullptr;
	LastMoveDest = FVector(BIG_NUMBER);
	GetWorldTimerManager().ClearTimer(PoolTimer);
	GetWorldTimerManager().ClearTimer(HitTimer);
	GetWorldTimerManager().ClearTimer(LaserTimer);
	SetTeam(InTeam);
	if (bGpuMonster)
	{
		// Spec §5: 760 HP on early waves, +55 per wave after wave 1; bright orange/cyan team accent.
		const float WaveHP = 760.f + 55.f * FMath::Max(0, WaveIndex - 1);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), WaveHP);
		ApplyTint(InTeam == KWTeam::Red ? KWColors::Hex(TEXT("FF5A1F")) : KWColors::Hex(TEXT("00E5FF")));
	}
	ResetMeshAfterRagdoll();
	SetDeadState(false);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetActorTickEnabled(true);
	GetMesh()->SetComponentTickEnabled(true);
	TeleportTo(Location, FRotator(0.f, InGoalX > Location.X ? 0.f : 180.f, 0.f), false, true);
	GetCharacterMovement()->SetComponentTickEnabled(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetHealth(GetMaxHealth());
	const double Now = GetWorld()->GetTimeSeconds();
	NextAttackTime = Now + FMath::FRandRange(0.f, 0.4f);
	NextLaserTime = Now + FMath::FRandRange(1.0f, 2.2f);
	AttackLockUntil = 0.0;
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->RegisterUnit(this);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWMinion::ReturnToPool()
{
	bPooled = true;
	Target = nullptr;
	PendingHitTarget = nullptr;
	PendingLaserTarget = nullptr;
	Waypoints.Reset();
	WaypointIndex = 0;
	GetWorldTimerManager().ClearTimer(HitTimer);
	GetWorldTimerManager().ClearTimer(LaserTimer);
	if (AController* C = GetController()) { C->StopMovement(); }
	ClearDirectMove();
	ClearFacingTarget();
	ResetMeshAfterRagdoll();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
	GetMesh()->SetComponentTickEnabled(false);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_None);
	GetCharacterMovement()->SetComponentTickEnabled(false);
	SetActorLocation(FVector(0.f, 0.f, -20000.f));
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->UnregisterUnit(this);
	}
	if (AKWWaveManager* Mgr = Cast<AKWWaveManager>(GetOwner()))
	{
		Mgr->NotifyMinionPooled(this);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
		SetNetDormancy(DORM_DormantAll);
	}
}

void AKWMinion::Die(AKWUnitBase* Killer)
{
	if (bDead)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(HitTimer);
	GetWorldTimerManager().ClearTimer(LaserTimer);
	PendingHitTarget = nullptr;
	PendingLaserTarget = nullptr;
	ClearDirectMove();
	Super::Die(Killer);
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	UAnimMontage* DeathMontage = Events ? Events->GetMontage(bGpuMonster ? GpuFolder : RobotFolder, bGpuMonster ? TEXT("AM_GpuMonster_Death") : TEXT("AM_MinionRobot_Death")) : nullptr;
	if (!DeathMontage || !PlayUnitMontage(DeathMontage))
	{
		EnableRagdoll();
	}
	if (Events)
	{
		Events->SpawnVfx(TEXT("NS_Death"), GetFeetLocation(), FRotator::ZeroRotator, KWTeam::Color(TeamId), bGpuMonster ? 0.9f : 0.6f, 100.f);
	}
	GetWorldTimerManager().SetTimer(PoolTimer, this, &AKWMinion::ReturnToPool, 2.0f, false);
}

void AKWMinion::MoveTowards(const FVector& Dest, float Acceptance)
{
	AAIController* C = Cast<AAIController>(GetController());
	if (!C)
	{
		SetDirectMoveTarget(Dest, Acceptance);
		return;
	}
	const bool bMoving = C->GetMoveStatus() == EPathFollowingStatus::Moving || HasDirectMoveTarget();
	if (bMoving && FVector::DistSquared2D(Dest, LastMoveDest) < FMath::Square(120.f))
	{
		return;
	}
	LastMoveDest = Dest;
	const EPathFollowingRequestResult::Type R = C->MoveToLocation(Dest, Acceptance, true, true, true, false, nullptr, true);
	if (R == EPathFollowingRequestResult::Failed)
	{
		SetDirectMoveTarget(Dest, Acceptance);
	}
	else
	{
		ClearDirectMove();
	}
}

void AKWMinion::Think(double Now)
{
	if (bPooled || bDead || IsStunned() || IsInForcedMove() || Now < AttackLockUntil)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}
	const FVector Loc = GetActorLocation();
	const float AggroR = bGpuMonster ? GpuAggro : MinionAggro;
	const float MeleeR = bGpuMonster ? GpuRange : MinionRange;
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	AKWUnitBase* T = Target.Get();
	if (T && (!T->IsTargetable() || DistanceTo2D(T) > AggroR * 1.5f || (Fow && !Fow->IsUnitVisibleToTeam(T, TeamId))))
	{
		T = nullptr;
	}
	if (!T)
	{
		T = Events->FindNearestEnemy(TeamId, Loc, AggroR, EKWUnitKind::Minion);
		if (!T)
		{
			T = Events->FindNearestEnemy(TeamId, Loc, AggroR, EKWUnitKind::Structure);
		}
		if (!T)
		{
			if (const AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
			{
				AKWHeroCharacter* PlayerHero = GM->GetPlayerHero();
				if (PlayerHero && PlayerHero->GetTeam() != TeamId && PlayerHero->IsTargetable() && DistanceTo2D(PlayerHero) <= AggroR
					&& (!Fow || Fow->IsUnitVisibleToTeam(PlayerHero, TeamId)))
				{
					T = PlayerHero;
				}
			}
		}
		Target = T;
	}

	if (T)
	{
		const float EdgeDist = EdgeDistanceTo(T);
		// GPU Monster elite: mouth laser beam attack at mid/close range when off cooldown.
		if (bGpuMonster && EdgeDist <= GpuLaserRange && Now >= NextLaserTime)
		{
			StartLaserAttack(T, Now);
			return;
		}
		if (EdgeDist <= MeleeR)
		{
			if (AController* C = GetController())
			{
				if (LastMoveDest.X < BIG_NUMBER * 0.5f)
				{
					C->StopMovement();
					LastMoveDest = FVector(BIG_NUMBER);
				}
			}
			ClearDirectMove();
			TrackFacing(T, 0.85f);
			if (Now >= NextAttackTime)
			{
				UAnimMontage* M = Events->GetMontage(bGpuMonster ? GpuFolder : RobotFolder, bGpuMonster ? TEXT("AM_GpuMonster_Attack") : TEXT("AM_MinionRobot_Attack"));
				float HitDelay = 0.3f;
				if (M && PlayUnitMontage(M))
				{
					// Damage on the montage's "Hit" notify; the timer only fires if the notify never arrives.
					UAnimInstance* Anim = GetMesh()->GetAnimInstance();
					if (Anim && NotifyBoundAnim.Get() != Anim)
					{
						Anim->OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &AKWMinion::HandleMontageNotify);
						NotifyBoundAnim = Anim;
					}
					HitDelay = 0.7f;
				}
				else
				{
					PlayFallbackAnim(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"), 1.3f);
				}
				PendingHitTarget = T;
				GetWorldTimerManager().SetTimer(HitTimer, this, &AKWMinion::PerformHit, HitDelay, false);
				NextAttackTime = Now + (bGpuMonster ? FMath::FRandRange(1.32f, 1.54f) : FMath::FRandRange(1.18f, 1.40f));
				AttackLockUntil = Now + (bGpuMonster ? 0.58f : 0.72f);
			}
		}
		else
		{
			MoveTowards(T->GetActorLocation(), FMath::Max(40.f, MeleeR * 0.8f + GetUnitRadius() + T->GetUnitRadius()));
		}
		return;
	}

	// 3-lane waypoint march (Top / Mid / Bot on L_Arena_3Lane) or classic straight horizontal march
	if (Waypoints.Num() > 0)
	{
		while (WaypointIndex < Waypoints.Num() - 1 && FVector::Dist2D(Loc, Waypoints[WaypointIndex]) < 340.f)
		{
			++WaypointIndex;
		}
		const FVector& Dest = Waypoints[FMath::Clamp(WaypointIndex, 0, Waypoints.Num() - 1)];
		if (FVector::Dist2D(Loc, Dest) > 150.f)
		{
			MoveTowards(Dest, 110.f);
		}
		return;
	}
	const FVector Goal(GoalX, LaneY, Loc.Z);
	if (FMath::Abs(Loc.X - GoalX) > 150.f)
	{
		MoveTowards(Goal, 100.f);
	}
}

void AKWMinion::SetLaneWaypoints(const TArray<FVector>& InWaypoints)
{
	Waypoints = InWaypoints;
	WaypointIndex = 0;
}

void AKWMinion::StartLaserAttack(AKWUnitBase* InTarget, double Now)
{
	if (!InTarget)
	{
		return;
	}
	if (AController* C = GetController())
	{
		if (LastMoveDest.X < BIG_NUMBER * 0.5f)
		{
			C->StopMovement();
			LastMoveDest = FVector(BIG_NUMBER);
		}
	}
	ClearDirectMove();
	TrackFacing(InTarget, 1.35f);
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	float FireDelay = GpuLaserCharge;
	if (Events)
	{
		UAnimMontage* M = Events->GetMontage(GpuFolder, TEXT("AM_GpuMonster_Laser"));
		if (!M)
		{
			M = Events->GetMontage(GpuFolder, TEXT("AM_GpuMonster_Attack"));
		}
		if (M && PlayUnitMontage(M, 1.f))
		{
			UAnimInstance* Anim = GetMesh()->GetAnimInstance();
			if (Anim && NotifyBoundAnim.Get() != Anim)
			{
				Anim->OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &AKWMinion::HandleMontageNotify);
				NotifyBoundAnim = Anim;
			}
			FireDelay = M->GetFName() == TEXT("AM_GpuMonster_Laser") ? 0.52f : GpuLaserCharge;
		}
		const FLinearColor BeamCol = TeamId == KWTeam::Red ? KWColors::Hex(TEXT("FF4518")) : KWColors::Hex(TEXT("00E5FF"));
		const FVector Muzzle = GetMouthLocation();
		const FVector Aim = InTarget->GetActorLocation() + FVector(0.f, 0.f, 20.f);
		Events->SpawnVfx(TEXT("NS_GpuLaserCharge"), Muzzle, (Aim - Muzzle).Rotation(), BeamCol, GetVfxBodyScale(), 0.f, &Aim, GpuLaserCharge);
	}
	PendingLaserTarget = InTarget;
	PendingLaserEnd = InTarget->GetActorLocation() + FVector(0.f, 0.f, 20.f);
	GetWorldTimerManager().SetTimer(LaserTimer, this, &AKWMinion::PerformLaserFire, FireDelay, false);
	NextLaserTime = Now + GpuLaserCooldown + FMath::FRandRange(0.f, 0.6f);
	NextAttackTime = FMath::Max(NextAttackTime, Now + 1.25f);
	AttackLockUntil = Now + 1.15f;
}

void AKWMinion::PerformLaserFire()
{
	AKWUnitBase* T = PendingLaserTarget.Get();
	PendingLaserTarget = nullptr;
	if (bDead || bPooled)
	{
		return;
	}
	const FVector Muzzle = GetMouthLocation();
	FVector AimPos = (T && T->IsTargetable()) ? (T->GetActorLocation() + FVector(0.f, 0.f, 20.f)) : PendingLaserEnd;
	FVector Dir = (AimPos - Muzzle).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = GetActorForwardVector().GetSafeNormal2D();
	}
	FaceLocation(Muzzle + Dir * 400.f);
	const float BeamLen = FMath::Clamp(FVector::Dist2D(Muzzle, AimPos) + 120.f, 300.f, GpuLaserRange + 220.f);
	const FVector BeamEnd = FVector(Muzzle.X + Dir.X * BeamLen, Muzzle.Y + Dir.Y * BeamLen, AimPos.Z);
	const FLinearColor BeamCol = TeamId == KWTeam::Red ? KWColors::Hex(TEXT("FF4518")) : KWColors::Hex(TEXT("00E5FF"));
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (Events)
	{
		if (!Events->SpawnVfx(TEXT("NS_GpuLaser"), Muzzle, (BeamEnd - Muzzle).Rotation(), BeamCol, GetVfxBodyScale() * 1.15f, 0.f, &BeamEnd, 0.55f))
		{
			Events->SpawnVfx(TEXT("NS_MinionShot"), Muzzle, (BeamEnd - Muzzle).Rotation(), BeamCol, 1.4f, 0.f, &BeamEnd, 0.25f);
		}
		// Piercing beam hits all hostile minions and enemy player hero along the laser corridor.
		TArray<AKWUnitBase*> Candidates;
		Events->QueryEnemies(TeamId, Muzzle, BeamLen + 150.f, Candidates, false);
		const AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>();
		const AKWHeroCharacter* PlayerHero = GM ? GM->GetPlayerHero() : nullptr;
		const float CorridorHalfW = 135.f;
		int32 HitCount = 0;
		for (AKWUnitBase* U : Candidates)
		{
			if (!U || !U->IsTargetable()) continue;
			if (U->IsHero() && U != PlayerHero && U != T) continue;
			const FVector Rel = U->GetActorLocation() - Muzzle;
			const float Along = Rel.X * Dir.X + Rel.Y * Dir.Y;
			if (Along < -40.f || Along > BeamLen + U->GetUnitRadius()) continue;
			const float Perp = FMath::Abs(Rel.X * (-Dir.Y) + Rel.Y * Dir.X);
			if (Perp > CorridorHalfW + U->GetUnitRadius()) continue;
			FKWDamageSpec Spec;
			Spec.RawAmount = Attributes->GetAttackDamage() * 1.45f;
			Spec.Type = EKWDamageType::Magical;
			UKWCombat::ApplyDamage(this, U, Spec);
			Events->SpawnVfx(TEXT("NS_HitImpact"), U->GetActorLocation() + FVector(0, 0, 20.f), Dir.Rotation(), BeamCol, 0.85f, 70.f);
			++HitCount;
		}
		UE_LOG(LogKachiWars, Log, TEXT("KWLaser: %s (team %d) fired GPU laser len=%.0fcm hits=%d"), *GetName(), TeamId, BeamLen, HitCount);
	}
}

void AKWMinion::HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	static const FName HitName(TEXT("Hit"));
	static const FName FireName(TEXT("Fire"));
	if (NotifyName == HitName && PendingHitTarget.IsValid())
	{
		GetWorldTimerManager().ClearTimer(HitTimer);
		PerformHit();
	}
	else if (NotifyName == FireName && PendingLaserTarget.IsValid())
	{
		GetWorldTimerManager().ClearTimer(LaserTimer);
		PerformLaserFire();
	}
}

void AKWMinion::PerformHit()
{
	AKWUnitBase* T = PendingHitTarget.Get();
	PendingHitTarget = nullptr;
	const float MeleeR = bGpuMonster ? GpuRange : MinionRange;
	if (bDead || bPooled || !T || !T->IsTargetable() || EdgeDistanceTo(T) > MeleeR + 120.f)
	{
		return;
	}
	FKWDamageSpec Spec;
	Spec.RawAmount = Attributes->GetAttackDamage();
	Spec.Type = EKWDamageType::Physical;
	Spec.bBasicAttack = true;
	UKWCombat::ApplyDamage(this, T, Spec);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FVector P = T->GetActorLocation();
		Events->SpawnVfx(TEXT("NS_HitImpact"), P, (P - GetActorLocation()).Rotation(), KWTeam::Color(TeamId), bGpuMonster ? 0.75f : 0.5f, 60.f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------

AKWWaveManager::AKWWaveManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AKWWaveManager::Configure(float InRedSpawnX, float InBlueSpawnX, float InRedGoalX, float InBlueGoalX, float InGroundZ)
{
	bThreeLaneMode = false;
	bSkybridgeMode = false;
	RedSpawnX = InRedSpawnX;
	BlueSpawnX = InBlueSpawnX;
	RedGoalX = InRedGoalX;
	BlueGoalX = InBlueGoalX;
	GroundZ = InGroundZ;
}

void AKWWaveManager::ConfigureSkybridge(float InRedSpawnX, float InBlueSpawnX, float InRedGoalX, float InBlueGoalX, float InGroundZ)
{
	bThreeLaneMode = false;
	bSkybridgeMode = true;
	// League-style minion timer: the first wave waits after FIGHT (override with -KWMinionDelay=N, 0 = immediate)
	FirstWaveDelay = SkybridgeFirstWaveDelay;
	float DelayOverride = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWMinionDelay="), DelayOverride))
	{
		FirstWaveDelay = FMath::Clamp(DelayOverride, 0.f, 120.f);
	}
	RedSpawnX = InRedSpawnX;
	BlueSpawnX = InBlueSpawnX;
	RedGoalX = InRedGoalX;
	BlueGoalX = InBlueGoalX;
	GroundZ = InGroundZ;
}

void AKWWaveManager::ConfigureThreeLanes(const TArray<FVector>& TopPts, const TArray<FVector>& MidPts, const TArray<FVector>& BotPts, float InGroundZ)
{
	bThreeLaneMode = true;
	bSkybridgeMode = false;
	ThreeLanes[0] = TopPts;
	ThreeLanes[1] = MidPts;
	ThreeLanes[2] = BotPts;
	GroundZ = InGroundZ;
}

void AKWWaveManager::StartWaves()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const int32 ReservePerTeam = (!bThreeLaneMode && !bSkybridgeMode) ? ClassicMaxActivePerTeam : MaxActivePerTeam;
	Pool.Reserve(ReservePerTeam * 2);
	Active.Reserve(ReservePerTeam * 2);
	if (FirstWaveDelay > 0.f && WaveCount == 0)
	{
		// League-style: no minions until the timer runs out; escalation counts from the first wave
		bWaitingForFirstWave = true;
		StartTime = Now + FirstWaveDelay;
		NextWaveTime = Now + FirstWaveDelay;
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AKWWaveManager::SpawnWave, WaveInterval, true, FirstWaveDelay);
		if (AKWGameState* GS = GetWorld()->GetGameState<AKWGameState>())
		{
			GS->FirstMinionWaveAt = GS->GetServerWorldTimeSeconds() + (double)FirstWaveDelay;
		}
		if (FirstWaveDelay > 10.5f)
		{
			GetWorldTimerManager().SetTimer(MinionsSoonTimer, this, &AKWWaveManager::AnnounceMinionsSoon, FirstWaveDelay - 10.f, false);
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWWaves: first wave in %.0fs (minion timer)"), FirstWaveDelay);
	}
	else
	{
		StartTime = Now;
		SpawnWave();
		NextWaveTime = GetWorld()->GetTimeSeconds() + WaveInterval;
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AKWWaveManager::SpawnWave, WaveInterval, true);
	}
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &AKWWaveManager::ThinkAll, 0.2f, true);
}

void AKWWaveManager::StopWaves()
{
	GetWorldTimerManager().ClearTimer(WaveTimer);
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	GetWorldTimerManager().ClearTimer(MinionsSoonTimer);
	for (AKWMinion* M : Active)
	{
		if (M && M->GetController())
		{
			M->GetController()->StopMovement();
		}
	}
}

float AKWWaveManager::GetNextWaveIn() const
{
	return FMath::Max(0.f, (float)(NextWaveTime - GetWorld()->GetTimeSeconds()));
}

int32 AKWWaveManager::GetActiveCount(uint8 Team) const
{
	int32 N = 0;
	for (const AKWMinion* M : Active)
	{
		if (M && M->GetTeam() == Team)
		{
			++N;
		}
	}
	return N;
}

int32 AKWWaveManager::GetActiveGpuCount(uint8 Team) const
{
	int32 N = 0;
	for (const AKWMinion* M : Active)
	{
		if (M && M->GetTeam() == Team && M->IsGpuMonster())
		{
			++N;
		}
	}
	return N;
}

AKWMinion* AKWWaveManager::Acquire(bool bGpu)
{
	TArray<TObjectPtr<AKWMinion>>& SrcPool = bGpu ? GpuPool : Pool;
	AKWMinion* M = nullptr;
	while (SrcPool.Num() > 0 && !M)
	{
		M = SrcPool.Pop(EAllowShrinking::No);
	}
	if (!M)
	{
		FActorSpawnParameters P;
		P.Owner = this;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		M = GetWorld()->SpawnActor<AKWMinion>(AKWMinion::StaticClass(), FVector(0, 0, -20000.f), FRotator::ZeroRotator, P);
		if (M && bGpu)
		{
			M->InitAsGpuMonster();
		}
	}
	if (M)
	{
		Active.Add(M);
	}
	return M;
}

void AKWWaveManager::NotifyMinionPooled(AKWMinion* Minion)
{
	Active.RemoveSingleSwap(Minion, EAllowShrinking::No);
	if (Minion && Minion->IsGpuMonster())
	{
		GpuPool.AddUnique(Minion);
	}
	else
	{
		Pool.AddUnique(Minion);
	}
}

void AKWWaveManager::AnnounceMinionsSoon()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->Announce(TEXT("minions_soon"), NSLOCTEXT("KW", "MinionsSoon", "10 SECONDS UNTIL MINIONS SPAWN"),
			NSLOCTEXT("KW", "MinionsSoonSub", "Take position — use the grass to set up an ambush"),
			KWColors::Hex(TEXT("F5C542")), KWTeam::Red, 4);
	}
}

void AKWWaveManager::SpawnWave()
{
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	NextWaveTime = Now + WaveInterval;
	if (bWaitingForFirstWave)
	{
		bWaitingForFirstWave = false;
		if (AKWGameState* GS = World->GetGameState<AKWGameState>())
		{
			GS->FirstMinionWaveAt = 0.0;
		}
		if (AKWGameMode* GM = World->GetAuthGameMode<AKWGameMode>())
		{
			GM->Announce(TEXT("minions_spawned"), NSLOCTEXT("KW", "MinionsSpawned", "MINIONS HAVE SPAWNED!"),
				NSLOCTEXT("KW", "MinionsSpawnedSub", "Waves now march down the Skybridge every 18 seconds"),
				KWColors::Hex(TEXT("00E5FF")), KWTeam::Red, 5);
		}
	}
	const bool bInitial = WaveCount == 0;
	const bool bClassicColiseum = !bThreeLaneMode && !bSkybridgeMode;
	const int32 Escalation = FMath::FloorToInt((Now - StartTime) / EscalationInterval);
	const int32 ClassicMinuteTier = FMath::Max(0, FMath::FloorToInt((Now - StartTime) / ClassicEscalationInterval));
	// Classic Coliseum: heavier minion clashes from Wave 1 (6 robots + 2 GPUs/team), escalating every 1 minute (+2 robots, +1 GPU per minute up to 14 + 6 = 20/team).
	const int32 Robots = bClassicColiseum
		? FMath::Min(ClassicMaxRobotsPerWave, 6 + ClassicMinuteTier * 2)
		: FMath::Min(7, 4 + Escalation);
	const int32 Gpus = bClassicColiseum
		? FMath::Min(ClassicMaxGpusPerWave, 2 + ClassicMinuteTier)
		: (bInitial ? 1 : FMath::Min(4, 1 + WaveCount + Escalation / 2));
	const int32 TeamActiveCap = bClassicColiseum ? ClassicMaxActivePerTeam : MaxActivePerTeam;
	const int32 TeamGpuCap = bClassicColiseum ? ClassicMaxGpuPerTeam : MaxGpuPerTeam;
	static const float RowZ[] = { -3.0f, -1.0f, 1.0f, 3.0f, -4.0f, 4.0f, 0.f };
	static const float GpuRowZ[] = { -2.2f, 2.2f, -3.8f, 3.8f };
	static const float ClassicGpuRowZ[] = { -2.2f, 2.2f, -3.8f, 3.8f, -0.9f, 0.9f };
	auto GroundSpawnAt = [World, this](float X, float Y, float OffsetZ) -> FVector
	{
		FVector Spawn(X, Y, GroundZ + OffsetZ + 100.f);
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(KWMinionSpawn), false);
		if (World->LineTraceSingleByChannel(Hit, FVector(X, Y, GroundZ + 3000.f), FVector(X, Y, GroundZ - 3000.f), ECC_WorldStatic, Q))
		{
			Spawn.Z = Hit.ImpactPoint.Z + OffsetZ;
		}
		return Spawn;
	};
	if (bThreeLaneMode)
	{
		for (uint8 Team = 0; Team < 2; ++Team)
		{
			for (int32 Lane = 0; Lane < 3; ++Lane)
			{
				const TArray<FVector>& Raw = ThreeLanes[Lane];
				if (Raw.Num() < 2) continue;
				TArray<FVector> Path = Raw;
				if (Team == KWTeam::Blue)
				{
					Algo::Reverse(Path);
				}
				const FVector SpawnPt = Path[0];
				const FVector Fwd = (Path[1] - Path[0]).GetSafeNormal2D();
				const FVector Right(-Fwd.Y, Fwd.X, 0.f);
				// 2 melee robots + 1 GPU monster per lane per wave (cap 24/team across 3 lanes)
				for (int32 i = 0; i < 2; ++i)
				{
					if (GetActiveCount(Team) >= 24) break;
					const FVector Pos = SpawnPt + Right * ((i == 0 ? -110.f : 110.f));
					if (AKWMinion* M = Acquire(false))
					{
						M->Activate(Team, GroundSpawnAt(Pos.X, Pos.Y, 100.f), Pos.Y, Path.Last().X, WaveCount);
						M->SetLaneWaypoints(Path);
					}
				}
				if (GetActiveCount(Team) < 24 && GetActiveGpuCount(Team) < 9)
				{
					const FVector Pos = SpawnPt - Fwd * 180.f;
					if (AKWMinion* M = Acquire(true))
					{
						M->Activate(Team, GroundSpawnAt(Pos.X, Pos.Y, 110.f), Pos.Y, Path.Last().X, WaveCount);
						M->SetLaneWaypoints(Path);
					}
				}
			}
		}
		++WaveCount;
		return;
	}
	for (uint8 Team = 0; Team < 2; ++Team)
	{
		const float Side = Team == KWTeam::Red ? -1.f : 1.f;
		// Skybridge ARAM: Wave 1 spawns cleanly in front of Outer Towers (±17.5 m) at ±11.5 m, tight around Y = 0;
		// Classic Coliseum: Wave 1 spawns at ±20.5 m clear of central bunker hooks (±17.64 m) and base bulkheads (±31.0 m).
		const float BaseX = bInitial
			? (Side * KW_M(bSkybridgeMode ? 11.5f : 20.5f))
			: (Team == KWTeam::Red ? RedSpawnX : BlueSpawnX);
		const float GoalX = Team == KWTeam::Red ? RedGoalX : BlueGoalX;
		static const float SkyInitRowZ[] = { -1.5f, -0.5f, 0.5f, 1.5f, -2.2f, 2.2f, 0.f };
		static const float SkyRowZ[] = { -2.4f, -0.8f, 0.8f, 2.4f, -3.2f, 3.2f, 0.f };
		static const float SkyGpuRowZ[] = { -1.6f, 1.6f, -2.8f, 2.8f };
		const float LaneYScale = bSkybridgeMode ? 0.4f : 0.5f;
		for (int32 i = 0; i < Robots; ++i)
		{
			if (GetActiveCount(Team) >= TeamActiveCap)
			{
				break;
			}
			const float RowVal = bSkybridgeMode ? (bInitial ? SkyInitRowZ[i % 7] : SkyRowZ[i % 7]) : RowZ[i % 7];
			const float Y = KW_M(RowVal);
			const int32 RankDepth = bClassicColiseum ? (i / 7) : 0;
			const float X = BaseX + Side * ((i % 2) * (bSkybridgeMode ? 85.f : 90.f) + RankDepth * 155.f);
			if (AKWMinion* M = Acquire(false))
			{
				M->Activate(Team, GroundSpawnAt(X, Y, 100.f), Y * LaneYScale, GoalX, WaveCount);
			}
		}
		for (int32 g = 0; g < Gpus; ++g)
		{
			if (GetActiveCount(Team) >= TeamActiveCap || GetActiveGpuCount(Team) >= TeamGpuCap)
			{
				break;
			}
			const float Y = bClassicColiseum
				? KW_M(ClassicGpuRowZ[g % 6])
				: (bInitial ? 0.f : KW_M(bSkybridgeMode ? SkyGpuRowZ[g % 4] : GpuRowZ[g % 4]));
			const float GpuFrontOffset = bClassicColiseum ? (250.f + ((Robots - 1) / 7) * 155.f) : (bSkybridgeMode && bInitial ? 180.f : 240.f);
			const float X = BaseX + Side * (GpuFrontOffset + (g / 2) * 220.f);
			if (AKWMinion* M = Acquire(true))
			{
				M->Activate(Team, GroundSpawnAt(X, Y, 110.f), Y * LaneYScale, GoalX, WaveCount);
			}
		}
	}
	if (bClassicColiseum)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWWaves: Classic Coliseum wave %d (min %d): %d robots + %d GPUs per team (active R=%d B=%d)"),
			WaveCount, ClassicMinuteTier, Robots, Gpus, GetActiveCount(KWTeam::Red), GetActiveCount(KWTeam::Blue));
	}
	++WaveCount;
}

void AKWWaveManager::ThinkAll()
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = Active.Num() - 1; i >= 0; --i)
	{
		if (AKWMinion* M = Active[i])
		{
			M->Think(Now);
		}
	}
}
