// Kachi Wars — persistent player settings (Hotkeys, Quick Cast, Camera, Gameplay, Video, Sound, Interface).
// Stored in Saved/Config/KachiWarsSettings.ini so preferences persist across sessions.
#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KWTypes.h"
#include "KWSettingsSubsystem.generated.h"

UENUM(BlueprintType)
enum class EKWCameraLockMode : uint8
{
	PerSideOffset = 0,
	FixedOffset   = 1,
	SemiLocked    = 2
};

USTRUCT(BlueprintType)
struct KACHIWARS_API FKWUserSettingsData
{
	GENERATED_BODY()

	// ---------------- Hotkeys ----------------
	// Primary 6 skills (Q, W, E, D, R, F)
	FKey SkillKeys[6];
	bool bSkillQuickCast[6];

	// Universal abilities (FlashStep/V, Guard/G, Recall/B)
	FKey FlashKey = EKeys::V;
	bool bFlashQuickCast = true;
	FKey GuardKey = EKeys::G;
	FKey RecallKey = EKeys::B;

	// 6 Item slots (1..6)
	FKey ItemKeys[6];
	bool bItemQuickCast[6];

	// Additional hotkeys
	FKey CenterHeroKey = EKeys::F1;
	FKey SelectAlly1Key = EKeys::F2;
	FKey SelectAlly2Key = EKeys::F3;
	FKey CameraLockKey = EKeys::Y;
	FKey AttackMoveKey = EKeys::A;
	FKey StopKey = EKeys::S;
	FKey ShopKey = EKeys::N;
	FKey ScoreboardKey = EKeys::Tab;
	FKey TargetHeroesOnlyKey = EKeys::Tilde;
	FKey PingKey = EKeys::H;		// hold for the ping wheel

	// Quick Cast with Indicator (hold previews reticle, release casts; false = instant cast on press)
	bool bQuickCastWithIndicator = true;

	// ---------------- Game / Camera ----------------
	int32 MouseCameraSpeed = 50;      // 0..100 (default 50)
	int32 KeyboardCameraSpeed = 50;   // 0..100 (default 50)
	bool bMoveCameraOnRevive = true;
	bool bEnableSmoothCamera = true;
	bool bMouseDragScroll = true;
	bool bEdgePanEnabled = true;
	EKWCameraLockMode CameraLockMode = EKWCameraLockMode::PerSideOffset;

	// Gameplay
	bool bAutoAttack = true;
	bool bShowTurretRange = true;
	bool bAttackMoveOnCursor = true;
	bool bTargetHeroesOnlyToggle = false;
	bool bLockMouseToViewport = true;

	// ---------------- Video ----------------
	int32 WindowMode = 0;       // 0 = Windowed, 1 = Borderless, 2 = Fullscreen
	int32 ResolutionIndex = 1;  // 0 = 1200x900, 1 = 1600x900, 2 = 1920x1080, 3 = 2560x1440
	int32 QualityLevel = 2;     // 0 = Low, 1 = Medium, 2 = High, 3 = Epic
	bool bVSync = false;
	int32 FrameRateIndex = 1;   // 0 = 60, 1 = 120, 2 = 144, 3 = Unlimited

	// ---------------- Sound ----------------
	int32 MasterVolume = 80;    // 0..100
	int32 SfxVolume = 80;       // 0..100
	int32 MusicVolume = 70;     // 0..100
	int32 UiVolume = 80;        // 0..100
	bool bMuteAll = false;
	bool bBattleRockMusic = true; // match music "PC Worth Master" ON/OFF; off = the day / night / intense tracks

	// ---------------- Interface ----------------
	bool bShowDamagePopups = true;
	bool bShowOverheadBars = true;
	bool bShowTooltips = true;
	bool bShowMinimap = true;
	int32 HudScale = 100;       // 60..110 % size of the match HUD
	int32 WebCursorSpeed = 100; // 50..150 % speed of the drawn arrow while the browser game holds the mouse (Lock Mouse)

	FKWUserSettingsData()
	{
		ResetToDefaults();
	}

	void ResetToDefaults();
	void SetQuickCastAll(bool bQuickCast);
	bool IsQuickCastForSlot(EKWSkillSlot Slot) const;
	FKey GetKeyForSlot(EKWSkillSlot Slot) const;
	static FString KeyShortLabel(const FKey& Key);
};

DECLARE_MULTICAST_DELEGATE_OneParam(FKWOnSettingsChanged, const FKWUserSettingsData&);

UCLASS()
class KACHIWARS_API UKWSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UKWSettingsSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const FKWUserSettingsData& GetData() const { return Data; }
	void ApplySettings(const FKWUserSettingsData& NewData, bool bSaveToDisk = true, bool bApplyVideo = true);
	void RestoreDefaults(bool bSaveToDisk = true);
	void LoadFromDisk();
	void SaveToDisk() const;

	/** Desktop only: measures this PC (about 1-5 s, the game pauses meanwhile) and writes the best Quality, FPS cap and
	 *  VSync for it into InOut. Returns a one-line summary for the Options screen. Nothing is applied or saved. */
	FString RecommendVideoSettings(FKWUserSettingsData& InOut) const;
	static bool CanRecommendVideo();

	FKWOnSettingsChanged OnSettingsChanged;

private:
	FString GetIniPath() const;
	void ApplyAudioSettings() const;
	void ApplyVideoSettings() const;
	/** First launch only: picks Quality + FPS cap from a short hardware benchmark (like League's auto-detected defaults). */
	void AutoDetectVideoSettings();
	/** Quality, FPS cap and VSync at startup (window size and mode stay as the engine restored them). */
	void ApplyStartupVideoSettings() const;
	static bool CanApplyVideo();

	FKWUserSettingsData Data;
	/** The settings file already holds the player's video choices. */
	bool bHasSavedVideo = false;
};
