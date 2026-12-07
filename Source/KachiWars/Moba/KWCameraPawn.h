// Kachi Wars — Dota-style RTS camera rig (spec §1 Camera): FOV 45, camera at focus + (0, +0.70 zoom, +0.94 zoom) m
// (≈53° pitch, looking north = -Y), zoom 12..36 (default 22, wheel step 1.65) with exponential smoothing
// (zoom λ 9.5, focus λ 12), focus clamped to KW.CameraBounds (default X ±52 m, Y ±38 m), optional lock to a hero.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "KWSettingsSubsystem.h"
#include "KWCameraPawn.generated.h"

class UCameraComponent;

UCLASS()
class KACHIWARS_API AKWCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AKWCameraPawn();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	/** Pan the focus by a world delta (cm). Unlocks the camera (or shifts Semi-Locked offset). */
	void AddPan(const FVector2D& DeltaCm);
	void AddZoomSteps(float Steps);
	void SetZoom(float InZoom) { TargetZoom = FMath::Clamp(InZoom, MinZoom, MaxZoomLimit); }
	void SetMaxZoomLimit(float InMaxZoom) { MaxZoomLimit = FMath::Max(MinZoom + 4.f, InMaxZoom); TargetZoom = FMath::Clamp(TargetZoom, MinZoom, MaxZoomLimit); }
	UFUNCTION(BlueprintCallable, Category = "KW|Camera") void SetLocked(bool bInLocked);
	UFUNCTION(BlueprintCallable, Category = "KW|Camera") bool IsLocked() const { return bLocked; }
	/** Soft follow (e.g. F1 tapped while moving): tracks hero until the player manually pans the camera. */
	void SetSoftFollow(bool bInSoftFollow);
	bool IsSoftFollowing() const { return bSoftFollow; }
	/** Hard temporary hold follow (holding F1 or holding Space): keeps camera on hero regardless of edge pan. */
	void SetHoldFollow(bool bInHoldFollow);
	bool IsHoldFollowing() const { return bHoldFollow; }
	void SetSmoothCamera(bool bInSmooth) { bSmoothCamera = bInSmooth; }
	void SetCameraLockMode(EKWCameraLockMode InMode);
	void SetTeamSign(float InSign) { TeamSign = InSign; }
	UFUNCTION(BlueprintCallable, Category = "KW|Camera") void CenterOn(FVector WorldLocation, bool bSnap = false);
	void CenterOnActor(const AActor* Target, bool bSnap = false);
	void SetFollowTarget(AActor* Target) { FollowTarget = Target; }
	AActor* GetFollowTarget() const { return FollowTarget.Get(); }
	void SetBounds(const FBox2D& InBounds) { Bounds = InBounds; }
	UFUNCTION(BlueprintCallable, Category = "KW|Camera") float GetZoom() const { return Zoom; }
	UFUNCTION(BlueprintCallable, Category = "KW|Camera") FVector GetFocus() const { return FVector(Focus.X, Focus.Y, FocusZ); }

	/** Low-angle showcase framing over the live 3D arena dais while the Main Menu is open. */
	void SetMenuShowcaseView(const FVector& InHeroOrigin);
	void ClearMenuShowcaseView();
	bool IsMenuShowcaseView() const { return bMenuShowcase; }

	static constexpr float MinZoom = 12.f;
	static constexpr float MaxZoom = 36.f;
	static constexpr float ZoomStep = 1.65f;
	/** Spec FOV 45 (vertical, as in three.js). */
	static constexpr float VerticalFov = 45.f;

protected:
	void ApplyTransform();
	FVector2D ComputeFollowOffset() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|Camera") TObjectPtr<UCameraComponent> Camera;

	FVector2D Focus = FVector2D::ZeroVector;
	FVector2D FocusTarget = FVector2D::ZeroVector;
	float MaxZoomLimit = MaxZoom;
	FVector2D SemiLockOffset = FVector2D::ZeroVector;
	float FocusZ = 0.f;
	float Zoom = 22.f;
	float TargetZoom = 22.f;
	float TeamSign = 1.f; // +1 Red (left side), -1 Blue (right side)
	bool bLocked = false;
	bool bSoftFollow = false;
	bool bHoldFollow = false;
	bool bSmoothCamera = true;
	EKWCameraLockMode LockMode = EKWCameraLockMode::PerSideOffset;
	bool bMenuShowcase = false;
	FVector MenuHeroOrigin = FVector::ZeroVector;
	float MenuShowcaseTime = 0.f;
	TWeakObjectPtr<AActor> FollowTarget;
	FBox2D Bounds = FBox2D(FVector2D(-5400.f, -3800.f), FVector2D(5400.f, 3800.f));
};
