// Kachi Wars - small thread-safe helpers used by ABP_Kachi's locomotion (characters area, "kachi classes").
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KWKachiAnimLibrary.generated.h"

class UAnimInstance;
class UBlendSpace;
class USkeleton;

UCLASS()
class KACHIWARS_API UKWKachiAnimLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Horizontal speed of the owning actor expressed in the skeletal mesh's own (unscaled) units, i.e. world speed / mesh scale.
	 * Heroes are scaled ~1.6x to their class height, so the locomotion blend space (authored at the clips' natural speeds)
	 * must be driven by this value for the feet to plant. Works for AI path following (zero input acceleration).
	 */
	UFUNCTION(BlueprintPure, Category = "KW|Anim", meta = (BlueprintThreadSafe, DefaultToSelf = "Anim"))
	static float GetMeshSpaceGroundSpeed(const UAnimInstance* Anim);

	/**
	 * Re-validates sample flags and rebuilds the triangulation / 1D segment table (BlendSpaceData + GridSamples)
	 * after Python edits SampleData or BlendParameters — UE's set_editor_property does not call ResampleData().
	 */
	UFUNCTION(BlueprintCallable, Category = "KW|Anim")
	static FString ResampleBlendSpace(UBlendSpace* BlendSpace);

	/**
	 * Editor tool: lets bodies with different proportions share this skeleton's clips. Bones keep the mesh's own joint offsets
	 * (Skeleton), the pelvis is scaled to the body (AnimationScaled), root motion stays as authored. Returns the previous modes.
	 */
	UFUNCTION(BlueprintCallable, Category = "KW|Anim")
	static FString SetupSharedProportions(USkeleton* Skeleton, bool bApply);
};
