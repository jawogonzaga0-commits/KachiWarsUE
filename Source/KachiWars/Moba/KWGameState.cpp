#include "KWGameState.h"
#include "KWAudioSubsystem.h"
#include "KWEventsSubsystem.h"
#include "KWSkillEffects.h"
#include "KWHeroCharacter.h"
#include "KWMinion.h"
#include "KWArenaDirector.h"
#include "KWNeutralUnit.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AKWGameState::AKWGameState()
{
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.f);
	SetMinNetUpdateFrequency(2.f);
}

void AKWGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWGameState, RedScore);
	DOREPLIFETIME(AKWGameState, BlueScore);
	DOREPLIFETIME(AKWGameState, KillLimit);
	DOREPLIFETIME(AKWGameState, TeamSize);
	DOREPLIFETIME(AKWGameState, AiDifficulty);
	DOREPLIFETIME(AKWGameState, Phase);
	DOREPLIFETIME(AKWGameState, WinningTeam);
	DOREPLIFETIME(AKWGameState, EndReason);
	DOREPLIFETIME(AKWGameState, bFirstBloodTaken);
	DOREPLIFETIME(AKWGameState, ModeName);
	DOREPLIFETIME(AKWGameState, MatchStartTime);
	DOREPLIFETIME(AKWGameState, MatchEndTime);
	DOREPLIFETIME(AKWGameState, NextWaveIn);
	DOREPLIFETIME(AKWGameState, FirstMinionWaveAt);
	DOREPLIFETIME(AKWGameState, NextRuneIn);
	DOREPLIFETIME(AKWGameState, BossRespawnIn);
	DOREPLIFETIME(AKWGameState, ActivePlayerCount);
	DOREPLIFETIME(AKWGameState, SpectatorCount);
	DOREPLIFETIME(AKWGameState, bIsLanMatch);
	DOREPLIFETIME(AKWGameState, SessionTransport);
	DOREPLIFETIME(AKWGameState, LanHostAddress);
	DOREPLIFETIME(AKWGameState, LobbyName);
	DOREPLIFETIME(AKWGameState, LobbyMapName);
	DOREPLIFETIME(AKWGameState, bFillWithBots);
	DOREPLIFETIME(AKWGameState, SlotBotMask);
	DOREPLIFETIME(AKWGameState, PreMatchStage);
	DOREPLIFETIME(AKWGameState, PreMatchStageStartTime);
	DOREPLIFETIME(AKWGameState, PreMatchCountdownEndTime);
	DOREPLIFETIME(AKWGameState, PreMatchCountdownDuration);
	DOREPLIFETIME(AKWGameState, PreMatchReadyHumans);
	DOREPLIFETIME(AKWGameState, PreMatchTotalHumans);
	DOREPLIFETIME(AKWGameState, HeroSelectEndTime);
	DOREPLIFETIME(AKWGameState, HeroSelectDuration);
	DOREPLIFETIME(AKWGameState, LobbyPlayers);
	DOREPLIFETIME(AKWGameState, LobbyChat);
	DOREPLIFETIME(AKWGameState, CameraBoundsMin);
	DOREPLIFETIME(AKWGameState, CameraBoundsMax);
	DOREPLIFETIME(AKWGameState, RedShopLoc);
	DOREPLIFETIME(AKWGameState, BlueShopLoc);
	DOREPLIFETIME(AKWGameState, SecretShops);
	DOREPLIFETIME(AKWGameState, ArenaDirector);
	DOREPLIFETIME(AKWGameState, WorldBoss);
	DOREPLIFETIME(AKWGameState, WorldBossSecondary);
	DOREPLIFETIME(AKWGameState, bUniteMode);
	DOREPLIFETIME(AKWGameState, UniteMatchDuration);
	DOREPLIFETIME(AKWGameState, RedUniteScore);
	DOREPLIFETIME(AKWGameState, BlueUniteScore);
	DOREPLIFETIME(AKWGameState, RedScoreReachedTime);
	DOREPLIFETIME(AKWGameState, BlueScoreReachedTime);
	DOREPLIFETIME(AKWGameState, bFinalTwoMinutes);
	DOREPLIFETIME(AKWGameState, LegendaryBossSpawnRemaining);
	DOREPLIFETIME(AKWGameState, TopObjectiveSpawnRemaining);
	DOREPLIFETIME(AKWGameState, BotObjectiveSpawnRemaining);
	DOREPLIFETIME(AKWGameState, SurrenderTeam);
	DOREPLIFETIME(AKWGameState, SurrenderYesCount);
	DOREPLIFETIME(AKWGameState, SurrenderNoCount);
	DOREPLIFETIME(AKWGameState, SurrenderNeededCount);
	DOREPLIFETIME(AKWGameState, SurrenderEndTime);
	DOREPLIFETIME(AKWGameState, SurrenderInitiatorName);
}

float AKWGameState::GetMatchTime() const
{
	if ((Phase != EKWMatchPhase::Active && Phase != EKWMatchPhase::Ended) || !GetWorld())
	{
		return 0.f;
	}
	const double End = Phase == EKWMatchPhase::Ended ? MatchEndTime : GetServerWorldTimeSeconds();
	return (float)FMath::Max(0.0, End - MatchStartTime);
}

float AKWGameState::GetHeroSelectRemaining() const
{
	if (Phase != EKWMatchPhase::HeroSelect || HeroSelectEndTime <= 0.0)
	{
		return 0.f;
	}
	return (float)FMath::Max(0.0, HeroSelectEndTime - GetServerWorldTimeSeconds());
}

float AKWGameState::GetPreMatchCountdownRemaining() const
{
	if (PreMatchStage != EKWPreMatchStage::Countdown || PreMatchCountdownEndTime <= 0.0)
	{
		return 0.f;
	}
	return (float)FMath::Max(0.0, PreMatchCountdownEndTime - GetServerWorldTimeSeconds());
}

float AKWGameState::GetPreMatchStageElapsed() const
{
	if (PreMatchStage == EKWPreMatchStage::None || PreMatchStageStartTime <= 0.0)
	{
		return 0.f;
	}
	return (float)FMath::Max(0.0, GetServerWorldTimeSeconds() - PreMatchStageStartTime);
}

bool AKWGameState::IsSlotBotEnabled(uint8 Team, int32 SlotIndex) const
{
	if (Team > KWTeam::Blue || SlotIndex < 0 || SlotIndex >= 5)
	{
		return false;
	}
	const uint16 Bit = (uint16)(1u << (Team * 5 + SlotIndex));
	return (SlotBotMask & Bit) != 0;
}

const FKWLobbyPlayer* AKWGameState::FindLobbyPlayer(int32 PlayerId) const
{
	for (const FKWLobbyPlayer& P : LobbyPlayers)
	{
		if (P.PlayerId == PlayerId)
		{
			return &P;
		}
	}
	return nullptr;
}

const FKWLobbyPlayer* AKWGameState::FindSlotOccupant(uint8 Team, int32 SlotIndex) const
{
	for (const FKWLobbyPlayer& P : LobbyPlayers)
	{
		if (P.Team == Team && P.SlotIndex == SlotIndex)
		{
			return &P;
		}
	}
	return nullptr;
}

bool AKWGameState::IsClassLockedOnTeam(uint8 Team, FName ClassId, int32 ExcludePlayerId) const
{
	if (Team > KWTeam::Blue || ClassId.IsNone())
	{
		return false;
	}
	for (const FKWLobbyPlayer& P : LobbyPlayers)
	{
		if (P.Team == Team && P.PlayerId != ExcludePlayerId && P.bLockedIn && P.SelectedClass == ClassId)
		{
			return true;
		}
	}
	return false;
}

TArray<AKWHeroCharacter*> AKWGameState::GetTeamHeroes(uint8 Team) const
{
	TArray<AKWHeroCharacter*> Out;
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		for (AKWHeroCharacter* H : Events->GetHeroes())
		{
			if (H->GetTeam() == Team)
			{
				Out.Add(H);
			}
		}
	}
	return Out;
}

float AKWGameState::GetNextWaveIn() const
{
	return WaveManager.IsValid() ? WaveManager->GetNextWaveIn() : NextWaveIn;
}

float AKWGameState::GetMinionsSpawnIn() const
{
	if (FirstMinionWaveAt <= 0.0 || Phase != EKWMatchPhase::Active)
	{
		return 0.f;
	}
	return (float)FMath::Max(0.0, FirstMinionWaveAt - GetServerWorldTimeSeconds());
}

bool AKWGameState::IsInShopZone(uint8 Team, FVector Location) const
{
	const float X = Location.X;
	const float Y = Location.Y;
	if (!bUniteMode && FMath::Abs(Y) <= KW_M(20.f) && ((Team == KWTeam::Red && X <= -KW_M(47.f)) || (Team == KWTeam::Blue && X >= KW_M(47.f))))
	{
		return true;
	}
	// 3-Lane Cyber Rift, Tropical Unite & general base shop proximity check (base shops sit at corner citadels / home decks)
	const FVector BaseShop = Team == KWTeam::Red ? RedShopLoc : BlueShopLoc;
	if (FVector::Dist2D(BaseShop, Location) <= KW_M(16.f))
	{
		return true;
	}
	for (const FVector& S : SecretShops)
	{
		if (FVector::Dist2D(S, Location) <= KW_M(7.5f))
		{
			return true;
		}
	}
	return false;
}

void AKWGameState::MulticastSpawnVfx_Implementation(FName Name, FVector Location, FRotator Rotation, FLinearColor Color, float Scale, float RadiusCm, bool bHasTarget, FVector Target, float Duration, bool bCovered)
{
	if (HasAuthority())
	{
		return; // Host already spawned locally inside UKWEventsSubsystem::SpawnVfx
	}
	if (const UKWSkillEffectSubsystem* Fx = bCovered ? UKWSkillEffectSubsystem::Get(this) : nullptr; Fx && Fx->IsReady())
	{
		return; // this machine shows the Effekseer effect of the skill instead
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->SpawnVfxLocal(Name, Location, Rotation, Color, Scale, RadiusCm, bHasTarget ? &Target : nullptr, Duration);
	}
}

void AKWGameState::MulticastSkillEffect_Implementation(AKWHeroCharacter* Hero, FName HeroId, EKWSkillSlot Slot, FVector From, FVector To, float Scale, float HitDelay, AActor* Aim)
{
	if (HasAuthority())
	{
		return;
	}
	UKWSkillEffectSubsystem* Fx = UKWSkillEffectSubsystem::Get(this);
	if (const FKWSkillEffectDef* Def = Fx ? UKWSkillEffectSubsystem::Find(HeroId, Slot) : nullptr)
	{
		Fx->PlayLocal(*Def, Hero, From, To, Scale, HitDelay, Aim);
	}
}

void AKWGameState::MulticastDamageEvent_Implementation(const FKWDamageEvent& Event)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnDamage.Broadcast(Event);
	}
}

void AKWGameState::MulticastKillEvent_Implementation(const FKWKillEvent& Event, bool bIsHero)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		if (bIsHero)
		{
			Ev->OnHeroKilled.Broadcast(Event);
		}
		Ev->OnUnitKilled.Broadcast(Event);
	}
}

void AKWGameState::MulticastAnnouncement_Implementation(const FKWAnnouncement& Announcement)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnAnnouncement.Broadcast(Announcement);
	}
}

void AKWGameState::MulticastHeroDied_Implementation(AKWHeroCharacter* Hero, float RespawnSeconds)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnHeroDied.Broadcast(Hero, RespawnSeconds);
	}
}

void AKWGameState::MulticastHeroLevelUp_Implementation(AKWHeroCharacter* Hero, int32 NewLevel)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnHeroLevelUp.Broadcast(Hero, NewLevel);
	}
}

void AKWGameState::MulticastMatchEnd_Implementation(int32 InWinningTeam, const FString& InReason)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnMatchEnd.Broadcast(InWinningTeam, InReason);
	}
}

void AKWGameState::MulticastSkillAudio_Implementation(FName ClassId, EKWSkillSlot Slot, FVector Location, bool bPlayVoice)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlaySkillAudio(ClassId, Slot, Location, bPlayVoice);
	}
}

void AKWGameState::MulticastWorldSfx_Implementation(FName CueId, FVector Location, float PitchScale)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(CueId, Location, PitchScale);
	}
}

void AKWGameState::EnableUniteMode(float DurationSec)
{
	bUniteMode = true;
	UniteMatchDuration = FMath::Max(30.f, DurationSec);
	RedUniteScore = 0;
	BlueUniteScore = 0;
	RedScoreReachedTime = 0.f;
	BlueScoreReachedTime = 0.f;
	bFinalTwoMinutes = false;
	LegendaryBossSpawnRemaining = 0.f;
	TopObjectiveSpawnRemaining = 0.f;
	BotObjectiveSpawnRemaining = 0.f;
	ModeName = NSLOCTEXT("KW", "UniteModeName", "Tropical Unite Arena");
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

float AKWGameState::GetUniteTimeRemaining() const
{
	return FMath::Max(0.f, UniteMatchDuration - GetMatchTime());
}

void AKWGameState::SetFinalTwoMinutes(bool bVal)
{
	if (bFinalTwoMinutes == bVal)
	{
		return;
	}
	bFinalTwoMinutes = bVal;
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

int32 AKWGameState::GetUniteScore(uint8 Team) const
{
	return Team == KWTeam::Red ? RedUniteScore : (Team == KWTeam::Blue ? BlueUniteScore : 0);
}

void AKWGameState::AddUniteScore(uint8 Team, int32 Points)
{
	if (!HasAuthority() || Points <= 0)
	{
		return;
	}
	const float NowMatch = GetMatchTime();
	if (Team == KWTeam::Red)
	{
		RedUniteScore += Points;
		RedScoreReachedTime = NowMatch;
	}
	else if (Team == KWTeam::Blue)
	{
		BlueUniteScore += Points;
		BlueScoreReachedTime = NowMatch;
	}
	else
	{
		return;
	}
	ForceNetUpdate();
}

uint8 AKWGameState::ComputeUniteWinner() const
{
	if (RedUniteScore > BlueUniteScore)
	{
		return KWTeam::Red;
	}
	if (BlueUniteScore > RedUniteScore)
	{
		return KWTeam::Blue;
	}
	// Tie-breaker: whoever reached the tied score FIRST (lower ScoreReachedTime) wins
	if (BlueScoreReachedTime < RedScoreReachedTime)
	{
		return KWTeam::Blue;
	}
	return KWTeam::Red;
}

void AKWGameState::MulticastUniteScore_Implementation(uint8 Team, int32 Points, bool bDoubled, const FString& ScorerName, FVector GoalLoc)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnUniteScore.Broadcast(Team, Points, bDoubled, ScorerName, GoalLoc);
	}
}

void AKWGameState::MulticastGoalBroken_Implementation(uint8 GoalTeam, int32 Tier, FName Lane, FVector GoalLoc)
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnGoalBroken.Broadcast(GoalTeam, Tier, Lane, GoalLoc);
	}
}

void AKWGameState::MulticastFinalStretch_Implementation()
{
	if (HasAuthority())
	{
		return;
	}
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnFinalStretch.Broadcast();
	}
}
