#include "KWTeleportPad.h"
#include "KachiWars.h"
#include "KWEventsSubsystem.h"
#include "KWFogOfWar.h"
#include "KWHeroCharacter.h"
#include "KWPlayerController.h"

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
	bool IsHeadlessPadServer(const AActor* Actor)
	{
		return !Actor
			|| Actor->GetNetMode() == NM_DedicatedServer
			|| !FApp::CanEverRender()
			|| FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
	}

	UMaterialInterface* LoadOptionalPadMaterial(const TCHAR* ObjectPath)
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

	FLinearColor GetPadReadyPrimaryColor(uint8 InTeam)
	{
		// High-contrast vibrant sci-fi team plasma hues (Red #FF3B30 / Blue #00E5FF)
		return (InTeam == KWTeam::Red) ? KWColors::Hex(TEXT("FF3B30")) : KWColors::Hex(TEXT("00E5FF"));
	}

	FLinearColor GetPadReadyAccentColor(uint8 InTeam)
	{
		return (InTeam == KWTeam::Red) ? KWColors::Hex(TEXT("FF8A5B")) : KWColors::Hex(TEXT("7CF3FF"));
	}

	void ApplyHoloParams(UMaterialInstanceDynamic* Mid, bool bIsHoloMat, const FLinearColor& Col,
		float Intensity, float Opacity, float VerticalFade, float FadeHeight,
		float ScanSpacing, float ScanSpeed, float ScanAmount, float FresnelAmount,
		float PulseSpeed = 2.0f, float PulseAmp = 0.16f)
	{
		if (!Mid)
		{
			return;
		}
		if (bIsHoloMat)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Col);
			Mid->SetScalarParameterValue(TEXT("Intensity"), Intensity);
			Mid->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			Mid->SetScalarParameterValue(TEXT("VerticalFade"), VerticalFade);
			Mid->SetScalarParameterValue(TEXT("FadeHeight"), FadeHeight);
			Mid->SetScalarParameterValue(TEXT("ScanSpacing"), ScanSpacing);
			Mid->SetScalarParameterValue(TEXT("ScanSpeed"), ScanSpeed);
			Mid->SetScalarParameterValue(TEXT("ScanAmount"), ScanAmount);
			Mid->SetScalarParameterValue(TEXT("FresnelAmount"), FresnelAmount);
			Mid->SetScalarParameterValue(TEXT("PulseSpeed"), PulseSpeed);
			Mid->SetScalarParameterValue(TEXT("PulseAmp"), PulseAmp);
		}
		else
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Col * FMath::Max(0.2f, Intensity * Opacity));
		}
	}
}

AKWTeleportPad::AKWTeleportPad()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	bReplicates = true;
	bAlwaysRelevant = true;
	Tags.AddUnique(TEXT("KW.TeleportPad"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Cooked non-Nanite meshes (all under +DirectoriesToAlwaysCook or /Engine/BasicShapes — 100% WebGPU/Wasm-safe)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloRingMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloRing.SM_KW_HoloRing"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloCylMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloCylinder.SM_KW_HoloCylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloTeleMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloTelemetry.SM_KW_HoloTelemetry"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> VfxTubeMesh(TEXT("/Game/KachiWars/VFX/Meshes/SM_KW_Tube.SM_KW_Tube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> VfxBandMesh(TEXT("/Game/KachiWars/VFX/Meshes/SM_KW_Band.SM_KW_Band"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> VfxShardMesh(TEXT("/Game/KachiWars/VFX/Meshes/SM_KW_Shard.SM_KW_Shard"));

	bGroundUsesHoloRing = HoloRingMesh.Succeeded();
	bOuterBeamUsesHoloCyl = HoloCylMesh.Succeeded();
	bTelemetryUsesHoloMesh = HoloTeleMesh.Succeeded();
	bInnerBeamUsesTube = VfxTubeMesh.Succeeded();
	bBandUsesVfxMesh = VfxBandMesh.Succeeded();
	bCrystalUsesShard = VfxShardMesh.Succeeded();

	auto MakePart = [&](FName Name, USceneComponent* Parent, UStaticMesh* MeshObj,
		const FVector& RelLoc, const FRotator& RelRot, const FVector& RelScale, bool bCastShadow = false) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->SetRelativeLocation(RelLoc);
		Comp->SetRelativeRotation(RelRot);
		Comp->SetRelativeScale3D(RelScale);
		if (MeshObj)
		{
			Comp->SetStaticMesh(MeshObj);
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(bCastShadow);
		return Comp;
	};

	UStaticMesh* CylObj = CylMesh.Succeeded() ? CylMesh.Object.Get() : nullptr;
	UStaticMesh* CubeObj = CubeMesh.Succeeded() ? CubeMesh.Object.Get() : nullptr;
	UStaticMesh* ConeObj = ConeMesh.Succeeded() ? ConeMesh.Object.Get() : nullptr;
	UStaticMesh* RingObj = bGroundUsesHoloRing ? HoloRingMesh.Object.Get() : CylObj;
	UStaticMesh* BandObj = bBandUsesVfxMesh ? VfxBandMesh.Object.Get() : CylObj;

	// ---- 1. Multi-tier Armored Octagonal Dark-Steel Emitter Plinth (Z = 0..17 cm, walkable NoCollision) ----
	PlinthBase = MakePart(TEXT("PlinthBase"), Root, CylObj, FVector(0.f, 0.f, 4.5f), FRotator::ZeroRotator, FVector(4.16f, 4.16f, 0.09f));
	PlinthOctoA = MakePart(TEXT("PlinthOctoA"), Root, CubeObj, FVector(0.f, 0.f, 6.5f), FRotator(0.f, 0.f, 0.f), FVector(3.08f, 3.08f, 0.13f));
	PlinthOctoB = MakePart(TEXT("PlinthOctoB"), Root, CubeObj, FVector(0.f, 0.f, 6.5f), FRotator(0.f, 45.f, 0.f), FVector(3.08f, 3.08f, 0.13f));
	PlinthBezel = MakePart(TEXT("PlinthBezel"), Root, CylObj, FVector(0.f, 0.f, 10.5f), FRotator::ZeroRotator, FVector(3.22f, 3.22f, 0.10f));
	CoreDisc = MakePart(TEXT("CoreDisc"), Root, CylObj, FVector(0.f, 0.f, 15.2f), FRotator::ZeroRotator, FVector(2.32f, 2.32f, 0.04f));

	// ---- 2. Ground Concentric Holographic Rings & Rotating 12-Arc Telemetry Dial ----
	TriggerHalo = MakePart(TEXT("TriggerHalo"), Root, RingObj, FVector(0.f, 0.f, 5.5f), FRotator::ZeroRotator,
		bGroundUsesHoloRing ? FVector(2.04f, 2.04f, 1.f) : FVector(4.08f, 4.08f, 0.015f));
	CoreRingTrim = MakePart(TEXT("CoreRingTrim"), Root, RingObj, FVector(0.f, 0.f, 18.0f), FRotator::ZeroRotator,
		bGroundUsesHoloRing ? FVector(1.24f, 1.24f, 1.f) : FVector(2.48f, 2.48f, 0.015f));
	TelemetryRing = MakePart(TEXT("TelemetryRing"), Root,
		bTelemetryUsesHoloMesh ? HoloTeleMesh.Object.Get() : RingObj,
		FVector(0.f, 0.f, 16.5f), FRotator::ZeroRotator,
		bTelemetryUsesHoloMesh ? FVector(0.258f, 0.258f, 1.f) : (bGroundUsesHoloRing ? FVector(1.86f, 1.86f, 1.f) : FVector(3.72f, 3.72f, 0.015f)));
	ChargeRing = MakePart(TEXT("ChargeRing"), Root, RingObj, FVector(0.f, 0.f, 23.0f), FRotator::ZeroRotator,
		bGroundUsesHoloRing ? FVector(1.56f, 1.56f, 1.f) : FVector(3.12f, 3.12f, 0.015f));

	// ---- 3. 4 Angled Sci-Fi Pylon Prongs + Hovering Glowing Crystal Tips (45 / 135 / 225 / 315 deg) ----
	PylonStruts.Reserve(4);
	PylonCrystals.Reserve(4);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Deg = 45.f + 90.f * (float)i;
		const float Rad = FMath::DegreesToRadians(Deg);
		const float CosA = FMath::Cos(Rad);
		const float SinA = FMath::Sin(Rad);

		// Cantilevered dark-steel prong sloping slightly inward toward the energy pillar
		const FName StrutName(*FString::Printf(TEXT("PylonStrut_%d"), i));
		UStaticMeshComponent* Strut = MakePart(
			StrutName, Root, CubeObj,
			FVector(CosA * 176.f, SinA * 176.f, 56.f),
			FRotator(16.f, Deg, 0.f),
			FVector(0.32f, 0.22f, 1.24f));
		PylonStruts.Add(Strut);

		// Hovering crystal emitter tip above the angled pylon summit
		const FName CrystalName(*FString::Printf(TEXT("PylonCrystal_%d"), i));
		UStaticMeshComponent* Crystal = MakePart(
			CrystalName, Root,
			bCrystalUsesShard ? VfxShardMesh.Object.Get() : ConeObj,
			FVector(CosA * 160.f, SinA * 160.f, 122.f),
			FRotator(0.f, Deg, 0.f),
			bCrystalUsesShard ? FVector(1.30f, 1.30f, 0.66f) : FVector(0.34f, 0.34f, 0.68f));
		PylonCrystals.Add(Crystal);
	}

	// ---- 4. Dual Counter-Rotating Tilted Holographic Orbital Rings (RingInner & RingOuter) ----
	RingInnerPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RingInnerPivot"));
	RingInnerPivot->SetupAttachment(Root);
	RingInnerPivot->SetRelativeLocation(FVector(0.f, 0.f, 102.f));
	RingInnerPivot->SetRelativeRotation(FRotator(24.f, 0.f, -16.f));

	RingInnerDisc = MakePart(TEXT("RingInnerDisc"), RingInnerPivot, RingObj, FVector::ZeroVector, FRotator::ZeroRotator,
		bGroundUsesHoloRing ? FVector(1.34f, 1.34f, 1.f) : FVector(2.68f, 2.68f, 0.02f));
	RingInnerBand = MakePart(TEXT("RingInnerBand"), RingInnerPivot, BandObj,
		FVector(0.f, 0.f, bBandUsesVfxMesh ? -7.f : 0.f), FRotator::ZeroRotator,
		bBandUsesVfxMesh ? FVector(2.68f, 2.68f, 0.46f) : FVector(2.68f, 2.68f, 0.14f));

	RingOuterPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RingOuterPivot"));
	RingOuterPivot->SetupAttachment(Root);
	RingOuterPivot->SetRelativeLocation(FVector(0.f, 0.f, 118.f));
	RingOuterPivot->SetRelativeRotation(FRotator(-22.f, 45.f, 20.f));

	RingOuterDisc = MakePart(TEXT("RingOuterDisc"), RingOuterPivot, RingObj, FVector::ZeroVector, FRotator::ZeroRotator,
		bGroundUsesHoloRing ? FVector(1.78f, 1.78f, 1.f) : FVector(3.56f, 3.56f, 0.02f));
	RingOuterBand = MakePart(TEXT("RingOuterBand"), RingOuterPivot, BandObj,
		FVector(0.f, 0.f, bBandUsesVfxMesh ? -8.f : 0.f), FRotator::ZeroRotator,
		bBandUsesVfxMesh ? FVector(3.56f, 3.56f, 0.54f) : FVector(3.56f, 3.56f, 0.16f));

	// ---- 5. Vertical Shimmering Translucent Energy Light-Pillar + 2 Ascending Energy Bands ----
	BeamOuter = MakePart(TEXT("BeamOuter"), Root,
		bOuterBeamUsesHoloCyl ? HoloCylMesh.Object.Get() : CylObj,
		FVector(0.f, 0.f, bOuterBeamUsesHoloCyl ? 12.f : 245.f), FRotator::ZeroRotator,
		bOuterBeamUsesHoloCyl ? FVector(1.36f, 1.36f, 4.75f) : FVector(2.40f, 2.40f, 4.70f));

	BeamCore = MakePart(TEXT("BeamCore"), Root,
		bInnerBeamUsesTube ? VfxTubeMesh.Object.Get() : CylObj,
		FVector(0.f, 0.f, bInnerBeamUsesTube ? 14.f : 265.f), FRotator::ZeroRotator,
		bInnerBeamUsesTube ? FVector(1.06f, 1.06f, 5.15f) : FVector(1.05f, 1.05f, 5.10f));

	PulseBands.Reserve(2);
	for (int32 i = 0; i < 2; ++i)
	{
		const FName BandName(*FString::Printf(TEXT("PulseBand_%d"), i));
		UStaticMeshComponent* Band = MakePart(
			BandName, Root, BandObj,
			FVector(0.f, 0.f, 40.f + i * 180.f), FRotator::ZeroRotator,
			bBandUsesVfxMesh ? FVector(2.55f, 2.55f, 0.85f) : FVector(2.55f, 2.55f, 0.24f));
		PulseBands.Add(Band);
	}

	// ---- 6. Non-Shadowing Local Accent PointLight ----
	PadLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PadLight"));
	PadLight->SetupAttachment(Root);
	PadLight->SetRelativeLocation(FVector(0.f, 0.f, 185.f));
	PadLight->SetIntensity(9500.f);
	PadLight->SetAttenuationRadius(780.f);
	PadLight->SetCastShadows(false);
}

void AKWTeleportPad::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWTeleportPad, TeamId);
	DOREPLIFETIME(AKWTeleportPad, bIsBasePad);
	DOREPLIFETIME(AKWTeleportPad, LinkedLocation);
	DOREPLIFETIME(AKWTeleportPad, DestinationLabel);
}

void AKWTeleportPad::InitPad(uint8 InTeamId, bool bInBasePad, const FVector& InLinkedLocation, const FString& InDestinationLabel)
{
	TeamId = InTeamId;
	bIsBasePad = bInBasePad;
	LinkedLocation = InLinkedLocation;
	DestinationLabel = InDestinationLabel;

	if (!IsHeadlessPadServer(this))
	{
		EnsureDynamicMaterials();
		UpdateVisualState(0.f);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWTeleportPad::BeginPlay()
{
	Super::BeginPlay();

	// Dedicated / headless servers replicate pad state & warp RPCs without spending CPU on client VFX ticks
	if (IsHeadlessPadServer(this))
	{
		SetActorTickEnabled(false);
		return;
	}

	// Offset initial animation phase by world position so paired pads shimmer organically out of lockstep
	const FVector Loc = GetActorLocation();
	Phase = FMath::Fmod(FMath::Abs(Loc.X * 0.0013f + Loc.Y * 0.0017f), 6.283f);

	EnsureDynamicMaterials();
	UpdateVisualState(0.f);
}

void AKWTeleportPad::OnRep_PadConfig()
{
	if (!IsHeadlessPadServer(this))
	{
		EnsureDynamicMaterials();
		UpdateVisualState(0.f);
	}
}

void AKWTeleportPad::MulticastTriggerWarp_Implementation(bool bIsArrival)
{
	if (IsHeadlessPadServer(this))
	{
		return;
	}

	// Never leak enemy warp flash or Niagara burst VFX through Fog of War
	if (const UWorld* World = GetWorld())
	{
		if (const AKWPlayerController* KWPC = Cast<AKWPlayerController>(World->GetFirstPlayerController()))
		{
			if (!KWPC->IsSpectator())
			{
				if (const AKWHeroCharacter* LocalHero = KWPC->GetHero())
				{
					const uint8 ViewerTeam = LocalHero->GetTeam();
					if (ViewerTeam != TeamId)
					{
						if (const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this))
						{
							if (!Fow->IsWorldPointVisible(ViewerTeam, GetActorLocation()))
							{
								return;
							}
						}
					}
				}
			}
		}
	}

	WarpFlashRemaining = WarpFlashDuration;

	// Local-only burst VFX on the receiving client (avoids double-multicast traffic)
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FLinearColor TeamCol = GetPadReadyPrimaryColor(TeamId);
		const FVector PadLoc = GetActorLocation();
		Events->SpawnVfxLocal(
			TEXT("NS_Respawn"),
			PadLoc + FVector(0.f, 0.f, 18.f),
			FRotator::ZeroRotator,
			bIsArrival ? FMath::Lerp(TeamCol, FLinearColor::White, 0.35f) : TeamCol,
			bIsArrival ? 1.15f : 0.95f,
			TriggerRadiusCm * 1.15f);
	}
}

void AKWTeleportPad::EnsureDynamicMaterials()
{
	if (bMaterialsCreated)
	{
		return;
	}
	bMaterialsCreated = true;

	// Armored steel plinth & struts
	UMaterialInterface* MetalMat = LoadOptionalPadMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Metal.M_KW_Metal"));
	if (!MetalMat)
	{
		MetalMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (MetalMat)
	{
		MetalDarkMid = PlinthBase ? PlinthBase->CreateDynamicMaterialInstance(0, MetalMat) : nullptr;
		MetalTrimMid = PlinthBezel ? PlinthBezel->CreateDynamicMaterialInstance(0, MetalMat) : nullptr;
		if (MetalDarkMid)
		{
			const FLinearColor DarkSteel(0.032f, 0.050f, 0.082f, 1.f);
			MetalDarkMid->SetVectorParameterValue(TEXT("BaseColor"), DarkSteel);
			MetalDarkMid->SetVectorParameterValue(TEXT("Color"), DarkSteel);
			MetalDarkMid->SetScalarParameterValue(TEXT("Metallic"), 0.85f);
			MetalDarkMid->SetScalarParameterValue(TEXT("Roughness"), 0.26f);
			if (PlinthOctoA) PlinthOctoA->SetMaterial(0, MetalDarkMid);
			if (PlinthOctoB) PlinthOctoB->SetMaterial(0, MetalDarkMid);
		}
		if (MetalTrimMid)
		{
			const FLinearColor BrushedSteel(0.105f, 0.145f, 0.210f, 1.f);
			MetalTrimMid->SetVectorParameterValue(TEXT("BaseColor"), BrushedSteel);
			MetalTrimMid->SetVectorParameterValue(TEXT("Color"), BrushedSteel);
			MetalTrimMid->SetScalarParameterValue(TEXT("Metallic"), 0.88f);
			MetalTrimMid->SetScalarParameterValue(TEXT("Roughness"), 0.22f);
			for (UStaticMeshComponent* Strut : PylonStruts)
			{
				if (Strut) Strut->SetMaterial(0, MetalTrimMid);
			}
		}
	}

	// Emissive core disc & hovering pylon crystal tips
	UMaterialInterface* GlowMat = LoadOptionalPadMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Glow.M_KW_Glow"));
	bUsesGlowMat = (GlowMat != nullptr);
	if (!GlowMat)
	{
		GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}
	if (GlowMat)
	{
		CoreGlowMid = CoreDisc ? CoreDisc->CreateDynamicMaterialInstance(0, GlowMat) : nullptr;
		CrystalGlowMid = (PylonCrystals.Num() > 0 && PylonCrystals[0])
			? PylonCrystals[0]->CreateDynamicMaterialInstance(0, GlowMat)
			: nullptr;
		if (CrystalGlowMid)
		{
			for (int32 i = 1; i < PylonCrystals.Num(); ++i)
			{
				if (PylonCrystals[i]) PylonCrystals[i]->SetMaterial(0, CrystalGlowMid);
			}
		}
	}

	// Additive unlit holographic shader (M_KW_Holo: built-in VerticalFade, ascending scanlines, Fresnel rim!)
	UMaterialInterface* HoloMat = LoadOptionalPadMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Holo.M_KW_Holo"));
	bUsesHoloMat = (HoloMat != nullptr);
	if (!HoloMat)
	{
		HoloMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}
	if (HoloMat)
	{
		HoloBeamOuterMid = BeamOuter ? BeamOuter->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		HoloBeamCoreMid = BeamCore ? BeamCore->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;

		HoloRingInnerMid = RingInnerDisc ? RingInnerDisc->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		if (HoloRingInnerMid && RingInnerBand) RingInnerBand->SetMaterial(0, HoloRingInnerMid);

		HoloRingOuterMid = RingOuterDisc ? RingOuterDisc->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		if (HoloRingOuterMid && RingOuterBand) RingOuterBand->SetMaterial(0, HoloRingOuterMid);

		HoloGroundMid = TriggerHalo ? TriggerHalo->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		if (HoloGroundMid)
		{
			if (CoreRingTrim) CoreRingTrim->SetMaterial(0, HoloGroundMid);
			if (TelemetryRing)
			{
				// SM_KW_HoloTelemetry has 2 material slots (Cyan=0, White=1)
				TelemetryRing->SetMaterial(0, HoloGroundMid);
				if (TelemetryRing->GetNumMaterials() > 1)
				{
					TelemetryRing->SetMaterial(1, HoloGroundMid);
				}
			}
		}

		HoloChargeMid = ChargeRing ? ChargeRing->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;

		HoloBandMids.Reset();
		HoloBandMids.Reserve(PulseBands.Num());
		for (UStaticMeshComponent* Band : PulseBands)
		{
			HoloBandMids.Add(Band ? Band->CreateDynamicMaterialInstance(0, HoloMat) : nullptr);
		}
	}
}

void AKWTeleportPad::SetHologramVisibility(bool bShowFullHologram)
{
	if (bHologramVisible == bShowFullHologram)
	{
		return;
	}
	bHologramVisible = bShowFullHologram;

	for (UStaticMeshComponent* Comp : {
		CoreDisc.Get(),
		BeamOuter.Get(), BeamCore.Get(),
		RingInnerDisc.Get(), RingInnerBand.Get(),
		RingOuterDisc.Get(), RingOuterBand.Get(),
		TriggerHalo.Get(), CoreRingTrim.Get(), TelemetryRing.Get(), ChargeRing.Get() })
	{
		if (Comp)
		{
			Comp->SetVisibility(bShowFullHologram, false);
		}
	}
	for (UStaticMeshComponent* Band : PulseBands)
	{
		if (Band) Band->SetVisibility(bShowFullHologram, false);
	}
	for (UStaticMeshComponent* Crystal : PylonCrystals)
	{
		if (Crystal) Crystal->SetVisibility(bShowFullHologram, false);
	}
	if (PadLight)
	{
		PadLight->SetVisibility(bShowFullHologram);
	}
}

void AKWTeleportPad::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateVisualState(DeltaSeconds);
}

void AKWTeleportPad::UpdateVisualState(float DeltaSeconds)
{
	Phase += DeltaSeconds;
	if (WarpFlashRemaining > 0.f)
	{
		WarpFlashRemaining = FMath::Max(0.f, WarpFlashRemaining - DeltaSeconds);
	}
	if (ReadyChimeFlash > 0.f)
	{
		ReadyChimeFlash = FMath::Max(0.f, ReadyChimeFlash - DeltaSeconds);
	}

	// Determine local viewer team, spectating status, and teleport cooldown
	bool bSpectating = true;
	bool bAllied = true;
	float LocalCooldown = 0.f;
	uint8 ViewerTeam = TeamId;

	if (const UWorld* World = GetWorld())
	{
		if (const AKWPlayerController* KWPC = Cast<AKWPlayerController>(World->GetFirstPlayerController()))
		{
			bSpectating = KWPC->IsSpectator();
			if (!bSpectating)
			{
				if (const AKWHeroCharacter* LocalHero = KWPC->GetHero())
				{
					ViewerTeam = LocalHero->GetTeam();
					bAllied = (ViewerTeam == TeamId);
					if (bAllied)
					{
						LocalCooldown = LocalHero->GetTeleportCooldownRemaining();
					}
				}
			}
		}
	}

	// Enemy pads respect Fog of War so their vertical light-pillars never peek out of unrevealed fog
	if (!bSpectating && !bAllied)
	{
		if (const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this))
		{
			if (!Fow->IsWorldPointVisible(ViewerTeam, GetActorLocation()))
			{
				SetHologramVisibility(false);
				return;
			}
		}
	}
	SetHologramVisibility(true);

	// Detect cooldown completion for a crisp recharge-ready flash pulse
	if (bAllied && !bSpectating)
	{
		if (PrevViewerCooldown > 0.05f && LocalCooldown <= 0.f)
		{
			ReadyChimeFlash = 0.65f;
		}
		PrevViewerCooldown = LocalCooldown;
	}

	const bool bOnCooldown = (bAllied && !bSpectating && LocalCooldown > 0.f);
	const float ChargeProgress = bOnCooldown
		? FMath::Clamp(1.f - (LocalCooldown / PadCooldownRef), 0.f, 1.f)
		: 1.f;
	const float WarpAlpha = FMath::Clamp(WarpFlashRemaining / WarpFlashDuration, 0.f, 1.f);
	const float ReadyPulse = FMath::Clamp(ReadyChimeFlash / 0.65f, 0.f, 1.f);
	const float BurstBoost = FMath::Max(WarpAlpha, ReadyPulse * 0.75f);
	const float Breath = 0.5f + 0.5f * FMath::Sin(Phase * 2.8f);

	const FLinearColor TeamCol = GetPadReadyPrimaryColor(TeamId);
	const FLinearColor TeamAccent = GetPadReadyAccentColor(TeamId);
	const FLinearColor AmberCol = KWColors::Hex(TEXT("F59E0B"));
	const FLinearColor AmberWarm = KWColors::Hex(TEXT("FBBF24"));

	// Live palette: vibrant Team Red/Cyan when READY, dimmed Amber when on CD, white-hot flare on WARP
	FLinearColor PrimaryCol = bOnCooldown ? FMath::Lerp(AmberCol, TeamCol, ChargeProgress * 0.25f) : TeamCol;
	FLinearColor SecondaryCol = bOnCooldown ? AmberWarm : TeamAccent;
	if (BurstBoost > 0.01f)
	{
		PrimaryCol = FMath::Lerp(PrimaryCol, FLinearColor::White, BurstBoost * 0.62f);
		SecondaryCol = FMath::Lerp(SecondaryCol, FLinearColor::White, BurstBoost * 0.78f);
	}

	const float EnemyScale = (!bSpectating && !bAllied) ? 0.65f : 1.0f;
	const float StateIntensity = (bOnCooldown ? (0.36f + 0.16f * ChargeProgress) : 1.0f) * EnemyScale;
	const float EnergyMult = StateIntensity + BurstBoost * 2.15f;

	// ---- Spin dual counter-rotating tilted orbital rings + telemetry & charge rings ----
	const float SpinBoost = 1.f + WarpAlpha * 3.4f + ReadyPulse * 1.4f;
	const float InnerRate = (bOnCooldown ? (88.f + 135.f * ChargeProgress) : 64.f) * SpinBoost;
	const float OuterRate = (bOnCooldown ? -28.f : -42.f) * SpinBoost;
	RingInnerYaw = FMath::Fmod(RingInnerYaw + DeltaSeconds * InnerRate, 360.f);
	RingOuterYaw = FMath::Fmod(RingOuterYaw + DeltaSeconds * OuterRate, 360.f);
	TelemetryYaw = FMath::Fmod(TelemetryYaw + DeltaSeconds * (bOnCooldown ? -48.f : 18.f) * SpinBoost, 360.f);
	ChargeRingYaw = FMath::Fmod(ChargeRingYaw + DeltaSeconds * (bOnCooldown ? (130.f + 160.f * ChargeProgress) : -24.f), 360.f);

	const float WobbleA = 4.5f * FMath::Sin(Phase * 1.5f);
	const float WobbleB = 4.5f * FMath::Cos(Phase * 1.15f);
	if (RingInnerPivot)
	{
		RingInnerPivot->SetRelativeRotation(FRotator(24.f + WobbleA, RingInnerYaw, -16.f + WobbleB * 0.6f));
		const float InnerZ = (bOnCooldown ? 76.f : 102.f) + 6.f * FMath::Sin(Phase * 2.1f) + WarpAlpha * 28.f;
		RingInnerPivot->SetRelativeLocation(FVector(0.f, 0.f, InnerZ));
	}
	if (RingOuterPivot)
	{
		RingOuterPivot->SetRelativeRotation(FRotator(-22.f - WobbleB * 0.7f, RingOuterYaw, 20.f + WobbleA * 0.5f));
		const float OuterZ = (bOnCooldown ? 88.f : 118.f) + 6.f * FMath::Cos(Phase * 1.7f) + WarpAlpha * 18.f;
		RingOuterPivot->SetRelativeLocation(FVector(0.f, 0.f, OuterZ));
	}
	if (TelemetryRing)
	{
		TelemetryRing->SetRelativeRotation(FRotator(0.f, TelemetryYaw, 0.f));
	}
	if (ChargeRing)
	{
		ChargeRing->SetRelativeRotation(FRotator(0.f, ChargeRingYaw, 0.f));
		const float ChargeRadiusScale = bGroundUsesHoloRing
			? (bOnCooldown ? FMath::Lerp(1.18f, 1.82f, ChargeProgress) : (1.56f + 0.05f * Breath))
			: (bOnCooldown ? FMath::Lerp(2.36f, 3.64f, ChargeProgress) : 3.12f);
		ChargeRing->SetRelativeScale3D(FVector(ChargeRadiusScale, ChargeRadiusScale, bGroundUsesHoloRing ? 1.f : 0.015f));
	}

	// ---- Hover & pulse the 4 angled pylon crystal tips ----
	for (int32 i = 0; i < PylonCrystals.Num(); ++i)
	{
		if (UStaticMeshComponent* Crystal = PylonCrystals[i])
		{
			const float Deg = 45.f + 90.f * (float)i;
			const float Rad = FMath::DegreesToRadians(Deg);
			const float Bob = (bOnCooldown ? 4.f : 9.f) * FMath::Sin(Phase * 2.6f + i * 1.57f);
			Crystal->SetRelativeLocation(FVector(FMath::Cos(Rad) * 160.f, FMath::Sin(Rad) * 160.f, 122.f + Bob + WarpAlpha * 16.f));
			Crystal->SetRelativeRotation(FRotator(0.f, Deg + Phase * 52.f * SpinBoost, 0.f));
		}
	}

	// ---- Dynamic Vertical Beam Height & Width (tall vivid beacon when READY, compact charging column on CD, intense flare on WARP) ----
	const float BeamHeightFactor = (bOnCooldown ? (0.44f + 0.18f * ChargeProgress) : 1.0f) * EnemyScale + WarpAlpha * 0.42f;
	const float OuterH = 4.75f * BeamHeightFactor;
	const float CoreH = 5.15f * BeamHeightFactor;
	const float OuterR = 1.36f * (1.f + WarpAlpha * 0.24f);
	const float CoreR = 1.06f * (1.f + WarpAlpha * 0.45f + 0.06f * Breath);

	if (BeamOuter)
	{
		if (bOuterBeamUsesHoloCyl)
		{
			BeamOuter->SetRelativeScale3D(FVector(OuterR, OuterR, OuterH));
		}
		else
		{
			BeamOuter->SetRelativeLocation(FVector(0.f, 0.f, 12.f + OuterH * 50.f));
			BeamOuter->SetRelativeScale3D(FVector(OuterR * 1.8f, OuterR * 1.8f, OuterH));
		}
	}
	if (BeamCore)
	{
		if (bInnerBeamUsesTube)
		{
			BeamCore->SetRelativeScale3D(FVector(CoreR, CoreR, CoreH));
		}
		else
		{
			BeamCore->SetRelativeLocation(FVector(0.f, 0.f, 14.f + CoreH * 50.f));
			BeamCore->SetRelativeScale3D(FVector(CoreR, CoreR, CoreH));
		}
	}

	// ---- Staggered ascending holographic pulse bands inside the light-pillar ----
	const float MaxBandZ = 390.f * BeamHeightFactor;
	const float BandCycleSpeed = (bOnCooldown ? 0.34f : 0.56f) * (1.f + WarpAlpha * 2.2f);
	for (int32 i = 0; i < PulseBands.Num(); ++i)
	{
		UStaticMeshComponent* Band = PulseBands[i];
		UMaterialInstanceDynamic* BandMid = HoloBandMids.IsValidIndex(i) ? HoloBandMids[i].Get() : nullptr;
		if (!Band)
		{
			continue;
		}
		const float T = FMath::Fmod(Phase * BandCycleSpeed + 0.5f * (float)i, 1.f);
		const float ZPos = 18.f + T * MaxBandZ;
		const float RadiusShrink = FMath::Lerp(2.62f, 2.05f, T) * (1.f + WarpAlpha * 0.18f);
		Band->SetRelativeLocation(FVector(0.f, 0.f, ZPos));
		Band->SetRelativeRotation(FRotator(0.f, (i == 0 ? 1.f : -1.f) * Phase * 48.f, 0.f));
		Band->SetRelativeScale3D(FVector(RadiusShrink, RadiusShrink, bBandUsesVfxMesh ? 0.85f : 0.22f));

		const float BandFade = FMath::Sin(T * PI);
		ApplyHoloParams(BandMid, bUsesHoloMat, SecondaryCol,
			4.6f * EnergyMult,
			FMath::Clamp(0.58f * BandFade * (bOnCooldown ? 0.45f : 1.f), 0.f, 1.f),
			0.f, 200.f, 24.f, 1.f, 0.f, 0.4f, 0.f, 0.f);
	}

	// ---- Update Dynamic Material Parameters ----
	if (CoreGlowMid)
	{
		if (bUsesGlowMat)
		{
			CoreGlowMid->SetVectorParameterValue(TEXT("Color"), PrimaryCol);
			CoreGlowMid->SetScalarParameterValue(TEXT("Intensity"), 6.5f * EnergyMult);
			CoreGlowMid->SetScalarParameterValue(TEXT("PulseSpeed"), bOnCooldown ? 1.0f : 2.2f);
			CoreGlowMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.24f);
			CoreGlowMid->SetScalarParameterValue(TEXT("FlowAmount"), 0.f);
		}
		else
		{
			CoreGlowMid->SetVectorParameterValue(TEXT("Color"), PrimaryCol * (4.5f * EnergyMult));
		}
	}

	if (CrystalGlowMid)
	{
		if (bUsesGlowMat)
		{
			CrystalGlowMid->SetVectorParameterValue(TEXT("Color"), SecondaryCol);
			CrystalGlowMid->SetScalarParameterValue(TEXT("Intensity"), 9.0f * EnergyMult);
			CrystalGlowMid->SetScalarParameterValue(TEXT("PulseSpeed"), bOnCooldown ? 1.4f : 3.0f);
			CrystalGlowMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.28f);
			CrystalGlowMid->SetScalarParameterValue(TEXT("FlowAmount"), 0.f);
		}
		else
		{
			CrystalGlowMid->SetVectorParameterValue(TEXT("Color"), SecondaryCol * (6.0f * EnergyMult));
		}
	}

	// Subtle emissive reflection tint on steel bezel during warp surge
	if (MetalTrimMid)
	{
		MetalTrimMid->SetVectorParameterValue(TEXT("EmissiveColor"), PrimaryCol);
		MetalTrimMid->SetScalarParameterValue(TEXT("EmissiveStrength"), BurstBoost * 2.5f);
	}

	// Vertical holographic outer shimmer pillar + bright inner core spire
	ApplyHoloParams(HoloBeamOuterMid, bUsesHoloMat, PrimaryCol,
		4.2f * EnergyMult,
		bOnCooldown ? 0.24f : (0.44f + 0.08f * Breath),
		1.f, FMath::Max(160.f, 465.f * BeamHeightFactor),
		28.f, bOnCooldown ? 0.7f : 1.75f, 1.15f, 0.88f, 2.2f, 0.18f);

	ApplyHoloParams(HoloBeamCoreMid, bUsesHoloMat, SecondaryCol,
		5.4f * EnergyMult,
		bOnCooldown ? 0.18f : (0.36f + 0.08f * Breath),
		1.f, FMath::Max(180.f, 505.f * BeamHeightFactor),
		20.f, bOnCooldown ? 1.1f : 2.6f, 1.35f, 0.45f, 2.8f, 0.20f);

	// Dual counter-rotating orbital rings
	ApplyHoloParams(HoloRingInnerMid, bUsesHoloMat, SecondaryCol,
		5.8f * EnergyMult,
		bOnCooldown ? 0.62f : 0.78f,
		0.f, 200.f, 22.f, 0.f, 0.f, 0.25f, 2.4f, 0.16f);

	ApplyHoloParams(HoloRingOuterMid, bUsesHoloMat, PrimaryCol,
		5.0f * EnergyMult,
		bOnCooldown ? 0.42f : 0.72f,
		0.f, 200.f, 22.f, 0.f, 0.f, 0.25f, 1.8f, 0.14f);

	// Ground trigger halo, core trim & telemetry compass
	ApplyHoloParams(HoloGroundMid, bUsesHoloMat, PrimaryCol,
		5.2f * EnergyMult,
		bOnCooldown ? 0.46f : 0.76f,
		0.f, 200.f, 22.f, 0.f, 0.f, 0.f, 2.0f, 0.18f);

	// Dedicated charge-up ring (bright spinning amber on CD, crisp accent ring when READY)
	ApplyHoloParams(HoloChargeMid, bUsesHoloMat, bOnCooldown ? AmberWarm : SecondaryCol,
		bOnCooldown ? (7.2f * (0.65f + 0.35f * ChargeProgress)) : (3.6f * EnergyMult),
		bOnCooldown ? 0.88f : 0.44f,
		0.f, 200.f, 22.f, 0.f, 0.f, 0.f, bOnCooldown ? 4.2f : 2.0f, 0.24f);

	// Non-shadowing local accent light on surrounding arena deck
	if (PadLight)
	{
		PadLight->SetLightColor(PrimaryCol);
		const float BaseIntensity = bOnCooldown ? 3200.f : (9200.f + 1600.f * Breath);
		PadLight->SetIntensity(BaseIntensity * EnemyScale + WarpAlpha * 16000.f + ReadyPulse * 6000.f);
	}
}
