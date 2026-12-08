// Kachi Wars — Pokémon UNITE collectible Aeos Energy Orb (100% pure C++, WebGPU/Wasm-safe, replicated).
// Dropped when Wild Monsters or Heroes are defeated; arcs cleanly onto the arena floor, hovers/bobs/spins
// with a golden-cyan glow scaled by EnergyValue (32..48 cm), auto-despawns after 45 s on authority,
// and spends zero Tick CPU on Dedicated Server.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWEnergyOrb.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWEnergyOrb : public AActor
{
	GENERATED_BODY()

public:
	AKWEnergyOrb();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Spawn an Energy Orb at Loc with a gentle ground-snapped bounce scatter and 45s authority lifetime. */
	static AKWEnergyOrb* SpawnEnergyOrb(UWorld* World, const FVector& Loc, int32 Amount);

	/** Blueprint-friendly wrapper for SpawnEnergyOrb. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite", meta = (WorldContext = "WorldContext"))
	static AKWEnergyOrb* SpawnEnergyOrbInWorld(const UObject* WorldContext, const FVector& Loc, int32 Amount);

	/** Initialize replicated EnergyValue, spawn origin, and landing TargetLoc (called by SpawnEnergyOrb). */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite")
	void InitOrb(int32 InEnergyValue, const FVector& InSpawnOrigin, const FVector& InTargetLoc);

	/** Authority only: marks orb consumed, returns EnergyValue, and destroys the orb cleanly. Returns 0 if already consumed or non-authority. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite")
	int32 ConsumeOrb();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetEnergyValue() const { return EnergyValue; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsConsumed() const { return bConsumed; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") FVector GetOrbTargetLocation() const { return TargetLoc; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") float GetVisualRadiusCm() const;

	static constexpr float OrbLifetimeSeconds = 45.f;
	static constexpr float BounceDurationSeconds = 0.42f;

	// ---- Replicated orb state ----
	UPROPERTY(ReplicatedUsing = OnRep_OrbConfig, EditAnywhere, BlueprintReadOnly, Category = "KW|Unite")
	int32 EnergyValue = 4;

	/** Ground-snapped landing location (used for smooth client bounce arc on spawn). */
	UPROPERTY(ReplicatedUsing = OnRep_OrbConfig, BlueprintReadOnly, Category = "KW|Unite")
	FVector TargetLoc = FVector::ZeroVector;

	/** Initial pop-out origin location before bouncing to TargetLoc. */
	UPROPERTY(ReplicatedUsing = OnRep_OrbConfig, BlueprintReadOnly, Category = "KW|Unite")
	FVector SpawnOrigin = FVector::ZeroVector;

	UPROPERTY(ReplicatedUsing = OnRep_Consumed, BlueprintReadOnly, Category = "KW|Unite")
	bool bConsumed = false;

protected:
	UFUNCTION() void OnRep_OrbConfig();
	UFUNCTION() void OnRep_Consumed();
	void EnsureDynamicMaterials();
	void ApplyOrbScaleAndMaterials();
	void UpdateVisualTransform(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> OrbPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> OrbCore;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> OrbHalo;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> OrbRing;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> GroundGlow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> OrbLight;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CoreMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HaloMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GroundMid;

	float BounceElapsed = 0.f;
	float VisualPhase = 0.f;
	bool bMaterialsCreated = false;
	bool bUsesHoloRing = false;
	bool bUsesGlowMat = false;
	bool bUsesHoloMat = false;
};
