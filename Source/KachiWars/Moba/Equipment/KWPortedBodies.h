// Kachi Wars - hero bodies, clips and moving weapon parts brought over from the Godot version (Tools/Scripts/godot_port).
// A ported body lives in Kachi/Heroes/SKM_Kachi_<id>: weapon, hair and skirt are part of the mesh, the clips were made for its proportions.
// The bodies of before stay in Kachi/Classes: -KWOldBodies brings them back.
#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;

/** What plays for a basic attack or a skill: clip (montage AM_Kachi_<Clip> of the hero's own folder), play rate, section A<n + 1>. */
struct FKWPortedPlay
{
	const TCHAR* Clip = nullptr;
	float Rate = 1.f;
	int32 Section = INDEX_NONE;
};

/** A part of the weapon with a bone of its own: turns, swings, bobs. Axes are in the bone's space, angles in degrees, lengths in cm. */
struct FKWPortedKit
{
	FName Bone;
	float Spin = 0.f;
	FVector SpinAxis = FVector::ZeroVector;
	float Swing = 0.f, SwingHz = 0.f;
	FVector SwingAxis = FVector::ZeroVector;
	float Bob = 0.f, BobHz = 0.f;
	FVector BobAxis = FVector::ZeroVector;
	/** 1 = the floating book, 2 = the ring under it (UKWGripMeshComponent::SolveBook). */
	int32 Floats = 0;
};

struct FKWPortedBody
{
	FName Id;
	float Scale = 1.f;
	FName TipBone;
	FVector Tip = FVector::ZeroVector;		// of the weapon, in the bone's space
	FVector Grip = FVector::ZeroVector;
	bool bBook = false;
	FKWPortedPlay Basic;
	TArray<FKWPortedPlay> Skills;			// Q W E D R F
	TArray<FKWPortedKit> Kits;
};

namespace KWPorted
{
	KACHIWARS_API extern const TCHAR* const Folder;
	/** The ported body of a class; null when its mesh is not in the project or -KWOldBodies is given. */
	KACHIWARS_API const FKWPortedBody* Find(FName ClassId);
	KACHIWARS_API const FKWPortedBody* FindByMesh(const USkeletalMesh* Mesh);
	/** Scale and lowest point of a body for a wanted height: a ported body keeps its own scale (a hat or a raised blade is not its height). */
	KACHIWARS_API void FitHeight(const USkeletalMesh* Mesh, float HeightCm, float& OutScale, float& OutMinZ);
}
