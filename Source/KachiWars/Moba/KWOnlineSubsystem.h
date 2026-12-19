// Kachi Wars — Online Dedicated / Lobby Server subsystem (HTTP room browser, match orchestration,
// persistent player identity for exact-hero reconnection, server health/ping, and UE 5.9 Web/Wasm readiness).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Templates/Function.h"
#include "Interfaces/IHttpRequest.h"
#include "KWTypes.h"
#include "KWOnlineSubsystem.generated.h"

class APlayerController;
class UNetDriver;

USTRUCT(BlueprintType)
struct KACHIWARS_API FKWOnlineRoomInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FString RoomId;
	UPROPERTY(BlueprintReadOnly) FString RoomName;
	UPROPERTY(BlueprintReadOnly) FString HostName;
	UPROPERTY(BlueprintReadOnly) FString ConnectEndpoint;
	UPROPERTY(BlueprintReadOnly) FString WsRelayUrl;
	UPROPERTY(BlueprintReadOnly) FString MapName = TEXT("L_Arena");
	UPROPERTY(BlueprintReadOnly) FString Phase = TEXT("LOBBY");
	UPROPERTY(BlueprintReadOnly) FName HostClassId = TEXT("kachi");
	UPROPERTY(BlueprintReadOnly) int32 TeamSize = 4;
	UPROPERTY(BlueprintReadOnly) int32 KillLimit = 50;
	UPROPERTY(BlueprintReadOnly) int32 PlayerCount = 1;
	UPROPERTY(BlueprintReadOnly) int32 MaxPlayers = 8;
	UPROPERTY(BlueprintReadOnly) int32 ProtocolVersion = 3;
	UPROPERTY(BlueprintReadOnly) bool bIsDedicated = true;
	UPROPERTY(BlueprintReadOnly) bool bFillBots = true;
	/** Password-locked custom room: the list blanks ConnectEndpoint / WsRelayUrl, join via POST /api/rooms/:id/join-token. */
	UPROPERTY(BlueprintReadOnly) bool bHasPassword = false;

	bool IsCompatibleBuild() const { return ProtocolVersion == 3; }
};

UCLASS()
class KACHIWARS_API UKWOnlineSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 OnlineProtocolVersion = 3;
	static constexpr const TCHAR* DefaultServerApiUrl = TEXT("https://game.pcworth.com");

	static UKWOnlineSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ---- Server Endpoint & Persistent Identity ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetServerApiUrl() const { return ServerApiUrl; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void SetServerApiUrl(const FString& InUrl, bool bSaveToDisk = true);

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetPersistentPlayerId() const { return PersistentPlayerId; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetLocalPlayerName() const { return LocalPlayerName; }

	/** Verified PC Worth Profile / IGN (from PC Worth SSO, Web Lobby, -KWName=, or saved profile; empty for anonymous guests). */
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetExplicitProfileName() const { return ExplicitProfileName; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool HasExplicitProfileName() const { return !ExplicitProfileName.IsEmpty(); }

	/** Update the local player / PC Worth Profile name (and push live to the active PlayerController/Hero). */
	void SetLocalPlayerName(const FString& InName, bool bIsExplicitProfile = true);

	/** Re-read live PC Worth Profile / IGN from browser DOM/storage (Wasm) and push to active hero if changed. */
	bool RefreshProfileNameFromBrowser();

	// ---- Server Health & Ping ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void PingServer();

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool IsServerReachable() const { return bServerReachable; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool IsPinging() const { return bIsPinging; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	int32 GetServerPingMs() const { return ServerPingMs; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool IsServerDedicatedCapable() const { return bServerDedicatedCapable; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool IsServerWasmReady() const { return bServerWasmReady; }

	// ---- Online Room Browser ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void RefreshRooms();

	void PollOnlineMenu(float DeltaSeconds);

	const TArray<FKWOnlineRoomInfo>& GetRooms() const { return Rooms; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool IsRefreshingRooms() const { return bIsRefreshingRooms; }

	// ---- Matchmaking Queue (League-of-Legends Style Quick Play) ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void JoinMatchmakingQueue(UObject* WorldContext, FName ClassId, int32 TeamSize, int32 KillLimit, bool bFillBots = true, const FString& MapShortName = TEXT("L_Arena"));

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void CancelMatchmakingQueue();

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool IsInMatchmakingQueue() const { return bInMatchmakingQueue; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	int32 GetMatchmakingQueueCount() const { return MatchmakingQueueCount; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	int32 GetMatchmakingTargetCount() const { return MatchmakingTargetCount; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	float GetMatchmakingElapsedSec() const { return MatchmakingElapsedSec; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetMatchmakingStatusText() const { return MatchmakingStatusText; }

	// ---- Host / Join / Spectate ----
	/** RoomPassword: optional Host Custom Lobby password (empty = open room, else 4-24 chars, see IsValidRoomPassword). */
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void HostOnlineMatch(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize, int32 PreferredTeam = -1, bool bFillBots = true, const FString& MapShortName = TEXT("L_Arena"), const FString& RoomPassword = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool JoinOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, FName ClassId, int32 PreferredTeam = -1, const FString& RoomName = TEXT(""), const FString& WsRelayUrl = TEXT(""), const FString& MatchToken = TEXT(""), const FString& RawHeroId = TEXT(""), const FString& InMatchId = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool SpectateOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, const FString& RoomName = TEXT(""), const FString& WsRelayUrl = TEXT(""));

	// ---- Password-Locked Custom Rooms ----
	static constexpr int32 RoomPasswordMinLen = 4;
	static constexpr int32 RoomPasswordMaxLen = 24;
	/** Letters, digits and - _ . ! @ (same rule as the lobby server). */
	static bool IsAllowedRoomPasswordChar(TCHAR Ch);
	/** Empty (open room) or 4-24 allowed characters. */
	static bool IsValidRoomPassword(const FString& Password);

	/**
	 * Joins (or spectates, PreferredTeam == 2) a password-locked room: POST /api/rooms/:roomId/join-token with the
	 * password, then travels with the returned endpoint / relay / match token and ?KWRoomPass=. Progress and errors
	 * are exposed through IsRoomJoinPending() / GetRoomJoinError() for the HUD password prompt.
	 */
	void JoinLockedRoom(APlayerController* PC, const FString& RoomId, const FString& RoomName, FName ClassId, int32 PreferredTeam, const FString& Password);
	/** Same for an open dedicated room (bOpenRoom: no password): its match server only lets players in with a signed token. Errors go to the status line. */
	void JoinRoomWithToken(APlayerController* PC, const FString& RoomId, const FString& RoomName, FName ClassId, int32 PreferredTeam, const FString& Password, bool bOpenRoom);
	/** Drops an in-flight join-token request (password prompt CANCEL / Esc) so it cannot start a travel later. */
	void CancelLockedRoomJoin();
	bool IsRoomJoinPending() const { return bRoomJoinPending; }
	const FString& GetRoomJoinError() const { return RoomJoinError; }
	void ClearRoomJoinError() { RoomJoinError.Reset(); }

	/** Password of the listen room this client is hosting (empty = open). Cleared when hosting stops. */
	const FString& GetHostedRoomPassword() const { return HostedRoomPassword; }
	bool IsHostingListenRoom() const { return bHostingListenRoom; }

	/** Room password sent as ?KWRoomPass= on the next JoinOnlineMatch travel (consumed and cleared by it). */
	FString PendingRoomPass;

	// ---- Out-of-Game Web Lobby (App A) <-> UE 5.9 Wasm Arena (App B) Handoff ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool TryAutoJoinFromWebLobby(APlayerController* PC);

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void NotifyWebLobbyMatchEnded(const FString& SummaryJson);

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool IsLaunchedFromWebLobby() const { return bLaunchedFromWebLobby; }

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetActiveWebMatchId() const { return ActiveWebMatchId; }

	// ---- Reconnect & Session Lifecycle ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool HasReconnectSession() const;

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetReconnectSummary() const;

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool ReconnectToLastMatch(APlayerController* PC);

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void ClearReconnectSession();

	/**
	 * Asks the lobby server (GET /api/matchmaking/active) whether this player still belongs to a running match and,
	 * if so, arms the RECONNECT session with the room and a freshly signed match token. Works after a restart or a
	 * page refresh because the server, not this process, remembers the match.
	 * OnDone(bServerAnswered, bActive) is optional.
	 */
	void QueryActiveMatchFromServer(TFunction<void(bool, bool)> OnDone = nullptr);

	/** Gives up the reconnect slot on the server (the hero stays AI-controlled) and clears the local session. */
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void AbandonReconnectSession();

	/** True once after the server reported a match to rejoin; the main menu uses it to open the ONLINE tab. */
	bool ConsumeReconnectFoundNotice();

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void MarkMatchEndedCleanly();

	void NotifyEnteredMainMenu();

	// ---- Active Room Heartbeat (Dedicated Server & Listen Host) ----
	void StartRoomHeartbeat(const FString& InRoomId, const FString& InRoomName, const FString& InEndpoint, const FString& InMapName, int32 InTeamSize, int32 InKillLimit, bool bInFillBots, bool bInDedicated, const FString& InitialPhase = TEXT("LOBBY"), const FString& InMatchId = FString());
	void SetActiveRoomName(const FString& InRoomName, const FString& InHostName = TEXT(""));
	void UpdateRoomHeartbeatStats(int32 InPlayerCount, int32 InMaxPlayers, const FString& InPhase, int32 InTeamSize = 0, int32 InKillLimit = 0, const FString& InMapName = FString());
	void StopRoomHeartbeat(TFunction<void()> OnComplete = nullptr);
	bool IsRoomHeartbeatActive() const { return bHeartbeatActive; }
	FString GetActiveRoomId() const { return ActiveRoomId; }
	FString GetActiveEndpoint() const { return ActiveEndpoint; }

	// ---- UI Status & Navigation State ----
	FString LastStatusMessage;
	double LastStatusTime = 0.0;
	bool bLastStatusIsError = false;
	bool bReturnToOnlineTab = false;
	bool bIsConnecting = false;
	void SetStatus(const FString& Msg, bool bIsError = false);

	/** Persisted player preferences across ClientTravel / Reconnect. */
	FName PendingClassId = TEXT("kachi");
	int32 PendingPreferredTeam = -1;

private:
	/** Windows / desktop: online game traffic through the server's WebSocket relay (see KWWsUdpBridge.h). */
	TSharedPtr<class FKWWsUdpBridge> RelayBridge;
	using FKWHttpCallback = TFunction<void(bool /*bSucceeded*/, int32 /*StatusCode*/, const FString& /*ResponseBody*/)>;

	struct FKWHttpRequestHandle
	{
		TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> NativeRequest;
		int32 WasmRequestId = 0;

		bool IsValid() const { return NativeRequest.IsValid() || WasmRequestId > 0; }
		void Reset()
		{
			NativeRequest.Reset();
			WasmRequestId = 0;
		}
	};

	struct FKWPendingWasmHttpRequest
	{
		int32 Id = 0;
		double DeadlineSeconds = 0.0;
		FKWHttpCallback Callback;
	};

	FKWHttpRequestHandle SendJsonHttpRequest(const FString& Verb, const FString& FullUrl, const FString& JsonBody, float TimeoutSec, FKWHttpCallback Callback);
	void CancelHttpRequest(FKWHttpRequestHandle& Handle);
	bool TickWasmHttpRequests(float DeltaTime);

	FString GetIniPath() const;
	FString GetEffectiveDefaultServerApiUrl() const;
	void LoadConfigFromDisk();
	void SaveConfigToDisk() const;
	static FString NormalizeApiUrl(const FString& RawUrl, const FString& FallbackUrl = FString());
	static FString SanitizeUrlOptionValue(const FString& Raw);
	FString ResolveWsRelayUrl(const FString& RawRelayUrl) const;
	void CancelPendingMenuRequests();

	// Matchmaking Queue Internals
	void PollMatchmakingStatus();
	bool TickMatchmakingQueue(float DeltaTime);
	void HandleMatchmakingResponse(const FString& ResponseBody, bool bFromJoin);
	void StopMatchmakingLocalState();
	void CancelMatchmakingQueueInternal(bool bSetCancelledStatus);

	bool TickRoomHeartbeat(float DeltaTime);
	void SendRoomRegister();
	void SendRoomHeartbeatOnce();
	void SendRoomDelete(const FString& RoomIdToDelete, TFunction<void()> OnComplete = nullptr);
	void HandleRoomClosedByRegistry(int32 StatusCode);
	bool TickWasmRemoteMatchEnd(float DeltaTime);
	bool TickWasmProfileSync(float DeltaTime);
	void FetchAuthenticatedProfileIfNeeded();
	void PushProfileNameToActiveController();
	FString BuildClientMatchEndSummaryJson(UWorld* World) const;

	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	// Server & Identity State
	FString ServerApiUrl = DefaultServerApiUrl;
	FString BrowserOriginApiUrl;
	FString PersistentPlayerId;
	FString LocalPlayerName;
	FString ExplicitProfileName;
	bool bProfileFetchAttempted = false;
	FString ServerWsRelayPath;
	FString ServerPublicHost;

	// Health & Discovery State
	bool bServerReachable = false;
	bool bIsPinging = false;
	int32 ServerPingMs = -1;
	bool bServerDedicatedCapable = false;
	bool bServerWasmReady = false;

	bool bIsRefreshingRooms = false;
	bool bIsCreatingRoom = false;
	bool bHasDoneInitialMenuPoll = false;
	float MenuPollAccumulator = 0.f;
	TArray<FKWOnlineRoomInfo> Rooms;

	// Matchmaking Queue State
	bool bInMatchmakingQueue = false;
	bool bIsPollingMatchmaking = false;
	int32 MatchmakingQueueCount = 0;
	int32 MatchmakingTargetCount = 2;
	float MatchmakingElapsedSec = 0.f;
	double MatchmakingQueueStartWallTime = 0.0;
	// Wall-clock time (FPlatformTime::Seconds) of the last /status poll. The FTSTicker delegate receives the
	// frame DeltaTime, not the time since its previous call, so poll pacing must use the wall clock.
	double LastMatchmakingPollWallTime = 0.0;
	int32 MatchmakingConsecutiveFailures = 0;
	// Wall-clock time of the first consecutive 'matched' reply whose room this client cannot reach (0 = none).
	// The server keeps returning the same record, so after a grace period the client leaves and reports an error.
	double MatchmakingUnreachableSinceWallTime = 0.0;
	FString MatchmakingStatusText;
	TWeakObjectPtr<UWorld> MatchmakingWorld;
	FName MatchmakingClassId = TEXT("kachi");
	int32 MatchmakingTeamSize = 4;
	int32 MatchmakingKillLimit = 50;
	bool bMatchmakingFillBots = true;
	FString MatchmakingMapName = TEXT("L_Arena");
	FTSTicker::FDelegateHandle MatchmakingTickerHandle;

	// Active Session & Reconnect State
	bool bOnlineSessionActive = false;
	bool bHostingListenRoom = false;
	bool bHasActiveReconnectSession = false;
	FString LastOnlineEndpoint;
	FString LastOnlineRoomName;
	FString LastWsRelayUrl;
	FString LastMatchToken;
	FString LastRawHeroId;
	/** Room password of the last joined room (re-sent as ?KWRoomPass= on RECONNECT). Never logged. */
	FString LastRoomPass;
	/** The reconnect session came from the server's /api/matchmaking/active (so the server can also end it). */
	bool bReconnectSessionFromServer = false;
	bool bReconnectFoundNotice = false;
	FString ReconnectMatchId;
	/** Arms the reconnect session from a server handoff (+ optional room object). False when it cannot be joined from this client. */
	bool ApplyReconnectHandoff(const TSharedPtr<class FJsonObject>& Root);
	bool JoinFromReconnectSession(APlayerController* PC);

	// Web Lobby (App A) Handoff State
	bool bWebLobbyAutoJoinAttempted = false;
	bool bLaunchedFromWebLobby = false;
	bool bWebLobbyMatchEndNotified = false;
	FString ActiveWebMatchId;
	double WasmRemoteMatchEndObservedAt = -1.0;
	FTSTicker::FDelegateHandle WasmRemoteMatchEndTickerHandle;

	// Room Heartbeat State (Dedicated Server / Listen Host)
	bool bHeartbeatActive = false;
	double LastHeartbeatSentTime = -100.0;
	FString ActiveRoomId;
	FString ActiveMatchId;
	FString ActiveRoomName;
	FString ActiveRoomHostName;
	FString ActiveEndpoint;
	FString ActiveMapName = TEXT("L_Arena");
	FString ActivePhase = TEXT("LOBBY");
	int32 ActiveTeamSize = 4;
	int32 ActiveKillLimit = 50;
	int32 ActivePlayerCount = 1;
	int32 ActiveMaxPlayers = 8;
	bool bActiveFillBots = true;
	bool bActiveDedicated = false;
	FTSTicker::FDelegateHandle HeartbeatTicker;

	// Password-Locked Custom Rooms (never logged)
	/** Listen host: password typed into HOST CUSTOM LOBBY (sent on create / register / heartbeat). */
	FString HostedRoomPassword;
	/** Dedicated server: -KWRoomPass=<pw> from the command line (read once in Initialize). */
	FString DedicatedRoomPassword;
	/** Password advertised in register / heartbeat bodies for the active room (empty = open room). */
	FString GetAdvertisedRoomPassword() const;
	bool bRoomJoinPending = false;
	/** The join-token answer is being used right now: JoinOnlineMatch must not ask for another one. */
	bool bJoinTokenAnswered = false;
	FString RoomJoinError;

	// In-Flight HTTP Requests (unified Win64 FHttpModule + Wasm browser fetch() handles)
	FKWHttpRequestHandle PingRequest;
	FKWHttpRequestHandle RoomsRequest;
	FKWHttpRequestHandle HostRequest;
	FKWHttpRequestHandle HeartbeatRequest;
	FKWHttpRequestHandle MatchmakingRequest;
	FKWHttpRequestHandle ActiveMatchRequest;
	FKWHttpRequestHandle RoomJoinRequest;
	FKWHttpRequestHandle ProfileRequest;
	TArray<FKWPendingWasmHttpRequest> PendingWasmRequests;
	FTSTicker::FDelegateHandle WasmHttpTickerHandle;
	FTSTicker::FDelegateHandle WasmProfileSyncTickerHandle;

	// Engine Failure Delegates
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
