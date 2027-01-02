#include "KWFogOfWar.h"
#include "KachiWars.h"
#include "KWAudioSubsystem.h"
#include "KWDefenseTower.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "KWMinion.h"
#include "KWPlayerController.h"
#include "KWStructures.h"
#include "KWUnitBase.h"

#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "PixelFormat.h"
#include "RHITypes.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int8 NoPitIndex = -1;
	TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<AKWFogOfWarManager>> GFogOfWarManagers;

	void PruneInvalidManagers()
	{
		for (auto It = GFogOfWarManagers.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid() || !It.Value().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}

	bool IsHeadlessDedicatedServer(const UWorld* World)
	{
		return !World
			|| World->GetNetMode() == NM_DedicatedServer
			|| !FApp::CanEverRender()
			|| FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
	}

	UMaterialInterface* LoadOptionalMaterial(const TCHAR* ObjectPath)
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

	FVector SnapPointToStaticGround(UWorld* World, const FVector& Location)
	{
		if (!World)
		{
			return Location;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(KWWardSnap), false);
		for (TActorIterator<AKWUnitBase> It(World); It; ++It)
		{
			Params.AddIgnoredActor(*It);
		}
		FHitResult Hit;
		const FVector Start(Location.X, Location.Y, Location.Z + 450.f);
		const FVector End(Location.X, Location.Y, Location.Z - 700.f);
		if (World->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			return FVector(Location.X, Location.Y, Hit.ImpactPoint.Z);
		}
		return Location;
	}
}

// =====================================================================================================================
// AKWVisionWard
// =====================================================================================================================

AKWVisionWard::AKWVisionWard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	bAlwaysRelevant = true;
	Tags.AddUnique(TEXT("KW.Ward"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloRingMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloRing.SM_KW_HoloRing"));

	auto SetupNoCol = [](UStaticMeshComponent* Comp)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(false);
	};

	BasePedestal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BasePedestal"));
	BasePedestal->SetupAttachment(Root);
	BasePedestal->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
	BasePedestal->SetRelativeScale3D(FVector(0.52f, 0.52f, 0.20f));
	if (CylMesh.Succeeded()) BasePedestal->SetStaticMesh(CylMesh.Object);
	SetupNoCol(BasePedestal);

	BeaconStem = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconStem"));
	BeaconStem->SetupAttachment(Root);
	BeaconStem->SetRelativeLocation(FVector(0.f, 0.f, 62.f));
	BeaconStem->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.92f));
	if (CylMesh.Succeeded()) BeaconStem->SetStaticMesh(CylMesh.Object);
	SetupNoCol(BeaconStem);

	CameraPivot = CreateDefaultSubobject<USceneComponent>(TEXT("CameraPivot"));
	CameraPivot->SetupAttachment(Root);
	CameraPivot->SetRelativeLocation(FVector(0.f, 0.f, 118.f));

	CameraHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CameraHead"));
	CameraHead->SetupAttachment(CameraPivot);
	CameraHead->SetRelativeLocation(FVector(4.f, 0.f, 0.f));
	CameraHead->SetRelativeScale3D(FVector(0.36f, 0.26f, 0.22f));
	if (CubeMesh.Succeeded()) CameraHead->SetStaticMesh(CubeMesh.Object);
	SetupNoCol(CameraHead);

	LensOrb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LensOrb"));
	LensOrb->SetupAttachment(CameraPivot);
	LensOrb->SetRelativeLocation(FVector(24.f, 0.f, 0.f));
	LensOrb->SetRelativeScale3D(FVector(0.20f, 0.20f, 0.20f));
	if (SphereMesh.Succeeded()) LensOrb->SetStaticMesh(SphereMesh.Object);
	SetupNoCol(LensOrb);

	TeamRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TeamRing"));
	TeamRing->SetupAttachment(Root);
	TeamRing->SetRelativeLocation(FVector(0.f, 0.f, 4.f));
	if (HoloRingMesh.Succeeded())
	{
		bRingUsesHoloMesh = true;
		TeamRing->SetStaticMesh(HoloRingMesh.Object);
		TeamRing->SetRelativeScale3D(FVector(1.15f, 1.15f, 1.f));
	}
	else if (CylMesh.Succeeded())
	{
		bRingUsesHoloMesh = false;
		TeamRing->SetStaticMesh(CylMesh.Object);
		TeamRing->SetRelativeScale3D(FVector(2.2f, 2.2f, 0.015f));
	}
	SetupNoCol(TeamRing);

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(CameraPivot);
	BeaconLight->SetRelativeLocation(FVector(0.f, 0.f, 28.f));
	BeaconLight->SetIntensity(4500.f);
	BeaconLight->SetAttenuationRadius(480.f);
	BeaconLight->SetCastShadows(false);
}

void AKWVisionWard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWVisionWard, TeamId);
	DOREPLIFETIME(AKWVisionWard, VisionRadiusCm);
	DOREPLIFETIME(AKWVisionWard, Lifetime);
	DOREPLIFETIME(AKWVisionWard, bTrueSight);
}

void AKWVisionWard::BeginPlay()
{
	Super::BeginPlay();

	if (const UWorld* World = GetWorld())
	{
		ExpireAtTime = World->GetTimeSeconds() + FMath::Max(1.f, Lifetime);
	}
	if (HasAuthority() && Lifetime > 0.f)
	{
		SetLifeSpan(Lifetime);
	}

	ApplyWardVisuals();

	if (AKWFogOfWarManager* Manager = AKWFogOfWarManager::Get(this))
	{
		Manager->RegisterWard(this);
	}
}

void AKWVisionWard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AKWFogOfWarManager* Manager = AKWFogOfWarManager::Get(this))
	{
		Manager->UnregisterWard(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AKWVisionWard::InitWard(uint8 InTeam, bool bInTrueSight, float InRadiusCm, float InLifetime)
{
	TeamId = InTeam;
	bTrueSight = bInTrueSight;
	VisionRadiusCm = FMath::Max(200.f, InRadiusCm);
	Lifetime = FMath::Max(1.f, InLifetime);

	if (const UWorld* World = GetWorld())
	{
		ExpireAtTime = World->GetTimeSeconds() + Lifetime;
	}
	if (HasAuthority())
	{
		SetLifeSpan(Lifetime);
	}

	ApplyWardVisuals();

	if (AKWFogOfWarManager* Manager = AKWFogOfWarManager::Get(this))
	{
		Manager->RegisterWard(this);
		Manager->ForceRefresh();
	}
}

AKWVisionWard* AKWVisionWard::SpawnWardDirect(UWorld* World, uint8 InTeam, const FVector& Location, bool bInTrueSight, float InRadiusCm, float InLifetime)
{
	if (!World)
	{
		return nullptr;
	}
	const FVector GroundLoc = SnapPointToStaticGround(World, Location);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKWVisionWard* Ward = World->SpawnActor<AKWVisionWard>(AKWVisionWard::StaticClass(), GroundLoc, FRotator::ZeroRotator, SP);
	if (Ward)
	{
		Ward->InitWard(InTeam, bInTrueSight, InRadiusCm, InLifetime);
		const FLinearColor VfxColor = bInTrueSight ? KWColors::Hex(TEXT("E879F9")) : KWTeam::Color(InTeam);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(World))
		{
			Events->SpawnVfx(TEXT("NS_Respawn"), GroundLoc, FRotator::ZeroRotator, VfxColor, 0.7f, 140.f);
		}
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(World))
		{
			Audio->PlayWorldSfx(TEXT("item_use"), GroundLoc, bInTrueSight ? 1.25f : 1.05f, 0.8f);
		}
	}
	return Ward;
}

float AKWVisionWard::GetRemainingLifetime() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.f, (float)(ExpireAtTime - World->GetTimeSeconds())) : 0.f;
}

void AKWVisionWard::OnRep_WardVisual()
{
	ApplyWardVisuals();
}

void AKWVisionWard::ApplyWardVisuals()
{
	const FLinearColor TeamColor = KWTeam::Color(TeamId);
	const FLinearColor BeaconColor = bTrueSight ? KWColors::Hex(TEXT("E879F9")) : FMath::Lerp(TeamColor, KWColors::Hex(TEXT("00E5FF")), 0.45f);

	if (!MetalMid)
	{
		UMaterialInterface* MetalMat = LoadOptionalMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Metal.M_KW_Metal"));
		if (!MetalMat)
		{
			MetalMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		if (MetalMat)
		{
			MetalMid = BasePedestal->CreateDynamicMaterialInstance(0, MetalMat);
			if (MetalMid)
			{
				BeaconStem->SetMaterial(0, MetalMid);
				CameraHead->SetMaterial(0, MetalMid);
			}
		}
	}
	if (MetalMid)
	{
		const FLinearColor ChassisCol(0.05f, 0.08f, 0.12f, 1.f);
		MetalMid->SetVectorParameterValue(TEXT("BaseColor"), ChassisCol);
		MetalMid->SetVectorParameterValue(TEXT("Color"), ChassisCol);
		MetalMid->SetScalarParameterValue(TEXT("Metallic"), 0.78f);
		MetalMid->SetScalarParameterValue(TEXT("Roughness"), 0.28f);
	}

	if (!LensMid)
	{
		UMaterialInterface* GlowMat = LoadOptionalMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Glow.M_KW_Glow"));
		if (!GlowMat)
		{
			GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
		}
		if (GlowMat)
		{
			LensMid = LensOrb->CreateDynamicMaterialInstance(0, GlowMat);
		}
	}
	if (LensMid)
	{
		LensMid->SetVectorParameterValue(TEXT("Color"), BeaconColor * 6.f);
		LensMid->SetScalarParameterValue(TEXT("Intensity"), 9.f);
		LensMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.25f);
		LensMid->SetScalarParameterValue(TEXT("PulseSpeed"), 2.4f);
	}

	if (!RingMid)
	{
		UMaterialInterface* RingMat = bRingUsesHoloMesh
			? LoadOptionalMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Holo.M_KW_Holo"))
			: nullptr;
		if (!RingMat)
		{
			RingMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
		}
		if (RingMat)
		{
			RingMid = TeamRing->CreateDynamicMaterialInstance(0, RingMat);
		}
	}
	if (RingMid)
	{
		RingMid->SetVectorParameterValue(TEXT("Color"), bRingUsesHoloMesh ? TeamColor : (TeamColor * 3.5f));
		RingMid->SetScalarParameterValue(TEXT("Opacity"), 0.55f);
		RingMid->SetScalarParameterValue(TEXT("Intensity"), 5.f);
		RingMid->SetScalarParameterValue(TEXT("ScanAmount"), 0.f);
		RingMid->SetScalarParameterValue(TEXT("FresnelAmount"), 0.f);
		RingMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.22f);
		RingMid->SetScalarParameterValue(TEXT("PulseSpeed"), 1.8f);
	}

	if (BeaconLight)
	{
		BeaconLight->SetLightColor(BeaconColor);
	}
}

void AKWVisionWard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ScanPhase += DeltaSeconds;
	if (CameraPivot)
	{
		// Smooth cyber-camera radar sweep + subtle hover pulse
		const float YawDeg = FMath::Sin(ScanPhase * 1.15f) * 65.f + ScanPhase * 18.f;
		const float HoverZ = 118.f + FMath::Sin(ScanPhase * 2.6f) * 4.5f;
		CameraPivot->SetRelativeLocation(FVector(0.f, 0.f, HoverZ));
		CameraPivot->SetRelativeRotation(FRotator(0.f, YawDeg, 0.f));
	}
}

// =====================================================================================================================
// AKWFogOfWarManager
// =====================================================================================================================

AKWFogOfWarManager::AKWFogOfWarManager()
{
	PrimaryActorTick.bCanEverTick = true;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	PrimaryActorTick.TickInterval = 0.05f;
#else
	PrimaryActorTick.TickInterval = 0.f;
#endif
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Terrain-conforming Deferred Decal fog overlay (handles sunken river Z=-180, lanes Z=0, bases Z=+120, high-ground Z=+220)
	FogDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("FogDecal"));
	FogDecal->SetupAttachment(Root);
	FogDecal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	FogDecal->SetSortOrder(10);
	FogDecal->SetVisibility(false);

	// Optional surface plane overlay (activated if a Surface-domain M_FogOfWar material is provided)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	FogPlaneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FogPlaneMesh"));
	FogPlaneMesh->SetupAttachment(Root);
	FogPlaneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FogPlaneMesh->SetCanEverAffectNavigation(false);
	FogPlaneMesh->SetGenerateOverlapEvents(false);
	FogPlaneMesh->SetCastShadow(false);
	FogPlaneMesh->SetVisibility(false);
	if (PlaneMesh.Succeeded())
	{
		FogPlaneMesh->SetStaticMesh(PlaneMesh.Object);
	}
}

void AKWFogOfWarManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWFogOfWarManager, ArenaMin);
	DOREPLIFETIME(AKWFogOfWarManager, ArenaMax);
	DOREPLIFETIME(AKWFogOfWarManager, ReplicatedPits);
	DOREPLIFETIME(AKWFogOfWarManager, ReplicatedGrassZones);
	DOREPLIFETIME(AKWFogOfWarManager, HeroVisionRadiusCm);
	DOREPLIFETIME(AKWFogOfWarManager, MinionVisionRadiusCm);
	DOREPLIFETIME(AKWFogOfWarManager, TowerVisionRadiusCm);
	DOREPLIFETIME(AKWFogOfWarManager, CoreVisionRadiusCm);
}

AKWFogOfWarManager* AKWFogOfWarManager::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	if (TWeakObjectPtr<AKWFogOfWarManager>* Cached = GFogOfWarManagers.Find(World))
	{
		if (Cached->IsValid())
		{
			return Cached->Get();
		}
	}
	for (TActorIterator<AKWFogOfWarManager> It(World); It; ++It)
	{
		if (AKWFogOfWarManager* Found = *It)
		{
			GFogOfWarManagers.Add(World, Found);
			return Found;
		}
	}
	return nullptr;
}

void AKWFogOfWarManager::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (World)
	{
		PruneInvalidManagers();
		GFogOfWarManagers.Add(World, this);

		// Collect any wards that already existed before the manager finished BeginPlay
		for (TActorIterator<AKWVisionWard> It(World); It; ++It)
		{
			RegisterWard(*It);
		}

		// Auto-configure bounds from KW.CameraBounds markers on authority if InitBounds wasn't called yet
		// (remote clients receive exact ArenaMin/ArenaMax via replication + OnRep_Bounds so grid cells stay aligned)
		if (!bBoundsInitialized && HasAuthority())
		{
			FKWArenaMarkers Markers;
			Markers.Gather(World);
			FVector MinPt = FVector::ZeroVector, MaxPt = FVector::ZeroVector;
			if (Markers.Get(TEXT("KW.CameraBounds.Min"), MinPt) && Markers.Get(TEXT("KW.CameraBounds.Max"), MaxPt))
			{
				const double Pad = 200.0;
				ArenaMin = FVector2D(FMath::Min(MinPt.X, MaxPt.X) - Pad, FMath::Min(MinPt.Y, MaxPt.Y) - Pad);
				ArenaMax = FVector2D(FMath::Max(MinPt.X, MaxPt.X) + Pad, FMath::Max(MinPt.Y, MaxPt.Y) + Pad);
			}
			bBoundsInitialized = true;

			// Auto-register sunken river boss pits on 3-lane maps if none were explicitly added yet
			FVector Dummy;
			if (HasAuthority() && ReplicatedPits.Num() == 0 && Markers.Get(TEXT("KW.Map.ThreeLane"), Dummy))
			{
				TArray<FVector> BossMarkers;
				Markers.GetPrefixed(TEXT("KW.Boss."), BossMarkers);
				for (const FVector& BossPt : BossMarkers)
				{
					AddContainmentPit(BossPt, 1050.f);
				}
			}

			// Auto-register brush: oval zones from the placed grass/bush meshes first, then any KW.Bush.* markers left over
			if (HasAuthority() && ReplicatedGrassZones.Num() == 0)
			{
				RegisterGrassActorsFromLevel();
				TArray<FVector> BushMarkers;
				Markers.GetPrefixed(TEXT("KW.Bush."), BushMarkers);
				for (const FVector& BushPt : BushMarkers)
				{
					AddStealthGrassZone(BushPt, 350.f);
				}
			}
		}
	}

	EnsureBuffersAllocated();
	BakeHeightGrid();
	RebuildPitGrid();
	SetupFogTextureAndOverlay();
	UpdateOverlayTransform();
	UpdateVisibility();
	SyncDisplayVisImmediate();
	UploadFogTexture();

	if (World)
	{
		World->GetTimerManager().SetTimer(
			VisibilityTimer,
			this,
			&AKWFogOfWarManager::UpdateVisibility,
			FMath::Max(0.03f, UpdateInterval),
			true,
			FMath::Max(0.03f, UpdateInterval));
	}

	UE_LOG(LogKachiWars, Display, TEXT("KWFogOfWar: ready grid=%dx%d bounds=(%.0f,%.0f)..(%.0f,%.0f) pits=%d overlay=%s"),
		GridSize, GridSize, ArenaMin.X, ArenaMin.Y, ArenaMax.X, ArenaMax.Y, PitZones.Num(),
		bOverlayUsesPlane ? TEXT("SurfacePlane") : TEXT("DeferredDecal"));
}

void AKWFogOfWarManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VisibilityTimer);
		if (TWeakObjectPtr<AKWFogOfWarManager>* Cached = GFogOfWarManagers.Find(World))
		{
			if (Cached->Get() == this)
			{
				GFogOfWarManagers.Remove(World);
			}
		}
	}
	RestoreAllFogHiddenActors();
	Super::EndPlay(EndPlayReason);
}

void AKWFogOfWarManager::OnRep_Bounds()
{
	bBoundsInitialized = true;
	EnsureBuffersAllocated();
	BakeHeightGrid();
	RebuildPitGrid();
	UpdateOverlayTransform();
	UpdateVisibility();
	SyncDisplayVisImmediate();
	UploadFogTexture();
}

void AKWFogOfWarManager::OnRep_Pits()
{
	PitZones.Reset();
	for (const FKWContainmentPit& Pit : ReplicatedPits)
	{
		const FVector2D Ext(Pit.RadiusCm, Pit.RadiusCm);
		PitZones.Add(FBox2D(Pit.Center - Ext, Pit.Center + Ext));
	}
	RebuildPitGrid();
	UpdateVisibility();
}

void AKWFogOfWarManager::OnRep_GrassZones()
{
	UpdateVisibility();
}

void AKWFogOfWarManager::OnRep_VisionRadii()
{
	UpdateVisibility();
}

void AKWFogOfWarManager::AddStealthGrassZone(const FVector& Center, float RadiusCm)
{
	const float SafeRadius = FMath::Max(120.f, RadiusCm);
	const FVector2D Center2D(Center.X, Center.Y);
	for (FKWStealthGrassZone& Existing : ReplicatedGrassZones)
	{
		// A marker sitting on a patch that already has a mesh-matched oval zone must not replace it with a circle
		if (Existing.IsEllipse() ? Existing.Contains(Center2D)
			: FVector2D::DistSquared(Existing.Center, Center2D) <= 180.f * 180.f)
		{
			if (!Existing.IsEllipse())
			{
				Existing.Center = Center2D;
				Existing.RadiusCm = SafeRadius;
			}
			return;
		}
	}
	FKWStealthGrassZone Zone;
	Zone.Center = Center2D;
	Zone.RadiusCm = SafeRadius;
	ReplicatedGrassZones.Add(Zone);
}

void AKWFogOfWarManager::AddStealthGrassEllipse(const FVector& Center, float RadiusX, float RadiusY, float YawDeg)
{
	FKWStealthGrassZone Zone;
	Zone.Center = FVector2D(Center.X, Center.Y);
	Zone.RadiusX = FMath::Max(90.f, RadiusX);
	Zone.RadiusY = FMath::Max(90.f, RadiusY);
	Zone.YawDeg = YawDeg;
	Zone.RadiusCm = FMath::Max(Zone.RadiusX, Zone.RadiusY);
	for (FKWStealthGrassZone& Existing : ReplicatedGrassZones)
	{
		if (FVector2D::DistSquared(Existing.Center, Zone.Center) <= 120.f * 120.f)
		{
			Existing = Zone;
			return;
		}
	}
	ReplicatedGrassZones.Add(Zone);
}

int32 AKWFogOfWarManager::RegisterGrassActorsFromLevel()
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return 0;
	}
	// Blades lean outward past the soil pad; hide only where the bush is visibly dense (League: the brush you see is the brush that hides)
	constexpr float CoreInset = 0.80f;
	int32 Added = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (!A || !A->ActorHasTag(TEXT("KW.Foliage")))
		{
			continue;
		}
		const UStaticMeshComponent* SMC = A->FindComponentByClass<UStaticMeshComponent>();
		const UStaticMesh* Mesh = SMC ? SMC->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			continue;
		}
		const FBox LocalBox = Mesh->GetBoundingBox();
		const FVector Scale = SMC->GetComponentScale().GetAbs();
		const FVector Ext = LocalBox.GetExtent() * Scale;
		const FVector WorldCenter = SMC->GetComponentTransform().TransformPosition(LocalBox.GetCenter());
		AddStealthGrassEllipse(WorldCenter, Ext.X * CoreInset, Ext.Y * CoreInset, SMC->GetComponentRotation().Yaw);
		++Added;
	}
	if (Added > 0)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWFog: %d brush zones matched to placed grass/bush meshes"), Added);
	}
	return Added;
}

int32 AKWFogOfWarManager::FindGrassZoneAt(const FVector& WorldLoc) const
{
	const FVector2D XY(WorldLoc.X, WorldLoc.Y);
	for (int32 i = 0; i < ReplicatedGrassZones.Num(); ++i)
	{
		if (ReplicatedGrassZones[i].Contains(XY))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

bool AKWFogOfWarManager::IsUnitInStealthGrass(const AKWUnitBase* Unit) const
{
	return Unit && Unit->IsTargetable() && FindGrassZoneAt(Unit->GetActorLocation()) != INDEX_NONE;
}

bool AKWFogOfWarManager::IsUnitHiddenInGrass(const AKWUnitBase* Unit, uint8 ViewerTeam) const
{
	if (!Unit || !Unit->IsTargetable() || ViewerTeam > KWTeam::Blue || Unit->GetTeam() == ViewerTeam)
	{
		return false;
	}
	// Only heroes and minions can hide inside stealth grass
	const EKWUnitKind Kind = Unit->GetKind();
	if (Kind != EKWUnitKind::Hero && Kind != EKWUnitKind::Minion)
	{
		return false;
	}
	const FVector UnitLoc = Unit->GetActorLocation();
	const int32 GrassIdx = FindGrassZoneAt(UnitLoc);
	if (GrassIdx == INDEX_NONE)
	{
		return false;
	}
	// Fighting in battle (attacking, casting a skill, or clashing) immediately breaks grass stealth!
	if (Unit->IsBattleRevealed())
	{
		return false;
	}
	// True Sight (allied tower or sentry ward) reveals hidden enemies in grass
	if (HasTrueSightAt(ViewerTeam, UnitLoc))
	{
		return false;
	}
	// League-style brush: only a viewer standing INSIDE the same patch sees in (no proximity "bump" reveal from outside)
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		for (const TObjectPtr<AKWUnitBase>& AllyPtr : Events->GetUnits())
		{
			const AKWUnitBase* Ally = AllyPtr.Get();
			if (!Ally || Ally->GetTeam() != ViewerTeam || !Ally->IsTargetable())
			{
				continue;
			}
			const EKWUnitKind AK = Ally->GetKind();
			if (AK != EKWUnitKind::Hero && AK != EKWUnitKind::Minion)
			{
				continue;
			}
			const FVector AllyLoc = Ally->GetActorLocation();
			if (FindGrassZoneAt(AllyLoc) == GrassIdx)
			{
				return false;
			}
		}
	}
	// Allied Vision Ward placed inside the same grass patch reveals everyone hiding in it
	for (const TWeakObjectPtr<AKWVisionWard>& WardPtr : ActiveWards)
	{
		const AKWVisionWard* Ward = WardPtr.Get();
		if (Ward && !Ward->IsActorBeingDestroyed() && Ward->TeamId == ViewerTeam && FindGrassZoneAt(Ward->GetActorLocation()) == GrassIdx)
		{
			return false;
		}
	}
	return true;
}

bool AKWFogOfWarManager::IsUnitVisibleToTeam(const AKWUnitBase* Unit, uint8 ViewerTeam) const
{
	if (!Unit || ViewerTeam > KWTeam::Blue)
	{
		return true;
	}
	const EKWUnitKind Kind = Unit->GetKind();
	if (Kind == EKWUnitKind::Structure || Kind == EKWUnitKind::Pillar || Unit->GetTeam() == ViewerTeam)
	{
		return true;
	}
	if (const AKWHeroCharacter* Hero = Kind == EKWUnitKind::Hero ? Cast<AKWHeroCharacter>(Unit) : nullptr; Hero && Hero->GetInvisibleRemaining() > 0.f)
	{
		return false;
	}
	const FVector UnitLoc = Unit->GetActorLocation();
	const bool bInVision = IsWorldPointVisible(ViewerTeam, UnitLoc);

	// Battle visibility: enemies actively fighting become immediately visible when seen in battle
	// (breaks stealth grass AND reveals combatants within 24 m battle-sight of any allied unit/structure/ward)
	if (Unit->IsBattleRevealed())
	{
		if (bInVision)
		{
			return true;
		}
		constexpr float BattleSightSq = 2400.f * 2400.f;
		if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			for (const TObjectPtr<AKWUnitBase>& AllyPtr : Events->GetUnits())
			{
				const AKWUnitBase* Ally = AllyPtr.Get();
				if (Ally && Ally->GetTeam() == ViewerTeam && Ally->IsTargetable() &&
					FVector::DistSquared2D(Ally->GetActorLocation(), UnitLoc) <= BattleSightSq)
				{
					return true;
				}
			}
		}
		for (const TWeakObjectPtr<AKWVisionWard>& WardPtr : ActiveWards)
		{
			const AKWVisionWard* Ward = WardPtr.Get();
			if (Ward && !Ward->IsActorBeingDestroyed() && Ward->TeamId == ViewerTeam &&
				FVector::DistSquared2D(Ward->GetActorLocation(), UnitLoc) <= BattleSightSq)
			{
				return true;
			}
		}
	}

	if (!bInVision)
	{
		return false;
	}
	return !IsUnitHiddenInGrass(Unit, ViewerTeam);
}

void AKWFogOfWarManager::InitBounds(FVector2D InMin, FVector2D InMax)
{
	const double MinX = FMath::Min(InMin.X, InMax.X);
	const double MinY = FMath::Min(InMin.Y, InMax.Y);
	const double MaxX = FMath::Max(InMin.X, InMax.X);
	const double MaxY = FMath::Max(InMin.Y, InMax.Y);
	ArenaMin = FVector2D(MinX, MinY);
	ArenaMax = FVector2D(FMath::Max(MinX + 100.0, MaxX), FMath::Max(MinY + 100.0, MaxY));
	bBoundsInitialized = true;

	EnsureBuffersAllocated();
	BakeHeightGrid();
	RebuildPitGrid();
	UpdateOverlayTransform();
	UpdateVisibility();
	SyncDisplayVisImmediate();
	UploadFogTexture();
}

void AKWFogOfWarManager::AddContainmentPit(const FVector& Center, float RadiusCm)
{
	const float SafeRadius = FMath::Max(100.f, RadiusCm);
	const FVector2D Center2D(Center.X, Center.Y);

	// Update existing pit if one was already registered near the same location (prevents duplicates)
	bool bUpdated = false;
	for (int32 i = 0; i < ReplicatedPits.Num(); ++i)
	{
		if (FVector2D::DistSquared(ReplicatedPits[i].Center, Center2D) <= 400.f * 400.f)
		{
			ReplicatedPits[i].Center = Center2D;
			ReplicatedPits[i].RadiusCm = SafeRadius;
			bUpdated = true;
			break;
		}
	}
	if (!bUpdated)
	{
		FKWContainmentPit Pit;
		Pit.Center = Center2D;
		Pit.RadiusCm = SafeRadius;
		ReplicatedPits.Add(Pit);
	}

	PitZones.Reset();
	for (const FKWContainmentPit& Pit : ReplicatedPits)
	{
		const FVector2D Ext(Pit.RadiusCm, Pit.RadiusCm);
		PitZones.Add(FBox2D(Pit.Center - Ext, Pit.Center + Ext));
	}

	RebuildPitGrid();
	bTextureDirty = true;
}

AKWVisionWard* AKWFogOfWarManager::SpawnWard(uint8 Team, const FVector& Location, bool bTrueSight)
{
	AKWVisionWard* Ward = AKWVisionWard::SpawnWardDirect(GetWorld(), Team, Location, bTrueSight);
	if (Ward)
	{
		RegisterWard(Ward);
		UpdateVisibility();
	}
	return Ward;
}

void AKWFogOfWarManager::RegisterWard(AKWVisionWard* Ward)
{
	if (!Ward)
	{
		return;
	}
	for (const TWeakObjectPtr<AKWVisionWard>& Existing : ActiveWards)
	{
		if (Existing.Get() == Ward)
		{
			return;
		}
	}
	ActiveWards.Add(Ward);
}

void AKWFogOfWarManager::UnregisterWard(AKWVisionWard* Ward)
{
	ActiveWards.RemoveAllSwap([Ward](const TWeakObjectPtr<AKWVisionWard>& W)
	{
		return !W.IsValid() || W.Get() == Ward;
	});
}

void AKWFogOfWarManager::ForceRefresh()
{
	UpdateVisibility();
}

void AKWFogOfWarManager::EnsureBuffersAllocated()
{
	GridSize = FMath::Clamp(GridSize, 32, 256);
	const int32 Total = GridSize * GridSize;
	if (HeightGrid.Num() != Total)
	{
		HeightGrid.Init(0.f, Total);
	}
	if (CellPitIndex.Num() != Total)
	{
		CellPitIndex.Init(NoPitIndex, Total);
	}
	for (int32 T = 0; T < 2; ++T)
	{
		if (TeamVis[T].Num() != Total)
		{
			TeamVis[T].Init(VisUnexplored, Total);
		}
	}
	if (DisplayVis.Num() != Total)
	{
		DisplayVis.Init(0.f, Total);
	}
}

void AKWFogOfWarManager::BakeHeightGrid()
{
	EnsureBuffersAllocated();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(KWFogHeightBake), false, this);
	// Exclude all dynamic combat units and wards so only static level terrain/cliffs/walls define elevation
	for (TActorIterator<AKWUnitBase> It(World); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}
	for (TActorIterator<AKWVisionWard> It(World); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}

	const FCollisionObjectQueryParams StaticObj(ECC_WorldStatic);
	for (int32 GY = 0; GY < GridSize; ++GY)
	{
		for (int32 GX = 0; GX < GridSize; ++GX)
		{
			const FVector2D WorldXY = CellToWorldCenter(GX, GY);
			const FVector Start(WorldXY.X, WorldXY.Y, 800.f);
			const FVector End(WorldXY.X, WorldXY.Y, -600.f);
			FHitResult Hit;
			float Z = 0.f;
			if (World->LineTraceSingleByObjectType(Hit, Start, End, StaticObj, Params))
			{
				Z = Hit.ImpactPoint.Z;
			}
			HeightGrid[GY * GridSize + GX] = Z;
		}
	}
	bHeightGridBaked = true;
}

void AKWFogOfWarManager::RebuildPitGrid()
{
	EnsureBuffersAllocated();
	const int32 Total = GridSize * GridSize;
	for (int32 i = 0; i < Total; ++i)
	{
		CellPitIndex[i] = NoPitIndex;
	}
	if (ReplicatedPits.Num() == 0)
	{
		return;
	}
	for (int32 GY = 0; GY < GridSize; ++GY)
	{
		for (int32 GX = 0; GX < GridSize; ++GX)
		{
			const FVector2D Pt = CellToWorldCenter(GX, GY);
			CellPitIndex[GY * GridSize + GX] = FindPitIndexAt(Pt);
		}
	}
}

void AKWFogOfWarManager::SetupFogTextureAndOverlay()
{
	UWorld* World = GetWorld();
	if (IsHeadlessDedicatedServer(World))
	{
		return;
	}

	if (!FogTexture)
	{
		FogTexture = UTexture2D::CreateTransient(GridSize, GridSize, PF_B8G8R8A8, TEXT("T_KWFogOfWar"));
		if (FogTexture)
		{
			FogTexture->SRGB = true;
			FogTexture->CompressionSettings = TC_Default;
			FogTexture->Filter = TF_Bilinear;
			FogTexture->AddressX = TA_Clamp;
			FogTexture->AddressY = TA_Clamp;
			FogTexture->NeverStream = true;
#if WITH_EDITORONLY_DATA
			FogTexture->MipGenSettings = TMGS_NoMipmaps;
#endif
			FogTexture->UpdateResource();
		}
	}

	if (!FogOverlayMid && FogTexture)
	{
		// Prefer custom 3-lane fog shader if present; otherwise project cleanly with KachiWars's deferred decal material
		UMaterialInterface* CustomMat = LoadOptionalMaterial(TEXT("/Game/KachiWars/Arena3Lane/Materials/M_FogOfWar.M_FogOfWar"));
		if (CustomMat)
		{
			if (CustomMat->IsDeferredDecal())
			{
				bOverlayUsesPlane = false;
				FogDecal->SetDecalMaterial(CustomMat);
				FogOverlayMid = FogDecal->CreateDynamicMaterialInstance();
			}
			else
			{
				bOverlayUsesPlane = true;
				FogOverlayMid = FogPlaneMesh->CreateDynamicMaterialInstance(0, CustomMat);
			}
		}
		else
		{
			bOverlayUsesPlane = false;
			if (UMaterialInterface* DecalMat = LoadOptionalMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Decal.M_KW_Decal")))
			{
				FogDecal->SetDecalMaterial(DecalMat);
				FogOverlayMid = FogDecal->CreateDynamicMaterialInstance();
			}
		}

		if (FogOverlayMid)
		{
			FogOverlayMid->SetTextureParameterValue(TEXT("DecalTex"), FogTexture);
			FogOverlayMid->SetTextureParameterValue(TEXT("FogTex"), FogTexture);
			FogOverlayMid->SetTextureParameterValue(TEXT("FogTexture"), FogTexture);
			FogOverlayMid->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, 1.f, 1.f, 1.f));
			FogOverlayMid->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
			FogOverlayMid->SetScalarParameterValue(TEXT("Roughness"), 1.0f);
			FogOverlayMid->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
			FogOverlayMid->SetScalarParameterValue(TEXT("Specular"), 0.0f);
			FogOverlayMid->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.0f);
		}

		// A decal does not draw on water: the water's own material darkens itself from the same picture.
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			UStaticMeshComponent* Water = It->ActorHasTag(TEXT("KW.Water")) ? It->FindComponentByClass<UStaticMeshComponent>() : nullptr;
			if (UMaterialInstanceDynamic* Mid = Water ? Water->CreateDynamicMaterialInstance(0) : nullptr)
			{
				bPaintedMap = true;
				Mid->SetTextureParameterValue(TEXT("FogTexture"), FogTexture);
				Mid->SetVectorParameterValue(TEXT("FogRect"), FLinearColor(ArenaMin.X, ArenaMin.Y, ArenaMax.X - ArenaMin.X, ArenaMax.Y - ArenaMin.Y));
				Mid->SetScalarParameterValue(TEXT("FogOn"), 1.f);
			}
		}
	}

	bTextureDirty = true;
}

void AKWFogOfWarManager::UpdateOverlayTransform()
{
	const FVector2D Center2D = (ArenaMin + ArenaMax) * 0.5;
	const FVector2D Size2D = (ArenaMax - ArenaMin).GetAbs();
	const double HalfX = FMath::Max(100.0, Size2D.X * 0.5);
	const double HalfY = FMath::Max(100.0, Size2D.Y * 0.5);

	SetActorLocation(FVector(Center2D.X, Center2D.Y, 0.0));

	if (FogDecal)
	{
		// DeferredDecal with Pitch=-90 maps local Z (+X world) -> U and local Y (+Y world) -> V.
		// DecalSize.X = vertical projection half-depth (1400 cm covers Z = -1200..+1600), Y = HalfY, Z = HalfX.
		FogDecal->SetRelativeLocation(FVector(0.0, 0.0, 200.0));
		FogDecal->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
		FogDecal->DecalSize = FVector(1400.0, HalfY, HalfX);
		FogDecal->MarkRenderStateDirty();
	}

	if (FogPlaneMesh)
	{
		// /Engine/BasicShapes/Plane is 100x100 cm in XY
		FogPlaneMesh->SetRelativeLocation(FVector(0.0, 0.0, 260.0));
		FogPlaneMesh->SetRelativeScale3D(FVector(Size2D.X / 100.0, Size2D.Y / 100.0, 1.0));
	}
}

bool AKWFogOfWarManager::WorldToCell(const FVector2D& WorldXY, int32& OutGX, int32& OutGY) const
{
	const double SpanX = FMath::Max(1.0, ArenaMax.X - ArenaMin.X);
	const double SpanY = FMath::Max(1.0, ArenaMax.Y - ArenaMin.Y);
	const double U = (WorldXY.X - ArenaMin.X) / SpanX;
	const double V = (WorldXY.Y - ArenaMin.Y) / SpanY;
	OutGX = FMath::Clamp(FMath::FloorToInt(U * (double)GridSize), 0, GridSize - 1);
	OutGY = FMath::Clamp(FMath::FloorToInt(V * (double)GridSize), 0, GridSize - 1);
	return U >= 0.0 && U <= 1.0 && V >= 0.0 && V <= 1.0;
}

FVector2D AKWFogOfWarManager::CellToWorldCenter(int32 GX, int32 GY) const
{
	const double U = ((double)GX + 0.5) / (double)GridSize;
	const double V = ((double)GY + 0.5) / (double)GridSize;
	return FVector2D(FMath::Lerp(ArenaMin.X, ArenaMax.X, U), FMath::Lerp(ArenaMin.Y, ArenaMax.Y, V));
}

int8 AKWFogOfWarManager::FindPitIndexAt(const FVector2D& WorldXY) const
{
	for (int32 i = 0; i < ReplicatedPits.Num() && i < 127; ++i)
	{
		const FKWContainmentPit& Pit = ReplicatedPits[i];
		if (FVector2D::DistSquared(WorldXY, Pit.Center) <= Pit.RadiusCm * Pit.RadiusCm)
		{
			return (int8)i;
		}
	}
	return NoPitIndex;
}

uint8 AKWFogOfWarManager::GetCellVisibility(uint8 Team, int32 GX, int32 GY) const
{
	if (Team > KWTeam::Blue || GX < 0 || GX >= GridSize || GY < 0 || GY >= GridSize)
	{
		return VisVisible;
	}
	const int32 Idx = GY * GridSize + GX;
	return TeamVis[Team].IsValidIndex(Idx) ? TeamVis[Team][Idx] : VisUnexplored;
}

bool AKWFogOfWarManager::IsWorldPointVisible(uint8 Team, const FVector& WorldLoc) const
{
	if (Team > KWTeam::Blue)
	{
		return true;
	}
	int32 GX = 0, GY = 0;
	WorldToCell(FVector2D(WorldLoc.X, WorldLoc.Y), GX, GY);
	return GetCellVisibility(Team, GX, GY) == VisVisible;
}

bool AKWFogOfWarManager::HasTrueSightAt(uint8 Team, const FVector& WorldLoc) const
{
	if (Team > KWTeam::Blue)
	{
		return true;
	}

	// 1. Allied True-Sight sentry wards
	for (const TWeakObjectPtr<AKWVisionWard>& WardPtr : ActiveWards)
	{
		const AKWVisionWard* Ward = WardPtr.Get();
		if (!Ward || Ward->IsActorBeingDestroyed() || Ward->TeamId != Team || !Ward->bTrueSight)
		{
			continue;
		}
		if (FVector::DistSquared2D(Ward->GetActorLocation(), WorldLoc) <= Ward->VisionRadiusCm * Ward->VisionRadiusCm)
		{
			return true;
		}
	}

	// 2. Allied Defense Towers (TrueSightRadiusCm = 900 cm)
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		for (const TObjectPtr<AKWUnitBase>& UnitPtr : Events->GetUnits())
		{
			const AKWDefenseTower* Tower = Cast<AKWDefenseTower>(UnitPtr.Get());
			if (Tower && Tower->GetTeam() == Team && Tower->IsTargetable() && Tower->HasTrueSightOver(WorldLoc))
			{
				return true;
			}
		}
	}

	return false;
}

void AKWFogOfWarManager::StampVisionSource(uint8 Team, const FVector& SourceLoc, float ViewerZ, float RadiusCm, float SelfFootprintCm)
{
	if (Team > KWTeam::Blue || RadiusCm <= 1.f)
	{
		return;
	}

	int32 SourceGX = 0, SourceGY = 0;
	WorldToCell(FVector2D(SourceLoc.X, SourceLoc.Y), SourceGX, SourceGY);

	const double SpanX = FMath::Max(1.0, ArenaMax.X - ArenaMin.X);
	const double SpanY = FMath::Max(1.0, ArenaMax.Y - ArenaMin.Y);
	const int32 RadCellsX = FMath::CeilToInt(((double)RadiusCm / SpanX) * (double)GridSize) + 1;
	const int32 RadCellsY = FMath::CeilToInt(((double)RadiusCm / SpanY) * (double)GridSize) + 1;

	const int32 MinGX = FMath::Clamp(SourceGX - RadCellsX, 0, GridSize - 1);
	const int32 MaxGX = FMath::Clamp(SourceGX + RadCellsX, 0, GridSize - 1);
	const int32 MinGY = FMath::Clamp(SourceGY - RadCellsY, 0, GridSize - 1);
	const int32 MaxGY = FMath::Clamp(SourceGY + RadCellsY, 0, GridSize - 1);

	const double RadiusSq = (double)RadiusCm * (double)RadiusCm;
	const double SelfFootprintSq = (SelfFootprintCm > 0.f) ? ((double)SelfFootprintCm * (double)SelfFootprintCm) : -1.0;
	const float MaxAllowedZ = ViewerZ + HighGroundThresholdCm;
	const int8 SourcePit = FindPitIndexAt(FVector2D(SourceLoc.X, SourceLoc.Y));
	const FVector2D SourceXY(SourceLoc.X, SourceLoc.Y);

	TArray<uint8>& Grid = TeamVis[Team];

	// Viewer always reveals its own cell
	Grid[SourceGY * GridSize + SourceGX] = VisVisible;

	for (int32 GY = MinGY; GY <= MaxGY; ++GY)
	{
		const int32 RowOffset = GY * GridSize;
		for (int32 GX = MinGX; GX <= MaxGX; ++GX)
		{
			const int32 Idx = RowOffset + GX;
			if (Grid[Idx] == VisVisible)
			{
				continue;
			}

			const FVector2D CellXY = CellToWorldCenter(GX, GY);
			const double CellDistSq = FVector2D::DistSquared(SourceXY, CellXY);
			if (CellDistSq > RadiusSq)
			{
				continue;
			}

			// Boss Pit Containment Blocking: units outside a PitZone cannot reveal cells inside it
			const int8 CellPit = CellPitIndex[Idx];
			if (CellPit != NoPitIndex && CellPit != SourcePit)
			{
				continue;
			}

			// High-Ground LOS Blocking: low-ground units cannot see cells higher than ViewerZ + 90 cm
			// (skip height check inside a structure's own blocker footprint so Cores & Turrets never blindfold themselves)
			if (HeightGrid[Idx] > MaxAllowedZ && CellDistSq > SelfFootprintSq)
			{
				continue;
			}

			// Stepped raycast occlusion along HeightGrid so cliffs and walls cast true vision shadows
			const int32 DX = GX - SourceGX;
			const int32 DY = GY - SourceGY;
			const int32 Steps = FMath::Max(FMath::Abs(DX), FMath::Abs(DY));
			bool bOccluded = false;
			if (Steps > 1)
			{
				const float InvSteps = 1.f / (float)Steps;
				for (int32 S = 1; S < Steps; ++S)
				{
					const float T = (float)S * InvSteps;
					const int32 RX = FMath::Clamp(FMath::RoundToInt((float)SourceGX + (float)DX * T), 0, GridSize - 1);
					const int32 RY = FMath::Clamp(FMath::RoundToInt((float)SourceGY + (float)DY * T), 0, GridSize - 1);
					const int32 RIdx = RY * GridSize + RX;
					if (HeightGrid[RIdx] > MaxAllowedZ)
					{
						if (SelfFootprintSq <= 0.0 || FVector2D::DistSquared(SourceXY, CellToWorldCenter(RX, RY)) > SelfFootprintSq)
						{
							bOccluded = true;
							break;
						}
					}
					const int8 RPit = CellPitIndex[RIdx];
					if (RPit != NoPitIndex && RPit != SourcePit)
					{
						bOccluded = true;
						break;
					}
				}
			}

			if (!bOccluded)
			{
				Grid[Idx] = VisVisible;
			}
		}
	}
}

void AKWFogOfWarManager::UpdateVisibility()
{
	EnsureBuffersAllocated();

	// 1. Demote currently visible cells (255) to explored shroud (120); preserve unexplored (0)
	const int32 Total = GridSize * GridSize;
	for (int32 T = 0; T < 2; ++T)
	{
		uint8* Data = TeamVis[T].GetData();
		for (int32 i = 0; i < Total; ++i)
		{
			if (Data[i] == VisVisible)
			{
				Data[i] = VisExplored;
			}
		}
	}

	// 2. Stamp vision from all live allied units (Heroes, Minions, Defense Towers, Cores)
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		for (const TObjectPtr<AKWUnitBase>& UnitPtr : Events->GetUnits())
		{
			const AKWUnitBase* U = UnitPtr.Get();
			if (!U || !U->IsTargetable())
			{
				continue;
			}
			const uint8 Team = U->GetTeam();
			if (Team > KWTeam::Blue)
			{
				continue;
			}

			float VisionRadius = 0.f;
			float SelfFootprint = 0.f;
			switch (U->GetKind())
			{
			case EKWUnitKind::Hero:
				VisionRadius = HeroVisionRadiusCm;
				break;
			case EKWUnitKind::Minion:
				VisionRadius = MinionVisionRadiusCm;
				break;
			case EKWUnitKind::Structure:
			{
				const bool bIsCore = Cast<AKWCore>(U) != nullptr;
				VisionRadius = bIsCore ? CoreVisionRadiusCm : TowerVisionRadiusCm;
				SelfFootprint = bIsCore ? 340.f : 230.f;
				break;
			}
			default:
				break;
			}

			if (VisionRadius > 0.f)
			{
				// Use GetFeetLocation().Z so ground elevation (-180 river / 0 lane / +120 base / +220 cliff) drives high-ground LOS accurately
				const FVector FeetLoc = U->GetFeetLocation();
				StampVisionSource(Team, FeetLoc, (float)FeetLoc.Z, VisionRadius, SelfFootprint);
			}
		}
	}

	// 3. Prune expired wards and stamp ward vision
	ActiveWards.RemoveAllSwap([](const TWeakObjectPtr<AKWVisionWard>& W)
	{
		return !W.IsValid() || W->IsActorBeingDestroyed();
	});

	for (const TWeakObjectPtr<AKWVisionWard>& WardPtr : ActiveWards)
	{
		AKWVisionWard* Ward = WardPtr.Get();
		if (!Ward || Ward->TeamId > KWTeam::Blue)
		{
			continue;
		}
		const FVector WardLoc = Ward->GetActorLocation();
		StampVisionSource(Ward->TeamId, WardLoc, (float)WardLoc.Z, Ward->VisionRadiusCm);
	}

	// 4. Update True-Sight reveal status on wards (enemy sentry wards + enemy defense towers)
	for (const TWeakObjectPtr<AKWVisionWard>& WardPtr : ActiveWards)
	{
		AKWVisionWard* Ward = WardPtr.Get();
		if (!Ward || Ward->TeamId > KWTeam::Blue)
		{
			continue;
		}
		const uint8 OpposingTeam = (Ward->TeamId == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
		Ward->SetRevealedByTrueSight(HasTrueSightAt(OpposingTeam, Ward->GetActorLocation()));
	}

	// 5. Update local actor visibility (skip on dedicated / headless server so bHidden is never replicated to clients)
	const UWorld* World = GetWorld();
	if (!IsHeadlessDedicatedServer(World))
	{
		uint8 LocalTeam = KWTeam::Red;
		bool bRevealAll = false;
		ResolveLocalViewer(LocalTeam, bRevealAll);
		UpdateLocalActorVisibility(LocalTeam, bRevealAll);
		UpdateLocalGrassFade();
	}

	bTextureDirty = true;
}

void AKWFogOfWarManager::UpdateLocalGrassFade()
{
	UWorld* World = GetWorld();
	if (IsHeadlessDedicatedServer(World))
	{
		return;
	}
	// (Re)collect grass meshes whenever the replicated zone list changes
	if (GrassFadeResolvedZoneCount != ReplicatedGrassZones.Num())
	{
		GrassFadeResolvedZoneCount = ReplicatedGrassZones.Num();
		for (const TWeakObjectPtr<UStaticMeshComponent>& Old : GrassFadeComps)
		{
			if (UStaticMeshComponent* OldSMC = Old.Get())
			{
				OldSMC->SetScalarParameterValueOnMaterials(TEXT("Fade"), 1.f);
			}
		}
		GrassFadeComps.Reset();
		GrassFadeCompZone.Reset();
		LocalFadedGrassZone = INDEX_NONE;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* A = *It;
			if (!A || !A->ActorHasTag(TEXT("KW.Foliage")))
			{
				continue;
			}
			if (UStaticMeshComponent* SMC = A->FindComponentByClass<UStaticMeshComponent>())
			{
				const int32 Zone = FindGrassZoneAt(SMC->Bounds.Origin);
				if (Zone != INDEX_NONE)
				{
					GrassFadeComps.Add(SMC);
					GrassFadeCompZone.Add(Zone);
				}
			}
		}
	}
	if (GrassFadeComps.Num() == 0)
	{
		return;
	}

	int32 HeroZone = INDEX_NONE;
	const AKWGameState* GS = World->GetGameState<AKWGameState>();
	if (GS && GS->GetPhase() == EKWMatchPhase::Active)
	{
		if (const AKWPlayerController* PC = Cast<AKWPlayerController>(World->GetFirstPlayerController()))
		{
			const AKWHeroCharacter* Hero = PC->GetHero();
			if (Hero && Hero->IsTargetable())
			{
				HeroZone = FindGrassZoneAt(Hero->GetActorLocation());
			}
		}
	}
	if (HeroZone == LocalFadedGrassZone)
	{
		return;
	}
	// Material param "Fade" (M_KW_SkyGrass dither mask): 1 = solid, ~0.35 = see-through around your own hero
	for (int32 i = 0; i < GrassFadeComps.Num(); ++i)
	{
		UStaticMeshComponent* SMC = GrassFadeComps[i].Get();
		if (!SMC)
		{
			continue;
		}
		const int32 Zone = GrassFadeCompZone[i];
		if (Zone == LocalFadedGrassZone || Zone == HeroZone)
		{
			SMC->SetScalarParameterValueOnMaterials(TEXT("Fade"), Zone == HeroZone ? 0.35f : 1.f);
		}
	}
	LocalFadedGrassZone = HeroZone;
}

void AKWFogOfWarManager::ResolveLocalViewer(uint8& OutTeam, bool& OutRevealAll) const
{
	OutTeam = KWTeam::Red;
	OutRevealAll = false;

#if !UE_BUILD_SHIPPING
	static const bool bReview = FParse::Param(FCommandLine::Get(), TEXT("KWNoFog"));	// pictures of the whole map
	if (bReview)
	{
		OutRevealAll = true;
		return;
	}
#endif

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// During Lobby / RoomLobby / HeroSelect / Ended, keep the map clear and unhidden
	if (const AKWGameState* GS = World->GetGameState<AKWGameState>())
	{
		if (GS->GetPhase() != EKWMatchPhase::Active)
		{
			OutRevealAll = true;
			return;
		}
	}

	if (const AKWPlayerController* PC = Cast<AKWPlayerController>(World->GetFirstPlayerController()))
	{
		if (PC->IsSpectator())
		{
			OutRevealAll = true;
			return;
		}
		if (const AKWHeroCharacter* Hero = PC->GetHero())
		{
			OutTeam = Hero->GetTeam();
			return;
		}
	}

	if (const AKWGameState* GS = World->GetGameState<AKWGameState>())
	{
		if (const AKWHeroCharacter* PH = GS->GetPlayerHero())
		{
			OutTeam = PH->GetTeam();
		}
	}
}

void AKWFogOfWarManager::UpdateLocalActorVisibility(uint8 LocalTeam, bool bRevealAll)
{
	if (IsHeadlessDedicatedServer(GetWorld()))
	{
		return;
	}

	// Toggle 3D fog overlay (hidden for spectators and menu/ended phases)
	if (bOverlayUsesPlane)
	{
		if (FogPlaneMesh) FogPlaneMesh->SetVisibility(!bRevealAll && FogOverlayMid != nullptr);
		if (FogDecal) FogDecal->SetVisibility(false);
	}
	else
	{
		if (FogDecal) FogDecal->SetVisibility(!bRevealAll && FogOverlayMid != nullptr);
		if (FogPlaneMesh) FogPlaneMesh->SetVisibility(false);
	}

	auto SetActorFogHidden = [&](AActor* Actor, bool bHide)
	{
		if (!Actor)
		{
			return;
		}
		if (bHide)
		{
			if (!Actor->IsHidden())
			{
				Actor->SetActorHiddenInGame(true);
			}
			FogHiddenActors.Add(Actor);
		}
		else if (FogHiddenActors.Contains(Actor))
		{
			Actor->SetActorHiddenInGame(false);
			FogHiddenActors.Remove(Actor);
		}
	};

	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		for (const TObjectPtr<AKWUnitBase>& UnitPtr : Events->GetUnits())
		{
			AKWUnitBase* U = UnitPtr.Get();
			if (!U)
			{
				continue;
			}
			// Never interfere with dead or pooled minions' own visibility state
			if (!U->IsTargetable())
			{
				FogHiddenActors.Remove(U);
				continue;
			}

			const EKWUnitKind Kind = U->GetKind();
			const bool bFogCullable =
				(Kind == EKWUnitKind::Neutral) ||
				((Kind == EKWUnitKind::Hero || Kind == EKWUnitKind::Minion) && U->GetTeam() != LocalTeam);

			if (!bFogCullable)
			{
				SetActorFogHidden(U, false);
				if (Kind == EKWUnitKind::Hero && U->GetTeam() == LocalTeam && LocalTeam <= KWTeam::Blue)
				{
					const uint8 EnemyTeam = (LocalTeam == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
					const AKWHeroCharacter* Ally = Cast<AKWHeroCharacter>(U);
					const bool bConcealed = !bRevealAll && (IsUnitHiddenInGrass(U, EnemyTeam) || (Ally && Ally->GetInvisibleRemaining() > 0.f));
					U->SetStealthGrassRingActive(bConcealed);
				}
				continue;
			}

			const bool bVisible = bRevealAll || IsUnitVisibleToTeam(U, LocalTeam);
			SetActorFogHidden(U, !bVisible);
			if (Kind == EKWUnitKind::Hero)
			{
				U->SetStealthGrassRingActive(false);
			}
		}
	}

	// Vision wards: allied wards always visible; enemy wards require active vision + True Sight
	for (const TWeakObjectPtr<AKWVisionWard>& WardPtr : ActiveWards)
	{
		AKWVisionWard* Ward = WardPtr.Get();
		if (!Ward || Ward->IsActorBeingDestroyed())
		{
			continue;
		}
		const bool bVisible = bRevealAll
			|| Ward->TeamId == LocalTeam
			|| (IsWorldPointVisible(LocalTeam, Ward->GetActorLocation()) && Ward->IsRevealedByTrueSight());
		SetActorFogHidden(Ward, !bVisible);
	}

	// Clean stale weak pointers
	for (auto It = FogHiddenActors.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void AKWFogOfWarManager::RestoreAllFogHiddenActors()
{
	for (const TWeakObjectPtr<AActor>& ActorPtr : FogHiddenActors)
	{
		if (AActor* A = ActorPtr.Get())
		{
			if (const AKWUnitBase* U = Cast<AKWUnitBase>(A))
			{
				if (U->IsTargetable())
				{
					A->SetActorHiddenInGame(false);
				}
			}
			else
			{
				A->SetActorHiddenInGame(false);
			}
		}
	}
	FogHiddenActors.Reset();
}

void AKWFogOfWarManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (IsHeadlessDedicatedServer(World) || !FogTexture)
	{
		return;
	}

	uint8 LocalTeam = KWTeam::Red;
	bool bRevealAll = false;
	ResolveLocalViewer(LocalTeam, bRevealAll);

	const int32 Total = GridSize * GridSize;
	if (DisplayVis.Num() != Total || TeamVis[LocalTeam].Num() != Total)
	{
		return;
	}

	const uint8* TargetGrid = TeamVis[LocalTeam].GetData();
	float* Disp = DisplayVis.GetData();
	const float BlendAlpha = FMath::Clamp(DeltaSeconds * 11.f, 0.f, 1.f);
	float MaxDiff = 0.f;

	for (int32 i = 0; i < Total; ++i)
	{
		const float Target = bRevealAll ? 255.f : (float)TargetGrid[i];
		const float Diff = Target - Disp[i];
		const float AbsDiff = FMath::Abs(Diff);
		if (AbsDiff > 0.25f)
		{
			Disp[i] += Diff * BlendAlpha;
			if (AbsDiff > MaxDiff)
			{
				MaxDiff = AbsDiff;
			}
		}
		else if (AbsDiff > 0.f)
		{
			Disp[i] = Target;
		}
	}

	if (MaxDiff > 0.25f)
	{
		bTextureDirty = true;
	}

	TextureUploadAccum += DeltaSeconds;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	constexpr float UploadIntervalSec = 0.10f;
#else
	constexpr float UploadIntervalSec = 0.045f;
#endif
	if (bTextureDirty && TextureUploadAccum >= UploadIntervalSec)
	{
		TextureUploadAccum = 0.f;
		bTextureDirty = false;
		UploadFogTexture();
	}
}

void AKWFogOfWarManager::SyncDisplayVisImmediate()
{
	const UWorld* World = GetWorld();
	if (IsHeadlessDedicatedServer(World))
	{
		return;
	}
	uint8 LocalTeam = KWTeam::Red;
	bool bRevealAll = false;
	ResolveLocalViewer(LocalTeam, bRevealAll);

	const int32 Total = GridSize * GridSize;
	if (DisplayVis.Num() != Total || TeamVis[LocalTeam].Num() != Total)
	{
		return;
	}
	const uint8* TargetGrid = TeamVis[LocalTeam].GetData();
	float* Disp = DisplayVis.GetData();
	for (int32 i = 0; i < Total; ++i)
	{
		Disp[i] = bRevealAll ? 255.f : (float)TargetGrid[i];
	}
	bTextureDirty = false;
}

void AKWFogOfWarManager::UploadFogTexture()
{
	if (IsHeadlessDedicatedServer(GetWorld()) || !FogTexture || !FogTexture->GetResource())
	{
		return;
	}

	const int32 N = GridSize;
	const int32 Total = N * N;
	if (DisplayVis.Num() != Total)
	{
		return;
	}

	// Thread-safe upload buffer freed on render thread inside UpdateTextureRegions cleanup callback
	uint8* Pixels = new uint8[Total * 4];
	const float* Disp = DisplayVis.GetData();

	const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr;
	const bool bTropicalSoftFog = GS && GS->IsUniteMode();
	const FString MapName = GetWorld() ? GetWorld()->GetMapName() : FString();
	const bool bClassicOctagonMask = !bTropicalSoftFog
		&& !MapName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase)
		&& !MapName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase)
		&& !MapName.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase)
		&& ReplicatedPits.Num() == 0;
	const FVector2D BoundsSpan = ArenaMax - ArenaMin;

	constexpr float ShroudNorm = (float)VisExplored / 255.f; // ~0.4706
	constexpr float InvShroudNorm = 1.f / ShroudNorm;
	constexpr float InvVisSpan = 1.f / (1.f - ShroudNorm);

	for (int32 GY = 0; GY < N; ++GY)
	{
		const int32 Ym = FMath::Max(0, GY - 1) * N;
		const int32 Y0 = GY * N;
		const int32 Yp = FMath::Min(N - 1, GY + 1) * N;
		const float WorldY = (float)(ArenaMin.Y + (((double)GY + 0.5) / (double)N) * BoundsSpan.Y);

		for (int32 GX = 0; GX < N; ++GX)
		{
			const int32 Xm = FMath::Max(0, GX - 1);
			const int32 Xp = FMath::Min(N - 1, GX + 1);

			// 3x3 Gaussian-like smoothing eliminates blocky grid edges on world terrain
			const float SmoothVis = (
				Disp[Y0 + GX] * 4.f +
				(Disp[Y0 + Xm] + Disp[Y0 + Xp] + Disp[Ym + GX] + Disp[Yp + GX]) * 2.f +
				(Disp[Ym + Xm] + Disp[Ym + Xp] + Disp[Yp + Xm] + Disp[Yp + Xp])
			) * (1.f / 16.f);

			const float VisNorm = FMath::Clamp(SmoothVis / 255.f, 0.f, 1.f);
			const float WorldX = (float)(ArenaMin.X + (((double)GX + 0.5) / (double)N) * BoundsSpan.X);
			float FogOpacity = 0.f;
			if (bTropicalSoftFog)
			{
				// Tropical Unite Arena: soft sunny Pokémon UNITE coastal mist inside the stadium oval,
				// keeping the turquoise ocean, waterfalls, beach cove, sailboats, and PC Worth pit logo vibrant
				// while enemies & wild camps remain strictly concealed by FoW and Tall Grass.
				const float OvalR2 = FMath::Square(WorldX / 6650.f) + FMath::Square(WorldY / 4250.f);
				const float OvalMask = 1.f - FMath::SmoothStep(0.86f, 1.06f, OvalR2);
				if (VisNorm <= ShroudNorm)
				{
					FogOpacity = FMath::Lerp(96.f, 58.f, VisNorm * InvShroudNorm) * OvalMask;
				}
				else
				{
					const float EdgeT = FMath::Pow(FMath::Clamp((VisNorm - ShroudNorm) * InvVisSpan, 0.f, 1.f), 0.85f);
					FogOpacity = FMath::Lerp(58.f, 0.f, EdgeT) * OvalMask;
				}
			}
			else
			{
				float ArenaMask = 1.f;
				if (bClassicOctagonMask)
				{
					// Expanded Classic Coliseum (L_Arena, 138.6 m x 96.6 m) exact 12-vertex stepped octagon + NE/SW octagonal Boss Alcoves:
					// keeps clean tactical FoW strictly inside the crimson perimeter walls with zero bleed onto the studio backdrop.
					const float Ax = FMath::Abs(WorldX);
					const float Ay = FMath::Abs(WorldY);
					const float DOct = FMath::Max3(Ax - 4830.f, Ay - 4830.f, (Ax + Ay - 6720.f) * 0.70710678f);
					const float DBase = FMath::Max(Ax - 6930.f, Ay - 1890.f);
					const float UNe = ((WorldX - 3360.f) - (WorldY + 3360.f)) * 0.70710678f;
					const float VNe = FMath::Abs(((WorldX - 3360.f) + (WorldY + 3360.f)) * 0.70710678f);
					const float DAlcNE = FMath::Max(FMath::Max(-180.f - UNe, UNe - 840.f), FMath::Max(VNe - 560.f, (UNe + VNe - 1080.f) * 0.70710678f));
					const float USw = (-(WorldX + 3360.f) + (WorldY - 3360.f)) * 0.70710678f;
					const float VSw = FMath::Abs((-(WorldX + 3360.f) - (WorldY - 3360.f)) * 0.70710678f);
					const float DAlcSW = FMath::Max(FMath::Max(-180.f - USw, USw - 840.f), FMath::Max(VSw - 560.f, (USw + VSw - 1080.f) * 0.70710678f));
					const float DArena = FMath::Min(FMath::Min(DOct, DBase), FMath::Min(DAlcNE, DAlcSW));
					ArenaMask = 1.f - FMath::SmoothStep(-35.f, 35.f, DArena);
				}
				const float MaxUnexploredAlpha = bClassicOctagonMask ? 182.f : (bPaintedMap ? 200.f : 248.f);
				const float MaxShroudAlpha = bClassicOctagonMask ? 124.f : (bPaintedMap ? 184.f : 204.f);
				if (VisNorm <= ShroudNorm)
				{
					// Tactical Fog of War: Unexplored -> Explored Shroud
					FogOpacity = FMath::Lerp(MaxUnexploredAlpha, MaxShroudAlpha, VisNorm * InvShroudNorm) * ArenaMask;
				}
				else
				{
					// Explored Shroud -> Currently Visible (0) with crisp vision-circle edge
					const float EdgeT = FMath::Pow(FMath::Clamp((VisNorm - ShroudNorm) * InvVisSpan, 0.f, 1.f), 0.85f);
					FogOpacity = FMath::Lerp(MaxShroudAlpha, 0.f, EdgeT) * ArenaMask;
				}
			}

			const int32 PIdx = (Y0 + GX) * 4;
			// PF_B8G8R8A8: tropical coastal slate-navy on Unite, deep tactical navy on Classic Coliseum, midnight ink on 3-Lane/Skybridge
			Pixels[PIdx + 0] = bTropicalSoftFog ? 48 : (bClassicOctagonMask ? 32 : 12); // B
			Pixels[PIdx + 1] = bTropicalSoftFog ? 24 : (bClassicOctagonMask ? 16 : 5);  // G
			Pixels[PIdx + 2] = bTropicalSoftFog ? 8  : (bClassicOctagonMask ? 8  : 2);  // R
			Pixels[PIdx + 3] = (uint8)FMath::Clamp(FMath::RoundToInt(FogOpacity), 0, 255); // A
		}
	}

	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, (uint32)N, (uint32)N);
	FogTexture->UpdateTextureRegions(
		0,
		1,
		Region,
		(uint32)(N * 4),
		4,
		Pixels,
		[](uint8* InSrcData, const FUpdateTextureRegion2D* InRegions)
		{
			delete[] InSrcData;
			delete InRegions;
		});
}
