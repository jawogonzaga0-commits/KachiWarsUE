#include "Moba/Equipment/KWKachiAnimLibrary.h"

#include "Animation/AnimInstance.h"
#include "Animation/BlendSpace.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

float UKWKachiAnimLibrary::GetMeshSpaceGroundSpeed(const UAnimInstance* Anim)
{
	if (!Anim)
	{
		return 0.f;
	}
	const USkeletalMeshComponent* Comp = Anim->GetSkelMeshComponent();
	const AActor* Owner = Comp ? Comp->GetOwner() : nullptr;
	if (!Owner)
	{
		return 0.f;
	}
	const float Scale = FMath::Max(0.05f, static_cast<float>(Comp->GetComponentScale().Z));
	return static_cast<float>(Owner->GetVelocity().Size2D()) / Scale;
}

FString UKWKachiAnimLibrary::ResampleBlendSpace(UBlendSpace* BlendSpace)
{
	if (!BlendSpace)
	{
		return TEXT("null");
	}
#if WITH_EDITOR
	BlendSpace->Modify();
	BlendSpace->ValidateSampleData();
	BlendSpace->ResampleData();
	BlendSpace->MarkPackageDirty();
	int32 ValidSamples = 0;
	for (const FBlendSample& S : BlendSpace->GetBlendSamples())
	{
		if (S.bIsValid && S.Animation)
		{
			++ValidSamples;
		}
	}
	return FString::Printf(TEXT("%s samples=%d valid=%d grid=%d animLen=%.3f"),
		*BlendSpace->GetName(),
		BlendSpace->GetBlendSamples().Num(),
		ValidSamples,
		BlendSpace->GetGridSamples().Num(),
		BlendSpace->AnimLength);
#else
	return TEXT("no-editor");
#endif
}
