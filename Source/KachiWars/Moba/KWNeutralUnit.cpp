#include "KWNeutralUnit.h"
#include "KachiWars.h"
#include "KWAudioSubsystem.h"
#include "KWAttributeSet.h"
#include "KWBossDropItem.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NiagaraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	bool IsHeadlessNeutralServer(const AActor* Actor)
	{
		return !Actor
			|| Actor->GetNetMode() == NM_DedicatedServer
			|| !FApp::CanEverRender()
			|| FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
	}

	const TCHAR* MonsterFolder = TEXT("/Game/KachiWars/Characters/GpuMonster");
	const TCHAR* MonsterMesh = TEXT("/Game/KachiWars/Characters/GpuMonster/SKM_GpuMonster.SKM_GpuMonster");
	const TCHAR* MonsterAnim = TEXT("/Game/KachiWars/Characters/GpuMonster/ABP_GpuMonster.ABP_GpuMonster_C");
	const TCHAR* MonsterFallback = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple");

	/** One jungle model: asset folder, mesh, anim class, montage prefix, mesh yaw, and height relative to the camp's CreepHeight. */
	struct FKWMonsterModel
	{
		const TCHAR* Kind;
		const TCHAR* Folder;
		const TCHAR* Mesh;
		const TCHAR* Anim;
		const TCHAR* Prefix;
		float YawOffset;
		float HeightScale;
	};
	// PC-hardware monsters (SourceArt/Characters/Monsters, Tools/Scripts/characters/monsters). They are authored facing +Y,
	// so they turn -90 like the mannequin. Spiders and scorpions are wide and low, so they get less height than the camp row.
	const FKWMonsterModel MonsterModels[] = {
		{ TEXT("GpuMonster"), MonsterFolder, MonsterMesh, MonsterAnim, TEXT("GpuMonster"), 0.f, 1.f },
		{ TEXT("CpuSpider"), TEXT("/Game/KachiWars/Characters/Monsters/CpuSpider"), TEXT("/Game/KachiWars/Characters/Monsters/CpuSpider/SKM_CpuSpider.SKM_CpuSpider"),
			TEXT("/Game/KachiWars/Characters/Monsters/CpuSpider/ABP_CpuSpider.ABP_CpuSpider_C"), TEXT("CpuSpider"), -90.f, 0.62f },
		{ TEXT("GpuTitan"), TEXT("/Game/KachiWars/Characters/Monsters/GpuTitan"), TEXT("/Game/KachiWars/Characters/Monsters/GpuTitan/SKM_GpuTitan.SKM_GpuTitan"),
			TEXT("/Game/KachiWars/Characters/Monsters/GpuTitan/ABP_GpuTitan.ABP_GpuTitan_C"), TEXT("GpuTitan"), -90.f, 1.30f },
		{ TEXT("RamChomper"), TEXT("/Game/KachiWars/Characters/Monsters/RamChomper"), TEXT("/Game/KachiWars/Characters/Monsters/RamChomper/SKM_RamChomper.SKM_RamChomper"),
			TEXT("/Game/KachiWars/Characters/Monsters/RamChomper/ABP_RamChomper.ABP_RamChomper_C"), TEXT("RamChomper"), -90.f, 0.85f },
		{ TEXT("SsdScorpion"), TEXT("/Game/KachiWars/Characters/Monsters/SsdScorpion"), TEXT("/Game/KachiWars/Characters/Monsters/SsdScorpion/SKM_SsdScorpion.SKM_SsdScorpion"),
			TEXT("/Game/KachiWars/Characters/Monsters/SsdScorpion/ABP_SsdScorpion.ABP_SsdScorpion_C"), TEXT("SsdScorpion"), -90.f, 0.72f },
	};

	const FKWMonsterModel& FindMonsterModel(FName Kind)
	{
		for (const FKWMonsterModel& M : MonsterModels)
		{
			if (Kind == FName(M.Kind))
			{
				return M;
			}
		}
		return MonsterModels[0];
	}

	const TCHAR* JensenFolder = TEXT("/Game/KachiWars/Characters/Bosses/BossJensen");
	const TCHAR* JensenMesh = TEXT("/Game/KachiWars/Characters/Bosses/BossJensen/SKM_BossJensen.SKM_BossJensen");
	const TCHAR* JensenAnim = TEXT("/Game/KachiWars/Characters/Bosses/BossJensen/ABP_BossJensen.ABP_BossJensen_C");

	const TCHAR* LisaFolder = TEXT("/Game/KachiWars/Characters/Bosses/BossLisa");
	const TCHAR* LisaMesh = TEXT("/Game/KachiWars/Characters/Bosses/BossLisa/SKM_BossLisa.SKM_BossLisa");
	const TCHAR* LisaAnim = TEXT("/Game/KachiWars/Characters/Bosses/BossLisa/ABP_BossLisa.ABP_BossLisa_C");
}

AKWNeutralUnit::AKWNeutralUnit()
{
	Kind = EKWUnitKind::Neutral;
	TeamId = KWTeam::Neutral;
	SetNetUpdateFrequency(12.f);
	SetMinNetUpdateFrequency(2.f);
	DisplayName = NSLOCTEXT("KW", "Neutral", "Neutral");
	RingRadiusCm = 60.f;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 380.f;
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 200.f;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);

	// Blu's 3D Monster static mesh & procedural fallback primitives (hidden until ConfigureBluMonster / CustomMeshAssetPath is set)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* SphereObj = SphereFinder.Succeeded() ? SphereFinder.Object.Get() : nullptr;

	BluMonsterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BluMonsterMesh"));
	BluMonsterMesh->SetupAttachment(GetCapsuleComponent());
	BluMonsterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BluMonsterMesh->SetCanEverAffectNavigation(false);
	BluMonsterMesh->SetGenerateOverlapEvents(false);
	BluMonsterMesh->SetCastShadow(true);
	BluMonsterMesh->SetVisibility(false, false);

	FallbackBodySphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackBodySphere"));
	FallbackBodySphere->SetupAttachment(GetCapsuleComponent());
	if (SphereObj) FallbackBodySphere->SetStaticMesh(SphereObj);
	FallbackBodySphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FallbackBodySphere->SetCanEverAffectNavigation(false);
	FallbackBodySphere->SetGenerateOverlapEvents(false);
	FallbackBodySphere->SetCastShadow(false);
	FallbackBodySphere->SetVisibility(false, false);

	FallbackHeadSphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackHeadSphere"));
	FallbackHeadSphere->SetupAttachment(GetCapsuleComponent());
	if (SphereObj) FallbackHeadSphere->SetStaticMesh(SphereObj);
	FallbackHeadSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FallbackHeadSphere->SetCanEverAffectNavigation(false);
	FallbackHeadSphere->SetGenerateOverlapEvents(false);
	FallbackHeadSphere->SetCastShadow(false);
	FallbackHeadSphere->SetVisibility(false, false);
}

void AKWNeutralUnit::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWNeutralUnit, CampId);
	DOREPLIFETIME(AKWNeutralUnit, Tier);
	DOREPLIFETIME(AKWNeutralUnit, CreepTint);
	DOREPLIFETIME(AKWNeutralUnit, MonsterKind);
	DOREPLIFETIME(AKWNeutralUnit, CustomMeshAssetPath);
	DOREPLIFETIME(AKWNeutralUnit, CustomMeshScale);
	DOREPLIFETIME(AKWNeutralUnit, EnergyDropCount);
	DOREPLIFETIME(AKWNeutralUnit, UniteObjKind);
	DOREPLIFETIME(AKWNeutralUnit, CampLane);
	DOREPLIFETIME(AKWNeutralUnit, bBluMonsterMode);
	DOREPLIFETIME(AKWNeutralUnit, RepVisualHeight);
	DOREPLIFETIME(AKWNeutralUnit, RepCapsuleRadius);
	DOREPLIFETIME(AKWNeutralUnit, RepCapsuleHalfHeight);
	DOREPLIFETIME(AKWNeutralUnit, bBoss);
}

void AKWNeutralUnit::OnRep_NeutralVisual()
{
	ApplyReplicatedVisual();
}

void AKWNeutralUnit::OnRep_MonsterKind()
{
	// The kind can arrive after the height: rebuild the body once both are known.
	if (!IsBluMonster() && RepVisualHeight > 10.f)
	{
		bClientNeutralVisualApplied = false;
		ApplyReplicatedVisual();
	}
}

void AKWNeutralUnit::OnRep_CustomMesh()
{
	if (IsBluMonster())
	{
		bClientNeutralVisualApplied = true;
		ApplyCustomMeshVisual();
	}
}

void AKWNeutralUnit::OnRep_Dead()
{
	Super::OnRep_Dead();
	if (IsBluMonster())
	{
		ApplyBluDeathPose(bDead);
	}
}

void AKWNeutralUnit::ApplyReplicatedVisual()
{
	if (!HasAuthority())
	{
		if (IsBluMonster())
		{
			bClientNeutralVisualApplied = true;
			ApplyCustomMeshVisual();
			return;
		}
		if (!bClientNeutralVisualApplied && RepVisualHeight > 10.f)
		{
			bClientNeutralVisualApplied = true;
			SetupNeutralVisual(RepVisualHeight, CreepTint, RepCapsuleRadius, RepCapsuleHalfHeight);
		}
	}
}

const TCHAR* AKWNeutralUnit::GetAnimFolder() const
{
	return FindMonsterModel(MonsterKind).Folder;
}

const TCHAR* AKWNeutralUnit::GetAnimPrefix() const
{
	return FindMonsterModel(MonsterKind).Prefix;
}

void AKWNeutralUnit::BeginPlay()
{
	Super::BeginPlay();
	if (HomeLocation.IsZero())
	{
		HomeLocation = GetActorLocation();
	}
	const FVector Loc = GetActorLocation();
	BluAnimPhase = FMath::Fmod(FMath::Abs(Loc.X * 0.007f + Loc.Y * 0.011f), 6.283f);
	NextLaserTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.8f, 2.2f);
	if (!HasAuthority())
	{
		if (IsBluMonster())
		{
			ApplyCustomMeshVisual();
		}
		else
		{
			OnRep_NeutralVisual();
		}
	}
}

void AKWNeutralUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsHeadlessNeutralServer(this) && IsBluMonster() && !bDead && !bPooled)
	{
		UpdateBluVisualPose(DeltaSeconds);
	}
}

void AKWNeutralUnit::InitNeutral(FName InCampId, int32 InTier, float HP, float ATK, float InArmor, float MoveSpeedMps, float RangeM, float Gold, float XpReward, float RespawnSeconds)
{
	CampId = InCampId;
	Tier = InTier;
	GoldBounty = Gold;
	XpBounty = XpReward;
	RespawnTime = RespawnSeconds;
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), HP);
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), HP);
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), ATK);
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), InArmor);
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), 0.25f);
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), KW_M(MoveSpeedMps));
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetAttackRangeAttribute(), KW_M(RangeM));
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetAttackIntervalAttribute(), AttackCooldown);
	ASC->SetNumericAttributeBase(UKWAttributeSet::GetCritChanceAttribute(), 0.f);
	GetCharacterMovement()->MaxWalkSpeed = KW_M(MoveSpeedMps);
}

void AKWNeutralUnit::SetupNeutralVisual(float HeightCm, const FLinearColor& Tint, float CapsuleRadius, float CapsuleHalfHeight)
{
	// The caller spawns the actor at ground + CapsuleHalfHeight (see AKWArenaDirector::GroundAt).
	CreepTint = Tint;
	RepVisualHeight = HeightCm;
	RepCapsuleRadius = CapsuleRadius;
	RepCapsuleHalfHeight = CapsuleHalfHeight;
	GetCapsuleComponent()->SetCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	RingRadiusCm = CapsuleRadius * 1.5f;
	// SKM_GpuMonster is authored facing +X (AssetYawOffset = 0; fallback mannequin stays -90); see MonsterModels.
	const FKWMonsterModel& Model = FindMonsterModel(MonsterKind);
	SetupVisual(Model.Mesh, Model.Anim, HeightCm * Model.HeightScale, Tint, MonsterFallback, Model.YawOffset);
	UpdateTeamRingTransform(CapsuleHalfHeight);
	ApplyTint(Tint);
}

float AKWNeutralUnit::ComputeBluTargetHeightCm() const
{
	if (RepVisualHeight > 10.f)
	{
		return RepVisualHeight;
	}
	float BaseH = 160.f;
	switch (UniteObjKind)
	{
	case EKWUniteObjKind::CenterLegendary: BaseH = 380.f; break;
	case EKWUniteObjKind::TopObjective:
	case EKWUniteObjKind::BotObjective:    BaseH = 310.f; break;
	case EKWUniteObjKind::BuffAttack:
	case EKWUniteObjKind::BuffSpeed:       BaseH = 205.f; break;
	default:                               BaseH = bBoss ? 310.f : 160.f; break;
	}
	return FMath::Clamp(BaseH * FMath::Clamp(CustomMeshScale, 0.35f, 3.5f), 85.f, 620.f);
}

void AKWNeutralUnit::ConfigureBluMonster(const FText& InName, const FString& MeshAssetPath, float InScale, float InHp, float InAtk, float InArmor,
	float InGold, float InXp, int32 InEnergyDrop, EKWUniteObjKind InObjKind, bool bInIsBoss)
{
	DisplayName = InName;
	CustomMeshAssetPath = MeshAssetPath;
	CustomMeshScale = FMath::Clamp(InScale, 0.25f, 4.0f);
	EnergyDropCount = FMath::Max(0, InEnergyDrop);
	UniteObjKind = InObjKind;
	bBoss = bInIsBoss;
	bBluMonsterMode = true;

	FLinearColor ArchetypeTint = KWColors::Hex(TEXT("22C55E"));
	int32 ComputedTier = 1;
	float BaseH = 160.f;
	switch (InObjKind)
	{
	case EKWUniteObjKind::CenterLegendary:
		ArchetypeTint = KWColors::Hex(TEXT("00E5FF"));
		ComputedTier = 5;
		BaseH = 380.f;
		break;
	case EKWUniteObjKind::TopObjective:
		ArchetypeTint = KWColors::Hex(TEXT("FF5A1F"));
		ComputedTier = 4;
		BaseH = 310.f;
		break;
	case EKWUniteObjKind::BotObjective:
		ArchetypeTint = KWColors::Hex(TEXT("F59E0B"));
		ComputedTier = 4;
		BaseH = 310.f;
		break;
	case EKWUniteObjKind::BuffAttack:
		ArchetypeTint = KWColors::Hex(TEXT("EF4444"));
		ComputedTier = 2;
		BaseH = 205.f;
		break;
	case EKWUniteObjKind::BuffSpeed:
		ArchetypeTint = KWColors::Hex(TEXT("06B6D4"));
		ComputedTier = 2;
		BaseH = 205.f;
		break;
	default:
		ArchetypeTint = bInIsBoss ? KWColors::Hex(TEXT("F97316")) : KWColors::Hex(TEXT("22C55E"));
		ComputedTier = bInIsBoss ? 4 : 1;
		BaseH = bInIsBoss ? 300.f : 160.f;
		break;
	}

	CreepTint = ArchetypeTint;
	const float TargetHeightCm = FMath::Clamp(BaseH * CustomMeshScale, 85.f, 620.f);
	const float CapHH = FMath::Clamp(TargetHeightCm * 0.5f, 45.f, 260.f);
	const float CapR = FMath::Clamp(TargetHeightCm * (bInIsBoss ? 0.34f : 0.28f), 36.f, 165.f);

	RepVisualHeight = TargetHeightCm;
	RepCapsuleRadius = CapR;
	RepCapsuleHalfHeight = CapHH;

	const FName ResolvedCampId = CampId.IsNone() ? FName(*InName.ToString()) : CampId;
	const float MoveSpeedMps = bInIsBoss ? 3.5f : 3.7f;
	const float RangeM = bInIsBoss ? 3.4f : 2.4f;
	const float RespawnSec = bInIsBoss ? 120.f : 45.f;

	if (bInIsBoss)
	{
		KnockbackScale = 0.25f;
		LeashRegenPct = 0.05f;
		AttackCooldown = 1.45f;
		AggroRadius = KW_M(8.5f);
		LeashRadius = KW_M(12.5f);
		ChaseRadius = KW_M(14.5f);
	}
	else
	{
		KnockbackScale = 1.f;
		LeashRegenPct = 0.08f;
		AttackCooldown = 1.25f;
		AggroRadius = KW_M(6.0f);
		LeashRadius = KW_M(10.5f);
		ChaseRadius = KW_M(11.0f);
	}

	InitNeutral(ResolvedCampId, ComputedTier, InHp, InAtk, InArmor, MoveSpeedMps, RangeM, InGold, InXp, RespawnSec);
	ApplyCustomMeshVisual();

	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWNeutralUnit::ApplyCustomMeshVisual()
{
	if (!IsBluMonster())
	{
		return;
	}

	const float TargetHeightCm = ComputeBluTargetHeightCm();
	const float CapR = (RepCapsuleRadius > 10.f) ? RepCapsuleRadius : FMath::Clamp(TargetHeightCm * (bBoss ? 0.34f : 0.28f), 36.f, 165.f);
	const float CapHH = (RepCapsuleHalfHeight > 10.f) ? RepCapsuleHalfHeight : FMath::Clamp(TargetHeightCm * 0.5f, 45.f, 260.f);

	GetCapsuleComponent()->SetCapsuleSize(CapR, CapHH);
	RingRadiusCm = CapR * 1.45f;

	// Hide default skeletal GPU monster / mannequin mesh cleanly so only Blu's 3D mesh (or tinted fallback shapes) displays
	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		SkMesh->SetVisibility(false, true);
		SkMesh->SetComponentTickEnabled(false);
	}

	UpdateTeamRingTransform(CapHH);

	// Dynamically load Blu 3D StaticMesh on both Server & Clients
	UStaticMesh* LoadedMesh = nullptr;
	if (!CustomMeshAssetPath.IsEmpty())
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			LoadedMesh = Cast<UStaticMesh>(Events->LoadSoft(CustomMeshAssetPath, UStaticMesh::StaticClass()));
		}
		else
		{
			const FString Pkg = FPackageName::ObjectPathToPackageName(CustomMeshAssetPath);
			if (FPackageName::DoesPackageExist(Pkg))
			{
				LoadedMesh = LoadObject<UStaticMesh>(nullptr, *CustomMeshAssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
		}
	}

	if (LoadedMesh && BluMonsterMesh)
	{
		bHasLoadedBluMesh = true;
		BluMonsterMesh->SetStaticMesh(LoadedMesh);

		// Normalize scale against mesh bounds and ground neatly flush on capsule bottom
		const FBoxSphereBounds B = LoadedMesh->GetBounds();
		const float HeightSpan = FMath::Max(10.f, B.BoxExtent.Z * 2.f);
		const float WidthSpan = FMath::Max(B.BoxExtent.X, B.BoxExtent.Y) * 1.25f;
		const float RefExtent = FMath::Max(HeightSpan, WidthSpan);
		const float Scale = TargetHeightCm / FMath::Max(10.f, RefExtent);
		const float MinZ = B.Origin.Z - B.BoxExtent.Z;

		BluMeshBaseRelScale = FVector(Scale);
		BluMeshBaseRelLoc = FVector(-B.Origin.X * Scale, -B.Origin.Y * Scale, -CapHH - MinZ * Scale);
		BluMeshBaseRelRot = FRotator::ZeroRotator;

		BluMonsterMesh->SetRelativeLocationAndRotation(BluMeshBaseRelLoc, BluMeshBaseRelRot);
		BluMonsterMesh->SetRelativeScale3D(BluMeshBaseRelScale);
		BluMonsterMesh->SetVisibility(true, false);

		// Hide procedural fallback body spheres cleanly when the real Blu 3D mesh loads
		if (FallbackBodySphere) FallbackBodySphere->SetVisibility(false, false);
		if (FallbackHeadSphere) FallbackHeadSphere->SetVisibility(false, false);

		UE_LOG(LogKachiWars, Log, TEXT("KWBluMonster: %s loaded 3D mesh %s (target=%.0fcm scale=%.3f)"),
			*DisplayName.ToString(), *LoadedMesh->GetName(), TargetHeightCm, Scale);
	}
	else
	{
		// Graceful fallback to tinted procedural spheres if Blu's mesh isn't cooked yet
		bHasLoadedBluMesh = false;
		if (BluMonsterMesh)
		{
			BluMonsterMesh->SetVisibility(false, false);
		}

		const float BodyRadius = FMath::Clamp(TargetHeightCm * 0.30f, 24.f, 130.f);
		const float HeadRadius = BodyRadius * 0.58f;
		FallbackBodyBaseLoc = FVector(0.f, 0.f, -CapHH + BodyRadius);
		FallbackHeadBaseLoc = FVector(BodyRadius * 0.45f, 0.f, -CapHH + BodyRadius * 1.72f);

		if (FallbackBodySphere)
		{
			FallbackBodySphere->SetRelativeLocationAndRotation(FallbackBodyBaseLoc, FRotator::ZeroRotator);
			FallbackBodySphere->SetRelativeScale3D(FVector(BodyRadius / 50.f, BodyRadius / 50.f, (BodyRadius * 0.92f) / 50.f));
			FallbackBodySphere->SetVisibility(true, false);
		}
		if (FallbackHeadSphere)
		{
			FallbackHeadSphere->SetRelativeLocationAndRotation(FallbackHeadBaseLoc, FRotator::ZeroRotator);
			FallbackHeadSphere->SetRelativeScale3D(FVector(HeadRadius / 50.f));
			FallbackHeadSphere->SetVisibility(true, false);
		}

		if (!IsHeadlessNeutralServer(this))
		{
			UMaterialInterface* BaseMat = nullptr;
			const FString GlowPath(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Glow.M_KW_Glow"));
			if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(GlowPath)))
			{
				BaseMat = LoadObject<UMaterialInterface>(nullptr, *GlowPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			if (!BaseMat)
			{
				BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			}
			if (BaseMat)
			{
				if (FallbackBodySphere && !FallbackBodyMid)
				{
					FallbackBodyMid = FallbackBodySphere->CreateDynamicMaterialInstance(0, BaseMat);
				}
				if (FallbackHeadSphere && !FallbackHeadMid)
				{
					FallbackHeadMid = FallbackHeadSphere->CreateDynamicMaterialInstance(0, BaseMat);
				}
			}
			if (FallbackBodyMid)
			{
				FallbackBodyMid->SetVectorParameterValue(TEXT("Color"), CreepTint);
				FallbackBodyMid->SetVectorParameterValue(TEXT("BaseColor"), CreepTint);
				FallbackBodyMid->SetScalarParameterValue(TEXT("Intensity"), 2.4f);
			}
			if (FallbackHeadMid)
			{
				const FLinearColor Accent = FMath::Lerp(CreepTint, FLinearColor::White, 0.35f);
				FallbackHeadMid->SetVectorParameterValue(TEXT("Color"), Accent);
				FallbackHeadMid->SetVectorParameterValue(TEXT("BaseColor"), Accent);
				FallbackHeadMid->SetScalarParameterValue(TEXT("Intensity"), 3.6f);
			}
		}
	}

	ApplyTint(CreepTint);
	ApplyBluDeathPose(bDead);
}

void AKWNeutralUnit::MulticastBluAttackLunge_Implementation(bool bHeavyLunge)
{
	if (IsHeadlessNeutralServer(this))
	{
		return;
	}
	bBluLungeActive = true;
	bBluLungeHeavy = bHeavyLunge;
	BluLungeElapsed = 0.f;
	BluLungeDuration = bHeavyLunge ? 0.46f : 0.36f;
}

void AKWNeutralUnit::UpdateBluVisualPose(float DeltaSeconds)
{
	BluAnimPhase += DeltaSeconds;

	// Subtle hover/bob + gentle sway
	const float BobAmp = bBoss ? 9.5f : 6.0f;
	const float BobSpeed = bBoss ? 2.3f : 3.2f;
	const float BobZ = BobAmp * (0.5f + 0.5f * FMath::Sin(BluAnimPhase * BobSpeed));
	const float SwayRoll = 2.4f * FMath::Sin(BluAnimPhase * 1.75f);

	// Crisp attack lunge curve (pull back -> strike forward -> smooth settle)
	float LungeX = 0.f;
	float LungePitch = 0.f;
	float ScalePunch = 1.f;
	if (bBluLungeActive)
	{
		BluLungeElapsed += DeltaSeconds;
		const float T = (BluLungeDuration > KINDA_SMALL_NUMBER) ? (BluLungeElapsed / BluLungeDuration) : 1.f;
		if (T >= 1.f)
		{
			bBluLungeActive = false;
		}
		else
		{
			const float Reach = (bBoss ? 72.f : 44.f) * (bBluLungeHeavy ? 1.25f : 1.0f);
			if (T < 0.24f)
			{
				const float U = T / 0.24f;
				LungeX = -Reach * 0.30f * FMath::Sin(U * HALF_PI);
				LungePitch = 7.f * U;
			}
			else if (T < 0.56f)
			{
				const float U = (T - 0.24f) / 0.32f;
				LungeX = FMath::Lerp(-Reach * 0.30f, Reach, FMath::Sin(U * HALF_PI));
				LungePitch = FMath::Lerp(7.f, -15.f, U);
				ScalePunch = 1.f + 0.08f * FMath::Sin(U * PI);
			}
			else
			{
				const float U = (T - 0.56f) / 0.44f;
				const float Ease = FMath::InterpEaseOut(0.f, 1.f, U, 2.0f);
				LungeX = FMath::Lerp(Reach, 0.f, Ease);
				LungePitch = FMath::Lerp(-15.f, 0.f, Ease);
			}
		}
	}

	const FVector AnimOffset(LungeX, 0.f, BobZ);
	const FRotator AnimRot(LungePitch, 0.f, SwayRoll);

	if (bHasLoadedBluMesh && BluMonsterMesh)
	{
		BluMonsterMesh->SetRelativeLocationAndRotation(BluMeshBaseRelLoc + AnimOffset, BluMeshBaseRelRot + AnimRot);
		BluMonsterMesh->SetRelativeScale3D(BluMeshBaseRelScale * ScalePunch);
	}
	else
	{
		if (FallbackBodySphere)
		{
			FallbackBodySphere->SetRelativeLocationAndRotation(FallbackBodyBaseLoc + AnimOffset, AnimRot);
		}
		if (FallbackHeadSphere)
		{
			FallbackHeadSphere->SetRelativeLocationAndRotation(FallbackHeadBaseLoc + AnimOffset * 1.15f, AnimRot);
		}
	}
}

void AKWNeutralUnit::ApplyBluDeathPose(bool bDeadPose)
{
	if (!IsBluMonster())
	{
		return;
	}
	bBluLungeActive = false;
	if (bHasLoadedBluMesh && BluMonsterMesh)
	{
		if (bDeadPose)
		{
			BluMonsterMesh->SetRelativeLocationAndRotation(BluMeshBaseRelLoc + FVector(0.f, 0.f, -12.f), BluMeshBaseRelRot + FRotator(0.f, 0.f, 82.f));
			BluMonsterMesh->SetRelativeScale3D(BluMeshBaseRelScale * 0.92f);
		}
		else
		{
			BluMonsterMesh->SetRelativeLocationAndRotation(BluMeshBaseRelLoc, BluMeshBaseRelRot);
			BluMonsterMesh->SetRelativeScale3D(BluMeshBaseRelScale);
		}
	}
	else
	{
		if (FallbackBodySphere)
		{
			FallbackBodySphere->SetRelativeLocationAndRotation(
				FallbackBodyBaseLoc + (bDeadPose ? FVector(0.f, 0.f, -14.f) : FVector::ZeroVector),
				bDeadPose ? FRotator(0.f, 0.f, 82.f) : FRotator::ZeroRotator);
		}
		if (FallbackHeadSphere)
		{
			FallbackHeadSphere->SetRelativeLocationAndRotation(
				FallbackHeadBaseLoc + (bDeadPose ? FVector(0.f, 0.f, -24.f) : FVector::ZeroVector),
				bDeadPose ? FRotator(0.f, 0.f, 82.f) : FRotator::ZeroRotator);
		}
	}
}

FVector AKWNeutralUnit::GetMouthLocation() const
{
	if (IsBluMonster())
	{
		const float Fwd = FMath::Max(70.f, GetUnitRadius() * 1.25f);
		const float Up = bBoss ? 40.f : 18.f;
		return GetActorLocation() + GetActorForwardVector() * Fwd + FVector(0.f, 0.f, Up);
	}
	static const FName MouthBone(TEXT("fx_mouth"));
	const USkeletalMeshComponent* SkMesh = GetMesh();
	if (SkMesh && !bUsingFallbackMesh && SkMesh->DoesSocketExist(MouthBone))
	{
		return SkMesh->GetSocketLocation(MouthBone);
	}
	const float Fwd = bBoss ? 240.f : 90.f;
	const float Up = bBoss ? 40.f : 18.f;
	return GetActorLocation() + GetActorForwardVector() * Fwd + FVector(0.f, 0.f, Up);
}

void AKWNeutralUnit::ApplyTint(const FLinearColor& Tint)
{
	// Neutrals keep their archetype colour (the base class passes the team colour on BeginPlay / SetTeam).
	Super::ApplyTint(CreepTint);
	if (RingMid)
	{
		RingMid->SetVectorParameterValue(TEXT("Color"), CreepTint * 2.f);
	}
}

AKWUnitBase* AKWNeutralUnit::FindNearestHero(float Radius) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return nullptr;
	}
	AKWUnitBase* Best = nullptr;
	float BestD = Radius * Radius;
	for (AKWUnitBase* U : Events->GetUnits())
	{
		if (!U || !U->IsHero() || !U->IsTargetable())
		{
			continue;
		}
		const float D = FVector::DistSquared2D(U->GetActorLocation(), GetActorLocation());
		if (D < BestD)
		{
			BestD = D;
			Best = U;
		}
	}
	return Best;
}

void AKWNeutralUnit::OnDamaged(const FKWDamageEvent& Event)
{
	Super::OnDamaged(Event);
	// Retaliate against whoever hits us: every attacker builds threat, ThinkNeutral turns on the biggest one in reach.
	AKWUnitBase* Src = Event.Instigator;
	if (!Src || Src == this || Src->GetTeam() == TeamId || !Src->IsTargetable() || Src->GetKind() == EKWUnitKind::Structure || !GetWorld())
	{
		return;
	}
	AddThreat(Src, FMath::Max(Event.Amount, 1.f), GetWorld()->GetTimeSeconds());
	if (!bReturning && (!AggroTarget.IsValid() || !AggroTarget->IsTargetable()))
	{
		AggroTarget = Src;
	}
}

void AKWNeutralUnit::AddThreat(AKWUnitBase* Source, float Amount, double Now)
{
	int32 Slot = INDEX_NONE;
	int32 Oldest = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Threat); ++i)
	{
		if (Threat[i].Unit.Get() == Source)
		{
			Slot = i;
			break;
		}
		if (Threat[i].LastHit < Threat[Oldest].LastHit)
		{
			Oldest = i;
		}
	}
	if (Slot == INDEX_NONE)
	{
		Slot = Oldest;
		Threat[Slot].Unit = Source;
		Threat[Slot].Damage = 0.f;
	}
	FThreatRecord& R = Threat[Slot];
	R.Damage = R.Damage * FMath::Pow(0.5f, (float)FMath::Max(0.0, Now - R.LastHit) / 4.f) + Amount;
	R.LastHit = Now;
}

float AKWNeutralUnit::GetThreat(const AKWUnitBase* Unit, double Now) const
{
	for (const FThreatRecord& R : Threat)
	{
		if (Unit && R.Unit.Get() == Unit && Now - R.LastHit <= 5.0)
		{
			return R.Damage * FMath::Pow(0.5f, (float)(Now - R.LastHit) / 4.f);
		}
	}
	return 0.f;
}

AKWUnitBase* AKWNeutralUnit::PickThreatTarget(double Now) const
{
	// Reach: chase radius from where we stand, and no further from home than the leash plus part of our reach, so a ranged
	// hero poking from outside the pit cannot drag us out (we walk home instead).
	const float Reach = LeashRadius + Attributes->GetAttackRange() * 0.6f;
	AKWUnitBase* Best = nullptr;
	float BestThreat = 0.f;
	for (const FThreatRecord& R : Threat)
	{
		AKWUnitBase* U = R.Unit.Get();
		if (!U || U->GetTeam() == TeamId || !U->IsTargetable() || Now - R.LastHit > 5.0)
		{
			continue;
		}
		if (DistanceTo2D(U) > ChaseRadius || FVector::Dist2D(U->GetActorLocation(), HomeLocation) > Reach)
		{
			continue;
		}
		const float T = GetThreat(U, Now);
		if (T > BestThreat)
		{
			BestThreat = T;
			Best = U;
		}
	}
	return Best;
}

void AKWNeutralUnit::MoveTowardsPoint(const FVector& Dest, float Acceptance)
{
	AAIController* C = Cast<AAIController>(GetController());
	if (!C)
	{
		SetDirectMoveTarget(Dest, Acceptance);
		return;
	}
	const bool bMoving = C->GetMoveStatus() == EPathFollowingStatus::Moving || HasDirectMoveTarget();
	if (bMoving && FVector::DistSquared2D(Dest, LastMoveDest) < FMath::Square(100.f))
	{
		return;
	}
	LastMoveDest = Dest;
	// No stop-on-overlap: callers already add both capsule radii to Acceptance. With it on, UE adds the (large) boss capsule
	// again and the boss parked ~6 m from its target, outside its own attack range, so it never hit back (Boss Jensen bug).
	const EPathFollowingRequestResult::Type R = C->MoveToLocation(Dest, Acceptance, false, true, true, false, nullptr, true);
	if (R == EPathFollowingRequestResult::Failed)
	{
		SetDirectMoveTarget(Dest, Acceptance);
	}
	else
	{
		ClearDirectMove();
	}
}

void AKWNeutralUnit::StartAttack(AKWUnitBase* Target, double Now)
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
	TrackFacing(Target, 0.7f);
	if (Now < NextAttackTime)
	{
		return;
	}
	if (IsBluMonster())
	{
		MulticastBluAttackLunge(false);
	}
	else
	{
		UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
		const FString AttackName = FString::Printf(TEXT("AM_%s_Attack"), GetAnimPrefix());
		UAnimMontage* M = Events ? Events->GetMontage(GetAnimFolder(), *AttackName) : nullptr;
		const float Rate = bBoss ? 0.9f : 1.1f;
		if (!(M && PlayUnitMontage(M, Rate)))
		{
			PlayFallbackAnim(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"), 1.2f);
		}
	}
	PendingHitTarget = Target;
	GetWorldTimerManager().SetTimer(HitTimer, this, &AKWNeutralUnit::PerformHit, bBoss ? 0.45f : 0.32f, false);
	NextAttackTime = Now + AttackCooldown;
	AttackLockUntil = Now + 0.5;
}

void AKWNeutralUnit::StartLaserAttack(AKWUnitBase* Target, double Now)
{
	if (!Target)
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
	TrackFacing(Target, 1.3f);
	constexpr float ChargeSec = 0.45f;
	float FireDelay = ChargeSec;
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (IsBluMonster())
		{
			MulticastBluAttackLunge(true);
		}
		else
		{
			const FString LaserName = FString::Printf(TEXT("AM_%s_Laser"), GetAnimPrefix());
			const FString AttackName = FString::Printf(TEXT("AM_%s_Attack"), GetAnimPrefix());
			UAnimMontage* M = Events->GetMontage(GetAnimFolder(), *LaserName);
			if (!M)
			{
				M = Events->GetMontage(GetAnimFolder(), *AttackName);
			}
			if (M && PlayUnitMontage(M, 1.f))
			{
				UAnimInstance* Anim = GetMesh()->GetAnimInstance();
				if (Anim && NotifyBoundAnim.Get() != Anim)
				{
					Anim->OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &AKWNeutralUnit::HandleNeutralMontageNotify);
					NotifyBoundAnim = Anim;
				}
				FireDelay = M->GetFName() == FName(*LaserName) ? 0.52f : ChargeSec;
			}
		}
		const FVector Muzzle = GetMouthLocation();
		const FVector Aim = Target->GetActorLocation() + FVector(0.f, 0.f, 20.f);
		Events->SpawnVfx(TEXT("NS_GpuLaserCharge"), Muzzle, (Aim - Muzzle).Rotation(), CreepTint, GetVfxBodyScale(), 0.f, &Aim, ChargeSec);
	}
	PendingLaserTarget = Target;
	PendingLaserEnd = Target->GetActorLocation() + FVector(0.f, 0.f, 20.f);
	GetWorldTimerManager().SetTimer(LaserTimer, this, &AKWNeutralUnit::PerformLaserFire, FireDelay, false);
	NextLaserTime = Now + LaserCooldown + FMath::FRandRange(0.f, 0.9f);
	NextAttackTime = FMath::Max(NextAttackTime, Now + 1.2f);
	AttackLockUntil = Now + 1.15f;
}

void AKWNeutralUnit::HandleNeutralMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	static const FName FireName(TEXT("Fire"));
	if (NotifyName == FireName && PendingLaserTarget.IsValid())
	{
		GetWorldTimerManager().ClearTimer(LaserTimer);
		PerformLaserFire();
	}
}

void AKWNeutralUnit::PerformLaserFire()
{
	AKWUnitBase* T = PendingLaserTarget.Get();
	PendingLaserTarget = nullptr;
	if (bDead || bPooled)
	{
		return;
	}
	const FVector Muzzle = GetMouthLocation();
	const FVector AimPos = (T && T->IsTargetable()) ? (T->GetActorLocation() + FVector(0.f, 0.f, 20.f)) : PendingLaserEnd;
	FVector Dir = (AimPos - Muzzle).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = GetActorForwardVector().GetSafeNormal2D();
	}
	FaceLocation(Muzzle + Dir * 400.f);
	const float BeamLen = FMath::Clamp(FVector::Dist2D(Muzzle, AimPos) + 120.f, 300.f, LaserRange + 250.f);
	const FVector BeamEnd(Muzzle.X + Dir.X * BeamLen, Muzzle.Y + Dir.Y * BeamLen, AimPos.Z);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (!Events->SpawnVfx(TEXT("NS_GpuLaser"), Muzzle, (BeamEnd - Muzzle).Rotation(), CreepTint, GetVfxBodyScale() * 1.15f, 0.f, &BeamEnd, 0.55f))
		{
			Events->SpawnVfx(TEXT("NS_MinionShot"), Muzzle, (BeamEnd - Muzzle).Rotation(), CreepTint, 1.4f, 0.f, &BeamEnd, 0.25f);
		}
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayWorldSfx(TEXT("energy_beam"), Muzzle, bBoss ? 0.85f : 1.08f, bBoss ? 0.96f : 0.72f);
		}
		if (UWorld* W = GetWorld())
		{
			if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
			{
				if (AKWGameState* GS = W->GetGameState<AKWGameState>())
				{
					GS->MulticastWorldSfx(TEXT("energy_beam"), Muzzle, bBoss ? 0.85f : 1.08f);
				}
			}
		}
		TArray<AKWUnitBase*> Hits;
		Events->QueryEnemies(TeamId, Muzzle, BeamLen + 150.f, Hits, false);
		int32 HitCount = 0;
		for (AKWUnitBase* U : Hits)
		{
			if (!U || !U->IsHero() || !U->IsTargetable()) continue;
			const FVector Rel = U->GetActorLocation() - Muzzle;
			const float Along = Rel.X * Dir.X + Rel.Y * Dir.Y;
			if (Along < -40.f || Along > BeamLen + U->GetUnitRadius()) continue;
			const float Perp = FMath::Abs(Rel.X * (-Dir.Y) + Rel.Y * Dir.X);
			if (Perp > 140.f + U->GetUnitRadius()) continue;
			FKWDamageSpec Spec;
			Spec.RawAmount = Attributes->GetAttackDamage() * 1.4f;
			Spec.Type = EKWDamageType::Magical;
			UKWCombat::ApplyDamage(this, U, Spec);
			Events->SpawnVfx(TEXT("NS_HitImpact"), U->GetActorLocation() + FVector(0, 0, 20.f), Dir.Rotation(), CreepTint, 0.9f, 80.f);
			++HitCount;
		}
		UE_LOG(LogKachiWars, Log, TEXT("KWLaser: neutral %s fired GPU laser len=%.0fcm hits=%d"), *GetName(), BeamLen, HitCount);
	}
}

void AKWNeutralUnit::PerformHit()
{
	AKWUnitBase* T = PendingHitTarget.Get();
	PendingHitTarget = nullptr;
	if (bDead || !T || !T->IsTargetable() || EdgeDistanceTo(T) > Attributes->GetAttackRange() + 150.f)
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
		Events->SpawnVfx(TEXT("NS_HitImpact"), P, (P - GetActorLocation()).Rotation(), CreepTint, bBoss ? 1.3f : 0.7f, 80.f);
	}
}

void AKWNeutralUnit::ThinkNeutral(double Now, float Dt)
{
	if (bDead || bPooled || IsStunned() || IsInForcedMove() || Now < AttackLockUntil)
	{
		return;
	}
	const FVector Loc = GetActorLocation();
	const float DistHome = FVector::Dist2D(Loc, HomeLocation);

	AKWUnitBase* T = AggroTarget.Get();
	if (T && (!T->IsTargetable() || DistanceTo2D(T) > ChaseRadius))
	{
		T = nullptr;
	}
	if (DistHome > LeashRadius)
	{
		T = nullptr;
		bReturning = true;
	}
	else if (AKWUnitBase* Attacker = PickThreatTarget(Now))
	{
		// Someone is hitting us inside our leash: stop walking home and fight back. Swap from the current target when it is
		// not hitting us, is out of reach while the attacker is in reach, or the attacker's threat is clearly bigger.
		bReturning = false;
		if (!T)
		{
			T = Attacker;
		}
		else if (T != Attacker)
		{
			const float Range = Attributes->GetAttackRange();
			const float CurThreat = GetThreat(T, Now);
			const bool bCurOutOfReach = EdgeDistanceTo(T) > Range + 150.f && EdgeDistanceTo(Attacker) <= Range + 150.f;
			if (CurThreat <= 0.f || bCurOutOfReach || GetThreat(Attacker, Now) > CurThreat * 1.5f)
			{
				T = Attacker;
			}
		}
	}
	if (!T && !bReturning)
	{
		T = FindNearestHero(AggroRadius);
	}
	if (bBoss && T != AggroTarget.Get() && T)
	{
		UE_LOG(LogKachiWars, Log, TEXT("KWBoss: %s targets %s (threat %.0f)"), *DisplayName.ToString(), *T->GetDisplayName().ToString(), GetThreat(T, Now));
	}
	AggroTarget = T;

	if (T)
	{
		const float EdgeDist = EdgeDistanceTo(T);
		// Non-boss GPU camp creeps fire a mouth laser beam at mid/close range when ready.
		if (!bBoss && EdgeDist <= LaserRange && Now >= NextLaserTime)
		{
			StartLaserAttack(T, Now);
			return;
		}
		const float Range = Attributes->GetAttackRange();
		if (EdgeDist <= Range)
		{
			StartAttack(T, Now);
		}
		else
		{
			MoveTowardsPoint(T->GetActorLocation(), FMath::Max(40.f, Range * 0.8f + GetUnitRadius() + T->GetUnitRadius()));
		}
		return;
	}

	// Walk home and regenerate.
	if (DistHome > 60.f)
	{
		MoveTowardsPoint(HomeLocation, 40.f);
		if (GetHealth() < GetMaxHealth())
		{
			SetHealth(GetHealth() + GetMaxHealth() * LeashRegenPct * Dt);
		}
	}
	else
	{
		bReturning = false;
		if (GetHealth() < GetMaxHealth())
		{
			SetHealth(GetHealth() + GetMaxHealth() * LeashRegenPct * Dt);
		}
	}
}

void AKWNeutralUnit::Die(AKWUnitBase* Killer)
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
	DiedAt = GetWorld()->GetTimeSeconds();
	Super::Die(Killer);
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (IsBluMonster())
	{
		ApplyBluDeathPose(true);
	}
	else
	{
		const FString DeathName = FString::Printf(TEXT("AM_%s_Death"), GetAnimPrefix());
		UAnimMontage* DeathMontage = Events ? Events->GetMontage(GetAnimFolder(), *DeathName) : nullptr;
		if (!DeathMontage || !PlayUnitMontage(DeathMontage))
		{
			EnableRagdoll();
		}
	}
	if (Events)
	{
		Events->SpawnVfx(TEXT("NS_Death"), GetFeetLocation(), FRotator::ZeroRotator, CreepTint, bBoss ? 2.f : 0.8f, bBoss ? 400.f : 120.f);
	}
}

void AKWNeutralUnit::DeactivateToPool()
{
	bPooled = true;
	AggroTarget = nullptr;
	PendingHitTarget = nullptr;
	PendingLaserTarget = nullptr;
	GetWorldTimerManager().ClearTimer(HitTimer);
	GetWorldTimerManager().ClearTimer(LaserTimer);
	if (AController* C = GetController()) { C->StopMovement(); }
	ClearDirectMove();
	ClearFacingTarget();
	ResetMeshAfterRagdoll();
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->StopAllMontages(0.f);
	}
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
}

void AKWNeutralUnit::ReactivateAt(const FVector& Location, const FRotator& Rotation)
{
	for (FThreatRecord& R : Threat)
	{
		R = FThreatRecord();
	}
	bPooled = false;
	bReturning = false;
	AggroTarget = nullptr;
	PendingHitTarget = nullptr;
	PendingLaserTarget = nullptr;
	LastMoveDest = FVector(BIG_NUMBER);
	NextAttackTime = 0.0;
	NextLaserTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(1.0f, 2.5f);
	AttackLockUntil = 0.0;
	DiedAt = 0.0;
	ResetVisualPoseAfterRespawn();
	SetDeadState(false);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetActorTickEnabled(true);
	if (IsBluMonster())
	{
		if (USkeletalMeshComponent* SkMesh = GetMesh())
		{
			SkMesh->SetVisibility(false, true);
			SkMesh->SetComponentTickEnabled(false);
		}
		ApplyBluDeathPose(false);
	}
	else
	{
		GetMesh()->SetComponentTickEnabled(true);
	}
	TeleportTo(Location, Rotation, false, true);
	GetCharacterMovement()->SetComponentTickEnabled(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetHealth(GetMaxHealth());
	HomeLocation = GetActorLocation();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->RegisterUnit(this);
	}
}

// =====================================================================================================================
// World boss
// =====================================================================================================================

AKWWorldBoss::AKWWorldBoss()
{
	bBoss = true;
	Tier = 4;
	KnockbackScale = 0.25f;
	LeashRegenPct = 0.05f;
	AttackCooldown = 1.45f;
	AggroRadius = KW_M(9.5f);
	LeashRadius = KW_M(13.5f);
	ChaseRadius = KW_M(15.5f);
	RespawnTime = 120.f;
	GetCharacterMovement()->AvoidanceWeight = 1.f;
}

void AKWWorldBoss::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWWorldBoss, BossId);
	DOREPLIFETIME(AKWWorldBoss, UpgradeTier);
	DOREPLIFETIME(AKWWorldBoss, BossLevel);
	DOREPLIFETIME(AKWWorldBoss, SkillName);
	DOREPLIFETIME(AKWWorldBoss, TelegraphStart);
	DOREPLIFETIME(AKWWorldBoss, TelegraphEnd);
}

void AKWWorldBoss::SetUseRandomizedRespawn(bool bEnable)
{
	bUseRandomizedRespawn = bEnable;
	RespawnTime = ComputeNextRespawnTime();
}

float AKWWorldBoss::ComputeNextRespawnTime() const
{
	if (bUseRandomizedRespawn)
	{
		const float Lo = FMath::Max(30.f, FMath::Min(MinRespawnSeconds, MaxRespawnSeconds));
		const float Hi = FMath::Max(Lo, FMath::Max(MinRespawnSeconds, MaxRespawnSeconds));
		return FMath::FRandRange(Lo, Hi);
	}
	return 120.f;
}

void AKWWorldBoss::ClearBossTimers()
{
	if (UWorld* W = GetWorld())
	{
		FTimerManager& TM = W->GetTimerManager();
		TM.ClearTimer(SkillTimer);
		TM.ClearTimer(BossLaserTimer);
		TM.ClearTimer(EmpTimer);
		for (int32 i = 0; i < 3; ++i)
		{
			TM.ClearTimer(MeteorLaunchTimers[i]);
			TM.ClearTimer(MeteorImpactTimers[i]);
		}
	}
}

FString AKWWorldBoss::GetTierRoman(int32 InTier)
{
	static const TCHAR* Labels[] = {
		TEXT("MK.I"), TEXT("MK.II"), TEXT("MK.III"), TEXT("MK.IV"), TEXT("MK.V"),
		TEXT("MK.VI"), TEXT("MK.VII"), TEXT("MK.VIII"), TEXT("MK.IX"), TEXT("MK.X")
	};
	if (InTier >= 0 && InTier < UE_ARRAY_COUNT(Labels))
	{
		return Labels[InTier];
	}
	return FString::Printf(TEXT("MK.%d"), FMath::Max(1, InTier + 1));
}

void AKWWorldBoss::ReleaseUpgradeAura()
{
	if (UpgradeAuraLoop)
	{
		UpgradeAuraLoop->DeactivateImmediate();
		UpgradeAuraLoop->ReleaseToPool();
		UpgradeAuraLoop = nullptr;
	}
}

void AKWWorldBoss::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearBossTimers();
	ReleaseUpgradeAura();
	Super::EndPlay(Reason);
}

const TCHAR* AKWWorldBoss::GetAnimFolder() const
{
	if (BossId == TEXT("BossJensen")) return JensenFolder;
	if (BossId == TEXT("BossLisa")) return LisaFolder;
	return MonsterFolder;
}

const TCHAR* AKWWorldBoss::GetAnimPrefix() const
{
	if (BossId == TEXT("BossJensen")) return TEXT("BossJensen");
	if (BossId == TEXT("BossLisa")) return TEXT("BossLisa");
	return TEXT("GpuMonster");
}

void AKWWorldBoss::OnRep_BossId()
{
	ApplyReplicatedVisual();
}

void AKWWorldBoss::ApplyReplicatedVisual()
{
	if (!HasAuthority() && !bClientNeutralVisualApplied && !BossId.IsNone())
	{
		bClientNeutralVisualApplied = true;
		SetupBossVisual(BossId);
	}
}

void AKWWorldBoss::SetupBossVisual(FName InBossId)
{
	const bool bIsJensen = (InBossId == TEXT("BossJensen"));
	const bool bIsLisa = (InBossId == TEXT("BossLisa"));
	const FLinearColor Tint = bIsJensen ? KWColors::Hex(TEXT("22C55E"))
		: (bIsLisa ? KWColors::Hex(TEXT("EF4444")) : KWColors::Hex(TEXT("FF5A1F")));
	// Resurrected bosses physically grow larger (+7% per tier, up to +28%) and gain a glowing overclock aura!
	const float TierScale = 1.f + 0.07f * FMath::Min(UpgradeTier, 4);
	const float HeightCm = ((bIsJensen || bIsLisa) ? 410.f : 520.f) * TierScale;
	const float CapR = ((bIsJensen || bIsLisa) ? 125.f : 150.f) * TierScale;
	const float CapHH = ((bIsJensen || bIsLisa) ? 205.f : 260.f) * TierScale;

	CreepTint = Tint;
	RepVisualHeight = HeightCm;
	RepCapsuleRadius = CapR;
	RepCapsuleHalfHeight = CapHH;
	GetCapsuleComponent()->SetCapsuleSize(CapR, CapHH);
	RingRadiusCm = ((bIsJensen || bIsLisa) ? (CapR * 1.15f) : (CapR * 1.5f));

	if (bIsJensen)
	{
		// Auto-Rig Pro FBX faces -Y in UE -> +90 deg yaw aligns mesh forward cleanly to actor +X
		SetupVisual(JensenMesh, JensenAnim, HeightCm, Tint, MonsterFallback, 90.f);
	}
	else if (bIsLisa)
	{
		SetupVisual(LisaMesh, LisaAnim, HeightCm, Tint, MonsterFallback, 90.f);
	}
	else
	{
		SetupVisual(MonsterMesh, MonsterAnim, HeightCm, Tint, MonsterFallback, 0.f);
	}

	UpdateTeamRingTransform(CapHH);
	ApplyTint(Tint * (1.f + 0.18f * FMath::Min(UpgradeTier, 4)));

	ReleaseUpgradeAura();
	if (UpgradeTier >= 1)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			UpgradeAuraLoop = Events->SpawnVfxAttached(TEXT("NS_SupercyanAura_Loop"), GetRootComponent(), Tint,
				1.35f + 0.18f * FMath::Min(UpgradeTier, 4), 260.f * TierScale);
		}
	}
}

void AKWWorldBoss::InitBoss(FName InBossId, int32 InUpgradeTier)
{
	BossId = InBossId;
	UpgradeTier = FMath::Max(0, InUpgradeTier);
	BossLevel = UpgradeTier + 1;
	const bool bIsJensen = (InBossId == TEXT("BossJensen"));
	const bool bIsLisa = (InBossId == TEXT("BossLisa"));

	// Progressive boss upgrade on every resurrection (MK.II, MK.III, MK.IV...):
	// +35% Max HP, +25% ATK, +8 Armor, +30% Skill & Beam Damage, larger AoE, faster cooldown, richer team rewards!
	const float HpMult = 1.f + 0.35f * UpgradeTier;
	const float AtkMult = 1.f + 0.25f * UpgradeTier;
	const float SkillMult = 1.f + 0.30f * UpgradeTier;
	const float ArmorBonus = 8.f * UpgradeTier;
	const float MsBonus = 0.25f * FMath::Min(UpgradeTier, 4);

	SkillDamage = 440.f * SkillMult;
	LaserDamage = 380.f * SkillMult;
	SkillRadiusM = 6.8f + 0.65f * FMath::Min(UpgradeTier, 4);
	SkillCooldown = FMath::Max(3.6f, 6.5f - 0.65f * UpgradeTier);
	TeamGold = 7500.f + 2500.f * UpgradeTier;
	TeamXp = 2000.f + 600.f * UpgradeTier;
	const float InitialRespawnSec = ComputeNextRespawnTime();

	const FString TierSuffix = UpgradeTier > 0 ? FString::Printf(TEXT(" [%s]"), *GetTierRoman(UpgradeTier)) : FString();
	if (bIsJensen)
	{
		DisplayName = FText::FromString(TEXT("Boss Jensen") + TierSuffix);
		SkillName = NSLOCTEXT("KW", "BossJensenSlam", "Leather Slam");
		InitNeutral(InBossId, 4 + UpgradeTier, 14000.f * HpMult, 195.f * AtkMult, 22.f + ArmorBonus, 3.6f + MsBonus, 3.8f, 0.f, 0.f, InitialRespawnSec);
	}
	else if (bIsLisa)
	{
		DisplayName = FText::FromString(TEXT("Boss Lisa") + TierSuffix);
		SkillName = NSLOCTEXT("KW", "BossLisaNova", "Chiplet Nova");
		InitNeutral(InBossId, 4 + UpgradeTier, 14000.f * HpMult, 195.f * AtkMult, 22.f + ArmorBonus, 3.7f + MsBonus, 3.8f, 0.f, 0.f, InitialRespawnSec);
	}
	else
	{
		DisplayName = FText::FromString(TEXT("Ironclad Warlord") + TierSuffix);
		SkillName = NSLOCTEXT("KW", "BossWarlordSkill", "Whirlwind Cleave");
		InitNeutral(InBossId, 4 + UpgradeTier, 20000.f * HpMult, 220.f * AtkMult, 26.f + ArmorBonus, 3.5f + MsBonus, 3.8f, 0.f, 0.f, InitialRespawnSec);
	}
	SetupBossVisual(InBossId);
	bNextSkillIsLaser = bIsLisa;
	SkillCycleIndex = bIsLisa ? 1 : 0;
	NextSkillTime = GetWorld()->GetTimeSeconds() + (bIsLisa ? 3.8 : 2.8);
}

float AKWWorldBoss::GetTelegraphProgress() const
{
	const UWorld* W = GetWorld();
	const AKWGameState* GS = W ? W->GetGameState<AKWGameState>() : nullptr;
	const double Now = GS ? GS->GetServerWorldTimeSeconds() : (W ? W->GetTimeSeconds() : 0.0);
	if (TelegraphEnd <= TelegraphStart || Now < TelegraphStart || Now > TelegraphEnd)
	{
		return 0.f;
	}
	return (float)((Now - TelegraphStart) / (TelegraphEnd - TelegraphStart));
}

void AKWWorldBoss::ThinkNeutral(double Now, float Dt)
{
	// Evolving boss skill kit based on BossLevel / UpgradeTier:
	//   Lv 1+ (Tier >= 0): Signature Slam / Nova (0) + Signature Beam (1)
	//   Lv 2+ (Tier >= 1): + EMP Shockwave Ring (2) — expanding knockback + 1.5s stun
	//   Lv 3+ (Tier >= 2): + Overclock Meteor Barrage (3) — 3 delayed targeted plasma strikes
	if (!bDead && !IsStunned() && AggroTarget.IsValid() && Now >= NextSkillTime && Now >= TelegraphEnd)
	{
		const float DistToTarget = DistanceTo2D(AggroTarget.Get());
		const int32 NumUnlockedSkills = (UpgradeTier >= 2) ? 4 : ((UpgradeTier >= 1) ? 3 : 2);
		int32 ChosenSkill = SkillCycleIndex % NumUnlockedSkills;

		// If target is outside close-range Slam/EMP reach, switch to a ranged skill (Beam or Meteor Barrage).
		const float CloseRangeCm = KW_M(SkillRadiusM) + 200.f;
		if ((ChosenSkill == 0 || ChosenSkill == 2) && DistToTarget > CloseRangeCm)
		{
			ChosenSkill = (UpgradeTier >= 2 && (SkillCycleIndex % 2 == 1)) ? 3 : 1;
		}

		// Slot 3 (Level 3+): Overclock Meteor Barrage
		if (ChosenSkill == 3 && UpgradeTier >= 2 && DistToTarget <= KW_M(13.5f))
		{
			SkillCycleIndex = (SkillCycleIndex + 1) % NumUnlockedSkills;
			StartMeteorBarrage(Now);
			return;
		}

		// Slot 2 (Level 2+): EMP Shockwave Ring
		if (ChosenSkill == 2 && UpgradeTier >= 1 && DistToTarget <= KW_M(SkillRadiusM + 1.8f) + 150.f)
		{
			SkillCycleIndex = (SkillCycleIndex + 1) % NumUnlockedSkills;
			StartEmpShockwave(Now);
			return;
		}

		// Slot 1 (Level 1+): Signature Beam
		if (ChosenSkill == 1 && DistToTarget <= KW_M(13.5f))
		{
			bNextSkillIsLaser = false;
			SkillCycleIndex = (SkillCycleIndex + 1) % NumUnlockedSkills;
			NextSkillTime = Now + SkillCooldown;
			SkillName = (BossId == TEXT("BossJensen")) ? NSLOCTEXT("KW", "BossJensenLaser", "Ray-Traced Beam")
				: ((BossId == TEXT("BossLisa")) ? NSLOCTEXT("KW", "BossLisaLaser", "Ryzen Overclock Beam")
					: NSLOCTEXT("KW", "BossLaserSkill", "GPU Hyper-Laser"));
			constexpr float LaserChargeSec = 0.85f;
			TelegraphStart = Now;
			TelegraphEnd = Now + LaserChargeSec;
			if (AController* C = GetController()) { C->StopMovement(); }
			ClearDirectMove();
			TrackFacing(AggroTarget.Get(), 0.6f);
			BossLaserAim = AggroTarget->GetActorLocation() + FVector(0.f, 0.f, 30.f);
			AttackLockUntil = TelegraphEnd + 0.7f;
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				const FVector Muzzle = GetMouthLocation();
				Events->SpawnVfx(TEXT("NS_GpuLaserCharge"), Muzzle, (BossLaserAim - Muzzle).Rotation(), CreepTint, 2.2f, 0.f, &BossLaserAim, LaserChargeSec);
				const FString LaserAnim = FString::Printf(TEXT("AM_%s_Laser"), GetAnimPrefix());
				const FString AtkAnim = FString::Printf(TEXT("AM_%s_Attack"), GetAnimPrefix());
				UAnimMontage* M = Events->GetMontage(GetAnimFolder(), *LaserAnim);
				if (!M) M = Events->GetMontage(GetAnimFolder(), *AtkAnim);
				if (M) PlayUnitMontage(M, 0.88f);
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s charges %s (%.2fs) on %s"), *DisplayName.ToString(), *SkillName.ToString(), LaserChargeSec, *AggroTarget->GetDisplayName().ToString());
			GetWorldTimerManager().SetTimer(BossLaserTimer, this, &AKWWorldBoss::FireBossLaser, LaserChargeSec, false);
			return;
		}

		// Slot 0 (Level 1+): Signature Slam / Nova
		if (DistToTarget <= CloseRangeCm)
		{
			bNextSkillIsLaser = true;
			SkillCycleIndex = (SkillCycleIndex + 1) % NumUnlockedSkills;
			NextSkillTime = Now + SkillCooldown;
			SkillName = (BossId == TEXT("BossJensen")) ? NSLOCTEXT("KW", "BossJensenSlam", "Leather Slam")
				: ((BossId == TEXT("BossLisa")) ? NSLOCTEXT("KW", "BossLisaNova", "Chiplet Nova")
					: NSLOCTEXT("KW", "BossWarlordSkill", "Whirlwind Cleave"));
			TelegraphStart = Now;
			TelegraphEnd = Now + SkillCharge;
			TelegraphCenter = GetFeetLocation();
			if (AController* C = GetController()) { C->StopMovement(); }
			TrackFacing(AggroTarget.Get(), SkillCharge);
			AttackLockUntil = TelegraphEnd + 0.2;
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), TelegraphCenter + FVector(0, 0, 5.f), FRotator::ZeroRotator, CreepTint, 1.f, KW_M(SkillRadiusM), nullptr, SkillCharge);
				const FString AtkAnim = FString::Printf(TEXT("AM_%s_Attack"), GetAnimPrefix());
				if (UAnimMontage* M = Events->GetMontage(GetAnimFolder(), *AtkAnim))
				{
					PlayUnitMontage(M, 0.72f);
				}
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s casts %s (r=%.1fm, %.1fs charge) on %s"), *DisplayName.ToString(), *SkillName.ToString(), SkillRadiusM, SkillCharge,
				*AggroTarget->GetDisplayName().ToString());
			GetWorldTimerManager().SetTimer(SkillTimer, this, &AKWWorldBoss::DetonateSkill, SkillCharge, false);
			return;
		}
	}
	Super::ThinkNeutral(Now, Dt);
}

void AKWWorldBoss::FireBossLaser()
{
	if (bDead)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}
	const FVector Muzzle = GetMouthLocation();
	FVector Dir = GetActorForwardVector().GetSafeNormal2D();
	if (AKWUnitBase* T = AggroTarget.Get())
	{
		if (T->IsTargetable())
		{
			const FVector ToT = (T->GetActorLocation() - Muzzle).GetSafeNormal2D();
			if (!ToT.IsNearlyZero())
			{
				Dir = ToT;
				FaceLocation(Muzzle + Dir * 500.f);
			}
		}
	}
	constexpr float BossBeamLen = 1400.f;
	constexpr float BossBeamHalfW = 175.f;
	const FVector BeamEnd(Muzzle.X + Dir.X * BossBeamLen, Muzzle.Y + Dir.Y * BossBeamLen, FMath::Max(Muzzle.Z - 40.f, GetFeetLocation().Z + 85.f));
	const FLinearColor LaserCol = CreepTint;
	if (!Events->SpawnVfx(TEXT("NS_GpuLaser"), Muzzle, (BeamEnd - Muzzle).Rotation(), LaserCol, 2.4f, 0.f, &BeamEnd, 0.75f))
	{
		Events->SpawnVfx(TEXT("NS_MinionShot"), Muzzle, (BeamEnd - Muzzle).Rotation(), LaserCol, 2.5f, 0.f, &BeamEnd, 0.35f);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("energy_beam"), Muzzle, BossId == TEXT("BossLisa") ? 1.06f : 0.86f, 0.98f);
	}
	if (UWorld* W = GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("energy_beam"), Muzzle, BossId == TEXT("BossLisa") ? 1.06f : 0.86f);
			}
		}
	}
	TArray<AKWUnitBase*> Hits;
	Events->QueryEnemies(TeamId, Muzzle, BossBeamLen + 200.f, Hits, false);
	int32 N = 0;
	for (AKWUnitBase* U : Hits)
	{
		if (!U || !U->IsHero() || !U->IsTargetable()) continue;
		const FVector Rel = U->GetActorLocation() - Muzzle;
		const float Along = Rel.X * Dir.X + Rel.Y * Dir.Y;
		if (Along < -50.f || Along > BossBeamLen + U->GetUnitRadius()) continue;
		const float Perp = FMath::Abs(Rel.X * (-Dir.Y) + Rel.Y * Dir.X);
		if (Perp > BossBeamHalfW + U->GetUnitRadius()) continue;
		FKWDamageSpec Spec;
		Spec.RawAmount = LaserDamage;
		Spec.Type = EKWDamageType::Magical;
		Spec.Knockback = 2.0f;
		Spec.KnockOrigin = Muzzle;
		UKWCombat::ApplyDamage(this, U, Spec);
		Events->SpawnVfx(TEXT("NS_CritImpact"), U->GetActorLocation() + FVector(0, 0, 30.f), Dir.Rotation(), LaserCol, 1.4f, 120.f);
		++N;
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s GPU Hyper-Laser hit %d hero(es)"), *DisplayName.ToString(), N);
}

void AKWWorldBoss::DetonateSkill()
{
	if (bDead)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}
	TArray<AKWUnitBase*> Hits;
	Events->QueryEnemies(TeamId, TelegraphCenter, KW_M(SkillRadiusM), Hits, false);
	int32 N = 0;
	for (AKWUnitBase* U : Hits)
	{
		if (U && U->IsHero())
		{
			FKWDamageSpec Spec;
			Spec.RawAmount = SkillDamage;
			Spec.Type = EKWDamageType::Physical;
			Spec.Knockback = 2.5f;
			Spec.KnockOrigin = TelegraphCenter;
			UKWCombat::ApplyDamage(this, U, Spec);
			++N;
		}
	}
	Events->SpawnVfx(TEXT("NS_GroundSmash"), TelegraphCenter, FRotator::ZeroRotator, CreepTint, 1.6f, KW_M(SkillRadiusM));
	Events->SpawnVfx(TEXT("NS_CycloneVortex"), TelegraphCenter, FRotator::ZeroRotator, KWColors::Hex(TEXT("FFC83D")), 1.4f, KW_M(SkillRadiusM) * 0.8f);
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("large_explosion"), TelegraphCenter, 0.92f, 0.98f);
	}
	if (UWorld* W = GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("large_explosion"), TelegraphCenter, 0.92f);
			}
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s %s hit %d hero(es)"), *DisplayName.ToString(), *SkillName.ToString(), N);
}

void AKWWorldBoss::StartEmpShockwave(double Now)
{
	constexpr float EmpChargeSec = 1.15f;
	EmpShockwaveRadiusCm = KW_M(SkillRadiusM + 1.4f);
	SkillName = NSLOCTEXT("KW", "BossEmpShockwave", "EMP Shockwave Ring");
	NextSkillTime = Now + SkillCooldown + 0.6f;
	TelegraphStart = Now;
	TelegraphEnd = Now + EmpChargeSec;
	TelegraphCenter = GetFeetLocation();
	if (AController* C = GetController()) { C->StopMovement(); }
	ClearDirectMove();
	if (AggroTarget.IsValid())
	{
		TrackFacing(AggroTarget.Get(), EmpChargeSec);
	}
	AttackLockUntil = TelegraphEnd + 0.35;

	const FLinearColor EmpColor = KWColors::Hex(TEXT("38BDF8"));
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), TelegraphCenter + FVector(0.f, 0.f, 6.f), FRotator::ZeroRotator, EmpColor, 1.f, EmpShockwaveRadiusCm, nullptr, EmpChargeSec);
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), TelegraphCenter, FRotator::ZeroRotator, KWColors::Hex(TEXT("A855F7")), 1.6f, 260.f);
		const FString AtkAnim = FString::Printf(TEXT("AM_%s_Attack"), GetAnimPrefix());
		if (UAnimMontage* M = Events->GetMontage(GetAnimFolder(), *AtkAnim))
		{
			PlayUnitMontage(M, 0.65f);
		}
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("boss_roar"), GetActorLocation(), 1.06f, 0.85f);
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s (Lv.%d) charges EMP Shockwave Ring (r=%.1fm, %.2fs)"),
		*DisplayName.ToString(), BossLevel, EmpShockwaveRadiusCm / 100.f, EmpChargeSec);
	GetWorldTimerManager().SetTimer(EmpTimer, this, &AKWWorldBoss::DetonateEmpShockwave, EmpChargeSec, false);
}

void AKWWorldBoss::DetonateEmpShockwave()
{
	if (bDead)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}

	const FLinearColor EmpCyan = KWColors::Hex(TEXT("00E5FF"));
	const FLinearColor EmpViolet = KWColors::Hex(TEXT("A855F7"));

	TArray<AKWUnitBase*> Hits;
	Events->QueryEnemies(TeamId, TelegraphCenter, EmpShockwaveRadiusCm, Hits, false);
	int32 HitCount = 0;
	for (AKWUnitBase* U : Hits)
	{
		if (U && U->IsHero() && U->IsTargetable())
		{
			FKWDamageSpec Spec;
			Spec.RawAmount = SkillDamage * 0.90f;
			Spec.Type = EKWDamageType::Magical;
			Spec.Knockback = 3.8f;
			Spec.KnockOrigin = TelegraphCenter;
			Spec.Stun = 1.5f;
			UKWCombat::ApplyDamage(this, U, Spec);
			Events->SpawnVfx(TEXT("NS_CritImpact"), U->GetActorLocation() + FVector(0.f, 0.f, 25.f), FRotator::ZeroRotator, EmpCyan, 1.35f, 140.f);
			++HitCount;
		}
	}

	Events->SpawnVfx(TEXT("NS_CycloneVortex"), TelegraphCenter, FRotator::ZeroRotator, EmpCyan, 1.9f, EmpShockwaveRadiusCm);
	Events->SpawnVfx(TEXT("NS_GroundSmash"), TelegraphCenter, FRotator::ZeroRotator, EmpViolet, 1.75f, EmpShockwaveRadiusCm);
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("large_explosion"), TelegraphCenter, 1.12f, 0.98f);
		Audio->PlayWorldSfx(TEXT("energy_beam"), TelegraphCenter, 1.22f, 0.85f);
	}
	if (UWorld* W = GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("large_explosion"), TelegraphCenter, 1.12f);
			}
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s EMP Shockwave Ring hit %d hero(es) (1.5s stun + knockback)"), *DisplayName.ToString(), HitCount);
}

void AKWWorldBoss::StartMeteorBarrage(double Now)
{
	SkillName = NSLOCTEXT("KW", "BossMeteorBarrage", "Overclock Meteor Barrage");
	NextSkillTime = Now + SkillCooldown + 1.2f;
	TelegraphStart = Now;
	TelegraphEnd = Now + 1.95;
	AttackLockUntil = Now + 1.35;
	if (AController* C = GetController()) { C->StopMovement(); }
	ClearDirectMove();
	if (AggroTarget.IsValid())
	{
		TrackFacing(AggroTarget.Get(), 1.2f);
	}

	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FString LaserAnim = FString::Printf(TEXT("AM_%s_Laser"), GetAnimPrefix());
		const FString AtkAnim = FString::Printf(TEXT("AM_%s_Attack"), GetAnimPrefix());
		UAnimMontage* M = Events->GetMontage(GetAnimFolder(), *LaserAnim);
		if (!M) M = Events->GetMontage(GetAnimFolder(), *AtkAnim);
		if (M) PlayUnitMontage(M, 0.80f);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("boss_roar"), GetActorLocation(), 0.92f, 0.96f);
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s (Lv.%d) launches Overclock Meteor Barrage (3 plasma strikes)"),
		*DisplayName.ToString(), BossLevel);

	// Strike 0 fires telegraph immediately; strikes 1 and 2 stagger at +0.48s and +0.96s.
	LaunchMeteorStrike(0);
	GetWorldTimerManager().SetTimer(MeteorLaunchTimers[1], FTimerDelegate::CreateUObject(this, &AKWWorldBoss::LaunchMeteorStrike, 1), 0.48f, false);
	GetWorldTimerManager().SetTimer(MeteorLaunchTimers[2], FTimerDelegate::CreateUObject(this, &AKWWorldBoss::LaunchMeteorStrike, 2), 0.96f, false);
}

void AKWWorldBoss::LaunchMeteorStrike(int32 StrikeIndex)
{
	if (bDead || StrikeIndex < 0 || StrikeIndex >= 3)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	UWorld* World = GetWorld();
	if (!Events || !World)
	{
		return;
	}

	// Gather nearby targetable heroes inside the pit; cycle across them so multi-hero raids dodge staggered impacts.
	TArray<AKWUnitBase*> NearbyEnemies;
	Events->QueryEnemies(TeamId, GetActorLocation(), KW_M(13.5f), NearbyEnemies, false);
	TArray<AKWUnitBase*> Heroes;
	for (AKWUnitBase* U : NearbyEnemies)
	{
		if (U && U->IsHero() && U->IsTargetable())
		{
			Heroes.Add(U);
		}
	}

	FVector TargetLoc = HomeLocation;
	if (Heroes.Num() > 0)
	{
		AKWUnitBase* Picked = Heroes[StrikeIndex % Heroes.Num()];
		TargetLoc = Picked->GetFeetLocation() + FVector(FMath::FRandRange(-85.f, 85.f), FMath::FRandRange(-85.f, 85.f), 0.f);
	}
	else if (AKWUnitBase* Aggro = AggroTarget.Get())
	{
		TargetLoc = Aggro->GetFeetLocation() + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 0.f);
	}
	else
	{
		const float Ang = StrikeIndex * 2.1f + FMath::FRandRange(0.f, 0.8f);
		TargetLoc = HomeLocation + FVector(FMath::Cos(Ang) * 320.f, FMath::Sin(Ang) * 320.f, 0.f);
	}

	// Snap telegraph target cleanly to pit floor.
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWBossMeteorGround), false, this);
	if (World->LineTraceSingleByChannel(Hit, TargetLoc + FVector(0.f, 0.f, 500.f), TargetLoc - FVector(0.f, 0.f, 500.f), ECC_WorldStatic, Q))
	{
		TargetLoc = Hit.ImpactPoint;
	}

	MeteorTargets[StrikeIndex] = TargetLoc;
	constexpr float MeteorDelaySec = 0.95f;
	constexpr float MeteorRadiusCm = 310.f;
	const FLinearColor MeteorCol = FMath::Lerp(CreepTint, KWColors::Hex(TEXT("FF6B2B")), 0.55f);

	Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), TargetLoc + FVector(0.f, 0.f, 6.f), FRotator::ZeroRotator, MeteorCol, 1.f, MeteorRadiusCm, nullptr, MeteorDelaySec);
	GetWorldTimerManager().SetTimer(MeteorImpactTimers[StrikeIndex], FTimerDelegate::CreateUObject(this, &AKWWorldBoss::DetonateMeteorStrike, StrikeIndex), MeteorDelaySec, false);
}

void AKWWorldBoss::DetonateMeteorStrike(int32 StrikeIndex)
{
	if (bDead || StrikeIndex < 0 || StrikeIndex >= 3)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}

	const FVector ImpactLoc = MeteorTargets[StrikeIndex];
	constexpr float MeteorRadiusCm = 310.f;
	const FLinearColor MeteorCol = FMath::Lerp(CreepTint, KWColors::Hex(TEXT("FF6B2B")), 0.55f);

	TArray<AKWUnitBase*> Hits;
	Events->QueryEnemies(TeamId, ImpactLoc, MeteorRadiusCm, Hits, false);
	int32 HitCount = 0;
	for (AKWUnitBase* U : Hits)
	{
		if (U && U->IsHero() && U->IsTargetable())
		{
			FKWDamageSpec Spec;
			Spec.RawAmount = SkillDamage * 0.72f;
			Spec.Type = EKWDamageType::Magical;
			Spec.Knockback = 1.8f;
			Spec.KnockOrigin = ImpactLoc;
			Spec.Stun = 0.45f;
			UKWCombat::ApplyDamage(this, U, Spec);
			++HitCount;
		}
	}

	Events->SpawnVfx(TEXT("NS_MeteorCrash"), ImpactLoc, FRotator::ZeroRotator, MeteorCol, 1.45f, MeteorRadiusCm);
	Events->SpawnVfx(TEXT("NS_GroundSmash"), ImpactLoc, FRotator::ZeroRotator, KWColors::Hex(TEXT("FFC83D")), 1.1f, MeteorRadiusCm * 0.9f);
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("explosion_1"), ImpactLoc, 0.95f + 0.06f * StrikeIndex, 0.95f);
	}
	if (UWorld* W = GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("explosion_1"), ImpactLoc, 0.95f + 0.06f * StrikeIndex);
			}
		}
	}
	UE_LOG(LogKachiWars, Log, TEXT("KWBoss: %s Meteor Barrage #%d hit %d hero(es)"), *DisplayName.ToString(), StrikeIndex + 1, HitCount);
}

void AKWWorldBoss::SpawnProgressiveDrops()
{
	if (!HasAuthority())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector DropOrigin = GetFeetLocation();
	TArray<EKWBossDropType> Drops;
	Drops.Add(EKWBossDropType::AegisRevive); // Kill 1+ (BossLevel 1+)
	if (UpgradeTier >= 1)
	{
		Drops.Add(EKWBossDropType::OverclockCheese); // Kill 2+ (BossLevel 2+)
	}
	if (UpgradeTier >= 2)
	{
		Drops.Add(EKWBossDropType::RefresherCore); // Kill 3+ (BossLevel 3+)
	}

	const int32 Num = Drops.Num();
	for (int32 i = 0; i < Num; ++i)
	{
		FVector Offset = FVector::ZeroVector;
		if (Num == 2)
		{
			Offset = FVector(i == 0 ? -155.f : 155.f, 0.f, 0.f);
		}
		else if (Num >= 3)
		{
			const float Ang = (float)i * (2.f * PI / (float)Num) + PI * 0.16f;
			Offset = FVector(FMath::Cos(Ang) * 195.f, FMath::Sin(Ang) * 195.f, 0.f);
		}
		AKWBossDropItem::SpawnDrop(World, Drops[i], DropOrigin + Offset);
	}
}

void AKWWorldBoss::Die(AKWUnitBase* Killer)
{
	if (bDead)
	{
		return;
	}
	ClearBossTimers();
	ReleaseUpgradeAura();
	TelegraphEnd = 0.0;

	// Re-roll respawn timer on death (480..660s on 3-lane map when bUseRandomizedRespawn is true, 120s on Classic Arena).
	RespawnTime = ComputeNextRespawnTime();
	if (bUseRandomizedRespawn)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s next respawn randomized to %.0fs (%.1f min)"),
			*DisplayName.ToString(), RespawnTime, RespawnTime / 60.f);
	}

	// Spawn progressive pit loot (Kill 1 -> Aegis; Kill 2 -> Aegis + Cheese; Kill 3+ -> Aegis + Cheese + Refresher).
	SpawnProgressiveDrops();

	// Team reward (spec §6/§8): gold split across the killing team, full XP to each hero of that team.
	uint8 KillTeam = Killer ? Killer->GetTeam() : 255;
	if (KillTeam > KWTeam::Blue)
	{
		TArray<AKWHeroCharacter*> RecentDamagers;
		GetRecentHeroDamagers(10.f, RecentDamagers);
		KillTeam = RecentDamagers.Num() > 0 ? RecentDamagers.Last()->GetTeam() : 255;
	}
	++KillCount;
	++BossLevel;
	FString Names;
	if (KillTeam <= KWTeam::Blue)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			TArray<AKWHeroCharacter*> Team;
			for (AKWUnitBase* U : Events->GetUnits())
			{
				if (AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U))
				{
					if (H->GetTeam() == KillTeam) Team.Add(H);
				}
			}
			for (AKWHeroCharacter* H : Team)
			{
				H->AddGold(TeamGold / FMath::Max(1, Team.Num()));
				H->AddXp(TeamXp);
				if (UpgradeTier >= 1 && !H->IsDead())
				{
					H->GrantOverdrive(10.f + 4.f * UpgradeTier);
					H->AddShield(350.f * UpgradeTier, 12.f);
				}
				Names += H->GetDisplayName().ToString() + TEXT(" ");
			}
		}
		if (AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
		{
			const FString DropSummary = UpgradeTier >= 2 ? TEXT("Aegis + Cheese + Refresher dropped!")
				: (UpgradeTier == 1 ? TEXT("Aegis + Cheese dropped!") : TEXT("Aegis Backup Core dropped!"));
			const FString SubTxt = UpgradeTier >= 1
				? FString::Printf(TEXT("%s team earns %dg, %d XP + %s"), *KWTeam::Name(KillTeam), FMath::RoundToInt(TeamGold), FMath::RoundToInt(TeamXp), *DropSummary)
				: FString::Printf(TEXT("%s team earns %dg, %d XP \u00B7 %s"), *KWTeam::Name(KillTeam), FMath::RoundToInt(TeamGold), FMath::RoundToInt(TeamXp), *DropSummary);
			GM->AnnounceObjective(TEXT("boss_slain"), FText::Format(NSLOCTEXT("KW", "BossSlain", "{0} SLAIN!"), FText::FromString(DisplayName.ToString().ToUpper())),
				FText::FromString(SubTxt), KWTeam::Color(KillTeam), KillTeam, 9);
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: %s slain by %s (team %s) -> %.0f g split, %.0f XP each to [%s] (drops tier=%d)"), *DisplayName.ToString(),
		Killer ? *Killer->GetDisplayName().ToString() : TEXT("?"), KillTeam <= KWTeam::Blue ? *KWTeam::Name(KillTeam) : TEXT("none"), TeamGold, TeamXp, *Names.TrimEnd(), UpgradeTier);
	Super::Die(Killer);
}
