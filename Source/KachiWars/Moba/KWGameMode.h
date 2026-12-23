// Kachi Wars — match director for the vertical slice (Classic Kill Race, spec §1, §8, §9).
// Spawns everything at runtime from the Contracts §4 marker tags (cores, pillars, heroes, minion waves), runs the economy
// (passive gold 45 g/s, fountain 15 %/s), kill rewards (600+120L g / 320+85L XP, first blood, streaks, shutdowns, assists),
// respawns (min(38, 5+1.25L) s), victory at the kill limit, and the 10 s "KWMatch:" perf log line.
//
// Options (command line "-Key=Value" or map URL "?Key=Value"):
//   KWKillLimit=N   kill limit (default 50)          KWTeamSize=N  heroes per team 1..5 (default 4)
//   KWAutoPlay      the player's hero is driven by the AI brain (unattended runs)
//   KWTimeScale=N   global time dilation (default 1)  KWForceMatch  start a match even without KW.* markers (spec defaults)
// Maps with no KW.* markers run in passive mode (camera only) so other areas' test maps are not disturbed.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "KWTypes.h"
#include "KWGameMode.generated.h"

class AKWUnitBase;
class AKWHeroCharacter;
class AKWWaveManager;
class AKWGameState;
class AKWArenaDirector;

/** Contracts §4 marker positions read from actor tags (exact strings). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWArenaMarkers
{
	GENERATED_BODY()

	TMap<FString, FVector> Points;
	int32 Num() const { return Points.Num(); }
	void Gather(UWorld* World);
	bool Get(const FString& Tag, FVector& Out) const;
	FVector GetOr(const FString& Tag, const FVector& Default) const;
	/** All markers whose tag starts with Prefix, sorted by tag. */
	void GetPrefixed(const FString& Prefix, TArray<FVector>& Out) const;
};

UCLASS()
class KACHIWARS_API AKWGameMode : public AGameModeBase
{
	GENERATED_BODY()

	// The wave manager announces the League-style minion timer ("10 seconds until minions spawn")
	friend class AKWWaveManager;

public:
	AKWGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Death bookkeeping for every unit (rewards, score, streaks, announcements, respawn scheduling). */
	void HandleUnitKilled(AKWUnitBase* Victim, AKWUnitBase* Killer);
	void EndMatch(uint8 WinningTeam, const FString& Reason);

	UFUNCTION(BlueprintCallable, Category = "KW|Match") AKWHeroCharacter* GetPlayerHero() const { return PlayerHero; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsAuthoritativeDedicatedMode() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsAutoPlay() const { return bAutoPlay; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsSpectateMatch() const { return bSpectateOption; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsPassive() const { return bPassive; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsMatchRunning() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsInMainMenu() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsInRoomLobby() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsInHeroSelect() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsInPreMatch() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsSkybridgeMap() const { return bSkybridgeMap; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsTropicalUniteMap() const { return bTropicalUniteMode; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") static FString GetMapPathForIndex(int32 MapIndex);
	UFUNCTION(BlueprintCallable, Category = "KW|Match") FName GetSelectedPlayerClass() const { return SelectedPlayerClass; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") void SetMenuPreviewClass(FName ClassId);
	UFUNCTION(BlueprintCallable, Category = "KW|Match") void SetAiDifficulty(EKWAiDifficulty InDifficulty);
	UFUNCTION(BlueprintCallable, Category = "KW|Match") EKWAiDifficulty GetAiDifficulty() const { return AiDifficulty; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool GetFillWithBots() const { return bFillWithBots; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") void StartMatchFromMenu(FName ClassId, int32 InKillLimit, int32 InTeamSize, bool bInFillBots = true);
	UFUNCTION(BlueprintCallable, Category = "KW|Match") void StartSpectateFromMenu(int32 InKillLimit, int32 InTeamSize);
	UFUNCTION(BlueprintCallable, Category = "KW|Match") void RestartMatch();
	UFUNCTION(BlueprintCallable, Category = "KW|Match") void ReturnToMainMenu();

	// ---- Pre-Match Multiplayer Room Lobby & Hero Selection (LAN now, Online-ready) ----
	void EnterRoomLobby();
	void EnterHeroSelect();
	void LobbyJoinSlot(class AKWPlayerController* PC, uint8 Team, int32 SlotIndex);
	void LobbyToggleReady(class AKWPlayerController* PC);
	void LobbySendChat(class AKWPlayerController* PC, const FString& Message);
	void LobbyAddSystemChat(const FString& Message);
	void LobbySetSettings(class AKWPlayerController* PC, int32 NewTeamSize, int32 NewKillLimit, bool bNewFillBots);
	void LobbySetMap(class AKWPlayerController* PC, const FString& NewMapShort);
	void LobbyToggleSlotBot(class AKWPlayerController* PC, uint8 Team, int32 SlotIndex);
	void LobbyCycleHero(class AKWPlayerController* PC);
	void LobbyStartMatchDirect(class AKWPlayerController* PC);
	void LobbyBalancedShuffle(class AKWPlayerController* PC);
	void LobbySwapTeams(class AKWPlayerController* PC);
	void LobbyKickPlayer(class AKWPlayerController* PC, int32 TargetPlayerId);
	void LobbyStartHeroSelect(class AKWPlayerController* PC);
	void HeroSelectHover(class AKWPlayerController* PC, FName ClassId);
	void HeroSelectLockIn(class AKWPlayerController* PC, FName ClassId);
	void HeroSelectBackToLobby(class AKWPlayerController* PC);
	void HeroSelectForceStart(class AKWPlayerController* PC);
	void HandlePlayerArenaLoaded(class AKWPlayerController* PC);
	void PreMatchForceStart(class AKWPlayerController* PC);
	// ---- Live In-Game Chat (All Chat + Team Chat, team-private delivery) ----
	void HandleMatchChat(class AKWPlayerController* SenderPC, const FString& RawText, bool bTeamOnly);
	void AddMatchSystemChat(const FString& Message);
	/** Update a player's PC Worth Profile name live (syncs LobbyPlayer + controlled Hero DisplayName "<Profile> (<Kachi Name>)"). */
	void HandlePlayerProfileNameUpdate(class AKWPlayerController* PC, const FString& RawProfileName);

	// ---- Surrender Game (Instant if solo human on team, 30s team vote if 2+ humans on team) ----
	void HandleSurrenderRequest(class AKWPlayerController* PC);
	void HandleSurrenderVote(class AKWPlayerController* PC, bool bAccept);
	void ReevaluateSurrenderVoteAfterLogout(const class AKWPlayerController* ExitingPC);
	void ClearSurrenderVote();
	void OnSurrenderVoteTimeout();
	UFUNCTION(BlueprintCallable, Category = "KW|Match") FVector GetFountainLocation(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") FBox2D GetCameraBounds() const { return CameraBounds; }
	AKWWaveManager* GetWaveManager() const { return WaveManager; }
	const FKWArenaMarkers& GetMarkers() const { return Markers; }
	/** Camps, world boss, power runes, teleport pads (nullptr in passive mode). */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") AKWArenaDirector* GetArenaDirector() const { return ArenaDirector; }
	/** Shop range (spec §8): own base zone (x <= -24 m red / >= +24 m blue, |y| <= 20 m) or within 7.5 m of a secret shop. */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsInShopZone(uint8 Team, FVector Location) const;
	/** All heroes (both teams, spawn order). */
	const TArray<TObjectPtr<AKWHeroCharacter>>& GetHeroes() const { return Heroes; }
	/** Banner for objectives (camps / boss / runes). Same payload as the kill-race banners (OnAnnouncement). */
	/** Called by each 3-Lane tower when its defense drops at 10:00; announces once per match. */
	void NotifyTowersWeakened();
	void AnnounceObjective(FName Id, const FText& Title, const FText& Subtitle, const FLinearColor& Color, uint8 Team, int32 Priority) { Announce(Id, Title, Subtitle, Color, Team, Priority); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|Match") int32 KillLimit = 50;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|Match") int32 TeamSize = 4;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|Match") EKWAiDifficulty AiDifficulty = EKWAiDifficulty::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|Match") float PlayerPassiveGold = 45.f;
	/** Passive gold payout cadence in seconds (payouts occur every 2.0 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|Match") float PassiveGoldInterval = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|Match") float FountainRegenPct = 0.15f;

	/** Record death, enemy kill credit, team kill points, assists & bounty when a hero dies holding Aegis Backup Core. */
	void RecordAegisHeroDeath(AKWHeroCharacter* Victim, AKWUnitBase* Killer) { HandleHeroKilled(Victim, Killer, true); }

protected:
	void EnsureMarkers();
	void EnterMainMenu();
	void RegisterLobbyPlayer(class AKWPlayerController* PC);
	void RemoveLobbyPlayer(class AKWPlayerController* PC);
	FString ResolvePlayerProfileName(const class AKWPlayerController* PC) const;
	void ApplyPlayerProfileToHero(class AKWPlayerController* PC, AKWHeroCharacter* Hero);
	bool IsLobbyHost(const class AKWPlayerController* PC) const;
	FString GetReconnectKey(const class AKWPlayerController* PC) const;
	void InitOnlineHeartbeatIfConfigured(const FString& InitialPhase);
	FString GetOnlinePhaseString() const;
	void SyncOnlineHeartbeat();
	void ScheduleDedicatedResetIfEmpty(float DelaySeconds);
	void CancelDedicatedReset();
	void ExecuteDedicatedReset();
	void ExecuteDedicatedProcessExit();
	void InitAgonesSidecarIfConfigured(const FString& Options);
	void SendAgonesPost(const TCHAR* EndpointPath);
	void TickAgonesHealth();
	FString BuildMatchResultSummaryJson(uint8 WinningTeam, const FString& Reason) const;
	void PostDedicatedMatchResult(const FString& SummaryJson);
	void TriggerWasmLobbyReturn();
	void LaunchMatchFromHeroSelect();
	void TickHeroSelectTimer();
	void BeginPreMatchCountdown(float Seconds);
	void TickPreMatch();
	void FinishPreMatchAndStartActive();
	void ClearFightOverlayStage();
	void RecomputePreMatchReadyCounts();
	void SyncLobbyBeacon();
	void SetupMatch();
	void SpawnStructures();
	void SpawnHeroes();
	AKWHeroCharacter* SpawnHero(FName ClassId, uint8 Team, int32 Index, bool bPlayer);
	FVector HeroSpawnPoint(uint8 Team, int32 Index) const;
	void EconomyTick();
	void PerfLog();
	void Announce(FName Id, const FText& Title, const FText& Subtitle, const FLinearColor& Color, uint8 Team, int32 Priority, AKWUnitBase* Killer = nullptr, AKWUnitBase* Victim = nullptr);
	void HandleHeroKilled(AKWHeroCharacter* Victim, AKWUnitBase* Killer, bool bAegisRevive = false);
	void AssignHumanPlayerToMatch(class AKWPlayerController* PC);
	uint8 ResolvePlayerChatTeam(const class AKWPlayerController* PC) const;
	void ReplayMatchChatToPlayer(class AKWPlayerController* RecipPC) const;
	int32 CountActiveHumanPlayers(const AController* Exclude = nullptr) const;
	int32 CountSpectators(const AController* Exclude = nullptr) const;
	FVector SnapToGround(const FVector& P, float HalfHeight) const;

	UPROPERTY() TObjectPtr<AKWHeroCharacter> PlayerHero;
	UPROPERTY() TObjectPtr<AKWHeroCharacter> MenuPreviewHero;
	UPROPERTY() TObjectPtr<AKWWaveManager> WaveManager;
	UPROPERTY() TObjectPtr<AKWArenaDirector> ArenaDirector;
	UPROPERTY() TObjectPtr<class AKWFogOfWarManager> FogOfWarManager;
	TArray<FVector> SecretShops;
	bool bThreeLaneMap = false;
	bool bTowersWeakenedAnnounced = false;
	bool bSkybridgeMap = false;
	bool bTropicalUniteMode = false;
	float UniteMatchDurationSec = 600.f;
	UPROPERTY() TArray<TObjectPtr<AKWHeroCharacter>> Heroes;

	FKWArenaMarkers Markers;
	FName SelectedPlayerClass = TEXT("kachi");
	FVector MenuDaisOrigin = FVector::ZeroVector;
	bool bMarkersGathered = false;
	bool bAutoPlay = false;
	bool bForceMatch = false;
	bool bMenuOption = false;
	bool bNoMenuOption = false;
	bool bLanOption = false;
	bool bOnlineOption = false;
	bool bDedicatedLobbyOption = false;
	bool bLobbyOption = false;
	bool bHeroSelectOption = false;
	struct FKWVerifiedPlayerInfo
	{
		FString RawHeroId;
		FName ClassId = TEXT("kachi");
		int32 Team = 0;
	};

	FString OnlineApiUrl;
	FString OnlineRoomId;
	FString OnlineMatchId;
	FString ActiveMatchReportId;
	FString OnlineAuthSecret;
	bool bRequireAuthToken = false;
	/** Dedicated server room password (-KWRoomPass=<pw>, read once in InitGame). Never logged. */
	FString RequiredRoomPassCmdLine;
	/** Password PreLogin requires: dedicated -KWRoomPass, else the listen host's HOST CUSTOM LOBBY password (empty = open). */
	FString GetRequiredRoomPassword() const;
	FString OnlineRoomName;
	FString OnlinePublicEndpoint;
	TMap<FString, FKWVerifiedPlayerInfo> VerifiedPlayersByPlayerId;
	bool bAgonesEnabled = false;
	bool bAgonesShutdownSent = false;
	int32 AgonesHttpPort = 9358;
	bool bWebLobbyAutoJoinChecked = false;
	FString LastMatchSummaryJson;
	TMap<FString, TWeakObjectPtr<AKWHeroCharacter>> DisconnectedHeroesByPlayerId;
	bool bFillWithBots = true;
	uint16 SlotBotMask = 0x03FF;
	bool bLaunchedFromLobby = false;
	bool bSpectateOption = false;
	bool bPassive = false;
	float PassiveGoldAccum = 0.f;
	int32 NextLobbyPlayerId = 1;
	TMap<int32, double> LobbyJoinTimes;
	TArray<FKWMatchChatMessage> MatchChatHistory;
	TMap<TWeakObjectPtr<class AKWPlayerController>, TArray<double>> MatchChatRateTimes;
	int32 NextMatchChatSeq = 0;
	float PreMatchGroundZ = 0.f;
	int32 LastPreMatchCountBeep = 0;
	float TimeScale = 1.f;
	FBox2D CameraBounds = FBox2D(FVector2D(-5400.f, -3800.f), FVector2D(5400.f, 3800.f));
	FTimerHandle EconomyTimer;
	FTimerHandle PerfTimer;
	FTimerHandle HeroSelectTimer;
	FTimerHandle PreMatchTimer;
	FTimerHandle PreMatchFightClearTimer;
	FTimerHandle DedicatedResetTimer;
	FTimerHandle DedicatedExitFallbackTimer;
	FTimerHandle AgonesHealthTimer;
	FTimerHandle WasmLobbyReturnTimer;
	FTimerHandle SurrenderVoteTimer;
	TMap<TWeakObjectPtr<class AKWPlayerController>, bool> SurrenderVotes;
	double SurrenderCooldownUntil[2] = { 0.0, 0.0 };

	// perf accumulators (no allocations)
	int64 PerfFrames = 0;
	double PerfRealSeconds = 0.0;
	double PerfMaxFrame = 0.0;
	uint32 PerfExecDoneMask = 0; // -KWExecAt entries already run
};
