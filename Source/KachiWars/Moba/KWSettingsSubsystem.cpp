#include "KWSettingsSubsystem.h"
#include "KachiWars.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Scalability.h"
#include "Containers/Ticker.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/WindowsHWrapper.h"
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	const TCHAR* SettingsSection = TEXT("/Script/KachiWars.KWUserSettings");

	const FIntPoint GResolutions[4] = {
		FIntPoint(1200, 900),
		FIntPoint(1600, 900),
		FIntPoint(1920, 1080),
		FIntPoint(2560, 1440)
	};

	const float GFrameLimits[4] = { 60.f, 120.f, 144.f, 0.f };
}

void FKWUserSettingsData::ResetToDefaults()
{
	SkillKeys[0] = EKeys::Q;
	SkillKeys[1] = EKeys::W;
	SkillKeys[2] = EKeys::E;
	SkillKeys[3] = EKeys::D;
	SkillKeys[4] = EKeys::R;
	SkillKeys[5] = EKeys::F;
	for (int32 I = 0; I < 6; ++I)
	{
		bSkillQuickCast[I] = true;
	}

	FlashKey = EKeys::V;   // Space centres the camera on your hero and selects it (see RebuildInputMappings)
	bFlashQuickCast = true;
	GuardKey = EKeys::G;
	RecallKey = EKeys::B;

	ItemKeys[0] = EKeys::One;
	ItemKeys[1] = EKeys::Two;
	ItemKeys[2] = EKeys::Three;
	ItemKeys[3] = EKeys::Four;
	ItemKeys[4] = EKeys::Five;
	ItemKeys[5] = EKeys::Six;
	for (int32 I = 0; I < 6; ++I)
	{
		bItemQuickCast[I] = true;
	}

	CenterHeroKey = EKeys::F1;
	SelectAlly1Key = EKeys::F2;
	SelectAlly2Key = EKeys::F3;
	CameraLockKey = EKeys::Y;
	AttackMoveKey = EKeys::A;
	StopKey = EKeys::S;
	ShopKey = EKeys::N;
	ScoreboardKey = EKeys::Tab;
	TargetHeroesOnlyKey = EKeys::Tilde;
	PingKey = EKeys::H;

	bQuickCastWithIndicator = true;

	MouseCameraSpeed = 50;
	KeyboardCameraSpeed = 50;
	bMoveCameraOnRevive = true;
	bEnableSmoothCamera = true;
	bMouseDragScroll = true;
	bEdgePanEnabled = true;
	CameraLockMode = EKWCameraLockMode::PerSideOffset;

	bAutoAttack = true;
	bShowTurretRange = true;
	bAttackMoveOnCursor = true;
	bTargetHeroesOnlyToggle = false;
	bLockMouseToViewport = true;

	WindowMode = 0;
	ResolutionIndex = 1;
	QualityLevel = 2;
	bVSync = false;
	FrameRateIndex = 1;

	MasterVolume = 80;
	SfxVolume = 80;
	MusicVolume = 70;
	UiVolume = 80;
	bMuteAll = false;
	bBattleRockMusic = true;

	bShowDamagePopups = true;
	bShowOverheadBars = true;
	bShowTooltips = true;
	bShowMinimap = true;
	HudScale = 100;
	WebCursorSpeed = 100;
}

void FKWUserSettingsData::SetQuickCastAll(bool bQuickCast)
{
	for (int32 I = 0; I < 6; ++I)
	{
		bSkillQuickCast[I] = bQuickCast;
		bItemQuickCast[I] = bQuickCast;
	}
	bFlashQuickCast = bQuickCast;
}

bool FKWUserSettingsData::IsQuickCastForSlot(EKWSkillSlot Slot) const
{
	const int32 Idx = KWSkillIndex(Slot);
	if (Idx != INDEX_NONE && Idx < 6)
	{
		return bSkillQuickCast[Idx];
	}
	if (Slot == EKWSkillSlot::FlashStep)
	{
		return bFlashQuickCast;
	}
	return true;
}

FKey FKWUserSettingsData::GetKeyForSlot(EKWSkillSlot Slot) const
{
	switch (Slot)
	{
	case EKWSkillSlot::Q: return SkillKeys[0];
	case EKWSkillSlot::W: return SkillKeys[1];
	case EKWSkillSlot::E: return SkillKeys[2];
	case EKWSkillSlot::D: return SkillKeys[3];
	case EKWSkillSlot::R: return SkillKeys[4];
	case EKWSkillSlot::F: return SkillKeys[5];
	case EKWSkillSlot::FlashStep: return FlashKey;
	case EKWSkillSlot::Guard: return GuardKey;
	case EKWSkillSlot::Recall: return RecallKey;
	default: return EKeys::Invalid;
	}
}

FString FKWUserSettingsData::KeyShortLabel(const FKey& Key)
{
	if (!Key.IsValid())
	{
		return TEXT("-");
	}
	if (Key == EKeys::SpaceBar) return TEXT("SPACE");
	if (Key == EKeys::Tab) return TEXT("TAB");
	if (Key == EKeys::Tilde) return TEXT("~");
	if (Key == EKeys::One) return TEXT("1");
	if (Key == EKeys::Two) return TEXT("2");
	if (Key == EKeys::Three) return TEXT("3");
	if (Key == EKeys::Four) return TEXT("4");
	if (Key == EKeys::Five) return TEXT("5");
	if (Key == EKeys::Six) return TEXT("6");
	if (Key == EKeys::Seven) return TEXT("7");
	if (Key == EKeys::Eight) return TEXT("8");
	if (Key == EKeys::Nine) return TEXT("9");
	if (Key == EKeys::Zero) return TEXT("0");
	if (Key == EKeys::LeftShift) return TEXT("LSHFT");
	if (Key == EKeys::RightShift) return TEXT("RSHFT");
	if (Key == EKeys::LeftControl) return TEXT("LCTRL");
	if (Key == EKeys::RightControl) return TEXT("RCTRL");
	if (Key == EKeys::LeftAlt) return TEXT("LALT");
	if (Key == EKeys::RightAlt) return TEXT("RALT");
	if (Key == EKeys::ThumbMouseButton) return TEXT("MB4");
	if (Key == EKeys::ThumbMouseButton2) return TEXT("MB5");
	FString S = Key.GetDisplayName(false).ToString().ToUpper();
	if (S.Len() > 6)
	{
		S = S.Left(6);
	}
	return S;
}

UKWSettingsSubsystem* UKWSettingsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UKWSettingsSubsystem>() : nullptr;
}

void UKWSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Data.ResetToDefaults();
	LoadFromDisk();
	ApplyAudioSettings();
	// Until now the saved Quality / FPS cap only took effect after Options > Apply, so every launch ran at the
	// engine's own default (Epic, uncapped) on PC and at the device profile on the web.
	if (CanApplyVideo())
	{
		// On the first engine tick: before the engine finishes initializing, UGameUserSettings ignores scalability changes.
		TWeakObjectPtr<UKWSettingsSubsystem> WeakThis(this);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
		{
			UKWSettingsSubsystem* Self = WeakThis.Get();
			if (!Self || !GEngine)
			{
				return false;
			}
			if (!GEngine->IsInitialized())
			{
				return true;	// try again next tick
			}
			if (!Self->bHasSavedVideo)
			{
				Self->AutoDetectVideoSettings();
			}
			Self->ApplyStartupVideoSettings();
			return false;
		}));
	}
}

bool UKWSettingsSubsystem::CanApplyVideo()
{
	const TCHAR* Cmd = FCommandLine::Get();
	return GEngine && FApp::CanEverRender() && !IsRunningDedicatedServer() && !IsRunningCommandlet()
		&& !FParse::Param(Cmd, TEXT("KWDedicatedServer")) && !FParse::Param(Cmd, TEXT("nullrhi"))
		// screenshot / perf automation keeps the engine settings it was started with
		&& !FString(Cmd).Contains(TEXT("KWAutoShot"), ESearchCase::IgnoreCase);
}

namespace
{
	/** Refresh rate of the main display in Hz (60 when it cannot be read). */
	int32 GetDisplayRefreshHz()
	{
#if PLATFORM_WINDOWS
		DEVMODEW Mode = {};
		Mode.dmSize = sizeof(Mode);
		if (::EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &Mode) && Mode.dmDisplayFrequency > 1)
		{
			return (int32)Mode.dmDisplayFrequency;
		}
#endif
		return 60;
	}
}

bool UKWSettingsSubsystem::CanRecommendVideo()
{
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	// The browser picks its tier from WasmDeviceProfiles.ini and paces frames to the screen itself.
	return false;
#else
	// Only fills in the Options draft, so screenshot automation may show it too (unlike CanApplyVideo)
	return GEngine && FApp::CanEverRender() && !IsRunningDedicatedServer() && !IsRunningCommandlet();
#endif
}

FString UKWSettingsSubsystem::RecommendVideoSettings(FKWUserSettingsData& InOut) const
{
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	return FString();
#else
	// League-style: measure the CPU and GPU once, then pick a preset the machine can hold.
	// Capped at High: Epic (Lumen + virtual shadows at full quality) stays a manual choice.
	const double Start = FPlatformTime::Seconds();
	const Scalability::FQualityLevels Bench = Scalability::BenchmarkQualityLevels(10, 1.f, 1.f);
	const int32 Level = FMath::Clamp(Bench.GetMinQualityLevel(), 0, 2);
	const int32 RefreshHz = GetDisplayRefreshHz();

	// Weaker machines run cooler and steadier at 60 than bouncing between 60 and 120 (laptops throttle under heat).
	// Never cap above the screen: frames it cannot show only add heat.
	const int32 FpsIndex = (Level <= 1 || RefreshHz < 100) ? 0 : 1;
	const int32 CapFps = (int32)GFrameLimits[FpsIndex];

	// VSync only when the cap matches the screen. Below the refresh rate (120 on a 144/165 Hz screen) VSync shows
	// frames for uneven times and adds input delay, which plays like lag; the cap alone keeps frames even there.
	const bool bVSync = FMath::Abs(RefreshHz - CapFps) <= 2;

	InOut.QualityLevel = Level;
	InOut.FrameRateIndex = FpsIndex;
	InOut.bVSync = bVSync;

	static const TCHAR* LevelNames[4] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
	UE_LOG(LogKachiWars, Display, TEXT("KWSettings: recommended quality %d, fps cap %d, vsync %d (screen %d Hz, cpu %.0f gpu %.0f, %.1fs)"),
		Level, CapFps, bVSync ? 1 : 0, RefreshHz, Bench.CPUBenchmarkResults, Bench.GPUBenchmarkResults, FPlatformTime::Seconds() - Start);
	return FString::Printf(TEXT("Picked for your PC: %s quality, %d FPS cap, VSync %s (screen %d Hz). Press OK to keep."),
		LevelNames[Level], CapFps, bVSync ? TEXT("on") : TEXT("off"), RefreshHz);
#endif
}

void UKWSettingsSubsystem::AutoDetectVideoSettings()
{
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	// The browser picks its tier from WasmDeviceProfiles.ini (desktop / Mac / mobile); keep the default.
	return;
#else
	RecommendVideoSettings(Data);
	bHasSavedVideo = true;
	SaveToDisk();
	UE_LOG(LogKachiWars, Display, TEXT("KWSettings: first launch auto-detect applied"));
#endif
}

void UKWSettingsSubsystem::ApplyStartupVideoSettings() const
{
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	// ApplyVideoSettings only touches quality groups, render scale and the frame cap in the browser.
	if (bHasSavedVideo)
	{
		ApplyVideoSettings();
	}
#else
	if (UGameUserSettings* GUS = GEngine->GetGameUserSettings())
	{
		GUS->SetOverallScalabilityLevel(FMath::Clamp(Data.QualityLevel, 0, 3));
		GUS->SetVSyncEnabled(Data.bVSync);
		GUS->SetFrameRateLimit(GFrameLimits[FMath::Clamp(Data.FrameRateIndex, 0, 3)]);
		GUS->ApplyNonResolutionSettings();
		// scalability cvars take effect at the end of the frame: report what the renderer really uses a moment later
		const int32 Quality = Data.QualityLevel;
		const float Cap = GFrameLimits[FMath::Clamp(Data.FrameRateIndex, 0, 3)];
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Quality, Cap](float)
		{
			auto CVarInt = [](const TCHAR* Name)
			{
				const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name);
				return V ? V->GetInt() : -1;
			};
			UE_LOG(LogKachiWars, Display, TEXT("KWSettings: startup video quality %d, fps cap %.0f (t.MaxFPS %d, virtual shadows %d, lumen gi %d, volumetric fog %d)"),
				Quality, Cap, CVarInt(TEXT("t.MaxFPS")), CVarInt(TEXT("r.Shadow.Virtual.Enable")), CVarInt(TEXT("r.Lumen.DiffuseIndirect.Allow")), CVarInt(TEXT("r.VolumetricFog")));
			return false;
		}), 2.f);
	}
#endif
}

FString UKWSettingsSubsystem::GetIniPath() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Config"), TEXT("KachiWarsSettings.ini"));
}

void UKWSettingsSubsystem::LoadFromDisk()
{
	const FString IniPath = GetIniPath();
	FConfigFile Cfg;
	if (!FPaths::FileExists(IniPath))
	{
		return;
	}
	Cfg.Read(IniPath);

	auto ReadKey = [&](const TCHAR* Name, FKey& Out)
	{
		FString S;
		if (Cfg.GetString(SettingsSection, Name, S) && !S.IsEmpty())
		{
			const FKey K(*S);
			if (K.IsValid())
			{
				Out = K;
			}
		}
	};
	auto ReadBool = [&](const TCHAR* Name, bool& Out)
	{
		bool B = Out;
		if (Cfg.GetBool(SettingsSection, Name, B))
		{
			Out = B;
		}
	};
	auto ReadInt = [&](const TCHAR* Name, int32& Out, int32 MinV, int32 MaxV)
	{
		int32 V = Out;
		if (Cfg.GetInt(SettingsSection, Name, V))
		{
			Out = FMath::Clamp(V, MinV, MaxV);
		}
	};

	for (int32 I = 0; I < 6; ++I)
	{
		ReadKey(*FString::Printf(TEXT("SkillKey%d"), I), Data.SkillKeys[I]);
		ReadBool(*FString::Printf(TEXT("SkillQuickCast%d"), I), Data.bSkillQuickCast[I]);
		ReadKey(*FString::Printf(TEXT("ItemKey%d"), I), Data.ItemKeys[I]);
		ReadBool(*FString::Printf(TEXT("ItemQuickCast%d"), I), Data.bItemQuickCast[I]);
	}
	ReadKey(TEXT("FlashKey"), Data.FlashKey);
	ReadBool(TEXT("FlashQuickCast"), Data.bFlashQuickCast);
	ReadKey(TEXT("GuardKey"), Data.GuardKey);
	ReadKey(TEXT("RecallKey"), Data.RecallKey);
	ReadKey(TEXT("CenterHeroKey"), Data.CenterHeroKey);
	ReadKey(TEXT("SelectAlly1Key"), Data.SelectAlly1Key);
	ReadKey(TEXT("SelectAlly2Key"), Data.SelectAlly2Key);
	ReadKey(TEXT("CameraLockKey"), Data.CameraLockKey);
	ReadKey(TEXT("AttackMoveKey"), Data.AttackMoveKey);
	ReadKey(TEXT("StopKey"), Data.StopKey);
	ReadKey(TEXT("ShopKey"), Data.ShopKey);
	ReadKey(TEXT("ScoreboardKey"), Data.ScoreboardKey);
	ReadKey(TEXT("TargetHeroesOnlyKey"), Data.TargetHeroesOnlyKey);
	ReadKey(TEXT("PingKey"), Data.PingKey);
	// Key layout 2 (v1.3.27): Space became "centre + select hero", so Flash saved on the old default Space moves to V.
	int32 KeyLayout = 1;
	Cfg.GetInt(SettingsSection, TEXT("KeyLayout"), KeyLayout);
	if (KeyLayout < 2 && Data.FlashKey == EKeys::SpaceBar)
	{
		Data.FlashKey = EKeys::V;
	}
	ReadBool(TEXT("QuickCastWithIndicator"), Data.bQuickCastWithIndicator);

	ReadInt(TEXT("MouseCameraSpeed"), Data.MouseCameraSpeed, 0, 100);
	ReadInt(TEXT("KeyboardCameraSpeed"), Data.KeyboardCameraSpeed, 0, 100);
	ReadBool(TEXT("MoveCameraOnRevive"), Data.bMoveCameraOnRevive);
	ReadBool(TEXT("EnableSmoothCamera"), Data.bEnableSmoothCamera);
	ReadBool(TEXT("MouseDragScroll"), Data.bMouseDragScroll);
	ReadBool(TEXT("EdgePanEnabled"), Data.bEdgePanEnabled);
	int32 LockMode = (int32)Data.CameraLockMode;
	ReadInt(TEXT("CameraLockMode"), LockMode, 0, 2);
	Data.CameraLockMode = (EKWCameraLockMode)LockMode;

	ReadBool(TEXT("AutoAttack"), Data.bAutoAttack);
	ReadBool(TEXT("ShowTurretRange"), Data.bShowTurretRange);
	ReadBool(TEXT("AttackMoveOnCursor"), Data.bAttackMoveOnCursor);
	ReadBool(TEXT("TargetHeroesOnlyToggle"), Data.bTargetHeroesOnlyToggle);
	ReadBool(TEXT("LockMouseToViewport"), Data.bLockMouseToViewport);

	ReadInt(TEXT("WindowMode"), Data.WindowMode, 0, 2);
	ReadInt(TEXT("ResolutionIndex"), Data.ResolutionIndex, 0, 3);
	{
		int32 SavedQuality = 0;
		bHasSavedVideo = Cfg.GetInt(SettingsSection, TEXT("QualityLevel"), SavedQuality);
	}
	ReadInt(TEXT("QualityLevel"), Data.QualityLevel, 0, 3);
	ReadBool(TEXT("VSync"), Data.bVSync);
	ReadInt(TEXT("FrameRateIndex"), Data.FrameRateIndex, 0, 3);

	ReadInt(TEXT("MasterVolume"), Data.MasterVolume, 0, 100);
	ReadInt(TEXT("SfxVolume"), Data.SfxVolume, 0, 100);
	ReadInt(TEXT("MusicVolume"), Data.MusicVolume, 0, 100);
	ReadInt(TEXT("UiVolume"), Data.UiVolume, 0, 100);
	ReadBool(TEXT("MuteAll"), Data.bMuteAll);
	ReadBool(TEXT("BattleRockMusic"), Data.bBattleRockMusic);

	ReadBool(TEXT("ShowDamagePopups"), Data.bShowDamagePopups);
	ReadBool(TEXT("ShowOverheadBars"), Data.bShowOverheadBars);
	ReadBool(TEXT("ShowTooltips"), Data.bShowTooltips);
	ReadBool(TEXT("ShowMinimap"), Data.bShowMinimap);
	ReadInt(TEXT("HudScale"), Data.HudScale, 60, 110);
	ReadInt(TEXT("WebCursorSpeed"), Data.WebCursorSpeed, 50, 150);
}

void UKWSettingsSubsystem::SaveToDisk() const
{
	FConfigFile Cfg;
	auto WriteKey = [&](const TCHAR* Name, const FKey& K)
	{
		Cfg.SetString(SettingsSection, Name, *K.GetFName().ToString());
	};
	auto WriteBool = [&](const TCHAR* Name, bool B)
	{
		Cfg.SetString(SettingsSection, Name, B ? TEXT("True") : TEXT("False"));
	};
	auto WriteInt = [&](const TCHAR* Name, int32 V)
	{
		Cfg.SetString(SettingsSection, Name, *FString::FromInt(V));
	};

	for (int32 I = 0; I < 6; ++I)
	{
		WriteKey(*FString::Printf(TEXT("SkillKey%d"), I), Data.SkillKeys[I]);
		WriteBool(*FString::Printf(TEXT("SkillQuickCast%d"), I), Data.bSkillQuickCast[I]);
		WriteKey(*FString::Printf(TEXT("ItemKey%d"), I), Data.ItemKeys[I]);
		WriteBool(*FString::Printf(TEXT("ItemQuickCast%d"), I), Data.bItemQuickCast[I]);
	}
	WriteKey(TEXT("FlashKey"), Data.FlashKey);
	WriteBool(TEXT("FlashQuickCast"), Data.bFlashQuickCast);
	WriteKey(TEXT("GuardKey"), Data.GuardKey);
	WriteKey(TEXT("RecallKey"), Data.RecallKey);
	WriteKey(TEXT("CenterHeroKey"), Data.CenterHeroKey);
	WriteKey(TEXT("SelectAlly1Key"), Data.SelectAlly1Key);
	WriteKey(TEXT("SelectAlly2Key"), Data.SelectAlly2Key);
	WriteKey(TEXT("CameraLockKey"), Data.CameraLockKey);
	WriteKey(TEXT("AttackMoveKey"), Data.AttackMoveKey);
	WriteKey(TEXT("StopKey"), Data.StopKey);
	WriteKey(TEXT("ShopKey"), Data.ShopKey);
	WriteKey(TEXT("ScoreboardKey"), Data.ScoreboardKey);
	WriteKey(TEXT("TargetHeroesOnlyKey"), Data.TargetHeroesOnlyKey);
	WriteKey(TEXT("PingKey"), Data.PingKey);
	WriteInt(TEXT("KeyLayout"), 2);
	WriteBool(TEXT("QuickCastWithIndicator"), Data.bQuickCastWithIndicator);

	WriteInt(TEXT("MouseCameraSpeed"), Data.MouseCameraSpeed);
	WriteInt(TEXT("KeyboardCameraSpeed"), Data.KeyboardCameraSpeed);
	WriteBool(TEXT("MoveCameraOnRevive"), Data.bMoveCameraOnRevive);
	WriteBool(TEXT("EnableSmoothCamera"), Data.bEnableSmoothCamera);
	WriteBool(TEXT("MouseDragScroll"), Data.bMouseDragScroll);
	WriteBool(TEXT("EdgePanEnabled"), Data.bEdgePanEnabled);
	WriteInt(TEXT("CameraLockMode"), (int32)Data.CameraLockMode);

	WriteBool(TEXT("AutoAttack"), Data.bAutoAttack);
	WriteBool(TEXT("ShowTurretRange"), Data.bShowTurretRange);
	WriteBool(TEXT("AttackMoveOnCursor"), Data.bAttackMoveOnCursor);
	WriteBool(TEXT("TargetHeroesOnlyToggle"), Data.bTargetHeroesOnlyToggle);
	WriteBool(TEXT("LockMouseToViewport"), Data.bLockMouseToViewport);

	WriteInt(TEXT("WindowMode"), Data.WindowMode);
	WriteInt(TEXT("ResolutionIndex"), Data.ResolutionIndex);
	WriteInt(TEXT("QualityLevel"), Data.QualityLevel);
	WriteBool(TEXT("VSync"), Data.bVSync);
	WriteInt(TEXT("FrameRateIndex"), Data.FrameRateIndex);

	WriteInt(TEXT("MasterVolume"), Data.MasterVolume);
	WriteInt(TEXT("SfxVolume"), Data.SfxVolume);
	WriteInt(TEXT("MusicVolume"), Data.MusicVolume);
	WriteInt(TEXT("UiVolume"), Data.UiVolume);
	WriteBool(TEXT("MuteAll"), Data.bMuteAll);
	WriteBool(TEXT("BattleRockMusic"), Data.bBattleRockMusic);

	WriteBool(TEXT("ShowDamagePopups"), Data.bShowDamagePopups);
	WriteBool(TEXT("ShowOverheadBars"), Data.bShowOverheadBars);
	WriteBool(TEXT("ShowTooltips"), Data.bShowTooltips);
	WriteBool(TEXT("ShowMinimap"), Data.bShowMinimap);
	WriteInt(TEXT("HudScale"), Data.HudScale);
	WriteInt(TEXT("WebCursorSpeed"), Data.WebCursorSpeed);

	Cfg.Dirty = true;
	Cfg.Write(GetIniPath());
}

void UKWSettingsSubsystem::ApplySettings(const FKWUserSettingsData& NewData, bool bSaveToDisk, bool bApplyVideo)
{
	const bool bVideoChanged = bApplyVideo && (
		Data.WindowMode != NewData.WindowMode ||
		Data.ResolutionIndex != NewData.ResolutionIndex ||
		Data.QualityLevel != NewData.QualityLevel ||
		Data.bVSync != NewData.bVSync ||
		Data.FrameRateIndex != NewData.FrameRateIndex);

	Data = NewData;
	ApplyAudioSettings();
	if (bVideoChanged)
	{
		ApplyVideoSettings();
	}
	if (bSaveToDisk)
	{
		SaveToDisk();
	}
	OnSettingsChanged.Broadcast(Data);
}

void UKWSettingsSubsystem::RestoreDefaults(bool bSaveToDisk)
{
	FKWUserSettingsData Def;
	Def.ResetToDefaults();
	ApplySettings(Def, bSaveToDisk, false);
}

void UKWSettingsSubsystem::ApplyAudioSettings() const
{
	const UWorld* W = GetWorld();
	if (FAudioDeviceHandle Audio = W ? W->GetAudioDevice() : FAudioDeviceHandle())
	{
		const float Vol = Data.bMuteAll ? 0.f : FMath::Clamp(Data.MasterVolume / 100.f, 0.f, 1.f);
		Audio->SetTransientPrimaryVolume(Vol);
	}
}

void UKWSettingsSubsystem::ApplyVideoSettings() const
{
	if (!GEngine)
	{
		return;
	}
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	// Browser WebGPU uses WasmDeviceProfiles.ini for resolution/DPR/FXAA/CSM/TextureQuality=3.
	// Apply individual non-texture scalability groups instead of SetOverallScalabilityLevel so
	// changing Options never downgrades TextureQuality=3 or clobbers WebGPU anti-aliasing/shadow CVars.
	if (UGameUserSettings* GUS = GEngine->GetGameUserSettings())
	{
		const int32 Q = FMath::Clamp(Data.QualityLevel, 0, 2);
		GUS->SetViewDistanceQuality(Q);
		GUS->SetShadowQuality(Q);
		GUS->SetPostProcessingQuality(Q);
		GUS->SetVisualEffectQuality(Q);
		GUS->SetFoliageQuality(Q);
		GUS->SetShadingQuality(Q);
		GUS->SetTextureQuality(3);
		// Render scale per tier: Low / Medium draw fewer pixels, the biggest single saving on integrated GPUs.
		// High keeps the device profile's own scale (100 on desktop, 85 on phones). SetByCode: the device profile outranks game settings.
		if (IConsoleVariable* Pct = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
		{
			static const float DeviceScale = Pct->GetFloat() > 0.f ? Pct->GetFloat() : 100.f;
			const float Scale = Q == 0 ? FMath::Min(DeviceScale, 70.f) : (Q == 1 ? FMath::Min(DeviceScale, 85.f) : DeviceScale);
			Pct->Set(Scale, ECVF_SetByCode);
		}
		const float Limit = GFrameLimits[FMath::Clamp(Data.FrameRateIndex, 0, 3)];
		// Unlimited (0) lets browser requestAnimationFrame pace frames cleanly to VSync with zero beat judder.
		GUS->SetFrameRateLimit(Limit > 0.f ? FMath::Min(Limit, 60.f) : 0.f);
		GUS->ApplyNonResolutionSettings();
	}
	return;
#else
	if (UGameUserSettings* GUS = GEngine->GetGameUserSettings())
	{
		const EWindowMode::Type Mode = Data.WindowMode == 2 ? EWindowMode::Fullscreen
			: (Data.WindowMode == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
		GUS->SetFullscreenMode(Mode);
		const FIntPoint Res = GResolutions[FMath::Clamp(Data.ResolutionIndex, 0, 3)];
		GUS->SetScreenResolution(Res);
		GUS->SetOverallScalabilityLevel(FMath::Clamp(Data.QualityLevel, 0, 3));
		GUS->SetVSyncEnabled(Data.bVSync);
		GUS->SetFrameRateLimit(GFrameLimits[FMath::Clamp(Data.FrameRateIndex, 0, 3)]);
		GUS->ApplySettings(false);
	}
#endif
}
