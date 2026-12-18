#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KWFXSheetSubsystem.generated.h"

/**
 * Dev tool for VFX contact sheets (Tools/Scripts/vfx/ref). Only exists when the game runs with -KWAutoShot=<s>, never in Shipping.
 * Niagara actors tagged "KWFXAge=<t>" (auto-activate off) are activated t seconds before the auto screenshot,
 * so one picture shows many moments of the same effect.
 */
UCLASS()
class UKWFXSheetSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
};
