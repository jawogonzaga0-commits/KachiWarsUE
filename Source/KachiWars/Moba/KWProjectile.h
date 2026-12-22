// Kachi Wars — pooled homing bolt for ranged basic attacks (ranged class forms, spec §3 "ranged classes fire a coloured bolt").
// Visual: small emissive sphere + optional NS_BasicProjectile (Contracts §5). Pool lives in UKWProjectilePool (world subsystem).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "KWTypes.h"
#include "KWProjectile.generated.h"

class AKWUnitBase;
class UStaticMeshComponent;
class UNiagaraComponent;
class UMaterialInstanceDynamic;

UCLASS()
class KACHIWARS_API AKWProjectile : public AActor
{
	GENERATED_BODY()

public:
	AKWProjectile();
	virtual void Tick(float DeltaSeconds) override;

	void Launch(AKWUnitBase* InSource, AKWUnitBase* InTarget, const FKWDamageSpec& InSpec, float InSpeed, const FLinearColor& Color);
	void Deactivate();
	bool IsInFlight() const { return bInFlight; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ball;
	UPROPERTY() TObjectPtr<UNiagaraComponent> Trail;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Mid;
	TWeakObjectPtr<AKWUnitBase> Source;
	TWeakObjectPtr<AKWUnitBase> Target;
	FKWDamageSpec Spec;
	FVector LastTargetLoc = FVector::ZeroVector;
	float Speed = 2600.f;
	float Life = 0.f;
	bool bInFlight = false;
};

UCLASS()
class KACHIWARS_API UKWProjectilePool : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	/** Makes PrewarmCount hidden projectiles while the map loads, so Fire never spawns one in a fight. */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	static constexpr int32 PrewarmCount = 96;
	static AKWProjectile* Fire(AKWUnitBase* Source, AKWUnitBase* Target, const FKWDamageSpec& Spec, const FLinearColor& Color, float Speed = 2600.f);
	void Release(AKWProjectile* P);

private:
	UPROPERTY() TArray<TObjectPtr<AKWProjectile>> Free;
};
