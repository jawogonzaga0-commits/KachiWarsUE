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
	constexpr float MeleeRange = 255.f;
	constexpr float RangedCreepRange = 580.f;
	constexpr float SiegeCreepRange = 620.f;
	constexpr float MinionAggro = 1050.f;
	constexpr float HeroLaneLeash = 1200.f; // minions only go for heroes this close to their own lane path
	constexpr float MinionHeight = 170.f;
	constexpr float GpuLaserRange = 760.f;
	constexpr float GpuAggro = 1200.f;
	constexpr float GpuHeight = 185.f;
	constexpr float GpuLaserCooldown = 4.2f;
	constexpr float GpuLaserCharge = 0.45f;
	const TCHAR* RobotFolder = TEXT("/Game/KachiWars/Characters/MinionRobot");
	const TCHAR* GpuFolder = TEXT("/Game/KachiWars/Characters/GpuMonster");

	float PointToSegmentDist2D(const FVector& P, const FVector& A, const FVector& B)
	{
		const FVector2D P2(P.X, P.Y);
		const FVector2D A2(A.X, A.Y);
		const FVector2D B2(B.X, B.Y);
		const FVector2D AB = B2 - A2;
		const float LenSq = AB.SizeSquared();
		if (LenSq <= KINDA_SMALL_NUMBER)
		{
			return FVector2D::Distance(P2, A2);
		}
		const float T = FMath::Clamp(FVector2D::DotProduct(P2 - A2, AB) / LenSq, 0.f, 1.f);
		return FVector2D::Distance(P2, A2 + AB * T);
	}
}

AKWMinion::AKWMinion()
{
	Kind = EKWUnitKind::Minion;
	SetNetUpdateFrequency(12.f);
	SetMinNetUpdateFrequency(2.f);
	NetPriority = 1.0f;
	RingRadiusCm = 48.f;
	DisplayName = NSLOCTEXT("KW", "RobotMinion", "Melee Robot Creep");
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
	DOREPLIFETIME(AKWMinion, MinionRole);
	DOREPLIFETIME(AKWMinion, CreepTier);
	DOREPLIFETIME(AKWMinion, RepMinionScale);
	DOREPLIFETIME(AKWMinion, TowerEmpowerTier);
}

float AKWMinion::GetGoldBounty() const
{
	float Base = 220.f;
	switch (MinionRole)
	{
	case EKWMinionRole::Flagbearer: Base = 320.f; break;
	case EKWMinionRole::Ranged:     Base = 260.f; break;
	case EKWMinionRole::Siege:      Base = 480.f; break;
	default:                        Base = bGpuMonster ? 480.f : 220.f; break;
	}
	if (CreepTier == EKWCreepTier::Super) { Base *= 0.85f; }
	else if (CreepTier == EKWCreepTier::Mega) { Base *= 0.70f; }
	return Base;
}

float AKWMinion::GetXpBounty() const
{
	float Base = 120.f;
	switch (MinionRole)
	{
	case EKWMinionRole::Flagbearer: Base = 175.f; break;
	case EKWMinionRole::Ranged:     Base = 160.f; break;
	case EKWMinionRole::Siege:      Base = 260.f; break;
	default:                        Base = bGpuMonster ? 260.f : 120.f; break;
	}
	if (CreepTier == EKWCreepTier::Super) { Base *= 0.85f; }
	else if (CreepTier == EKWCreepTier::Mega) { Base *= 0.70f; }
	return Base;
}

float AKWMinion::GetFlagbearerAuraGoldBounty() const
{
	if (MinionRole != EKWMinionRole::Flagbearer)
	{
		return 0.f;
	}
	if (CreepTier == EKWCreepTier::Mega)  { return 420.f; }
	if (CreepTier == EKWCreepTier::Super) { return 350.f; }
	return 280.f;
}

void AKWMinion::BeginPlay()
{
	Super::BeginPlay();
	if (bGpuMonster || MinionRole == EKWMinionRole::Siege)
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
			ApplyRoleAndTierStats(false);
		}
	}
	ApplyRoleVisualTint();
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
	ApplyRoleVisualTint();
	if (!FMath::IsNearlyEqual(RepMinionScale, 1.f))
	{
		ApplyMinionScale(RepMinionScale, false);
	}
	UpdateEmpoweredDisplayName();
}

void AKWMinion::OnRep_MinionRole()
{
	if (MinionRole == EKWMinionRole::Siege && !bGpuMonster)
	{
		bGpuMonster = true;
		ApplyGpuMonsterVisuals();
	}
	ApplyRoleVisualTint();
	UpdateEmpoweredDisplayName();
}

void AKWMinion::OnRep_CreepTier()
{
	ApplyRoleVisualTint();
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

void AKWMinion::ApplyRoleVisualTint()
{
	if (MinionRole == EKWMinionRole::Siege || bGpuMonster)
	{
		ApplyTint(TeamId == KWTeam::Red ? KWColors::Hex(TEXT("FF5A1F")) : KWColors::Hex(TEXT("00E5FF")));
		return;
	}
	if (MinionRole == EKWMinionRole::Flagbearer)
	{
		// Distinct warm gold-crimson (Red) or gold-cyan (Blue) banner highlight for Flagbearers.
		ApplyTint(TeamId == KWTeam::Red ? KWColors::Hex(TEXT("F59E0B")) : KWColors::Hex(TEXT("38F2FF")));
		return;
	}
	if (MinionRole == EKWMinionRole::Ranged)
	{
		ApplyTint(TeamId == KWTeam::Red ? KWColors::Hex(TEXT("FB7185")) : KWColors::Hex(TEXT("60A5FA")));
		return;
	}
	ApplyTint(KWTeam::Color(TeamId));
}

void AKWMinion::UpdateEmpoweredDisplayName()
{
	const bool bMega = CreepTier == EKWCreepTier::Mega || TowerEmpowerTier >= 2;
	const bool bSuper = !bMega && (CreepTier == EKWCreepTier::Super || TowerEmpowerTier == 1);
	const TCHAR* Prefix = bMega ? TEXT("Mega ") : (bSuper ? TEXT("Super ") : TEXT(""));
	const TCHAR* RoleLabel = TEXT("Melee Creep");
	switch (MinionRole)
	{
	case EKWMinionRole::Flagbearer: RoleLabel = TEXT("Flagbearer"); break;
	case EKWMinionRole::Ranged:     RoleLabel = TEXT("Ranged Creep"); break;
	case EKWMinionRole::Siege:      RoleLabel = TEXT("Siege GPU"); break;
	default:                        RoleLabel = bGpuMonster ? TEXT("Siege GPU") : TEXT("Melee Creep"); break;
	}
	DisplayName = FText::FromString(FString::Printf(TEXT("%s%s"), Prefix, RoleLabel));
}

void AKWMinion::ApplyMinionScale(float NewScale, bool bAdjustGroundZ)
{
	const float ClampedScale = FMath::Clamp(NewScale, 0.85f, 2.f);
	const float OldScale = FMath::Max(0.1f, GetActorScale3D().Z);
	SetActorScale3D(FVector(ClampedScale));
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		const float BaseAvoidRadius = (MinionRole == EKWMinionRole::Siege || bGpuMonster) ? 180.f : 140.f;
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

void AKWMinion::ApplyRoleAndTierStats(bool bPreserveHealthDelta)
{
	if (!HasAuthority() || !AbilitySystem)
	{
		return;
	}
	const int32 Upgrades = FMath::Clamp(StatUpgradeCount, 0, AKWWaveManager::MaxStatUpgradeCount);
	float BaseHp = 550.f;
	float BaseAtk = 24.f;
	float BaseArmor = 2.f;
	float BaseMR = 0.25f;
	float AttackRange = MeleeRange;
	float AttackInt = 1.29f;
	BaseMoveSpeed = 415.f;

	switch (MinionRole)
	{
	case EKWMinionRole::Flagbearer:
		// Tanky frontline banner creep: +25% HP, +4 ARM, 40% Magic Resist (resists AoE wipe & keeps Backdoor Protection disabled).
		BaseHp = 690.f + 42.f * (float)Upgrades;
		BaseAtk = 26.f + 3.f * (float)Upgrades;
		BaseArmor = 4.f;
		BaseMR = 0.40f;
		AttackRange = MeleeRange;
		AttackInt = 1.25f;
		BaseMoveSpeed = 415.f;
		break;
	case EKWMinionRole::Ranged:
		// Higher-DPS squishy backline shooter spaced behind melee frontline so AoE doesn't delete both.
		BaseHp = 340.f + 36.f * (float)Upgrades;
		BaseAtk = 30.f + 4.f * (float)Upgrades;
		BaseArmor = 0.f;
		BaseMR = 0.25f;
		AttackRange = RangedCreepRange;
		AttackInt = 1.22f;
		BaseMoveSpeed = 415.f;
		break;
	case EKWMinionRole::Siege:
		// Heavy anti-structure Siege GPU: 80% Magic Resist (Dota 2 Siege rule) + 2.5x Siege damage to Towers & Core.
		BaseHp = 1050.f + 60.f * (float)Upgrades;
		BaseAtk = 58.f + 5.f * (float)Upgrades;
		BaseArmor = 8.f;
		BaseMR = 0.80f;
		AttackRange = SiegeCreepRange;
		AttackInt = 1.48f;
		BaseMoveSpeed = 375.f;
		break;
	case EKWMinionRole::Melee:
	default:
		BaseHp = 550.f + 36.f * (float)Upgrades;
		BaseAtk = 24.f + 3.f * (float)Upgrades;
		BaseArmor = 2.f;
		BaseMR = 0.25f;
		AttackRange = MeleeRange;
		AttackInt = 1.29f;
		BaseMoveSpeed = 415.f;
		break;
	}

	// Super / Mega Barracks tier + Skybridge Tower Empowerment (harmonized without runaway multiplication).
	float TierHpMult = 1.f;
	float TierAtkMult = 1.f;
	float BonusArmor = 0.f;
	if (CreepTier == EKWCreepTier::Mega)
	{
		TierHpMult = 2.00f;
		TierAtkMult = 1.85f;
		BonusArmor = 8.f;
	}
	else if (CreepTier == EKWCreepTier::Super)
	{
		TierHpMult = 1.45f;
		TierAtkMult = 1.40f;
		BonusArmor = 4.f;
	}
	const float TowerHpMult = 1.f + 0.35f * (float)FMath::Max(0, TowerEmpowerTier);
	const float TowerAtkMult = 1.f + 0.30f * (float)FMath::Max(0, TowerEmpowerTier);
	const float FinalHp = BaseHp * FMath::Max(TierHpMult, TowerHpMult);
	const float FinalAtk = BaseAtk * FMath::Max(TierAtkMult, TowerAtkMult);

	const float OldMaxHp = FMath::Max(1.f, GetMaxHealth());
	const float OldHp = GetHealth();

	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), FinalHp);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), FinalAtk);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), BaseArmor + BonusArmor);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), BaseMR);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), BaseMoveSpeed * (1.f - OffLaneSlowPct));
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackRangeAttribute(), AttackRange);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackIntervalAttribute(), AttackInt);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetCritChanceAttribute(), 0.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = BaseMoveSpeed * (1.f - OffLaneSlowPct) * GetSlowMultiplier();
	}

	if (bPreserveHealthDelta)
	{
		const float BonusHp = FMath::Max(0.f, FinalHp - OldMaxHp);
		SetHealth(FMath::Clamp(OldHp + BonusHp, 1.f, FinalHp));
	}
	else
	{
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), FinalHp);
		SyncReplicatedVitals();
	}
}

void AKWMinion::SetTowerEmpowerment(int32 InTowerTier, float InScale, bool bPlayGrowVfx, EKWCreepTier InCreepTier)
{
	TowerEmpowerTier = FMath::Max(0, InTowerTier);
	if (InCreepTier > CreepTier)
	{
		CreepTier = InCreepTier;
	}
	float RoleBaseScale = 1.f;
	if (MinionRole == EKWMinionRole::Flagbearer) { RoleBaseScale = 1.12f; }
	else if (MinionRole == EKWMinionRole::Ranged) { RoleBaseScale = 0.94f; }
	const float TierMinScale = (CreepTier == EKWCreepTier::Mega) ? 1.35f : (CreepTier == EKWCreepTier::Super ? 1.18f : 1.f);
	RepMinionScale = FMath::Clamp(FMath::Max(InScale, TierMinScale) * RoleBaseScale, 0.85f, 2.f);
	const bool bLiveUpgrade = !bPooled && !bDead;
	ApplyMinionScale(RepMinionScale, bLiveUpgrade);
	ApplyRoleVisualTint();
	UpdateEmpoweredDisplayName();

	if (HasAuthority())
	{
		ApplyRoleAndTierStats(bLiveUpgrade);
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
	DisplayName = NSLOCTEXT("KW", "GpuMonsterMinion", "Siege GPU");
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
	MinionRole = EKWMinionRole::Siege;
	ApplyGpuMonsterVisuals();
	ApplyRoleAndTierStats(false);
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

void AKWMinion::Activate(uint8 InTeam, const FVector& Location, float InLaneY, float InGoalX, int32 WaveIndex,
	int32 InTowerEmpowerTier, float InMinionScale,
	EKWMinionRole InRole, EKWCreepTier InCreepTier, int32 InStatUpgradeCount, int32 InLaneIndex)
{
	if (HasAuthority())
	{
		SetNetDormancy(DORM_Awake);
	}
	bPooled = false;
	ActiveWaveIndex = WaveIndex;
	MinionRole = bGpuMonster ? EKWMinionRole::Siege : InRole;
	CreepTier = InCreepTier;
	StatUpgradeCount = FMath::Clamp(InStatUpgradeCount, 0, AKWWaveManager::MaxStatUpgradeCount);
	AssignedLaneIndex = FMath::Clamp(InLaneIndex, 0, 2);
	TowerEmpowerTier = FMath::Max(0, InTowerEmpowerTier);
	OffLaneSeconds = 0.f;
	OffLaneSlowPct = 0.f;
	NextAuraTickTime = 0.0;

	float RoleBaseScale = 1.f;
	if (MinionRole == EKWMinionRole::Flagbearer) { RoleBaseScale = 1.12f; }
	else if (MinionRole == EKWMinionRole::Ranged) { RoleBaseScale = 0.94f; }
	const float TierMinScale = (CreepTier == EKWCreepTier::Mega) ? 1.35f : (CreepTier == EKWCreepTier::Super ? 1.18f : 1.f);
	RepMinionScale = FMath::Clamp(FMath::Max(InMinionScale, TierMinScale) * RoleBaseScale, 0.85f, 2.f);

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
	ApplyRoleVisualTint();
	UpdateEmpoweredDisplayName();
	ApplyRoleAndTierStats(false);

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
	CreepTier = EKWCreepTier::Normal;
	StatUpgradeCount = 0;
	OffLaneSeconds = 0.f;
	OffLaneSlowPct = 0.f;
	if (!bGpuMonster)
	{
		MinionRole = EKWMinionRole::Melee;
	}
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
	// Possession makes the AI controller the actor's owner, so the pool link is kept in PoolManager.
	AKWWaveManager* Mgr = PoolManager.Get();
	if (!Mgr)
	{
		Mgr = Cast<AKWWaveManager>(GetOwner());
	}
	if (Mgr)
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
		const FLinearColor DeathCol = (MinionRole == EKWMinionRole::Flagbearer) ? KWColors::Hex(TEXT("FACC15")) : KWTeam::Color(TeamId);
		Events->SpawnVfx(TEXT("NS_Death"), GetFeetLocation(), FRotator::ZeroRotator, DeathCol, bGpuMonster ? 0.9f : (MinionRole == EKWMinionRole::Flagbearer ? 0.85f : 0.6f), 100.f);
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

float AKWMinion::ComputeDistanceFromLanePath(const FVector& Loc) const
{
	if (Waypoints.Num() >= 2)
	{
		float Best = BIG_NUMBER;
		for (int32 i = 0; i + 1 < Waypoints.Num(); ++i)
		{
			const float D = PointToSegmentDist2D(Loc, Waypoints[i], Waypoints[i + 1]);
			if (D < Best)
			{
				Best = D;
			}
		}
		return Best;
	}
	return FMath::Abs((float)Loc.Y - LaneY);
}

void AKWMinion::TickOffLaneSlow(float Dt)
{
	const float DistOff = ComputeDistanceFromLanePath(GetActorLocation());
	if (DistOff > OffLaneThresholdCm)
	{
		OffLaneSeconds = FMath::Min(OffLaneSlowRampSec, OffLaneSeconds + Dt);
	}
	else if (OffLaneSeconds > 0.f)
	{
		OffLaneSeconds = FMath::Max(0.f, OffLaneSeconds - Dt * 2.5f);
	}
	const float NewSlow = OffLaneSlowMaxPct * (OffLaneSeconds / OffLaneSlowRampSec);
	if (!FMath::IsNearlyEqual(NewSlow, OffLaneSlowPct, 0.005f))
	{
		OffLaneSlowPct = NewSlow;
		const float EffectiveSpeed = BaseMoveSpeed * (1.f - OffLaneSlowPct);
		if (AbilitySystem)
		{
			AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), EffectiveSpeed);
		}
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->MaxWalkSpeed = EffectiveSpeed * GetSlowMultiplier();
		}
	}
	// If pulled very far off-lane for the full 10 s ramp while chasing a hero, break the kite leash and return to lane.
	if (OffLaneSeconds >= OffLaneSlowRampSec && DistOff > 1550.f)
	{
		if (AKWUnitBase* T = Target.Get(); T && T->IsHero())
		{
			Target = nullptr;
		}
	}
}

void AKWMinion::TickFlagbearerAura(double Now)
{
	if (MinionRole != EKWMinionRole::Flagbearer || !HasAuthority() || Now < NextAuraTickTime)
	{
		return;
	}
	NextAuraTickTime = Now + 0.5;
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}
	const float TierMult = (CreepTier == EKWCreepTier::Mega) ? 2.0f : (CreepTier == EKWCreepTier::Super ? 1.5f : 1.f);
	const float HealAmt = FlagbearerBaseRegenPerSec * TierMult * 0.5f;
	const float AuraRSq = FlagbearerAuraRadiusCm * FlagbearerAuraRadiusCm;
	const FVector MyLoc = GetActorLocation();
	for (AKWUnitBase* U : Events->GetUnits())
	{
		if (!U || U->GetTeam() != TeamId || !U->IsTargetable())
		{
			continue;
		}
		const EKWUnitKind K = U->GetKind();
		if (K != EKWUnitKind::Minion && K != EKWUnitKind::Hero)
		{
			continue;
		}
		if (U->GetHealth() < U->GetMaxHealth() && FVector::DistSquared2D(MyLoc, U->GetActorLocation()) <= AuraRSq)
		{
			U->Heal(HealAmt, this, false);
		}
	}
}

void AKWMinion::Think(double Now)
{
	if (bPooled || bDead)
	{
		return;
	}
	// Tick Flagbearer health-regen aura & off-lane wanderer slow (25% over 10 s) on every 0.2 s think step.
	TickFlagbearerAura(Now);
	TickOffLaneSlow(0.2f);

	if (IsStunned() || IsInForcedMove() || Now < AttackLockUntil)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}
	const FVector Loc = GetActorLocation();
	const bool bSiege = (MinionRole == EKWMinionRole::Siege || bGpuMonster);
	const bool bRanged = (MinionRole == EKWMinionRole::Ranged);
	const float AggroR = bSiege ? GpuAggro : MinionAggro;
	const float AttackR = bSiege ? SiegeCreepRange : (bRanged ? RangedCreepRange : MeleeRange);
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	auto FindHeroNearLane = [&]() -> AKWUnitBase*
	{
		AKWUnitBase* Best = nullptr;
		float BestD = AggroR;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			if (!U || !U->IsHero() || U->GetTeam() == TeamId || !U->IsTargetable() || (Fow && !Fow->IsUnitVisibleToTeam(U, TeamId)))
			{
				continue;
			}
			const float D = DistanceTo2D(U);
			if (D < BestD && ComputeDistanceFromLanePath(U->GetActorLocation()) <= HeroLaneLeash)
			{
				BestD = D;
				Best = U;
			}
		}
		return Best;
	};
	AKWUnitBase* T = Target.Get();
	if (T && (!T->IsTargetable() || DistanceTo2D(T) > AggroR * 1.5f || (Fow && !Fow->IsUnitVisibleToTeam(T, TeamId))))
	{
		T = nullptr;
	}
	// Lane priority: enemy minions > enemy heroes > towers / buildings. With no enemy minion around the wave turns on any
	// enemy hero near its lane (players and bots alike); siege creeps keep hitting structures first.
	const bool bLockedStructure = bSiege && T && T->GetKind() == EKWUnitKind::Structure;
	if (T && !bLockedStructure && T->GetKind() != EKWUnitKind::Minion)
	{
		if (AKWUnitBase* EnemyMinion = Events->FindNearestEnemy(TeamId, Loc, AggroR, EKWUnitKind::Minion))
		{
			T = EnemyMinion;
		}
		else if (T->IsHero())
		{
			if (ComputeDistanceFromLanePath(T->GetActorLocation()) > HeroLaneLeash * 1.25f)
			{
				T = nullptr; // kited off the lane: go back to marching
			}
		}
		else if (AKWUnitBase* EnemyHero = FindHeroNearLane())
		{
			T = EnemyHero;
		}
		Target = T;
	}
	if (!T)
	{
		// Siege creeps prioritize enemy Towers / Core inside aggro range to break stalemates!
		if (bSiege)
		{
			T = Events->FindNearestEnemy(TeamId, Loc, AggroR, EKWUnitKind::Structure);
		}
		if (!T)
		{
			T = Events->FindNearestEnemy(TeamId, Loc, AggroR, EKWUnitKind::Minion);
		}
		if (!T)
		{
			T = FindHeroNearLane();
		}
		if (!T)
		{
			T = Events->FindNearestEnemy(TeamId, Loc, AggroR, EKWUnitKind::Structure);
		}
		Target = T;
	}

	if (T)
	{
		const float EdgeDist = EdgeDistanceTo(T);
		// Siege GPU Monster: mouth laser beam attack at range when off cooldown.
		if (bGpuMonster && EdgeDist <= GpuLaserRange && Now >= NextLaserTime)
		{
			StartLaserAttack(T, Now);
			return;
		}
		if (EdgeDist <= AttackR)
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
				float HitDelay = bRanged ? 0.22f : 0.3f;
				if (M && PlayUnitMontage(M))
				{
					UAnimInstance* Anim = GetMesh()->GetAnimInstance();
					if (Anim && NotifyBoundAnim.Get() != Anim)
					{
						Anim->OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &AKWMinion::HandleMontageNotify);
						NotifyBoundAnim = Anim;
					}
					HitDelay = bRanged ? 0.35f : 0.7f;
				}
				else
				{
					PlayFallbackAnim(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"), 1.3f);
				}
				PendingHitTarget = T;
				GetWorldTimerManager().SetTimer(HitTimer, this, &AKWMinion::PerformHit, HitDelay, false);
				NextAttackTime = Now + (bSiege ? FMath::FRandRange(1.38f, 1.58f) : (bRanged ? FMath::FRandRange(1.12f, 1.32f) : FMath::FRandRange(1.18f, 1.40f)));
				AttackLockUntil = Now + (bSiege ? 0.58f : (bRanged ? 0.45f : 0.72f));
			}
		}
		else
		{
			MoveTowards(T->GetActorLocation(), FMath::Max(40.f, AttackR * 0.85f + GetUnitRadius() + T->GetUnitRadius()));
		}
		return;
	}

	// 3-lane waypoint march (Top / Mid / Bot on L_Arena_3Lane) or straight horizontal march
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
			// Siege role: deal Siege damage (2.5x vs Structures!) so Siege GPU breaks brawls and towers decisively.
			Spec.Type = (U->GetKind() == EKWUnitKind::Structure) ? EKWDamageType::Siege : EKWDamageType::Magical;
			UKWCombat::ApplyDamage(this, U, Spec);
			Events->SpawnVfx(TEXT("NS_HitImpact"), U->GetActorLocation() + FVector(0, 0, 20.f), Dir.Rotation(), BeamCol, 0.85f, 70.f);
			++HitCount;
		}
		UE_LOG(LogKachiWars, Log, TEXT("KWLaser: %s (team %d) fired Siege GPU laser len=%.0fcm hits=%d"), *GetName(), TeamId, BeamLen, HitCount);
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
	const bool bSiege = (MinionRole == EKWMinionRole::Siege || bGpuMonster);
	const bool bRanged = (MinionRole == EKWMinionRole::Ranged);
	const float MaxR = (bSiege ? SiegeCreepRange : (bRanged ? RangedCreepRange : MeleeRange)) + 140.f;
	if (bDead || bPooled || !T || !T->IsTargetable() || EdgeDistanceTo(T) > MaxR)
	{
		return;
	}
	FKWDamageSpec Spec;
	Spec.RawAmount = Attributes->GetAttackDamage();
	Spec.Type = bSiege ? EKWDamageType::Siege : EKWDamageType::Physical;
	Spec.bBasicAttack = true;
	UKWCombat::ApplyDamage(this, T, Spec);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FVector Muzzle = bSiege ? GetMouthLocation() : (GetActorLocation() + GetActorForwardVector() * 45.f + FVector(0.f, 0.f, 30.f));
		const FVector P = T->GetActorLocation() + FVector(0.f, 0.f, 20.f);
		if (bRanged || bSiege)
		{
			const FLinearColor ShotCol = bSiege
				? KWColors::Hex(TEXT("F59E0B"))
				: (TeamId == KWTeam::Red ? KWColors::Hex(TEXT("FB7185")) : KWColors::Hex(TEXT("60A5FA")));
			Events->SpawnVfx(TEXT("NS_MinionShot"), Muzzle, (P - Muzzle).Rotation(), ShotCol, bSiege ? 1.25f : 0.85f, 0.f, &P, 0.18f);
		}
		Events->SpawnVfx(TEXT("NS_HitImpact"), P, (P - GetActorLocation()).Rotation(), KWTeam::Color(TeamId), bSiege ? 0.80f : 0.5f, 60.f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------

AKWWaveManager::AKWWaveManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

int32 AKWWaveManager::LaneNameToIndex(FName LaneName)
{
	const FString S = LaneName.ToString();
	if (S.Contains(TEXT("Top"), ESearchCase::IgnoreCase)) { return 0; }
	if (S.Contains(TEXT("Bot"), ESearchCase::IgnoreCase)) { return 2; }
	return 1; // Mid / default
}

void AKWWaveManager::Configure(float InRedSpawnX, float InBlueSpawnX, float InRedGoalX, float InBlueGoalX, float InGroundZ)
{
	bThreeLaneMode = false;
	bSkybridgeMode = false;
	FirstWaveDelay = 0.f;
	for (int32 T = 0; T < 2; ++T)
	{
		EnemyTowersDestroyed[T] = 0;
		LastAnnouncedKillTier[T] = 0;
		bPendingBonusSiegeWave[T] = false;
		for (int32 L = 0; L < 3; ++L) { LaneCreepTier[T][L] = EKWCreepTier::Normal; }
	}
	RedSpawnX = InRedSpawnX;
	BlueSpawnX = InBlueSpawnX;
	RedGoalX = InRedGoalX;
	BlueGoalX = InBlueGoalX;
	GroundZ = InGroundZ;
	BeginPoolPrewarm();
}

void AKWWaveManager::ConfigureSkybridge(float InRedSpawnX, float InBlueSpawnX, float InRedGoalX, float InBlueGoalX, float InGroundZ)
{
	bThreeLaneMode = false;
	bSkybridgeMode = true;
	for (int32 T = 0; T < 2; ++T)
	{
		EnemyTowersDestroyed[T] = 0;
		LastAnnouncedKillTier[T] = 0;
		bPendingBonusSiegeWave[T] = false;
		for (int32 L = 0; L < 3; ++L) { LaneCreepTier[T][L] = EKWCreepTier::Normal; }
	}
	// Starting wave spawns at 0:00 (override with -KWMinionDelay=N if a countdown is desired).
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
	BeginPoolPrewarm();
}

void AKWWaveManager::ConfigureThreeLanes(const TArray<FVector>& TopPts, const TArray<FVector>& MidPts, const TArray<FVector>& BotPts, float InGroundZ)
{
	bThreeLaneMode = true;
	bSkybridgeMode = false;
	FirstWaveDelay = 0.f;
	for (int32 T = 0; T < 2; ++T)
	{
		EnemyTowersDestroyed[T] = 0;
		LastAnnouncedKillTier[T] = 0;
		bPendingBonusSiegeWave[T] = false;
		for (int32 L = 0; L < 3; ++L) { LaneCreepTier[T][L] = EKWCreepTier::Normal; }
	}
	ThreeLanes[0] = TopPts;
	ThreeLanes[1] = MidPts;
	ThreeLanes[2] = BotPts;
	GroundZ = InGroundZ;
	BeginPoolPrewarm();
}

FKWWaveComposition AKWWaveManager::ComputeWaveComposition(uint8 Team, int32 LaneIndex, double ElapsedSec, int32 ZeroBasedWaveIndex) const
{
	FKWWaveComposition Out;
	const int32 WaveNum = FMath::Max(1, ZeroBasedWaveIndex + 1); // 1-based: 0:00=1, 2:00=5, 5:00=11
	const double SafeElapsed = FMath::Max(0.0, ElapsedSec);

	// Effective match minutes for Wave Size Scaling table:
	// - Standard 3-Lane: exact Dota 2 match clock.
	// - 1-Lane Brawls (Skybridge / Classic): accelerate table with structure kills (+15 min/tower) or team kills (+5 min per 5 kills on Classic)
	//   so brawls escalate cleanly without waiting 15:00 for +1 melee.
	double EffMinutes = SafeElapsed / 60.0;
	if (!bThreeLaneMode && Team <= KWTeam::Blue)
	{
		EffMinutes += (double)EnemyTowersDestroyed[Team] * 15.0;
		if (!bSkybridgeMode)
		{
			const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr;
			const int32 TeamKills = GS ? FMath::Max(0, GS->GetTeamScore(Team)) : 0;
			EffMinutes += (double)(TeamKills / 5) * 5.0;
		}
	}

	// Exact Wave Size Scaling Table:
	// 0:00 (3M/1R/0S), 5:00 (3/1/1), 15:00 (4/1/1), 30:00 (5/1/1), 35:00 (5/1/2), 40:00 (5/2/2), 45:00+ (6/2/2)
	int32 TotalMelee = 3;
	int32 Ranged = 1;
	int32 SiegePerSiegeWave = 0;

	if (EffMinutes >= 45.0)
	{
		TotalMelee = 6; Ranged = 2; SiegePerSiegeWave = 2;
	}
	else if (EffMinutes >= 40.0)
	{
		TotalMelee = 5; Ranged = 2; SiegePerSiegeWave = 2;
	}
	else if (EffMinutes >= 35.0)
	{
		TotalMelee = 5; Ranged = 1; SiegePerSiegeWave = 2;
	}
	else if (EffMinutes >= 30.0)
	{
		TotalMelee = 5; Ranged = 1; SiegePerSiegeWave = 1;
	}
	else if (EffMinutes >= 15.0)
	{
		TotalMelee = 4; Ranged = 1; SiegePerSiegeWave = 1;
	}
	else if (EffMinutes >= 5.0)
	{
		TotalMelee = 3; Ranged = 1; SiegePerSiegeWave = 1;
	}

	// Flagbearer timing: first spawns at 2:00 (wave 5), then every 2nd wave (every 1:00 on 30 s cadence),
	// replacing 1 melee creep so total melee count stays flat.
	const bool bFlagWave = (WaveNum >= 5) && (((WaveNum - 5) % 2) == 0);
	const int32 FlagCount = (bFlagWave && TotalMelee >= 1) ? 1 : 0;
	const int32 PlainMelee = TotalMelee - FlagCount;

	// Siege timing: first spawns at 5:00 (wave 11), then every 10th wave (every 5:00 on 30 s cadence) as an extra unit.
	// On 1-lane brawl maps, felling an enemy tower also queues an immediate Siege push wave!
	const bool bScheduledSiegeWave = (WaveNum >= 11) && (((WaveNum - 11) % 10) == 0);
	const bool bBonusSiege = (!bThreeLaneMode && Team <= KWTeam::Blue && bPendingBonusSiegeWave[Team]);
	int32 SiegeCount = 0;
	if (bScheduledSiegeWave || bBonusSiege)
	{
		SiegeCount = FMath::Max(1, SiegePerSiegeWave);
	}

	// Stat scaling: upgrade HP & ATK every 7:30 (450 s), up to 30 times.
	const int32 Upgrades = FMath::Clamp(FMath::FloorToInt((float)(SafeElapsed / (double)StatScalingIntervalSec)), 0, MaxStatUpgradeCount);

	Out.MeleeCount = PlainMelee;
	Out.FlagbearerCount = FlagCount;
	Out.RangedCount = Ranged;
	Out.SiegeCount = SiegeCount;
	Out.StatUpgradeCount = Upgrades;
	Out.CreepTier = GetLaneCreepTier(Team, LaneIndex);
	return Out;
}

void AKWWaveManager::StartWaves()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const int32 ReservePerTeam = bSkybridgeMode
		? SkybridgeMaxActivePerTeam
		: (bThreeLaneMode ? ThreeLaneMaxActivePerTeam : ClassicMaxActivePerTeam);
	Pool.Reserve(ReservePerTeam * 2);
	Active.Reserve(ReservePerTeam * 2);
	const float ActiveInterval = GetWaveInterval();
	if (FirstWaveDelay > 0.f && WaveCount == 0)
	{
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
#if !UE_BUILD_SHIPPING
		float TimeOffsetSec = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("KWMinionTimeOffsetSec="), TimeOffsetSec) && TimeOffsetSec > 0.f)
		{
			StartTime = Now - (double)TimeOffsetSec;
			WaveCount = FMath::Max(0, FMath::FloorToInt(TimeOffsetSec / ActiveInterval));
		}
#endif
		SpawnWave();
		NextWaveTime = GetWorld()->GetTimeSeconds() + ActiveInterval;
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AKWWaveManager::SpawnWave, ActiveInterval, true);
	}
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &AKWWaveManager::ThinkAll, 0.2f, true);
#if !UE_BUILD_SHIPPING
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

void AKWWaveManager::EnsureWaveCapacity(uint8 Team, int32 NeededRobots, int32 NeededSiege, int32 MaxActiveCap, int32 MaxSiegeCap)
{
	// Recycle only the oldest/lowest-HP surplus minions if the cap is reached so scheduled waves ALWAYS spawn on time.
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
			if (bGpuOnly && !M->IsGpuMonster()) { continue; }
			if (!bGpuOnly && M->IsGpuMonster()) { continue; }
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

	const int32 GpuOverflow = (GetActiveGpuCount(Team) + NeededSiege) - MaxSiegeCap;
	if (GpuOverflow > 0)
	{
		RecycleOldest(true, GpuOverflow);
	}
	const int32 TotalOverflow = (GetActiveCount(Team) + NeededRobots + NeededSiege) - MaxActiveCap;
	if (TotalOverflow > 0)
	{
		RecycleOldest(false, TotalOverflow);
		const int32 RemOverflow = (GetActiveCount(Team) + NeededRobots + NeededSiege) - MaxActiveCap;
		if (RemOverflow > 0)
		{
			RecycleOldest(true, RemOverflow);
		}
	}
}

void AKWWaveManager::BeginPoolPrewarm()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	bPrewarmDone = false;
	PrewarmStartSec = FPlatformTime::Seconds();
	GetWorldTimerManager().SetTimer(PrewarmTimer, this, &AKWWaveManager::PrewarmStep, 0.01f, true, 0.f);
}

AKWMinion* AKWWaveManager::SpawnPoolMinion(bool bGpu)
{
	FActorSpawnParameters P;
	P.Owner = this;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKWMinion* M = GetWorld()->SpawnActor<AKWMinion>(AKWMinion::StaticClass(), FVector(0, 0, -20000.f), FRotator::ZeroRotator, P);
	if (M)
	{
		M->SetPoolManager(this);
		if (bGpu)
		{
			M->InitAsGpuMonster();
			++OwnedGpuMinions;
		}
		else
		{
			++OwnedMinions;
		}
	}
	return M;
}

void AKWWaveManager::PrewarmStep()
{
	// Pool sizes are the per-team caps the wave code never exceeds (EnsureWaveCapacity recycles above them).
	const int32 MaxActive = bSkybridgeMode ? SkybridgeMaxActivePerTeam : (bThreeLaneMode ? ThreeLaneMaxActivePerTeam : ClassicMaxActivePerTeam);
	const int32 MaxGpu = bSkybridgeMode ? SkybridgeMaxGpuPerTeam : (bThreeLaneMode ? ThreeLaneMaxSiegePerTeam : ClassicMaxSiegePerTeam);
	// The timer can fire several times in one long frame (loading): keep it to one batch per rendered frame.
	if (LastPrewarmFrame == GFrameCounter)
	{
		return;
	}
	LastPrewarmFrame = GFrameCounter;
	for (int32 N = 0; N < PrewarmPerFrame; ++N)
	{
		const bool bGpu = OwnedMinions >= MaxActive * 2;
		if (bGpu && OwnedGpuMinions >= MaxGpu * 2)
		{
			GetWorldTimerManager().ClearTimer(PrewarmTimer);
			bPrewarmDone = true;
			UE_LOG(LogKachiWars, Display, TEXT("KWPool: minion pool ready, %d minions + %d siege in %.1fs"),
				OwnedMinions, OwnedGpuMinions, FPlatformTime::Seconds() - PrewarmStartSec);
			return;
		}
		if (AKWMinion* M = SpawnPoolMinion(bGpu))
		{
			// Same path as a minion that finished its life: hidden, no collision, no tick, dormant, back in its pool.
			M->ReturnToPool();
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
		// Safety net only: the pre-fill should have made every minion already. Seen in a log = pool sizes too small.
		if (bPrewarmDone)
		{
			UE_LOG(LogKachiWars, Warning, TEXT("KWPool: minion pool empty, spawning a %s minion mid-match (owned %d + %d siege)"),
				bGpu ? TEXT("siege") : TEXT("lane"), OwnedMinions, OwnedGpuMinions);
		}
		M = SpawnPoolMinion(bGpu);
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

EKWCreepTier AKWWaveManager::GetLaneCreepTier(uint8 Team, int32 LaneIndex) const
{
	if (Team > KWTeam::Blue)
	{
		return EKWCreepTier::Normal;
	}
	return LaneCreepTier[Team][FMath::Clamp(LaneIndex, 0, 2)];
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
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		const FText Title = (KillTier >= SkybridgeMaxDoubleSteps)
			? FText::FromString(FString::Printf(TEXT("%s MAX MINION SURGE!"), *KWTeam::Name(Team).ToUpper()))
			: FText::FromString(FString::Printf(TEXT("%s MINION WAVE DOUBLED (%dx)!"), *KWTeam::Name(Team).ToUpper(), Mult));
		const FText Sub = FText::FromString(FString::Printf(
			TEXT("%d Kills reached — %s waves now surge at %dx strength!"),
			NewTeamKills, *KWTeam::Name(Team), Mult));
		GM->AnnounceObjective(TEXT("sky_minion_surge"), Title, Sub, KWTeam::Color(Team), Team, 8);
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWWaves: Skybridge kill surge Team=%s kills=%d tier=%d mult=%dx"),
		*KWTeam::Name(Team), NewTeamKills, KillTier, Mult);
}

void AKWWaveManager::NotifyEnemyTowerDestroyed(uint8 EmpoweringTeam, int32 DestroyedTowerTier, FName DestroyedLaneId)
{
	if (EmpoweringTeam > KWTeam::Blue)
	{
		return;
	}
	EnemyTowersDestroyed[EmpoweringTeam]++;
	const int32 NewTowerCount = EnemyTowersDestroyed[EmpoweringTeam];
	const int32 LaneIdx = LaneNameToIndex(DestroyedLaneId);
	bool bBecameMega = false;
	bool bBecameSuper = false;

	if (bThreeLaneMode)
	{
		// Barracks payoff: destroying an enemy Tier 3 (High-Ground Barracks) tower upgrades that lane to Super Creeps;
		// destroying all 3 enemy Tier 3 Barracks towers upgrades ALL lanes to Mega Creeps!
		if (DestroyedTowerTier == 3)
		{
			if (LaneCreepTier[EmpoweringTeam][LaneIdx] == EKWCreepTier::Normal)
			{
				LaneCreepTier[EmpoweringTeam][LaneIdx] = EKWCreepTier::Super;
				bBecameSuper = true;
			}
			bool bAllThreeFallen = true;
			for (int32 L = 0; L < 3; ++L)
			{
				if (LaneCreepTier[EmpoweringTeam][L] == EKWCreepTier::Normal)
				{
					bAllThreeFallen = false;
					break;
				}
			}
			if (bAllThreeFallen)
			{
				for (int32 L = 0; L < 3; ++L)
				{
					LaneCreepTier[EmpoweringTeam][L] = EKWCreepTier::Mega;
				}
				bBecameMega = true;
				bBecameSuper = false;
			}
		}
	}
	else if (bSkybridgeMode)
	{
		// Single-lane brawl structure payoff: Tower 1 -> Super Creeps (+35% size), Tower 2 -> Mega Creeps (+70% size) + bonus Siege wave!
		bPendingBonusSiegeWave[EmpoweringTeam] = true;
		const EKWCreepTier NextTier = (NewTowerCount >= 2) ? EKWCreepTier::Mega : EKWCreepTier::Super;
		for (int32 L = 0; L < 3; ++L)
		{
			if (NextTier > LaneCreepTier[EmpoweringTeam][L])
			{
				if (NextTier == EKWCreepTier::Mega) { bBecameMega = true; }
				else { bBecameSuper = true; }
				LaneCreepTier[EmpoweringTeam][L] = NextTier;
			}
		}
	}

	const float NewScale = bSkybridgeMode
		? GetSkybridgeMinionScale(EmpoweringTeam)
		: (bBecameMega ? 1.35f : (bBecameSuper ? 1.18f : 1.f));
	int32 UpgradedAlive = 0;
	for (AKWMinion* M : Active)
	{
		if (!M || M->IsPooled() || M->IsDead() || M->GetTeam() != EmpoweringTeam)
		{
			continue;
		}
		if (bThreeLaneMode && !bBecameMega && (!bBecameSuper || M->GetAssignedLaneIndex() != LaneIdx))
		{
			continue;
		}
		const EKWCreepTier TargetTier = bThreeLaneMode
			? LaneCreepTier[EmpoweringTeam][M->GetAssignedLaneIndex()]
			: LaneCreepTier[EmpoweringTeam][1];
		M->SetTowerEmpowerment(bSkybridgeMode ? NewTowerCount : (int32)TargetTier, NewScale, /*bPlayGrowVfx=*/true, TargetTier);
		++UpgradedAlive;
	}

	if ((bBecameMega || bBecameSuper) && GetWorld())
	{
		if (AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
		{
			if (bBecameMega)
			{
				GM->AnnounceObjective(TEXT("mega_creeps"),
					FText::FromString(FString::Printf(TEXT("%s MEGA CREEPS UNLEASHED!"), *KWTeam::Name(EmpoweringTeam).ToUpper())),
					FText::FromString(TEXT("All enemy barracks fallen — every lane now spawns Mega Creeps!")),
					KWColors::Hex(TEXT("FACC15")), EmpoweringTeam, 10);
			}
			else
			{
				const FString LaneText = bThreeLaneMode ? FString::Printf(TEXT("%s Lane"), *DestroyedLaneId.ToString()) : TEXT("Skybridge");
				GM->AnnounceObjective(TEXT("super_creeps"),
					FText::FromString(FString::Printf(TEXT("%s SUPER CREEPS (%s)!"), *KWTeam::Name(EmpoweringTeam).ToUpper(), *LaneText.ToUpper())),
					FText::FromString(FString::Printf(TEXT("Enemy barracks broken — %s now spawns Super Creeps!"), *LaneText)),
					KWColors::Hex(TEXT("F59E0B")), EmpoweringTeam, 9);
			}
		}
	}

	UE_LOG(LogKachiWars, Display,
		TEXT("KWWaves: enemy T%d (%s) destroyed -> %s creeps empowered (towers=%d tier=%s scale=%.2fx upgradedAlive=%d)"),
		DestroyedTowerTier, *DestroyedLaneId.ToString(), *KWTeam::Name(EmpoweringTeam), NewTowerCount,
		bBecameMega ? TEXT("MEGA") : (bBecameSuper ? TEXT("SUPER") : TEXT("Normal")), NewScale, UpgradedAlive);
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
	const double ElapsedSec = FMath::Max(0.0, Now - StartTime);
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
				NSLOCTEXT("KW", "MinionsSpawnedSub", "Waves now march every 20 seconds"),
				KWColors::Hex(TEXT("00E5FF")), KWTeam::Red, 5);
		}
	}

	const bool bInitial = WaveCount == 0;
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

	// ==================== 3-LANE CYBER RIFT (Dota 2 Baseline: 30s cadence, 3M+1R -> Flagbearer@2:00 -> Siege@5:00 -> Super/Mega) ====================
	if (bThreeLaneMode)
	{
		for (uint8 Team = 0; Team < 2; ++Team)
		{
			// Pre-compute total needed across all 3 lanes so capacity recycling keeps every lane crisp.
			int32 TotalRobotsNeeded = 0;
			int32 TotalSiegeNeeded = 0;
			FKWWaveComposition LaneComp[3];
			for (int32 Lane = 0; Lane < 3; ++Lane)
			{
				LaneComp[Lane] = ComputeWaveComposition(Team, Lane, ElapsedSec, WaveCount);
				TotalRobotsNeeded += LaneComp[Lane].MeleeCount + LaneComp[Lane].FlagbearerCount + LaneComp[Lane].RangedCount;
				TotalSiegeNeeded += LaneComp[Lane].SiegeCount;
			}
			EnsureWaveCapacity(Team, TotalRobotsNeeded, TotalSiegeNeeded, ThreeLaneMaxActivePerTeam, ThreeLaneMaxSiegePerTeam);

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
				const FKWWaveComposition& Comp = LaneComp[Lane];

				// Front rank: Melee + Flagbearer fanned laterally so they engage cleanly without stacking.
				const int32 FrontCount = Comp.MeleeCount + Comp.FlagbearerCount;
				for (int32 i = 0; i < FrontCount; ++i)
				{
					if (GetActiveCount(Team) >= ThreeLaneMaxActivePerTeam) break;
					const bool bIsFlag = (Comp.FlagbearerCount > 0 && i == 0);
					const float LatOffset = (i - (FrontCount - 1) * 0.5f) * 145.f;
					const float DepthOffset = (i / 3) * -130.f;
					const FVector Pos = SpawnPt + Right * LatOffset + Fwd * DepthOffset;
					if (AKWMinion* M = Acquire(false))
					{
						M->Activate(Team, GroundSpawnAt(Pos.X, Pos.Y, 100.f), Pos.Y, Path.Last().X, WaveCount,
							(int32)Comp.CreepTier, 1.f,
							bIsFlag ? EKWMinionRole::Flagbearer : EKWMinionRole::Melee,
							Comp.CreepTier, Comp.StatUpgradeCount, Lane);
						M->SetLaneWaypoints(Path);
					}
				}
				// Back rank (staggered 380 cm behind frontline so single AoE spell cannot clump Melee + Ranged!).
				for (int32 r = 0; r < Comp.RangedCount; ++r)
				{
					if (GetActiveCount(Team) >= ThreeLaneMaxActivePerTeam) break;
					const float LatOffset = (r - (Comp.RangedCount - 1) * 0.5f) * 160.f;
					const FVector Pos = SpawnPt - Fwd * 380.f + Right * LatOffset;
					if (AKWMinion* M = Acquire(false))
					{
						M->Activate(Team, GroundSpawnAt(Pos.X, Pos.Y, 100.f), Pos.Y, Path.Last().X, WaveCount,
							(int32)Comp.CreepTier, 1.f, EKWMinionRole::Ranged,
							Comp.CreepTier, Comp.StatUpgradeCount, Lane);
						M->SetLaneWaypoints(Path);
					}
				}
				// Rear Siege rank (staggered 560 cm behind frontline; heavy 2.5x building damage + 80% MR!).
				for (int32 s = 0; s < Comp.SiegeCount; ++s)
				{
					if (GetActiveCount(Team) >= ThreeLaneMaxActivePerTeam || GetActiveGpuCount(Team) >= ThreeLaneMaxSiegePerTeam) break;
					const float LatOffset = (s - (Comp.SiegeCount - 1) * 0.5f) * 200.f;
					const FVector Pos = SpawnPt - Fwd * 560.f + Right * LatOffset;
					if (AKWMinion* M = Acquire(true))
					{
						M->Activate(Team, GroundSpawnAt(Pos.X, Pos.Y, 110.f), Pos.Y, Path.Last().X, WaveCount,
							(int32)Comp.CreepTier, 1.f, EKWMinionRole::Siege,
							Comp.CreepTier, Comp.StatUpgradeCount, Lane);
						M->SetLaneWaypoints(Path);
					}
				}
			}
			const FKWWaveComposition& MidC = LaneComp[1];
			UE_LOG(LogKachiWars, Display,
				TEXT("KWWaves: 3-Lane wave %d (t=%.0fs) Team=%s perLane=%dM+%dF+%dR+%dS upg=%d tier=%d active=%d"),
				WaveCount + 1, ElapsedSec, *KWTeam::Name(Team),
				MidC.MeleeCount, MidC.FlagbearerCount, MidC.RangedCount, MidC.SiegeCount,
				MidC.StatUpgradeCount, (int32)MidC.CreepTier, GetActiveCount(Team));
		}
		++WaveCount;
		return;
	}

	// ==================== 1-LANE BRAWLS (SKYBRIDGE ARAM & CLASSIC COLISEUM: 20s cadence, staggered anti-AoE formation) ====================
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	const int32 TeamActiveCap = bSkybridgeMode ? SkybridgeMaxActivePerTeam : ClassicMaxActivePerTeam;
	const int32 TeamSiegeCap = bSkybridgeMode ? SkybridgeMaxGpuPerTeam : ClassicMaxSiegePerTeam;
	for (uint8 Team = 0; Team < 2; ++Team)
	{
		const float Side = Team == KWTeam::Red ? -1.f : 1.f;
		const FKWWaveComposition BaseComp = ComputeWaveComposition(Team, 1, ElapsedSec, WaveCount);
		bPendingBonusSiegeWave[Team] = false;

		// Skybridge ARAM also keeps 5-kill wave doubling (1x -> 2x -> 4x) & tower-destruction physical size scaling.
		const int32 SkyMult = bSkybridgeMode ? GetSkybridgeWaveMultiplier(Team) : 1;
		const int32 MeleeCount = FMath::Min(SkybridgeMaxRobotsPerWave, BaseComp.MeleeCount * SkyMult);
		const int32 FlagCount = FMath::Min(2, BaseComp.FlagbearerCount * FMath::Min(2, SkyMult));
		const int32 RangedCount = FMath::Min(8, BaseComp.RangedCount * SkyMult);
		const int32 SiegeCount = FMath::Min(SkybridgeMaxGpusPerWave, BaseComp.SiegeCount * FMath::Min(2, SkyMult));
		const int32 TotalRobots = MeleeCount + FlagCount + RangedCount;

		EnsureWaveCapacity(Team, TotalRobots, SiegeCount, TeamActiveCap, TeamSiegeCap);

		const int32 TeamTowerTier = bSkybridgeMode ? EnemyTowersDestroyed[Team] : (int32)BaseComp.CreepTier;
		const float TeamScale = bSkybridgeMode ? GetSkybridgeMinionScale(Team) : 1.f;
		const float BaseX = bInitial
			? (Side * KW_M(bSkybridgeMode ? 11.5f : 20.5f))
			: (Team == KWTeam::Red ? RedSpawnX : BlueSpawnX);
		const float GoalX = Team == KWTeam::Red ? RedGoalX : BlueGoalX;
		const float LaneYScale = bSkybridgeMode ? 0.4f : 0.5f;
		const float RobotGroundOffset = bSkybridgeMode ? ((MinionHeight * 0.5f) * TeamScale + 12.f) : 100.f;
		const float SiegeGroundOffset = bSkybridgeMode ? ((GpuHeight * 0.5f) * TeamScale + 14.f) : 110.f;
		const float RankSpacing = 155.f * FMath::Lerp(1.f, TeamScale, 0.45f);

		// 1. Frontline Melee + Flagbearer (spaced across lane so AoE spells don't overlap whole wave)
		const int32 FrontCount = MeleeCount + FlagCount;
		for (int32 i = 0; i < FrontCount; ++i)
		{
			if (GetActiveCount(Team) >= TeamActiveCap) break;
			const bool bIsFlag = (i < FlagCount);
			const int32 Col = i % 4;
			const int32 Row = i / 4;
			const float Y = (Col - FMath::Min(FrontCount, 4) * 0.5f + 0.5f) * 185.f;
			// Note: Side = -1 for Red (marching +X), +1 for Blue (marching -X). Adding Side * Depth moves BEHIND the front rank!
			const float X = BaseX + Side * (Row * RankSpacing + (Col % 2) * 55.f);
			if (AKWMinion* M = Acquire(false))
			{
				M->Activate(Team, GroundSpawnAt(X, Y, RobotGroundOffset), Y * LaneYScale, GoalX, WaveCount,
					TeamTowerTier, TeamScale,
					bIsFlag ? EKWMinionRole::Flagbearer : EKWMinionRole::Melee,
					BaseComp.CreepTier, BaseComp.StatUpgradeCount, 1);
			}
		}

		// 2. Staggered Ranged Backline (380 cm behind Melee rank so single AoE cannot delete Melee + Ranged together!)
		const float FrontDepth = ((FMath::Max(1, FrontCount) - 1) / 4) * RankSpacing;
		for (int32 r = 0; r < RangedCount; ++r)
		{
			if (GetActiveCount(Team) >= TeamActiveCap) break;
			const int32 Col = r % 3;
			const int32 Row = r / 3;
			const float Y = (Col - FMath::Min(RangedCount, 3) * 0.5f + 0.5f) * 210.f;
			const float X = BaseX + Side * (FrontDepth + 380.f + Row * 165.f);
			if (AKWMinion* M = Acquire(false))
			{
				M->Activate(Team, GroundSpawnAt(X, Y, RobotGroundOffset), Y * LaneYScale, GoalX, WaveCount,
					TeamTowerTier, TeamScale, EKWMinionRole::Ranged,
					BaseComp.CreepTier, BaseComp.StatUpgradeCount, 1);
			}
		}

		// 3. Rear Siege GPU Unit(s) (560 cm behind frontline; 80% MR + 2.5x Siege building damage!)
		for (int32 s = 0; s < SiegeCount; ++s)
		{
			if (GetActiveCount(Team) >= TeamActiveCap || GetActiveGpuCount(Team) >= TeamSiegeCap) break;
			const float Y = (s - (SiegeCount - 1) * 0.5f) * 260.f;
			const float X = BaseX + Side * (FrontDepth + 560.f + (s / 2) * 200.f);
			if (AKWMinion* M = Acquire(true))
			{
				M->Activate(Team, GroundSpawnAt(X, Y, SiegeGroundOffset), Y * LaneYScale, GoalX, WaveCount,
					TeamTowerTier, TeamScale, EKWMinionRole::Siege,
					BaseComp.CreepTier, BaseComp.StatUpgradeCount, 1);
			}
		}

		UE_LOG(LogKachiWars, Display,
			TEXT("KWWaves: %s wave %d (t=%.0fs) Team=%s kills=%d mult=%dx (%dM+%dF+%dR+%dS) upg=%d tier=%d towers=%d scale=%.2fx active=%d"),
			bSkybridgeMode ? TEXT("Skybridge") : TEXT("Classic"),
			WaveCount + 1, ElapsedSec, *KWTeam::Name(Team), GS ? GS->GetTeamScore(Team) : 0, SkyMult,
			MeleeCount, FlagCount, RangedCount, SiegeCount,
			BaseComp.StatUpgradeCount, (int32)BaseComp.CreepTier, EnemyTowersDestroyed[Team], TeamScale, GetActiveCount(Team));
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
