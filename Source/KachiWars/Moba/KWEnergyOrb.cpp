#include "KWEnergyOrb.h"
#include "KachiWars.h"
#include "KWEventsSubsystem.h"
#include "KWTypes.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	bool IsHeadlessOrbServer(const AActor* Actor)
	{
		return !Actor
			|| Actor->GetNetMode() == NM_DedicatedServer
			|| !FApp::CanEverRender()
			|| FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
	}

	UMaterialInterface* LoadOptionalOrbMaterial(const TCHAR* ObjectPath)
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

	FVector SnapOrbToGround(UWorld* World, const FVector& InLoc)
	{
		if (!World)
		{
			return InLoc;
		}
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(KWEnergyOrbGround), false);
		if (World->LineTraceSingleByChannel(Hit, InLoc + FVector(0.f, 0.f, 500.f), InLoc - FVector(0.f, 0.f, 600.f), ECC_WorldStatic, Q))
		{
			return Hit.ImpactPoint;
		}
		return InLoc;
	}
}

AKWEnergyOrb::AKWEnergyOrb()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetNetUpdateFrequency(6.f);
	Tags.AddUnique(TEXT("KW.EnergyOrb"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	OrbPivot = CreateDefaultSubobject<USceneComponent>(TEXT("OrbPivot"));
	OrbPivot->SetupAttachment(Root);
	OrbPivot->SetRelativeLocation(FVector(0.f, 0.f, 58.f));

	// Cooked non-Nanite primitives only (100% WebGPU/Wasm-safe)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloRingMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloRing.SM_KW_HoloRing"));

	bUsesHoloRing = HoloRingMesh.Succeeded();
	UStaticMesh* SphereObj = SphereMesh.Succeeded() ? SphereMesh.Object.Get() : nullptr;
	UStaticMesh* CylObj = CylMesh.Succeeded() ? CylMesh.Object.Get() : nullptr;
	UStaticMesh* RingObj = bUsesHoloRing ? HoloRingMesh.Object.Get() : CylObj;

	auto MakeOrbPart = [](UStaticMeshComponent* Comp, UStaticMesh* MeshObj)
	{
		if (MeshObj)
		{
			Comp->SetStaticMesh(MeshObj);
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(false);
	};

	// Inner bright golden energy core
	OrbCore = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OrbCore"));
	OrbCore->SetupAttachment(OrbPivot);
	MakeOrbPart(OrbCore, SphereObj);

	// Translucent golden-cyan glowing outer halo shell (32..48 cm radius)
	OrbHalo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OrbHalo"));
	OrbHalo->SetupAttachment(OrbPivot);
	MakeOrbPart(OrbHalo, SphereObj);

	// Tilted spinning holographic energy orbit ring
	OrbRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OrbRing"));
	OrbRing->SetupAttachment(OrbPivot);
	OrbRing->SetRelativeRotation(FRotator(28.f, 0.f, -18.f));
	MakeOrbPart(OrbRing, RingObj);

	// Soft ground accent halo directly underneath the landing point
	GroundGlow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GroundGlow"));
	GroundGlow->SetupAttachment(Root);
	GroundGlow->SetRelativeLocation(FVector(0.f, 0.f, 4.f));
	MakeOrbPart(GroundGlow, RingObj);

	// Subtle non-shadowing point light
	OrbLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("OrbLight"));
	OrbLight->SetupAttachment(OrbPivot);
	OrbLight->SetIntensity(2400.f);
	OrbLight->SetAttenuationRadius(260.f);
	OrbLight->SetCastShadows(false);
}

void AKWEnergyOrb::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWEnergyOrb, EnergyValue);
	DOREPLIFETIME(AKWEnergyOrb, TargetLoc);
	DOREPLIFETIME(AKWEnergyOrb, SpawnOrigin);
	DOREPLIFETIME(AKWEnergyOrb, bConsumed);
}

float AKWEnergyOrb::GetVisualRadiusCm() const
{
	// Scales cleanly from 32 cm (1 pt) up to 48 cm (20+ pts)
	const float Alpha = FMath::Clamp((float)(FMath::Max(1, EnergyValue) - 1) / 19.f, 0.f, 1.f);
	return FMath::Lerp(32.f, 48.f, Alpha);
}

AKWEnergyOrb* AKWEnergyOrb::SpawnEnergyOrb(UWorld* World, const FVector& Loc, int32 Amount)
{
	if (!World || Amount <= 0)
	{
		return nullptr;
	}

	const FVector OriginGround = SnapOrbToGround(World, Loc);
	FVector LandLoc = OriginGround;

	// Gentle radial pop-out scatter around the defeat spot, staying safely on the same floor elevation
	const float Angle = FMath::FRandRange(0.f, 2.f * PI);
	const float Dist = FMath::FRandRange(48.f, 118.f);
	const FVector Candidate = OriginGround + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
	const FVector SnappedCandidate = SnapOrbToGround(World, Candidate);
	if (FMath::Abs(SnappedCandidate.Z - OriginGround.Z) <= 165.f)
	{
		LandLoc = SnappedCandidate;
	}

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKWEnergyOrb* Orb = World->SpawnActor<AKWEnergyOrb>(AKWEnergyOrb::StaticClass(), LandLoc, FRotator::ZeroRotator, SP);
	if (Orb)
	{
		Orb->InitOrb(Amount, OriginGround, LandLoc);
	}
	return Orb;
}

AKWEnergyOrb* AKWEnergyOrb::SpawnEnergyOrbInWorld(const UObject* WorldContext, const FVector& Loc, int32 Amount)
{
	return SpawnEnergyOrb(WorldContext ? WorldContext->GetWorld() : nullptr, Loc, Amount);
}

void AKWEnergyOrb::InitOrb(int32 InEnergyValue, const FVector& InSpawnOrigin, const FVector& InTargetLoc)
{
	EnergyValue = FMath::Max(1, InEnergyValue);
	SpawnOrigin = InSpawnOrigin;
	TargetLoc = InTargetLoc.IsZero() ? GetActorLocation() : InTargetLoc;
	bConsumed = false;
	BounceElapsed = 0.f;

	if (HasAuthority())
	{
		// Authority auto-despawn timer (45 s) — zero tick needed on Dedicated Server
		SetLifeSpan(OrbLifetimeSeconds);
		ForceNetUpdate();
	}

	if (!IsHeadlessOrbServer(this))
	{
		EnsureDynamicMaterials();
		ApplyOrbScaleAndMaterials();
		UpdateVisualTransform(0.f);
	}
}

int32 AKWEnergyOrb::ConsumeOrb()
{
	if (!HasAuthority() || bConsumed)
	{
		return 0;
	}

	bConsumed = true;
	const int32 Value = EnergyValue;

	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_HitImpact"), GetActorLocation() + FVector(0.f, 0.f, 54.f), FRotator::ZeroRotator,
			KWColors::Hex(TEXT("38BDF8")), 0.72f, 80.f);
	}

	SetActorHiddenInGame(true);
	SetActorTickEnabled(false);
	Destroy();
	return Value;
}

void AKWEnergyOrb::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && GetLifeSpan() <= 0.f)
	{
		SetLifeSpan(OrbLifetimeSeconds);
	}

	// Zero Tick overhead on Dedicated / Headless Server (lifetime handled via AActor::SetLifeSpan timer)
	if (IsHeadlessOrbServer(this))
	{
		SetActorTickEnabled(false);
		return;
	}

	if (TargetLoc.IsZero())
	{
		TargetLoc = GetActorLocation();
	}
	if (SpawnOrigin.IsZero())
	{
		SpawnOrigin = TargetLoc;
	}

	const FVector Loc = GetActorLocation();
	VisualPhase = FMath::Fmod(FMath::Abs(Loc.X * 0.017f + Loc.Y * 0.023f), 6.283f);

	if (bConsumed)
	{
		SetActorHiddenInGame(true);
		SetActorTickEnabled(false);
		return;
	}

	EnsureDynamicMaterials();
	ApplyOrbScaleAndMaterials();
	UpdateVisualTransform(0.f);
}

void AKWEnergyOrb::OnRep_OrbConfig()
{
	if (!IsHeadlessOrbServer(this) && !bConsumed)
	{
		EnsureDynamicMaterials();
		ApplyOrbScaleAndMaterials();
		UpdateVisualTransform(0.f);
	}
}

void AKWEnergyOrb::OnRep_Consumed()
{
	if (bConsumed)
	{
		SetActorHiddenInGame(true);
		SetActorTickEnabled(false);
	}
}

void AKWEnergyOrb::EnsureDynamicMaterials()
{
	if (bMaterialsCreated || IsHeadlessOrbServer(this))
	{
		return;
	}
	bMaterialsCreated = true;

	UMaterialInterface* GlowMat = LoadOptionalOrbMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Glow.M_KW_Glow"));
	bUsesGlowMat = (GlowMat != nullptr);
	if (!GlowMat)
	{
		GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}

	UMaterialInterface* HoloMat = LoadOptionalOrbMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Holo.M_KW_Holo"));
	bUsesHoloMat = (HoloMat != nullptr);
	if (!HoloMat)
	{
		HoloMat = GlowMat;
	}

	if (GlowMat && OrbCore)
	{
		CoreMid = OrbCore->CreateDynamicMaterialInstance(0, GlowMat);
	}
	if (HoloMat)
	{
		HaloMid = OrbHalo ? OrbHalo->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		RingMid = OrbRing ? OrbRing->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		GroundMid = GroundGlow ? GroundGlow->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
	}
}

void AKWEnergyOrb::ApplyOrbScaleAndMaterials()
{
	if (IsHeadlessOrbServer(this))
	{
		return;
	}

	const float RadiusCm = GetVisualRadiusCm();
	// BasicShapes/Sphere native radius = 50 cm; SM_KW_HoloRing native radius = 100 cm
	const float CoreScale = (RadiusCm * 0.62f) / 50.f;
	const float HaloScale = RadiusCm / 50.f;
	const float RingScale = bUsesHoloRing ? ((RadiusCm * 1.24f) / 100.f) : ((RadiusCm * 1.24f) / 50.f);
	const float GroundScale = bUsesHoloRing ? ((RadiusCm * 1.15f) / 100.f) : ((RadiusCm * 1.15f) / 50.f);

	if (OrbCore)
	{
		OrbCore->SetRelativeScale3D(FVector(CoreScale));
	}
	if (OrbHalo)
	{
		OrbHalo->SetRelativeScale3D(FVector(HaloScale));
	}
	if (OrbRing)
	{
		OrbRing->SetRelativeScale3D(FVector(RingScale, RingScale, bUsesHoloRing ? 1.f : 0.04f));
	}
	if (GroundGlow)
	{
		GroundGlow->SetRelativeScale3D(FVector(GroundScale, GroundScale, bUsesHoloRing ? 1.f : 0.015f));
	}

	// Radiant Gold core + Cyan-Gold halo (richer golden intensity for larger high-value orbs)
	const float ValueFactor = FMath::Clamp((float)(EnergyValue - 1) / 15.f, 0.f, 1.f);
	const FLinearColor GoldCore = FMath::Lerp(KWColors::Hex(TEXT("FDE047")), KWColors::Hex(TEXT("F59E0B")), ValueFactor * 0.45f);
	const FLinearColor CyanGoldHalo = FMath::Lerp(KWColors::Hex(TEXT("38BDF8")), KWColors::Hex(TEXT("FACC15")), 0.45f + ValueFactor * 0.35f);
	const FLinearColor RingCol = KWColors::Hex(TEXT("67E8F9"));

	if (CoreMid)
	{
		if (bUsesGlowMat)
		{
			CoreMid->SetVectorParameterValue(TEXT("Color"), GoldCore);
			CoreMid->SetScalarParameterValue(TEXT("Intensity"), 7.5f + ValueFactor * 3.0f);
			CoreMid->SetScalarParameterValue(TEXT("PulseSpeed"), 3.2f);
			CoreMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.25f);
			CoreMid->SetScalarParameterValue(TEXT("FlowAmount"), 0.f);
		}
		else
		{
			CoreMid->SetVectorParameterValue(TEXT("Color"), GoldCore * (5.5f + ValueFactor * 2.5f));
		}
	}

	auto SetOrbHolo = [this](UMaterialInstanceDynamic* Mid, const FLinearColor& Col, float Intensity, float Opacity, float Fresnel)
	{
		if (!Mid)
		{
			return;
		}
		if (bUsesHoloMat)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Col);
			Mid->SetScalarParameterValue(TEXT("Intensity"), Intensity);
			Mid->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			Mid->SetScalarParameterValue(TEXT("VerticalFade"), 0.f);
			Mid->SetScalarParameterValue(TEXT("FadeHeight"), 100.f);
			Mid->SetScalarParameterValue(TEXT("ScanSpacing"), 18.f);
			Mid->SetScalarParameterValue(TEXT("ScanSpeed"), 1.6f);
			Mid->SetScalarParameterValue(TEXT("ScanAmount"), 0.25f);
			Mid->SetScalarParameterValue(TEXT("FresnelAmount"), Fresnel);
			Mid->SetScalarParameterValue(TEXT("PulseSpeed"), 3.0f);
			Mid->SetScalarParameterValue(TEXT("PulseAmp"), 0.20f);
		}
		else
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Col * FMath::Max(0.2f, Intensity * Opacity));
		}
	};

	SetOrbHolo(HaloMid, CyanGoldHalo, 4.8f + ValueFactor * 1.8f, 0.44f, 0.90f);
	SetOrbHolo(RingMid, RingCol, 5.5f, 0.72f, 0.25f);
	SetOrbHolo(GroundMid, CyanGoldHalo, 3.6f, 0.48f, 0.f);

	if (OrbLight)
	{
		OrbLight->SetLightColor(FMath::Lerp(GoldCore, RingCol, 0.35f));
		OrbLight->SetIntensity(2200.f + ValueFactor * 1600.f);
		OrbLight->SetAttenuationRadius(230.f + RadiusCm * 2.f);
	}
}

void AKWEnergyOrb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bConsumed || IsHeadlessOrbServer(this))
	{
		return;
	}
	UpdateVisualTransform(DeltaSeconds);
}

void AKWEnergyOrb::UpdateVisualTransform(float DeltaSeconds)
{
	VisualPhase += DeltaSeconds;
	if (BounceElapsed < BounceDurationSeconds)
	{
		BounceElapsed = FMath::Min(BounceDurationSeconds, BounceElapsed + DeltaSeconds);
	}

	const float RadiusCm = GetVisualRadiusCm();
	const float BaseHoverZ = RadiusCm + 24.f;
	const float BobZ = 10.f * FMath::Sin(VisualPhase * 3.4f);

	FVector PivotRelLoc(0.f, 0.f, BaseHoverZ + BobZ);
	if (BounceElapsed < BounceDurationSeconds)
	{
		const float T = BounceElapsed / BounceDurationSeconds;
		const float SmoothT = FMath::InterpEaseOut(0.f, 1.f, T, 2.0f);
		const FVector StartOffset = SpawnOrigin - TargetLoc;
		const float ArcZ = 92.f * FMath::Sin(T * PI);
		PivotRelLoc = FMath::Lerp(StartOffset + FVector(0.f, 0.f, BaseHoverZ * 0.8f), FVector(0.f, 0.f, BaseHoverZ), SmoothT) + FVector(0.f, 0.f, ArcZ);
	}

	if (OrbPivot)
	{
		OrbPivot->SetRelativeLocation(PivotRelLoc);
		OrbPivot->SetRelativeRotation(FRotator(0.f, VisualPhase * 115.f, 0.f));
	}
	if (OrbRing)
	{
		OrbRing->SetRelativeRotation(FRotator(28.f + 12.f * FMath::Sin(VisualPhase * 2.1f), -VisualPhase * 165.f, -18.f * FMath::Cos(VisualPhase * 1.8f)));
	}
}
