#include "Moba/Equipment/KWGripMeshComponent.h"
#include "Moba/Equipment/KWPortedBodies.h"

#include "Animation/AnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Moba/KWUnitBase.h"

namespace KWGrip
{
	// Reference pose: T-pose, asset faces +Y, right arm along -X, palms down, Z up.
	static const TCHAR* FingerNames[4] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
	static constexpr float CurlDeg[3] = { 68.f, 88.f, 58.f };
	// Right-hand thumb directions in reference space (mirrored in X for the left): under the handle, over the curled fingers.
	static const FVector ThumbDir[3] = { FVector(-0.45, 0.50, -0.74), FVector(-0.60, 0.05, -0.80), FVector(-0.55, -0.60, -0.58) };

	static void MoveSubtree(const TArray<int32>& Bones, const FTransform& From, const FTransform& To, TArray<FTransform>& Pose)
	{
		const FQuat Delta = (To.GetRotation() * From.GetRotation().Inverse()).GetNormalized();
		for (const int32 B : Bones)
		{
			Pose[B].SetLocation(To.GetLocation() + Delta.RotateVector(Pose[B].GetLocation() - From.GetLocation()));
			Pose[B].SetRotation((Delta * Pose[B].GetRotation()).GetNormalized());
		}
	}

	static void AimSubtree(const TArray<int32>& Bones, const FVector& Pivot, const FVector& OldDir, const FVector& NewDir, TArray<FTransform>& Pose)
	{
		const FQuat Delta = FQuat::FindBetweenVectors(OldDir, NewDir);
		MoveSubtree(Bones, FTransform(FQuat::Identity, Pivot), FTransform(Delta, Pivot), Pose);
	}

	static FQuat BasisFrom(const FVector& Fingers, const FVector& Handle)
	{
		return FRotationMatrix::MakeFromXY(Fingers, Handle).ToQuat();
	}
}

void UKWGripMeshComponent::SetGrip(const FKWGripSetup& InSetup)
{
	Setup = InSetup;
	bCacheValid = false;
	StanceAlpha = 0.f;
	LastSolveTime = -1.0;
	BookCast = 0.f;
	bBookValid = false;
}

float UKWGripMeshComponent::StepTime(bool& bOutMontage)
{
	const UAnimInstance* Anim = GetAnimInstance();
	// a single clip (showcase poses) counts as a montage: the clip owns the body
	bOutMontage = !Anim || GetAnimationMode() != EAnimationMode::AnimationBlueprint || Anim->IsAnyMontagePlaying();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const float Dt = LastSolveTime < 0.0 ? 1.f : FMath::Clamp(static_cast<float>(Now - LastSolveTime), 0.f, 1.f);
	LastSolveTime = Now;
	return Dt;
}

bool UKWGripMeshComponent::GetBookTransform(FTransform& Out) const
{
	if (!bBookValid)
	{
		return false;
	}
	// pages up, tilted towards her face (and the camera above); lines run left to right for the reader
	Out = FTransform(FRotationMatrix::MakeFromZY(FVector(-0.10, -0.42, 0.90).GetSafeNormal(), FVector(0, 1, 0)).ToQuat(), BookPos);
	return true;
}

void UKWGripMeshComponent::SolveGuard(TArray<FTransform>& Pose)
{
	bool bMontage = false;
	const float Dt = StepTime(bMontage);
	const float Speed = GetOwner() ? static_cast<float>(GetOwner()->GetVelocity().Size2D()) : 0.f;
	const bool bGuard = Setup.bGuardStance && !bMontage && Speed < 120.f;
	StanceAlpha = FMath::FInterpConstantTo(StanceAlpha, bGuard ? 1.f : 0.f, Dt, bGuard ? 5.f : 9.f);
	const float W = FMath::SmoothStep(0.f, 1.f, StanceAlpha);
	if (W <= 0.f)
	{
		return;
	}
	const FVector Waist = Pose[WaistIdx].GetLocation();
	const FQuat Lean = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(-18.f * W)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-9.f * W));
	KWGrip::MoveSubtree(WaistSub, FTransform(FQuat::Identity, Waist), FTransform(Lean, Waist), Pose);
	const FVector Neck = Pose[NeckIdx].GetLocation();
	KWGrip::MoveSubtree(NeckSub, FTransform(FQuat::Identity, Neck), FTransform(Lean.Inverse(), Neck), Pose);
	const FVector Chest = Pose[ChestIdx].GetLocation();
	for (int32 s = 0; s < 2; ++s)
	{
		const FArm& A = Arms[s];
		const float Side = s == 0 ? -1.f : 1.f;
		// left hand leads at chin height, right hand closer in; thumbs up, blades out of the little-finger side
		const FVector Grip = Chest + (s == 0 ? FVector(-14, 25, -15) : FVector(13, 34, -8));
		const FQuat Ref = KWGrip::BasisFrom(FVector(Side, 0, 0), FVector(0, 1, 0));
		const FVector Thumb = FVector(-Side * 0.30, -0.25, 0.92).GetSafeNormal();
		const FVector Knuckles = FVector::VectorPlaneProject(FVector(-Side * 0.35, 0.9, 0.2), Thumb).GetSafeNormal();
		FQuat Rot = KWGrip::BasisFrom(Knuckles, Thumb) * Ref.Inverse() * RefCS[A.Hand].GetRotation();
		const FVector Wrist = Grip - Rot.RotateVector(A.GripLocal.GetLocation());
		const FTransform Old = Pose[A.Hand];
		Rot = FQuat::Slerp(Old.GetRotation(), Rot, W).GetNormalized();
		const FVector Elbow = FMath::Lerp(Pose[A.Lower].GetLocation(), Pose[A.Upper].GetLocation() + FVector(Side * 9, 4, -24), W);
		SolveArm(A, FTransform(Rot, FMath::Lerp(Old.GetLocation(), Wrist, W)), Elbow, Pose);
	}
}

void UKWGripMeshComponent::SolveBook(TArray<FTransform>& Pose)
{
	bool bMontage = false;
	const float Dt = StepTime(bMontage);
	const FArm& L = Arms[1];
	BookCast = FMath::FInterpTo(BookCast, bMontage ? 1.f : 0.f, Dt, bMontage ? 14.f : 5.f);
	const float Time = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f;
	const FVector Pelvis = Pose[PelvisIdx].GetLocation();
	const float Speed = GetOwner() ? static_cast<float>(GetOwner()->GetVelocity().Size2D()) : 0.f;
	const float Run = FMath::Clamp(Speed / 400.f, 0.f, 1.f);
	// anchored to the body, not the swinging hand: left of the chest, closer in while running, rising on a cast
	const FVector Target = Pelvis + FVector(FMath::Lerp(20.f, 24.f, Run), FMath::Lerp(31.f, 25.f, Run), 24.f + 7.f * BookCast + 1.8f * FMath::Sin(UE_TWO_PI * 0.35f * Time));
	BookPos = bBookValid ? FMath::VInterpTo(BookPos, Target, Dt, 10.f) : Target;
	bBookValid = true;
	// open hand below the book, palm up
	const FVector Up = FVector(-0.10, -0.30, 0.95).GetSafeNormal();
	const FVector Fingers = FVector::VectorPlaneProject(FVector(0.15, 1, 0), Up).GetSafeNormal();
	const FQuat Rot = FRotationMatrix::MakeFromXZ(Fingers, -Up).ToQuat() * FRotationMatrix::MakeFromXZ(FVector(1, 0, 0), FVector(0, 0, 1)).ToQuat().Inverse() * RefCS[L.Hand].GetRotation();
	const FVector Palm = BookPos - FVector(0, 0, 12);
	SolveArm(L, FTransform(Rot, Palm - Fingers * 8.f), Pose[L.Upper].GetLocation() + FVector(14, -10, -20), Pose);
}

FVector UKWGripMeshComponent::FistOffset(const USkeletalMesh* Mesh, bool bLeft)
{
	const USkeletalMeshSocket* Socket = Mesh ? Mesh->FindSocket(bLeft ? FName(TEXT("weapon_l")) : FName(TEXT("weapon_r"))) : nullptr;
	if (!Socket)
	{
		return FVector::ZeroVector;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	auto BoneCS = [&Ref](int32 Idx)
	{
		FTransform T = FTransform::Identity;
		for (; Idx != INDEX_NONE; Idx = Ref.GetParentIndex(Idx))
		{
			T = T * Ref.GetRefBonePose()[Idx];
		}
		return T;
	};
	const int32 Knuckle = Ref.FindBoneIndex(bLeft ? TEXT("middle_01_l") : TEXT("middle_01_r"));
	const int32 Hand = Ref.FindBoneIndex(Socket->BoneName);
	if (Knuckle == INDEX_NONE || Hand == INDEX_NONE)
	{
		return FVector::ZeroVector;
	}
	const FTransform HandCS = BoneCS(Hand);
	const FVector K = BoneCS(Knuckle).GetLocation();
	const FVector Fist(K.X + (bLeft ? -1.2 : 1.2), HandCS.GetLocation().Y, K.Z - 2.4);
	return Fist - HandCS.TransformPosition(Socket->GetSocketLocalTransform().GetLocation());
}

void UKWGripMeshComponent::BuildCache()
{
	const USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	CachedFor = Mesh;
	bCacheValid = false;
	if (!Mesh)
	{
		return;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	const TArray<FTransform>& Local = Ref.GetRefBonePose();
	RefCS.SetNum(Local.Num());
	for (int32 i = 0; i < Local.Num(); ++i)
	{
		const int32 P = Ref.GetParentIndex(i);
		RefCS[i] = P == INDEX_NONE ? Local[i] : Local[i] * RefCS[P];
	}
	auto Subtree = [&Ref](int32 Root, TArray<int32>& Out)
	{
		Out.Reset();
		for (int32 i = Root; i < Ref.GetNum(); ++i)	// parents always come before children
		{
			if (i == Root || Out.Contains(Ref.GetParentIndex(i)))
			{
				Out.Add(i);
			}
		}
	};
	PelvisIdx = Ref.FindBoneIndex(TEXT("pelvis"));
	ChestIdx = Ref.FindBoneIndex(TEXT("spine_05"));
	WaistIdx = Ref.FindBoneIndex(TEXT("spine_02"));
	NeckIdx = Ref.FindBoneIndex(TEXT("neck_01"));
	if (WaistIdx != INDEX_NONE && NeckIdx != INDEX_NONE)
	{
		Subtree(WaistIdx, WaistSub);
		Subtree(NeckIdx, NeckSub);
	}
	bool bOk = WaistIdx != INDEX_NONE && NeckIdx != INDEX_NONE && PelvisIdx != INDEX_NONE && ChestIdx != INDEX_NONE;
	for (int32 s = 0; s < 2; ++s)
	{
		FArm& A = Arms[s];
		const FString Sfx = s == 0 ? TEXT("_r") : TEXT("_l");
		auto Find = [&Ref, &Sfx](const FString& Base) { return Ref.FindBoneIndex(FName(*(Base + Sfx))); };
		A.Upper = Find(TEXT("upperarm"));
		A.Lower = Find(TEXT("lowerarm"));
		A.Hand = Find(TEXT("hand"));
		if (A.Upper == INDEX_NONE || A.Lower == INDEX_NONE || A.Hand == INDEX_NONE)
		{
			bOk = false;
			continue;
		}
		Subtree(A.Upper, A.UpperSub);
		Subtree(A.Lower, A.LowerSub);
		Subtree(A.Hand, A.HandSub);
		A.UpperLen = FVector::Dist(RefCS[A.Upper].GetLocation(), RefCS[A.Lower].GetLocation());
		A.LowerLen = FVector::Dist(RefCS[A.Lower].GetLocation(), RefCS[A.Hand].GetLocation());
		for (int32 k = 0; k < 3; ++k)
		{
			for (int32 f = 0; f < 4; ++f)
			{
				A.Fingers[f][k] = Find(FString::Printf(TEXT("%s_0%d"), KWGrip::FingerNames[f], k + 1));
			}
			A.Thumb[k] = Find(FString::Printf(TEXT("thumb_0%d"), k + 1));
		}
		const USkeletalMeshSocket* Socket = Mesh->FindSocket(s == 0 ? FName(TEXT("weapon_r")) : FName(TEXT("weapon_l")));
		A.GripLocal = Socket ? Socket->GetSocketLocalTransform() : FTransform::Identity;
		const FVector FistCS = RefCS[A.Hand].TransformPosition(A.GripLocal.GetLocation()) + FistOffset(Mesh, s == 1);
		A.GripLocal.SetLocation(RefCS[A.Hand].InverseTransformPosition(FistCS));
	}
	bCacheValid = bOk;
}

void UKWGripMeshComponent::CloseHand(const FArm& Arm, float Side, TArray<FTransform>& Pose) const
{
	const FReferenceSkeleton& Ref = GetSkeletalMeshAsset()->GetRefSkeleton();
	// reference space -> current hand
	const FQuat ToHand = Pose[Arm.Hand].GetRotation() * RefCS[Arm.Hand].GetRotation().Inverse();
	auto Place = [&](int32 Bone, const FQuat& RefSpaceRot)
	{
		const int32 P = Ref.GetParentIndex(Bone);
		const FVector LocalPos = RefCS[Bone].GetRelativeTransform(RefCS[P]).GetLocation();
		Pose[Bone].SetLocation(Pose[P].TransformPosition(LocalPos));
		Pose[Bone].SetRotation((ToHand * RefSpaceRot * RefCS[Bone].GetRotation()).GetNormalized());
	};
	for (int32 f = 0; f < 4; ++f)
	{
		const int32 First = Arm.Fingers[f][0];
		if (First == INDEX_NONE)
		{
			continue;
		}
		const int32 Meta = Ref.GetParentIndex(First);
		if (Meta != Arm.Hand && Meta != INDEX_NONE)
		{
			Place(Meta, FQuat::Identity);
		}
		float Sum = 0.f;
		for (int32 k = 0; k < 3; ++k)
		{
			if (Arm.Fingers[f][k] == INDEX_NONE)
			{
				break;
			}
			Sum += KWGrip::CurlDeg[k];
			Place(Arm.Fingers[f][k], FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Side * Sum)));
		}
	}
	for (int32 k = 0; k < 3; ++k)
	{
		const int32 B = Arm.Thumb[k];
		if (B == INDEX_NONE)
		{
			break;
		}
		const int32 From = k < 2 ? B : Arm.Thumb[1];
		const int32 To = k < 2 ? Arm.Thumb[k + 1] : Arm.Thumb[2];
		if (To == INDEX_NONE)
		{
			break;
		}
		FVector Dir = KWGrip::ThumbDir[k];
		Dir.X *= -Side;
		Place(B, FQuat::FindBetweenVectors(RefCS[To].GetLocation() - RefCS[From].GetLocation(), Dir));
	}
}

void UKWGripMeshComponent::SolveArm(const FArm& Arm, const FTransform& HandTarget, const FVector& ElbowHint, TArray<FTransform>& Pose) const
{
	const FVector S = Pose[Arm.Upper].GetLocation();
	const float A = Arm.UpperLen, B = Arm.LowerLen;
	FVector ToT = HandTarget.GetLocation() - S;
	const float D = FMath::Clamp(static_cast<float>(ToT.Size()), FMath::Abs(A - B) + 0.5f, (A + B) * 0.995f);
	ToT = ToT.GetSafeNormal(UE_SMALL_NUMBER, FVector(0, 0, -1));
	const FVector Wrist = S + ToT * D;
	FVector Bend = FVector::VectorPlaneProject(ElbowHint - S, ToT).GetSafeNormal();
	if (Bend.IsNearlyZero())
	{
		Bend = FVector::VectorPlaneProject(FVector(0, -0.5, -1), ToT).GetSafeNormal(UE_SMALL_NUMBER, FVector(0, -1, 0));
	}
	const float Along = (A * A + D * D - B * B) / (2.f * D);
	const FVector Elbow = S + ToT * Along + Bend * FMath::Sqrt(FMath::Max(0.f, A * A - Along * Along));
	KWGrip::AimSubtree(Arm.UpperSub, S, Pose[Arm.Lower].GetLocation() - S, Elbow - S, Pose);
	const FVector E = Pose[Arm.Lower].GetLocation();
	KWGrip::AimSubtree(Arm.LowerSub, E, Pose[Arm.Hand].GetLocation() - E, Wrist - E, Pose);
	const FTransform Old = Pose[Arm.Hand];
	KWGrip::MoveSubtree(Arm.HandSub, Old, FTransform(HandTarget.GetRotation(), Old.GetLocation()), Pose);
}

void UKWGripMeshComponent::SolveTwoHanded(TArray<FTransform>& Pose)
{
	const FArm& R = Arms[0];
	const FArm& L = Arms[1];

	// stance: on while only the locomotion graph plays
	bool bMontage = false;
	const float Dt = StepTime(bMontage);
	const bool bStance = Setup.bTrailingStance && !bMontage;
	StanceAlpha = FMath::FInterpConstantTo(StanceAlpha, bStance ? 1.f : 0.f, Dt, bStance ? 4.f : 10.f);
	const float W = FMath::SmoothStep(0.f, 1.f, StanceAlpha);

	// hand space axes: fingers and handle direction (towards the blade)
	const FQuat RefR = RefCS[R.Hand].GetRotation(), RefL = RefCS[L.Hand].GetRotation();
	const FQuat GripRefR = KWGrip::BasisFrom(FVector(-1, 0, 0), FVector(0, 1, 0)), GripRefL = KWGrip::BasisFrom(FVector(1, 0, 0), FVector(0, 1, 0));

	if (W > 0.f)
	{
		// lean into the stance and turn the shoulders towards the trailing blade; the head keeps looking ahead
		const FQuat Lean = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(-14.f * W)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-16.f * W));
		const FVector Waist = Pose[WaistIdx].GetLocation();
		KWGrip::MoveSubtree(WaistSub, FTransform(FQuat::Identity, Waist), FTransform(Lean, Waist), Pose);
		const FVector Neck = Pose[NeckIdx].GetLocation();
		KWGrip::MoveSubtree(NeckSub, FTransform(FQuat::Identity, Neck), FTransform(Lean.Inverse(), Neck), Pose);
	}
	const FTransform HandR = Pose[R.Hand];
	FQuat RotR = HandR.GetRotation();
	FVector Grip = HandR.TransformPosition(R.GripLocal.GetLocation());
	const FVector Pelvis = Pose[PelvisIdx].GetLocation(), Chest = Pose[ChestIdx].GetLocation();
	if (W > 0.f)
	{
		// blade back, to the right and a little down; main hand at the front of the right hip
		const FVector Blade = FVector(-0.68, -0.70, -0.12).GetSafeNormal();
		const FVector Fingers = FVector::VectorPlaneProject(FVector(-0.35, 0.10, -0.90), Blade).GetSafeNormal();
		const FQuat StanceRot = KWGrip::BasisFrom(Fingers, Blade) * GripRefR.Inverse() * RefR;
		const FVector StanceGrip = Pelvis + FVector(-13, 25, 5);
		RotR = FQuat::Slerp(RotR, StanceRot, W).GetNormalized();
		Grip = FMath::Lerp(Grip, StanceGrip, W);
	}
	const FVector Blade = (RotR * RefR.Inverse()).RotateVector(FVector(0, 1, 0));
	const FVector ShR = Pose[R.Upper].GetLocation(), ShL = Pose[L.Upper].GetLocation();
	const float ReachR = (R.UpperLen + R.LowerLen) * 0.97f, ReachL = (L.UpperLen + L.LowerLen) * 0.97f;
	const FVector WristOffR = RotR.RotateVector(R.GripLocal.GetLocation());

	FQuat RotL = FQuat::Identity;
	FVector WristOffL = FVector::ZeroVector;
	for (int32 i = 0; i < 12; ++i)
	{
		// keep the handle out of the torso
		const FVector GripL0 = Grip - Blade * Setup.TwoHandSpacing;
		for (const FVector& P : { Grip, GripL0 })
		{
			const FVector C = FMath::ClosestPointOnSegment(P, Pelvis, Chest);
			FVector Out = P - C;
			const float Dist = Out.Size();
			if (Dist < 17.f)
			{
				Grip += (Dist > 1.f ? Out / Dist : FVector(0, 1, 0)) * (17.f - Dist);
			}
		}
		const FVector GripL = Grip - Blade * Setup.TwoHandSpacing;
		// the off hand may roll around the handle: let its fingers continue the arm
		const FVector FingersL = FVector::VectorPlaneProject(GripL - ShL, Blade).GetSafeNormal(UE_SMALL_NUMBER, FVector(0, 0, -1));
		RotL = KWGrip::BasisFrom(FingersL, Blade) * GripRefL.Inverse() * RefL;
		WristOffL = RotL.RotateVector(L.GripLocal.GetLocation());
		const FVector ToL = GripL - WristOffL - ShL;
		if (ToL.Size() > ReachL)
		{
			Grip -= ToL.GetSafeNormal() * (ToL.Size() - ReachL);
		}
		const FVector ToR = Grip - WristOffR - ShR;
		if (ToR.Size() > ReachR)
		{
			Grip -= ToR.GetSafeNormal() * (ToR.Size() - ReachR);
		}
	}
	const FVector ElbowR = FMath::Lerp(Pose[R.Lower].GetLocation(), ShR + FVector(-20, -14, -16), W);
	const FVector ElbowL = FMath::Lerp(Pose[L.Lower].GetLocation(), ShL + FVector(16, 4, -20), FMath::Max(W, 0.5f));
	SolveArm(R, FTransform(RotR, Grip - WristOffR), ElbowR, Pose);
	// follow where the weapon really ended up
	const FVector GripNow = Pose[R.Hand].TransformPosition(R.GripLocal.GetLocation());
	SolveArm(L, FTransform(RotL, GripNow - Blade * Setup.TwoHandSpacing - WristOffL), ElbowL, Pose);
}

void UKWGripMeshComponent::BuildPorted()
{
	const USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	PortedFor = Mesh;
	Ported = KWPorted::FindByMesh(Mesh);
	Springs.Reset();
	Hulls.Reset();
	KitBones.Reset();
	LastSwing = -1.0;
	if (!Ported)
	{
		return;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	for (const FKWPortedKit& Kit : Ported->Kits)
	{
		KitBones.Add(Ref.FindBoneIndex(Kit.Bone));
	}
	// start of the name: stiffness, drag, gravity (per second), radius in cm
	struct FKind { const TCHAR* Name; float Stiffness, Drag, Gravity, Radius; };
	static const FKind Kinds[] = {
		{ TEXT("ponytail"), 2.6f, .5f, .8f, 3.f }, { TEXT("skirt"), 3.4f, .5f, .6f, 3.f }, { TEXT("front_panel"), 2.2f, .5f, .8f, 2.f }, { TEXT("tail_left"), 1.8f, .5f, .8f, 1.f },
		{ TEXT("tail_right"), 1.8f, .5f, .8f, 1.f }, { TEXT("cloth"), 3.f, .5f, .7f, 2.f }, { TEXT("scarf_tail"), 2.4f, .5f, .8f, 2.f }, { TEXT("cape"), 2.8f, .5f, .8f, 2.f },
		{ TEXT("veil"), 1.8f, .5f, .9f, 1.f }, { TEXT("charm"), 2.f, .5f, 1.f, 1.f }, { TEXT("sleeve"), 1.8f, .5f, .9f, 1.f }, { TEXT("ribbon"), 1.8f, .5f, .9f, 1.f },
		{ TEXT("strap"), 2.f, .5f, 1.f, 1.f }, { TEXT("fringe"), 2.4f, .5f, .8f, 1.f }, { TEXT("pendant"), 2.f, .5f, 1.f, 1.f }, { TEXT("tassel"), 2.f, .5f, 1.f, 1.f }, { TEXT("panel"), 2.4f, .5f, .8f, 2.f } };
	TMap<FString, int32> Rows;
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		const FString Name = Ref.GetBoneName(i).ToString();
		const FKind* Kind = nullptr;
		for (const FKind& K : Kinds)
		{
			if (Name.StartsWith(K.Name))
			{
				Kind = &K;
				break;
			}
		}
		int32 Cut = INDEX_NONE;
		const FString Plain = Name.Contains(TEXT("__")) ? Name.Left(Name.Find(TEXT("__"))) : Name;
		if (!Kind || !Plain.FindLastChar(TEXT('_'), Cut))
		{
			continue;
		}
		int32& Row = Rows.FindOrAdd(Plain.Left(Cut), INDEX_NONE);
		if (Row == INDEX_NONE || Springs[Row].Bones.Last() != Ref.GetParentIndex(i))
		{
			Row = Springs.AddDefaulted();
			FSpring& S = Springs[Row];
			S.Stiffness = Kind->Stiffness; S.Drag = Kind->Drag; S.Gravity = Kind->Gravity; S.Radius = Kind->Radius;
			S.bHair = Name.StartsWith(TEXT("ponytail"));
		}
		Springs[Row].Bones.Add(i);
	}
	for (FSpring& S : Springs)
	{
		for (int32 k = 0; k < S.Bones.Num(); ++k)
		{
			// the last bone goes on for 8 cm in the direction it came from
			const FVector Came = Ref.GetRefBonePose()[S.Bones[k]].GetLocation();
			S.Tail.Add(k + 1 < S.Bones.Num() ? Ref.GetRefBonePose()[S.Bones[k + 1]].GetLocation()
				: Ref.GetRefBonePose()[S.Bones[k]].GetRotation().UnrotateVector(Came).GetSafeNormal(UE_SMALL_NUMBER, FVector::YAxisVector) * 8.f);
		}
		S.Now.SetNumZeroed(S.Bones.Num());
		S.Before.SetNumZeroed(S.Bones.Num());
	}
	static const struct { const TCHAR* From; const TCHAR* To; float Radius; } Legs[] = {
		{ TEXT("thigh_l"), TEXT("calf_l"), 8.5f }, { TEXT("thigh_r"), TEXT("calf_r"), 8.5f }, { TEXT("calf_l"), TEXT("foot_l"), 6.5f }, { TEXT("calf_r"), TEXT("foot_r"), 6.5f }, { TEXT("spine_02"), TEXT("neck_01"), 10.f } };
	for (const auto& L : Legs)
	{
		const FHull H{ Ref.FindBoneIndex(L.From), Ref.FindBoneIndex(L.To), L.Radius };
		if (H.From != INDEX_NONE && H.To != INDEX_NONE)
		{
			Hulls.Add(H);
		}
	}
	HeadIdx = Ref.FindBoneIndex(TEXT("head"));
	FQuat Head = FQuat::Identity;
	for (int32 i = HeadIdx; i != INDEX_NONE; i = Ref.GetParentIndex(i))
	{
		Head = Ref.GetRefBonePose()[i].GetRotation() * Head;
	}
	HeadRefInv = Head.Inverse();
}

void UKWGripMeshComponent::MoveKits(TArray<FTransform>& Pose)
{
	const FReferenceSkeleton& Ref = GetSkeletalMeshAsset()->GetRefSkeleton();
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	FTransform Book;
	const bool bBook = GetBookTransform(Book);
	for (int32 k = 0; k < KitBones.Num(); ++k)
	{
		const int32 Bone = KitBones[k];
		const FKWPortedKit& Kit = Ported->Kits[k];
		if (!Pose.IsValidIndex(Bone))
		{
			continue;
		}
		const float Spin = FMath::DegreesToRadians(static_cast<float>(FMath::Fmod(Kit.Spin * Now, 360.0)));
		if (Kit.Floats != 0)
		{
			if (bBook && RefCS.IsValidIndex(Bone))
			{
				const bool bRing = Kit.Floats == 2;
				const FVector N = bRing ? FVector(0, 1, 0) : FVector(-0.55, 0.45, 0.70).GetSafeNormal();
				const FVector Top = bRing ? FVector(1, 0, 0) : FVector::VectorPlaneProject(FVector(-1, 0, 0), N).GetSafeNormal();
				const FQuat Turn = bRing ? FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(static_cast<float>(FMath::Fmod(Kit.Spin * 0.4 * Now, 360.0)))) : FQuat::Identity;
				Pose[Bone].SetRotation((Book.GetRotation() * Turn * FRotationMatrix::MakeFromZY(N, Top).ToQuat().Inverse() * RefCS[Bone].GetRotation()).GetNormalized());
				Pose[Bone].SetLocation(Book.GetLocation() - Book.GetRotation().GetAxisZ() * (bRing ? 7.0 : 0.0));
			}
			continue;
		}
		FQuat Q = Kit.Spin != 0.f ? FQuat(Kit.SpinAxis.GetSafeNormal(), Spin) : FQuat::Identity;
		if (Kit.Swing != 0.f)
		{
			Q = FQuat(Kit.SwingAxis.GetSafeNormal(), FMath::DegreesToRadians(Kit.Swing * FMath::Sin(UE_TWO_PI * Kit.SwingHz * Now))) * Q;
		}
		const int32 Parent = Ref.GetParentIndex(Bone);
		const FTransform Local = FTransform(Q, Kit.BobAxis * (Kit.Bob * FMath::Sin(UE_TWO_PI * Kit.BobHz * Now))) * Ref.GetRefBonePose()[Bone];
		Pose[Bone] = Parent == INDEX_NONE ? Local : Local * Pose[Parent];
	}
}

void UKWGripMeshComponent::SwingSprings(TArray<FTransform>& Pose)
{
	constexpr float Step = 1.f / 60.f;
	const FReferenceSkeleton& Ref = GetSkeletalMeshAsset()->GetRefSkeleton();
	const FTransform World = GetComponentTransform();
	const float Size = FMath::Max(0.01f, static_cast<float>(World.GetMaximumAxisScale()));
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	// a flash, a respawn or a long time out of sight: the hair must not trail across the map
	const bool bStart = LastSwing < 0.0 || Now - LastSwing > 0.5 || FVector::DistSquared(World.GetLocation(), LastRoot) > FMath::Square(200.0);
	SwingLeft = bStart ? 0.f : FMath::Min(SwingLeft + static_cast<float>(Now - LastSwing), Step * 4.f);
	LastSwing = Now;
	LastRoot = World.GetLocation();
	const int32 Steps = FMath::FloorToInt32(SwingLeft / Step);
	SwingLeft -= Steps * Step;
	FVector Wall = FVector::ZeroVector, WallOut = FVector::ZeroVector;
	if (Pose.IsValidIndex(HeadIdx))
	{
		const FQuat Head = Pose[HeadIdx].GetRotation() * HeadRefInv;
		Wall = World.TransformPosition(Pose[HeadIdx].GetLocation() + Head.RotateVector(FVector(0, -3, 10)));
		WallOut = World.TransformVectorNoScale(Head.RotateVector(FVector(0, -1, 0)));
	}
	for (FSpring& S : Springs)
	{
		for (int32 k = 0; k < S.Bones.Num(); ++k)
		{
			const int32 Bone = S.Bones[k];
			const int32 Parent = Ref.GetParentIndex(Bone);
			FTransform Rest = Ref.GetRefBonePose()[Bone] * (Parent == INDEX_NONE ? FTransform::Identity : Pose[Parent]);
			const FVector From = World.TransformPosition(Rest.GetLocation());
			const FVector Aim = World.TransformVectorNoScale(Rest.GetRotation().RotateVector(S.Tail[k])).GetSafeNormal();
			const float Length = S.Tail[k].Size() * Size;
			if (bStart)
			{
				S.Now[k] = S.Before[k] = From + Aim * Length;
			}
			for (int32 i = 0; i < Steps; ++i)
			{
				FVector Next = S.Now[k] + (S.Now[k] - S.Before[k]) * (1.f - S.Drag) + (Aim * S.Stiffness - FVector::ZAxisVector * S.Gravity) * (Step * 100.f * Size);
				Next = From + (Next - From).GetSafeNormal(UE_SMALL_NUMBER, Aim) * Length;
				for (const FHull& H : Hulls)
				{
					const FVector On = FMath::ClosestPointOnSegment(Next, World.TransformPosition(Pose[H.From].GetLocation()), World.TransformPosition(Pose[H.To].GetLocation()));
					const double Least = (H.Radius + S.Radius) * Size;
					if (FVector::DistSquared(On, Next) < Least * Least)
					{
						Next = On + (Next - On).GetSafeNormal(UE_SMALL_NUMBER, Aim) * Least;
						Next = From + (Next - From).GetSafeNormal(UE_SMALL_NUMBER, Aim) * Length;
					}
				}
				if (S.bHair)
				{
					const double In = S.Radius * Size - FVector::DotProduct(Next - Wall, WallOut);
					if (In > 0.0)
					{
						Next = From + (Next + WallOut * In - From).GetSafeNormal(UE_SMALL_NUMBER, Aim) * Length;
					}
				}
				S.Before[k] = S.Now[k];
				S.Now[k] = Next;
			}
			const FVector To = World.InverseTransformVectorNoScale(S.Now[k] - From).GetSafeNormal(UE_SMALL_NUMBER, FVector::ZAxisVector);
			Rest.SetRotation((FQuat::FindBetweenNormals(Rest.GetRotation().RotateVector(S.Tail[k]).GetSafeNormal(), To) * Rest.GetRotation()).GetNormalized());
			Pose[Bone] = Rest;
		}
	}
}

void UKWGripMeshComponent::FinalizeBoneTransform()
{
	if (PortedFor.Get() != GetSkeletalMeshAsset())
	{
		BuildPorted();
	}
	const bool bActive = Setup.bCloseRight || Setup.bCloseLeft || Setup.TwoHandSpacing > 0.f || Setup.bFloatingBook;
	if (bActive && GetSkeletalMeshAsset())
	{
		if (!bCacheValid || CachedFor.Get() != GetSkeletalMeshAsset())
		{
			BuildCache();
		}
		TArray<FTransform>& Pose = GetEditableComponentSpaceTransforms();
		const AKWUnitBase* Unit = Cast<AKWUnitBase>(GetOwner());
		if (bCacheValid && Pose.Num() == RefCS.Num() && !(Unit && Unit->IsDead()))
		{
			if (Setup.TwoHandSpacing > 0.f)
			{
				SolveTwoHanded(Pose);
			}
			else if (Setup.bGuardStance)
			{
				SolveGuard(Pose);
			}
			else if (Setup.bFloatingBook)
			{
				SolveBook(Pose);
			}
			if (Setup.bCloseRight)
			{
				CloseHand(Arms[0], -1.f, Pose);
			}
			if (Setup.bCloseLeft)
			{
				CloseHand(Arms[1], 1.f, Pose);
			}
		}
	}
	if (Ported && GetSkeletalMeshAsset())
	{
		TArray<FTransform>& Pose = GetEditableComponentSpaceTransforms();
		if (Pose.Num() == GetSkeletalMeshAsset()->GetRefSkeleton().GetNum())
		{
			MoveKits(Pose);
			SwingSprings(Pose);
		}
	}
	Super::FinalizeBoneTransform();
}
