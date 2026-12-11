// Kachi Wars — client-only WebGPU-fast Dota 2 river water interaction system (2 draw calls total).
// Uses two pre-allocated InstancedStaticMesh pools (expanding concentric ripple rings + parabolic splash droplets)
// to react in real time when heroes, minions, or neutrals wade, dash, stand, or fight in the 3-Lane shallow river.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWRiverSplash.generated.h"

class UInstancedStaticMeshComponent;
class AKWUnitBase;

UCLASS(NotBlueprintable)
class KACHIWARS_API AKWRiverSplashManager : public AActor
{
	GENERATED_BODY()

public:
	AKWRiverSplashManager();

	/** Spawns (or returns) the client-local river splash manager on L_Arena_3Lane; returns nullptr on dedicated servers or other maps. */
	static AKWRiverSplashManager* EnsureForWorld(UWorld* World);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Emit a concentric expanding water ripple ring on the river surface. */
	void EmitRipple(const FVector2D& XY, float StartScale, float EndScale, float Duration, float PeakAlpha = 1.f);

	/** Emit a burst of parabolic aqua-white splash droplets at XY. */
	void EmitSplashBurst(const FVector2D& XY, int32 Count, float SpeedScale = 1.f, float SizeScale = 1.f, const FVector2D& BiasDir = FVector2D::ZeroVector);

private:
	struct FRippleInstance
	{
		bool bActive = false;
		FVector2D XY = FVector2D::ZeroVector;
		float Age = 0.f;
		float Duration = 0.7f;
		float StartScale = 0.35f;
		float EndScale = 1.85f;
		float PeakAlpha = 1.f;
		float YawDeg = 0.f;
	};

	struct FSplashDroplet
	{
		bool bActive = false;
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f;
		float Duration = 0.38f;
		float BaseScale = 1.f;
		float YawDeg = 0.f;
	};

	struct FTrackedUnitState
	{
		FVector LastFeet = FVector::ZeroVector;
		float LastHealth = -1.f;
		float DistanceAccum = 0.f;
		float IdleRippleTimer = 0.f;
		float DashRippleCooldown = 0.f;
		float CombatSplashCooldown = 0.f;
		bool bWasInRiver = false;
		uint32 SeenFrame = 0;
	};

	static constexpr int32 MaxRipples = 96;
	static constexpr int32 MaxDroplets = 160;
	static constexpr float DropletGravity = -720.f;

	void InitPools();
	void DetectRiverElevation();
	bool IsPointInWetRiver(const FVector& FeetLoc) const;
	static float GetRiverHalfWidthAtU(float AbsU);
	void SampleUnits(float Dt);
	void UpdateInstances(float Dt);

	UPROPERTY(VisibleAnywhere, Category = "KW|River")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "KW|River")
	TObjectPtr<UInstancedStaticMeshComponent> RingISM;

	UPROPERTY(VisibleAnywhere, Category = "KW|River")
	TObjectPtr<UInstancedStaticMeshComponent> SplashISM;

	TArray<FRippleInstance> Ripples;
	TArray<FSplashDroplet> Droplets;
	TMap<TWeakObjectPtr<AKWUnitBase>, FTrackedUnitState> TrackedUnits;

	int32 NextRippleCursor = 0;
	int32 NextDropletCursor = 0;
	uint32 SampleFrameCounter = 0;
	float RiverBedZ = -78.f;
	float WaterSurfaceZ = -66.f;
	bool bPoolsInitialized = false;
	bool bAssetsReady = false;
};
