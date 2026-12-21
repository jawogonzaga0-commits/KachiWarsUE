#include "Moba/Equipment/KWClassShowcaseCharacter.h"

#include "Moba/Equipment/KWClassEquipmentComponent.h"
#include "Moba/Equipment/KWGripMeshComponent.h"
#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

AKWClassShowcaseCharacter::AKWClassShowcaseCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UKWGripMeshComponent>(ACharacter::MeshComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 900.f, 0.f);   // same as gameplay units
	Move->MaxAcceleration = 4096.f;
	Move->BrakingDecelerationWalking = 4096.f;
	Move->GroundFriction = 8.f;
	Move->bRunPhysicsWithNoController = true;
	GetMesh()->SetCollisionProfileName(TEXT("NoCollision"));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; // the foot-slide log must not depend on the camera
	Equipment = CreateDefaultSubobject<UKWClassEquipmentComponent>(TEXT("Equipment"));
}

void AKWClassShowcaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	// Dev film strip: -KWStripClass=ignis -KWStripAnim=<clip in Anims/Authored> -KWStripFrom=0 -KWStripTo=0.9 poses the idle row along one clip.
	FString StripClass, StripAnim;
	if (PoseAnim.IsNull() && FParse::Value(FCommandLine::Get(), TEXT("KWStripClass="), StripClass))
	{
		ClassId = FName(*StripClass);
		bEquipGear = true; // the patrol row has no gear of its own and would walk with the shared animations
		if (FParse::Value(FCommandLine::Get(), TEXT("KWStripAnim="), StripAnim))
		{
			float From = 0.f, To = 1.f;
			FParse::Value(FCommandLine::Get(), TEXT("KWStripFrom="), From);
			FParse::Value(FCommandLine::Get(), TEXT("KWStripTo="), To);
			const float Alpha = FMath::Clamp((static_cast<float>(GetActorLocation().X) + 1760.f) / 3520.f, 0.f, 1.f);	// 12 heroes, 320 cm apart
			PoseAnim = TSoftObjectPtr<UAnimationAsset>(FSoftObjectPath(FString::Printf(TEXT("/Game/KachiWars/Characters/Kachi/Anims/Authored/%s.%s"), *StripAnim, *StripAnim)));
			PoseTime = FMath::Lerp(From, To, Alpha);
		}
	}
	USkeletalMesh* KachiMesh = LoadObject<USkeletalMesh>(nullptr, *UKWClassEquipmentComponent::GetBodyMeshPath(bEquipGear ? ClassId : NAME_None));
	UClass* Abp = LoadObject<UClass>(nullptr, *UKWClassEquipmentComponent::GetAnimClassPath(bEquipGear ? ClassId : NAME_None));
	if (!KachiMesh)
	{
		UE_LOG(LogKWGear, Warning, TEXT("KWShowcase: SKM_Kachi missing"));
		return;
	}
	const float Half = HeightCm * 0.5f;
	GetCapsuleComponent()->SetCapsuleSize(FMath::Clamp(HeightCm * 0.18f, 34.f, 60.f), Half);
	USkeletalMeshComponent* SkMesh = GetMesh();
	SkMesh->SetSkeletalMesh(KachiMesh);
	const FBoxSphereBounds B = KachiMesh->GetBounds();
	const float MeshHeight = FMath::Max(10.f, static_cast<float>(B.BoxExtent.Z * 2.f));
	const float MinZ = static_cast<float>(B.Origin.Z - B.BoxExtent.Z);
	const float Scale = HeightCm / MeshHeight;
	SkMesh->SetRelativeScale3D(FVector(Scale));
	SkMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Half - MinZ * Scale), FRotator(0.f, -90.f, 0.f));
	if (UAnimationAsset* Anim = PoseAnim.LoadSynchronous())
	{
		SkMesh->PlayAnimation(Anim, PoseTime < 0.f);
		if (PoseTime >= 0.f)
		{
			SkMesh->SetPosition(PoseTime, false);
			SkMesh->SetPlayRate(0.f);
		}
	}
	else if (Abp)
	{
		SkMesh->SetAnimInstanceClass(Abp);
	}
	Start = GetActorLocation();
	GetCharacterMovement()->MaxWalkSpeed = FMath::Max(PatrolSpeed, 10.f);
	if (bEquipGear && Equipment)
	{
		Equipment->ApplyClass(ClassId, TeamColor, SkMesh);
	}
}

void AKWClassShowcaseCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (PatrolSpeed <= 0.f)
	{
		return;
	}
	const FVector Goal = bOutbound ? Start + PatrolOffset : Start;
	FVector To = Goal - GetActorLocation();
	To.Z = 0.f;
	if (To.Size() < 40.f)
	{
		bOutbound = !bOutbound;
	}
	else
	{
		// Same call PathFollowingComponent makes for AI moves (bUseAccelerationForPaths = false): velocity only, no input acceleration.
		GetCharacterMovement()->RequestDirectMove(To.GetSafeNormal() * PatrolSpeed, false);
	}
	// Foot-plant metric: horizontal world speed of the lower foot while it touches the ground (0 = no sliding).
	USkeletalMeshComponent* SkMesh = GetMesh();
	const FVector Feet[2] = { SkMesh->GetSocketLocation(TEXT("ball_l")), SkMesh->GetSocketLocation(TEXT("ball_r")) };
	const float Ground = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const int32 Low = Feet[0].Z < Feet[1].Z ? 0 : 1;
	MinFootHeight = FMath::Min(MinFootHeight, static_cast<float>(Feet[Low].Z - Ground));
	if (bPrevValid && DeltaSeconds > 0.f && Feet[Low].Z < Ground + FloorFootHeight + 4.f * SkMesh->GetComponentScale().Z)
	{
		SlideSum += FVector::Dist2D(Feet[Low], PrevFoot[Low]);
		SlideTime += DeltaSeconds;
	}
	StrideTime += DeltaSeconds;
	PrevFoot[0] = Feet[0];
	PrevFoot[1] = Feet[1];
	bPrevValid = true;
	LogTimer -= DeltaSeconds;
	if (LogTimer <= 0.f)
	{
		LogTimer = 2.f;
		const double Slide = SlideTime > 0.0 ? SlideSum / SlideTime : -1.0;
		UE_LOG(LogKWGear, Log, TEXT("KWShowcase: %s speed %.0f cm/s accel %.0f meshScale %.3f plantedFootSlide %.0f cm/s (%.0f%% of speed, grounded %.0f%%, lowest ball %.1f cm)"),
			*GetName(), GetVelocity().Size2D(), GetCharacterMovement()->GetCurrentAcceleration().Size(), SkMesh->GetComponentScale().Z,
			Slide, PatrolSpeed > 0.f ? 100.0 * Slide / PatrolSpeed : 0.0, StrideTime > 0.0 ? 100.0 * SlideTime / StrideTime : 0.0, MinFootHeight);
		SlideSum = SlideTime = StrideTime = 0.0;
		FloorFootHeight = MinFootHeight;
		MinFootHeight = 1000.f;
	}
}


