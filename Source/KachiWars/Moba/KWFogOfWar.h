// Kachi Wars — Fog of War & Vision Ward system (3-lane Dota 2 high-ground LOS, boss pit containment,
// dynamic 128x128 FogTexture with zero-hitch GPU uploads, 3D world fog overlay, and enemy actor culling).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWTypes.h"
#include "KWFogOfWar.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UTexture2D;

/** Replicated containment pit zone (sunken river boss pits that block vision from outside). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWContainmentPit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	float RadiusCm = 1100.f;
};

/** Replicated stealth grass / bush zone (conceals heroes inside from enemies outside until spotted or fighting in battle). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWStealthGrassZone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	float RadiusCm = 350.f;

	/** League-style brush: oval half-extents (cm) matching the visible grass patch. 0 = plain circle of RadiusCm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	float RadiusX = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	float RadiusY = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	float YawDeg = 0.f;

	bool IsEllipse() const { return RadiusX > 0.f && RadiusY > 0.f; }

	bool Contains(const FVector2D& P) const
	{
		const FVector2D D = P - Center;
		if (!IsEllipse())
		{
			return D.SizeSquared() <= RadiusCm * RadiusCm;
		}
		float S = 0.f, C = 1.f;
		FMath::SinCos(&S, &C, FMath::DegreesToRadians(YawDeg));
		const float LX = D.X * C + D.Y * S;
		const float LY = -D.X * S + D.Y * C;
		return FMath::Square(LX / RadiusX) + FMath::Square(LY / RadiusY) <= 1.f;
	}
};

/**
 * Deployable cyber surveillance ward (Observer Ward Cam / True-Sight Sentry).
 * Grants 360-degree vision (respecting high-ground LOS & pit containment from its placement elevation)
 * and automatically destroys itself after Lifetime seconds.
 */
UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWVisionWard : public AActor
{
	GENERATED_BODY()

public:
	AKWVisionWard();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Configure team, true-sight flag, vision radius (cm), and lifetime (s). Safe to call right after spawn. */
	UFUNCTION(BlueprintCallable, Category = "KW|Vision")
	void InitWard(uint8 InTeam, bool bInTrueSight = false, float InRadiusCm = 1400.f, float InLifetime = 180.f);

	/** Convenience direct spawner (snaps to terrain and initializes ward even if no FogOfWarManager exists). */
	static AKWVisionWard* SpawnWardDirect(UWorld* World, uint8 InTeam, const FVector& Location, bool bInTrueSight = false, float InRadiusCm = 1400.f, float InLifetime = 180.f);

	UFUNCTION(BlueprintCallable, Category = "KW|Vision") uint8 GetTeam() const { return TeamId; }
	UFUNCTION(BlueprintCallable, Category = "KW|Vision") float GetRemainingLifetime() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Vision") bool IsRevealedByTrueSight() const { return bRevealedByTrueSight; }
	void SetRevealedByTrueSight(bool bRevealed) { bRevealedByTrueSight = bRevealed; }

	UPROPERTY(ReplicatedUsing = OnRep_WardVisual, EditAnywhere, BlueprintReadWrite, Category = "KW|Vision")
	uint8 TeamId = 0;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Vision")
	float VisionRadiusCm = 1400.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|Vision")
	float Lifetime = 180.f;

	UPROPERTY(ReplicatedUsing = OnRep_WardVisual, EditAnywhere, BlueprintReadWrite, Category = "KW|Vision")
	bool bTrueSight = false;

protected:
	UFUNCTION() void OnRep_WardVisual();
	void ApplyWardVisuals();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<UStaticMeshComponent> BasePedestal;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<UStaticMeshComponent> BeaconStem;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<USceneComponent> CameraPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<UStaticMeshComponent> CameraHead;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<UStaticMeshComponent> LensOrb;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<UStaticMeshComponent> TeamRing;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Vision") TObjectPtr<UPointLightComponent> BeaconLight;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MetalMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LensMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingMid;

	bool bRingUsesHoloMesh = false;
	bool bRevealedByTrueSight = false;
	double ExpireAtTime = 0.0;
	float ScanPhase = 0.f;
};

/**
 * World Fog of War manager (singleton per UWorld via Get(WorldContext)).
 * - Bakes a 128x128 static Terrain Height Grid for high-ground LOS & stepped cliff raycast occlusion.
 * - Tracks Boss Containment Pit zones that block outside vision into sunken river boss pits.
 * - Computes Red & Blue team visibility every 0.10 s from heroes, minions, towers, cores, and vision wards.
 * - Uploads smoothly interpolated visibility into a dynamic UTexture2D* FogTexture (PF_B8G8R8A8) with zero hitches.
 * - Projects a 3D world fog overlay across all terrain elevations and hides/unhides enemy & neutral units for the local team.
 */
UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWFogOfWarManager : public AActor
{
	GENERATED_BODY()

public:
	AKWFogOfWarManager();

	/** Per-world singleton lookup (O(1) cached, safe across PIE and map travel). */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar", meta = (WorldContext = "WorldContext"))
	static AKWFogOfWarManager* Get(const UObject* WorldContext);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Configure world XY bounds and (re)bake the 128x128 height grid + 3D fog overlay transform. */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	void InitBounds(FVector2D InMin, FVector2D InMax);

	/** Register a sunken Boss Containment Pit (units outside cannot reveal cells inside). */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	void AddContainmentPit(const FVector& Center, float RadiusCm);

	/** Register a Stealth Grass / Bush hiding zone (conceals heroes until shared bush, True Sight, or battle reveal). */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	void AddStealthGrassZone(const FVector& Center, float RadiusCm = 350.f);

	/** Register an oval League-style brush zone (half-extents in cm, rotated by YawDeg). */
	void AddStealthGrassEllipse(const FVector& Center, float RadiusX, float RadiusY, float YawDeg);

	/** Server: register a brush zone that exactly matches every placed grass/bush actor (tag KW.Foliage). Returns count. */
	int32 RegisterGrassActorsFromLevel();

	/** Index of the Stealth Grass zone containing WorldLoc (or INDEX_NONE). */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	int32 FindGrassZoneAt(const FVector& WorldLoc) const;

	/** True if Unit is currently standing inside any Stealth Grass zone. */
	bool IsUnitInStealthGrass(const class AKWUnitBase* Unit) const;

	/** True if Unit is concealed inside Stealth Grass from ViewerTeam (false if shared bush, True Sight, or battle-revealed). */
	bool IsUnitHiddenInGrass(const class AKWUnitBase* Unit, uint8 ViewerTeam) const;

	/** Master visibility query for ViewerTeam: combines Fog of War, Stealth Grass hiding, shared bush, True Sight, and Battle Reveal. */
	bool IsUnitVisibleToTeam(const class AKWUnitBase* Unit, uint8 ViewerTeam) const;

	const TArray<FKWStealthGrassZone>& GetGrassZones() const { return ReplicatedGrassZones; }

	/** Spawn and register a cyber Vision Ward (snapped to ground) for Team at Location. */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	AKWVisionWard* SpawnWard(uint8 Team, const FVector& Location, bool bTrueSight = false);

	/** True if Team currently has active vision (cell == 255) at WorldLoc. */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	bool IsWorldPointVisible(uint8 Team, const FVector& WorldLoc) const;

	/** True if Team has True Sight coverage (sentry ward or defense tower) at WorldLoc. */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	bool HasTrueSightAt(uint8 Team, const FVector& WorldLoc) const;

	/** Raw cell state for Team at grid (GX, GY): 0 = Unexplored, 120 = Explored Shroud, 255 = Currently Visible. */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	uint8 GetCellVisibility(uint8 Team, int32 GX, int32 GY) const;

	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar") int32 GetGridSize() const { return GridSize; }
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar") FVector2D GetBoundsMin() const { return ArenaMin; }
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar") FVector2D GetBoundsMax() const { return ArenaMax; }
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar") UTexture2D* GetFogTexture() const { return FogTexture; }

	/** Manually register / unregister a ward (called automatically by AKWVisionWard). */
	void RegisterWard(AKWVisionWard* Ward);
	void UnregisterWard(AKWVisionWard* Ward);

	/** Immediately recompute team visibility grids (useful right after spawn/teleport). */
	UFUNCTION(BlueprintCallable, Category = "KW|FogOfWar")
	void ForceRefresh();

	// ---------------- configuration ----------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|FogOfWar")
	int32 GridSize = 128;

	UPROPERTY(ReplicatedUsing = OnRep_Bounds, EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	FVector2D ArenaMin = FVector2D(-7800.f, -7800.f);

	UPROPERTY(ReplicatedUsing = OnRep_Bounds, EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	FVector2D ArenaMax = FVector2D(7800.f, 7800.f);

	/** Elevation delta above viewer feet Z that blocks LOS (high-ground cliff threshold). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	float HighGroundThresholdCm = 90.f;

	/** Cadence of visibility recomputation in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar")
	float UpdateInterval = 0.10f;

	/** Vision radii in cm per unit type (replicated so clients match server Fog & targeting bounds on Skybridge & 3-Lane). */
	UPROPERTY(ReplicatedUsing = OnRep_VisionRadii, EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar") float HeroVisionRadiusCm = 1400.f;
	UPROPERTY(ReplicatedUsing = OnRep_VisionRadii, EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar") float MinionVisionRadiusCm = 850.f;
	UPROPERTY(ReplicatedUsing = OnRep_VisionRadii, EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar") float TowerVisionRadiusCm = 1500.f;
	UPROPERTY(ReplicatedUsing = OnRep_VisionRadii, EditAnywhere, BlueprintReadWrite, Category = "KW|FogOfWar") float CoreVisionRadiusCm = 1600.f;

	/** Recorded Boss Containment Pit bounding boxes (synced with ReplicatedPits). */
	TArray<FBox2D> PitZones;

	static constexpr uint8 VisUnexplored = 0;
	static constexpr uint8 VisExplored = 120;
	static constexpr uint8 VisVisible = 255;

protected:
	UFUNCTION() void OnRep_Bounds();
	UFUNCTION() void OnRep_Pits();
	UFUNCTION() void OnRep_GrassZones();
	UFUNCTION() void OnRep_VisionRadii();

	void EnsureBuffersAllocated();
	void BakeHeightGrid();
	void RebuildPitGrid();
	void SetupFogTextureAndOverlay();
	void UpdateOverlayTransform();
	void UpdateVisibility();
	void StampVisionSource(uint8 Team, const FVector& SourceLoc, float ViewerZ, float RadiusCm, float SelfFootprintCm = 0.f);
	void UpdateLocalActorVisibility(uint8 LocalTeam, bool bRevealAll);
	/** Client: make the brush your own hero stands in see-through (League-style), restore it when you leave. */
	void UpdateLocalGrassFade();
	void RestoreAllFogHiddenActors();
	void ResolveLocalViewer(uint8& OutTeam, bool& OutRevealAll) const;
	void SyncDisplayVisImmediate();
	void UploadFogTexture();

	bool WorldToCell(const FVector2D& WorldXY, int32& OutGX, int32& OutGY) const;
	FVector2D CellToWorldCenter(int32 GX, int32 GY) const;
	int8 FindPitIndexAt(const FVector2D& WorldXY) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|FogOfWar") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|FogOfWar") TObjectPtr<UDecalComponent> FogDecal;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|FogOfWar") TObjectPtr<UStaticMeshComponent> FogPlaneMesh;
	UPROPERTY() TObjectPtr<UTexture2D> FogTexture;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FogOverlayMid;

	UPROPERTY(ReplicatedUsing = OnRep_Pits)
	TArray<FKWContainmentPit> ReplicatedPits;

	UPROPERTY(ReplicatedUsing = OnRep_GrassZones)
	TArray<FKWStealthGrassZone> ReplicatedGrassZones;

	/** 128x128 baked static terrain elevation (cm). */
	TArray<float> HeightGrid;
	/** 128x128 precomputed pit zone index per cell (INDEX_NONE = outside all pits). */
	TArray<int8> CellPitIndex;
	/** Per-team visibility state (0 = unexplored, 120 = explored shroud, 255 = visible). */
	TArray<uint8> TeamVis[2];
	/** Smoothly interpolated 0..255 visibility values for local FogTexture upload. */
	TArray<float> DisplayVis;

	TArray<TWeakObjectPtr<AKWVisionWard>> ActiveWards;
	TSet<TWeakObjectPtr<AActor>> FogHiddenActors;

	/** Client-side grass meshes and the brush zone each belongs to (for the see-through fade). */
	TArray<TWeakObjectPtr<UStaticMeshComponent>> GrassFadeComps;
	TArray<int32> GrassFadeCompZone;
	int32 LocalFadedGrassZone = INDEX_NONE;
	int32 GrassFadeResolvedZoneCount = -1;

	FTimerHandle VisibilityTimer;
	bool bBoundsInitialized = false;
	bool bHeightGridBaked = false;
	bool bOverlayUsesPlane = false;
	bool bPaintedMap = false;	// the sculpted 3-lane map: fog leaves a quarter of the light
	bool bTextureDirty = true;
	float TextureUploadAccum = 0.f;
};
