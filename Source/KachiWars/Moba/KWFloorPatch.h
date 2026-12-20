// Kachi Wars — invisible collision that fills thin seams in the arena floor (heroes used to drop through them while walking).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWFloorPatch.generated.h"

class UBoxComponent;

/**
 * Spawned by AKWGameMode::SetupMatch before the navmesh is built. On BeginPlay (server and every client, so movement
 * prediction agrees) it traces the floor on a grid over ScanMin..ScanMax and covers every small floorless area that is
 * enclosed by floor at one height with hidden blocking boxes. Open edges such as the Tropical coast and ocean reach the
 * scan edge and stay open.
 */
UCLASS(NotBlueprintable)
class KACHIWARS_API AKWFloorPatch : public AActor
{
	GENERATED_BODY()

public:
	AKWFloorPatch();

	/** Box to scan (X/Y) and the height range to trace (Z). Set before FinishSpawning; replicated to clients on spawn. */
	UPROPERTY(Replicated) FVector ScanMin = FVector::ZeroVector;
	UPROPERTY(Replicated) FVector ScanMax = FVector::ZeroVector;

	int32 GetNumPatches() const { return Patches.Num(); }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	void BuildPatches();

	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Patches;

	static constexpr float Step = 40.f;     // grid spacing; seams narrower than this cannot swallow a hero capsule
	static constexpr int32 MaxSeamCells = 100; // largest enclosed hole that is filled (100 cells = 16 m2)
	static constexpr float MaxStepZ = 60.f; // the floor around a hole must agree within this
};
