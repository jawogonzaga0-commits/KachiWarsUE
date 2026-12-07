// Kachi Wars — Online Dedicated / Lobby Server subsystem (HTTP room browser, match orchestration,
// persistent player identity for exact-hero reconnection, server health/ping, and UE 5.9 Web/Wasm readiness).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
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

	bool IsCompatibleBuild() const { return ProtocolVersion == 3; }
};

UCLASS()
class KACHIWARS_API UKWOnlineSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 OnlineProtocolVersion = 3;
	static constexpr const TCHAR* DefaultServerApiUrl = TEXT("http://100.67.151.48:8090");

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

	// ---- Host / Join / Spectate ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void HostOnlineMatch(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize, int32 PreferredTeam = -1, bool bFillBots = true, const FString& MapShortName = TEXT("L_Arena"));

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool JoinOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, FName ClassId, int32 PreferredTeam = -1, const FString& RoomName = TEXT(""), const FString& WsRelayUrl = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool SpectateOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, const FString& RoomName = TEXT(""), const FString& WsRelayUrl = TEXT(""));

	// ---- Reconnect & Session Lifecycle ----
	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool HasReconnectSession() const;

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	FString GetReconnectSummary() const;

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	bool ReconnectToLastMatch(APlayerController* PC);

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void ClearReconnectSession();

	UFUNCTION(BlueprintCallable, Category = "KW|Online")
	void MarkMatchEndedCleanly();

	void NotifyEnteredMainMenu();

	// ---- Active Room Heartbeat (Dedicated Server & Listen Host) ----
	void StartRoomHeartbeat(const FString& InRoomId, const FString& InRoomName, const FString& InEndpoint, const FString& InMapName, int32 InTeamSize, int32 InKillLimit, bool bInFillBots, bool bInDedicated, const FString& InitialPhase = TEXT("LOBBY"));
	void UpdateRoomHeartbeatStats(int32 InPlayerCount, int32 InMaxPlayers, const FString& InPhase, int32 InTeamSize = 0, int32 InKillLimit = 0);
	void StopRoomHeartbeat();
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
	FString GetIniPath() const;
	void LoadConfigFromDisk();
	void SaveConfigToDisk() const;
	static FString NormalizeApiUrl(const FString& RawUrl);
	static FString SanitizeUrlOptionValue(const FString& Raw);
	FString ResolveWsRelayUrl(const FString& RawRelayUrl) const;
	void CancelPendingMenuRequests();

	bool TickRoomHeartbeat(float DeltaTime);
	void SendRoomRegister();
	void SendRoomHeartbeatOnce();
	void SendRoomDelete(const FString& RoomIdToDelete);

	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	// Server & Identity State
	FString ServerApiUrl = DefaultServerApiUrl;
	FString PersistentPlayerId;
	FString LocalPlayerName;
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

	// Active Session & Reconnect State
	bool bOnlineSessionActive = false;
	bool bHostingListenRoom = false;
	bool bHasActiveReconnectSession = false;
	FString LastOnlineEndpoint;
	FString LastOnlineRoomName;
	FString LastWsRelayUrl;

	// Room Heartbeat State (Dedicated Server / Listen Host)
	bool bHeartbeatActive = false;
	double LastHeartbeatSentTime = -100.0;
	FString ActiveRoomId;
	FString ActiveRoomName;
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

	// In-Flight HTTP Requests
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> PingRequest;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> RoomsRequest;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> HostRequest;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> HeartbeatRequest;

	// Engine Failure Delegates
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
