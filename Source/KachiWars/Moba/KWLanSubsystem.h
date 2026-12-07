// Kachi Wars — zero-dependency Local / LAN session manager & UDP subnet room browser.
// Host broadcasts a lightweight UDP beacon on port 17777 (both 255.255.255.255 subnet broadcast and 127.0.0.1 loopback)
// while running an Unreal Listen Server on port 7777. Clients in the Main Menu automatically discover LAN hosts in real time
// or join directly via IPv4 address (e.g. 192.168.1.42 or 127.0.0.1).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KWTypes.h"
#include "KWLanSubsystem.generated.h"

class FSocket;
class APlayerController;

USTRUCT(BlueprintType)
struct KACHIWARS_API FKWLanServerInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FString HostName;
	UPROPERTY(BlueprintReadOnly) FString Address;
	UPROPERTY(BlueprintReadOnly) int32 Port = 7777;
	UPROPERTY(BlueprintReadOnly) int32 TeamSize = 4;
	UPROPERTY(BlueprintReadOnly) int32 KillLimit = 50;
	UPROPERTY(BlueprintReadOnly) int32 PlayerCount = 1;
	UPROPERTY(BlueprintReadOnly) int32 MaxPlayers = 8;
	UPROPERTY(BlueprintReadOnly) FString Phase = TEXT("ACTIVE");
	UPROPERTY(BlueprintReadOnly) FName HostClassId = TEXT("kachi");
	UPROPERTY(BlueprintReadOnly) int32 ProtocolVersion = 1;
	double LastSeenTime = 0.0;

	FString EndpointString() const { return FString::Printf(TEXT("%s:%d"), *Address, Port); }
	bool IsCompatibleBuild() const { return ProtocolVersion == 2; }
};

UCLASS()
class KACHIWARS_API UKWLanSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 GamePort = 7777;
	static constexpr int32 DiscoveryPort = 17777;
	/** Bump whenever replicated UPROPERTY layouts (e.g. AKWGameState) change so Mac/Windows mismatch is flagged cleanly. */
	static constexpr int32 LanProtocolVersion = 2;

	static UKWLanSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Returns false on Web/Wasm builds where raw UDP broadcast sockets and listen servers are unavailable. */
	UFUNCTION(BlueprintCallable, Category = "KW|LAN") static bool IsLanSupportedOnPlatform();

	/** Best non-loopback local IPv4 address for sharing with LAN friends (falls back to 127.0.0.1). */
	UFUNCTION(BlueprintCallable, Category = "KW|LAN") FString GetLocalIPv4() const;

	// ---- Host Listen Server + UDP Beacon ----
	UFUNCTION(BlueprintCallable, Category = "KW|LAN")
	void HostLanMatch(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize, int32 PreferredTeam = -1, bool bOpenRoomLobby = true, bool bFillBots = true);
	void StartHostBeacon(int32 InTeamSize, int32 InKillLimit, FName InHostClass, const FString& InitialPhase = TEXT("ACTIVE"));
	void UpdateHostBeaconStats(int32 InPlayerCount, int32 InMaxPlayers, const FString& InPhase, int32 InTeamSize = 0, int32 InKillLimit = 0);
	FString GetLocalPlayerName() const { return HostName; }
	void StopHostBeacon();
	bool IsHostBeaconActive() const { return bHostingBeacon; }

	// ---- Client LAN Discovery + Direct IP Join ----
	void StartDiscovery();
	void StopDiscovery();
	/** Called from HUD tick while the LAN menu tab is visible (non-blocking UDP poll + stale cleanup). */
	void PollDiscovery();
	const TArray<FKWLanServerInfo>& GetDiscoveredServers() const { return DiscoveredServers; }

	/** Join a LAN host by IP or IP:Port (PreferredTeam: -1 Auto, 0 Red, 1 Blue, 2 Spectator). */
	UFUNCTION(BlueprintCallable, Category = "KW|LAN")
	bool JoinLanMatch(APlayerController* PC, const FString& AddressOrEndpoint, FName ClassId, int32 PreferredTeam = -1);

	/** Join a LAN host directly as a live Broadcast Spectator (does not take a player slot). */
	UFUNCTION(BlueprintCallable, Category = "KW|LAN")
	bool SpectateLanMatch(APlayerController* PC, const FString& AddressOrEndpoint);

	/** Return from a LAN match (host or client) back to the local Main Menu cleanly. */
	UFUNCTION(BlueprintCallable, Category = "KW|LAN")
	void ReturnToLocalMainMenu(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize);

	/** Last status / error message shown inside the Main Menu LAN panel. */
	FString LastStatusMessage;
	double LastStatusTime = 0.0;
	bool bLastStatusIsError = false;
	bool bReturnToLanTab = false;
	bool bIsConnecting = false;
	void SetStatus(const FString& Msg, bool bIsError = false);
	void NotifyEnteredMainMenu();

	/** Persisted player preferences across OpenLevel / ClientTravel. */
	FName PendingClassId = TEXT("kachi");
	int32 PendingPreferredTeam = -1; // -1 = Auto, 0 = Red, 1 = Blue
	FString LastJoinAddress = TEXT("127.0.0.1");

private:
	void SendBeaconOnce();
	bool TickHostBeacon(float DeltaTime);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	FSocket* ListenSocket = nullptr;
	FSocket* SendSocket = nullptr;
	FTSTicker::FDelegateHandle BeaconTicker;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
	TArray<FKWLanServerInfo> DiscoveredServers;

	bool bHostingBeacon = false;
	mutable FString CachedLocalIp;
	mutable double CachedLocalIpTime = -100.0;
	FString HostName;
	int32 HostTeamSize = 4;
	int32 HostKillLimit = 50;
	int32 HostPlayerCount = 1;
	int32 HostMaxPlayers = 8;
	FString HostPhase = TEXT("ACTIVE");
	FName HostClassId = TEXT("kachi");
};
