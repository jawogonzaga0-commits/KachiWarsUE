#include "KWMinion.h"
#include "Algo/Reverse.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCombat.h"
#include "KWDefenseTower.h"
#include "KWEventsSubsystem.h"
#include "EngineUtils.h"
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
	SetNetUpdateFrequency(12.f);
	SetMinNetUpdateFrequency(2.f);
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
	DOREPLIFETIME(AKWMinion, RepMinionScale);
	DOREPLIFETIME(AKWMinion, TowerEmpowerTier);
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
	if (!FMath::IsNearlyEqual(RepMinionScale, 1.f))
	{
		ApplyMinionScale(RepMinionScale, false);
	}
	UpdateEmpoweredDisplayName();
}

void AKWMinion::OnRep_GpuMonster()
{
	if (bGpuMonster)
	{
		ApplyGpuMonsterVisuals();
	}
	if (!FMath::IsNearlyEqual(RepMinionScale, 1.f))
	{
		ApplyMinionScale(RepMinionScale, false);
	}
	UpdateEmpoweredDisplayName();
}

void AKWMinion::OnRep_MinionScale()
{
	ApplyMinionScale(RepMinionScale, false);
}

void AKWMinion::OnRep_TowerEmpowerTier()
{
	UpdateEmpoweredDisplayName();
}

void AKWMinion::UpdateEmpoweredDisplayName()
{
	if (bGpuMonster)
	{
		if (TowerEmpowerTier >= 2)
		{
			DisplayName = NSLOCTEXT("KW", "TitanGpuMonsterMinion", "Titan GPU Monster");
		}
		else if (TowerEmpowerTier == 1)
		{
			DisplayName = NSLOCTEXT("KW", "SuperGpuMonsterMinion", "Super GPU Monster");
		}
		else
		{
			DisplayName = NSLOCTEXT("KW", "GpuMonsterMinion", "GPU Monster");
		}
	}
	else
	{
		if (TowerEmpowerTier >= 2)
		{
			DisplayName = NSLOCTEXT("KW", "TitanRobotMinion", "Titan AI Robot");
		}
		else if (TowerEmpowerTier == 1)
		{
			DisplayName = NSLOCTEXT("KW", "SuperRobotMinion", "Super AI Robot");
		}
		else
		{
			DisplayName = NSLOCTEXT("KW", "RobotMinion", "AI Robot Minion");
		}
	}
}

void AKWMinion::ApplyMinionScale(float NewScale, bool bAdjustGroundZ)
{
	const float ClampedScale = FMath::Clamp(NewScale, 1.f, 2.f);
	const float OldScale = FMath::Max(0.1f, GetActorScale3D().Z);
	SetActorScale3D(FVector(ClampedScale));
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		const float BaseAvoidRadius = bGpuMonster ? 180.f : 140.f;
		Move->AvoidanceConsiderationRadius = BaseAvoidRadius * ClampedScale;
	}
	if (bAdjustGroundZ && !bPooled && !bDead && FMath::Abs(ClampedScale - OldScale) > 0.01f)
	{
		const float UnscaledHalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : (MinionHeight * 0.5f);
		const float DeltaZ = (ClampedScale - OldScale) * UnscaledHalfHeight;
		if (DeltaZ > 0.f)
		{
			AddActorWorldOffset(FVector(0.f, 0.f, DeltaZ), false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (HasAuthority())
		{
			if (UCharacterMovementComponent* Move = GetCharacterMovement())
			{
				Move->FindFloor(GetActorLocation(), Move->CurrentFloor, false);
			}
		}
	}
}

void AKWMinion::SetTowerEmpowerment(int32 InTowerTier, float InScale, bool bPlayGrowVfx)
{
	TowerEmpowerTier = FMath::Max(0, InTowerTier);
	RepMinionScale = FMath::Clamp(InScale, 1.f, 2.f);
	const bool bLiveUpgrade = !bPooled && !bDead;
	ApplyMinionScale(RepMinionScale, bLiveUpgrade);
	UpdateEmpoweredDisplayName();

	if (HasAuthority() && AbilitySystem)
	{
		const float BaseHp = bGpuMonster
			? (760.f + 55.f * FMath::Max(0, ActiveWaveIndex - 1))
			: 340.f;
		const float BaseAtk = bGpuMonster ? 48.f : 24.f;
		const float HpMult = 1.f + 0.35f * (float)TowerEmpowerTier;
		const float AtkMult = 1.f + 0.30f * (float)TowerEmpowerTier;
		const float OldMaxHp = FMath::Max(1.f, GetMaxHealth());
		const float OldHp = GetHealth();
		const float NewMaxHp = BaseHp * HpMult;
		const float NewAtk = BaseAtk * AtkMult;

		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), NewMaxHp);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), NewAtk);
		if (bLiveUpgrade)
		{
			const float BonusHp = FMath::Max(0.f, NewMaxHp - OldMaxHp);
			SetHealth(FMath::Clamp(OldHp + BonusHp, 1.f, NewMaxHp));
		}
		else
		{
			SyncReplicatedVitals();
		}
		ForceNetUpdate();
	}

	if (bPlayGrowVfx && bLiveUpgrade)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_LevelUp"), GetFeetLocation(), FRotator::ZeroRotator, KWTeam::Color(TeamId), GetVfxBodyScale() * 0.9f, 90.f);
		}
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
	UpdateTeamRingTransform(GpuHeight * 0.5f);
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
	return GetActorLocation() + GetActorForwardVector() * (90.f * RepMinionScale) + FVector(0.f, 0.f, 18.f * RepMinionScale);
}

void AKWMinion::Activate(uint8 InTeam, const FVector& Location, float InLaneY, float InGoalX, int32 WaveIndex, int32 InTowerEmpowerTier, float InMinionScale)
{
	if (HasAuthority())
	{
		SetNetDormancy(DORM_Awake);
	}
	bPooled = false;
	ActiveWaveIndex = WaveIndex;
	TowerEmpowerTier = FMath::Max(0, InTowerEmpowerTier);
	RepMinionScale = FMath::Clamp(InMinionScale, 1.f, 2.f);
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
	ApplyMinionScale(RepMinionScale, false);
	UpdateEmpoweredDisplayName();
	const float HpMult = 1.f + 0.35f * (float)TowerEmpowerTier;
	const float AtkMult = 1.f + 0.30f * (float)TowerEmpowerTier;
	if (bGpuMonster)
	{
		// Spec §5: 760 HP on early waves, +55 per wave after wave 1; bright orange/cyan team accent.
		const float WaveHP = (760.f + 55.f * FMath::Max(0, WaveIndex - 1)) * HpMult;
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), WaveHP);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), 48.f * AtkMult);
		ApplyTint(InTeam == KWTeam::Red ? KWColors::Hex(TEXT("FF5A1F")) : KWColors::Hex(TEXT("00E5FF")));
	}
	else
	{
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), 340.f * HpMult);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), 24.f * AtkMult);
	}
	ResetVisualPoseAfterRespawn();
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
	ActiveWaveIndex = 0;
	TowerEmpowerTier = 0;
	RepMinionScale = 1.f;
	ApplyMinionScale(1.f, false);
	UpdateEmpoweredDisplayName();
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
	ResetVisualPoseAfterRespawn();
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
	EnemyTowersDestroyed[0] = 0;
	EnemyTowersDestroyed[1] = 0;
	LastAnnouncedKillTier[0] = 0;
	LastAnnouncedKillTier[1] = 0;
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
	const int32 ReservePerTeam = bSkybridgeMode
		? SkybridgeMaxActivePerTeam
		: (!bThreeLaneMode ? ClassicMaxActivePerTeam : MaxActivePerTeam);
	Pool.Reserve(ReservePerTeam * 2);
	Active.Reserve(ReservePerTeam * 2);
	const float ActiveInterval = GetWaveInterval();
	if (FirstWaveDelay > 0.f && WaveCount == 0)
	{
		// League-style: no minions until the timer runs out; escalation counts from the first wave
		bWaitingForFirstWave = true;
		StartTime = Now + FirstWaveDelay;
		NextWaveTime = Now + FirstWaveDelay;
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AKWWaveManager::SpawnWave, ActiveInterval, true, FirstWaveDelay);
		if (AKWGameState* GS = GetWorld()->GetGameState<AKWGameState>())
		{
			GS->FirstMinionWaveAt = GS->GetServerWorldTimeSeconds() + (double)FirstWaveDelay;
		}
		if (FirstWaveDelay > 10.5f)
		{
			GetWorldTimerManager().SetTimer(MinionsSoonTimer, this, &AKWWaveManager::AnnounceMinionsSoon, FirstWaveDelay - 10.f, false);
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWWaves: first wave in %.0fs, then every %.0fs"), FirstWaveDelay, ActiveInterval);
	}
	else
	{
		StartTime = Now;
		SpawnWave();
		NextWaveTime = GetWorld()->GetTimeSeconds() + ActiveInterval;
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AKWWaveManager::SpawnWave, ActiveInterval, true);
	}
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &AKWWaveManager::ThinkAll, 0.2f, true);
#if !UE_BUILD_SHIPPING
	if (bSkybridgeMode)
	{
		int32 QaRedKills = 0;
		int32 QaDestroyBlueTowers = 0;
		const bool bHasQaKills = FParse::Value(FCommandLine::Get(), TEXT("KWSkyTestRedKills="), QaRedKills) && QaRedKills > 0;
		const bool bHasQaTowers = FParse::Value(FCommandLine::Get(), TEXT("KWSkyTestDestroyBlueTowers="), QaDestroyBlueTowers) && QaDestroyBlueTowers > 0;
		if (bHasQaKills || bHasQaTowers)
		{
			FTimerHandle QaHandle;
			GetWorldTimerManager().SetTimer(QaHandle, FTimerDelegate::CreateWeakLambda(this, [this, QaRedKills, QaDestroyBlueTowers]()
			{
				UWorld* W = GetWorld();
				if (!W) return;
				if (QaRedKills > 0)
				{
					if (AKWGameState* QaGS = W->GetGameState<AKWGameState>())
					{
						QaGS->RedScore = QaRedKills;
						NotifyTeamKillCountChanged(KWTeam::Red, QaRedKills);
					}
				}
				if (QaDestroyBlueTowers > 0)
				{
					int32 Destroyed = 0;
					for (TActorIterator<AKWDefenseTower> It(W); It && Destroyed < QaDestroyBlueTowers; ++It)
					{
						AKWDefenseTower* T = *It;
						if (T && !T->IsDead() && T->GetTeam() == KWTeam::Blue)
						{
							T->Die(nullptr);
							++Destroyed;
						}
					}
				}
			}), 1.0f, false);
		}
	}
#endif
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
		if (M && !M->IsDead() && !M->IsPooled() && M->GetTeam() == Team)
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
		if (M && !M->IsDead() && !M->IsPooled() && M->GetTeam() == Team && M->IsGpuMonster())
		{
			++N;
		}
	}
	return N;
}

void AKWWaveManager::EnsureSkybridgeWaveCapacity(uint8 Team, int32 NeededRobots, int32 NeededGpus)
{
	if (!bSkybridgeMode)
	{
		return;
	}
	// Skybridge ARAM: NEVER skip a 20-second wave due to leftover minions filling the cap.
	// If the incoming wave would exceed SkybridgeMaxGpuPerTeam or SkybridgeMaxActivePerTeam,
	// recycle only the oldest/lowest-HP surplus minions of that team back into the pool first.
	auto RecycleOldest = [this, Team](bool bGpuOnly, int32 CountToFree)
	{
		if (CountToFree <= 0)
		{
			return;
		}
		TArray<AKWMinion*> Candidates;
		Candidates.Reserve(Active.Num());
		for (AKWMinion* M : Active)
		{
			if (!M || M->IsDead() || M->IsPooled() || M->GetTeam() != Team)
			{
				continue;
			}
			if (bGpuOnly && !M->IsGpuMonster())
			{
				continue;
			}
			if (!bGpuOnly && M->IsGpuMonster())
			{
				continue;
			}
			Candidates.Add(M);
		}
		Candidates.Sort([](const AKWMinion& A, const AKWMinion& B)
		{
			if (A.GetActiveWaveIndex() != B.GetActiveWaveIndex())
			{
				return A.GetActiveWaveIndex() < B.GetActiveWaveIndex();
			}
			return A.GetHealth() < B.GetHealth();
		});
		const int32 NumRecycle = FMath::Min(CountToFree, Candidates.Num());
		for (int32 I = 0; I < NumRecycle; ++I)
		{
			Candidates[I]->ReturnToPool();
		}
	};

	const int32 GpuOverflow = (GetActiveGpuCount(Team) + NeededGpus) - SkybridgeMaxGpuPerTeam;
	if (GpuOverflow > 0)
	{
		RecycleOldest(true, GpuOverflow);
	}
	const int32 TotalOverflow = (GetActiveCount(Team) + NeededRobots + NeededGpus) - SkybridgeMaxActivePerTeam;
	if (TotalOverflow > 0)
	{
		RecycleOldest(false, TotalOverflow);
		const int32 RemOverflow = (GetActiveCount(Team) + NeededRobots + NeededGpus) - SkybridgeMaxActivePerTeam;
		if (RemOverflow > 0)
		{
			RecycleOldest(true, RemOverflow);
		}
	}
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

int32 AKWWaveManager::GetEnemyTowersDestroyed(uint8 Team) const
{
	return Team <= KWTeam::Blue ? EnemyTowersDestroyed[Team] : 0;
}

float AKWWaveManager::GetSkybridgeMinionScale(uint8 Team) const
{
	if (!bSkybridgeMode || Team > KWTeam::Blue)
	{
		return 1.f;
	}
	return FMath::Clamp(1.f + SkybridgeTowerSizeStep * (float)EnemyTowersDestroyed[Team], 1.f, SkybridgeMaxMinionScale);
}

int32 AKWWaveManager::GetSkybridgeWaveMultiplier(uint8 Team) const
{
	if (!bSkybridgeMode || Team > KWTeam::Blue)
	{
		return 1;
	}
	const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr;
	const int32 TeamKills = GS ? FMath::Max(0, GS->GetTeamScore(Team)) : 0;
	const int32 DoubleSteps = FMath::Clamp(TeamKills / SkybridgeKillsPerDouble, 0, SkybridgeMaxDoubleSteps);
	return 1 << DoubleSteps;
}

void AKWWaveManager::NotifyTeamKillCountChanged(uint8 Team, int32 NewTeamKills)
{
	if (!bSkybridgeMode || Team > KWTeam::Blue || NewTeamKills < SkybridgeKillsPerDouble)
	{
		return;
	}
	const int32 KillTier = FMath::Min(NewTeamKills / SkybridgeKillsPerDouble, SkybridgeMaxDoubleSteps);
	if (KillTier <= LastAnnouncedKillTier[Team])
	{
		return;
	}
	LastAnnouncedKillTier[Team] = KillTier;
	const int32 Mult = 1 << KillTier;
	const int32 NextRobots = FMath::Min(SkybridgeMaxRobotsPerWave, SkybridgeBaseRobotsPerWave * Mult);
	const int32 NextGpus = FMath::Min(SkybridgeMaxGpusPerWave, SkybridgeBaseGpusPerWave * Mult);
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		const FText Title = (KillTier >= SkybridgeMaxDoubleSteps)
			? FText::FromString(FString::Printf(TEXT("%s MAX MINION SURGE!"), *KWTeam::Name(Team).ToUpper()))
			: FText::FromString(FString::Printf(TEXT("%s MINION WAVE DOUBLED (%dx)!"), *KWTeam::Name(Team).ToUpper(), Mult));
		const FText Sub = FText::FromString(FString::Printf(
			TEXT("%d Kills reached — %s now spawns %d Robots + %d GPUs per wave!"),
			NewTeamKills, *KWTeam::Name(Team), NextRobots, NextGpus));
		GM->AnnounceObjective(TEXT("sky_minion_surge"), Title, Sub, KWTeam::Color(Team), Team, 8);
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWWaves: Skybridge kill surge Team=%s kills=%d tier=%d mult=%dx -> %d robots + %d GPUs/wave"),
		*KWTeam::Name(Team), NewTeamKills, KillTier, Mult, NextRobots, NextGpus);
}

void AKWWaveManager::NotifyEnemyTowerDestroyed(uint8 EmpoweringTeam, int32 DestroyedTowerTier)
{
	if (!bSkybridgeMode || EmpoweringTeam > KWTeam::Blue)
	{
		return;
	}
	EnemyTowersDestroyed[EmpoweringTeam]++;
	const int32 NewTier = EnemyTowersDestroyed[EmpoweringTeam];
	const float NewScale = GetSkybridgeMinionScale(EmpoweringTeam);

	int32 UpgradedAlive = 0;
	for (AKWMinion* M : Active)
	{
		if (M && !M->IsPooled() && !M->IsDead() && M->GetTeam() == EmpoweringTeam)
		{
			M->SetTowerEmpowerment(NewTier, NewScale, /*bPlayGrowVfx=*/true);
			++UpgradedAlive;
		}
	}
	UE_LOG(LogKachiWars, Display,
		TEXT("KWWaves: Skybridge enemy T%d tower destroyed -> %s minions empowered (towers=%d scale=%.2fx upgradedAlive=%d)"),
		DestroyedTowerTier, *KWTeam::Name(EmpoweringTeam), NewTier, NewScale, UpgradedAlive);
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
	NextWaveTime = Now + GetWaveInterval();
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
				NSLOCTEXT("KW", "MinionsSpawnedSub", "Waves now march down the Skybridge every 20 seconds"),
				KWColors::Hex(TEXT("00E5FF")), KWTeam::Red, 5);
		}
	}
	const bool bInitial = WaveCount == 0;
	const bool bClassicColiseum = !bThreeLaneMode && !bSkybridgeMode;
	const int32 Escalation = FMath::FloorToInt((Now - StartTime) / EscalationInterval);
	const int32 ClassicMinuteTier = FMath::Max(0, FMath::FloorToInt((Now - StartTime) / ClassicEscalationInterval));
	// Classic Coliseum: heavier minion clashes from Wave 1 (6 robots + 2 GPUs/team), escalating every 1 minute (+2 robots, +1 GPU per minute up to 14 + 6 = 20/team).
	const int32 DefaultRobots = bClassicColiseum
		? FMath::Min(ClassicMaxRobotsPerWave, 6 + ClassicMinuteTier * 2)
		: FMath::Min(7, 4 + Escalation);
	const int32 DefaultGpus = bClassicColiseum
		? FMath::Min(ClassicMaxGpusPerWave, 2 + ClassicMinuteTier)
		: (bInitial ? 1 : FMath::Min(4, 1 + WaveCount + Escalation / 2));
	const int32 TeamActiveCap = bSkybridgeMode
		? SkybridgeMaxActivePerTeam
		: (bClassicColiseum ? ClassicMaxActivePerTeam : MaxActivePerTeam);
	const int32 TeamGpuCap = bSkybridgeMode
		? SkybridgeMaxGpuPerTeam
		: (bClassicColiseum ? ClassicMaxGpuPerTeam : MaxGpuPerTeam);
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
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	for (uint8 Team = 0; Team < 2; ++Team)
	{
		const float Side = Team == KWTeam::Red ? -1.f : 1.f;
		// Skybridge ARAM: per-team wave count doubles every 5 team kills (1x -> 2x -> 4x -> max surge),
		// and minion size + stats scale up whenever that team destroys an enemy tower (1.0x -> 1.35x -> 1.70x).
		const int32 SkyMult = bSkybridgeMode ? GetSkybridgeWaveMultiplier(Team) : 1;
		const int32 Robots = bSkybridgeMode
			? FMath::Min(SkybridgeMaxRobotsPerWave, SkybridgeBaseRobotsPerWave * SkyMult)
			: DefaultRobots;
		const int32 Gpus = bSkybridgeMode
			? FMath::Min(SkybridgeMaxGpusPerWave, SkybridgeBaseGpusPerWave * SkyMult)
			: DefaultGpus;
		if (bSkybridgeMode)
		{
			EnsureSkybridgeWaveCapacity(Team, Robots, Gpus);
		}
		const int32 TeamTowerTier = bSkybridgeMode ? EnemyTowersDestroyed[Team] : 0;
		const float TeamScale = bSkybridgeMode ? GetSkybridgeMinionScale(Team) : 1.f;
		// Skybridge ARAM: Wave 1 spawns cleanly in front of Outer Towers (±17.5 m) at ±11.5 m, tight around Y = 0;
		// Classic Coliseum: Wave 1 spawns at ±20.5 m clear of central bunker hooks (±17.64 m) and base bulkheads (±31.0 m).
		const float BaseX = bInitial
			? (Side * KW_M(bSkybridgeMode ? 11.5f : 20.5f))
			: (Team == KWTeam::Red ? RedSpawnX : BlueSpawnX);
		const float GoalX = Team == KWTeam::Red ? RedGoalX : BlueGoalX;
		static const float SkyInitRowZ[8] = { -2.4f, -1.6f, -0.8f, 0.0f, 0.8f, 1.6f, 2.4f, -3.2f };
		static const float SkyRowZ[8] = { -4.2f, -3.0f, -1.8f, -0.6f, 0.6f, 1.8f, 3.0f, 4.2f };
		static const float SkyGpuRowZ[6] = { -1.8f, 1.8f, -3.4f, 3.4f, -0.6f, 0.6f };
		const float LaneYScale = bSkybridgeMode ? 0.4f : 0.5f;
		const float RobotGroundOffset = bSkybridgeMode ? ((MinionHeight * 0.5f) * TeamScale + 12.f) : 100.f;
		const float GpuGroundOffset = bSkybridgeMode ? ((GpuHeight * 0.5f) * TeamScale + 14.f) : 110.f;
		const float SkyRankSpacing = 145.f * FMath::Lerp(1.f, TeamScale, 0.45f);
		for (int32 i = 0; i < Robots; ++i)
		{
			if (GetActiveCount(Team) >= TeamActiveCap)
			{
				break;
			}
			const float RowVal = bSkybridgeMode
				? (bInitial ? SkyInitRowZ[i % 8] : SkyRowZ[i % 8])
				: RowZ[i % 7];
			const float Y = KW_M(RowVal);
			const int32 RankDepth = bSkybridgeMode ? (i / 8) : (bClassicColiseum ? (i / 7) : 0);
			const float X = bSkybridgeMode
				? (BaseX + Side * ((i % 2) * 75.f + RankDepth * SkyRankSpacing))
				: (BaseX + Side * ((i % 2) * 90.f + RankDepth * 155.f));
			if (AKWMinion* M = Acquire(false))
			{
				M->Activate(Team, GroundSpawnAt(X, Y, RobotGroundOffset), Y * LaneYScale, GoalX, WaveCount, TeamTowerTier, TeamScale);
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
				: (bSkybridgeMode
					? (Gpus == 1 ? 0.f : KW_M(SkyGpuRowZ[g % 6]))
					: (bInitial ? 0.f : KW_M(GpuRowZ[g % 4])));
			const float GpuFrontOffset = bClassicColiseum
				? (250.f + ((Robots - 1) / 7) * 155.f)
				: (bSkybridgeMode
					? ((bInitial ? 180.f : 210.f) + ((FMath::Max(1, Robots) - 1) / 8) * SkyRankSpacing * 0.65f)
					: 240.f);
			const float X = bSkybridgeMode
				? (BaseX + Side * (GpuFrontOffset + (g / 3) * 180.f))
				: (BaseX + Side * (GpuFrontOffset + (g / 2) * 220.f));
			if (AKWMinion* M = Acquire(true))
			{
				M->Activate(Team, GroundSpawnAt(X, Y, GpuGroundOffset), Y * LaneYScale, GoalX, WaveCount, TeamTowerTier, TeamScale);
			}
		}
		if (bSkybridgeMode)
		{
			UE_LOG(LogKachiWars, Display,
				TEXT("KWWaves: Skybridge wave %d Team=%s kills=%d mult=%dx (%d robots + %d GPUs) towers=%d scale=%.2fx active=%d"),
				WaveCount, *KWTeam::Name(Team), GS ? GS->GetTeamScore(Team) : 0, SkyMult, Robots, Gpus, TeamTowerTier, TeamScale, GetActiveCount(Team));
		}
	}
	if (bClassicColiseum)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWWaves: Classic Coliseum wave %d (min %d): %d robots + %d GPUs per team (active R=%d B=%d)"),
			WaveCount, ClassicMinuteTier, DefaultRobots, DefaultGpus, GetActiveCount(KWTeam::Red), GetActiveCount(KWTeam::Blue));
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
