#include "KWDefenseTower.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWAudioSubsystem.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWFogOfWar.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "KWMinion.h"
#include "KWProjectile.h"

#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UMaterialInterface* LoadOptionalTowerMaterial(const TCHAR* ObjectPath)
	{
		if (!ObjectPath || !*ObjectPath)
		{
			return nullptr;
		}
		const FString PathStr(ObjectPath);
		const FString Pkg = FPackageName::ObjectPathToPackageName(PathStr);
		if (!FPackageName::DoesPackageExist(Pkg))
		{
			return nullptr;
		}
		return LoadObject<UMaterialInterface>(nullptr, ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	struct FKWTowerTierStats
	{
		float Mult;
		float MaxHP;
		float ATK;
		float Armor;
		float TeamGold;
		float TeamXp;
	};

	const FKWTowerTierStats GTowerTierTable[4] = {
		{ 1.00f, 50000.f, 130.f, 16.f,  600.f, 200.f }, // Tier 1: Outer
		{ 1.35f, 50000.f, 175.f, 22.f,  800.f, 280.f }, // Tier 2: Inner
		{ 1.75f, 50000.f, 228.f, 28.f, 1000.f, 360.f }, // Tier 3: Base High-Ground
		{ 2.00f, 50000.f, 260.f, 32.f, 1200.f, 450.f }, // Tier 4: Core Guardian
	};
}

// =====================================================================================================================
// AKWDefenseTower
// =====================================================================================================================

AKWDefenseTower::AKWDefenseTower()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;

	DisplayName = NSLOCTEXT("KW", "DefenseTower", "Defense Tower");
	GetCapsuleComponent()->InitCapsuleSize(95.f, 240.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	// Armored base pedestal + glowing pedestal trim (map pedestal already provides baked NavMesh collision)
	BasePedestal = MakeShape(TEXT("BasePedestal"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0.f, 0.f, -205.f), FVector(3.10f, 3.10f, 0.72f), false);
	PedestalTrim = MakeShape(TEXT("PedestalTrim"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0.f, 0.f, -166.f), FVector(3.26f, 3.26f, 0.09f), false);

	// Armored pylon column + glowing tiered plasma core + emissive trim bands
	PylonColumn = MakeShape(TEXT("PylonColumn"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0.f, 0.f, -35.f), FVector(1.38f, 1.38f, 2.70f), false);
	TierEnergyCore = MakeShape(TEXT("TierEnergyCore"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0.f, 0.f, 22.f), FVector(1.52f, 1.52f, 1.68f), false);
	TierRingLow = MakeShape(TEXT("TierRingLow"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0.f, 0.f, -82.f), FVector(1.72f, 1.72f, 0.12f), false);
	TierRingHigh = MakeShape(TEXT("TierRingHigh"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0.f, 0.f, 82.f), FVector(1.72f, 1.72f, 0.12f), false);

	for (UStaticMeshComponent* EmissivePart : { PedestalTrim.Get(), TierEnergyCore.Get(), TierRingLow.Get(), TierRingHigh.Get() })
	{
		if (EmissivePart)
		{
			EmissivePart->SetCastShadow(false);
		}
	}

	// Rotating plasma turret head assembly
	TurretPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TurretPivot"));
	TurretPivot->SetupAttachment(GetCapsuleComponent());
	TurretPivot->SetRelativeLocation(FVector(0.f, 0.f, 152.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloRingMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloRing.SM_KW_HoloRing"));

	auto SetupTurretPart = [&](FName Name, UStaticMesh* PartMesh, const FVector& RelLoc, const FRotator& RelRot, const FVector& Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(TurretPivot);
		Comp->SetRelativeLocation(RelLoc);
		Comp->SetRelativeRotation(RelRot);
		Comp->SetRelativeScale3D(Scale);
		if (PartMesh)
		{
			Comp->SetStaticMesh(PartMesh);
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
		return Comp;
	};

	TurretHead = SetupTurretPart(TEXT("TurretHead"), CubeMesh.Succeeded() ? CubeMesh.Object : nullptr, FVector(8.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(1.58f, 1.08f, 0.78f));
	// Pitch -90 aligns Cylinder local +Z along TurretPivot +X forward barrel axis
	TurretBarrel = SetupTurretPart(TEXT("TurretBarrel"), CylMesh.Succeeded() ? CylMesh.Object : nullptr, FVector(102.f, 0.f, 0.f), FRotator(-90.f, 0.f, 0.f), FVector(0.34f, 0.34f, 1.32f));
	MuzzleCrystal = SetupTurretPart(TEXT("MuzzleCrystal"), SphereMesh.Succeeded() ? SphereMesh.Object : nullptr, FVector(168.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.46f, 0.46f, 0.46f));
	if (MuzzleCrystal)
	{
		MuzzleCrystal->SetCastShadow(false);
	}

	// Ground Holographic Range Indicator Ring
	RangeRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RangeRing"));
	RangeRing->SetupAttachment(GetCapsuleComponent());
	RangeRing->SetRelativeLocation(FVector(0.f, 0.f, -236.f));
	RangeRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RangeRing->SetCanEverAffectNavigation(false);
	RangeRing->SetGenerateOverlapEvents(false);
	RangeRing->SetCastShadow(false);
	if (HoloRingMesh.Succeeded())
	{
		bRangeRingUsesHoloMesh = true;
		RangeRing->SetStaticMesh(HoloRingMesh.Object);
		RangeRing->SetRelativeScale3D(FVector(AttackRangeCm / 100.f, AttackRangeCm / 100.f, 1.f));
	}
	else if (CylMesh.Succeeded())
	{
		bRangeRingUsesHoloMesh = false;
		RangeRing->SetStaticMesh(CylMesh.Object);
		RangeRing->SetRelativeScale3D(FVector(AttackRangeCm / 50.f, AttackRangeCm / 50.f, 0.01f));
	}

	// Crown emissive light
	TowerLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TowerLight"));
	TowerLight->SetupAttachment(GetCapsuleComponent());
	TowerLight->SetRelativeLocation(FVector(0.f, 0.f, 195.f));
	TowerLight->SetIntensity(6000.f);
	TowerLight->SetAttenuationRadius(700.f);
	TowerLight->SetCastShadows(false);
}

void AKWDefenseTower::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWDefenseTower, TowerTier);
	DOREPLIFETIME(AKWDefenseTower, LaneId);
	DOREPLIFETIME(AKWDefenseTower, AttackRangeCm);
	DOREPLIFETIME(AKWDefenseTower, TrueSightRadiusCm);
	DOREPLIFETIME(AKWDefenseTower, AttackInterval);
	DOREPLIFETIME(AKWDefenseTower, TierStatMultiplier);
	DOREPLIFETIME(AKWDefenseTower, bSkybridgeRules);
	DOREPLIFETIME(AKWDefenseTower, DefensePenetrationPct);
	DOREPLIFETIME(AKWDefenseTower, SameTargetRampPerHit);
	DOREPLIFETIME(AKWDefenseTower, MaxRampStacks);
	DOREPLIFETIME(AKWDefenseTower, NoMinionCheckRadiusCm);
	DOREPLIFETIME(AKWDefenseTower, NoMinionDamageMultiplier);
	DOREPLIFETIME(AKWDefenseTower, NoMinionDamageReductionPct);
	DOREPLIFETIME(AKWDefenseTower, ReplicatedTarget);
	DOREPLIFETIME(AKWDefenseTower, bHeroAggroActive);
	DOREPLIFETIME(AKWDefenseTower, bTargetingHero);
	DOREPLIFETIME(AKWDefenseTower, ConsecutiveHitStacks);
	DOREPLIFETIME(AKWDefenseTower, bFortifiedNoMinions);
	DOREPLIFETIME(AKWDefenseTower, bLateWeakened);
	DOREPLIFETIME(AKWDefenseTower, bUseAuthoredVisuals);
}

void AKWDefenseTower::BeginPlay()
{
	Super::BeginPlay();

	ApplyTierScaleAndMaterials();

	if (HasAuthority() && !bTowerInitialized)
	{
		InitTower(TeamId, TowerTier, LaneId);
	}
	else
	{
		ApplyTint(KWTeam::Color(TeamId));
	}

	if (bUseAuthoredVisuals)
	{
		ApplyAuthoredVisualState();
	}
	ApplySculptedBody();

	if (bDead)
	{
		bFortifiedNoMinions = false;
		ApplyDestroyedVisualState();
	}
	else if (HasAuthority())
	{
		UpdateNoMinionFortification();
	}
}

void AKWDefenseTower::InitTower(uint8 InTeam, int32 InTier, FName InLane)
{
	TeamId = InTeam;
	TowerTier = FMath::Clamp(InTier, 1, 4);
	LaneId = InLane.IsNone() ? TEXT("Mid") : InLane;

	const FKWTowerTierStats& Stats = GTowerTierTable[TowerTier - 1];
	TierStatMultiplier = Stats.Mult;
	TeamGoldBounty = Stats.TeamGold;
	TeamXpBounty = Stats.TeamXp;

	if (TowerTier == 4)
	{
		DisplayName = FText::FromString(FString::Printf(TEXT("%s Core Guardian"), *KWTeam::Name(TeamId)));
	}
	else
	{
		DisplayName = FText::FromString(FString::Printf(TEXT("%s T%d %s Tower"), *KWTeam::Name(TeamId), TowerTier, *LaneId.ToString()));
	}

	if (AbilitySystem)
	{
		InitStructure(Stats.MaxHP, Stats.Armor);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), Stats.ATK);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackRangeAttribute(), AttackRangeCm);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackIntervalAttribute(), AttackInterval);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), 0.25f);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetCritChanceAttribute(), 0.f);
		SyncReplicatedVitals();
	}

	bTowerInitialized = true;
	if (HasAuthority() && !bDead)
	{
		UpdateNoMinionFortification();
	}
	ApplyTierScaleAndMaterials();
	ApplyTint(KWTeam::Color(TeamId));
	ApplySculptedBody();

	UE_LOG(LogKachiWars, Display, TEXT("KWTower: Init %s (Tier %d, Lane %s, Mult %.2fx, HP %.0f, ATK %.0f, ARM %.0f, Bounty %.0fg)"),
		*DisplayName.ToString(), TowerTier, *LaneId.ToString(), TierStatMultiplier, Stats.MaxHP, Stats.ATK, Stats.Armor, TeamGoldBounty);
}

void AKWDefenseTower::HideVisualMeshes()
{
	bUseAuthoredVisuals = true;
	ApplyAuthoredVisualState();
}

void AKWDefenseTower::EnableSkybridgeRules(float InDefensePenPct, float InRampPerHit, int32 InMaxRampStacks)
{
	bSkybridgeRules = true;
	DefensePenetrationPct = FMath::Clamp(InDefensePenPct, 0.f, 0.90f);
	SameTargetRampPerHit = FMath::Clamp(InRampPerHit, 0.f, 1.50f);
	MaxRampStacks = FMath::Clamp(InMaxRampStacks, 0, 10);
	ConsecutiveHitStacks = 0;
	LastRampTarget.Reset();
	LastRampShotTime = 0.0;

	UE_LOG(LogKachiWars, Display,
		TEXT("KWTower: Enabled Skybridge ARAM rules on %s (DefPen %.0f%%, SameTargetRamp +%.0f%%/hit up to %.2fx, ClosestTarget + StickyHeroAggro)"),
		*DisplayName.ToString(),
		DefensePenetrationPct * 100.f,
		SameTargetRampPerHit * 100.f,
		1.f + (float)MaxRampStacks * SameTargetRampPerHit);
}

void AKWDefenseTower::OnRep_UseAuthoredVisuals()
{
	if (bUseAuthoredVisuals)
	{
		ApplyAuthoredVisualState();
	}
}

void AKWDefenseTower::ApplyAuthoredVisualState()
{
	if (!bUseAuthoredVisuals)
	{
		return;
	}
	for (UStaticMeshComponent* Comp : { BasePedestal.Get(), PedestalTrim.Get(), PylonColumn.Get(), TierEnergyCore.Get(), TierRingLow.Get(), TierRingHigh.Get(), TurretHead.Get(), TurretBarrel.Get(), MuzzleCrystal.Get() })
	{
		if (Comp)
		{
			Comp->SetVisibility(false, true);
			Comp->SetHiddenInGame(true, true);
		}
	}
	// Fire plasma bolts and emit crown light from the sculpted crystal spire summit (~7.1 m above deck) while keeping RangeRing flush on the deck.
	if (TurretPivot)
	{
		TurretPivot->SetRelativeLocation(FVector(0.f, 0.f, 470.f));
	}
	if (MuzzleCrystal)
	{
		MuzzleCrystal->SetRelativeLocation(FVector::ZeroVector);
	}
	if (TowerLight)
	{
		TowerLight->SetRelativeLocation(FVector(0.f, 0.f, 480.f));
		TowerLight->SetIntensity(8500.f);
		TowerLight->SetAttenuationRadius(900.f);
	}
	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetCapsuleRadius(170.f, false);
		Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
}

namespace
{
	constexpr float SculptedHeight = 640.f;
	constexpr float SculptedRuin = 115.f;		// what stays of a fallen tower
	constexpr float SculptedFallSeconds = 0.9f;
}

void AKWDefenseTower::ApplySculptedBody()
{
	const UWorld* World = GetWorld();
	if (IsRunningDedicatedServer() || !World || !World->GetMapName().Contains(TEXT("3Lane"), ESearchCase::IgnoreCase))
	{
		return;
	}
	const TCHAR* Look = TeamId == KWTeam::Red ? TEXT("cyan") : TEXT("orange");
	const FString MeshPath = FString::Printf(TEXT("/Game/KachiWars/Arena3LaneG/Meshes/SM_KWG_Tower_%s"), Look);
	const FString MatPath = FString::Printf(TEXT("/Game/KachiWars/Arena3LaneG/Materials/MI_KWG_Tower_%s"), Look);
	if (!FPackageName::DoesPackageExist(MeshPath) || !FPackageName::DoesPackageExist(MatPath))
	{
		return;
	}
	UStaticMesh* BodyMesh = LoadObject<UStaticMesh>(nullptr, *MeshPath);
	UMaterialInterface* BodyMat = LoadObject<UMaterialInterface>(nullptr, *MatPath);
	if (!BodyMesh || !BodyMat)
	{
		return;
	}
	if (!SculptedBody)
	{
		SculptedBody = NewObject<UStaticMeshComponent>(this, TEXT("SculptedBody"));
		SculptedBody->SetupAttachment(GetCapsuleComponent());
		SculptedBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SculptedBody->SetCanEverAffectNavigation(false);
		SculptedBody->SetRelativeLocation(FVector(0.f, 0.f, -210.f));	// spawned 210 cm above the ground (SpawnStructures)
		SculptedBody->RegisterComponent();
	}
	SculptedBody->SetStaticMesh(BodyMesh);
	SculptedMid = SculptedBody->CreateDynamicMaterialInstance(0, BodyMat);
	for (UStaticMeshComponent* Comp : { BasePedestal.Get(), PedestalTrim.Get(), PylonColumn.Get(), TierEnergyCore.Get(), TierRingLow.Get(), TierRingHigh.Get(), TurretHead.Get(), TurretBarrel.Get(), MuzzleCrystal.Get() })
	{
		if (Comp)
		{
			Comp->SetVisibility(false);
		}
	}
	if (TurretPivot)
	{
		TurretPivot->SetRelativeLocation(FVector(0.f, 0.f, SculptedHeight - 210.f - 60.f));
	}
	if (MuzzleCrystal)
	{
		MuzzleCrystal->SetRelativeLocation(FVector::ZeroVector);
	}
	if (TowerLight)
	{
		TowerLight->SetRelativeLocation(FVector(0.f, 0.f, SculptedHeight - 210.f));
	}
}

void AKWDefenseTower::OnRep_TowerConfig()
{
	ApplyTierScaleAndMaterials();
	ApplyTint(KWTeam::Color(TeamId));
	ApplySculptedBody();
}

void AKWDefenseTower::OnRep_HeroAggro()
{
	if (bHeroAggroActive)
	{
		AggroPulseAlpha = 1.f;
	}
}

void AKWDefenseTower::OnRep_Dead()
{
	Super::OnRep_Dead();
	if (bDead)
	{
		bFortifiedNoMinions = false;
		ApplyDestroyedVisualState();
	}
}

void AKWDefenseTower::ApplyTierScaleAndMaterials()
{
	// Subtle architectural silhouette boost for higher-tier towers
	const float TierScale = 1.f + 0.055f * (float)(FMath::Clamp(TowerTier, 1, 4) - 1);
	if (TierEnergyCore)
	{
		TierEnergyCore->SetRelativeScale3D(FVector(1.45f * TierScale, 1.45f * TierScale, 1.60f * TierScale));
	}
	if (RangeRing)
	{
		if (bRangeRingUsesHoloMesh)
		{
			RangeRing->SetRelativeScale3D(FVector(AttackRangeCm / 100.f, AttackRangeCm / 100.f, 1.f));
		}
		else
		{
			RangeRing->SetRelativeScale3D(FVector(AttackRangeCm / 50.f, AttackRangeCm / 50.f, 0.01f));
		}
	}

	if (!ArmorMid)
	{
		UMaterialInterface* MetalMat = LoadOptionalTowerMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Metal.M_KW_Metal"));
		if (!MetalMat)
		{
			MetalMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		if (MetalMat)
		{
			ArmorMid = BasePedestal ? BasePedestal->CreateDynamicMaterialInstance(0, MetalMat) : nullptr;
			ColumnMid = PylonColumn ? PylonColumn->CreateDynamicMaterialInstance(0, MetalMat) : nullptr;
			if (ArmorMid)
			{
				if (TurretHead) TurretHead->SetMaterial(0, ArmorMid);
				if (TurretBarrel) TurretBarrel->SetMaterial(0, ArmorMid);
			}
		}
	}

	if (!CoreGlowMid)
	{
		UMaterialInterface* GlowMat = LoadOptionalTowerMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Glow.M_KW_Glow"));
		if (!GlowMat)
		{
			GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
		}
		if (GlowMat)
		{
			CoreGlowMid = TierEnergyCore ? TierEnergyCore->CreateDynamicMaterialInstance(0, GlowMat) : nullptr;
			TrimGlowMid = PedestalTrim ? PedestalTrim->CreateDynamicMaterialInstance(0, GlowMat) : nullptr;
			MuzzleGlowMid = MuzzleCrystal ? MuzzleCrystal->CreateDynamicMaterialInstance(0, GlowMat) : nullptr;
			if (TrimGlowMid)
			{
				if (TierRingLow) TierRingLow->SetMaterial(0, TrimGlowMid);
				if (TierRingHigh) TierRingHigh->SetMaterial(0, TrimGlowMid);
			}
		}
	}

	if (!RangeRingMid && RangeRing)
	{
		UMaterialInterface* HoloMat = bRangeRingUsesHoloMesh
			? LoadOptionalTowerMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Holo.M_KW_Holo"))
			: nullptr;
		if (!HoloMat)
		{
			HoloMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
		}
		if (HoloMat)
		{
			RangeRingMid = RangeRing->CreateDynamicMaterialInstance(0, HoloMat);
			if (RangeRingMid)
			{
				RangeRingMid->SetScalarParameterValue(TEXT("ScanAmount"), 0.f);
				RangeRingMid->SetScalarParameterValue(TEXT("FresnelAmount"), 0.f);
				RangeRingMid->SetScalarParameterValue(TEXT("VerticalFade"), 0.f);
			}
		}
	}
}

void AKWDefenseTower::ApplyTint(const FLinearColor& Tint)
{
	Super::ApplyTint(Tint);

	const bool bIsRed = (TeamId == KWTeam::Red);
	// Radiant/Red uses bright titanium-white/gold-slate; Dire/Blue uses dark obsidian-steel
	const FLinearColor PedestalColor = bIsRed
		? FLinearColor(0.14f, 0.16f, 0.20f, 1.f)
		: FLinearColor(0.04f, 0.06f, 0.10f, 1.f);
	const FLinearColor ColumnColor = bIsRed
		? FLinearColor(0.08f, 0.11f, 0.16f, 1.f)
		: FLinearColor(0.025f, 0.04f, 0.075f, 1.f);

	// Higher tiers (T3/T4) infuse gold/overclock plasma intensity into the trim
	const FLinearColor TrimTint = (TowerTier >= 3)
		? FMath::Lerp(Tint, KWColors::Hex(TEXT("FFC83D")), TowerTier == 4 ? 0.50f : 0.28f)
		: Tint;

	if (ArmorMid)
	{
		ArmorMid->SetVectorParameterValue(TEXT("BaseColor"), PedestalColor);
		ArmorMid->SetVectorParameterValue(TEXT("Color"), PedestalColor);
		ArmorMid->SetScalarParameterValue(TEXT("Metallic"), 0.78f);
		ArmorMid->SetScalarParameterValue(TEXT("Roughness"), 0.28f);
	}
	if (ColumnMid)
	{
		ColumnMid->SetVectorParameterValue(TEXT("BaseColor"), ColumnColor);
		ColumnMid->SetVectorParameterValue(TEXT("Color"), ColumnColor);
		ColumnMid->SetScalarParameterValue(TEXT("Metallic"), 0.65f);
		ColumnMid->SetScalarParameterValue(TEXT("Roughness"), 0.34f);
	}
	if (CoreGlowMid)
	{
		CoreGlowMid->SetVectorParameterValue(TEXT("Color"), Tint * 5.5f);
		CoreGlowMid->SetScalarParameterValue(TEXT("Intensity"), 7.5f + 1.5f * (float)TowerTier);
		CoreGlowMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.22f);
		CoreGlowMid->SetScalarParameterValue(TEXT("PulseSpeed"), 2.0f);
	}
	if (TrimGlowMid)
	{
		TrimGlowMid->SetVectorParameterValue(TEXT("Color"), TrimTint * 4.5f);
		TrimGlowMid->SetScalarParameterValue(TEXT("Intensity"), 6.0f + 1.0f * (float)TowerTier);
		TrimGlowMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.18f);
		TrimGlowMid->SetScalarParameterValue(TEXT("PulseSpeed"), 1.6f);
	}
	if (MuzzleGlowMid)
	{
		MuzzleGlowMid->SetVectorParameterValue(TEXT("Color"), Tint * 6.5f);
		MuzzleGlowMid->SetScalarParameterValue(TEXT("Intensity"), 8.5f);
	}
	if (TowerLight)
	{
		TowerLight->SetLightColor(Tint);
	}
	UpdateRangeRingVisual(0.f);
}

FVector AKWDefenseTower::GetMuzzleWorldLocation() const
{
	if (MuzzleCrystal)
	{
		return MuzzleCrystal->GetComponentLocation();
	}
	return GetActorLocation() + FVector(0.f, 0.f, 152.f);
}

bool AKWDefenseTower::IsUnitInAttackRange(const AKWUnitBase* Unit) const
{
	if (!Unit || !Unit->IsTargetable())
	{
		return false;
	}
	if (const AKWHeroCharacter* Hero = Cast<AKWHeroCharacter>(Unit); Hero && Hero->GetInvisibleRemaining() > 0.f)
	{
		return false;
	}
	const float EffectiveRange = AttackRangeCm + Unit->GetUnitRadius();
	return FVector::DistSquared2D(GetActorLocation(), Unit->GetActorLocation()) <= EffectiveRange * EffectiveRange;
}

bool AKWDefenseTower::HasTrueSightOver(const FVector& WorldLocation) const
{
	if (bDead || IsActorBeingDestroyed())
	{
		return false;
	}
	return FVector::DistSquared2D(GetActorLocation(), WorldLocation) <= TrueSightRadiusCm * TrueSightRadiusCm;
}

void AKWDefenseTower::NotifyHeroDamagedByHero(UWorld* World, AKWHeroCharacter* Attacker, AKWHeroCharacter* Victim)
{
	if (!World || !Attacker || !Victim || Attacker == Victim)
	{
		return;
	}
	if (!Attacker->IsTargetable() || !Victim->IsTargetable() || Attacker->GetTeam() == Victim->GetTeam())
	{
		return;
	}

	AKWInhibitor::NotifyHeroDamagedByHero(World, Attacker, Victim);
	for (TActorIterator<AKWDefenseTower> It(World); It; ++It)
	{
		AKWDefenseTower* Tower = *It;
		if (!Tower || !Tower->IsTargetable() || !Tower->HasAuthority())
		{
			continue;
		}
		// Allied tower of Victim (hostile to Attacker) switches immediately when Attacker attacks an allied hero
		if (Tower->GetTeam() == Victim->GetTeam() && Tower->GetTeam() != Attacker->GetTeam())
		{
			if (Tower->bSkybridgeRules)
			{
				// On Skybridge ARAM: any enemy hero inside tower attack range damaging an allied hero defending under or near the tower draws immediate sticky aggro.
				const float AllyProtectRange = Tower->AttackRangeCm + Victim->GetUnitRadius() + 650.f;
				const bool bVictimNearTower = Tower->IsUnitInAttackRange(Victim)
					|| FVector::DistSquared2D(Tower->GetActorLocation(), Victim->GetActorLocation()) <= AllyProtectRange * AllyProtectRange;
				if (Tower->IsUnitInAttackRange(Attacker) && bVictimNearTower)
				{
					Tower->TriggerHeroAggro(Attacker, 9999.f);
				}
			}
			else if (Tower->IsUnitInAttackRange(Attacker) && Tower->IsUnitInAttackRange(Victim))
			{
				Tower->TriggerHeroAggro(Attacker, 3.5f);
			}
		}
	}
}

void AKWDefenseTower::TriggerHeroAggro(AKWUnitBase* Attacker, float DurationSec)
{
	if (bDead || !Attacker || !Attacker->IsTargetable() || Attacker->GetTeam() == TeamId)
	{
		return;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const bool bWasAlreadyOnAttacker = bHeroAggroActive && AggroHeroTarget.Get() == Attacker;
	// On Skybridge ARAM, once locked onto an enemy hero who attacked an ally, keep focus on that diver until they leave range or die
	// (prevents tag-team tapping from resetting consecutive-hit damage ramp).
	if (bSkybridgeRules && bHeroAggroActive && !bWasAlreadyOnAttacker)
	{
		if (AKWUnitBase* ExistingAggro = AggroHeroTarget.Get(); ExistingAggro && IsUnitInAttackRange(ExistingAggro))
		{
			return;
		}
	}

	// Reset same-target damage ramp if shifting onto a new hero target (keep existing stacks if already hitting Attacker!)
	if (bSkybridgeRules && LastRampTarget.Get() != Attacker)
	{
		ConsecutiveHitStacks = 0;
		LastRampTarget.Reset();
		LastRampShotTime = 0.0;
	}

	AggroHeroTarget = Attacker;
	HeroAggroUntil = bSkybridgeRules ? (World->GetTimeSeconds() + 9999.0) : (World->GetTimeSeconds() + FMath::Max(0.5f, DurationSec));
	ReplicatedTarget = Attacker;
	bHeroAggroActive = true;
	bTargetingHero = true;
	AggroPulseAlpha = 1.f;

	if (!bWasAlreadyOnAttacker)
	{
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayWorldSfx(TEXT("robot_sound"), GetActorLocation(), 1.38f, 0.72f);
		}
		if (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = World->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("robot_sound"), GetActorLocation(), 1.38f);
			}
		}
	}
}

AKWUnitBase* AKWDefenseTower::AcquireTarget(double Now)
{
	// 1. Active hero-aggro override (triggered when an enemy hero attacks an allied hero)
	if (bHeroAggroActive && (bSkybridgeRules || Now < HeroAggroUntil))
	{
		AKWUnitBase* Aggro = AggroHeroTarget.Get();
		if (Aggro && IsUnitInAttackRange(Aggro))
		{
			bHeroAggroActive = true;
			bTargetingHero = true;
			return Aggro;
		}
	}

	// Hero aggro expired or target died / fled range
	AggroHeroTarget.Reset();
	HeroAggroUntil = 0.0;
	bHeroAggroActive = false;

	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		bTargetingHero = false;
		return nullptr;
	}

	AKWUnitBase* Cur = ReplicatedTarget.Get();

	if (bSkybridgeRules)
	{
		// Skybridge ARAM priority:
		//  - Keep lock on current valid in-range target so consecutive-hit damage ramp builds cleanly (unless hero-aggro shifts it above).
		//  - When acquiring a new target, attack the SINGLE CLOSEST valid enemy (hero or minion, purely by distance).
		if (Cur && Cur->GetTeam() != TeamId && Cur->GetTeam() != KWTeam::Neutral
			&& (Cur->GetKind() == EKWUnitKind::Minion || Cur->GetKind() == EKWUnitKind::Hero)
			&& IsUnitInAttackRange(Cur))
		{
			bTargetingHero = (Cur->GetKind() == EKWUnitKind::Hero);
			return Cur;
		}

		AKWUnitBase* ClosestEnemy = nullptr;
		double BestDistSq = BIG_NUMBER;
		const FVector MyLoc = GetActorLocation();
		for (const TObjectPtr<AKWUnitBase>& UnitPtr : Events->GetUnits())
		{
			AKWUnitBase* U = UnitPtr.Get();
			if (!U || U->GetTeam() == TeamId || U->GetTeam() == KWTeam::Neutral || !IsUnitInAttackRange(U))
			{
				continue;
			}
			const EKWUnitKind UnitKind = U->GetKind();
			if (UnitKind != EKWUnitKind::Minion && UnitKind != EKWUnitKind::Hero)
			{
				continue;
			}
			const double DistSq = FVector::DistSquared2D(MyLoc, U->GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				ClosestEnemy = U;
			}
		}

		bTargetingHero = ClosestEnemy && (ClosestEnemy->GetKind() == EKWUnitKind::Hero);
		return ClosestEnemy;
	}

	// 2. Classic 3-Lane Dota 2 priority: Enemy Minions/Creeps FIRST; Enemy Heroes ONLY when zero minions are in range!
	AKWUnitBase* StickyMinion = (Cur && Cur->GetKind() == EKWUnitKind::Minion && Cur->GetTeam() != TeamId && IsUnitInAttackRange(Cur)) ? Cur : nullptr;
	AKWUnitBase* StickyHero = (Cur && Cur->GetKind() == EKWUnitKind::Hero && Cur->GetTeam() != TeamId && IsUnitInAttackRange(Cur)) ? Cur : nullptr;

	AKWUnitBase* ClosestMinion = nullptr;
	double BestMinionDistSq = BIG_NUMBER;
	AKWUnitBase* ClosestHero = nullptr;
	double BestHeroDistSq = BIG_NUMBER;

	const FVector MyLoc = GetActorLocation();
	for (const TObjectPtr<AKWUnitBase>& UnitPtr : Events->GetUnits())
	{
		AKWUnitBase* U = UnitPtr.Get();
		if (!U || U->GetTeam() == TeamId || U->GetTeam() == KWTeam::Neutral || !IsUnitInAttackRange(U))
		{
			continue;
		}
		const EKWUnitKind UnitKind = U->GetKind();
		if (UnitKind == EKWUnitKind::Minion)
		{
			const double DistSq = FVector::DistSquared2D(MyLoc, U->GetActorLocation());
			if (DistSq < BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				ClosestMinion = U;
			}
		}
		else if (UnitKind == EKWUnitKind::Hero)
		{
			const double DistSq = FVector::DistSquared2D(MyLoc, U->GetActorLocation());
			if (DistSq < BestHeroDistSq)
			{
				BestHeroDistSq = DistSq;
				ClosestHero = U;
			}
		}
	}

	if (ClosestMinion)
	{
		bTargetingHero = false;
		return StickyMinion ? StickyMinion : ClosestMinion;
	}
	if (ClosestHero)
	{
		bTargetingHero = true;
		return StickyHero ? StickyHero : ClosestHero;
	}

	bTargetingHero = false;
	return nullptr;
}

float AKWDefenseTower::AdvanceTargetRamp(AKWUnitBase* Target)
{
	const bool bHeroTarget = Target && Target->IsHero();
	float RampMult = 1.f;
	if (bSkybridgeRules || bHeroTarget)
	{
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		const int32 Cap = bHeroTarget ? HeroMaxRampStacks : MaxRampStacks;
		if (LastRampTarget.Get() == Target && (Now - LastRampShotTime) <= 4.0)
		{
			ConsecutiveHitStacks = FMath::Min(ConsecutiveHitStacks + 1, Cap);
		}
		else
		{
			LastRampTarget = Target;
			ConsecutiveHitStacks = 0;
		}
		LastRampShotTime = Now;
		if (bSkybridgeRules && !bHeroTarget)
		{
			RampMult = 1.f + (float)ConsecutiveHitStacks * SameTargetRampPerHit;
		}
	}

	return RampMult;
}

void AKWDefenseTower::FirePlasmaBolt(AKWUnitBase* Target)
{
	if (!Target || !Target->IsTargetable())
	{
		return;
	}

	const float BaseDamage = Attributes ? Attributes->GetAttackDamage() : 130.f;
	// Heroes: on top of the base damage every shot burns HeroCurrentHpDamagePct (30%) of the hero's current HP, +10 points
	// for each consecutive shot on the same hero (up to 80%; see GetHeroHpShare, applied in UKWCombat::ApplyDamage).
	// Minions and monsters keep the flat base damage (and the Skybridge ramp).
	const float RampMult = AdvanceTargetRamp(Target);

	FKWDamageSpec Spec;
	Spec.RawAmount = BaseDamage * RampMult;
	if (bFortifiedNoMinions)
	{
		Spec.RawAmount *= FMath::Max(1.f, NoMinionDamageMultiplier);
	}
	Spec.Type = EKWDamageType::Physical;
	Spec.Slot = EKWSkillSlot::Basic;
	Spec.bBasicAttack = false;
	Spec.ArmorPenPct = DefensePenetrationPct;

	const FLinearColor TeamCol = KWTeam::Color(TeamId);
	FLinearColor BoltColor = bHeroAggroActive
		? KWColors::Hex(TEXT("FF3B30"))
		: FMath::Lerp(TeamCol, KWColors::Hex(TEXT("00E5FF")), 0.25f);
	if (bSkybridgeRules && ConsecutiveHitStacks > 0)
	{
		const float HeatAlpha = FMath::Clamp((float)ConsecutiveHitStacks / (float)FMath::Max(1, MaxRampStacks), 0.f, 1.f);
		const FLinearColor WarmHeat = KWColors::Hex(TEXT("FF9E2C"));
		const FLinearColor MaxHeat = KWColors::Hex(TEXT("FF243C"));
		BoltColor = FMath::Lerp(WarmHeat, MaxHeat, HeatAlpha);
	}
	if (bFortifiedNoMinions)
	{
		// Molten gold-crimson bolt tint so lethal Backdoor Fortification shots read immediately.
		const FLinearColor MoltenGold = KWColors::Hex(TEXT("F59E0B"));
		const FLinearColor MoltenCrimson = KWColors::Hex(TEXT("FF243C"));
		const float HeatBlend = (bSkybridgeRules && ConsecutiveHitStacks > 0)
			? FMath::Clamp(0.45f + 0.55f * ((float)ConsecutiveHitStacks / (float)FMath::Max(1, MaxRampStacks)), 0.f, 1.f)
			: (bHeroAggroActive ? 0.65f : 0.42f);
		BoltColor = FMath::Lerp(MoltenGold, MoltenCrimson, HeatBlend);
	}

	const FVector MuzzleLoc = GetMuzzleWorldLocation();
	const FVector TargetLoc = Target->GetActorLocation();

	// Fire homing plasma projectile (falls back to direct damage if projectile pool unavailable)
	AKWProjectile* Bolt = UKWProjectilePool::Fire(this, Target, Spec, BoltColor, 2600.f);
	if (!Bolt)
	{
		UKWCombat::ApplyDamage(this, Target, Spec);
	}
	else
	{
		Bolt->SetActorLocation(MuzzleLoc);
	}

	// Crisp plasma muzzle discharge VFX (scales slightly larger as heat stacks build or while fortified)
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const float MuzzleScale = 0.55f + (bSkybridgeRules ? 0.14f * (float)ConsecutiveHitStacks : 0.f) + (bFortifiedNoMinions ? 0.16f : 0.f);
		Events->SpawnVfx(TEXT("NS_HitImpact"), MuzzleLoc, (TargetLoc - MuzzleLoc).Rotation(), BoltColor, MuzzleScale, 45.f + 12.f * (float)ConsecutiveHitStacks);
	}

	// Tower plasma fire SFX (pitch rises slightly as same-target ramp stacks climb on Skybridge ARAM)
	const float RampPitchBoost = bSkybridgeRules ? (0.06f * (float)ConsecutiveHitStacks) : 0.f;
	const float Pitch = FMath::Clamp(1.12f - 0.08f * (float)(TowerTier - 1) + RampPitchBoost, 0.78f, 1.40f);
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("laser_gun"), MuzzleLoc, Pitch, 0.85f);
	}
	if (UWorld* World = GetWorld())
	{
		if (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = World->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("laser_gun"), MuzzleLoc, Pitch);
			}
		}
	}

	MuzzleFlashAlpha = 1.f;
}

void AKWDefenseTower::UpdateTrueSightScan()
{
	UWorld* World = GetWorld();
	if (!World || bDead)
	{
		return;
	}
	// Proactively reveal enemy AKWVisionWards within TrueSightRadiusCm
	for (TActorIterator<AKWVisionWard> It(World); It; ++It)
	{
		AKWVisionWard* Ward = *It;
		if (Ward && !Ward->IsActorBeingDestroyed() && Ward->GetTeam() != TeamId)
		{
			if (HasTrueSightOver(Ward->GetActorLocation()))
			{
				Ward->SetRevealedByTrueSight(true);
			}
		}
	}
}

void AKWDefenseTower::UpdateNoMinionFortification()
{
	if (!HasAuthority())
	{
		return;
	}
	if (bDead || IsActorBeingDestroyed())
	{
		bFortifiedNoMinions = false;
		return;
	}

	bool bEnemyMinionNearby = false;
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FVector MyLoc = GetActorLocation();
		const float CheckRadius = FMath::Max(0.f, NoMinionCheckRadiusCm);
		const float CheckRadiusSq = CheckRadius * CheckRadius;
		for (const TObjectPtr<AKWUnitBase>& UnitPtr : Events->GetUnits())
		{
			const AKWUnitBase* U = UnitPtr.Get();
			if (!U || U->GetKind() != EKWUnitKind::Minion || U->GetTeam() == TeamId || U->GetTeam() == KWTeam::Neutral || !U->IsTargetable())
			{
				continue;
			}
			if (FVector::DistSquared2D(MyLoc, U->GetActorLocation()) <= CheckRadiusSq)
			{
				bEnemyMinionNearby = true;
				break;
			}
		}
	}

	bFortifiedNoMinions = !bEnemyMinionNearby;
}

void AKWDefenseTower::UpdateRangeRingVisual(float DeltaSeconds)
{
	if (!RangeRingMid || bDead)
	{
		return;
	}

	if (AggroPulseAlpha > 0.f)
	{
		AggroPulseAlpha = FMath::Max(0.f, AggroPulseAlpha - DeltaSeconds * 1.4f);
	}

	const bool bAlert = bTargetingHero || bHeroAggroActive || AggroPulseAlpha > 0.05f;
	if (bAlert)
	{
		// Urgent warning red/gold flash when locking onto a hero
		const float FastFlash = 0.5f + 0.5f * FMath::Sin(VisualPhase * 14.f);
		const FLinearColor WarnRed = KWColors::Hex(TEXT("FF243C"));
		const FLinearColor WarnGold = KWColors::Hex(TEXT("FFC83D"));
		const FLinearColor FlashCol = FMath::Lerp(WarnRed, WarnGold, FastFlash);

		RangeRingMid->SetVectorParameterValue(TEXT("Color"), bRangeRingUsesHoloMesh ? FlashCol : (FlashCol * 5.5f));
		RangeRingMid->SetScalarParameterValue(TEXT("Opacity"), FMath::Lerp(0.55f, 0.90f, FMath::Max(FastFlash, AggroPulseAlpha)));
		RangeRingMid->SetScalarParameterValue(TEXT("Intensity"), 9.f + 4.f * AggroPulseAlpha);
	}
	else
	{
		// Subtle steady team-tinted holographic range perimeter
		const float GentlePulse = 0.5f + 0.5f * FMath::Sin(VisualPhase * 2.2f);
		const FLinearColor TeamCol = KWTeam::Color(TeamId);
		RangeRingMid->SetVectorParameterValue(TEXT("Color"), bRangeRingUsesHoloMesh ? TeamCol : (TeamCol * 2.5f));
		RangeRingMid->SetScalarParameterValue(TEXT("Opacity"), FMath::Lerp(0.18f, 0.30f, GentlePulse));
		RangeRingMid->SetScalarParameterValue(TEXT("Intensity"), 4.2f);
	}
}

void AKWDefenseTower::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FallTime >= 0.f && FallTime < SculptedFallSeconds && SculptedMid)
	{
		FallTime += DeltaSeconds;
		const float Alpha = FMath::Clamp(FallTime / SculptedFallSeconds, 0.f, 1.f);
		SculptedMid->SetScalarParameterValue(TEXT("Cut"), FMath::Lerp(SculptedHeight, SculptedRuin, Alpha * Alpha));
		SculptedMid->SetScalarParameterValue(TEXT("Glow"), 1.f - Alpha);
	}
	if (bDead)
	{
		return;
	}

	VisualPhase += DeltaSeconds;
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	// Server-authoritative combat & true-sight loop
	if (HasAuthority())
	{
		const bool bMatchActive = [&]()
		{
			if (const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr)
			{
				return GS->GetPhase() == EKWMatchPhase::Active;
			}
			return true;
		}();

		if (bMatchActive)
		{
			if (Now >= NextTrueSightScanTime)
			{
				UpdateTrueSightScan();
				UpdateNoMinionFortification();
				NextTrueSightScanTime = Now + 0.20;

				const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
				if (!bLateWeakened && LateWeakenTime > 0.f && GS && GS->GetMatchTime() >= LateWeakenTime && AbilitySystem)
				{
					bLateWeakened = true;
					const float OldArmor = AbilitySystem->GetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute());
					const float OldResist = AbilitySystem->GetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute());
					AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), OldArmor * LateDefenseMult);
					AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), OldResist * LateDefenseMult);
					UE_LOG(LogKachiWars, Display, TEXT("KWTower: %s weakened at %.0f s, armor %.1f -> %.1f, magic resist %.3f -> %.3f"), *DisplayName.ToString(),
						GS->GetMatchTime(), OldArmor, GetAttributes()->GetArmor(), OldResist, GetAttributes()->GetMagicResist());
					if (AKWGameMode* GM = World->GetAuthGameMode<AKWGameMode>())
					{
						GM->NotifyTowersWeakened();
					}
				}
			}

			// Dota 2 Backdoor Protection regen: while fortified without AI-controlled enemy lane creeps nearby,
			// the tower slowly regenerates HP so chip backdooring cannot kill it without a push wave.
			if (bFortifiedNoMinions && GetHealth() < GetMaxHealth())
			{
				Heal(150.f * DeltaSeconds, nullptr, false);
			}

			AKWUnitBase* Target = AcquireTarget(Now);
			ReplicatedTarget = Target;

			// Reset Skybridge same-target ramp immediately when target disappears, switches, or cools down
			if (bSkybridgeRules)
			{
				if (!Target || LastRampTarget.Get() != Target || (ConsecutiveHitStacks > 0 && (Now - LastRampShotTime) > 4.0))
				{
					ConsecutiveHitStacks = 0;
					LastRampTarget.Reset();
				}
			}

			if (Target && Now >= NextAttackTime)
			{
				FirePlasmaBolt(Target);
				NextAttackTime = Now + FMath::Max(0.25f, AttackInterval);
			}
		}
		else
		{
			ReplicatedTarget = nullptr;
			bHeroAggroActive = false;
			bTargetingHero = false;
			ConsecutiveHitStacks = 0;
			LastRampTarget.Reset();
		}
	}

	// Visual turret tracking & plasma pulse (runs on server + clients)
	if (TurretPivot)
	{
		float DesiredYaw = CurrentTurretYaw;
		if (AKWUnitBase* Target = ReplicatedTarget.Get(); Target && Target->IsTargetable())
		{
			const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
			const double WorldYaw = FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X));
			DesiredYaw = (float)(WorldYaw - GetActorRotation().Yaw);
		}
		else
		{
			// Slow sentry idle sweep
			DesiredYaw = FMath::Sin(VisualPhase * 0.55f) * 42.f;
		}
		CurrentTurretYaw = FMath::FixedTurn(CurrentTurretYaw, DesiredYaw, DeltaSeconds * 540.f);
		TurretPivot->SetRelativeRotation(FRotator(0.f, CurrentTurretYaw, 0.f));
	}

	if (TierEnergyCore)
	{
		TierEnergyCore->SetRelativeLocation(FVector(0.f, 0.f, 22.f + FMath::Sin(VisualPhase * 2.4f) * 7.f));
	}

	if (MuzzleFlashAlpha > 0.f)
	{
		MuzzleFlashAlpha = FMath::Max(0.f, MuzzleFlashAlpha - DeltaSeconds * 5.f);
		if (MuzzleCrystal)
		{
			const float S = 0.46f + 0.34f * MuzzleFlashAlpha;
			MuzzleCrystal->SetRelativeScale3D(FVector(S));
		}
		if (MuzzleGlowMid)
		{
			const FLinearColor TeamCol = KWTeam::Color(TeamId);
			MuzzleGlowMid->SetVectorParameterValue(TEXT("Color"), TeamCol * (6.5f + 12.f * MuzzleFlashAlpha));
		}
	}

	if (TowerLight && bSkybridgeRules)
	{
		const float HeatAlpha = FMath::Clamp((float)ConsecutiveHitStacks / (float)FMath::Max(1, MaxRampStacks), 0.f, 1.f);
		const FLinearColor BaseCol = KWTeam::Color(TeamId);
		const FLinearColor HeatCol = FMath::Lerp(BaseCol, KWColors::Hex(TEXT("FF3B30")), bHeroAggroActive ? FMath::Max(0.65f, HeatAlpha) : HeatAlpha);
		TowerLight->SetLightColor(HeatCol);
		TowerLight->SetIntensity((bUseAuthoredVisuals ? 8500.f : 6000.f) + 3200.f * (float)ConsecutiveHitStacks + 4000.f * MuzzleFlashAlpha);
	}

	UpdateRangeRingVisual(DeltaSeconds);
}

void AKWDefenseTower::ApplyDestroyedVisualState()
{
	if (SculptedBody && FallTime < 0.f)
	{
		FallTime = 0.f;
		if (BasePedestal)
		{
			BasePedestal->SetHiddenInGame(true);
		}
	}
	for (UStaticMeshComponent* Comp : { PedestalTrim.Get(), PylonColumn.Get(), TierEnergyCore.Get(), TierRingLow.Get(), TierRingHigh.Get(), TurretHead.Get(), TurretBarrel.Get(), MuzzleCrystal.Get(), RangeRing.Get() })
	{
		if (Comp)
		{
			Comp->SetVisibility(false);
		}
	}
	if (BasePedestal)
	{
		BasePedestal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BasePedestal->SetRelativeScale3D(FVector(3.10f, 3.10f, 0.28f));
		if (bUseAuthoredVisuals)
		{
			BasePedestal->SetVisibility(false, true);
			BasePedestal->SetHiddenInGame(true, true);
		}
	}
	if (bUseAuthoredVisuals)
	{
		if (UWorld* World = GetWorld())
		{
			const FVector MyLoc = GetActorLocation();
			for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
			{
				AStaticMeshActor* SMA = *It;
				if (!SMA || FVector::DistSquared2D(SMA->GetActorLocation(), MyLoc) > FMath::Square(260.f))
				{
					continue;
				}
				const UStaticMeshComponent* Comp = SMA->GetStaticMeshComponent();
				const UStaticMesh* TowerMesh = Comp ? Comp->GetStaticMesh() : nullptr;
				if (TowerMesh && TowerMesh->GetName().Contains(TEXT("SkyTower"), ESearchCase::IgnoreCase))
				{
					SMA->SetActorHiddenInGame(true);
				}
			}
		}
	}
	if (TowerLight)
	{
		TowerLight->SetIntensity(0.f);
		TowerLight->SetVisibility(false);
	}
}

void AKWDefenseTower::Die(AKWUnitBase* Killer)
{
	if (bDead)
	{
		return;
	}

	AggroHeroTarget.Reset();
	HeroAggroUntil = 0.0;
	LastRampTarget.Reset();
	LastRampShotTime = 0.0;
	ConsecutiveHitStacks = 0;
	ReplicatedTarget = nullptr;
	bHeroAggroActive = false;
	bTargetingHero = false;
	bFortifiedNoMinions = false;

	const uint8 DestroyingTeam = (TeamId == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;

	// Award team gold bounty & XP to every hero on the destroying team
	if (HasAuthority())
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			for (AKWUnitBase* U : Events->GetUnits())
			{
				if (AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U))
				{
					if (H->GetTeam() == DestroyingTeam)
					{
						H->AddGold(TeamGoldBounty);
						H->AddXp(TeamXpBounty);
					}
				}
			}
		}

		if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
		{
			int32 SkySizeBonusPct = 0;
			if (AKWWaveManager* WM = GM->GetWaveManager())
			{
				WM->NotifyEnemyTowerDestroyed(DestroyingTeam, TowerTier, LaneId);
				if (GM->IsSkybridgeMap())
				{
					SkySizeBonusPct = FMath::RoundToInt((WM->GetSkybridgeMinionScale(DestroyingTeam) - 1.f) * 100.f);
				}
			}

			const FString LaneDesc = (TowerTier == 4)
				? TEXT("Core Guardian")
				: FString::Printf(TEXT("%s Lane"), *LaneId.ToString());
			const FText Title = FText::FromString(FString::Printf(TEXT("TIER %d TOWER DESTROYED!"), TowerTier));
			const FText Sub = (SkySizeBonusPct > 0)
				? FText::FromString(FString::Printf(
					TEXT("%s %s Tower felled — %s team +%dg & minions grow +%d%% larger!"),
					*KWTeam::Name(TeamId),
					*LaneDesc,
					*KWTeam::Name(DestroyingTeam),
					FMath::RoundToInt(TeamGoldBounty),
					SkySizeBonusPct))
				: FText::FromString(FString::Printf(
					TEXT("%s %s Tower felled — %s team earns +%dg!"),
					*KWTeam::Name(TeamId),
					*LaneDesc,
					*KWTeam::Name(DestroyingTeam),
					FMath::RoundToInt(TeamGoldBounty)));
			GM->AnnounceObjective(TEXT("tower_destroyed"), Title, Sub, KWTeam::Color(DestroyingTeam), DestroyingTeam, 9);
		}
	}

	// Dramatic explosion VFX & SFX
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_CoreExplosion"), GetFeetLocation(), FRotator::ZeroRotator, KWTeam::Color(TeamId), 1.35f, KW_M(4.5f));
		Events->SpawnVfx(TEXT("NS_PillarBreak"), GetActorLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("FF8A3D")), 1.25f, 180.f);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("large_explosion"), GetActorLocation(), 0.90f, 1.0f, true);
	}
	if (UWorld* World = GetWorld())
	{
		if (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = World->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("large_explosion"), GetActorLocation(), 0.90f);
			}
		}
	}

	ApplyDestroyedVisualState();

	UE_LOG(LogKachiWars, Display, TEXT("KWTower: %s destroyed by %s -> %s team +%dg"),
		*DisplayName.ToString(),
		Killer ? *Killer->GetDisplayName().ToString() : TEXT("Minions"),
		*KWTeam::Name(DestroyingTeam),
		FMath::RoundToInt(TeamGoldBounty));

	Super::Die(Killer);
}
