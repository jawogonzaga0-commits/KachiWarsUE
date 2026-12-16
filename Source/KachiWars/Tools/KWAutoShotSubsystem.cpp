#include "Tools/KWAutoShotSubsystem.h"

#include "Moba/Equipment/KWClassEquipmentComponent.h"
#include "Moba/Equipment/KWClassShowcaseCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogKWAutoShot, Log, All);

bool UKWAutoShotSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World || !World->IsGameWorld())
	{
		return false;
	}
	float Seconds = 0.f;
	FString PDir;
	return FParse::Value(FCommandLine::Get(), TEXT("KWAutoShot="), Seconds)
		|| FParse::Param(FCommandLine::Get(), TEXT("KWPortraitBatch"))
		|| FParse::Value(FCommandLine::Get(), TEXT("KWPortraitDir="), PDir);
}

void UKWAutoShotSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	float Seconds = 5.f;
	FParse::Value(FCommandLine::Get(), TEXT("KWAutoShot="), Seconds);
	if (!FParse::Value(FCommandLine::Get(), TEXT("KWShotOut="), OutPath))
	{
		OutPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("KWAutoShot.png"));
	}
	OutPath = FPaths::ConvertRelativePathToFull(OutPath);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutPath), true);
	if (!FParse::Value(FCommandLine::Get(), TEXT("KWShotRes="), ShotRes))
	{
		ShotRes = TEXT("1600x900");
	}
	FParse::Value(FCommandLine::Get(), TEXT("KWShotCam="), CamSpec, false);

	FTimerManager& TM = InWorld.GetTimerManager();
	const bool bPortraitBatch = FParse::Param(FCommandLine::Get(), TEXT("KWPortraitBatch"));
	if (bPortraitBatch || (FParse::Value(FCommandLine::Get(), TEXT("KWPortraitDir="), PortraitDir) && !PortraitDir.IsEmpty()))
	{
		if (PortraitDir.IsEmpty())
		{
			PortraitDir = FPaths::GetPath(OutPath);
		}
		PortraitDir = FPaths::ConvertRelativePathToFull(PortraitDir);
		IFileManager::Get().MakeDirectory(*PortraitDir, true);
		UE_LOG(LogKWAutoShot, Display, TEXT("AutoShot Portrait Batch armed: %.1fs -> %s"), Seconds, *PortraitDir);
		TM.SetTimer(ShotTimer, this, &UKWAutoShotSubsystem::StartPortraitBatch, FMath::Max(1.5f, Seconds), false);
		return;
	}

	UE_LOG(LogKWAutoShot, Display, TEXT("AutoShot armed: %.1fs -> %s (cam '%s')"), Seconds, *OutPath, *CamSpec);

	if (!CamSpec.IsEmpty())
	{
		// Re-apply shortly before the shot too, in case the game mode possessed a pawn after BeginPlay.
		TM.SetTimer(CamTimer, this, &UKWAutoShotSubsystem::ApplyCamera, FMath::Max(0.1f, Seconds - 1.f), false);
	}
	TM.SetTimer(ShotTimer, this, &UKWAutoShotSubsystem::TakeShot, FMath::Max(0.5f, Seconds), false);
}

void UKWAutoShotSubsystem::StartPortraitBatch()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		FPlatformMisc::RequestExit(false, TEXT("KWPortraitNoWorld"));
		return;
	}
	PortraitTargets.Reset();
	for (TActorIterator<AKWClassShowcaseCharacter> It(World); It; ++It)
	{
		if (AKWClassShowcaseCharacter* C = *It)
		{
			PortraitTargets.Add(C);
		}
	}
	PortraitTargets.Sort([](const TWeakObjectPtr<AKWClassShowcaseCharacter>& A, const TWeakObjectPtr<AKWClassShowcaseCharacter>& B)
	{
		return (A.IsValid() ? A->GetActorLocation().X : 0.f) < (B.IsValid() ? B->GetActorLocation().X : 0.f);
	});
	UE_LOG(LogKWAutoShot, Display, TEXT("PortraitBatch: found %d showcase characters"), PortraitTargets.Num());
	if (PortraitTargets.Num() == 0)
	{
		FPlatformMisc::RequestExit(false, TEXT("KWPortraitEmpty"));
		return;
	}
	ACameraActor* Cam = World->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (Cam && Cam->GetCameraComponent())
	{
		Cam->GetCameraComponent()->SetFieldOfView(28.f);
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	PortraitCam = Cam;
	PortraitIndex = 0;
	AimNextPortrait();
}

void UKWAutoShotSubsystem::AimNextPortrait()
{
	UWorld* World = GetWorld();
	if (!World || PortraitIndex >= PortraitTargets.Num())
	{
		// Copy the first portrait to OutPath so kw_run.ps1 shot sees its expected output file
		if (!OutPath.IsEmpty() && !IFileManager::Get().FileExists(*OutPath))
		{
			const FString First = FPaths::Combine(PortraitDir, TEXT("portrait_kachi.png"));
			if (IFileManager::Get().FileExists(*First))
			{
				IFileManager::Get().Copy(*OutPath, *First);
			}
		}
		UE_LOG(LogKWAutoShot, Display, TEXT("PortraitBatch complete (%d portraits), exiting"), PortraitIndex);
		FPlatformMisc::RequestExit(false, TEXT("KWPortraitDone"));
		return;
	}
	AKWClassShowcaseCharacter* Char = PortraitTargets[PortraitIndex].Get();
	ACameraActor* Cam = PortraitCam.Get();
	if (!Char || !Cam)
	{
		++PortraitIndex;
		AimNextPortrait();
		return;
	}
	const USkeletalMeshComponent* SkMesh = Char->GetMesh();
	FVector HeadLoc = Char->GetActorLocation() + FVector(0.f, 0.f, Char->HeightCm * 0.36f);
	if (SkMesh)
	{
		if (SkMesh->DoesSocketExist(TEXT("head")))
		{
			HeadLoc = SkMesh->GetSocketLocation(TEXT("head"));
		}
		else if (SkMesh->DoesSocketExist(TEXT("Head")))
		{
			HeadLoc = SkMesh->GetSocketLocation(TEXT("Head"));
		}
	}

	const FString Cid = Char->ClassId.ToString().ToLower();
	// Frame tight heroic bust portrait capturing head armor, eye shade/visor, horns/halo/crown, and upper pauldrons
	float Dist = 204.f;
	float AimZ = 5.f;
	if (Cid == TEXT("seraphina"))
	{
		Dist = 264.f; // full floating golden halo + angelic wings
		AimZ = 16.f;
	}
	else if (Cid == TEXT("ignis") || Cid == TEXT("brutus"))
	{
		Dist = 258.f; // full flame demon / gladiator bull-horn tips + crest
		AimZ = 13.f;
	}
	else if (Cid == TEXT("titan"))
	{
		Dist = 238.f; // full hydraulic juggernaut visor crest + broad piston pauldrons
		AimZ = 10.f;
	}
	else if (Cid == TEXT("freya"))
	{
		Dist = 240.f; // full ice crystal crown + shard
		AimZ = 11.f;
	}
	else if (Cid == TEXT("vex") || Cid == TEXT("aegis") || Cid == TEXT("nova"))
	{
		Dist = 220.f; // full helmet crest / crown / headset band
		AimZ = 8.f;
	}
	else if (Cid == TEXT("volt") || Cid == TEXT("ryuji") || Cid == TEXT("kage"))
	{
		Dist = 208.f; // eye visor / tech goggles / shinobi eye shade & pauldrons
		AimZ = 6.f;
	}

	if (UKWClassEquipmentComponent::GetBodyMeshPath(Char->ClassId).Contains(TEXT("/Classes/")))
	{
		// Own outfit body: one wide framing for all; Tools/Scripts/ui/normalize_class_portraits.py crops every face to the same size.
		Dist = 360.f;
		AimZ = 0.f;
	}

	const FVector Target = HeadLoc + FVector(0.f, 0.f, AimZ);
	// Characters face -Y (with slight 3/4 yaw); place telephoto portrait camera directly in front (-Y) with slight eye-level offset
	const FVector CamLoc = Target + FVector(0.f, -Dist, 5.f);
	const FRotator CamRot = (Target - CamLoc).Rotation();
	Cam->SetActorLocationAndRotation(CamLoc, CamRot);
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		PC->SetViewTarget(Cam);
	}

	CurrentPortraitFile = FPaths::Combine(PortraitDir, FString::Printf(TEXT("portrait_%s.png"), *Cid));
	IFileManager::Get().Delete(*CurrentPortraitFile, false, true, true);
	PortraitPolls = 0;

	// Give Lumen/TSR 0.45s to converge cleanly on the new camera before capturing
	World->GetTimerManager().SetTimer(ShotTimer, this, &UKWAutoShotSubsystem::CaptureCurrentPortrait, 0.45f, false);
}

void UKWAutoShotSubsystem::CaptureCurrentPortrait()
{
	FScreenshotRequest::RequestScreenshot(CurrentPortraitFile, /*bShowUI*/ false, /*bAddFilenameSuffix*/ false);
	UE_LOG(LogKWAutoShot, Display, TEXT("PortraitBatch[%d/%d]: requested %s"), PortraitIndex + 1, PortraitTargets.Num(), *CurrentPortraitFile);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(QuitTimer, this, &UKWAutoShotSubsystem::PollPortraitWritten, 0.15f, true);
	}
}

void UKWAutoShotSubsystem::PollPortraitWritten()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!IFileManager::Get().FileExists(*CurrentPortraitFile) && ++PortraitPolls < 40)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(QuitTimer);
	UE_LOG(LogKWAutoShot, Display, TEXT("PortraitBatch[%d/%d]: %s (%s)"), PortraitIndex + 1, PortraitTargets.Num(), *CurrentPortraitFile,
		IFileManager::Get().FileExists(*CurrentPortraitFile) ? TEXT("written") : TEXT("MISSING"));
	++PortraitIndex;
	AimNextPortrait();
}

void UKWAutoShotSubsystem::ApplyCamera()
{
	UWorld* World = GetWorld();
	TArray<FString> Parts;
	CamSpec.ParseIntoArray(Parts, TEXT(","));
	if (!World || Parts.Num() < 5)
	{
		UE_LOG(LogKWAutoShot, Warning, TEXT("KWShotCam needs X,Y,Z,Pitch,Yaw — got '%s'"), *CamSpec);
		return;
	}
	const FVector Loc(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
	const FRotator Rot(FCString::Atof(*Parts[3]), FCString::Atof(*Parts[4]), 0.f);
	ACameraActor* Cam = World->SpawnActor<ACameraActor>(Loc, Rot);
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (Cam)
		{
			PC->SetViewTarget(Cam);
		}
	}
}

void UKWAutoShotSubsystem::TakeShot()
{
	// Viewport-sized shot (window size is set from -KWShotRes by the launcher via -ResX/-ResY).
	FScreenshotRequest::RequestScreenshot(OutPath, /*bShowUI*/ true, /*bAddFilenameSuffix*/ false);
	UE_LOG(LogKWAutoShot, Display, TEXT("AutoShot requested: %s"), *OutPath);
	GetWorld()->GetTimerManager().SetTimer(QuitTimer, this, &UKWAutoShotSubsystem::Quit, 0.5f, true);
}

void UKWAutoShotSubsystem::Quit()
{
	// Wait until the screenshot file exists (max ~15 s), then exit.
	static int32 Polls = 0;
	if (!IFileManager::Get().FileExists(*OutPath) && ++Polls < 30)
	{
		return;
	}
	UE_LOG(LogKWAutoShot, Display, TEXT("AutoShot done (%s), exiting"), IFileManager::Get().FileExists(*OutPath) ? TEXT("written") : TEXT("NOT written"));
	GetWorld()->GetTimerManager().ClearTimer(QuitTimer);
	FPlatformMisc::RequestExit(false, TEXT("KWAutoShot"));
}
