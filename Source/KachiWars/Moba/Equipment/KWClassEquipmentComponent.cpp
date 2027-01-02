// Kachi Wars - class armour / weapons on a Kachi body (see header).
#include "Moba/Equipment/KWClassEquipmentComponent.h"
#include "Moba/Equipment/KWPortedBodies.h"
#include "Moba/Equipment/KWGripMeshComponent.h"
#include "Moba/Equipment/KWWeaponTrailComponent.h"
#include "Moba/KWHeroData.h"
#include "Misc/App.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "ReferenceSkeleton.h"

DEFINE_LOG_CATEGORY(LogKWGear);

namespace KWGear
{
	static const TCHAR* DefaultTablePath = TEXT("/Game/KachiWars/Characters/Kachi/Gear/DT_KachiClassGear.DT_KachiClassGear");
	static constexpr float SimStep = 1.f / 60.f;
	static const TCHAR* SharedBodyPath = TEXT("/Game/KachiWars/Characters/Kachi/SKM_Kachi.SKM_Kachi");
	static const TCHAR* ClassBodyFolder = TEXT("/Game/KachiWars/Characters/Kachi/Classes/");
}

UKWClassEquipmentComponent::UKWClassEquipmentComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;   // enabled when something needs motion
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // after animation so cloth anchors use this frame's pose
	GearTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(KWGear::DefaultTablePath));
}

FString UKWClassEquipmentComponent::GetAnimClassPath(FName ClassId)
{
	if (KWPorted::Find(ClassId))
	{
		const FString Own = FString::Printf(TEXT("ABP_Kachi_%s"), *ClassId.ToString().ToLower());
		if (FPackageName::DoesPackageExist(KWPorted::Folder + Own))
		{
			return KWPorted::Folder + Own + TEXT(".") + Own + TEXT("_C");
		}
	}
	if (ClassId == TEXT("volt") || ClassId == TEXT("nova"))
	{
		return TEXT("/Game/KachiWars/Characters/Kachi/ABP_Kachi_Gun.ABP_Kachi_Gun_C");
	}
	if (!ClassId.IsNone())
	{
		const FString Name = FString::Printf(TEXT("ABP_Kachi_%s"), *ClassId.ToString().ToLower());
		const FString Package = FString(KWGear::ClassBodyFolder) + Name;
		if (FPackageName::DoesPackageExist(Package))
		{
			return Package + TEXT(".") + Name + TEXT("_C");
		}
	}
	// New rifle / cannon heroes without an own anim class. Maverick's revolvers follow the forearm, the rifle stance would cross them.
	if (UKWHeroData::GetClassDef(ClassId).WeaponStyle == EKWWeaponStyle::Gun && ClassId != TEXT("maverick"))
	{
		return TEXT("/Game/KachiWars/Characters/Kachi/ABP_Kachi_Gun.ABP_Kachi_Gun_C");
	}
	return TEXT("/Game/KachiWars/Characters/Kachi/ABP_Kachi.ABP_Kachi_C");
}

FString UKWClassEquipmentComponent::GetBodyMeshPath(FName ClassId)
{
	if (KWPorted::Find(ClassId))
	{
		const FString Own = FString::Printf(TEXT("SKM_Kachi_%s"), *ClassId.ToString().ToLower());
		return KWPorted::Folder + Own + TEXT(".") + Own;
	}
	static const bool bClassic = FParse::Param(FCommandLine::Get(), TEXT("KWClassicBodies"));
	if (!bClassic && !ClassId.IsNone())
	{
		const FString Name = FString::Printf(TEXT("SKM_Kachi_%s"), *ClassId.ToString().ToLower());
		const FString Package = FString(KWGear::ClassBodyFolder) + Name;
		if (FPackageName::DoesPackageExist(Package))
		{
			return Package + TEXT(".") + Name;
		}
	}
	return KWGear::SharedBodyPath;
}

bool UKWClassEquipmentComponent::IsClassBody(const USkeletalMesh* Mesh)
{
	return Mesh && (Mesh->GetPathName().StartsWith(KWGear::ClassBodyFolder) || KWPorted::FindByMesh(Mesh));
}

UKWClassEquipmentComponent* UKWClassEquipmentComponent::EquipClass(ACharacter* Character, FName ClassId, FLinearColor TeamColor)
{
	if (!Character)
	{
		return nullptr;
	}
	UKWClassEquipmentComponent* Comp = Character->FindComponentByClass<UKWClassEquipmentComponent>();
	if (!Comp)
	{
		Comp = NewObject<UKWClassEquipmentComponent>(Character, TEXT("KWClassEquipment"));
		Comp->RegisterComponent();
	}
	Comp->ApplyClass(ClassId, TeamColor, Character->GetMesh());
	return Comp;
}

USkeletalMeshComponent* UKWClassEquipmentComponent::ResolveBody(USkeletalMeshComponent* BodyMesh) const
{
	if (BodyMesh)
	{
		return BodyMesh;
	}
	if (const ACharacter* C = Cast<ACharacter>(GetOwner()))
	{
		return C->GetMesh();
	}
	return GetOwner() ? GetOwner()->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
}

const FKWClassGearRow* UKWClassEquipmentComponent::FindRow(FName ClassId)
{
	if (!LoadedTable)
	{
		LoadedTable = GearTable.LoadSynchronous();
		if (!LoadedTable)
		{
			UE_LOG(LogKWGear, Warning, TEXT("KWGear: gear table %s not found - no class armour"), *GearTable.ToString());
			return nullptr;
		}
	}
	const FKWClassGearRow* Row = LoadedTable->FindRow<FKWClassGearRow>(ClassId, TEXT("KWGear"), false);
	if (!Row)
	{
		Row = LoadedTable->FindRow<FKWClassGearRow>(TEXT("kachi"), TEXT("KWGear"), false);
		UE_LOG(LogKWGear, Warning, TEXT("KWGear: no gear row for class '%s'%s"), *ClassId.ToString(), Row ? TEXT(" - using 'kachi'") : TEXT(""));
	}
	return Row;
}

FTransform UKWClassEquipmentComponent::RefPoseSocketCS(const USkeletalMeshComponent* InBody, FName SocketOrBone, FName& OutAttachName)
{
	OutAttachName = NAME_None;
	const USkeletalMesh* Mesh = InBody ? InBody->GetSkeletalMeshAsset() : nullptr;
	if (IsClassBody(Mesh))
	{
		// Gear pivots are authored in SKM_Kachi's reference pose; the outfit bodies have their own joint positions (same names + sockets).
		if (const USkeletalMesh* Shared = LoadObject<USkeletalMesh>(nullptr, KWGear::SharedBodyPath))
		{
			Mesh = Shared;
		}
	}
	if (!Mesh)
	{
		return FTransform::Identity;
	}
	FTransform Local = FTransform::Identity;
	FName Bone = SocketOrBone;
	if (const USkeletalMeshSocket* S = Mesh->FindSocket(SocketOrBone))
	{
		Local = S->GetSocketLocalTransform();
		Bone = S->BoneName;
		OutAttachName = SocketOrBone;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	int32 Idx = Ref.FindBoneIndex(Bone);
	if (Idx == INDEX_NONE)
	{
		OutAttachName = NAME_None;
		return FTransform::Identity;   // attach to the component root
	}
	if (OutAttachName.IsNone())
	{
		OutAttachName = Bone;
	}
	const TArray<FTransform>& Pose = Ref.GetRefBonePose();
	FTransform CS = FTransform::Identity;
	while (Idx != INDEX_NONE)
	{
		CS = CS * Pose[Idx];
		Idx = Ref.GetParentIndex(Idx);
	}
	return Local * CS;
}

UStaticMeshComponent* UKWClassEquipmentComponent::SpawnStatic(UStaticMesh* Mesh, USceneComponent* Parent, FName Socket, const FTransform& Rel, bool bShadow, FName DebugName)
{
	AActor* Owner = GetOwner();
	if (!Mesh || !Parent || !Owner)
	{
		return nullptr;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), DebugName));
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCanEverAffectNavigation(false);
	C->SetCastShadow(bShadow);
	C->bReceivesDecals = false;
	C->SetupAttachment(Parent, Socket);
	C->SetRelativeTransform(Rel);
	C->RegisterComponent();
	C->SetCustomPrimitiveDataVector3(0, FVector(CurrentTeam.R, CurrentTeam.G, CurrentTeam.B));
	Spawned.Add(C);
	return C;
}

void UKWClassEquipmentComponent::ClearGear()
{
	for (USceneComponent* C : Spawned)
	{
		if (IsValid(C))
		{
			C->DestroyComponent();
		}
	}
	if (IsValid(ArmorComp))
	{
		ArmorComp->DestroyComponent();
	}
	ArmorComp = nullptr;
	if (UKWGripMeshComponent* GripBody = Cast<UKWGripMeshComponent>(Body))
	{
		GripBody->SetGrip(FKWGripSetup());
	}
	Spawned.Reset();
	WeaponComps.Reset();
	Spinners.Reset();
	BookPieces.Reset();
	Chains.Reset();
	EquippedClass = NAME_None;
	WeaponTipAttach = NAME_None;
	SetComponentTickEnabled(false);
}

void UKWClassEquipmentComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearGear();
	Super::EndPlay(EndPlayReason);
}

bool UKWClassEquipmentComponent::ApplyClass(FName ClassId, FLinearColor TeamColor, USkeletalMeshComponent* BodyMesh)
{
	ClearGear();
	Body = ResolveBody(BodyMesh);
	CurrentTeam = TeamColor;
	if (!Body || !Body->GetSkeletalMeshAsset())
	{
		UE_LOG(LogKWGear, Warning, TEXT("KWGear: %s has no body skeletal mesh"), *GetNameSafe(GetOwner()));
		return false;
	}
	const FKWClassGearRow* Row = FindRow(ClassId);
	if (!Row)
	{
		return false;
	}
	EquippedClass = ClassId;
	AActor* Owner = GetOwner();
	if (const FKWPortedBody* Ported = KWPorted::FindByMesh(Body->GetSkeletalMeshAsset()))
	{
		// weapon, hair and cloth are in the mesh; their bones move in UKWGripMeshComponent
		if (UKWGripMeshComponent* GripBody = Cast<UKWGripMeshComponent>(Body))
		{
			FKWGripSetup Grip;
			Grip.bFloatingBook = Ported->bBook;
			GripBody->SetGrip(Grip);
		}
		WeaponTipAttach = Ported->TipBone;
		WeaponTipSocketLocal = FTransform(Ported->Tip);
		const EKWWeaponStyle PortedStyle = UKWHeroData::GetClassDef(ClassId).WeaponStyle;
		const bool bBlade = PortedStyle == EKWWeaponStyle::Default || PortedStyle == EKWWeaponStyle::TwoHand || PortedStyle == EKWWeaponStyle::Twin;
		if (FApp::CanEverRender() && bBlade && ClassId != TEXT("titan") && !UKWHeroData::IsRangedClass(ClassId))
		{
			UKWWeaponTrailComponent* Trail = NewObject<UKWWeaponTrailComponent>(Owner, MakeUniqueObjectName(Owner, UKWWeaponTrailComponent::StaticClass(), TEXT("KWSwordTrail")));
			Trail->RegisterComponent();
			Trail->InitTrail(this, Body, UKWHeroData::GetClassDef(ClassId).Color);
			Spawned.Add(Trail);
		}
		UE_LOG(LogKWGear, Log, TEXT("KWGear: %s wears the ported body of '%s' (%d moving parts)"), *GetNameSafe(Owner), *ClassId.ToString(), Ported->Kits.Num());
		return true;
	}
	const bool bClassBody = IsClassBody(Body->GetSkeletalMeshAsset());

	// 1) merged armour, leader-posed to the body
	if (bClassBody)
	{
		// the outfit is part of the body mesh
	}
	else if (USkeletalMesh* ArmorAsset = Row->ArmorMesh.LoadSynchronous())
	{
		ArmorComp = NewObject<USkeletalMeshComponent>(Owner, MakeUniqueObjectName(Owner, USkeletalMeshComponent::StaticClass(), TEXT("KWArmor")));
		ArmorComp->SetSkeletalMesh(ArmorAsset);
		ArmorComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ArmorComp->SetGenerateOverlapEvents(false);
		ArmorComp->SetCanEverAffectNavigation(false);
		ArmorComp->bReceivesDecals = false;
		ArmorComp->bUseBoundsFromLeaderPoseComponent = true;
		ArmorComp->SetupAttachment(Body);
		ArmorComp->RegisterComponent();
		ArmorComp->SetLeaderPoseComponent(Body, true);
		ArmorComp->SetCustomPrimitiveDataVector3(0, FVector(TeamColor.R, TeamColor.G, TeamColor.B));
	}
	else if (!Row->ArmorMesh.IsNull())
	{
		UE_LOG(LogKWGear, Warning, TEXT("KWGear: armour mesh %s missing"), *Row->ArmorMesh.ToString());
	}

	// hand-held weapons sit in the middle of this body's own fist (the armoured fists of titan are worn, not held)
	const EKWWeaponStyle Style = UKWHeroData::GetClassDef(ClassId).WeaponStyle;
	const bool bWorn = ClassId == TEXT("titan") || Style == EKWWeaponStyle::Worn;
	const bool bGripBody = Body->IsA<UKWGripMeshComponent>() && !bWorn;
	const FVector FistR = bGripBody ? UKWGripMeshComponent::FistOffset(Body->GetSkeletalMeshAsset(), false) : FVector::ZeroVector;
	const FVector FistL = bGripBody ? UKWGripMeshComponent::FistOffset(Body->GetSkeletalMeshAsset(), true) : FVector::ZeroVector;
	auto FistFor = [&](FName Socket) { return Socket == TEXT("weapon_r") ? FistR : (Socket == TEXT("weapon_l") ? FistL : FVector::ZeroVector); };

	// 2) rigid pieces (weapons, off-hand items, ornaments)
	for (const FKWGearPiece& P : Row->Pieces)
	{
		// Outfit bodies keep weapons and floating companions (drone, ice shards); worn ornaments are modelled in.
		static const FName DroneSocket(TEXT("drone"));
		static const FName IceShards(TEXT("IceShardOrbit"));
		if (bClassBody && !P.bWeapon && P.Socket != DroneSocket && P.Name != IceShards)
		{
			continue;
		}
		UStaticMesh* Mesh = P.Mesh.LoadSynchronous();
		if (!Mesh)
		{
			UE_LOG(LogKWGear, Warning, TEXT("KWGear: %s piece %s mesh missing (%s)"), *ClassId.ToString(), *P.Name.ToString(), *P.Mesh.ToString());
			continue;
		}
		FName Attach;
		const FTransform InvRef = RefPoseSocketCS(Body, P.Socket, Attach).Inverse();
		UStaticMeshComponent* C = SpawnStatic(Mesh, Body, Attach, FTransform(P.Pivot + FistFor(P.Socket)) * InvRef, P.bCastShadow, P.Name);
		if (!C)
		{
			continue;
		}
		if (P.bWeapon)
		{
			WeaponComps.Add(C);
		}
		if (bGripBody && (P.Mesh.GetAssetName().Contains(TEXT("Grimoire")) || P.Mesh.GetAssetName().Contains(TEXT("RuneRing"))))
		{
			// floats beside the body, not on the hand: posed every tick from the grip mesh's book anchor
			const bool bRing = P.Mesh.GetAssetName().Contains(TEXT("RuneRing"));
			C->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform);
			// authored axes in reference space: normal (pages / ring face) and the top edge of the page
			const FVector N = bRing ? FVector(0, 1, 0) : FVector(-0.55, 0.45, 0.70).GetSafeNormal();
			const FVector Top = bRing ? FVector(1, 0, 0) : FVector::VectorPlaneProject(FVector(-1, 0, 0), N).GetSafeNormal();
			FBookPiece& B = BookPieces.AddDefaulted_GetRef();
			B.Comp = C;
			B.ToAnchor = FRotationMatrix::MakeFromZY(N, Top).ToQuat().Inverse();
			B.SpinDegPerSec = bRing ? P.SpinDegPerSec * 0.4f : 0.f;
			B.Drop = bRing ? 7.f : 0.f;
			B.Glow = bRing ? nullptr : C->CreateDynamicMaterialInstance(0);
			continue;
		}
		if (!FMath::IsNearlyZero(P.SpinDegPerSec) || !FMath::IsNearlyZero(P.BobAmplitude) || !FMath::IsNearlyZero(P.SwingDeg))
		{
			FSpinner& S = Spinners.AddDefaulted_GetRef();
			S.Comp = C;
			S.InvSocketRef = InvRef;
			S.Def = P;
			S.Def.Pivot += FistFor(P.Socket);
		}
	}

	// 3) cloth chains
	for (const FKWGearChain& Def : Row->Chains)
	{
		if (bClassBody)
		{
			break;   // capes and sashes are modelled in
		}
		const int32 N = Def.Segments.Num();
		if (N < 1 || Def.Points.Num() != N + 1)
		{
			UE_LOG(LogKWGear, Warning, TEXT("KWGear: chain %s malformed (%d segments, %d points)"), *Def.Name.ToString(), N, Def.Points.Num());
			continue;
		}
		FName Attach;
		const FTransform InvRef = RefPoseSocketCS(Body, Def.Socket, Attach).Inverse();
		USceneComponent* Anchor = NewObject<USceneComponent>(Owner, MakeUniqueObjectName(Owner, USceneComponent::StaticClass(), Def.Name));
		Anchor->SetupAttachment(Body, Attach);
		Anchor->SetRelativeTransform(FTransform(Def.Points[0]) * InvRef);
		Anchor->RegisterComponent();
		Spawned.Add(Anchor);

		FChainSim& Sim = Chains.AddDefaulted_GetRef();
		Sim.Def = Def;
		Sim.Anchor = Anchor;
		Sim.Phase = FMath::FRandRange(0.f, 6.28f);
		for (const FVector& Pt : Def.Points)
		{
			Sim.RestLocal.Add(Pt - Def.Points[0]);
		}
		Sim.RestLen.Add(0.f);
		for (int32 k = 1; k <= N; ++k)
		{
			Sim.RestLen.Add(FVector::Dist(Sim.RestLocal[k], Sim.RestLocal[k - 1]));
		}
		for (int32 k = 0; k < N; ++k)
		{
			UStaticMesh* SegMesh = Def.Segments[k].LoadSynchronous();
			UStaticMeshComponent* Seg = SpawnStatic(SegMesh, Anchor, NAME_None, FTransform(Sim.RestLocal[k]), true, FName(*FString::Printf(TEXT("%s_%d"), *Def.Name.ToString(), k)));
			Sim.Segs.Add(Seg);
		}
	}

	// hands close around whatever they hold
	if (UKWGripMeshComponent* GripBody = Cast<UKWGripMeshComponent>(Body))
	{
		FKWGripSetup Grip;
		for (const FKWGearPiece& P : Row->Pieces)
		{
			const FString Socket = P.Socket.ToString();
			const FString MeshName = P.Mesh.GetAssetName();
			const bool bFloating = MeshName.Contains(TEXT("Grimoire")) || MeshName.Contains(TEXT("RuneRing"));	// hovers over the open palm
			Grip.bFloatingBook |= MeshName.Contains(TEXT("Grimoire"));
			if (P.bWeapon && !bFloating && !bWorn)		// worn weapons: the hands are inside already
			{
				Grip.bCloseRight |= Socket.EndsWith(TEXT("_r"));
				Grip.bCloseLeft |= Socket.EndsWith(TEXT("_l"));
			}
		}
		if (Style == EKWWeaponStyle::TwoHand)		// scythe, odachi, spear
		{
			Grip.TwoHandSpacing = UKWHeroData::GetClassDef(ClassId).TwoHandSpacing;
			Grip.bCloseLeft = true;
		}
		if (ClassId == TEXT("ignis"))		// greatsword
		{
			Grip.TwoHandSpacing = 12.f;
			Grip.bTrailingStance = true;
			Grip.bCloseLeft = true;
		}
		GripBody->SetGrip(Grip);
	}

	// weapon tip
	if (!Row->WeaponTip.IsNearlyZero())
	{
		const FTransform InvRef = RefPoseSocketCS(Body, Row->WeaponSocket, WeaponTipAttach).Inverse();
		WeaponTipSocketLocal = FTransform(Row->WeaponTip + FistFor(Row->WeaponSocket)) * InvRef;
	}

	// sword trail: melee blade heroes (one-hand, two-hand, twin) leave a ribbon where the blade swings
	const bool bBladeStyle = Style == EKWWeaponStyle::Default || Style == EKWWeaponStyle::TwoHand || Style == EKWWeaponStyle::Twin;
	if (FApp::CanEverRender() && bBladeStyle && !bWorn && WeaponComps.Num() > 0 && !WeaponTipAttach.IsNone() && !UKWHeroData::IsRangedClass(ClassId))
	{
		UKWWeaponTrailComponent* Trail = NewObject<UKWWeaponTrailComponent>(Owner, MakeUniqueObjectName(Owner, UKWWeaponTrailComponent::StaticClass(), TEXT("KWSwordTrail")));
		Trail->RegisterComponent();
		Trail->InitTrail(this, Body, UKWHeroData::GetClassDef(ClassId).Color);
		Spawned.Add(Trail);
	}

	if (!bClassBody)
	{
		ApplyBodyParams(*Row, TeamColor);
	}
	SimAccumulator = 0.f;
	SetComponentTickEnabled(Spinners.Num() > 0 || Chains.Num() > 0 || BookPieces.Num() > 0);
	UE_LOG(LogKWGear, Log, TEXT("KWGear: %s equipped '%s' (armour %s, %d pieces, %d spinners, %d chains)"), *GetNameSafe(Owner), *ClassId.ToString(),
		ArmorComp ? TEXT("yes") : TEXT("no"), Row->Pieces.Num(), Spinners.Num(), Chains.Num());
	return true;
}

void UKWClassEquipmentComponent::ApplyBodyParams(const FKWClassGearRow& Row, const FLinearColor& Team)
{
	if (!Body)
	{
		return;
	}
	const TArray<FName> SlotNames = Body->GetMaterialSlotNames();
	for (const FKWGearMaterialParam& P : Row.BodyParams)
	{
		for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
		{
			if (!P.Slot.IsNone() && !(SlotNames.IsValidIndex(i) && SlotNames[i] == P.Slot))
			{
				continue;
			}
			if (UMaterialInstanceDynamic* Mid = Body->CreateDynamicMaterialInstance(i))
			{
				if (P.bIsScalar)
				{
					Mid->SetScalarParameterValue(P.Param, P.Scalar);
				}
				else
				{
					Mid->SetVectorParameterValue(P.Param, P.Vector);
				}
			}
		}
	}
}

void UKWClassEquipmentComponent::SetTeamColor(FLinearColor TeamColor)
{
	CurrentTeam = TeamColor;
	const FVector V(TeamColor.R, TeamColor.G, TeamColor.B);
	if (ArmorComp)
	{
		ArmorComp->SetCustomPrimitiveDataVector3(0, V);
	}
	for (USceneComponent* C : Spawned)
	{
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(C))
		{
			Prim->SetCustomPrimitiveDataVector3(0, V);
		}
	}
}

void UKWClassEquipmentComponent::SetWeaponsVisible(bool bVisible)
{
	for (UStaticMeshComponent* C : WeaponComps)
	{
		if (IsValid(C))
		{
			C->SetVisibility(bVisible, true);
		}
	}
}

FVector UKWClassEquipmentComponent::GetWeaponTipLocation() const
{
	if (Body && !WeaponTipAttach.IsNone())
	{
		return (WeaponTipSocketLocal * Body->GetSocketTransform(WeaponTipAttach)).GetLocation();
	}
	return Body ? Body->GetComponentLocation() : (GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector);
}

FVector UKWClassEquipmentComponent::GetWeaponGripLocation() const
{
	if (Body && !WeaponTipAttach.IsNone())
	{
		return Body->GetSocketLocation(WeaponTipAttach);
	}
	return GetWeaponTipLocation();
}

void UKWClassEquipmentComponent::PoseChainRest(FChainSim& C)
{
	for (int32 k = 0; k < C.Segs.Num(); ++k)
	{
		if (UStaticMeshComponent* Seg = C.Segs[k].Get())
		{
			Seg->SetRelativeLocationAndRotation(C.RestLocal[k], FQuat::Identity);
		}
	}
	C.bInit = false;
}

void UKWClassEquipmentComponent::StepChain(FChainSim& C, float Dt, float Time)
{
	USceneComponent* Anchor = C.Anchor.Get();
	if (!Anchor)
	{
		return;
	}
	const FTransform A = Anchor->GetComponentTransform();
	const int32 NP = C.RestLocal.Num();
	const float Scale = A.GetMaximumAxisScale();
	if (!C.bInit || FVector::DistSquared(A.GetLocation(), C.LastAnchor) > FMath::Square(600.f * Scale))
	{
		C.P.SetNum(NP);
		C.PPrev.SetNum(NP);
		for (int32 k = 0; k < NP; ++k)
		{
			C.P[k] = C.PPrev[k] = A.TransformPosition(C.RestLocal[k]);
		}
		C.bInit = true;
		SimAccumulator = 0.f;
	}
	C.LastAnchor = A.GetLocation();

	const FKWGearChain& D = C.Def;
	const float H = KWGear::SimStep;
	const FVector Grav(0.f, 0.f, -D.Gravity * H * H);
	const FVector Side = A.TransformVectorNoScale(FVector(1.f, 0.f, 0.f));
	const FVector Back = A.TransformVectorNoScale(FVector(0.f, -1.f, 0.f));
	C.P[0] = A.GetLocation();
	for (int32 k = 1; k < NP; ++k)
	{
		const float T = float(k) / float(NP - 1);
		const FVector V = (C.P[k] - C.PPrev[k]) * (1.f - D.Damping);
		C.PPrev[k] = C.P[k];
		C.P[k] += V + Grav;
		const FVector Target = A.TransformPosition(C.RestLocal[k]);
		C.P[k] += (Target - C.P[k]) * (D.Stiffness * FMath::Lerp(1.f, 0.35f, T));
		if (D.Flutter > 0.f)
		{
			const float W = FMath::Sin(Time * 2.7f + C.Phase + k * 0.9f);
			C.P[k] += (Side * W * 0.6f + Back * (0.5f + 0.5f * W)) * (D.Flutter * Scale * T * 0.08f);
		}
	}
	for (int32 Iter = 0; Iter < 2; ++Iter)
	{
		for (int32 k = 1; k < NP; ++k)
		{
			const FVector Dir = (C.P[k] - C.P[k - 1]).GetSafeNormal();
			C.P[k] = C.P[k - 1] + (Dir.IsNearlyZero() ? -A.GetUnitAxis(EAxis::Z) : Dir) * (C.RestLen[k] * Scale);
			if (D.ForwardLimit >= 0.f)
			{
				FVector L = A.InverseTransformPosition(C.P[k]);
				const float MaxY = C.RestLocal[k].Y + D.ForwardLimit;
				if (L.Y > MaxY)
				{
					L.Y = MaxY;
					C.P[k] = A.TransformPosition(L);
				}
			}
		}
	}
}

void UKWClassEquipmentComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Body)
	{
		return;
	}
	const bool bVisible = Body->WasRecentlyRendered(RenderedGraceSeconds);
	if (!bVisible)
	{
		for (FChainSim& C : Chains)
		{
			if (C.bInit)
			{
				PoseChainRest(C);
			}
		}
		return;
	}
	const UWorld* World = GetWorld();
	const float Time = World ? World->GetTimeSeconds() : 0.f;

	if (const UKWGripMeshComponent* GripBody = BookPieces.Num() > 0 ? Cast<UKWGripMeshComponent>(Body) : nullptr)
	{
		FTransform Book;
		if (GripBody->GetBookTransform(Book))
		{
			for (const FBookPiece& B : BookPieces)
			{
				if (UStaticMeshComponent* C = B.Comp.Get())
				{
					const FQuat Spin(FVector::ZAxisVector, FMath::DegreesToRadians(FMath::Fmod(B.SpinDegPerSec * Time, 360.f)));
					C->SetRelativeTransform(FTransform(Book.GetRotation() * Spin * B.ToAnchor, Book.GetLocation() - Book.GetRotation().GetAxisZ() * B.Drop));
					if (UMaterialInstanceDynamic* Mid = B.Glow.Get())
					{
						Mid->SetScalarParameterValue(TEXT("Glow"), 1.6f + 5.f * GripBody->GetBookCast());
					}
				}
			}
		}
	}

	for (const FSpinner& S : Spinners)
	{
		UStaticMeshComponent* C = S.Comp.Get();
		if (!C)
		{
			continue;
		}
		const FKWGearPiece& P = S.Def;
		const FQuat Q = FMath::IsNearlyZero(P.SpinDegPerSec) ? FQuat::Identity
			: FQuat(P.SpinAxis.GetSafeNormal(), FMath::DegreesToRadians(FMath::Fmod(P.SpinDegPerSec * Time, 360.f)) + P.Phase);
		const FQuat Swing = FMath::IsNearlyZero(P.SwingDeg) ? FQuat::Identity
			: FQuat(P.SwingAxis.GetSafeNormal(), FMath::DegreesToRadians(P.SwingDeg * FMath::Sin(UE_TWO_PI * P.SwingFrequency * Time + P.Phase)));
		const FVector Bob = P.BobAxis.GetSafeNormal() * (P.BobAmplitude * FMath::Sin(UE_TWO_PI * P.BobFrequency * Time + P.Phase));
		C->SetRelativeTransform(FTransform(Swing * Q, P.Pivot + Bob) * S.InvSocketRef);
	}

	if (Chains.Num() > 0)
	{
		SimAccumulator = FMath::Min(SimAccumulator + DeltaTime, KWGear::SimStep * 4.f);
		while (SimAccumulator >= KWGear::SimStep)
		{
			SimAccumulator -= KWGear::SimStep;
			for (FChainSim& C : Chains)
			{
				StepChain(C, KWGear::SimStep, Time);
			}
		}
		for (FChainSim& C : Chains)
		{
			USceneComponent* Anchor = C.Anchor.Get();
			if (!Anchor || !C.bInit)
			{
				continue;
			}
			const FTransform A = Anchor->GetComponentTransform();
			for (int32 k = 0; k < C.Segs.Num(); ++k)
			{
				UStaticMeshComponent* Seg = C.Segs[k].Get();
				if (!Seg)
				{
					continue;
				}
				const FVector RestDir = A.TransformVectorNoScale(C.RestLocal[k + 1] - C.RestLocal[k]).GetSafeNormal();
				const FVector CurDir = (C.P[k + 1] - C.P[k]).GetSafeNormal();
				const FQuat Q = FQuat::FindBetweenNormals(RestDir, CurDir) * A.GetRotation();
				Seg->SetWorldLocationAndRotation(C.P[k], Q);
			}
		}
	}
}

