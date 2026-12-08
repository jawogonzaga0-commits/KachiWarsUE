#include "KWGoalZone.h"
#include "KachiWars.h"
#include "KWAudioSubsystem.h"
#include "KWEventsSubsystem.h"
#include "KWGameState.h"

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
	bool IsHeadlessGoalServer(const AActor* Actor)
	{
		return !Actor
			|| Actor->GetNetMode() == NM_DedicatedServer
			|| !FApp::CanEverRender()
			|| FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
	}

	UMaterialInterface* LoadOptionalGoalMaterial(const TCHAR* ObjectPath)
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

	FLinearColor GetGoalPrimaryColor(uint8 InTeam)
	{
		// Vibrant Orange-Red vs Electric Cyan-Blue for crisp daylight readability on Tropical Arena
		return (InTeam == KWTeam::Red) ? KWColors::Hex(TEXT("FF4B2B")) : KWColors::Hex(TEXT("00D8FF"));
	}

	FLinearColor GetGoalAccentColor(uint8 InTeam)
	{
		return (InTeam == KWTeam::Red) ? KWColors::Hex(TEXT("FF9F43")) : KWColors::Hex(TEXT("60A5FA"));
	}

	void SetGoalHoloParams(UMaterialInstanceDynamic* Mid, bool bIsHoloMat, const FLinearColor& Col,
		float Intensity, float Opacity, float VerticalFade, float FadeHeight,
		float ScanSpacing, float ScanSpeed, float ScanAmount, float FresnelAmount,
		float PulseSpeed = 2.0f, float PulseAmp = 0.18f)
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
			Mid->SetVectorParameterValue(TEXT("Color"), Col * FMath::Max(0.15f, Intensity * Opacity));
		}
	}
}

AKWGoalZone::AKWGoalZone()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetNetUpdateFrequency(10.f);
	Tags.AddUnique(TEXT("KW.GoalZone"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Cooked non-Nanite meshes only (100% WebGPU/Wasm-safe)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloRingMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloRing.SM_KW_HoloRing"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloCylMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloCylinder.SM_KW_HoloCylinder"));

	bUsesHoloRing = HoloRingMesh.Succeeded();
	bUsesHoloCyl = HoloCylMesh.Succeeded();

	UStaticMesh* CylObj = CylMesh.Succeeded() ? CylMesh.Object.Get() : nullptr;
	UStaticMesh* CubeObj = CubeMesh.Succeeded() ? CubeMesh.Object.Get() : nullptr;
	UStaticMesh* RingObj = bUsesHoloRing ? HoloRingMesh.Object.Get() : CylObj;
	UStaticMesh* WallObj = bUsesHoloCyl ? HoloCylMesh.Object.Get() : CylObj;

	auto MakePart = [&](FName Name, UStaticMesh* MeshObj, const FVector& RelLoc, const FRotator& RelRot, const FVector& RelScale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Root);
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
		Comp->SetCastShadow(false);
		return Comp;
	};

	// Outer perimeter holographic ring (exact GoalRadiusCm boundary)
	OuterRing = MakePart(TEXT("OuterRing"), RingObj, FVector(0.f, 0.f, 6.f), FRotator::ZeroRotator, FVector(4.2f, 4.2f, 1.f));

	// Concentric inner charge ring (reflects remaining points ratio)
	InnerRing = MakePart(TEXT("InnerRing"), RingObj, FVector(0.f, 0.f, 9.f), FRotator::ZeroRotator, FVector(3.0f, 3.0f, 1.f));

	// Subtle translucent vertical holographic perimeter barrier
	PerimeterCylinder = MakePart(TEXT("PerimeterCylinder"), WallObj,
		FVector(0.f, 0.f, bUsesHoloCyl ? 6.f : 65.f), FRotator::ZeroRotator,
		bUsesHoloCyl ? FVector(4.12f, 4.12f, 1.25f) : FVector(8.24f, 8.24f, 1.25f));

	// Glowing center scoring sigil disc
	CoreEmblem = MakePart(TEXT("CoreEmblem"), CylObj, FVector(0.f, 0.f, 7.f), FRotator::ZeroRotator, FVector(1.85f, 1.85f, 0.03f));

	// Gently hovering & spinning holographic scoring hoop above the center pad
	OrbitRing = MakePart(TEXT("OrbitRing"), RingObj, FVector(0.f, 0.f, 52.f), FRotator(10.f, 0.f, 0.f), FVector(1.55f, 1.55f, 1.f));

	// 6 tilted shattered rim shards (only visible when bBroken == true)
	ShatterShards.Reserve(6);
	for (int32 i = 0; i < 6; ++i)
	{
		const FName ShardName(*FString::Printf(TEXT("ShatterShard_%d"), i));
		UStaticMeshComponent* Shard = MakePart(ShardName, CubeObj, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.1f, 0.22f, 0.08f));
		Shard->SetVisibility(false, false);
		ShatterShards.Add(Shard);
	}

	// Non-shadowing floor accent light
	GoalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GoalLight"));
	GoalLight->SetupAttachment(Root);
	GoalLight->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	GoalLight->SetIntensity(7500.f);
	GoalLight->SetAttenuationRadius(680.f);
	GoalLight->SetCastShadows(false);

	ApplyGeometryScale();
}

void AKWGoalZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWGoalZone, TeamId);
	DOREPLIFETIME(AKWGoalZone, GoalTier);
	DOREPLIFETIME(AKWGoalZone, LaneId);
	DOREPLIFETIME(AKWGoalZone, GoalRadiusCm);
	DOREPLIFETIME(AKWGoalZone, MaxPoints);
	DOREPLIFETIME(AKWGoalZone, RemainingPoints);
	DOREPLIFETIME(AKWGoalZone, bBroken);
	DOREPLIFETIME(AKWGoalZone, WeakenedUntilTime);
}

void AKWGoalZone::BeginPlay()
{
	Super::BeginPlay();

	// Dedicated / headless server never spends CPU on visual ring ticks
	if (IsHeadlessGoalServer(this))
	{
		SetActorTickEnabled(false);
		return;
	}

	const FVector Loc = GetActorLocation();
	VisualPhase = FMath::Fmod(FMath::Abs(Loc.X * 0.0009f + Loc.Y * 0.0013f), 6.283f);

	ApplyGeometryScale();
	EnsureDynamicMaterials();
	UpdateVisualState(0.f);
}

void AKWGoalZone::InitGoal(uint8 InTeam, int32 InTier, FName InLane, int32 InMaxPoints, float InRadiusCm)
{
	TeamId = InTeam;
	GoalTier = InTier;
	LaneId = InLane;
	MaxPoints = FMath::Max(0, InMaxPoints);
	RemainingPoints = MaxPoints;
	GoalRadiusCm = FMath::Max(100.f, InRadiusCm);
	bBroken = false;
	WeakenedUntilTime = 0.0;
	ScoreFlashRemaining = 0.f;

	if (!IsHeadlessGoalServer(this))
	{
		SetActorTickEnabled(true);
		ApplyGeometryScale();
		EnsureDynamicMaterials();
		UpdateVisualState(0.f);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

double AKWGoalZone::GetSyncedServerTime() const
{
	const UWorld* W = GetWorld();
	if (const AKWGameState* GS = W ? W->GetGameState<AKWGameState>() : nullptr)
	{
		return GS->GetServerWorldTimeSeconds();
	}
	return W ? W->GetTimeSeconds() : 0.0;
}

bool AKWGoalZone::IsWeakenedNow() const
{
	return IsWeakened(GetSyncedServerTime());
}

float AKWGoalZone::GetWeakenedRemaining() const
{
	if (bBroken)
	{
		return 0.f;
	}
	const double Rem = WeakenedUntilTime - GetSyncedServerTime();
	return Rem > 0.0 ? (float)Rem : 0.f;
}

void AKWGoalZone::SetWeakenedFor(float Seconds)
{
	if (!HasAuthority() || bBroken)
	{
		return;
	}
	if (Seconds <= 0.f)
	{
		WeakenedUntilTime = 0.0;
	}
	else
	{
		const double TargetEnd = GetSyncedServerTime() + (double)Seconds;
		WeakenedUntilTime = FMath::Max(WeakenedUntilTime, TargetEnd);
	}
	if (!IsHeadlessGoalServer(this))
	{
		SetActorTickEnabled(true);
		EnsureDynamicMaterials();
		UpdateVisualState(0.f);
	}
	ForceNetUpdate();
}

bool AKWGoalZone::IsPointInside(const FVector& WorldPos) const
{
	return FVector::DistSquared2D(GetActorLocation(), WorldPos) <= FMath::Square(GoalRadiusCm);
}

int32 AKWGoalZone::ApplyScoredPoints(int32 Points, bool& bOutBrokeGoal)
{
	bOutBrokeGoal = false;
	if (!HasAuthority() || bBroken || Points <= 0)
	{
		return 0;
	}

	if (!IsUnlimited())
	{
		RemainingPoints = FMath::Max(0, RemainingPoints - Points);
		if (RemainingPoints <= 0)
		{
			bBroken = true;
			bOutBrokeGoal = true;
			WeakenedUntilTime = 0.0;
		}
	}

	MulticastGoalScored(Points, bOutBrokeGoal);
	ForceNetUpdate();

	UE_LOG(LogKachiWars, Display, TEXT("KWGoalZone: Team=%s Tier=%d Lane=%s scored %d pts (remaining=%d/%d broken=%d)"),
		*KWTeam::Name(TeamId), GoalTier, *LaneId.ToString(), Points, RemainingPoints, MaxPoints, bBroken ? 1 : 0);
	return Points;
}

void AKWGoalZone::MulticastGoalScored_Implementation(int32 Points, bool bBrokeGoal)
{
	if (IsHeadlessGoalServer(this))
	{
		return;
	}

	if (bBrokeGoal)
	{
		bBroken = true;
		WeakenedUntilTime = 0.0;
	}

	ScoreFlashRemaining = ScoreFlashDuration;
	SetActorTickEnabled(true);

	const FVector Loc = GetActorLocation();
	const FLinearColor GoldCol = KWColors::Hex(TEXT("FACC15"));
	const FLinearColor TeamCol = GetGoalPrimaryColor(TeamId);
	const FLinearColor BurstCol = bBrokeGoal ? GoldCol : FMath::Lerp(TeamCol, GoldCol, 0.55f);

	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfxLocal(TEXT("NS_LevelUp"), Loc + FVector(0.f, 0.f, 18.f), FRotator::ZeroRotator,
			BurstCol, FMath::Clamp(1.1f + Points * 0.015f, 1.1f, 2.2f), GoalRadiusCm * 0.9f);
		Events->SpawnVfxLocal(TEXT("NS_Respawn"), Loc + FVector(0.f, 0.f, 14.f), FRotator::ZeroRotator,
			GoldCol, 1.25f, GoalRadiusCm);
		if (bBrokeGoal)
		{
			Events->SpawnVfxLocal(TEXT("NS_GroundSmash"), Loc + FVector(0.f, 0.f, 10.f), FRotator::ZeroRotator,
				GoldCol, 1.85f, GoalRadiusCm * 1.15f);
			Events->SpawnVfxLocal(TEXT("NS_Death"), Loc + FVector(0.f, 0.f, 24.f), FRotator::ZeroRotator,
				TeamCol, 2.0f, GoalRadiusCm);
		}
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(bBrokeGoal ? TEXT("large_explosion") : TEXT("level_up"), Loc, bBrokeGoal ? 0.92f : 1.08f, 0.96f);
	}

	EnsureDynamicMaterials();
	UpdateVisualState(0.f);
}

void AKWGoalZone::OnRep_GoalState()
{
	if (!IsHeadlessGoalServer(this))
	{
		SetActorTickEnabled(true);
		ApplyGeometryScale();
		EnsureDynamicMaterials();
		UpdateVisualState(0.f);
	}
}

void AKWGoalZone::ApplyGeometryScale()
{
	const float R = FMath::Max(100.f, GoalRadiusCm);
	// SM_KW_HoloRing native radius = 100 cm; BasicShapes/Cylinder native radius = 50 cm
	const float RingScale = bUsesHoloRing ? (R / 100.f) : (R / 50.f);
	const float RingZ = bUsesHoloRing ? 1.f : 0.018f;

	if (OuterRing)
	{
		OuterRing->SetRelativeLocation(FVector(0.f, 0.f, 6.f));
		OuterRing->SetRelativeScale3D(FVector(RingScale, RingScale, RingZ));
	}
	if (InnerRing)
	{
		const float InnerScale = RingScale * 0.72f;
		InnerRing->SetRelativeLocation(FVector(0.f, 0.f, 9.f));
		InnerRing->SetRelativeScale3D(FVector(InnerScale, InnerScale, RingZ));
	}
	if (PerimeterCylinder)
	{
		const float WallScaleXY = bUsesHoloCyl ? (R * 0.98f / 100.f) : (R * 0.98f / 50.f);
		PerimeterCylinder->SetRelativeLocation(FVector(0.f, 0.f, bUsesHoloCyl ? 6.f : 62.f));
		PerimeterCylinder->SetRelativeScale3D(FVector(WallScaleXY, WallScaleXY, 1.2f));
	}
	if (CoreEmblem)
	{
		const float CoreScale = (R * 0.24f) / 50.f;
		CoreEmblem->SetRelativeLocation(FVector(0.f, 0.f, 7.f));
		CoreEmblem->SetRelativeScale3D(FVector(CoreScale, CoreScale, 0.025f));
	}
	if (OrbitRing)
	{
		const float OrbitScale = RingScale * 0.36f;
		OrbitRing->SetRelativeLocation(FVector(0.f, 0.f, 52.f));
		OrbitRing->SetRelativeScale3D(FVector(OrbitScale, OrbitScale, RingZ));
	}
	for (int32 i = 0; i < ShatterShards.Num(); ++i)
	{
		if (UStaticMeshComponent* Shard = ShatterShards[i])
		{
			const float Deg = (360.f / (float)ShatterShards.Num()) * (float)i + 15.f;
			const float Rad = FMath::DegreesToRadians(Deg);
			const float RadialDist = R * ((i % 2 == 0) ? 0.95f : 0.88f);
			const float TiltPitch = (i % 2 == 0) ? 10.f : -8.f;
			const float TiltRoll = (i % 3 == 0) ? 14.f : -12.f;
			Shard->SetRelativeLocation(FVector(FMath::Cos(Rad) * RadialDist, FMath::Sin(Rad) * RadialDist, 10.f));
			Shard->SetRelativeRotation(FRotator(TiltPitch, Deg + 90.f, TiltRoll));
			Shard->SetRelativeScale3D(FVector((R * 0.28f) / 100.f, 0.26f, 0.09f));
		}
	}
	if (GoalLight)
	{
		GoalLight->SetAttenuationRadius(R * 1.65f);
	}
}

void AKWGoalZone::EnsureDynamicMaterials()
{
	if (bMaterialsCreated || IsHeadlessGoalServer(this))
	{
		return;
	}
	bMaterialsCreated = true;

	UMaterialInterface* HoloMat = LoadOptionalGoalMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Holo.M_KW_Holo"));
	bUsesHoloMat = (HoloMat != nullptr);
	if (!HoloMat)
	{
		HoloMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}

	UMaterialInterface* GlowMat = LoadOptionalGoalMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Glow.M_KW_Glow"));
	bUsesGlowMat = (GlowMat != nullptr);
	if (!GlowMat)
	{
		GlowMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}

	if (HoloMat)
	{
		OuterRingMid = OuterRing ? OuterRing->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		InnerRingMid = InnerRing ? InnerRing->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		PerimeterCylMid = PerimeterCylinder ? PerimeterCylinder->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
		OrbitRingMid = OrbitRing ? OrbitRing->CreateDynamicMaterialInstance(0, HoloMat) : nullptr;
	}
	if (GlowMat)
	{
		CoreEmblemMid = CoreEmblem ? CoreEmblem->CreateDynamicMaterialInstance(0, GlowMat) : nullptr;
	}

	UMaterialInterface* ShatterBaseMat = LoadOptionalGoalMaterial(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Metal.M_KW_Metal"));
	if (!ShatterBaseMat)
	{
		ShatterBaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (ShatterBaseMat && ShatterShards.Num() > 0 && ShatterShards[0])
	{
		ShatterMid = ShatterShards[0]->CreateDynamicMaterialInstance(0, ShatterBaseMat);
		for (int32 i = 1; i < ShatterShards.Num(); ++i)
		{
			if (ShatterShards[i])
			{
				ShatterShards[i]->SetMaterial(0, ShatterMid);
			}
		}
	}
}

void AKWGoalZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateVisualState(DeltaSeconds);
}

void AKWGoalZone::UpdateVisualState(float DeltaSeconds)
{
	if (IsHeadlessGoalServer(this))
	{
		return;
	}

	VisualPhase += DeltaSeconds;
	if (ScoreFlashRemaining > 0.f)
	{
		ScoreFlashRemaining = FMath::Max(0.f, ScoreFlashRemaining - DeltaSeconds);
	}

	const double ServerNow = GetSyncedServerTime();
	const bool bWeakened = IsWeakened(ServerNow);
	const float FlashAlpha = GetScoreFlashAlpha();
	const float Breath = 0.5f + 0.5f * FMath::Sin(VisualPhase * (bWeakened ? 4.8f : 2.3f));

	const FLinearColor TeamPrimary = GetGoalPrimaryColor(TeamId);
	const FLinearColor TeamAccent = GetGoalAccentColor(TeamId);
	const FLinearColor GoldPrimary = KWColors::Hex(TEXT("FACC15"));
	const FLinearColor GoldAccent = KWColors::Hex(TEXT("FEF08A"));
	const FLinearColor BrokenSlate = FMath::Lerp(KWColors::Hex(TEXT("334155")), TeamPrimary, 0.18f);

	// Visibility toggles for Broken vs Active states
	if (PerimeterCylinder) PerimeterCylinder->SetVisibility(!bBroken, false);
	if (InnerRing) InnerRing->SetVisibility(!bBroken, false);
	if (CoreEmblem) CoreEmblem->SetVisibility(!bBroken, false);
	if (OrbitRing) OrbitRing->SetVisibility(!bBroken, false);
	for (UStaticMeshComponent* Shard : ShatterShards)
	{
		if (Shard)
		{
			Shard->SetVisibility(bBroken, false);
		}
	}
	if (GoalLight)
	{
		GoalLight->SetVisibility(!bBroken || FlashAlpha > 0.02f);
	}

	if (bBroken)
	{
		// Dim shattered perimeter ring + glowing flash fadeout if just broken
		const FLinearColor RingCol = (FlashAlpha > 0.01f) ? FMath::Lerp(BrokenSlate, GoldPrimary, FlashAlpha) : BrokenSlate;
		SetGoalHoloParams(OuterRingMid, bUsesHoloMat, RingCol,
			0.95f + FlashAlpha * 6.5f,
			0.22f + FlashAlpha * 0.55f,
			0.f, 100.f, 24.f, 0.f, 0.f, 0.f, 0.8f, 0.05f);

		if (ShatterMid)
		{
			ShatterMid->SetVectorParameterValue(TEXT("BaseColor"), BrokenSlate);
			ShatterMid->SetVectorParameterValue(TEXT("Color"), BrokenSlate);
			ShatterMid->SetVectorParameterValue(TEXT("EmissiveColor"), RingCol);
			ShatterMid->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.25f + FlashAlpha * 4.f);
			ShatterMid->SetScalarParameterValue(TEXT("Metallic"), 0.72f);
			ShatterMid->SetScalarParameterValue(TEXT("Roughness"), 0.45f);
		}
		if (GoalLight)
		{
			GoalLight->SetLightColor(GoldPrimary);
			GoalLight->SetIntensity(FlashAlpha * 16000.f);
		}

		// Stop ticking once broken & shatter flash finished (saves client CPU)
		if (FlashAlpha <= 0.f)
		{
			SetActorTickEnabled(false);
		}
		return;
	}

	// Active or Weakened (golden) palette
	FLinearColor PrimaryCol = bWeakened ? GoldPrimary : TeamPrimary;
	FLinearColor SecondaryCol = bWeakened ? GoldAccent : TeamAccent;
	if (FlashAlpha > 0.01f)
	{
		PrimaryCol = FMath::Lerp(PrimaryCol, FLinearColor::White, FlashAlpha * 0.65f);
		SecondaryCol = FMath::Lerp(SecondaryCol, GoldAccent, FlashAlpha * 0.75f);
	}

	const float EnergyMult = (bWeakened ? 1.45f : 1.0f) + FlashAlpha * 2.4f;
	const float Ratio = GetRemainingRatio();
	const float R = FMath::Max(100.f, GoalRadiusCm);
	const float BaseRingScale = bUsesHoloRing ? (R / 100.f) : (R / 50.f);
	const float RingZ = bUsesHoloRing ? 1.f : 0.018f;

	// Rotate concentric rings smoothly
	const float SpinBoost = (bWeakened ? 2.2f : 1.0f) + FlashAlpha * 3.5f;
	InnerRingYaw = FMath::Fmod(InnerRingYaw + DeltaSeconds * 24.f * SpinBoost, 360.f);
	OrbitRingYaw = FMath::Fmod(OrbitRingYaw - DeltaSeconds * 48.f * SpinBoost, 360.f);

	if (InnerRing)
	{
		const float InnerFrac = IsUnlimited() ? (0.72f + 0.03f * Breath) : FMath::Lerp(0.32f, 0.78f, Ratio);
		InnerRing->SetRelativeRotation(FRotator(0.f, InnerRingYaw, 0.f));
		InnerRing->SetRelativeScale3D(FVector(BaseRingScale * InnerFrac, BaseRingScale * InnerFrac, RingZ));
	}
	if (OrbitRing)
	{
		const float OrbitZ = (bWeakened ? 68.f : 50.f) + 9.f * FMath::Sin(VisualPhase * 2.5f) + FlashAlpha * 34.f;
		const float OrbitScale = BaseRingScale * (0.34f + 0.04f * Breath + FlashAlpha * 0.14f);
		OrbitRing->SetRelativeLocation(FVector(0.f, 0.f, OrbitZ));
		OrbitRing->SetRelativeRotation(FRotator(10.f * FMath::Sin(VisualPhase * 1.4f), OrbitRingYaw, 8.f * FMath::Cos(VisualPhase * 1.2f)));
		OrbitRing->SetRelativeScale3D(FVector(OrbitScale, OrbitScale, RingZ));
	}
	if (PerimeterCylinder)
	{
		const float WallScaleXY = bUsesHoloCyl ? (R * 0.98f / 100.f) : (R * 0.98f / 50.f);
		const float WallH = (bWeakened ? 1.75f : 1.15f) + FlashAlpha * 1.25f;
		if (bUsesHoloCyl)
		{
			PerimeterCylinder->SetRelativeScale3D(FVector(WallScaleXY, WallScaleXY, WallH));
		}
		else
		{
			PerimeterCylinder->SetRelativeLocation(FVector(0.f, 0.f, 6.f + WallH * 50.f));
			PerimeterCylinder->SetRelativeScale3D(FVector(WallScaleXY, WallScaleXY, WallH));
		}
	}

	// Update holographic shader parameters
	SetGoalHoloParams(OuterRingMid, bUsesHoloMat, PrimaryCol,
		4.8f * EnergyMult,
		0.72f + 0.12f * Breath,
		0.f, 200.f, 24.f, 0.f, 0.f, 0.f,
		bWeakened ? 4.5f : 2.1f, bWeakened ? 0.28f : 0.16f);

	SetGoalHoloParams(InnerRingMid, bUsesHoloMat, SecondaryCol,
		4.2f * EnergyMult,
		0.56f + 0.10f * Breath,
		0.f, 200.f, 22.f, 0.f, 0.f, 0.f,
		bWeakened ? 4.8f : 2.4f, 0.20f);

	SetGoalHoloParams(PerimeterCylMid, bUsesHoloMat, PrimaryCol,
		3.2f * EnergyMult,
		bWeakened ? (0.38f + 0.08f * Breath) : (0.24f + 0.06f * Breath),
		1.f, bWeakened ? 175.f : 120.f,
		26.f, bWeakened ? 2.4f : 1.2f, 1.05f, 0.85f,
		bWeakened ? 4.2f : 2.0f, 0.18f);

	SetGoalHoloParams(OrbitRingMid, bUsesHoloMat, SecondaryCol,
		5.2f * EnergyMult,
		0.68f + 0.12f * Breath,
		0.f, 200.f, 20.f, 0.f, 0.f, 0.25f,
		bWeakened ? 4.6f : 2.5f, 0.20f);

	if (CoreEmblemMid)
	{
		if (bUsesGlowMat)
		{
			CoreEmblemMid->SetVectorParameterValue(TEXT("Color"), PrimaryCol);
			CoreEmblemMid->SetScalarParameterValue(TEXT("Intensity"), 5.5f * EnergyMult);
			CoreEmblemMid->SetScalarParameterValue(TEXT("PulseSpeed"), bWeakened ? 4.4f : 2.0f);
			CoreEmblemMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.24f);
			CoreEmblemMid->SetScalarParameterValue(TEXT("FlowAmount"), 0.f);
		}
		else
		{
			CoreEmblemMid->SetVectorParameterValue(TEXT("Color"), PrimaryCol * (4.0f * EnergyMult));
		}
	}

	if (GoalLight)
	{
		GoalLight->SetLightColor(PrimaryCol);
		GoalLight->SetIntensity((bWeakened ? 10500.f : 7000.f) + 1400.f * Breath + FlashAlpha * 16000.f);
	}
}
