// Kachi Wars — headless visual-check helper.
//
// Launch the game with:
//   -KWAutoShot=<seconds>              take a screenshot this many seconds after BeginPlay, then quit
//   -KWShotOut=<absolute .png path>    where to write it (default: Saved/Screenshots/KWAutoShot.png)
//   -KWShotCam=X,Y,Z,Pitch,Yaw         optional: view from a camera at this world location/rotation (cm, degrees)
//   -KWShotRes=1600x900                optional: screenshot resolution (default 1600x900)
//
// Only active in game worlds (standalone -game or PIE) and only when -KWAutoShot is on the command line.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KWAutoShotSubsystem.generated.h"

UCLASS()
class KACHIWARS_API UKWAutoShotSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	void ApplyCamera();
	void TakeShot();
	void Quit();

	// Batch 3D hero portrait capture (-KWPortraitDir=<folder>)
	void StartPortraitBatch();
	void AimNextPortrait();
	void CaptureCurrentPortrait();
	void PollPortraitWritten();

	FTimerHandle CamTimer;
	FTimerHandle ShotTimer;
	FTimerHandle QuitTimer;
	FString OutPath;
	FString ShotRes;
	FString CamSpec;

	FString PortraitDir;
	TArray<TWeakObjectPtr<class AKWClassShowcaseCharacter>> PortraitTargets;
	TWeakObjectPtr<class ACameraActor> PortraitCam;
	int32 PortraitIndex = 0;
	int32 PortraitPolls = 0;
	FString CurrentPortraitFile;
};
