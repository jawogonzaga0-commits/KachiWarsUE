// Kachi Wars - test / showcase actor for the Kachi class forms and locomotion (characters area, "kachi classes").
// Used by /Game/KachiWars/Characters/Test/L_KachiClasses and L_KachiLocomotion. Not used by gameplay.
//  - loads SKM_Kachi + ABP_Kachi, scales to HeightCm like gameplay heroes (mesh yaw -90)
//  - equips a class form through UKWClassEquipmentComponent
//  - optional patrol back and forth, moved exactly like AI path following (RequestDirectMove: velocity, zero input acceleration)
//  - optional pose: plays PoseAnim (looping) or freezes it at PoseTime
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "KWClassShowcaseCharacter.generated.h"

class UKWClassEquipmentComponent;
class UAnimationAsset;

UCLASS()
class KACHIWARS_API AKWClassShowcaseCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AKWClassShowcaseCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") FName ClassId = TEXT("kachi");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") FLinearColor TeamColor = FLinearColor(0.62f, 0.008f, 0.01f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") float HeightCm = 266.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") bool bEquipGear = true;
	/** cm/s; 0 = stand still. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") float PatrolSpeed = 0.f;
	/** Patrol goes from the spawn point to spawn + PatrolOffset and back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") FVector PatrolOffset = FVector(1500.f, 0.f, 0.f);
	/** Optional animation instead of ABP_Kachi. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") TSoftObjectPtr<UAnimationAsset> PoseAnim;
	/** >= 0: freeze PoseAnim at this time (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Showcase") float PoseTime = -1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Showcase") TObjectPtr<UKWClassEquipmentComponent> Equipment;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	FVector Start = FVector::ZeroVector;
	bool bOutbound = true;
	float LogTimer = 0.f;
	// planted-foot slide metric (cm/s of the lower foot while it is on the ground): 0 = perfect foot plant
	FVector PrevFoot[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bPrevValid = false;
	double SlideSum = 0.0;
	double SlideTime = 0.0;
	double StrideTime = 0.0;
	float MinFootHeight = 1.0e9f;
	float FloorFootHeight = 1000.f; // lowest foot of the previous 2 s, the reference for "planted"
};


