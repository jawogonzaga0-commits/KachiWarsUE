#include "KWRiverSplash.h"
#include "KachiWars.h"
#include "KWGameMode.h"
#include "KWMinion.h"
#include "KWUnitBase.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"

namespace
{
	TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<AKWRiverSplashManager>> GRiverSplashManagers;

	void PruneRiverManagers()
	{
		for (auto It = GRiverSplashManagers.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid() || !It.Value().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}

	bool IsDedicatedOrHeadless(const UWorld* World)
	{
		return !World
			|| World->GetNetMode() == NM_DedicatedServer
			|| !FApp::CanEverRender()
			|| FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer"));
	}

	bool IsThreeLaneWorld(UWorld* World)
	{
		if (!World)
		{
			return false;
		}
		const FString MapName = World->GetMapName();
		if (MapName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase))
		{
			return true;
		}
		FKWArenaMarkers Markers;
		Markers.Gather(World);
		FVector Dummy = FVector::ZeroVector;
		return Markers.Get(TEXT("KW.Map.ThreeLane"), Dummy);
	}

	template <typename TAsset>
	TAsset* LoadOptionalAsset(const TCHAR* ObjectPath)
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
		return LoadObject<TAsset>(nullptr, ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	FTransform HiddenInstanceTransform()
	{
		return FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -5000.f), FVector::ZeroVector);
	}
}

AKWRiverSplashManager::AKWRiverSplashManager()
{
	PrimaryActorTick.bCanEverTick = true;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	PrimaryActorTick.TickInterval = 0.033f;
#else
	PrimaryActorTick.TickInterval = 0.f;
#endif
	bReplicates = false;
	SetActorEnableCollision(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto ConfigureISM = [](UInstancedStaticMeshComponent* Comp)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(false);
		Comp->bCastDynamicShadow = false;
		Comp->bCastStaticShadow = false;
		Comp->bAffectDistanceFieldLighting = false;
		Comp->bVisibleInRayTracing = false;
		Comp->bReceivesDecals = false;
		Comp->SetCullDistances(0, 22000);
		Comp->SetMobility(EComponentMobility::Movable);
	};

	RingISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RingISM"));
	RingISM->SetupAttachment(Root);
	RingISM->NumCustomDataFloats = 1;
	ConfigureISM(RingISM);

	SplashISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SplashISM"));
	SplashISM->SetupAttachment(Root);
	ConfigureISM(SplashISM);
}

AKWRiverSplashManager* AKWRiverSplashManager::EnsureForWorld(UWorld* World)
{
	if (IsDedicatedOrHeadless(World) || !IsThreeLaneWorld(World))
	{
		return nullptr;
	}
	PruneRiverManagers();
	if (TWeakObjectPtr<AKWRiverSplashManager>* Existing = GRiverSplashManagers.Find(World))
	{
		if (Existing->IsValid())
		{
			return Existing->Get();
		}
	}
	for (TActorIterator<AKWRiverSplashManager> It(World); It; ++It)
	{
		if (AKWRiverSplashManager* Found = *It)
		{
			GRiverSplashManagers.Add(World, Found);
			return Found;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKWRiverSplashManager* Mgr = World->SpawnActor<AKWRiverSplashManager>(
		AKWRiverSplashManager::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Mgr)
	{
		GRiverSplashManagers.Add(World, Mgr);
	}
	return Mgr;
}

void AKWRiverSplashManager::BeginPlay()
{
	Super::BeginPlay();
	if (IsDedicatedOrHeadless(GetWorld()))
	{
		SetActorTickEnabled(false);
		return;
	}
	GRiverSplashManagers.Add(GetWorld(), this);
	DetectRiverElevation();
	InitPools();
}

void AKWRiverSplashManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (TWeakObjectPtr<AKWRiverSplashManager>* Found = GRiverSplashManagers.Find(World))
		{
			if (Found->Get() == this)
			{
				GRiverSplashManagers.Remove(World);
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AKWRiverSplashManager::DetectRiverElevation()
{
	RiverBedZ = -78.f;
	WaterSurfaceZ = -66.f;
	if (UWorld* World = GetWorld())
	{
		FKWArenaMarkers Markers;
		Markers.Gather(World);
		FVector MidPt = FVector::ZeroVector;
		if (Markers.Get(TEXT("KW.Lane.Mid.1"), MidPt) && MidPt.Z < -20.f)
		{
			RiverBedZ = static_cast<float>(MidPt.Z);
			WaterSurfaceZ = RiverBedZ + 12.f;
		}
	}
}

void AKWRiverSplashManager::InitPools()
{
	if (bPoolsInitialized)
	{
		return;
	}
	bPoolsInitialized = true;

	UStaticMesh* RippleMesh = LoadOptionalAsset<UStaticMesh>(TEXT("/Game/KachiWars/Arena3Lane/Meshes/SM_KW3L_WaterRippleDisc.SM_KW3L_WaterRippleDisc"));
	UMaterialInterface* RippleMat = LoadOptionalAsset<UMaterialInterface>(TEXT("/Game/KachiWars/Arena3Lane/Materials/M_KW3L_WaterRipple.M_KW3L_WaterRipple"));
	UStaticMesh* DropMesh = LoadOptionalAsset<UStaticMesh>(TEXT("/Game/KachiWars/Arena3Lane/Meshes/SM_KW3L_WaterDrop.SM_KW3L_WaterDrop"));
	UMaterialInterface* DropMat = LoadOptionalAsset<UMaterialInterface>(TEXT("/Game/KachiWars/Arena3Lane/Materials/M_KW3L_WaterSplash.M_KW3L_WaterSplash"));

	if (!RippleMesh || !RippleMat || !DropMesh || !DropMat)
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KWRiverSplash: missing 3-Lane water VFX asset(s); disabling splash visuals."));
		SetActorTickEnabled(false);
		return;
	}

	RingISM->SetStaticMesh(RippleMesh);
	RingISM->SetMaterial(0, RippleMat);
	RingISM->NumCustomDataFloats = 1;

	SplashISM->SetStaticMesh(DropMesh);
	SplashISM->SetMaterial(0, DropMat);

	Ripples.SetNum(MaxRipples);
	Droplets.SetNum(MaxDroplets);

	const FTransform Hidden = HiddenInstanceTransform();
	TArray<FTransform> HiddenRings;
	HiddenRings.Init(Hidden, MaxRipples);
	RingISM->AddInstances(HiddenRings, false);
	for (int32 i = 0; i < MaxRipples; ++i)
	{
		RingISM->SetCustomDataValue(i, 0, 0.f, false);
	}

	TArray<FTransform> HiddenDrops;
	HiddenDrops.Init(Hidden, MaxDroplets);
	SplashISM->AddInstances(HiddenDrops, false);

	RingISM->MarkRenderStateDirty();
	SplashISM->MarkRenderStateDirty();
	bAssetsReady = true;

	UE_LOG(LogKachiWars, Display, TEXT("KWRiverSplash: active on 3-Lane shallow river (BedZ=%.1f, WaterZ=%.1f, pool=%d rings / %d drops)."),
		RiverBedZ, WaterSurfaceZ, MaxRipples, MaxDroplets);
}

float AKWRiverSplashManager::GetRiverHalfWidthAtU(float AbsU)
{
	if (AbsU <= 585.f)
	{
		return 1120.f; // Mid lane wide shallow river pocket
	}
	if ((AbsU >= 1835.f && AbsU <= 2465.f) || (AbsU >= 6285.f && AbsU <= 6915.f))
	{
		return 1100.f; // Jungle ramp pockets
	}
	if (AbsU >= 3150.f && AbsU <= 4750.f)
	{
		return 1160.f; // Boss pit basins (dry pit floor centers excluded below)
	}
	return 635.f;
}

bool AKWRiverSplashManager::IsPointInWetRiver(const FVector& FeetLoc) const
{
	// Only units actually down in the shallow river (excludes high lanes Z=0 and upper stair treads)
	if (FeetLoc.Z < RiverBedZ - 35.f || FeetLoc.Z > WaterSurfaceZ + 12.f)
	{
		return false;
	}

	constexpr float InvSqrt2 = 0.70710678118f;
	const float U = (static_cast<float>(FeetLoc.X) + static_cast<float>(FeetLoc.Y)) * InvSqrt2;
	const float AbsU = FMath::Abs(U);
	if (AbsU > 7400.f)
	{
		return false;
	}

	const float V = (static_cast<float>(FeetLoc.Y) - static_cast<float>(FeetLoc.X)) * InvSqrt2;
	if (FMath::Abs(V) > GetRiverHalfWidthAtU(AbsU))
	{
		return false;
	}

	// Exclude dry elevated Boss Pit stone interiors (Z=-63 > WaterZ=-66 inside radius 575 cm)
	const FVector2D XY(static_cast<float>(FeetLoc.X), static_cast<float>(FeetLoc.Y));
	if (FVector2D::DistSquared(XY, FVector2D(-2800.f, -2800.f)) < 575.f * 575.f)
	{
		return false;
	}
	if (FVector2D::DistSquared(XY, FVector2D(2800.f, 2800.f)) < 575.f * 575.f)
	{
		return false;
	}
	return true;
}

void AKWRiverSplashManager::EmitRipple(const FVector2D& XY, float StartScale, float EndScale, float Duration, float PeakAlpha)
{
	if (!bAssetsReady)
	{
		return;
	}
	// Prefer a free slot; fall back to ring buffer overwrite
	int32 Slot = INDEX_NONE;
	for (int32 i = 0; i < MaxRipples; ++i)
	{
		const int32 Idx = (NextRippleCursor + i) % MaxRipples;
		if (!Ripples[Idx].bActive)
		{
			Slot = Idx;
			break;
		}
	}
	if (Slot == INDEX_NONE)
	{
		Slot = NextRippleCursor;
	}
	NextRippleCursor = (Slot + 1) % MaxRipples;

	FRippleInstance& R = Ripples[Slot];
	R.bActive = true;
	R.XY = XY;
	R.Age = 0.f;
	R.Duration = FMath::Max(0.20f, Duration);
	R.StartScale = StartScale;
	R.EndScale = EndScale;
	R.PeakAlpha = FMath::Clamp(PeakAlpha, 0.1f, 1.5f);
	R.YawDeg = FMath::FRandRange(0.f, 360.f);
}

void AKWRiverSplashManager::EmitSplashBurst(const FVector2D& XY, int32 Count, float SpeedScale, float SizeScale, const FVector2D& BiasDir)
{
	if (!bAssetsReady || Count <= 0)
	{
		return;
	}
	const float BaseAngle = FMath::FRandRange(0.f, UE_TWO_PI);
	for (int32 n = 0; n < Count; ++n)
	{
		const int32 Slot = NextDropletCursor;
		NextDropletCursor = (NextDropletCursor + 1) % MaxDroplets;

		const float Ang = BaseAngle + (UE_TWO_PI * static_cast<float>(n) / static_cast<float>(Count)) + FMath::FRandRange(-0.42f, 0.42f);
		const float HorizSpeed = FMath::FRandRange(58.f, 145.f) * SpeedScale;
		FVector2D Dir(FMath::Cos(Ang), FMath::Sin(Ang));
		if (!BiasDir.IsNearlyZero())
		{
			Dir = (Dir + BiasDir * 0.65f).GetSafeNormal();
		}

		FSplashDroplet& D = Droplets[Slot];
		D.bActive = true;
		D.Pos = FVector(XY.X + Dir.X * FMath::FRandRange(10.f, 28.f), XY.Y + Dir.Y * FMath::FRandRange(10.f, 28.f), WaterSurfaceZ + 3.f);
		D.Vel = FVector(Dir.X * HorizSpeed, Dir.Y * HorizSpeed, FMath::FRandRange(115.f, 215.f) * SpeedScale);
		D.Age = 0.f;
		D.Duration = FMath::FRandRange(0.28f, 0.44f);
		D.BaseScale = FMath::FRandRange(0.55f, 0.95f) * SizeScale;
		D.YawDeg = FMath::FRandRange(0.f, 360.f);
	}
}

void AKWRiverSplashManager::SampleUnits(float Dt)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	++SampleFrameCounter;

	for (TActorIterator<AKWUnitBase> It(World); It; ++It)
	{
		AKWUnitBase* Unit = *It;
		if (!IsValid(Unit) || Unit->IsDead() || Unit->IsHidden())
		{
			continue;
		}
		const EKWUnitKind Kind = Unit->GetKind();
		if (Kind != EKWUnitKind::Hero && Kind != EKWUnitKind::Minion && Kind != EKWUnitKind::Neutral)
		{
			continue;
		}
		if (Kind == EKWUnitKind::Minion)
		{
			if (const AKWMinion* Minion = Cast<AKWMinion>(Unit))
			{
				if (Minion->IsPooled())
				{
					continue;
				}
			}
		}

		const FVector Feet = Unit->GetFeetLocation();
		const FVector2D XY(static_cast<float>(Feet.X), static_cast<float>(Feet.Y));
		const bool bInRiver = IsPointInWetRiver(Feet);
		const bool bHero = (Kind == EKWUnitKind::Hero);
		const float CurHealth = Unit->GetHealth();

		FTrackedUnitState& St = TrackedUnits.FindOrAdd(Unit);
		const bool bFirstSample = (St.SeenFrame == 0);
		St.SeenFrame = SampleFrameCounter;
		St.DashRippleCooldown = FMath::Max(0.f, St.DashRippleCooldown - Dt);
		St.CombatSplashCooldown = FMath::Max(0.f, St.CombatSplashCooldown - Dt);

		if (bFirstSample)
		{
			St.LastFeet = Feet;
			St.LastHealth = CurHealth;
			St.bWasInRiver = bInRiver;
			St.IdleRippleTimer = FMath::FRandRange(0.15f, bHero ? 0.65f : 0.95f);
			if (bInRiver)
			{
				EmitRipple(XY, bHero ? 0.40f : 0.30f, bHero ? 2.0f : 1.45f, 0.72f, bHero ? 0.95f : 0.78f);
			}
			continue;
		}

		const FVector2D DeltaXY(static_cast<float>(Feet.X - St.LastFeet.X), static_cast<float>(Feet.Y - St.LastFeet.Y));
		const float StepDist = DeltaXY.Size();
		const FVector2D MoveDir = (StepDist > 1.f) ? (DeltaXY / StepDist) : FVector2D::ZeroVector;

		if (bInRiver)
		{
			// 1. Entry splash when stepping down off stairs / jumping into water
			if (!St.bWasInRiver)
			{
				EmitRipple(XY, bHero ? 0.50f : 0.36f, bHero ? 2.65f : 1.85f, 0.80f, bHero ? 0.85f : 0.62f);
				EmitSplashBurst(XY, bHero ? 7 : 4, bHero ? 1.15f : 0.85f, bHero ? 1.05f : 0.78f, MoveDir);
				St.DistanceAccum = 0.f;
				St.IdleRippleTimer = bHero ? 0.75f : 1.10f;
			}
			// 2. Dash / forced-move / fast lunge wake in water
			else if ((Unit->IsInForcedMove() || StepDist > 240.f) && St.DashRippleCooldown <= 0.f)
			{
				EmitRipple(XY, bHero ? 0.58f : 0.42f, bHero ? 3.10f : 2.15f, 0.84f, 0.95f);
				EmitSplashBurst(XY, bHero ? 9 : 5, 1.35f, bHero ? 1.15f : 0.85f, MoveDir);
				St.DashRippleCooldown = 0.16f;
				St.DistanceAccum = 0.f;
			}
			else
			{
				// 3. Normal wading stride ripples & trailing foot splashes (jittered organically like Dota 2 wake)
				St.DistanceAccum += FMath::Min(StepDist, 180.f);
				const float StrideLen = bHero ? 115.f : 148.f;
				if (St.DistanceAccum >= StrideLen)
				{
					St.DistanceAccum = FMath::Fmod(St.DistanceAccum, StrideLen);
					const FVector2D Jitter(FMath::FRandRange(-16.f, 16.f), FMath::FRandRange(-16.f, 16.f));
					const FVector2D WakeXY = XY - MoveDir * (bHero ? 18.f : 12.f) + Jitter;
					EmitRipple(WakeXY, bHero ? 0.38f : 0.30f, bHero ? 2.15f : 1.58f, bHero ? 0.76f : 0.66f, bHero ? 0.72f : 0.50f);
					EmitSplashBurst(WakeXY, bHero ? 3 : 2, bHero ? 0.88f : 0.68f, bHero ? 0.90f : 0.68f, -MoveDir);
					St.IdleRippleTimer = bHero ? 0.95f : 1.35f;
				}
				else
				{
					// 4. Gentle concentric ripples while standing / trading auto-attacks in the river
					St.IdleRippleTimer -= Dt;
					if (St.IdleRippleTimer <= 0.f)
					{
						const FVector2D Jitter(FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(-12.f, 12.f));
						EmitRipple(XY + Jitter, bHero ? 0.36f : 0.28f, bHero ? 1.85f : 1.42f, 0.90f, bHero ? 0.62f : 0.44f);
						St.IdleRippleTimer = bHero ? FMath::FRandRange(0.85f, 1.20f) : FMath::FRandRange(1.25f, 1.80f);
					}
				}
			}

			// 5. Combat clash splash whenever HP drops while fighting in the river
			if (St.LastHealth > 0.f && CurHealth < St.LastHealth - 8.f && St.CombatSplashCooldown <= 0.f)
			{
				const float Dmg = St.LastHealth - CurHealth;
				const bool bHeavyHit = Dmg >= 110.f;
				EmitRipple(XY, bHeavyHit ? 0.55f : 0.40f, bHeavyHit ? 2.85f : 2.25f, 0.78f, bHeavyHit ? 0.96f : 0.76f);
				EmitSplashBurst(XY, bHeavyHit ? 8 : 5, bHeavyHit ? 1.32f : 1.0f, bHeavyHit ? 1.15f : 0.88f);
				St.CombatSplashCooldown = 0.24f;
			}
		}
		else if (St.bWasInRiver)
		{
			// Stepping out of river leaves one last trailing ripple at the bank edge
			const FVector2D EdgeXY(static_cast<float>(St.LastFeet.X), static_cast<float>(St.LastFeet.Y));
			EmitRipple(EdgeXY, 0.32f, 1.55f, 0.64f, 0.72f);
			St.DistanceAccum = 0.f;
		}

		St.LastFeet = Feet;
		St.LastHealth = CurHealth;
		St.bWasInRiver = bInRiver;
	}

	// Prune stale / destroyed / pooled units periodically
	if ((SampleFrameCounter & 31) == 0)
	{
		for (auto It = TrackedUnits.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid() || It.Value().SeenFrame != SampleFrameCounter)
			{
				It.RemoveCurrent();
			}
		}
	}
}

void AKWRiverSplashManager::UpdateInstances(float Dt)
{
	if (!bAssetsReady)
	{
		return;
	}

	const FTransform Hidden = HiddenInstanceTransform();
	bool bRingsDirty = false;
	bool bDropsDirty = false;

	for (int32 i = 0; i < MaxRipples; ++i)
	{
		FRippleInstance& R = Ripples[i];
		if (!R.bActive)
		{
			continue;
		}
		bRingsDirty = true;
		R.Age += Dt;
		if (R.Age >= R.Duration)
		{
			R.bActive = false;
			RingISM->UpdateInstanceTransform(i, Hidden, true, false, true);
			RingISM->SetCustomDataValue(i, 0, 0.f, false);
			continue;
		}

		const float T = FMath::Clamp(R.Age / R.Duration, 0.f, 1.f);
		// Fast initial expansion easing out like real shallow water wave propagation
		const float EaseOut = 1.f - FMath::Square(1.f - T);
		const float Scale = FMath::Lerp(R.StartScale, R.EndScale, EaseOut);
		// Quick smooth attack + gentle tail fade
		const float Attack = FMath::Clamp(T / 0.12f, 0.f, 1.f);
		const float Fade = Attack * FMath::Pow(1.f - T, 1.35f) * R.PeakAlpha;

		const FTransform Tf(
			FRotator(0.f, R.YawDeg, 0.f),
			FVector(R.XY.X, R.XY.Y, WaterSurfaceZ + 2.2f),
			FVector(Scale, Scale, 1.f));
		RingISM->UpdateInstanceTransform(i, Tf, true, false, true);
		RingISM->SetCustomDataValue(i, 0, Fade, false);
	}

	for (int32 i = 0; i < MaxDroplets; ++i)
	{
		FSplashDroplet& D = Droplets[i];
		if (!D.bActive)
		{
			continue;
		}
		bDropsDirty = true;
		D.Age += Dt;
		D.Vel.Z += DropletGravity * Dt;
		D.Pos += D.Vel * Dt;

		if (D.Age >= D.Duration || D.Pos.Z < WaterSurfaceZ - 6.f)
		{
			D.bActive = false;
			SplashISM->UpdateInstanceTransform(i, Hidden, true, false, true);
			continue;
		}

		const float T = FMath::Clamp(D.Age / D.Duration, 0.f, 1.f);
		const float Scale = D.BaseScale * (1.f - 0.55f * T);
		const float StretchZ = FMath::Clamp(0.85f + FMath::Abs(D.Vel.Z) / 260.f, 0.85f, 1.8f);
		const FTransform Tf(
			FRotator(0.f, D.YawDeg + D.Age * 240.f, 0.f),
			D.Pos,
			FVector(Scale, Scale, Scale * StretchZ));
		SplashISM->UpdateInstanceTransform(i, Tf, true, false, true);
	}

	if (bRingsDirty)
	{
		RingISM->UpdateBounds();
		RingISM->MarkRenderStateDirty();
	}
	if (bDropsDirty)
	{
		SplashISM->UpdateBounds();
		SplashISM->MarkRenderStateDirty();
	}
}

void AKWRiverSplashManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bAssetsReady)
	{
		return;
	}
	const float Dt = FMath::Clamp(DeltaSeconds, 0.001f, 0.06f);
	SampleUnits(Dt);
	UpdateInstances(Dt);
}
