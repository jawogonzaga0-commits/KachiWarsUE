#include "KWSecretShopVolume.h"
#include "KachiWars.h"
#include "KWAudioSubsystem.h"
#include "KWEventsSubsystem.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "KWPlayerController.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

TArray<TWeakObjectPtr<AKWSecretShopVolume>> AKWSecretShopVolume::ActiveVolumes;

AKWSecretShopVolume::AKWSecretShopVolume()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	bReplicates = true;
	bAlwaysRelevant = true;

	ShopDisplayName = NSLOCTEXT("KW", "SecretShopName", "Black-Market Secret Shop");

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	ProximitySphere = CreateDefaultSubobject<USphereComponent>(TEXT("ProximitySphere"));
	ProximitySphere->SetupAttachment(Root);
	ProximitySphere->InitSphereRadius(ShopRadiusCm);
	ProximitySphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ProximitySphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	ProximitySphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	ProximitySphere->SetGenerateOverlapEvents(true);
	ProximitySphere->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	auto InitMesh = [](UStaticMeshComponent* Comp, UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, bool bShadow)
	{
		if (Mesh)
		{
			Comp->SetStaticMesh(Mesh);
		}
		Comp->SetRelativeLocationAndRotation(Loc, Rot);
		Comp->SetRelativeScale3D(Scale);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(bShadow);
	};

	KioskBase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KioskBase"));
	KioskBase->SetupAttachment(Root);
	InitMesh(KioskBase, CylMesh.Object, FVector(0.f, 0.f, 12.f), FRotator::ZeroRotator, FVector(2.1f, 2.1f, 0.24f), true);

	KioskPillar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KioskPillar"));
	KioskPillar->SetupAttachment(Root);
	InitMesh(KioskPillar, CubeMesh.Object, FVector(0.f, 0.f, 75.f), FRotator(0.f, 15.f, 0.f), FVector(0.85f, 0.72f, 1.35f), true);

	KioskScreen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KioskScreen"));
	KioskScreen->SetupAttachment(KioskPillar);
	InitMesh(KioskScreen, CubeMesh.Object, FVector(46.f, 0.f, 18.f), FRotator(-18.f, 0.f, 0.f), FVector(0.08f, 0.78f, 0.52f), false);

	// Hovering autonomous black-market merchant drone above the kiosk
	DroneCore = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DroneCore"));
	DroneCore->SetupAttachment(Root);
	InitMesh(DroneCore, SphereMesh.Object, FVector(0.f, 0.f, 215.f), FRotator::ZeroRotator, FVector(0.68f, 0.68f, 0.44f), false);

	DroneWingL = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DroneWingL"));
	DroneWingL->SetupAttachment(DroneCore);
	InitMesh(DroneWingL, CubeMesh.Object, FVector(0.f, -86.f, 6.f), FRotator(0.f, 0.f, 12.f), FVector(0.45f, 0.95f, 0.16f), false);

	DroneWingR = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DroneWingR"));
	DroneWingR->SetupAttachment(DroneCore);
	InitMesh(DroneWingR, CubeMesh.Object, FVector(0.f, 86.f, 6.f), FRotator(0.f, 0.f, -12.f), FVector(0.45f, 0.95f, 0.16f), false);

	// Floating holographic black-market sign slab above the drone
	HoloSignBoard = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HoloSignBoard"));
	HoloSignBoard->SetupAttachment(Root);
	InitMesh(HoloSignBoard, CubeMesh.Object, FVector(0.f, 0.f, 305.f), FRotator::ZeroRotator, FVector(0.10f, 1.85f, 0.55f), false);

	// Subtle ground glow ring around the kiosk pad
	GroundRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GroundRing"));
	GroundRing->SetupAttachment(Root);
	InitMesh(GroundRing, CylMesh.Object, FVector(0.f, 0.f, 3.f), FRotator::ZeroRotator, FVector(3.4f, 3.4f, 0.015f), false);

	// Flickering holographic neon sign light
	NeonSignLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("NeonSignLight"));
	NeonSignLight->SetupAttachment(Root);
	NeonSignLight->SetRelativeLocation(FVector(0.f, 0.f, 290.f));
	NeonSignLight->SetLightColor(NeonPrimaryColor);
	NeonSignLight->SetIntensity(BaseLightIntensity);
	NeonSignLight->SetAttenuationRadius(900.f);
	NeonSignLight->SetCastShadows(false);
}

void AKWSecretShopVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWSecretShopVolume, ShopId);
	DOREPLIFETIME(AKWSecretShopVolume, ShopRadiusCm);
}

void AKWSecretShopVolume::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (ProximitySphere)
	{
		ProximitySphere->SetSphereRadius(FMath::Max(150.f, ShopRadiusCm));
	}
	if (NeonSignLight)
	{
		NeonSignLight->SetLightColor(NeonPrimaryColor);
		NeonSignLight->SetIntensity(BaseLightIntensity);
	}
}

void AKWSecretShopVolume::InitSecretShop(FName InShopId, float InRadiusCm)
{
	ShopId = InShopId;
	ShopRadiusCm = FMath::Max(150.f, InRadiusCm);
	if (ProximitySphere)
	{
		ProximitySphere->SetSphereRadius(ShopRadiusCm);
	}
}

void AKWSecretShopVolume::SetupMaterials()
{
	UMaterialInterface* LitMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInterface* EmissiveMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));

	if (LitMat)
	{
		if (KioskBase)
		{
			KioskBaseMid = KioskBase->CreateDynamicMaterialInstance(0, LitMat);
			if (KioskBaseMid) KioskBaseMid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.03f, 0.04f, 0.07f));
		}
		if (KioskPillar)
		{
			KioskPillarMid = KioskPillar->CreateDynamicMaterialInstance(0, LitMat);
			if (KioskPillarMid) KioskPillarMid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.06f, 0.11f));
		}
		if (DroneWingL)
		{
			if (UMaterialInstanceDynamic* M = DroneWingL->CreateDynamicMaterialInstance(0, LitMat))
			{
				M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.07f, 0.09f, 0.14f));
			}
		}
		if (DroneWingR)
		{
			if (UMaterialInstanceDynamic* M = DroneWingR->CreateDynamicMaterialInstance(0, LitMat))
			{
				M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.07f, 0.09f, 0.14f));
			}
		}
	}

	if (EmissiveMat)
	{
		if (KioskScreen)
		{
			ScreenMid = KioskScreen->CreateDynamicMaterialInstance(0, EmissiveMat);
			if (ScreenMid) ScreenMid->SetVectorParameterValue(TEXT("Color"), NeonAccentColor * 4.5f);
		}
		if (DroneCore)
		{
			DroneMid = DroneCore->CreateDynamicMaterialInstance(0, EmissiveMat);
			if (DroneMid) DroneMid->SetVectorParameterValue(TEXT("Color"), NeonPrimaryColor * 4.0f);
		}
		if (HoloSignBoard)
		{
			HoloSignMid = HoloSignBoard->CreateDynamicMaterialInstance(0, EmissiveMat);
			if (HoloSignMid) HoloSignMid->SetVectorParameterValue(TEXT("Color"), NeonPrimaryColor * 5.5f);
		}
		if (GroundRing)
		{
			GroundRingMid = GroundRing->CreateDynamicMaterialInstance(0, EmissiveMat);
			if (GroundRingMid) GroundRingMid->SetVectorParameterValue(TEXT("Color"), NeonPrimaryColor * 1.4f);
		}
	}
}

void AKWSecretShopVolume::BeginPlay()
{
	Super::BeginPlay();
	ActiveVolumes.AddUnique(TWeakObjectPtr<AKWSecretShopVolume>(this));
	if (ProximitySphere)
	{
		ProximitySphere->SetSphereRadius(FMath::Max(150.f, ShopRadiusCm));
	}
	const bool bHeadless = GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
	if (!bHeadless)
	{
		SetupMaterials();
	}
	VisualPhase = FMath::FRandRange(0.f, 10.f);
	UE_LOG(LogKachiWars, Display, TEXT("KWSecretShop: %s ready at (%.0f, %.0f, %.0f) radius=%.0fcm"),
		*ShopId.ToString(), GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z, ShopRadiusCm);
}

void AKWSecretShopVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ActiveVolumes.RemoveAll([this](const TWeakObjectPtr<AKWSecretShopVolume>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == this;
	});
	TrackedHeroesInside.Reset();
	Super::EndPlay(EndPlayReason);
}

void AKWSecretShopVolume::UpdateVisuals(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer")))
	{
		return;
	}
	VisualPhase += DeltaSeconds;

	// Hovering autonomous drone bob + slow scan yaw
	if (DroneCore)
	{
		const float HoverZ = 215.f + 13.f * FMath::Sin(VisualPhase * 2.35f);
		DroneCore->SetRelativeLocation(FVector(0.f, 0.f, HoverZ));
		DroneCore->SetRelativeRotation(FRotator(0.f, VisualPhase * 42.f, FMath::Sin(VisualPhase * 1.7f) * 4.5f));
	}
	if (HoloSignBoard)
	{
		const float SignZ = 305.f + 6.f * FMath::Sin(VisualPhase * 1.9f + 1.1f);
		HoloSignBoard->SetRelativeLocation(FVector(0.f, 0.f, SignZ));
		HoloSignBoard->SetRelativeRotation(FRotator(0.f, -VisualPhase * 24.f, 0.f));
	}

	// Cyberpunk holographic neon flicker (steady hum + subtle deterministic glitch dips)
	const float Hum = 0.92f + 0.08f * FMath::Sin(VisualPhase * 5.7f);
	const float GlitchWave = FMath::Sin(VisualPhase * 23.0f) * FMath::Sin(VisualPhase * 37.3f + 0.8f);
	const float FlickerDip = (GlitchWave > 0.84f) ? 0.42f : 1.0f;
	const float ActiveBoost = bLocalHeroInside ? 1.35f : 1.0f;
	const float Flicker = Hum * FlickerDip * ActiveBoost;

	const float ColorBlend = 0.5f + 0.5f * FMath::Sin(VisualPhase * 1.35f);
	const FLinearColor SignCol = FMath::Lerp(NeonPrimaryColor, NeonAccentColor, ColorBlend * 0.35f);

	if (NeonSignLight)
	{
		NeonSignLight->SetLightColor(SignCol);
		NeonSignLight->SetIntensity(BaseLightIntensity * Flicker);
	}
	if (HoloSignMid)
	{
		HoloSignMid->SetVectorParameterValue(TEXT("Color"), SignCol * (5.2f * Flicker));
	}
	if (DroneMid)
	{
		DroneMid->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(NeonAccentColor, NeonPrimaryColor, ColorBlend) * (3.6f * Hum));
	}
	if (GroundRingMid)
	{
		const float RingGlow = bLocalHeroInside ? (2.8f + 0.6f * FMath::Sin(VisualPhase * 4.5f)) : (1.15f + 0.25f * FMath::Sin(VisualPhase * 2.1f));
		GroundRingMid->SetVectorParameterValue(TEXT("Color"), SignCol * RingGlow);
	}
}

bool AKWSecretShopVolume::IsLocalPlayerHero(const AKWHeroCharacter* Hero) const
{
	if (!Hero)
	{
		return false;
	}
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer")))
	{
		return false;
	}
	if (const AKWPlayerController* PC = Cast<AKWPlayerController>(World->GetFirstPlayerController()))
	{
		if (PC->IsSpectator())
		{
			return false;
		}
		if (const AKWHeroCharacter* Controlled = PC->GetHero())
		{
			return Controlled == Hero;
		}
	}
	return Hero->IsPlayerHero();
}

void AKWSecretShopVolume::RefreshTrackedHeroes(double Now)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}

	bool bLocalNowInside = false;
	TSet<TWeakObjectPtr<AKWHeroCharacter>> CurrentSet;

	for (AKWHeroCharacter* H : Events->GetHeroes())
	{
		if (!H)
		{
			continue;
		}
		if (IsHeroInside(H))
		{
			CurrentSet.Add(H);
			if (IsLocalPlayerHero(H))
			{
				bLocalNowInside = true;
			}
		}
	}

	TrackedHeroesInside = MoveTemp(CurrentSet);

	if (bLocalNowInside && !bLocalHeroInside)
	{
		bLocalHeroInside = true;
		if (Now - LastEntryToastTime >= 5.0)
		{
			LastEntryToastTime = Now;
			Events->Toast(NSLOCTEXT("KW", "SecretShopUnlocked", "SECRET SHOP UNLOCKED \u2014 Black-Market Cyber Tier Available (Press N)"));
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayUiSfx(TEXT("rune_pickup"), 1.32f, 0.58f);
			}
			UE_LOG(LogKachiWars, Log, TEXT("KWSecretShop: local player entered %s (Black-Market Cyber Tier unlocked)"), *ShopId.ToString());
		}
	}
	else if (!bLocalNowInside && bLocalHeroInside)
	{
		bLocalHeroInside = false;
	}
}

void AKWSecretShopVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateVisuals(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now >= NextTrackTime)
	{
		NextTrackTime = Now + 0.12;
		RefreshTrackedHeroes(Now);
	}
}

bool AKWSecretShopVolume::IsLocationInside(const FVector& WorldLocation, float ExtraRadiusCm) const
{
	const float MaxR = ShopRadiusCm + FMath::Max(0.f, ExtraRadiusCm);
	return FVector::DistSquared2D(GetActorLocation(), WorldLocation) <= MaxR * MaxR;
}

bool AKWSecretShopVolume::IsHeroInside(const AKWHeroCharacter* Hero) const
{
	if (!Hero || Hero->IsDead())
	{
		return false;
	}
	return IsLocationInside(Hero->GetActorLocation(), Hero->GetUnitRadius());
}

TArray<AKWHeroCharacter*> AKWSecretShopVolume::GetHeroesInside() const
{
	TArray<AKWHeroCharacter*> Out;
	for (const TWeakObjectPtr<AKWHeroCharacter>& Ptr : TrackedHeroesInside)
	{
		if (AKWHeroCharacter* H = Ptr.Get())
		{
			if (!H->IsDead())
			{
				Out.Add(H);
			}
		}
	}
	return Out;
}

AKWSecretShopVolume* AKWSecretShopVolume::FindSecretShopContainingHero(const AKWHeroCharacter* Hero)
{
	if (!Hero || Hero->IsDead())
	{
		return nullptr;
	}
	const UWorld* World = Hero->GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (int32 i = ActiveVolumes.Num() - 1; i >= 0; --i)
	{
		AKWSecretShopVolume* Vol = ActiveVolumes[i].Get();
		if (!Vol)
		{
			ActiveVolumes.RemoveAtSwap(i);
			continue;
		}
		if (Vol->GetWorld() == World && Vol->IsHeroInside(Hero))
		{
			return Vol;
		}
	}
	return nullptr;
}

bool AKWSecretShopVolume::IsHeroInAnySecretShop(const AKWHeroCharacter* Hero)
{
	if (!Hero || Hero->IsDead())
	{
		return false;
	}
	const UWorld* World = Hero->GetWorld();
	if (!World)
	{
		return false;
	}

	bool bHasVolumesInWorld = false;
	for (int32 i = ActiveVolumes.Num() - 1; i >= 0; --i)
	{
		AKWSecretShopVolume* Vol = ActiveVolumes[i].Get();
		if (!Vol)
		{
			ActiveVolumes.RemoveAtSwap(i);
			continue;
		}
		if (Vol->GetWorld() == World)
		{
			bHasVolumesInWorld = true;
			if (Vol->IsHeroInside(Hero))
			{
				return true;
			}
		}
	}

	// Fallback if a map only populated AKWGameState::SecretShops markers without spawning AKWSecretShopVolume actors.
	if (!bHasVolumesInWorld)
	{
		if (const AKWGameState* GS = World->GetGameState<AKWGameState>())
		{
			const float MaxR = 750.f + Hero->GetUnitRadius();
			const float MaxRSq = MaxR * MaxR;
			const FVector Loc = Hero->GetActorLocation();
			for (const FVector& S : GS->SecretShops)
			{
				if (FVector::DistSquared2D(S, Loc) <= MaxRSq)
				{
					return true;
				}
			}
		}
	}

	return false;
}

void AKWSecretShopVolume::GetAllSecretShops(const UObject* WorldContext, TArray<AKWSecretShopVolume*>& OutShops)
{
	OutShops.Reset();
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (int32 i = ActiveVolumes.Num() - 1; i >= 0; --i)
	{
		AKWSecretShopVolume* Vol = ActiveVolumes[i].Get();
		if (!Vol)
		{
			ActiveVolumes.RemoveAtSwap(i);
			continue;
		}
		if (Vol->GetWorld() == World)
		{
			OutShops.Add(Vol);
		}
	}
}
