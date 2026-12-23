// Kachi Wars — player input (spec §1 controls). Possesses the RTS camera pawn; the hero is commanded through its
// AKWHeroAIController. Enhanced Input actions + mapping context are created in C++ at runtime (no assets) and rebuilt
// live from UKWSettingsSubsystem whenever hotkeys or options change:
//  RMB move / RMB on enemy attack (NS_MoveClick / NS_AttackClick), LMB select/inspect, LMB ground = attack nearest enemy
//  at the point, Q W E D R F skills at cursor (Ctrl+key = level up skill; per-slot Quick/Normal cast), Alt+F Limit Burst,
//  V tap = Flicker/Blink (Flash Step), Space / F1 = select & center self (+ attack range ring),
//  F2 / F3 = select & center Ally 1 / Ally 2 in scoreboard/HUD order,
//  G Guard/Parry, B Recall, 1-6 item slots, Y camera lock, Dota 2 viewport-border edge pan / arrows / MMB-drag pan,
//  wheel zoom 12-36.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "KWTypes.h"
#include "KWSettingsSubsystem.h"
#include "KWPlayerController.generated.h"

class AKWHeroCharacter;
class AKWUnitBase;
class AKWCameraPawn;
class UInputAction;
class UInputMappingContext;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnSelectionChanged, AKWUnitBase*, Selected);

UCLASS()
class KACHIWARS_API AKWPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKWPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_Pawn() override;

	UFUNCTION(BlueprintCallable, Category = "KW|Net") int32 GetPingMs() const;

	void SetControlledHero(AKWHeroCharacter* Hero, bool bAutoPlay);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") AKWHeroCharacter* GetHero() const { return bIsSpectator ? nullptr : (Hero.IsValid() ? Hero.Get() : ReplicatedHero.Get()); }
	UFUNCTION(BlueprintCallable, Category = "KW|Player") bool IsSpectator() const { return bIsSpectator; }
	void SetSpectatorMode(bool bEnable);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") AKWHeroCharacter* GetSpectatedHero() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void SpectateHero(AKWHeroCharacter* TargetHero, bool bLockCamera = true);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void SpectateHeroByIndex(int32 HeroIndex, bool bLockCamera = true);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void SpectateCycleHero(int32 Direction);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void SpectateFreeCam();
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void SpectateCenterArena();
	UFUNCTION(BlueprintCallable, Category = "KW|Player") bool IsSpectatorFollowing() const;
	TArray<AKWHeroCharacter*> GetAllSpectatableHeroes() const;
	/** Teammates on the local player's team (excluding self) in the exact scoreboard / top-bar HUD order (0 = Ally 1 / F2, 1 = Ally 2 / F3). */
	TArray<AKWHeroCharacter*> GetOrderedAllies() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Player") AKWHeroCharacter* GetAllyByIndex(int32 AllyIndex) const;
	/** Center camera on your own hero or a teammate (used by F1/F2/F3 and clicking friendly top-bar portraits). */
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void CenterCameraOnTeamHero(AKWHeroCharacter* TargetHero);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") AKWUnitBase* GetSelectedUnit() const { return Selected.Get(); }
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void SelectUnit(AKWUnitBase* Unit);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") AKWCameraPawn* GetCameraPawn() const;
	void ApplyUserSettings(const FKWUserSettingsData& Settings);
	void RebuildInputMappings();
	UFUNCTION(BlueprintCallable, Category = "KW|Player") bool IsTargetHeroesOnlyActive() const;

	// ---- Local / LAN Unified Gameplay Command Helpers (direct on server, Server RPC on LAN clients) ----
	void RequestMoveTo(const FVector& Destination);
	void RequestMoveToHeld(const FVector& Destination);
	/** bRetarget (A key): after the target dies keep attacking the next minion / tower / building / hero nearby. */
	void RequestAttackTarget(AKWUnitBase* Target, bool bRetarget = false);
	/** The unit whose body (feet to top, so towers count along their whole height) is under this screen point. A key: wide pad. */
	AKWUnitBase* PickAttackTargetAtScreen(const FVector2D& Screen, float PadPx = 22.f, bool bEnemiesOnly = true) const;
	/** The enemy a right-click would attack right now (the HUD rings it), or null. */
	AKWUnitBase* GetHoveredEnemy() const;
	/** A key: closest enemy by body edge; minions, towers, buildings and heroes are all equal. */
	AKWUnitBase* FindAttackTargetNear(const FVector& Point, float RadiusCm) const;
	void RequestAttackMoveTo(const FVector& Destination, bool bHeroesOnly = false);
	void RequestStop();
	/** LMB on the ground: basic attack toward the point (old web game basicAttack(point)), else face it when standing still. */
	void RequestFaceLocation(const FVector& Location, bool bHeroesOnly = false);
	void RequestCastSlot(EKWSkillSlot Slot, const FVector& TargetLocation, AKWUnitBase* TargetUnit = nullptr);
	void RequestLevelUpSkill(EKWSkillSlot Slot);
	void RequestBuyItem(FName ItemId);
	void RequestSellItem(int32 SlotIndex);
	void RequestUpgradeItemSlot(int32 SlotIndex);
	void RequestUseItemSlotAt(int32 SlotIndex, bool bHasTarget, const FVector& TargetLocation);
	void RequestSetAutoAttack(bool bEnabled);
	void RequestStartScoreChannel();
	void RequestLaunchJumpPad(int32 LaneIndex);

	UFUNCTION(Server, Reliable) void ServerMoveTo(FVector Destination);
	UFUNCTION(Server, Unreliable) void ServerMoveToHeld(FVector Destination);
	UFUNCTION(Server, Reliable) void ServerAttackTarget(AKWUnitBase* Target, bool bRetarget, bool bHeroesOnly);
	UFUNCTION(Server, Reliable) void ServerAttackMoveTo(FVector Destination, bool bHeroesOnly);
	UFUNCTION(Server, Reliable) void ServerStop();
	UFUNCTION(Server, Reliable) void ServerFaceLocation(FVector Location, bool bHeroesOnly);
	UFUNCTION(Server, Reliable) void ServerCastSlot(EKWSkillSlot Slot, FVector TargetLocation, AKWUnitBase* TargetUnit);
	UFUNCTION(Server, Reliable) void ServerLevelUpSkill(EKWSkillSlot Slot);
	UFUNCTION(Server, Reliable) void ServerBuyItem(FName ItemId);
	UFUNCTION(Server, Reliable) void ServerSellItem(int32 SlotIndex);
	UFUNCTION(Server, Reliable) void ServerUpgradeItemSlot(int32 SlotIndex);
	UFUNCTION(Server, Reliable) void ServerUseItemSlotAt(int32 SlotIndex, bool bHasTarget, FVector TargetLocation);
	UFUNCTION(Server, Reliable) void ServerSetAutoAttack(bool bEnabled);
	UFUNCTION(Server, Reliable) void ServerStartScoreChannel();
	UFUNCTION(Server, Reliable) void ServerLaunchJumpPad(int32 LaneIndex);
	UFUNCTION(Client, Reliable) void ClientToast(const FText& Message);
	UFUNCTION(Client, Unreliable) void ClientPlayUiSfx(FName CueId);

	// ---- Live In-Game Chat (All Chat + Team Chat; works in Solo, LAN, Online .exe, and Wasm) ----
	void RequestSendMatchChat(const FString& Text, bool bTeamOnly);
	UFUNCTION(Server, Reliable) void ServerSendMatchChat(const FString& Text, bool bTeamOnly);
	UFUNCTION(Client, Reliable) void ClientReceiveMatchChat(const FKWMatchChatMessage& Message);

	// ---- Ping wheel (hold H, flick toward a choice, release; tap = plain ping). See KWPlayerController_Ping.cpp ----
	/** Type is EKWPing (UI/KWPing.h). Sent to the sender's team only, rate limited (6 per 5 s). */
	void RequestPing(uint8 Type, const FVector& Location);
	/** kw.TestMapPing */
	void DebugMapPing(const FVector& World, float ZoomSteps, bool bHold);
	UFUNCTION(Server, Reliable) void ServerPing(uint8 Type, FVector_NetQuantize Location);
	UFUNCTION(Client, Reliable) void ClientReceivePing(uint8 Type, FVector_NetQuantize Location, const FString& SenderName, const FString& HeroName, uint8 Team);

	// ---- Surrender Game (Instant when solo on team, 30s team vote when 2+ humans on team) ----
	void RequestSurrender();
	void RequestSurrenderVote(bool bAccept);
	UFUNCTION(Server, Reliable) void ServerRequestSurrender();
	UFUNCTION(Server, Reliable) void ServerSurrenderVote(bool bAccept);

	// ---- PC Worth Profile Name Sync (so character DisplayName becomes "<PC Worth Profile> (<Kachi Name>)") ----
	void RequestSyncPlayerProfileName(const FString& InProfileName);
	UFUNCTION(Server, Reliable) void ServerSetPlayerProfileName(const FString& InProfileName);

	// ---- Pre-Match Lobby & Hero Select Unified Helpers + Server RPCs (LAN now, Online-ready) ----
	void RequestLobbyJoinSlot(uint8 Team, int32 SlotIndex);
	void RequestLobbyToggleReady();
	void RequestLobbySendChat(const FString& Message);
	void RequestLobbySetSettings(int32 NewTeamSize, int32 NewKillLimit, bool bFillBots);
	void RequestLobbySetMap(const FString& NewMapShort);
	void RequestLobbyToggleSlotBot(uint8 Team, int32 SlotIndex);
	void RequestLobbyCycleHero();
	void RequestLobbyStartMatchDirect();
	void RequestLobbyBalancedShuffle();
	void RequestLobbySwapTeams();
	void RequestLobbyKickPlayer(int32 TargetPlayerId);
	void RequestLobbyStartHeroSelect();
	void RequestHeroSelectHover(FName ClassId);
	void RequestHeroSelectLockIn(FName ClassId);
	void RequestHeroSelectBackToLobby();
	void RequestHeroSelectForceStart();
	void RequestPreMatchLoaded();
	void RequestPreMatchForceStart();

	UFUNCTION(Server, Reliable) void ServerLobbyJoinSlot(uint8 Team, int32 SlotIndex);
	UFUNCTION(Server, Reliable) void ServerLobbyToggleReady();
	UFUNCTION(Server, Reliable) void ServerLobbySendChat(const FString& Message);
	UFUNCTION(Server, Reliable) void ServerLobbySetSettings(int32 NewTeamSize, int32 NewKillLimit, bool bFillBots);
	UFUNCTION(Server, Reliable) void ServerLobbySetMap(const FString& NewMapShort);
	UFUNCTION(Server, Reliable) void ServerLobbyToggleSlotBot(uint8 Team, int32 SlotIndex);
	UFUNCTION(Server, Reliable) void ServerLobbyCycleHero();
	UFUNCTION(Server, Reliable) void ServerLobbyStartMatchDirect();
	UFUNCTION(Server, Reliable) void ServerLobbyBalancedShuffle();
	UFUNCTION(Server, Reliable) void ServerLobbySwapTeams();
	UFUNCTION(Server, Reliable) void ServerLobbyKickPlayer(int32 TargetPlayerId);
	UFUNCTION(Server, Reliable) void ServerLobbyStartHeroSelect();
	UFUNCTION(Server, Reliable) void ServerHeroSelectHover(FName ClassId);
	UFUNCTION(Server, Reliable) void ServerHeroSelectLockIn(FName ClassId);
	UFUNCTION(Server, Reliable) void ServerHeroSelectBackToLobby();
	UFUNCTION(Server, Reliable) void ServerHeroSelectForceStart();
	UFUNCTION(Server, Reliable) void ServerPreMatchLoaded();
	UFUNCTION(Server, Reliable) void ServerPreMatchForceStart();

	/** Unique replicated player ID inside AKWGameState::LobbyPlayers (0 when unassigned). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Lobby") int32 LobbyPlayerId = 0;

	/** Join preferences parsed from LAN/Online connection URL (?KWPlayerClass=...&KWTeam=...&KWName=...&KWPlayerId=...). */
	FName PreferredClassId = TEXT("kachi");
	int32 PreferredTeam = -1; // -1 = Auto, 0 = Red, 1 = Blue, 2 = Spectator
	FString PreferredPlayerName;
	FString PersistentPlayerId;
	/** League-style skill & attack-move targeting state (read by KWHUD to paint 3D ground range & aiming reticles). */
	UFUNCTION(BlueprintCallable, Category = "KW|Player") bool IsTargeting() const { return bTargetingActive; }
	UFUNCTION(BlueprintCallable, Category = "KW|Player") bool IsAttackMoveTargeting() const { return bTargetingActive && bTargetingAttackMove; }
	UFUNCTION(BlueprintCallable, Category = "KW|Player") EKWSkillSlot GetTargetingSlot() const { return TargetingSlot; }
	UFUNCTION(BlueprintCallable, Category = "KW|Player") int32 GetTargetingItemSlot() const { return TargetingItemSlot; }
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void BeginSkillTargeting(EKWSkillSlot Slot, bool bHoldToRelease = false);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void BeginItemTargeting(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void BeginAttackMoveTargeting(bool bHoldToRelease = false);
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void CancelTargeting();
	UFUNCTION(BlueprintCallable, Category = "KW|Player") void ConfirmTargetingAtCursor();
	/** World ground point currently under the mouse cursor (falls back to Z=0 plane). */
	bool GetCursorGround(FVector& Out) const;
	/** Edge-pan speed scale (synced from Options -> Game -> Camera Move Speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Player") float EdgePanSetting = 0.75f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Player") bool bEdgePanEnabled = true;

	UPROPERTY(BlueprintAssignable) FKWOnSelectionChanged OnSelectionChanged;

	/** Runtime-created input assets (exposed so UI can show bindings). */
	UPROPERTY(BlueprintReadOnly, Category = "KW|Input") TObjectPtr<UInputMappingContext> MappingContext;

protected:
	UInputAction* MakeAction(FName Name, int32 ValueType);
	/** Pixels (at 1080p) a click may miss a unit's body and still hit it. */
	static constexpr float ClickPadPx = 10.f;
	AKWUnitBase* PickUnitAtCursor(float PadPx, bool bEnemiesOnly) const;
	/** Where the player aims: the point of the click or key press being handled, else the mouse now. The mouse may have moved on
	 *  before the frame that handles the press, by a lot on a slow machine or in a fast flick. */
	bool GetAimScreen(float& X, float& Y) const;
	bool bHasPressPoint = false;
	FVector2D PressPoint = FVector2D::ZeroVector;
#if !UE_BUILD_SHIPPING
public:
	/** kw.TestCursor: hover picking against the engine projection, its cost, and a click followed by a flick in the same frame. */
	void TestCursor();
protected:
#endif
	AKWUnitBase* FindEnemyNear(const FVector& Point, float RadiusCm) const;
	void CastAtCursor(EKWSkillSlot Slot);
	void ExecuteAttackMoveAtCursor();
	void OnSkillKeyPressed(EKWSkillSlot Slot);
	void OnSkillKeyReleased(EKWSkillSlot Slot);
	bool IsKeyHeld(const FKey& A, const FKey& B) const;
	bool IsGameplayInputBlocked() const;
	bool IsHudBlockingGameplay() const;
	void UpdateMouseLockMode(bool bForce = false);
	const FKWUserSettingsData& GetSettings() const;

	UFUNCTION() void HandleHeroRespawn(AKWHeroCharacter* RespawnedHero);

	void OnCommand(const FInputActionValue& V);
	void OnCommandHeld(const FInputActionValue& V);
	void OnSelect(const FInputActionValue& V);
	void OnZoom(const FInputActionValue& V);
	void OnPanKeys(const FInputActionValue& V);
	void OnSkillQPressed() { OnSkillKeyPressed(EKWSkillSlot::Q); }
	void OnSkillQReleased() { OnSkillKeyReleased(EKWSkillSlot::Q); }
	void OnSkillWPressed() { OnSkillKeyPressed(EKWSkillSlot::W); }
	void OnSkillWReleased() { OnSkillKeyReleased(EKWSkillSlot::W); }
	void OnSkillEPressed() { OnSkillKeyPressed(EKWSkillSlot::E); }
	void OnSkillEReleased() { OnSkillKeyReleased(EKWSkillSlot::E); }
	void OnSkillDPressed() { OnSkillKeyPressed(EKWSkillSlot::D); }
	void OnSkillDReleased() { OnSkillKeyReleased(EKWSkillSlot::D); }
	void OnSkillRPressed() { OnSkillKeyPressed(EKWSkillSlot::R); }
	void OnSkillRReleased() { OnSkillKeyReleased(EKWSkillSlot::R); }
	void OnSkillFPressed();
	void OnSkillFReleased() { OnSkillKeyReleased(EKWSkillSlot::F); }
	void OnFlashPressed();
	void OnFlashReleased();
	void OnAttackMovePressed();
	void OnAttackMoveReleased();
	void OnStopMovement();
	void OnGuard() { CancelTargeting(); CastAtCursor(EKWSkillSlot::Guard); }
	void OnRecall() { CancelTargeting(); CastAtCursor(EKWSkillSlot::Recall); }
	void OnScoreGoal();
	void OnItem(int32 Index);
	void OnItem1() { OnItem(0); }
	void OnItem2() { OnItem(1); }
	void OnItem3() { OnItem(2); }
	void OnItem4() { OnItem(3); }
	void OnItem5() { OnItem(4); }
	void OnItem6() { OnItem(5); }
	void OnToggleLock();
	void OnCenterHeroPressed();
	void OnCenterHeroReleased();
	void OnSelectAllyPressed(int32 AllyIndex);
	void OnSelectAllyReleased(int32 AllyIndex);
	void OnSelectAlly1Pressed() { OnSelectAllyPressed(0); }
	void OnSelectAlly1Released() { OnSelectAllyReleased(0); }
	void OnSelectAlly2Pressed() { OnSelectAllyPressed(1); }
	void OnSelectAlly2Released() { OnSelectAllyReleased(1); }
	void OnTargetHeroesOnlyPressed();
	void OnTargetHeroesOnlyReleased();

	UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
	UPROPERTY() TObjectPtr<UInputAction> IA_Command;
	UPROPERTY() TObjectPtr<UInputAction> IA_Select;
	UPROPERTY() TObjectPtr<UInputAction> IA_Zoom;
	UPROPERTY() TObjectPtr<UInputAction> IA_DragPan;
	UPROPERTY() TObjectPtr<UInputAction> IA_PanKeys;
	UPROPERTY() TObjectPtr<UInputAction> IA_Skill[6];
	UPROPERTY() TObjectPtr<UInputAction> IA_FlashStep;
	UPROPERTY() TObjectPtr<UInputAction> IA_Guard;
	UPROPERTY() TObjectPtr<UInputAction> IA_Recall;
	UPROPERTY() TObjectPtr<UInputAction> IA_Ping;
	void OnPingPressed();
	void OnPingReleased();
	FVector PingWorld = FVector::ZeroVector;
	TArray<double> PingStamps;   // server: send times for the rate limit
	UPROPERTY() TObjectPtr<UInputAction> IA_ScoreGoal;
	UPROPERTY() TObjectPtr<UInputAction> IA_Item[6];
	UPROPERTY() TObjectPtr<UInputAction> IA_AttackMove;
	UPROPERTY() TObjectPtr<UInputAction> IA_Stop;
	UPROPERTY() TObjectPtr<UInputAction> IA_CameraLock;
	UPROPERTY() TObjectPtr<UInputAction> IA_CenterHero;
	UPROPERTY() TObjectPtr<UInputAction> IA_SelectAlly[2];
	UPROPERTY() TObjectPtr<UInputAction> IA_TargetHeroesOnly;

	UPROPERTY(ReplicatedUsing = OnRep_ControlledHero) TObjectPtr<AKWHeroCharacter> ReplicatedHero;
	UFUNCTION() void OnRep_ControlledHero();
	UPROPERTY(ReplicatedUsing = OnRep_SpectatorMode) bool bIsSpectator = false;
	UFUNCTION() void OnRep_SpectatorMode();
	void ApplySpectatorCameraSetup();
	TWeakObjectPtr<AKWHeroCharacter> Hero;
	TWeakObjectPtr<AKWHeroCharacter> SpectatedHero;
	TWeakObjectPtr<AKWUnitBase> Selected;
	bool bSpectatorCamInitialized = false;
	bool bLastOrderWasMove = false;
	bool bAutoPlayView = false;
	/** Test hook -KWCamFollow=boss|camp|rune (autoplay verification shots): which objective the locked camera tracks. */
	FString CamFollowMode;
	float CamFollowTimer = 0.f;
	void UpdateTestCameraFollow(float RealDt);
	bool bMmbDown = false;
	bool bF1Down = false;
	bool bAllyKeyDown[2] = { false, false };
	int32 HeldAllyCameraIndex = INDEX_NONE;
	TWeakObjectPtr<AKWHeroCharacter> HeldAllyTarget;
	bool bSpaceDown = false;
	bool bSpaceHoldFollow = false;
	double SpacePressTime = 0.0;
	static constexpr double SpaceHoldThreshold = 0.20;
	bool bTargetHeroesOnlyHeld = false;
	bool bTargetHeroesOnlyToggled = false;
	bool bTargetingActive = false;
	bool bTargetingAttackMove = false;
	bool bTargetingHoldRelease = false;
	EKWSkillSlot TargetingSlot = EKWSkillSlot::MAX;
	int32 TargetingItemSlot = INDEX_NONE;
	bool bMouseLockedApplied = false;
	bool bMouseLockInitialized = false;
	double LastHeldCommand = 0.0;
	FVector LastSentHeldMoveDest = FVector(BIG_NUMBER);
	FVector2D PanKeys = FVector2D::ZeroVector;
	FDelegateHandle SettingsChangedHandle;
};
