#include "KWCameraPawn.h"
#include "KWUnitBase.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"

AKWCameraPawn::AKWCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetFieldOfView(45.f);
	Camera->bUsePawnControlRotation = false;
	SetActorEnableCollision(false);
	bFindCameraComponentWhenViewTarget = true;
	bReplicates = true;
	SetReplicateMovement(false);
}

void AKWCameraPawn::BeginPlay()
{
	Super::BeginPlay();
	const FVector L = GetActorLocation();
	Focus = FocusTarget = FVector2D(L.X, L.Y);
	FocusZ = L.Z - 200.f;
	ApplyTransform();
}

void AKWCameraPawn::SetLocked(bool bInLocked)
{
	bLocked = bInLocked;
	if (!bLocked)
	{
		SemiLockOffset = FVector2D::ZeroVector;
	}
	else
	{
		bSoftFollow = false;
	}
}

void AKWCameraPawn::SetSoftFollow(bool bInSoftFollow)
{
	bSoftFollow = bInSoftFollow;
	if (bSoftFollow)
	{
		SemiLockOffset = FVector2D::ZeroVector;
	}
}

void AKWCameraPawn::SetHoldFollow(bool bInHoldFollow)
{
	bHoldFollow = bInHoldFollow;
	if (bHoldFollow)
	{
		SemiLockOffset = FVector2D::ZeroVector;
	}
}

void AKWCameraPawn::SetCameraLockMode(EKWCameraLockMode InMode)
{
	LockMode = InMode;
	if (LockMode != EKWCameraLockMode::SemiLocked)
	{
		SemiLockOffset = FVector2D::ZeroVector;
	}
}

FVector2D AKWCameraPawn::ComputeFollowOffset() const
{
	switch (LockMode)
	{
	case EKWCameraLockMode::PerSideOffset:
		return FVector2D(TeamSign * 220.f, -80.f);
	case EKWCameraLockMode::SemiLocked:
		return SemiLockOffset;
	case EKWCameraLockMode::FixedOffset:
	default:
		return FVector2D::ZeroVector;
	}
}

void AKWCameraPawn::AddPan(const FVector2D& DeltaCm)
{
	if (DeltaCm.IsNearlyZero() || bHoldFollow)
	{
		return;
	}
	if (bLocked && LockMode == EKWCameraLockMode::SemiLocked)
	{
		SemiLockOffset += DeltaCm;
		SemiLockOffset.X = FMath::Clamp(SemiLockOffset.X, -1400.f, 1400.f);
		SemiLockOffset.Y = FMath::Clamp(SemiLockOffset.Y, -1000.f, 1000.f);
		return;
	}
	bLocked = false;
	bSoftFollow = false;
	SemiLockOffset = FVector2D::ZeroVector;
	FocusTarget += DeltaCm;
}

void AKWCameraPawn::AddZoomSteps(float Steps)
{
	TargetZoom = FMath::Clamp(TargetZoom + Steps * ZoomStep, MinZoom, MaxZoomLimit);
}

void AKWCameraPawn::CenterOn(FVector WorldLocation, bool bSnap)
{
	FocusTarget = FVector2D(WorldLocation.X, WorldLocation.Y);
	FocusZ = WorldLocation.Z;
	if (bSnap)
	{
		Focus = FocusTarget;
	}
}

void AKWCameraPawn::CenterOnActor(const AActor* Target, bool bSnap)
{
	if (!Target)
	{
		return;
	}
	const FVector L = Target->GetActorLocation();
	const FVector2D Offset = ComputeFollowOffset();
	FocusTarget = FVector2D(L.X, L.Y) + Offset;
	FocusZ = L.Z - 120.f;
	if (bSnap)
	{
		Focus = FocusTarget;
	}
}

void AKWCameraPawn::SetMenuShowcaseView(const FVector& InHeroOrigin)
{
	bMenuShowcase = true;
	MenuHeroOrigin = InHeroOrigin;
	MenuShowcaseTime = 0.f;
	ApplyTransform();
}

void AKWCameraPawn::ClearMenuShowcaseView()
{
	bMenuShowcase = false;
	ApplyTransform();
}

void AKWCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsLocallyControlled())
	{
		return;
	}
	// Camera motion uses real time so -KWTimeScale does not change the feel.
	const float Dt = FMath::Min(0.1f, DeltaSeconds / FMath::Max(0.01f, (float)GetActorTimeDilation()));
	if (bMenuShowcase)
	{
		MenuShowcaseTime += Dt;
	}
	else
	{
		if (bLocked || bHoldFollow || bSoftFollow)
		{
			if (const AActor* T = FollowTarget.Get())
			{
				// Online: follow the smoothed body, not the network position that moves in steps.
				const AKWUnitBase* Unit = Cast<AKWUnitBase>(T);
				const FVector L = T->GetActorLocation() + (Unit ? Unit->GetNetSmoothOffset() : FVector::ZeroVector);
				const FVector2D Offset = ComputeFollowOffset();
				FocusTarget = FVector2D(L.X, L.Y) + Offset;
				FocusZ = bSmoothCamera ? FMath::FInterpTo(FocusZ, L.Z - 120.f, Dt, 6.f) : (L.Z - 120.f);
			}
		}
		FocusTarget.X = FMath::Clamp(FocusTarget.X, Bounds.Min.X, Bounds.Max.X);
		FocusTarget.Y = FMath::Clamp(FocusTarget.Y, Bounds.Min.Y, Bounds.Max.Y);
		if (bSmoothCamera)
		{
			Focus += (FocusTarget - Focus) * (1.f - FMath::Exp(-14.f * Dt));
		}
		else
		{
			Focus = FocusTarget;
		}
		Zoom += (TargetZoom - Zoom) * (1.f - FMath::Exp(-9.5f * Dt));
	}
	// three.js FOV 45 is vertical; Unreal's camera FOV is horizontal -> convert with the live aspect ratio.
	// Clamp aspect cleanly so narrow/tall (16:10 / split-screen Mac browser) or ultra-short browser windows
	// never collapse vision or introduce extreme fisheye past arena edges.
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Size;
		GEngine->GameViewport->GetViewportSize(Size);
		if (Size.Y > 1.f)
		{
			const float Aspect = FMath::Clamp((float)(Size.X / Size.Y), 1.33f, 2.25f);
			Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(VerticalFov * 0.5f)) * Aspect)));
		}
	}
	ApplyTransform();
}

void AKWCameraPawn::ApplyTransform()
{
	if (bMenuShowcase)
	{
		// Heroic 3/4 framing on the Center Coliseum Dais: looking -Y makes +X screen-right, so placing LookAt slightly
		// to -X frames Kachi cleanly in the open showcase window between the left rail and the bottom-right hero dock,
		// with her full silhouette from crown/ponytail down to sneakers visible above the dais medallion.
		const float SwayX = FMath::Sin(MenuShowcaseTime * 0.35f) * 22.f;
		const float SwayZ = FMath::Cos(MenuShowcaseTime * 0.25f) * 8.f;
		const FVector CamPos = MenuHeroOrigin + FVector(-14.f + SwayX, 515.f, 168.f + SwayZ);
		const FVector LookAt = MenuHeroOrigin + FVector(-18.f, 0.f, 114.f);
		SetActorLocation(CamPos);
		Camera->SetWorldRotation((LookAt - CamPos).Rotation());
		return;
	}
	const FVector F(Focus.X, Focus.Y, FocusZ);
	const FVector CamPos = F + FVector(0.f, Zoom * 0.70f, Zoom * 0.94f) * 100.f;
	SetActorLocation(CamPos);
	Camera->SetWorldRotation((F - CamPos).Rotation());
}
