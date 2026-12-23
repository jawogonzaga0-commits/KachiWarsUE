// Kachi Wars — in-game HUD (spec §10 / §15 item 7), PC Worth brand palette.
// AKWHUD (/Script/KachiWars.KWHUD — picked up by AKWGameMode::InitGame) owns ONE full-screen Slate leaf widget
// (SKWHudWidget) and paints everything in a single batched pass per frame (see KWHudDraw.h):
//   bottom console (portrait, HP/MP/XP, level, Q W E D R F skill slots with sweep cooldowns / rank pips / mana state,
//   Limit Break gauge, Flash/Parry/Recall chips, stat strip), inventory + gold + SHOP button, tactical minimap (arena drawn
//   from the Contracts §4 markers, unit dots, camera frustum, click/drag to move the camera), top broadcast scoreboard
//   (kills, kill limit, clock, day/night badge, team portrait strips), kill feed, announcer/toast banners (text only),
//   overhead HP/MP bars for every unit + pooled floating combat text (spec §7 colours), Tab scoreboard, N shop,
//   victory/defeat + MVP screen.
// Skill row / chips / tooltips use the owner's icon pack (/Game/KachiWars/UI/SkillIcons/Kachi, Contracts §5), with vector glyph
// fallbacks if an icon is missing. Also: boss context bar + objective chips (AKWArenaDirector), dead overlay, item tooltips,
// decluttered hero plates, popup stacking. Paint cost is logged every 10 s ("KWHUD: paint avg=...").
// All coordinates are in a 1080-unit-tall reference space; the widget geometry carries the DPI / resolution scale.
//
// Test flags (command line): -KWUIShow=scoreboard|shop|end|dead|boss|menu_lan|menu_online|menu_arena (force a panel open for screenshots), -KWUINoHud (hide HUD).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Styling/SlateBrush.h"
#include "KWTypes.h"
#include "KWSettingsSubsystem.h"
#include "UI/KWHudDraw.h"
#include "KWHUD.generated.h"

class FKWDraw;
struct FSlateFontInfo;

/** Splits Text on spaces into lines no wider than MaxWidth. */
TArray<FString> KWWrapText(FKWDraw& D, const FString& Text, const FSlateFontInfo& FontInfo, float MaxWidth);

/** Roster indices of UKWHeroData::GetClasses() of one attribute, in roster order. */
TArray<int32> KWRosterOfAttr(EKWHeroAttr Attr);
class SKWHudWidget;
class SWidget;
class UTexture2D;
class UDataTable;
class AKWUnitBase;
class AKWHeroCharacter;
class AKWGameState;
class AKWPlayerController;
class UKWItemComponent;
struct FKWItemDef;
struct FSceneViewProjectionData;

UCLASS()
class KACHIWARS_API AKWHUD : public AHUD
{
	GENERATED_BODY()

public:
	AKWHUD();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- called by SKWHudWidget ----
	void PaintHud(FKWDraw& D);
	bool IsHudVisible() const { return bShowHUD && !bHideAll; }
	bool HandleMouseDown(FVector2f RefPos, const FKey& Button, bool& bOutCapture);
	void HandleMouseMove(FVector2f RefPos);
	void HandleMouseUp();
	bool HandleMouseWheel(FVector2f RefPos, float Delta);
	bool HandleKeyChar(TCHAR Ch);
	bool HandleKeyDown(const FKey& Key);
	bool WantsKeyboardFocus() const { return (IsInMainMenu() && ((MenuModeTab == 1 && bLanIpFocused) || (MenuModeTab == 2 && (bOnlineServerFocused || bOnlineHostPassFocused || bRoomPassPromptOpen)))) || ((IsInRoomLobby() || IsInHeroSelect()) && (bLobbyChatFocused || bHeroSearchFocused)) || IsMatchChatOpen() || (IsOptionsOpen() && OptionsRebindIndex != INDEX_NONE); }

	// ---- panels ----
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void ToggleShop();
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void ToggleScoreboard();
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void TogglePause();
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void OpenOptions(int32 InitialTab = 0);
	/** Opens Options > Display & Graphics and presses "Best for my device" (kw.TestBestVideo). */
	void TestBestVideoButton() { OpenOptions(1); OptBestNote.Reset(); OptBestPendingFrames = 2; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void CloseOptions(bool bApplyChanges);
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsInMainMenu() const;
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsInRoomLobby() const;
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsInHeroSelect() const;
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsInPreMatch() const;
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsPauseMenuOpen() const { return bPauseOpen || bPauseForced; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsOptionsOpen() const { return bOptionsOpen || bOptionsForced; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsShopOpen() const { return bShopOpen; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsScoreboardOpen() const { return bScoreboardOpen || bScoreboardForced; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsSpectating() const;
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsMinimapDragging() const { return bMinimapDrag; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsEndScreenVisible() const;
	/** HUD size setting (Options > Interface) for the live match; menus keep their design size, big panels never grow past 100 %. */
	float GetHudScaleFactor() const;
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void SetScoreboardVisible(bool bVisible) { bScoreboardForced = bVisible; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") bool IsMatchChatOpen() const { return bMatchChatOpen || bMatchChatForced; }
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void OpenMatchChat(bool bStartAllChat = false);
	UFUNCTION(BlueprintCallable, Category = "KW|HUD") void CloseMatchChat(bool bClearInput = false);

	// ---- ping wheel (KWHudPaint_Ping.cpp) ----
	/** bOnMap: opened on the minimap; the wheel opens next to the cursor (kept on screen) and the slice under the cursor is chosen. */
	void OpenPingWheel(bool bOnMap = false);
	/** World point under the cursor when it is over the minimap (Z is 0). */
	bool GetMinimapSpotUnderMouse(FVector& Out) const;
	/** Test hook (kw.TestMapPing): puts the cursor on a world point of the minimap, zoomed in; returns how far the zoom moved that point (cm). */
	float DebugPointAtMinimap(const FVector& World, float ZoomSteps);
	/** Closes the wheel; returns the chosen EKWPing (centre = plain ping), or -1 if it was not open. */
	int32 ClosePingWheel();
	bool IsPingWheelOpen() const { return bPingWheelOpen; }
	void AddPing(uint8 Type, const FVector& Location, const FString& Who);
	/** Test hook (kw.PingDemo): opens the wheel with the mouse moved toward Sector (-1 = centre). */
	void DebugOpenPingWheel(int32 Sector);

protected:
	struct FPingMarker
	{
		uint8 Type = 0;
		FVector Location = FVector::ZeroVector;
		FString Who;
		double Time = 0.0;
	};
	TArray<FPingMarker> PingMarkers;
	bool bPingWheelOpen = false;
	bool bPingWheelOnMap = false;
	FVector2f PingWheelCenter = FVector2f::ZeroVector;
	/** Cursor position when the wheel opened: the pick is the mouse move from here. */
	FVector2f PingPressMouse = FVector2f::ZeroVector;
	double PingWheelTime = 0.0;
	/** Hovered choice: -1 = centre (plain ping), 0..7 = sector clockwise from the top. */
	int32 PingHoverSector() const;
	void PaintPingWheel(FKWDraw& D);
	void PaintPingMarkers(FKWDraw& D);
	static void PaintPingIcon(FKWDraw& D, uint8 Type, FVector2f C, float S, const FLinearColor& Col);

	// ---- event bindings (UKWEventsSubsystem) ----
	UFUNCTION() void HandleDamage(const FKWDamageEvent& Event);
	UFUNCTION() void HandleHeroKilled(const FKWKillEvent& Event);
	UFUNCTION() void HandleAnnouncement(const FKWAnnouncement& Announcement);
	UFUNCTION() void HandleToast(const FText& Message);
	UFUNCTION() void HandleMatchEnd(int32 WinningTeam, const FString& Reason);
	UFUNCTION() void HandleLevelUp(AKWHeroCharacter* Hero, int32 NewLevel);
	UFUNCTION() void HandleHeroDied(AKWHeroCharacter* Hero, float RespawnSeconds);
	UFUNCTION() void HandleMatchChat(const FKWMatchChatMessage& Message);
	UFUNCTION() void HandleUniteScore(uint8 Team, int32 Points, bool bDoubled, const FString& ScorerName, FVector GoalLoc);
	UFUNCTION() void HandleGoalBroken(uint8 GoalTeam, int32 Tier, FName Lane, FVector GoalLoc);
	void BindEvents();

	// ---- painting (KWHudPaint_*.cpp) ----
	void PaintSkillTargeting(FKWDraw& D);
	void PaintWorld(FKWDraw& D);
	void PaintPopups(FKWDraw& D);
	void PaintConsole(FKWDraw& D);
	void PaintInventory(FKWDraw& D);
	void PaintMinimap(FKWDraw& D);
	void PaintTopBar(FKWDraw& D);
	void PaintKillFeed(FKWDraw& D);
	void PaintBanners(FKWDraw& D);
	void PaintHeroCard(FKWDraw& D);
	void PaintBuildGuide(FKWDraw& D);
	void PaintScoreboard(FKWDraw& D);
	void PaintShop(FKWDraw& D);
	void PaintEndScreen(FKWDraw& D);
	void PaintMainMenu(FKWDraw& D);
	/** ONLINE tab: password prompt for JOIN / WATCH on a password-locked room (modal over the main menu). */
	void PaintRoomPassPrompt(FKWDraw& D);
	void OpenRoomPassPrompt(const FString& RoomId, const FString& RoomName, bool bSpectate);
	void CloseRoomPassPrompt();
	void SubmitRoomPassPrompt();
	/** Opens Blu's Kachi Arena (KACHI ARENA tab or the KACHI ARENA map): leaves the queue cleanly, then launches. */
	bool LaunchKachiArenaFromMenu(bool bHost);
	void PaintRoomLobby(FKWDraw& D);
	void PaintHeroSelect(FKWDraw& D);
	void PaintPreMatchOverlay(FKWDraw& D);
	void PaintPauseMenu(FKWDraw& D);
	void PaintSurrenderVote(FKWDraw& D);
	void PaintControlsOverlay(FKWDraw& D);
	void PaintOptions(FKWDraw& D);
	void PaintContextBar(FKWDraw& D, float Y);
	void PaintDeathOverlay(FKWDraw& D);
	void PaintNetStatusBadge(FKWDraw& D);
	void PaintMatchChat(FKWDraw& D);
	bool CanUseMatchChat() const;
	void SubmitMatchChat();
	bool HandleRoomLobbyMouseDown(FVector2f P, const FKey& Button);
	bool HandleHeroSelectMouseDown(FVector2f P, const FKey& Button);
	bool HandlePreMatchMouseDown(FVector2f P, const FKey& Button);
	bool HandleOptionsMouseDown(FVector2f P, const FKey& Button, bool& bOutCapture);
	void HandleOptionsMouseMove(FVector2f P);
	void HandleOptionsMouseUp();
	bool HandleOptionsKeyDown(const FKey& Key);
	const FKWUserSettingsData& GetSettingsData() const;
	class AKWArenaDirector* GetArenaDirector() const;

	void DrawPanel(FKWDraw& D, float X, float Y, float W, float H, float Ch, const FLinearColor& Accent, bool bCircuit = true);
	void DrawPortrait(FKWDraw& D, const AKWHeroCharacter* Hero, float X, float Y, float Size, float Ch, bool bGreyIfDead = true);
	void DrawPortraitCircle(FKWDraw& D, const AKWHeroCharacter* Hero, FVector2f C, float R);
	void DrawSkillGlyph(FKWDraw& D, EKWSkillSlot Slot, FVector2f C, float S, const FLinearColor& Col);
	void DrawGoldCoin(FKWDraw& D, FVector2f C, float R);

	// ---- unified word-wrapped floating tooltips (KWHudTooltips.cpp) ----
	void PaintHeroStatusTooltip(FKWDraw& D, const AKWHeroCharacter* Hero, const FBox2f& AnchorRect, bool bPreferAbove = true);
	void PaintHeroClassStatusTooltip(FKWDraw& D, const FKWHeroClassDef& ClassDef, const FBox2f& AnchorRect, bool bPreferAbove = true);
	void PaintUnitStatusTooltip(FKWDraw& D, const AKWUnitBase* Unit, const FBox2f& AnchorRect, bool bPreferAbove = false);
	void PaintSkillTooltip(FKWDraw& D, FName ClassId, const FKWSkillDef& Sk, int32 Rank, int32 MaxRank,
		float ManaCost, float Cooldown, const FString& KeyLabel, const FBox2f& AnchorRect, bool bPreferAbove = true);
	void PaintItemTooltip(FKWDraw& D, const FKWItemDef* Def, const UKWItemComponent* Items, int32 OwnedSlotIdx,
		const FString& OwnerName, int32 Charges, bool bShowBuyContext, const FBox2f& AnchorRect, bool bPreferRight = false);

	// ---- helpers ----
	AKWHeroCharacter* GetViewHero() const;
	AKWGameState* GetKWGameState() const;
	AKWPlayerController* GetKWController() const;
	uint8 GetViewerTeam() const;
	bool IsFriendly(const AKWUnitBase* Unit) const;
	const FSlateBrush* GetPortraitBrush(const AKWHeroCharacter* Hero) const;
	const FSlateBrush* GetPortraitBrushForClass(FName ClassId, bool bDead = false) const;
	FBox2f GetPortraitUV(FName ClassId) const;
	/** Portrait of a class in a chamfered box (wide boxes crop instead of stretching); class colour and initial while it has no picture. */
	void DrawClassPortrait(FKWDraw& D, FName ClassId, float X, float Y, float W, float H, float Ch, const FLinearColor& Tint = FLinearColor::White, bool bDead = false) const;
	void GetClassGearNames(FName ClassId, FString& OutWeapon, FString& OutArmor) const;
	void QuitApplication();
	/** World -> HUD reference space using the cached view-projection of this frame. False if behind the camera. */
	bool Project(const FVector& World, FVector2f& Out) const;
	void UpdateViewProjection(const FVector2f& RefSize);
	void GatherArena();
	FVector2f WorldToMinimap(const FVector& W) const;
	FVector MinimapToWorld(FVector2f P) const;
	/** World area the minimap shows now: the whole arena at 1x, a smaller part when zoomed in. */
	FBox2D GetMinimapView() const;
	/** Zooms the minimap and keeps the world point under P in place. */
	void ZoomMinimapAt(FVector2f P, float Steps);
	void ClampMinimapView();
	void PaintMinimapContent(FKWDraw& D, bool bTropicalNow);
	static constexpr float MinimapMaxZoom = 4.f;
	float MinimapZoom = 1.f;
	FVector2D MinimapViewCenter = FVector2D::ZeroVector;
	FKWDrawBuffers MinimapPanelBuffers, MinimapBuffers;
	double Now() const;
	float MvpScore(const AKWHeroCharacter* Hero, int32 WinningTeam) const;
	static FString FormatClock(float Seconds);
	static FString FormatNum(float V);

	// ---- textures ----
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> PortraitTextures;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> ClassPortraitTextures;
	UPROPERTY() TObjectPtr<UTexture2D> BrandMark;
	UPROPERTY() TObjectPtr<UTexture2D> BrandLogo;
	UPROPERTY() TObjectPtr<UDataTable> GearTable;
	/** Owner-supplied skill icons (Contracts §5: /Game/KachiWars/UI/SkillIcons/Kachi/T_Icon_Kachi_*). */
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> SkillIconTextures;
	TMap<uint8, FSlateBrush> SkillIconBrushes; // keyed by EKWSkillSlot
	const FSlateBrush* GetSkillIcon(EKWSkillSlot Slot) const { return SkillIconBrushes.Find((uint8)Slot); }
	/** Per-hero active skill icons (/Game/KachiWars/UI/SkillIcons/HeroSkills/T_Skill_<classId>_<slot>). */
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> HeroSkillIconTextures;
	TMap<FName, FSlateBrush> HeroSkillIconBrushes; // keyed by "<classId>_<slot>" (e.g. kachi_q, ryuji_r, volt_f)
	const FSlateBrush* GetHeroSkillIcon(FName ClassId, EKWSkillSlot Slot) const;
	/** Generated artistic item icons (/Game/KachiWars/UI/ItemIcons/T_Item_<id>). */
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> ItemIconTextures;
	TMap<FName, FSlateBrush> ItemIconBrushes; // keyed by FKWItemDef::Id
	const FSlateBrush* GetItemIcon(FName ItemId) const { return ItemIconBrushes.Find(ItemId); }
	TMap<FName, FSlateBrush> PortraitBrushes; // keyed by expression (fallback)
	TMap<FName, FSlateBrush> ClassPortraitBrushes; // keyed by ClassId (3D model studio bust portraits)
	FSlateBrush BrandBrush;
	FSlateBrush BrandLogoBrush;
	void LoadTextures();

	TSharedPtr<SKWHudWidget> HudWidget;
	// paint cost telemetry ("KWHUD: paint" log line every 10 s real time)
	double PaintMsAccum = 0.0, PaintMsMax = 0.0, LastPaintLog = 0.0;
	int32 PaintCount = 0;
	TSharedPtr<SWidget> HudWidgetContainer;

	// ---- floating combat text (fixed pool, no allocations after BeginPlay) ----
	struct FPopup
	{
		FVector World = FVector::ZeroVector;
		FString Text;
		FLinearColor Color = FLinearColor::White;
		double Born = -100.0;
		float Life = 0.f;
		float Scale = 1.f;
		float DriftX = 0.f;
		int32 Stack = 0;      // how many numbers were already rising from this spot (screen-space offset)
		bool bActive = false;
	};
	TArray<FPopup> Popups;
	int32 NextPopup = 0;
	void AddPopup(const FVector& World, FString Text, const FLinearColor& Color, float Scale, float Life);

	// ---- overhead hero plates (collected per frame, decluttered; storage reused) ----
	struct FHeroPlate { const AKWHeroCharacter* Hero = nullptr; FVector2f Anchor; FVector2f Pos; };
	TArray<FHeroPlate> HeroPlates;

	// ---- kill feed ----
	struct FFeedEntry
	{
		FString Killer, Victim;
		uint8 KillerTeam = 0, VictimTeam = 1;
		TWeakObjectPtr<AKWHeroCharacter> KillerHero, VictimHero;
		int32 Gold = 0;
		bool bFirstBlood = false;
		int32 Multi = 0;
		double Time = 0.0;
	};
	TArray<FFeedEntry> Feed;

	// ---- banners / toasts ----
	struct FBanner
	{
		FKWAnnouncement A;
		double Start = 0.0;
		TWeakObjectPtr<AKWUnitBase> Killer, Victim;
	};
	TArray<FBanner> BannerQueue;
	FBanner CurrentBanner;
	bool bBannerActive = false;
	FString ToastText;
	double ToastTime = -100.0;

	// ---- match end ----
	bool bMatchEnded = false;
	int32 EndWinner = -1;
	FString EndReason;
	double EndTime = 0.0;

	// ---- panels / input ----
	bool bShopOpen = false;
	bool bScoreboardOpen = false;
	double LastTabToggleTime = -10.0;
	bool bBuildGuideOpen = true;
	bool bPauseOpen = false;
	bool bControlsOpen = false;
	bool bOptionsOpen = false;
	bool bOptionsForced = false;
	int32 OptionsTab = 0; // 0 = HOTKEYS, 1 = VIDEO, 2 = SOUND, 3 = INTERFACE, 4 = GAME
	FKWUserSettingsData OptionsDraft;
	bool bOptionsAdditionalExpanded = true;
	int32 OptionsRebindIndex = INDEX_NONE;
	double OptionsRebindCancelTime = -100.0;
	int32 OptionsDragSlider = INDEX_NONE;
	bool bOptionsLockDropdownOpen = false;
	bool bMenuSynced = false;
	bool bMenuForced = false;
	bool bPauseForced = false;
	bool bScoreboardForced = false;
	bool bEndForced = false;
	bool bDeathForced = false;
	bool bBossBarForced = false;
	bool bHideAll = false;
	bool bMinimapDrag = false;
	EKWSkillSlot HoverSkillSlot = EKWSkillSlot::MAX;
	EKWSkillSlot ForcedAimSlot = EKWSkillSlot::MAX;
	FName MenuSelectedClass = TEXT("kachi");
	int32 MenuAttrFilter = 0; // 0 = All, 1 = STR, 2 = AGI, 3 = INT
	int32 MenuKillLimit = 50;
	int32 MenuTeamSize = 4;
	int32 MenuMapIndex = 0; // 0 = Classic Coliseum (L_Arena), 1 = 3-Lane Cyber Rift (L_Arena_3Lane), 2 = Skybridge ARAM (L_Arena_Skybridge), 3 = Tropical Unite (L_Arena_Tropical), 4 = Kachi Arena (solo tab only; opens Blu's arena)
	static constexpr int32 MenuMapTropical = 3;
	static constexpr int32 MenuMapKachiArena = 4;
	bool bForceMenuMapTropical = false; // -KWUIShow=menu_map_tropical (screenshot QA)
	bool bForceMenuMapArena = false; // -KWUIShow=menu_map_arena (screenshot QA)
	EKWAiDifficulty MenuAiDifficulty = EKWAiDifficulty::Normal;
	bool MenuFillBots = true;
	int32 MenuModeTab = 0; // 0 = Local Solo, 1 = LAN Multiplayer, 2 = Online Multiplayer, 3 = Kachi Arena (browser brawl, FKWArenaLauncher)
	FString MenuArenaStatus; // last Kachi Arena launch result shown under the arena buttons
	double MenuArenaStatusTime = -1000.0;
	bool bMenuArenaStatusError = false;
	bool bMenuArenaLaunchPending = false; // Wasm: navigation deferred so the matchmaking /leave request can leave the page first
	int32 MenuLanPreferredTeam = -1; // -1 = Auto, 0 = Red, 1 = Blue, 2 = Spectator
	FString LanIpInput = TEXT("127.0.0.1");
	bool bLanIpFocused = false;
	bool bLanDiscoveryActive = false;
	FString OnlineServerInput;
	bool bOnlineServerFocused = false;
	// HOST CUSTOM LOBBY optional password (ONLINE tab): masked unless bOnlineHostPassVisible
	FString OnlineHostPassInput;
	bool bOnlineHostPassFocused = false;
	bool bOnlineHostPassVisible = false;
	FString OnlineHostPassError;
	double OnlineHostPassErrorTime = -100.0;
	// Locked-room JOIN / WATCH password prompt
	bool bRoomPassPromptOpen = false;
	bool bRoomPassPromptSpectate = false;
	bool bRoomPassPromptVisible = false;
	FString RoomPassPromptRoomId;
	FString RoomPassPromptRoomName;
	FString RoomPassPromptInput;
	FString RoomPassPromptLocalError;
	bool bOnlineMenuNotified = false;
	// ---- Room Lobby, Hero Selection & Pre-Match Loading/Waiting state ----
	bool bRoomLobbyForced = false;
	bool bHeroSelectForced = false;
	bool bLobbyAdvancedOpen = false;
	float PreMatchLocalLoadPct = 0.f;
	float PreMatchLoadSeconds = 0.f;
	bool bSentPreMatchLoaded = false;
	int32 PreMatchLastCountInt = 0;
	double PreMatchCountPopStart = 0.0;
	FString LobbyChatInput;
	bool bLobbyChatFocused = false;
	// ---- Live In-Game Chat (All Chat + Team Chat) ----
	struct FMatchChatLine
	{
		FKWMatchChatMessage Msg;
		double LocalReceivedTime = 0.0;
	};
	TArray<FMatchChatLine> MatchChatLines;
	FString MatchChatInput;
	bool bMatchChatOpen = false;
	bool bMatchChatForced = false;
	bool bMatchChatTeamOnly = true;
	int32 MatchChatScrollOffset = 0;
	double LastMatchChatOpenTime = -10.0;
	double LastMatchChatCloseTime = -10.0;
	FBox2f MatchChatPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MatchChatInputRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MatchChatChannelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MatchChatSendRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	int32 HeroSelectFilter = 0; // 0 = All, 1 = STR, 2 = AGI, 3 = INT
	FString HeroSearchInput;
	bool bHeroSearchFocused = false;
	FName HeroSelectPreviewClass = NAME_None;
	double LastHeroClickTime = -100.0;
	FName LastHeroClickId = NAME_None;
	int32 ShopTab = 0; // 0=ALL, 1=CORE*, 2=TANK, 3=SUP, 4=T1, 5=T2, 6=T3, 7=T4, 8=T5, 9=T6, 10=USE
	int32 ShopScrollRow = 0;
	int32 ShopMaxScrollRow = 0;
	bool bShopTabAutoPicked = false;
	int32 ShopHover = INDEX_NONE;
	FVector2f MouseRef = FVector2f::ZeroVector;
	FString ShopMessage;
	double ShopMessageTime = -100.0;

	// ---- per-frame cached view ----
	FMatrix ViewProj = FMatrix::Identity;
	bool bViewValid = false;
	FVector2f RefSize = FVector2f(1920.f, 1080.f);

	// ---- layout rects (reference space, recomputed every paint) ----
	FBox2f MinimapRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ShopButtonRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ShopPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	TArray<FBox2f> ShopRowRects;
	TArray<FName> ShopRowIds;
	TArray<FBox2f> ShopTabRects;
	FBox2f ShopInvSlotRects[6];
	FBox2f InventorySlotRects[6];
	FBox2f ShopCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ShopScrollUpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ShopScrollDownRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f UniteScorePromptRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f UniteEnergyGaugeRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f JumpPadBtnRects[3];
	FBox2f HeroCardRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f BuildGuidePanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f BuildGuideCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f BuildGuideToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	TArray<FBox2f> BuildGuideRowRects;
	TArray<FName> BuildGuideRowIds;
	FBox2f BattleRockToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ScoreboardToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ScoreboardPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ScoreboardCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f SkillSlotRects[6];
	FBox2f SkillPlusRects[6];
	FBox2f FlashChipRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	// ---- Spectator broadcast hit rects ----
	TArray<FBox2f> TopBarHeroRects;
	TArray<TWeakObjectPtr<AKWHeroCharacter>> TopBarHeroPtrs;
	FBox2f SpecPrevRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f SpecNextRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f SpecFollowRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f SpecFreeRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f SpecCenterRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

	// ---- Options / Settings hit rects ----
	FBox2f OptPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptRestoreRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	/** Display & Graphics: "Best for my device" button, its result line, and frames left before the PC test runs
	 *  (the test pauses the game for a moment, so "Testing your PC..." is drawn first). */
	FBox2f OptBestRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FString OptBestNote;
	int32 OptBestPendingFrames = 0;
	FBox2f OptOkayRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptCancelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptExitRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptMainMenuRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptTabRects[5];
	// Hotkeys tab
	FBox2f OptQuickCastAllRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptNormalCastAllRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptQcIndicatorRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptAdditionalToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	// Rebind indices: 0..5 = Q..F, 6 = Flash(V), 7 = Guard, 8 = Recall, 9..14 = Item1..6, 15 = SelectSelf(F1), 16 = CamLock(Y), 17 = AttackMove(A), 18 = Shop(N), 19 = Scoreboard(Tab), 20 = TargetHeroesOnly, 21 = SelectAlly1(F2), 22 = SelectAlly2(F3), 23 = Stop(S)
	static constexpr int32 NumRebindSlots = 24;
	FBox2f OptKeyRects[NumRebindSlots];
	// Quick cast toggles: 0..5 = Q..F, 6 = Flash, 7..12 = Item1..6
	static constexpr int32 NumQcToggleSlots = 13;
	FBox2f OptQcRects[NumQcToggleSlots];
	// Sliders (Game tab: 0=MouseCamSpeed, 1=KeyCamSpeed; Sound tab: 2=Master, 3=Sfx, 4=Music, 5=UI)
	static constexpr int32 NumOptSliders = 8;
	FBox2f OptSliderRects[NumOptSliders];
	// Checkboxes (Game: 0..8, Video: 9, Sound: 10 & 16, Interface: 11..15)
	static constexpr int32 NumOptChecks = 17;
	FBox2f OptCheckRects[NumOptChecks];
	// Game Camera Lock Mode dropdown + Video pill selectors
	FBox2f OptLockDropRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f OptLockItemRects[3];
	FBox2f OptVidModeRects[3];
	FBox2f OptVidResRects[4];
	FBox2f OptVidQualRects[4];
	FBox2f OptVidFpsRects[4];

	// ---- menu / pause / end-screen hit rects ----
	FBox2f MenuModeTabRects[4];
	FBox2f MenuArenaPlayRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuArenaHostRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlineFindMatchRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlineHostRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlineServerRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlinePingRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlineRefreshRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlineReconnectRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlineDismissReconnectRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	TArray<FBox2f> MenuOnlineRoomRects;
	TArray<FBox2f> MenuOnlineWatchRects;
	TArray<FString> MenuOnlineRoomEndpoints;
	TArray<FString> MenuOnlineRoomNames;
	TArray<FString> MenuOnlineRoomRelays;
	TArray<FString> MenuOnlineRoomIds;
	TArray<bool> MenuOnlineRoomLocked;
	FBox2f MenuOnlineHostPassRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOnlineHostPassShowRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f RoomPassPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f RoomPassInputRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f RoomPassShowRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f RoomPassJoinRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f RoomPassCancelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuPlayRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuSpectateLocalRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuLanHostRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuLanTeamRects[4];
	FBox2f MenuLanRefreshRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuLanIpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuLanJoinIpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuLanWatchIpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	TArray<FBox2f> MenuLanRoomRects;
	TArray<FBox2f> MenuLanWatchRects;
	TArray<FString> MenuLanRoomEndpoints;
	FBox2f MenuControlsRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuQuitRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOtaActionRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuOtaSecondaryRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuFillBotsRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f MenuTeamRects[5];
	FBox2f MenuKillRects[4];
	FBox2f MenuDiffRects[4];
	FBox2f MenuMapRects[5];
	FBox2f MenuAttrFilterRects[4];
	TArray<FBox2f> MenuClassRects;
	TArray<FName> MenuClassIds;
	FBox2f PauseResumeRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f PauseRestartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f PauseControlsRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f PauseSurrenderRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f PauseMainMenuRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f PauseQuitRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f PauseCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f SurrenderYesRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f SurrenderNoRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	double PauseSurrenderConfirmUntil = -100.0;
	FBox2f ControlsPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f ControlsCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f EndPlayAgainRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f EndMainMenuRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	// ---- Room Lobby & Hero Select hit rects ----
	FBox2f LobbyRedSlotRects[5];
	FBox2f LobbyBlueSlotRects[5];
	FBox2f LobbyRedBotBtnRects[5];
	FBox2f LobbyBlueBotBtnRects[5];
	FBox2f LobbyRedKickRects[5];
	FBox2f LobbyBlueKickRects[5];
	int32 LobbyRedKickIds[5] = { 0, 0, 0, 0, 0 };
	int32 LobbyBlueKickIds[5] = { 0, 0, 0, 0, 0 };
	FBox2f LobbySpecSlotRects[4];
	FBox2f LobbySpecKickRects[4];
	int32 LobbySpecKickIds[4] = { 0, 0, 0, 0 };
	FBox2f LobbyTeamSizeRects[5];
	FBox2f LobbyKillLimitRects[4];
	FBox2f LobbyMapRects[4];
	FBox2f LobbyFillBotsRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyAdvancedToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbySpectateBtnRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyQuickStartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyShuffleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbySwapRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyReadyRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyStartSelectRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyLeaveRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyChatInputRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f LobbyChatSendRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f PreMatchForceStartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f HeroFilterRects[4];
	FBox2f HeroSearchRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f HeroSearchClearRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	TArray<FBox2f> HeroGridRects;
	TArray<FName> HeroGridIds;
	FBox2f HeroLockInRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f HeroBackLobbyRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f HeroForceStartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	FBox2f HeroLeaveRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	/** True while the boss context bar is shown under the top bar (banners / toasts move down). */
	bool bContextBar = false;
	/** True while Unite Final Stretch 2x banner pill is shown under the top bar. */
	bool bFinalStretchBanner = false;

	// ---- arena (minimap) ----
	bool bArenaGathered = false;
	bool bIsThreeLaneMap = false;
	bool bIsSkybridgeMap = false;
	bool bIsTropicalMap = false;
	FBox2D ArenaBounds = FBox2D(FVector2D(-5500.0, -4000.0), FVector2D(5500.0, 4000.0));
	struct FMapMarker { FVector2D P; uint8 Type = 0; FLinearColor Color; };
	TArray<FMapMarker> MapMarkers;
	FVector FountainRed = FVector(-3820, 0, 0), FountainBlue = FVector(3820, 0, 0);
};
