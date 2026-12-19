#include "KWOtaUpdateSubsystem.h"

#if !defined(PLATFORM_WASM)
#define PLATFORM_WASM 0
#endif

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/FileManager.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "Async/Async.h"

DEFINE_LOG_CATEGORY_STATIC(LogKWOta, Log, All);

namespace
{
	void ParseSemVerTriplet(const FString& Raw, int32& OutMajor, int32& OutMinor, int32& OutPatch)
	{
		OutMajor = 0;
		OutMinor = 0;
		OutPatch = 0;

		FString Clean = Raw.TrimStartAndEnd();
		if (Clean.StartsWith(TEXT("v"), ESearchCase::IgnoreCase))
		{
			Clean.RightChopInline(1);
		}
		int32 DashIdx = INDEX_NONE;
		if (Clean.FindChar(TEXT('-'), DashIdx))
		{
			Clean.LeftInline(DashIdx);
		}
		int32 PlusIdx = INDEX_NONE;
		if (Clean.FindChar(TEXT('+'), PlusIdx))
		{
			Clean.LeftInline(PlusIdx);
		}

		TArray<FString> Parts;
		Clean.ParseIntoArray(Parts, TEXT("."), true);
		if (Parts.IsValidIndex(0)) { OutMajor = FCString::Atoi(*Parts[0]); }
		if (Parts.IsValidIndex(1)) { OutMinor = FCString::Atoi(*Parts[1]); }
		if (Parts.IsValidIndex(2)) { OutPatch = FCString::Atoi(*Parts[2]); }
	}

	FString SanitizeVersionForFilename(const FString& Raw)
	{
		FString Out;
		Out.Reserve(Raw.Len());
		for (TCHAR C : Raw)
		{
			if (FChar::IsAlnum(C) || C == TEXT('.') || C == TEXT('-') || C == TEXT('_'))
			{
				Out.AppendChar(C);
			}
		}
		return Out.IsEmpty() ? TEXT("latest") : Out;
	}

#if PLATFORM_WINDOWS
	FString EscapeForPowerShellSingleQuoted(const FString& In)
	{
		return In.Replace(TEXT("'"), TEXT("''"));
	}
#endif

#if PLATFORM_MAC
	FString EscapeForPosixSingleQuoted(const FString& In)
	{
		return In.Replace(TEXT("'"), TEXT("'\\''"));
	}
#endif
}

UKWOtaUpdateSubsystem::FDownloadContext::~FDownloadContext()
{
	CloseFile();
}

void UKWOtaUpdateSubsystem::FDownloadContext::CloseFile()
{
	FScopeLock Lock(&FileMutex);
	if (FileHandle)
	{
		delete FileHandle;
		FileHandle = nullptr;
	}
}

UKWOtaUpdateSubsystem* UKWOtaUpdateSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext) { return nullptr; }
	const UWorld* World = WorldContext->GetWorld();
	if (!World) { return nullptr; }
	UGameInstance* GI = World->GetGameInstance();
	return GI ? GI->GetSubsystem<UKWOtaUpdateSubsystem>() : nullptr;
}

int32 UKWOtaUpdateSubsystem::CompareSemVer(const FString& VersionA, const FString& VersionB)
{
	int32 MajA = 0, MinA = 0, PatA = 0;
	int32 MajB = 0, MinB = 0, PatB = 0;
	ParseSemVerTriplet(VersionA, MajA, MinA, PatA);
	ParseSemVerTriplet(VersionB, MajB, MinB, PatB);

	if (MajA != MajB) { return MajA > MajB ? 1 : -1; }
	if (MinA != MinB) { return MinA > MinB ? 1 : -1; }
	if (PatA != PatB) { return PatA > PatB ? 1 : -1; }
	return 0;
}

void UKWOtaUpdateSubsystem::LoadConfig()
{
	const TCHAR* Section = TEXT("KachiWars.OTA");
	GConfig->GetString(Section, TEXT("GitHubRepo"), GitHubRepo, GGameIni);
	GConfig->GetString(Section, TEXT("GitHubBranch"), GitHubBranch, GGameIni);
	GConfig->GetString(Section, TEXT("AppVersion"), CurrentVersion, GGameIni);
	GConfig->GetBool(Section, TEXT("AutoCheckOnStartup"), bAutoCheckOnStartup, GGameIni);
	GConfig->GetBool(Section, TEXT("AutoDownloadUpdate"), bAutoDownloadUpdate, GGameIni);
	GConfig->GetString(Section, TEXT("Win64AssetName"), Win64AssetName, GGameIni);
	GConfig->GetString(Section, TEXT("MacAssetName"), MacAssetName, GGameIni);

	float IntervalMins = 10.f;
	if (GConfig->GetFloat(Section, TEXT("CheckIntervalMinutes"), IntervalMins, GGameIni))
	{
		CheckIntervalSeconds = FMath::Clamp(IntervalMins, 1.f, 120.f) * 60.f;
	}

	if (CurrentVersion.IsEmpty())
	{
		CurrentVersion = DefaultAppVersion;
	}

	// Command-line overrides for deterministic testing (e.g. -KWForceOtaVersion=1.0.0 -KWTestOtaManifestUrl=http://127.0.0.1:8787/ota-manifest.json)
	FString OverrideVer;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWForceOtaVersion="), OverrideVer) && !OverrideVer.IsEmpty())
	{
		CurrentVersion = OverrideVer.TrimStartAndEnd();
		UE_LOG(LogKWOta, Log, TEXT("OTA: CurrentVersion overridden via CLI to %s"), *CurrentVersion);
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("KWTestOtaManifestUrl="), ManifestUrlOverride))
	{
		ManifestUrlOverride.TrimStartAndEndInline();
		UE_LOG(LogKWOta, Log, TEXT("OTA: Manifest URL overridden via CLI to %s"), *ManifestUrlOverride);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("KWDisableOta")))
	{
		bAutoCheckOnStartup = false;
		bAutoDownloadUpdate = false;
	}

	// Match hosts never self-update: Linux builds (kachiwars-dedi) and any headless -KWDedicatedServer process
	// would otherwise poll GitHub and auto-download the 500+ MB Win64 client zip. Ship a new server image instead.
	if (PLATFORM_LINUX || IsRunningDedicatedServer() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer")))
	{
		bAutoCheckOnStartup = false;
		bAutoDownloadUpdate = false;
		UE_LOG(LogKWOta, Log, TEXT("OTA: disabled on match host (Linux or -KWDedicatedServer)."));
	}
}

void UKWOtaUpdateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadConfig();

#if PLATFORM_WASM
	bAutoCheckOnStartup = false;
	bAutoDownloadUpdate = false;
	bStartupCheckQueued = false;
	State = EKWOtaState::UpToDate;
	StatusText = FString::Printf(TEXT("v%s · WEB"), *CurrentVersion);
	ErrorText.Reset();
	UE_LOG(LogKWOta, Log, TEXT("KWOtaUpdateSubsystem: Wasm web build (v%s) — desktop GitHub OTA disabled."), *CurrentVersion);
	return;
#else
	StatusText = FString::Printf(TEXT("v%s"), *CurrentVersion);

	// Periodic lightweight ticker (fires startup check 1.5s after launch, then re-checks every CheckIntervalSeconds)
	if (bAutoCheckOnStartup)
	{
		bStartupCheckQueued = true;
		LastCheckWallTime = FPlatformTime::Seconds() - CheckIntervalSeconds + 1.5;
		TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UKWOtaUpdateSubsystem::TickPeriodicCheck), 1.0f);
	}

	UE_LOG(LogKWOta, Log, TEXT("KWOtaUpdateSubsystem initialized: Repo=%s Branch=%s Version=v%s AutoCheck=%d AutoDownload=%d PackagedSelfUpdate=%d"),
		*GitHubRepo, *GitHubBranch, *CurrentVersion, bAutoCheckOnStartup ? 1 : 0, bAutoDownloadUpdate ? 1 : 0,
		IsPackagedSelfUpdateSupported() ? 1 : 0);
#endif
}

void UKWOtaUpdateSubsystem::Deinitialize()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}

	if (ManifestRequest.IsValid())
	{
		ManifestRequest->OnProcessRequestComplete().Unbind();
		ManifestRequest->CancelRequest();
		ManifestRequest.Reset();
	}
	if (ReleaseApiRequest.IsValid())
	{
		ReleaseApiRequest->OnProcessRequestComplete().Unbind();
		ReleaseApiRequest->CancelRequest();
		ReleaseApiRequest.Reset();
	}
	CancelDownload();

	Super::Deinitialize();
}

bool UKWOtaUpdateSubsystem::TickPeriodicCheck(float DeltaTime)
{
	if (State == EKWOtaState::Checking || State == EKWOtaState::Downloading ||
		State == EKWOtaState::ReadyToInstall || State == EKWOtaState::Installing)
	{
		return true;
	}

	const double NowSec = FPlatformTime::Seconds();
	if (bStartupCheckQueued && (NowSec - LastCheckWallTime) >= CheckIntervalSeconds)
	{
		bStartupCheckQueued = false;
		CheckForUpdates(false);
		return true;
	}

	if ((NowSec - LastCheckWallTime) >= CheckIntervalSeconds)
	{
		CheckForUpdates(false);
	}
	return true;
}

float UKWOtaUpdateSubsystem::GetDownloadProgress() const
{
	const int64 Total = AtomicTotalBytes.load(std::memory_order_relaxed);
	const int64 Recv = AtomicBytesDownloaded.load(std::memory_order_relaxed);
	if (Total <= 0)
	{
		return (State == EKWOtaState::ReadyToInstall) ? 1.f : 0.f;
	}
	return FMath::Clamp(static_cast<float>(static_cast<double>(Recv) / static_cast<double>(Total)), 0.f, 1.f);
}

FString UKWOtaUpdateSubsystem::GetOtaCacheDir() const
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("OTA")));
	IFileManager::Get().MakeDirectory(*Dir, true);
	return Dir;
}

FString UKWOtaUpdateSubsystem::GetPlatformAssetExtension() const
{
#if PLATFORM_MAC
	return TEXT(".dmg");
#else
	return TEXT(".zip");
#endif
}

FString UKWOtaUpdateSubsystem::ResolveInstallRootDir() const
{
#if WITH_EDITOR
	return FString();
#else
	if (GIsEditor)
	{
		return FString();
	}
#if PLATFORM_WINDOWS
	// Packaged UE Win64 structure: <InstallDir>\KachiWars.exe + <InstallDir>\KachiWarsUE\Binaries\Win64\KachiWars.exe
	FString Candidate = FPaths::ConvertRelativePathToFull(FPaths::RootDir());
	FPaths::NormalizeDirectoryName(Candidate);
	if (FPaths::FileExists(FPaths::Combine(Candidate, TEXT("KachiWars.exe"))))
	{
		return Candidate;
	}

	// Fallback: walk up from executable BaseDir looking for root KachiWars.exe + KachiWarsUE directory
	FString Cur = FPaths::ConvertRelativePathToFull(FPlatformProcess::BaseDir());
	FPaths::NormalizeDirectoryName(Cur);
	for (int32 Depth = 0; Depth < 4; ++Depth)
	{
		if (FPaths::FileExists(FPaths::Combine(Cur, TEXT("KachiWars.exe"))) &&
			FPaths::DirectoryExists(FPaths::Combine(Cur, TEXT("KachiWarsUE"))))
		{
			return Cur;
		}
		const FString Parent = FPaths::GetPath(Cur);
		if (Parent.IsEmpty() || Parent == Cur) { break; }
		Cur = Parent;
	}
	return FString();
#elif PLATFORM_MAC
	// Packaged macOS structure: <Parent>/KachiWars.app/Contents/MacOS/KachiWars
	FString Cur = FPaths::ConvertRelativePathToFull(FPlatformProcess::BaseDir());
	FPaths::NormalizeDirectoryName(Cur);
	for (int32 Depth = 0; Depth < 6; ++Depth)
	{
		if (Cur.EndsWith(TEXT(".app"), ESearchCase::IgnoreCase))
		{
			return Cur;
		}
		const FString Parent = FPaths::GetPath(Cur);
		if (Parent.IsEmpty() || Parent == Cur) { break; }
		Cur = Parent;
	}
	return FString();
#else
	return FString();
#endif
#endif
}

bool UKWOtaUpdateSubsystem::IsPackagedSelfUpdateSupported() const
{
	return !ResolveInstallRootDir().IsEmpty();
}

void UKWOtaUpdateSubsystem::CheckForUpdates(bool bUserInitiated)
{
#if PLATFORM_WASM
	(void)bUserInitiated;
	State = EKWOtaState::UpToDate;
	StatusText = FString::Printf(TEXT("v%s · WEB"), *CurrentVersion);
	ErrorText.Reset();
	return;
#else
	if (State == EKWOtaState::Checking || State == EKWOtaState::Downloading || State == EKWOtaState::Installing)
	{
		return;
	}

	LastCheckWallTime = FPlatformTime::Seconds();
	bUserInitiatedCheck = bUserInitiated;
	if (bUserInitiated)
	{
		bBannerDismissed = false;
		bUserCancelledThisVersion = false;
	}

	State = EKWOtaState::Checking;
	StatusText = TEXT("Checking GitHub for updates...");
	ErrorText.Reset();
	PendingBestCandidate = FKWOtaReleaseInfo();
	SuccessfulCheckResponses = 0;

	if (!ManifestUrlOverride.IsEmpty())
	{
		PendingCheckRequests = 1;
		FetchManifestJson();
	}
	else
	{
		PendingCheckRequests = 2;
		FetchManifestJson();
		FetchLatestGitHubRelease();
	}
#endif
}

void UKWOtaUpdateSubsystem::FetchManifestJson()
{
	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();

	FString Url = ManifestUrlOverride;
	if (Url.IsEmpty())
	{
		const int64 CacheBust = FDateTime::UtcNow().ToUnixTimestamp();
		Url = FString::Printf(TEXT("https://raw.githubusercontent.com/%s/%s/ota-manifest.json?t=%lld"),
			*GitHubRepo, *GitHubBranch, CacheBust);
	}

	Req->SetURL(Url);
	Req->SetVerb(TEXT("GET"));
	Req->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("KachiWars-OTA/%s"), *CurrentVersion));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetHeader(TEXT("Cache-Control"), TEXT("no-cache"));
	Req->SetTimeout(12.f);

	TWeakObjectPtr<UKWOtaUpdateSubsystem> WeakThis(this);
	Req->OnProcessRequestComplete().BindLambda([WeakThis](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		UKWOtaUpdateSubsystem* Self = WeakThis.Get();
		if (!Self) { return; }
		Self->ManifestRequest.Reset();

		if (bSucceeded && Response.IsValid() && Response->GetResponseCode() == 200)
		{
			Self->SuccessfulCheckResponses++;
			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				FKWOtaReleaseInfo Info;
				Root->TryGetStringField(TEXT("version"), Info.Version);
				Root->TryGetStringField(TEXT("tag"), Info.TagName);
				Root->TryGetStringField(TEXT("notes"), Info.ReleaseNotes);
				Root->TryGetStringField(TEXT("release_url"), Info.ReleasePageUrl);

#if PLATFORM_MAC
				Root->TryGetStringField(TEXT("mac_url"), Info.DownloadUrl);
				Root->TryGetStringField(TEXT("sha256_mac"), Info.ExpectedSha256);
				double SizeVal = 0.0;
				if (Root->TryGetNumberField(TEXT("mac_size"), SizeVal)) { Info.ExpectedSizeBytes = static_cast<int64>(SizeVal); }
#else
				Root->TryGetStringField(TEXT("win64_url"), Info.DownloadUrl);
				Root->TryGetStringField(TEXT("sha256_win64"), Info.ExpectedSha256);
				double SizeVal = 0.0;
				if (Root->TryGetNumberField(TEXT("win64_size"), SizeVal)) { Info.ExpectedSizeBytes = static_cast<int64>(SizeVal); }
#endif
				if (Info.TagName.IsEmpty() && !Info.Version.IsEmpty())
				{
					Info.TagName = FString::Printf(TEXT("v%s"), *Info.Version);
				}
				if (Info.ReleasePageUrl.IsEmpty())
				{
					Info.ReleasePageUrl = FString::Printf(TEXT("https://github.com/%s/releases/latest"), *Self->GitHubRepo);
				}

				if (Info.IsValid())
				{
					UE_LOG(LogKWOta, Log, TEXT("OTA manifest found version v%s (%s)"), *Info.Version, *Info.DownloadUrl);
					Self->ConsiderCandidateRelease(Info);
				}
			}
		}
		else
		{
			const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
			UE_LOG(LogKWOta, Verbose, TEXT("OTA manifest request returned HTTP %d"), Code);
		}

		Self->PendingCheckRequests = FMath::Max(0, Self->PendingCheckRequests - 1);
		Self->FinishCheckIfDone();
	});

	ManifestRequest = Req;
	Req->ProcessRequest();
}

void UKWOtaUpdateSubsystem::FetchLatestGitHubRelease()
{
	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();

	// Query recent releases so Wasm-only website releases (*-wasm) never block desktop Windows/Mac updates
	const FString Url = FString::Printf(TEXT("https://api.github.com/repos/%s/releases?per_page=10"), *GitHubRepo);
	Req->SetURL(Url);
	Req->SetVerb(TEXT("GET"));
	Req->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("KachiWars-OTA/%s"), *CurrentVersion));
	Req->SetHeader(TEXT("Accept"), TEXT("application/vnd.github+json"));
	Req->SetTimeout(12.f);

	TWeakObjectPtr<UKWOtaUpdateSubsystem> WeakThis(this);
	Req->OnProcessRequestComplete().BindLambda([WeakThis](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		UKWOtaUpdateSubsystem* Self = WeakThis.Get();
		if (!Self) { return; }
		Self->ReleaseApiRequest.Reset();

		if (bSucceeded && Response.IsValid() && Response->GetResponseCode() == 200)
		{
			Self->SuccessfulCheckResponses++;
			TArray<TSharedPtr<FJsonValue>> Releases;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, Releases))
			{
				for (const TSharedPtr<FJsonValue>& RelVal : Releases)
				{
					const TSharedPtr<FJsonObject> Root = RelVal.IsValid() ? RelVal->AsObject() : nullptr;
					if (!Root.IsValid()) { continue; }

					bool bDraft = false, bPre = false;
					Root->TryGetBoolField(TEXT("draft"), bDraft);
					Root->TryGetBoolField(TEXT("prerelease"), bPre);
					if (bDraft || bPre) { continue; }

					FKWOtaReleaseInfo Info;
					Root->TryGetStringField(TEXT("tag_name"), Info.TagName);
					// Don't filter on the tag: "-wasm" releases can also carry the desktop build
					// (v1.3.1-wasm ships KachiWars_Win64_UE59.zip). A release only counts when it has
					// a desktop asset (see bExcluded below); Wasm-only releases yield no DownloadUrl.

					Info.Version = Info.TagName;
					if (Info.Version.StartsWith(TEXT("v"), ESearchCase::IgnoreCase))
					{
						Info.Version.RightChopInline(1);
					}
					// "1.3.1-wasm" -> "1.3.1": the suffix names the release line, not a newer version
					int32 SuffixIdx = INDEX_NONE;
					if (Info.Version.FindChar(TEXT('-'), SuffixIdx))
					{
						Info.Version.LeftInline(SuffixIdx);
					}
					Root->TryGetStringField(TEXT("body"), Info.ReleaseNotes);
					Root->TryGetStringField(TEXT("html_url"), Info.ReleasePageUrl);

					// Keep first concise line for HUD preview
					FString FirstLine;
					if (Info.ReleaseNotes.Split(TEXT("\n"), &FirstLine, nullptr))
					{
						Info.ReleaseNotes = FirstLine.TrimStartAndEnd();
					}
					Info.ReleaseNotes.RemoveFromStart(TEXT("# "));
					Info.ReleaseNotes.RemoveFromStart(TEXT("## "));

					const TArray<TSharedPtr<FJsonValue>>* Assets = nullptr;
					if (Root->TryGetArrayField(TEXT("assets"), Assets) && Assets)
					{
#if PLATFORM_MAC
						const FString TargetAsset = Self->MacAssetName;
						const FString FallbackExt = TEXT(".dmg");
#else
						const FString TargetAsset = Self->Win64AssetName;
						const FString FallbackExt = TEXT(".zip");
#endif
						for (const TSharedPtr<FJsonValue>& Val : *Assets)
						{
							const TSharedPtr<FJsonObject> AssetObj = Val.IsValid() ? Val->AsObject() : nullptr;
							if (!AssetObj.IsValid()) { continue; }
							FString AssetName;
							AssetObj->TryGetStringField(TEXT("name"), AssetName);

							const bool bExactMatch = AssetName.Equals(TargetAsset, ESearchCase::IgnoreCase);
							const bool bExcluded = AssetName.Contains(TEXT("Project"), ESearchCase::IgnoreCase)
								|| AssetName.Contains(TEXT("Wasm"), ESearchCase::IgnoreCase)
								|| AssetName.Contains(TEXT("Linux"), ESearchCase::IgnoreCase)
								|| AssetName.Contains(TEXT("Server"), ESearchCase::IgnoreCase)
								|| AssetName.Contains(TEXT("Dedicated"), ESearchCase::IgnoreCase);
							const bool bFallbackMatch = Info.DownloadUrl.IsEmpty() &&
								!bExcluded &&
								AssetName.EndsWith(FallbackExt, ESearchCase::IgnoreCase);

							if (bExactMatch || bFallbackMatch)
							{
								AssetObj->TryGetStringField(TEXT("browser_download_url"), Info.DownloadUrl);
								double SizeVal = 0.0;
								if (AssetObj->TryGetNumberField(TEXT("size"), SizeVal))
								{
									Info.ExpectedSizeBytes = static_cast<int64>(SizeVal);
								}
								if (bExactMatch) { break; }
							}
						}
					}

					if (Info.IsValid())
					{
						UE_LOG(LogKWOta, Log, TEXT("OTA GitHub Release found desktop version v%s (%s)"), *Info.Version, *Info.DownloadUrl);
						Self->ConsiderCandidateRelease(Info);
						break;
					}
				}
			}
		}
		else
		{
			const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
			UE_LOG(LogKWOta, Verbose, TEXT("OTA GitHub releases API returned HTTP %d"), Code);
		}

		Self->PendingCheckRequests = FMath::Max(0, Self->PendingCheckRequests - 1);
		Self->FinishCheckIfDone();
	});

	ReleaseApiRequest = Req;
	Req->ProcessRequest();
}

void UKWOtaUpdateSubsystem::ConsiderCandidateRelease(const FKWOtaReleaseInfo& Candidate)
{
	if (!Candidate.IsValid()) { return; }
	// Never install a browser or server package on a desktop client. Check the asset's file name only:
	// the URL path also holds the tag, and tags like "v1.3.1-wasm" can carry the desktop build.
	{
		FString AssetFile = Candidate.DownloadUrl;
		int32 QueryIdx = INDEX_NONE;
		if (AssetFile.FindChar(TEXT('?'), QueryIdx)) { AssetFile.LeftInline(QueryIdx); }
		AssetFile = FPaths::GetCleanFilename(AssetFile);
		for (const TCHAR* Bad : { TEXT("Wasm"), TEXT("Linux"), TEXT("Server"), TEXT("Dedicated"), TEXT("Project") })
		{
			if (AssetFile.Contains(Bad, ESearchCase::IgnoreCase))
			{
				UE_LOG(LogKWOta, Log, TEXT("OTA: ignoring non-desktop asset %s (v%s)"), *AssetFile, *Candidate.Version);
				return;
			}
		}
	}

	if (!PendingBestCandidate.IsValid())
	{
		PendingBestCandidate = Candidate;
		return;
	}

	const int32 Cmp = CompareSemVer(Candidate.Version, PendingBestCandidate.Version);
	if (Cmp > 0)
	{
		PendingBestCandidate = Candidate;
	}
	else if (Cmp == 0)
	{
		// Merge richer fields (e.g. manifest provides SHA-256 while Releases API provides exact asset size)
		if (PendingBestCandidate.ExpectedSha256.IsEmpty() && !Candidate.ExpectedSha256.IsEmpty())
		{
			PendingBestCandidate.ExpectedSha256 = Candidate.ExpectedSha256;
		}
		if (PendingBestCandidate.ExpectedSizeBytes <= 0 && Candidate.ExpectedSizeBytes > 0)
		{
			PendingBestCandidate.ExpectedSizeBytes = Candidate.ExpectedSizeBytes;
		}
		if (PendingBestCandidate.ReleaseNotes.IsEmpty() && !Candidate.ReleaseNotes.IsEmpty())
		{
			PendingBestCandidate.ReleaseNotes = Candidate.ReleaseNotes;
		}
	}
}

void UKWOtaUpdateSubsystem::FinishCheckIfDone()
{
	if (PendingCheckRequests > 0)
	{
		return;
	}

	if (PendingBestCandidate.IsValid() && CompareSemVer(PendingBestCandidate.Version, CurrentVersion) > 0)
	{
		const bool bNewerThanPrevious = !LatestRelease.IsValid() ||
			CompareSemVer(PendingBestCandidate.Version, LatestRelease.Version) > 0;
		LatestRelease = PendingBestCandidate;
		if (bNewerThanPrevious)
		{
			bBannerDismissed = false;
			bUserCancelledThisVersion = false;
		}

		// Check if we already downloaded this exact version in an earlier session
		const FString CachedPath = FPaths::Combine(
			GetOtaCacheDir(),
			FString::Printf(TEXT("KachiWars_Update_v%s%s"), *SanitizeVersionForFilename(LatestRelease.Version), *GetPlatformAssetExtension()));

		FString ValErr;
		if (FPaths::FileExists(CachedPath) && ValidateDownloadedArchive(CachedPath, LatestRelease.ExpectedSizeBytes, ValErr))
		{
			DownloadedFilePath = CachedPath;
			const int64 FileSize = IFileManager::Get().FileSize(*CachedPath);
			AtomicBytesDownloaded.store(FileSize, std::memory_order_relaxed);
			AtomicTotalBytes.store(FileSize, std::memory_order_relaxed);
			State = EKWOtaState::ReadyToInstall;
			StatusText = FString::Printf(TEXT("Update v%s ready — click to install!"), *LatestRelease.Version);
			UE_LOG(LogKWOta, Log, TEXT("OTA: Reusing pre-downloaded verified package: %s"), *CachedPath);
			return;
		}

		State = EKWOtaState::UpdateAvailable;
		StatusText = FString::Printf(TEXT("New version v%s available on GitHub"), *LatestRelease.Version);

		// Auto-download in the background immediately when a newer version is pushed!
		if (bAutoDownloadUpdate && !bUserCancelledThisVersion)
		{
			StartDownload();
		}
		return;
	}

	if (SuccessfulCheckResponses > 0)
	{
		State = EKWOtaState::UpToDate;
		StatusText = FString::Printf(TEXT("v%s · UP TO DATE"), *CurrentVersion);
		UE_LOG(LogKWOta, Log, TEXT("OTA: Up to date on v%s"), *CurrentVersion);
	}
	else
	{
		// Offline or GitHub unreachable — stay quiet unless user clicked CHECK
		if (bUserInitiatedCheck)
		{
			State = EKWOtaState::Error;
			ErrorText = TEXT("Could not reach GitHub");
			StatusText = TEXT("Offline / GitHub unreachable");
		}
		else
		{
			State = EKWOtaState::Idle;
			StatusText = FString::Printf(TEXT("v%s"), *CurrentVersion);
		}
	}
}

void UKWOtaUpdateSubsystem::StartDownload()
{
#if PLATFORM_WASM
	return;
#else
	if (!LatestRelease.IsValid())
	{
		return;
	}
	if (State == EKWOtaState::Downloading || State == EKWOtaState::Installing)
	{
		return;
	}

	CancelDownload();
	bBannerDismissed = false;
	bUserCancelledThisVersion = false;
	ErrorText.Reset();

	const FString CacheDir = GetOtaCacheDir();
	const FString SafeVer = SanitizeVersionForFilename(LatestRelease.Version);
	const FString FinalPath = FPaths::Combine(CacheDir, FString::Printf(TEXT("KachiWars_Update_v%s%s"), *SafeVer, *GetPlatformAssetExtension()));
	const FString TempPath = FinalPath + TEXT(".part");

	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.DeleteFile(*TempPath);

	IFileHandle* Handle = PlatformFile.OpenWrite(*TempPath, false, false);
	if (!Handle)
	{
		State = EKWOtaState::Error;
		ErrorText = TEXT("Cannot write to Saved/OTA");
		StatusText = TEXT("Disk write failed");
		UE_LOG(LogKWOta, Error, TEXT("OTA: Failed to open temp file for writing: %s"), *TempPath);
		return;
	}

	TSharedRef<FDownloadContext, ESPMode::ThreadSafe> Ctx = MakeShared<FDownloadContext, ESPMode::ThreadSafe>();
	Ctx->TempFilePath = TempPath;
	Ctx->FinalFilePath = FinalPath;
	Ctx->FileHandle = Handle;
	Ctx->ContentLength.store(LatestRelease.ExpectedSizeBytes, std::memory_order_relaxed);
	ActiveDownloadCtx = Ctx;

	AtomicBytesDownloaded.store(0, std::memory_order_relaxed);
	AtomicTotalBytes.store(LatestRelease.ExpectedSizeBytes, std::memory_order_relaxed);

	State = EKWOtaState::Downloading;
	StatusText = FString::Printf(TEXT("Downloading v%s..."), *LatestRelease.Version);

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(LatestRelease.DownloadUrl);
	Req->SetVerb(TEXT("GET"));
	Req->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("KachiWars-OTA/%s"), *CurrentVersion));
	Req->SetHeader(TEXT("Accept"), TEXT("application/octet-stream"));
	Req->SetTimeout(0.f); // Large package download: rely on UE's activity timeout rather than short total timeout
	Req->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnHttpThread);

	TWeakObjectPtr<UKWOtaUpdateSubsystem> WeakThis(this);
	const FString TargetVersion = LatestRelease.Version;
	const int64 ExpectedSize = LatestRelease.ExpectedSizeBytes;

	// Fires ONLY on final non-3xx status (after GitHub's 302 redirect to objects.githubusercontent.com)
	Req->OnStatusCodeReceived().BindLambda([Ctx](FHttpRequestPtr Request, int32 StatusCode)
	{
		Ctx->bFinalStatus200.store(StatusCode == 200, std::memory_order_release);
		UE_LOG(LogKWOta, Log, TEXT("OTA download final HTTP status: %d"), StatusCode);
	});

	Req->OnHeaderReceived().BindLambda([WeakThis, Ctx](FHttpRequestPtr Request, const FString& HeaderName, const FString& NewHeaderValue)
	{
		if (HeaderName.Equals(TEXT("Content-Length"), ESearchCase::IgnoreCase))
		{
			const int64 Len = FCString::Atoi64(*NewHeaderValue);
			// Ignore tiny 302 redirect HTML Content-Length headers; capture final binary length
			if (Len > 0 && (Ctx->bFinalStatus200.load(std::memory_order_acquire) || Len > 4096))
			{
				Ctx->ContentLength.store(Len, std::memory_order_relaxed);
				if (UKWOtaUpdateSubsystem* Self = WeakThis.Get())
				{
					Self->AtomicTotalBytes.store(Len, std::memory_order_relaxed);
				}
			}
		}
	});

	Req->SetResponseBodyReceiveStreamDelegateV2(FHttpRequestStreamDelegateV2::CreateLambda(
		[WeakThis, Ctx](void* Ptr, int64& InOutLength)
		{
			if (Ctx->bCancelled.load(std::memory_order_acquire))
			{
				InOutLength = 0;
				return;
			}
			// Discard any 3xx redirect HTML body before final 200 OK binary stream starts
			if (!Ctx->bFinalStatus200.load(std::memory_order_acquire))
			{
				return;
			}
			if (InOutLength <= 0 || !Ptr)
			{
				return;
			}

			FScopeLock Lock(&Ctx->FileMutex);
			if (!Ctx->FileHandle || !Ctx->FileHandle->Write(static_cast<const uint8*>(Ptr), InOutLength))
			{
				Ctx->bWriteError.store(true, std::memory_order_release);
				InOutLength = 0;
				return;
			}

			const int64 TotalNow = Ctx->BytesWritten.fetch_add(InOutLength, std::memory_order_relaxed) + InOutLength;
			if (UKWOtaUpdateSubsystem* Self = WeakThis.Get())
			{
				Self->AtomicBytesDownloaded.store(TotalNow, std::memory_order_relaxed);
			}
		}));

	Req->OnProcessRequestComplete().BindLambda([WeakThis, Ctx, TargetVersion, ExpectedSize](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		// Always flush & close the file handle before touching the file on GameThread
		Ctx->CloseFile();
		const int32 HttpCode = Response.IsValid() ? Response->GetResponseCode() : 0;
		const int64 WrittenBytes = Ctx->BytesWritten.load(std::memory_order_relaxed);
		const int64 ContentLen = Ctx->ContentLength.load(std::memory_order_relaxed);
		const bool bWasCancelled = Ctx->bCancelled.load(std::memory_order_acquire);
		const bool bHadWriteErr = Ctx->bWriteError.load(std::memory_order_acquire);

		AsyncTask(ENamedThreads::GameThread, [WeakThis, Ctx, TargetVersion, ExpectedSize, bSucceeded, HttpCode, WrittenBytes, ContentLen, bWasCancelled, bHadWriteErr]()
		{
			UKWOtaUpdateSubsystem* Self = WeakThis.Get();
			if (!Self) { return; }

			if (Self->ActiveDownloadCtx == Ctx)
			{
				Self->ActiveDownloadCtx.Reset();
				Self->DownloadRequest.Reset();
			}

			IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
			if (bWasCancelled)
			{
				PF.DeleteFile(*Ctx->TempFilePath);
				return;
			}

			if (!bSucceeded || HttpCode != 200 || bHadWriteErr || WrittenBytes <= 0)
			{
				PF.DeleteFile(*Ctx->TempFilePath);
				Self->State = EKWOtaState::Error;
				Self->ErrorText = bHadWriteErr
					? TEXT("Disk write error")
					: FString::Printf(TEXT("Download failed (HTTP %d)"), HttpCode);
				Self->StatusText = Self->ErrorText;
				UE_LOG(LogKWOta, Warning, TEXT("OTA download failed: HTTP=%d Written=%lld WriteErr=%d"), HttpCode, WrittenBytes, bHadWriteErr ? 1 : 0);
				return;
			}

			const int64 CheckSize = ContentLen > 0 ? ContentLen : ExpectedSize;
			FString ValErr;
			if (!Self->ValidateDownloadedArchive(Ctx->TempFilePath, CheckSize, ValErr))
			{
				PF.DeleteFile(*Ctx->TempFilePath);
				Self->State = EKWOtaState::Error;
				Self->ErrorText = ValErr;
				Self->StatusText = ValErr;
				UE_LOG(LogKWOta, Warning, TEXT("OTA download validation failed: %s"), *ValErr);
				return;
			}

			PF.DeleteFile(*Ctx->FinalFilePath);
			if (!PF.MoveFile(*Ctx->FinalFilePath, *Ctx->TempFilePath))
			{
				PF.DeleteFile(*Ctx->TempFilePath);
				Self->State = EKWOtaState::Error;
				Self->ErrorText = TEXT("Failed to finalize update file");
				Self->StatusText = Self->ErrorText;
				return;
			}

			Self->DownloadedFilePath = Ctx->FinalFilePath;
			Self->AtomicBytesDownloaded.store(WrittenBytes, std::memory_order_relaxed);
			Self->AtomicTotalBytes.store(WrittenBytes, std::memory_order_relaxed);
			Self->State = EKWOtaState::ReadyToInstall;
			Self->StatusText = FString::Printf(TEXT("Update v%s ready — click to install!"), *TargetVersion);
			UE_LOG(LogKWOta, Log, TEXT("OTA download complete & verified: %s (%lld bytes)"), *Ctx->FinalFilePath, WrittenBytes);
		});
	});

	DownloadRequest = Req;
	UE_LOG(LogKWOta, Log, TEXT("OTA starting streaming download: %s -> %s"), *LatestRelease.DownloadUrl, *TempPath);
	Req->ProcessRequest();
#endif
}

void UKWOtaUpdateSubsystem::CancelDownload()
{
	if (ActiveDownloadCtx.IsValid())
	{
		ActiveDownloadCtx->bCancelled.store(true, std::memory_order_release);
	}
	if (DownloadRequest.IsValid())
	{
		DownloadRequest->CancelRequest();
		DownloadRequest.Reset();
	}
	if (ActiveDownloadCtx.IsValid())
	{
		ActiveDownloadCtx->CloseFile();
		FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*ActiveDownloadCtx->TempFilePath);
		ActiveDownloadCtx.Reset();
	}

	if (State == EKWOtaState::Downloading)
	{
		bUserCancelledThisVersion = true;
		State = LatestRelease.IsValid() ? EKWOtaState::UpdateAvailable : EKWOtaState::Idle;
		StatusText = LatestRelease.IsValid()
			? FString::Printf(TEXT("Update v%s paused"), *LatestRelease.Version)
			: FString::Printf(TEXT("v%s"), *CurrentVersion);
	}
}

bool UKWOtaUpdateSubsystem::ValidateDownloadedArchive(const FString& FilePath, int64 ExpectedSize, FString& OutError) const
{
	const int64 DiskSize = IFileManager::Get().FileSize(*FilePath);
	if (DiskSize <= 0)
	{
		OutError = TEXT("Downloaded file is empty");
		return false;
	}
	if (ExpectedSize > 0 && DiskSize != ExpectedSize)
	{
		OutError = FString::Printf(TEXT("Incomplete download (%lld / %lld bytes)"), DiskSize, ExpectedSize);
		return false;
	}

#if PLATFORM_WINDOWS
	// Verify ZIP local file header magic bytes (PK\x03\x04) so HTML error pages are never extracted
	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*FilePath));
	if (!Reader.IsValid() || Reader->TotalSize() < 4)
	{
		OutError = TEXT("Cannot read downloaded ZIP");
		return false;
	}
	uint8 Magic[4] = { 0, 0, 0, 0 };
	Reader->Serialize(Magic, 4);
	if (Magic[0] != 0x50 || Magic[1] != 0x4B || Magic[2] != 0x03 || Magic[3] != 0x04)
	{
		OutError = TEXT("Downloaded file is not a valid ZIP archive");
		return false;
	}
#endif

	return true;
}

bool UKWOtaUpdateSubsystem::LaunchWindowsUpdaterScript(const FString& ZipPath, const FString& InstallDir, const FString& ExpectedSha256, FString& OutError) const
{
#if PLATFORM_WINDOWS
	const FString ScriptPath = FPaths::Combine(GetOtaCacheDir(), TEXT("apply_ota_update.ps1"));
	const uint32 Pid = FPlatformProcess::GetCurrentProcessId();
	const FString StageDir = FPaths::Combine(GetOtaCacheDir(), TEXT("stage"));
	const FString ExePath = FPaths::Combine(InstallDir, TEXT("KachiWars.exe"));

	FString Script;
	Script += TEXT("param()\r\n");
	Script += TEXT("$ErrorActionPreference = 'Stop'\r\n");
	Script += FString::Printf(TEXT("$GamePid = %u\r\n"), Pid);
	Script += FString::Printf(TEXT("$ZipPath = '%s'\r\n"), *EscapeForPowerShellSingleQuoted(ZipPath));
	Script += FString::Printf(TEXT("$InstallDir = '%s'\r\n"), *EscapeForPowerShellSingleQuoted(InstallDir));
	Script += FString::Printf(TEXT("$StageDir = '%s'\r\n"), *EscapeForPowerShellSingleQuoted(StageDir));
	Script += FString::Printf(TEXT("$ExePath = '%s'\r\n"), *EscapeForPowerShellSingleQuoted(ExePath));
	Script += FString::Printf(TEXT("$ExpectedSha256 = '%s'\r\n"), *EscapeForPowerShellSingleQuoted(ExpectedSha256.TrimStartAndEnd().ToLower()));
	Script += FString::Printf(TEXT("$LogPath = '%s'\r\n"), *EscapeForPowerShellSingleQuoted(FPaths::Combine(GetOtaCacheDir(), TEXT("apply_ota_update.log"))));
	Script += TEXT("try { Start-Transcript -LiteralPath $LogPath -Force | Out-Null } catch {}\r\n");
	// Any failure: say what went wrong, keep the window open for a moment, and reopen the game instead of leaving
	// the player with nothing on screen.
	Script += TEXT("trap {\r\n");
	Script += TEXT("  Write-Host \"Update failed: $_\" -ForegroundColor Red\r\n");
	Script += TEXT("  Write-Host \"Details: $LogPath\"\r\n");
	Script += TEXT("  try { Stop-Transcript | Out-Null } catch {}\r\n");
	Script += TEXT("  Start-Sleep -Seconds 15\r\n");
	Script += TEXT("  if (Test-Path -LiteralPath $ExePath) { Start-Process -FilePath $ExePath -WorkingDirectory $InstallDir }\r\n");
	Script += TEXT("  exit 1\r\n");
	Script += TEXT("}\r\n");
	Script += TEXT("Write-Host '=== Kachi Wars OTA Updater ===' -ForegroundColor Cyan\r\n");
	Script += TEXT("try {\r\n");
	Script += TEXT("  $Probe = Join-Path $InstallDir '.kw_ota_write_test'\r\n");
	Script += TEXT("  Set-Content -LiteralPath $Probe -Value 'ok' -ErrorAction Stop\r\n");
	Script += TEXT("  Remove-Item -LiteralPath $Probe -Force -ErrorAction SilentlyContinue\r\n");
	Script += TEXT("} catch {\r\n");
	Script += TEXT("  Write-Host 'Requesting Administrator permission to update install folder...' -ForegroundColor Yellow\r\n");
	Script += TEXT("  Start-Process powershell.exe -Verb RunAs -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File',$PSCommandPath)\r\n");
	Script += TEXT("  exit 0\r\n");
	Script += TEXT("}\r\n");
	Script += TEXT("if ($ExpectedSha256 -ne '') {\r\n");
	Script += TEXT("  Write-Host 'Verifying SHA-256 checksum...'\r\n");
	Script += TEXT("  $Actual = (Get-FileHash -LiteralPath $ZipPath -Algorithm SHA256).Hash.ToLower()\r\n");
	Script += TEXT("  if ($Actual -ne $ExpectedSha256) {\r\n");
	Script += TEXT("    Write-Host \"SHA-256 mismatch! Expected=$ExpectedSha256 Actual=$Actual\" -ForegroundColor Red\r\n");
	Script += TEXT("    throw 'The downloaded update is damaged (checksum mismatch). Download it again from the menu.'\r\n");
	Script += TEXT("  }\r\n");
	Script += TEXT("}\r\n");
	Script += TEXT("Write-Host 'Waiting for Kachi Wars to close...'\r\n");
	Script += TEXT("for ($i = 0; $i -lt 50; $i++) {\r\n");
	Script += TEXT("  if (-not (Get-Process -Id $GamePid -ErrorAction SilentlyContinue)) { break }\r\n");
	Script += TEXT("  Start-Sleep -Milliseconds 500\r\n");
	Script += TEXT("}\r\n");
	Script += TEXT("Start-Sleep -Milliseconds 600\r\n");
	Script += TEXT("if (Test-Path -LiteralPath $StageDir) { Remove-Item -LiteralPath $StageDir -Recurse -Force }\r\n");
	Script += TEXT("New-Item -ItemType Directory -Path $StageDir -Force | Out-Null\r\n");
	Script += TEXT("Write-Host 'Extracting update package...'\r\n");
	Script += TEXT("Add-Type -AssemblyName System.IO.Compression.FileSystem\r\n");
	Script += TEXT("[System.IO.Compression.ZipFile]::ExtractToDirectory($ZipPath, $StageDir)\r\n");
	Script += TEXT("$SourceRoot = $StageDir\r\n");
	Script += TEXT("$TopDirs = @(Get-ChildItem -LiteralPath $StageDir -Directory)\r\n");
	Script += TEXT("$TopFiles = @(Get-ChildItem -LiteralPath $StageDir -File)\r\n");
	Script += TEXT("if ($TopFiles.Count -eq 0 -and $TopDirs.Count -eq 1) { $SourceRoot = $TopDirs[0].FullName }\r\n");
	Script += TEXT("Write-Host \"Installing update into $InstallDir ...\" -ForegroundColor Yellow\r\n");
	Script += TEXT("$SrcFiles = Get-ChildItem -LiteralPath $SourceRoot -Recurse -File\r\n");
	Script += TEXT("foreach ($F in $SrcFiles) {\r\n");
	Script += TEXT("  $Rel = $F.FullName.Substring($SourceRoot.Length + 1)\r\n");
	Script += TEXT("  if ($Rel -like 'KachiWarsUE\\Saved\\*') { continue }\r\n");
	Script += TEXT("  $Dest = Join-Path $InstallDir $Rel\r\n");
	Script += TEXT("  $DestDir = Split-Path -Parent $Dest\r\n");
	Script += TEXT("  if (-not (Test-Path -LiteralPath $DestDir)) { New-Item -ItemType Directory -Path $DestDir -Force | Out-Null }\r\n");
	Script += TEXT("  Copy-Item -LiteralPath $F.FullName -Destination $Dest -Force\r\n");
	Script += TEXT("}\r\n");
	Script += TEXT("Remove-Item -LiteralPath $StageDir -Recurse -Force -ErrorAction SilentlyContinue\r\n");
	Script += TEXT("Remove-Item -LiteralPath $ZipPath -Force -ErrorAction SilentlyContinue\r\n");
	Script += TEXT("Write-Host 'Update installed! Relaunching Kachi Wars...' -ForegroundColor Green\r\n");
	Script += TEXT("try { Stop-Transcript | Out-Null } catch {}\r\n");
	Script += TEXT("if (Test-Path -LiteralPath $ExePath) { Start-Process -FilePath $ExePath -WorkingDirectory $InstallDir }\r\n");

	if (!FFileHelper::SaveStringToFile(Script, *ScriptPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError = TEXT("Could not write updater script");
		return false;
	}

	const FString Params = FString::Printf(TEXT("-NoProfile -ExecutionPolicy Bypass -File \"%s\""), *ScriptPath);
	// Not detached: DETACHED_PROCESS starts powershell.exe with no console and it exits before running a single
	// line, so the game closed and nothing was installed (every Windows release up to v1.3.30). The game has no
	// console of its own, so Windows gives the updater a new console window that shows its progress.
	FProcHandle Proc = FPlatformProcess::CreateProc(
		TEXT("powershell.exe"), *Params,
		/*bLaunchDetached=*/false,
		/*bLaunchHidden=*/false,
		/*bLaunchReallyHidden=*/false,
		nullptr, 0, *GetOtaCacheDir(), nullptr);

	if (!Proc.IsValid())
	{
		OutError = TEXT("Failed to start PowerShell updater");
		return false;
	}
	return true;
#else
	OutError = TEXT("Not Windows");
	return false;
#endif
}

bool UKWOtaUpdateSubsystem::LaunchMacUpdaterScript(const FString& DmgPath, const FString& AppBundlePath, const FString& ExpectedSha256, FString& OutError) const
{
#if PLATFORM_MAC
	const FString ScriptPath = FPaths::Combine(GetOtaCacheDir(), TEXT("apply_ota_update.sh"));
	const uint32 Pid = FPlatformProcess::GetCurrentProcessId();
	const FString MountPoint = FPaths::Combine(GetOtaCacheDir(), TEXT("mnt_ota"));

	FString Script;
	Script += TEXT("#!/usr/bin/env bash\nset -euo pipefail\n");
	Script += FString::Printf(TEXT("GAME_PID=%u\n"), Pid);
	Script += FString::Printf(TEXT("DMG_PATH='%s'\n"), *EscapeForPosixSingleQuoted(DmgPath));
	Script += FString::Printf(TEXT("APP_PATH='%s'\n"), *EscapeForPosixSingleQuoted(AppBundlePath));
	Script += FString::Printf(TEXT("MNT_DIR='%s'\n"), *EscapeForPosixSingleQuoted(MountPoint));
	Script += FString::Printf(TEXT("EXPECTED_SHA='%s'\n"), *EscapeForPosixSingleQuoted(ExpectedSha256.TrimStartAndEnd().ToLower()));
	Script += TEXT("if [ -n \"$EXPECTED_SHA\" ]; then\n");
	Script += TEXT("  ACTUAL_SHA=$(shasum -a 256 \"$DMG_PATH\" | awk '{print tolower($1)}')\n");
	Script += TEXT("  if [ \"$ACTUAL_SHA\" != \"$EXPECTED_SHA\" ]; then exit 1; fi\n");
	Script += TEXT("fi\n");
	Script += TEXT("for i in $(seq 1 50); do\n");
	Script += TEXT("  if ! kill -0 \"$GAME_PID\" 2>/dev/null; then break; fi\n");
	Script += TEXT("  sleep 0.5\n");
	Script += TEXT("done\n");
	Script += TEXT("mkdir -p \"$MNT_DIR\"\n");
	Script += TEXT("hdiutil detach \"$MNT_DIR\" -force >/dev/null 2>&1 || true\n");
	Script += TEXT("hdiutil attach \"$DMG_PATH\" -nobrowse -quiet -mountpoint \"$MNT_DIR\"\n");
	Script += TEXT("NEW_APP=$(find \"$MNT_DIR\" -maxdepth 2 -name '*.app' -type d | head -n 1)\n");
	Script += TEXT("if [ -n \"$NEW_APP\" ] && [ -w \"$(dirname \"$APP_PATH\")\" ]; then\n");
	Script += TEXT("  rm -rf \"${APP_PATH}.old\"\n");
	Script += TEXT("  mv \"$APP_PATH\" \"${APP_PATH}.old\" || true\n");
	Script += TEXT("  ditto \"$NEW_APP\" \"$APP_PATH\"\n");
	Script += TEXT("  xattr -cr \"$APP_PATH\" 2>/dev/null || true\n");
	Script += TEXT("  rm -rf \"${APP_PATH}.old\"\n");
	Script += TEXT("  hdiutil detach \"$MNT_DIR\" -force >/dev/null 2>&1 || true\n");
	Script += TEXT("  rm -f \"$DMG_PATH\"\n");
	Script += TEXT("  open -n \"$APP_PATH\"\n");
	Script += TEXT("else\n");
	Script += TEXT("  hdiutil detach \"$MNT_DIR\" -force >/dev/null 2>&1 || true\n");
	Script += TEXT("  open \"$DMG_PATH\"\n");
	Script += TEXT("fi\n");

	if (!FFileHelper::SaveStringToFile(Script, *ScriptPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError = TEXT("Could not write macOS updater script");
		return false;
	}

	const FString Params = FString::Printf(TEXT("\"%s\""), *ScriptPath);
	FProcHandle Proc = FPlatformProcess::CreateProc(
		TEXT("/bin/bash"), *Params,
		/*bLaunchDetached=*/true,
		/*bLaunchHidden=*/true,
		/*bLaunchReallyHidden=*/true,
		nullptr, 0, *GetOtaCacheDir(), nullptr);

	if (!Proc.IsValid())
	{
		OutError = TEXT("Failed to launch macOS updater");
		return false;
	}
	return true;
#else
	OutError = TEXT("Not macOS");
	return false;
#endif
}

bool UKWOtaUpdateSubsystem::InstallUpdateAndRestart()
{
#if PLATFORM_WASM
	return false;
#else
	if (State != EKWOtaState::ReadyToInstall || DownloadedFilePath.IsEmpty() || !FPaths::FileExists(DownloadedFilePath))
	{
		return false;
	}

	const FString InstallRoot = ResolveInstallRootDir();
	if (InstallRoot.IsEmpty())
	{
		// Editor or non-packaged build: open downloaded OTA folder or release URL safely
		FPlatformProcess::ExploreFolder(*GetOtaCacheDir());
		StatusText = TEXT("Editor build — opened Saved/OTA folder");
		return true;
	}

	State = EKWOtaState::Installing;
	StatusText = FString::Printf(TEXT("Installing v%s & restarting..."), *LatestRelease.Version);

	FString Err;
	bool bStarted = false;
#if PLATFORM_WINDOWS
	bStarted = LaunchWindowsUpdaterScript(DownloadedFilePath, InstallRoot, LatestRelease.ExpectedSha256, Err);
#elif PLATFORM_MAC
	bStarted = LaunchMacUpdaterScript(DownloadedFilePath, InstallRoot, LatestRelease.ExpectedSha256, Err);
#else
	Err = TEXT("Unsupported platform");
#endif

	if (!bStarted)
	{
		State = EKWOtaState::Error;
		ErrorText = Err;
		StatusText = Err;
		UE_LOG(LogKWOta, Error, TEXT("OTA install launch failed: %s"), *Err);
		return false;
	}

	UE_LOG(LogKWOta, Log, TEXT("OTA updater launched for %s — exiting game cleanly for atomic swap..."), *InstallRoot);
	FPlatformMisc::RequestExit(false);
	return true;
#endif
}
