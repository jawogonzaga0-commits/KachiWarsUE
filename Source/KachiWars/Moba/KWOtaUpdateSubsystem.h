// Kachi Wars — GitHub Over-The-Air (OTA) Auto-Updater Subsystem (Windows & macOS).
// Automatically checks GitHub (ota-manifest.json on main + GitHub Releases /releases/latest) when the game launches
// and periodically while idle in the Main Menu. When a newer semantic version is pushed, streams the platform package
// (KachiWars_Win64.zip on Windows, KachiWars_macOS.dmg on macOS) directly to disk in the background with minimal RAM,
// verifies integrity, and provides 1-click atomic Install & Restart.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Interfaces/IHttpRequest.h"
#include <atomic>
#include "KWOtaUpdateSubsystem.generated.h"

class IFileHandle;

UENUM(BlueprintType)
enum class EKWOtaState : uint8
{
	Idle = 0,
	Checking,
	UpToDate,
	UpdateAvailable,
	Downloading,
	ReadyToInstall,
	Installing,
	Error
};

USTRUCT(BlueprintType)
struct KACHIWARS_API FKWOtaReleaseInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FString Version;
	UPROPERTY(BlueprintReadOnly) FString TagName;
	UPROPERTY(BlueprintReadOnly) FString ReleaseNotes;
	UPROPERTY(BlueprintReadOnly) FString DownloadUrl;
	UPROPERTY(BlueprintReadOnly) FString ReleasePageUrl;
	UPROPERTY(BlueprintReadOnly) FString ExpectedSha256;
	UPROPERTY(BlueprintReadOnly) int64 ExpectedSizeBytes = 0;

	bool IsValid() const { return !Version.IsEmpty() && !DownloadUrl.IsEmpty(); }
};

UCLASS()
class KACHIWARS_API UKWOtaUpdateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Fallback compiled version if DefaultGame.ini [KachiWars.OTA] AppVersion is absent. */
	static constexpr const TCHAR* DefaultAppVersion = TEXT("1.3.2");

	static UKWOtaUpdateSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Trigger an immediate check against GitHub (manifest + releases/latest). */
	UFUNCTION(BlueprintCallable, Category = "KW|OTA")
	void CheckForUpdates(bool bUserInitiated = false);

	/** Start streaming download of LatestRelease to Saved/OTA/. Called automatically when AutoDownloadUpdate=True. */
	UFUNCTION(BlueprintCallable, Category = "KW|OTA")
	void StartDownload();

	/** Cancel an in-progress download and clean up the .part file. */
	UFUNCTION(BlueprintCallable, Category = "KW|OTA")
	void CancelDownload();

	/** Launch detached platform installer script to atomically apply the downloaded update and relaunch the game. */
	UFUNCTION(BlueprintCallable, Category = "KW|OTA")
	bool InstallUpdateAndRestart();

	/** Dismiss the expanded update card for the current session (re-expands on next manual check or new version). */
	UFUNCTION(BlueprintCallable, Category = "KW|OTA")
	void DismissBanner() { bBannerDismissed = true; }

	bool IsBannerDismissed() const { return bBannerDismissed; }
	EKWOtaState GetState() const { return State; }
	const FString& GetCurrentVersion() const { return CurrentVersion; }
	const FString& GetStatusText() const { return StatusText; }
	const FString& GetErrorText() const { return ErrorText; }
	const FKWOtaReleaseInfo& GetLatestRelease() const { return LatestRelease; }
	const FString& GetDownloadedFilePath() const { return DownloadedFilePath; }
	bool IsPackagedSelfUpdateSupported() const;

	int64 GetBytesDownloaded() const { return AtomicBytesDownloaded.load(std::memory_order_relaxed); }
	int64 GetTotalBytes() const { return AtomicTotalBytes.load(std::memory_order_relaxed); }
	float GetDownloadProgress() const;

	/** Compare two semantic versions ("1.2.0" vs "1.1.9", ignores leading 'v'). Returns >0 if A > B. */
	static int32 CompareSemVer(const FString& VersionA, const FString& VersionB);

private:
	struct FDownloadContext
	{
		FString TempFilePath;
		FString FinalFilePath;
		IFileHandle* FileHandle = nullptr;
		FCriticalSection FileMutex;
		std::atomic<bool> bFinalStatus200{false};
		std::atomic<bool> bWriteError{false};
		std::atomic<bool> bCancelled{false};
		std::atomic<int64> BytesWritten{0};
		std::atomic<int64> ContentLength{0};

		~FDownloadContext();
		void CloseFile();
	};

	void LoadConfig();
	void FetchManifestJson();
	void FetchLatestGitHubRelease();
	void ConsiderCandidateRelease(const FKWOtaReleaseInfo& Candidate);
	void FinishCheckIfDone();
	bool TickPeriodicCheck(float DeltaTime);
	FString ResolveInstallRootDir() const;
	FString GetOtaCacheDir() const;
	FString GetPlatformAssetExtension() const;
	bool ValidateDownloadedArchive(const FString& FilePath, int64 ExpectedSize, FString& OutError) const;
	bool LaunchWindowsUpdaterScript(const FString& ZipPath, const FString& InstallDir, const FString& ExpectedSha256, FString& OutError) const;
	bool LaunchMacUpdaterScript(const FString& DmgPath, const FString& AppBundlePath, const FString& ExpectedSha256, FString& OutError) const;

	// Configuration
	FString GitHubRepo = TEXT("jawogonzaga0-commits/KachiWarsUE");
	FString GitHubBranch = TEXT("main");
	FString CurrentVersion = DefaultAppVersion;
	FString Win64AssetName = TEXT("KachiWars_Win64_UE59.zip");
	FString MacAssetName = TEXT("KachiWars_macOS.dmg");
	FString ManifestUrlOverride;
	bool bAutoCheckOnStartup = true;
	bool bAutoDownloadUpdate = true;
	float CheckIntervalSeconds = 600.f;

	// Runtime State
	EKWOtaState State = EKWOtaState::Idle;
	FKWOtaReleaseInfo LatestRelease;
	FKWOtaReleaseInfo PendingBestCandidate;
	FString StatusText;
	FString ErrorText;
	FString DownloadedFilePath;
	bool bBannerDismissed = false;
	bool bUserInitiatedCheck = false;
	bool bUserCancelledThisVersion = false;
	int32 PendingCheckRequests = 0;
	int32 SuccessfulCheckResponses = 0;
	double LastCheckWallTime = -9999.0;
	bool bStartupCheckQueued = false;

	// Active HTTP requests & streaming context
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ManifestRequest;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ReleaseApiRequest;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> DownloadRequest;
	TSharedPtr<FDownloadContext, ESPMode::ThreadSafe> ActiveDownloadCtx;

	std::atomic<int64> AtomicBytesDownloaded{0};
	std::atomic<int64> AtomicTotalBytes{0};

	FTSTicker::FDelegateHandle TickerHandle;
};
