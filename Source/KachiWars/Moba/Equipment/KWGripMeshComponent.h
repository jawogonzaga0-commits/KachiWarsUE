// Kachi Wars - hero body mesh that closes its hands around the equipped weapon.
// Runs on the final pose (after any animation, montage or single clip, before the bones are published), so no clip needs editing:
//  - fingers and thumb wrap the handle on the hands that hold something
//  - two-handed weapons: the off hand is solved onto the handle (two-bone IK), the weapon is pulled within reach of both arms
//  - two-handed stance: while no attack / ability montage plays, the blade trails behind the hip
#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "KWGripMeshComponent.generated.h"

struct FKWGripSetup
{
	bool bCloseRight = false;
	bool bCloseLeft = false;
	/** Off hand grips the weapon_r handle this many cm behind the main hand (mesh space); 0 = one-handed. */
	float TwoHandSpacing = 0.f;
	/** Carry the weapon low and trailing when not attacking. */
	bool bTrailingStance = false;
	/** Twin blades: fists up in a guard while standing. */
	bool bGuardStance = false;
	/** A book floats beside the chest with the open left hand under it. */
	bool bFloatingBook = false;
};

UCLASS()
class KACHIWARS_API UKWGripMeshComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	void SetGrip(const FKWGripSetup& InSetup);
	/** Centre of the closed fist minus the weapon socket, in reference-pose mesh space (the outfits' hands differ in length). */
	static FVector FistOffset(const USkeletalMesh* Mesh, bool bLeft);
	virtual void FinalizeBoneTransform() override;

	/** Where the floating book is this frame (component space, upright, smoothed); false when there is none. */
	bool GetBookTransform(FTransform& Out) const;
	/** 0..1 while casting (the book rises and glows). */
	float GetBookCast() const { return BookCast; }

private:
	struct FArm
	{
		int32 Upper = INDEX_NONE, Lower = INDEX_NONE, Hand = INDEX_NONE;
		TArray<int32> UpperSub, LowerSub, HandSub;	// bone + all descendants
		int32 Fingers[4][3];
		int32 Thumb[3];
		FTransform GripLocal;						// weapon socket in hand space
		float UpperLen = 0.f, LowerLen = 0.f;
	};

	/** Hair, skirt or ribbon of a ported body: a row of bones that swings behind the body (match/hero_springs.gd of the Godot version). */
	struct FSpring
	{
		TArray<int32> Bones;
		TArray<FVector> Tail;						// end of each bone, in its own space
		TArray<FVector> Now, Before;				// of those ends, world space
		float Stiffness = 0.f, Drag = 0.f, Gravity = 0.f, Radius = 0.f;
		bool bHair = false;
	};
	struct FHull { int32 From = INDEX_NONE, To = INDEX_NONE; float Radius = 0.f; };
	void BuildPorted();
	void MoveKits(TArray<FTransform>& Pose);
	void SwingSprings(TArray<FTransform>& Pose);
	const struct FKWPortedBody* Ported = nullptr;
	TWeakObjectPtr<const USkeletalMesh> PortedFor;
	TArray<FSpring> Springs;
	TArray<FHull> Hulls;
	TArray<int32> KitBones;
	FQuat HeadRefInv = FQuat::Identity;
	int32 HeadIdx = INDEX_NONE;
	FVector LastRoot = FVector::ZeroVector;
	double LastSwing = -1.0;
	float SwingLeft = 0.f;

	void BuildCache();
	void CloseHand(const FArm& Arm, float Side, TArray<FTransform>& Pose) const;
	void SolveArm(const FArm& Arm, const FTransform& HandTarget, const FVector& ElbowHint, TArray<FTransform>& Pose) const;
	void SolveTwoHanded(TArray<FTransform>& Pose);
	void SolveGuard(TArray<FTransform>& Pose);
	void SolveBook(TArray<FTransform>& Pose);
	/** Seconds since the last solved pose; also tells whether a montage owns the body. */
	float StepTime(bool& bOutMontage);

	FKWGripSetup Setup;
	FArm Arms[2];									// 0 = right, 1 = left
	TArray<FTransform> RefCS;
	int32 PelvisIdx = INDEX_NONE, ChestIdx = INDEX_NONE, WaistIdx = INDEX_NONE, NeckIdx = INDEX_NONE;
	TArray<int32> WaistSub, NeckSub;
	TWeakObjectPtr<const USkeletalMesh> CachedFor;
	bool bCacheValid = false;
	float StanceAlpha = 0.f;
	FVector BookPos = FVector::ZeroVector;
	float BookCast = 0.f;
	bool bBookValid = false;
	double LastSolveTime = -1.0;
};
