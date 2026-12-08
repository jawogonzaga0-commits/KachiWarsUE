// Kachi Wars — Next-Gen Sci-Fi Holographic Teleportation Pad (100% pure C++, WebGPU/Wasm-safe, replicated).
// Multi-tier octagonal armored dark-steel emitter plinth, glowing energy core disc, rotating telemetry dial,
// 4 angled sci-fi pylon prongs with hovering crystal tips, dual counter-rotating tilted orbital rings,
// vertical shimmering holographic light-pillar + ascending wave rings, and dynamic live viewer states
// (READY vibrant team energy -> ON COOLDOWN dimmed amber + fast recharge spin -> WARP BURST plasma flare).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWTypes.h"
#include "KWTeleportPad.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class KACHIWARS_API AKWTeleportPad : public AActor
{
	GENERATED_BODY()

public:
	AKWTeleportPad();

	/** Configure owning team, endpoint role (Base vs Mid/Forward), paired destination, and short UI destination label. */
	void InitPad(uint8 InTeamId, bool bInBasePad, const FVector& InLinkedLocation, const FString& InDestinationLabel);

	/** Trigger high-energy warp surge flash VFX on all clients (called on BOTH departure and arrival pads). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastTriggerWarp(bool bIsArrival);

	UFUNCTION(BlueprintCallable, Category = "KW|Teleport") uint8 GetTeam() const { return TeamId; }
	UFUNCTION(BlueprintCallable, Category = "KW|Teleport") bool IsBasePad() const { return bIsBasePad; }
	UFUNCTION(BlueprintCallable, Category = "KW|Teleport") FVector GetLinkedLocation() const { return LinkedLocation; }
	UFUNCTION(BlueprintCallable, Category = "KW|Teleport") FString GetDestinationLabel() const { return DestinationLabel; }
	float GetWarpFlashAlpha() const { return FMath::Clamp(WarpFlashRemaining / WarpFlashDuration, 0.f, 1.f); }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr float TriggerRadiusCm = 204.f;
	static constexpr float WarpFlashDuration = 0.85f;
	static constexpr float PadCooldownRef = 45.f;

protected:
	UFUNCTION() void OnRep_PadConfig();
	void EnsureDynamicMaterials();
	void UpdateVisualState(float DeltaSeconds);
	void SetHologramVisibility(bool bShowFullHologram);

	UPROPERTY(ReplicatedUsing = OnRep_PadConfig) uint8 TeamId = KWTeam::Red;
	UPROPERTY(ReplicatedUsing = OnRep_PadConfig) bool bIsBasePad = true;
	UPROPERTY(Replicated) FVector LinkedLocation = FVector::ZeroVector;
	UPROPERTY(Replicated) FString DestinationLabel;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;

	// Multi-tier octagonal armored emitter plinth
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlinthBase;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlinthOctoA;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlinthOctoB;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlinthBezel;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> CoreDisc;

	// Ground concentric holographic telemetry & trigger halos
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> TriggerHalo;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> CoreRingTrim;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> TelemetryRing;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ChargeRing;

	// 4 angled sci-fi pylon prongs + hovering crystal tips
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> PylonStruts;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> PylonCrystals;

	// Dual counter-rotating tilted holographic orbital rings
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> RingInnerPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RingInnerDisc;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RingInnerBand;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> RingOuterPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RingOuterDisc;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RingOuterBand;

	// Vertical shimmering energy light-pillar + staggered rising pulse bands
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BeamOuter;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BeamCore;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> PulseBands;

	// Local non-shadowing accent glow on the arena floor
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> PadLight;

	// Cached dynamic materials (zero per-frame allocations)
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MetalDarkMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MetalTrimMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CoreGlowMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CrystalGlowMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HoloBeamOuterMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HoloBeamCoreMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HoloRingInnerMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HoloRingOuterMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HoloGroundMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HoloChargeMid;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> HoloBandMids;

	// Animation & local-viewer reactivity state
	float Phase = 0.f;
	float RingInnerYaw = 0.f;
	float RingOuterYaw = 0.f;
	float TelemetryYaw = 0.f;
	float ChargeRingYaw = 0.f;
	float WarpFlashRemaining = 0.f;
	float ReadyChimeFlash = 0.f;
	float PrevViewerCooldown = 0.f;
	bool bMaterialsCreated = false;
	bool bHologramVisible = true;
	bool bUsesGlowMat = false;
	bool bUsesHoloMat = false;
	bool bOuterBeamUsesHoloCyl = false;
	bool bInnerBeamUsesTube = false;
	bool bGroundUsesHoloRing = false;
	bool bTelemetryUsesHoloMesh = false;
	bool bCrystalUsesShard = false;
	bool bBandUsesVfxMesh = false;
};
