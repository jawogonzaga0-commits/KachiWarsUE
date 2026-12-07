// Kachi Wars — static gameplay structures spawned at Contracts §4 markers.
//  AKWCore   : Ancient Core / Reactor Nexus, 25,000 HP, only Siege damage hurts it (Siege mode); destroyed => match end.
//  AKWPillar : centre wall-slam pillar, 2,500 HP, destructible (hit by AoE / attacks), respawns after 90 s,
//              its blocking cylinder is what knockbacks slam into (+15 % damage, 1.0 s stun).
// Visuals are simple engine shapes tinted by team; the arena/vfx areas can dress them (attach meshes at the markers).
#pragma once

#include "CoreMinimal.h"
#include "KWUnitBase.h"
#include "KWStructures.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

UCLASS(Abstract)
class KACHIWARS_API AKWStructureBase : public AKWUnitBase
{
	GENERATED_BODY()
public:
	AKWStructureBase();
	virtual void BeginPlay() override;
protected:
	void InitStructure(float MaxHP, float InArmor);
	UStaticMeshComponent* MakeShape(FName Name, const TCHAR* ShapePath, const FVector& RelLoc, const FVector& Scale, bool bCollide);
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ShapeMids;
};

UCLASS()
class KACHIWARS_API AKWCore : public AKWStructureBase
{
	GENERATED_BODY()
public:
	AKWCore();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool CanBeDamagedBy(EKWDamageType Type) const override { return Type == EKWDamageType::Siege; }
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void Tick(float DeltaSeconds) override;
	/** Hide placeholder engine cylinder/orb when the map already provides a custom 3D Energy Core mesh. */
	void HideFallbackMeshes();
protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	UFUNCTION() void OnRep_FallbackHidden();
	void ApplyFallbackHiddenState();
	UPROPERTY(ReplicatedUsing = OnRep_FallbackHidden) bool bFallbackHidden = false;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Orb;
	float Phase = 0.f;
};

UCLASS()
class KACHIWARS_API AKWPillar : public AKWStructureBase
{
	GENERATED_BODY()
public:
	AKWPillar();
	virtual void BeginPlay() override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void OnDamaged(const FKWDamageEvent& Event) override;
	UFUNCTION(BlueprintCallable, Category = "KW|Pillar") float GetRespawnRemaining() const;
	static constexpr float RespawnSeconds = 90.f;
protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	void Rebuild();
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Column;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BandLow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BandHigh;
	UPROPERTY() TObjectPtr<UMaterialInterface> PillarBodyMaterial;
	void UpdateBandColor();
	FTimerHandle RespawnTimer;
	double RespawnAt = 0.0;
};
