// Kachi Wars - sword trail: a ribbon swept by the real blade (hilt side to tip) while an attack montage swings it.
//
// Every tick during a montage the component samples the weapon (grip -> tip, from UKWClassEquipmentComponent), keeps
// the samples of the last Life seconds and rebuilds a procedural strip through them (Catmull-Rom smoothed). How bright
// a sample is comes from the tip's speed relative to the hero, so only real swings leave a trail and wind-ups do not.
// Shading: M_KW_SwordTrail (Tools/Scripts/vfx/build_swordtrail.py), coloured by the hero's theme colour.
// Cosmetic only: never created where nothing renders (dedicated servers).
#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "KWWeaponTrailComponent.generated.h"

class UKWClassEquipmentComponent;
class USkeletalMeshComponent;
class UMaterialInstanceDynamic;

UCLASS(ClassGroup = (KachiWars))
class KACHIWARS_API UKWWeaponTrailComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UKWWeaponTrailComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Starts following the main weapon of Equip, posed by Body. */
	void InitTrail(UKWClassEquipmentComponent* InEquip, USkeletalMeshComponent* InBody, const FLinearColor& Color);
	void SetTrailColor(const FLinearColor& Color);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Seconds a point of the trail lives. */
	float Life = 0.2f;
	/** Where the ribbon starts along grip -> tip (skips the hilt and hand). */
	float BaseFraction = 0.3f;
	/** Tip speed (cm/s, relative to the hero) where the trail starts / is at full strength. */
	float MinSpeed = 420.f;
	float FullSpeed = 1400.f;

private:
	struct FSample
	{
		FVector Base;
		FVector Tip;
		double Time = 0.0;
		float Intensity = 0.f;
		float TipDist = 0.f;	// metres the tip travelled, keeps the noise fixed to the swing
	};

	void RebuildMesh(double Now);
	void ClearTrail();

	TArray<FSample> Samples;	// oldest first
	TWeakObjectPtr<UKWClassEquipmentComponent> Equip;
	TWeakObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Mid;
	FVector PrevLocalTip = FVector::ZeroVector;
	bool bHasPrev = false;
	bool bHasMesh = false;
	float Strength = 0.f;
	float TipDistAcc = 0.f;
};
