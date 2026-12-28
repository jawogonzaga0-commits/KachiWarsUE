// Kachi Wars — replicated match state (Kill Race): scores, kill limit, phase, clock, LAN metadata,
// and NetMulticast event relays so LAN clients see every spell/laser VFX, combat popup, kill feed entry, and banner.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "KWTypes.h"
#include "KWGameState.generated.h"

class AKWHeroCharacter;
class AKWWorldBoss;
class AKWArenaDirector;
class AKWWaveManager;

UCLASS()
class KACHIWARS_API AKWGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AKWGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintCallable, Category = "KW|Match") int32 GetTeamScore(uint8 Team) const { return Team == KWTeam::Red ? RedScore : Team == KWTeam::Blue ? BlueScore : 0; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") int32 GetKillLimit() const { return KillLimit; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") EKWMatchPhase GetPhase() const { return Phase; }
	/** Match clock in seconds (server-synced game time since match start). */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetMatchTime() const;
	/** -1 while running. */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") int32 GetWinningTeam() const { return WinningTeam; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") FString GetEndReason() const { return EndReason; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsFirstBloodTaken() const { return bFirstBloodTaken; }
	/** All heroes of a team (alive or dead), for scoreboards / portrait strips. */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") TArray<AKWHeroCharacter*> GetTeamHeroes(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") AKWHeroCharacter* GetPlayerHero() const { return PlayerHero.Get(); }
	/** Seconds until the next minion wave. */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetNextWaveIn() const;
	/** Seconds until the first minion wave spawns (League-style minion timer); 0 once minions are out. */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetMinionsSpawnIn() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetNextRuneIn() const { return NextRuneIn; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetBossRespawnIn() const { return BossRespawnIn; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") AKWWorldBoss* GetWorldBoss() const { return WorldBoss.Get(); }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") AKWWorldBoss* GetWorldBossSecondary() const { return WorldBossSecondary.Get(); }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") AKWArenaDirector* GetArenaDirector() const { return ArenaDirector.Get(); }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") FBox2D GetCameraBounds() const { return FBox2D(FVector2D(CameraBoundsMin.X, CameraBoundsMin.Y), FVector2D(CameraBoundsMax.X, CameraBoundsMax.Y)); }
	/** Client-safe shop range check (own base zone or within 7.5 m of a secret shop). */
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsInShopZone(uint8 Team, FVector Location) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsLanMatch() const { return bIsLanMatch; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") EKWSessionTransport GetSessionTransport() const { return SessionTransport; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") int32 GetActivePlayerCount() const { return ActivePlayerCount; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") int32 GetSpectatorCount() const { return SpectatorCount; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetHeroSelectRemaining() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetPreMatchCountdownRemaining() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetPreMatchStageElapsed() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsSlotBotEnabled(uint8 Team, int32 SlotIndex) const;
	const FKWLobbyPlayer* FindLobbyPlayer(int32 PlayerId) const;
	const FKWLobbyPlayer* FindSlotOccupant(uint8 Team, int32 SlotIndex) const;
	bool IsClassLockedOnTeam(uint8 Team, FName ClassId, int32 ExcludePlayerId = 0) const;

	// ---- Pokémon UNITE Point-Based Match Mode (10-min timer, tie-breaker, Final Stretch) ----
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsUniteMode() const { return bUniteMode; }
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") void EnableUniteMode(float DurationSec = 600.f);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") float GetUniteTimeRemaining() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsFinalTwoMinutes() const { return bFinalTwoMinutes; }
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") void SetFinalTwoMinutes(bool bVal);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetUniteScore(uint8 Team) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") void AddUniteScore(uint8 Team, int32 Points);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") uint8 ComputeUniteWinner() const;

	// ---- Multicast event bridges (server -> LAN clients; no-op on server to avoid double-firing) ----
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSpawnVfx(FName Name, FVector Location, FRotator Rotation, FLinearColor Color, float Scale, float RadiusCm, bool bHasTarget, FVector Target, float Duration, bool bCovered);

	/** The Effekseer effect of a cast (KWSkillEffects); machines without Effekseer ignore it and show the Niagara effect. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSkillEffect(class AKWHeroCharacter* Hero, FName HeroId, EKWSkillSlot Slot, FVector From, FVector To, float Scale, float HitDelay, AActor* Aim);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastDamageEvent(const FKWDamageEvent& Event);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastKillEvent(const FKWKillEvent& Event, bool bIsHero);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastAnnouncement(const FKWAnnouncement& Announcement);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastHeroDied(AKWHeroCharacter* Hero, float RespawnSeconds);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastHeroLevelUp(AKWHeroCharacter* Hero, int32 NewLevel);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastMatchEnd(int32 InWinningTeam, const FString& InReason);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSkillAudio(FName ClassId, EKWSkillSlot Slot, FVector Location, bool bPlayVoice);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastWorldSfx(FName CueId, FVector Location, float PitchScale = 1.f);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastUniteScore(uint8 Team, int32 Points, bool bDoubled, const FString& ScorerName, FVector GoalLoc);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastGoalBroken(uint8 GoalTeam, int32 Tier, FName Lane, FVector GoalLoc);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastFinalStretch();

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 RedScore = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 BlueScore = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 KillLimit = 50;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 TeamSize = 4;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") EKWAiDifficulty AiDifficulty = EKWAiDifficulty::Normal;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") EKWMatchPhase Phase = EKWMatchPhase::Lobby;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 WinningTeam = -1;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") FString EndReason;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") bool bFirstBloodTaken = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") FText ModeName = NSLOCTEXT("KW", "KillRace", "Classic Kill Race");

	UPROPERTY(Replicated) double MatchStartTime = 0.0;
	UPROPERTY(Replicated) double MatchEndTime = 0.0;
	UPROPERTY(Replicated) float NextWaveIn = 0.f;
	/** Server world time when the first minion wave spawns (League-style minion timer); 0 = no pending first wave. */
	UPROPERTY(Replicated) double FirstMinionWaveAt = 0.0;
	UPROPERTY(Replicated) float NextRuneIn = 0.f;
	UPROPERTY(Replicated) float BossRespawnIn = 0.f;
	UPROPERTY(Replicated) int32 ActivePlayerCount = 1;
	UPROPERTY(Replicated) int32 SpectatorCount = 0;
	UPROPERTY(Replicated) bool bIsLanMatch = false;
	UPROPERTY(Replicated) EKWSessionTransport SessionTransport = EKWSessionTransport::Local;
	UPROPERTY(Replicated) FString LanHostAddress;
	UPROPERTY(Replicated) FString LobbyName;
	/** Short map name selected in Custom Lobby (L_Arena, L_Arena_3Lane, L_Arena_Skybridge, L_Arena_Tropical). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Lobby") FString LobbyMapName = TEXT("L_Arena");
	UPROPERTY(Replicated) bool bFillWithBots = true;
	/** Per-slot AI bot bitmask: bits 0..4 = Red slots 0..4, bits 5..9 = Blue slots 0..4. */
	UPROPERTY(Replicated) uint16 SlotBotMask = 0x03FF;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") EKWPreMatchStage PreMatchStage = EKWPreMatchStage::None;
	UPROPERTY(Replicated) double PreMatchStageStartTime = 0.0;
	UPROPERTY(Replicated) double PreMatchCountdownEndTime = 0.0;
	UPROPERTY(Replicated) float PreMatchCountdownDuration = 3.0f;
	UPROPERTY(Replicated) int32 PreMatchReadyHumans = 0;
	UPROPERTY(Replicated) int32 PreMatchTotalHumans = 1;
	UPROPERTY(Replicated) double HeroSelectEndTime = 0.0;
	UPROPERTY(Replicated) float HeroSelectDuration = 45.f;
	UPROPERTY(Replicated) TArray<FKWLobbyPlayer> LobbyPlayers;
	UPROPERTY(Replicated) TArray<FKWLobbyChatMessage> LobbyChat;
	UPROPERTY(Replicated) FVector2D CameraBoundsMin = FVector2D(-5400.f, -3800.f);
	UPROPERTY(Replicated) FVector2D CameraBoundsMax = FVector2D(5400.f, 3800.f);
	UPROPERTY(Replicated) FVector RedShopLoc = FVector(-3820.f, 0.f, 0.f);
	UPROPERTY(Replicated) FVector BlueShopLoc = FVector(3820.f, 0.f, 0.f);
	UPROPERTY(Replicated) TArray<FVector> SecretShops;
	UPROPERTY(Replicated) TObjectPtr<AKWArenaDirector> ArenaDirector;
	UPROPERTY(Replicated) TObjectPtr<AKWWorldBoss> WorldBoss;
	UPROPERTY(Replicated) TObjectPtr<AKWWorldBoss> WorldBossSecondary;

	// ---- Pokémon UNITE replicated state ----
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") bool bUniteMode = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float UniteMatchDuration = 600.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") int32 RedUniteScore = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") int32 BlueUniteScore = 0;
	/** Exact match clock (seconds) when each team reached its current score (tie-breaker: lower wins). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float RedScoreReachedTime = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float BlueScoreReachedTime = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") bool bFinalTwoMinutes = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float LegendaryBossSpawnRemaining = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float TopObjectiveSpawnRemaining = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float BotObjectiveSpawnRemaining = 0.f;

	// ---- Team Surrender Vote replicated state ----
	/** Team currently holding a surrender vote (0 = Red, 1 = Blue, 255 = none). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") uint8 SurrenderTeam = 255;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 SurrenderYesCount = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 SurrenderNoCount = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") int32 SurrenderNeededCount = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") double SurrenderEndTime = 0.0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Match") FString SurrenderInitiatorName;
	UFUNCTION(BlueprintCallable, Category = "KW|Match") bool IsSurrenderVoteActive() const { return Phase == EKWMatchPhase::Active && SurrenderTeam <= 1 && SurrenderEndTime > 0.0; }
	UFUNCTION(BlueprintCallable, Category = "KW|Match") float GetSurrenderRemaining() const { return IsSurrenderVoteActive() ? (float)FMath::Max(0.0, SurrenderEndTime - GetServerWorldTimeSeconds()) : 0.f; }

	int32 Unanswered[2] = { 0, 0 };
	TWeakObjectPtr<AKWHeroCharacter> PlayerHero;
	TWeakObjectPtr<AKWWaveManager> WaveManager;
};
