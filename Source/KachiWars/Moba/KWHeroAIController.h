// Kachi Wars — controller for every hero (player Kachi included).
// Executes orders (move / attack unit) on a 0.1 s timer and, when the brain is enabled (bots, -KWAutoPlay), runs the spec §4
// "balanced" utility brain on a think timer (normal profile 0.42 s):
//   shop (every 5.5 s in shop range, class build with auto-forge) / potion < 45 % HP
//   1. retreat < 22 % HP to the fountain (Flash Step / Blink away from heroes < 9.5 m, recall when safe), heal there to 82 %
//   2. power rune within 22 m
//   3. engage the best enemy hero within 19 m x aggression (score = missing HP x 35 + (22 - d) x 1.4 => focus low targets)
//      when the local fight is winnable (TeamPowerNear: level, HP, bulk, items of everyone in the fight; low-HP targets are
//      always taken), otherwise fall back to the nearest ally group; ranged forms kite melee targets between shots;
//      supports heal / shield allies
//   4. world boss (Lv >= 10, HP >= 65 %, within 34 m — or join allies already on it); dodges the cleave telegraph
//   5. tier-1 neutral camps within 26 m (max 2 bots per camp)
//   6. skirmish: hunt an enemy hero within 32 m when the group is stronger   7. minions within 18 m
//   8. teleport pad out of base   9. advance to the centre along the bot's lane
//   recall trips to shop when rich; skills F -> R -> D -> Q -> W -> E (R/F on heroes / boss only).
// Kill Race sanity rules: never fight inside the enemy base deck (IsInEnemyBase), fight back when already engaged,
// regroup at the fountain while allies respawn / hold when a stronger group waits outside, rally before patrolling alone.
#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "KWTypes.h"
#include "KWHeroAIController.generated.h"

class AKWHeroCharacter;
class AKWUnitBase;
class AKWArenaDirector;
class AKWGameState;
class AKWGoalZone;
class UKWEventsSubsystem;

UENUM(BlueprintType)
enum class EKWOrder : uint8
{
	None,
	Move,
	Attack,
	AttackMove,
};

/** What the brain is doing (debug / UI ally status). */
UENUM(BlueprintType)
enum class EKWBotGoal : uint8
{
	Idle,
	Retreat,
	Rune,
	FightHero,
	Boss,
	Camp,
	Minions,
	Teleport,
	Advance,
	Recall,
	Score,
	EnergyOrb,
	/** Answering an attack on an ally (the player first): fight its attacker, or join the ally on a boss / its target. */
	Defend,
};

/** AI difficulty profile (spec §4, "normal" defaults). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWBotProfile
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ThinkInterval = 0.42f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float SkillCastChance = 0.72f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float FlashDodgeChance = 0.48f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ParryChance = 0.22f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float RetreatHpPct = 0.22f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Aggression = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float PassiveGoldPerSec = 28.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float PassiveXpPerSec = 13.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ShopInterval = 5.5f;
};

UCLASS()
class KACHIWARS_API AKWHeroAIController : public AAIController
{
	GENERATED_BODY()

public:
	AKWHeroAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	AKWHeroCharacter* GetHero() const;

	// ---------------- orders (player input and brain) ----------------
	UFUNCTION(BlueprintCallable, Category = "KW|AI") void IssueMove(FVector Destination);
	UFUNCTION(BlueprintCallable, Category = "KW|AI") void IssueAttack(AKWUnitBase* Target);
	/** Player A key on a target: attack it, then keep going on the next minion / tower / building / hero nearby once it dies. */
	void IssueAttackAndRetarget(AKWUnitBase* Target, bool bHeroesOnly);
	UFUNCTION(BlueprintCallable, Category = "KW|AI") void IssueAttackMove(FVector Destination, bool bHeroesOnly = false);
	UFUNCTION(BlueprintCallable, Category = "KW|AI") void IssueStop(bool bInHoldPosition = false);
	/** Player S key: plant the feet, but a target that is already being attacked (and in range) keeps being attacked without chasing. */
	void IssueStopKeepAttack();
	void ClearHoldPosition() { bHoldPosition = false; }
	/** Drops a Move order (stops walking) but keeps an Attack order chasing its target (Flash Step / Guard / Blink). */
	void ClearMoveOrder();
	/** Player heroes (brain off) stand still after casting a skill: clears move and attack orders. Bots: no-op. */
	void StopAfterSkillCast();
	EKWOrder GetOrder() const { return Order; }
	AKWUnitBase* GetOrderTarget() const { return OrderTarget.Get(); }

	/** Bots and -KWAutoPlay: the utility brain issues orders. */
	UFUNCTION(BlueprintCallable, Category = "KW|AI") void SetBrainEnabled(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = "KW|AI") bool IsBrainEnabled() const { return bBrainEnabled; }
	UFUNCTION(BlueprintCallable, Category = "KW|AI") EKWBotGoal GetGoal() const { return Goal; }
	/** Camp index the bot is farming (AKWArenaDirector::GetCamps) or -1. */
	int32 GetClaimedCamp() const { return ClaimedCamp; }
	void SetFrozen(bool bInFrozen);
	void OnHeroRespawned();
	/** Build tuned bot profile for Easy / Normal / Hard / Extreme AI difficulty. */
	static FKWBotProfile MakeProfile(EKWAiDifficulty Difficulty);
	/** Apply difficulty profile and refresh active think cadence immediately. */
	UFUNCTION(BlueprintCallable, Category = "KW|AI") void ApplyDifficulty(EKWAiDifficulty Difficulty);
	/** Configure 3-lane waypoint path and enemy fountain location for 3-Lane Cyber Rift navigation. */
	void SetThreeLanePath(const TArray<FVector>& InWaypoints, const FVector& InEnemyFountain);
	/** Configure single-lane Skybridge ARAM navigation, bridge clamping (±64 m x ±10.8 m) and tower/nexus pushing. */
	void SetSkybridgeMode(const FVector& InEnemyFountain);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|AI") FKWBotProfile Profile;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KW|AI") EKWAiDifficulty AiDifficulty = EKWAiDifficulty::Normal;
	/** Lane offset (cm, Y) so bots spread out when advancing. */
	float LaneY = 0.f;

protected:
	void UpdateOrder();
	void Think();
	void ThinkUnite(AKWHeroCharacter* Hero, AKWGameState* GS, AKWArenaDirector* Director, UKWEventsSubsystem* Events, double Now);
	bool IsGoalUnlockedForAttack(const AKWGoalZone* TargetGoal, const AKWArenaDirector* Director) const;
	AKWGoalZone* FindBestScorableEnemyGoal(const AKWHeroCharacter* Hero, const AKWArenaDirector* Director, bool& bOutWeakened) const;
	bool TryUseSkills(AKWUnitBase* Target, bool bHeroTarget, bool bTeamFocus = false);
	bool TrySupportSkills(AKWHeroCharacter* PriorityAlly = nullptr);
	void MoveTowards(const FVector& Dest, float Acceptance, bool bStopOnOverlap = true);
	void ApproachToAttack(class AKWHeroCharacter* Hero, const class AKWUnitBase* Target, float Range);
	AKWHeroCharacter* PickHeroTarget(float RadiusCm) const;
	/** True when Hero is actively controlled by a human player (not bot brain / autoplay). */
	static bool IsHumanControlledHero(const AKWHeroCharacter* H);
	/** True when Location sits inside an alive enemy Defense Tower's range with no allied minions tanking it. */
	bool IsUnderUntankedEnemyTower(uint8 MyTeam, const FVector& Location) const;
	/** Score an enemy hero for shared team focus-fire (low HP, stunned, human target, peeling for allies, squad focus). */
	float ScoreHeroTarget(const AKWHeroCharacter* Me, const AKWHeroCharacter* Enemy, const UKWEventsSubsystem* Events, const AKWHeroCharacter* PriorityAlly = nullptr) const;
	/** Find the highest-priority enemy hero fighting or being targeted by an allied hero (strongly prioritizes helping human players & team kills). */
	AKWHeroCharacter* FindAllyAssistTarget(float MaxAssistDistCm, AKWHeroCharacter*& OutAssistedAlly, bool& bOutUrgentRescue) const;
	/** Defend-ally priority: an enemy unit (hero, boss, camp, minion) that hit an allied hero in the last few seconds, or the
	 *  hero / boss the player is attacking. Player hero: 42 m response radius; allied bots: 24 m. Leash: the attacker must stay
	 *  within 16 m of the defended ally. Towers and units in the enemy base are ignored. */
	AKWUnitBase* FindDefendTarget(AKWHeroCharacter*& OutAlly) const;
	/** Runs the defend-ally priority; true when it issued an order. */
	bool TryDefendAlly(AKWHeroCharacter* Hero, double Now);
	/** Find an active non-fountain ally to rally / push with (prefers active human player outside base, else forward squad ally). */
	AKWHeroCharacter* FindActiveRallyAlly(float MaxDistCm) const;
	/** Shared combat execution (Guard, Limit Burst, offensive kill-secure Flash, Support heal/shield, combo skills, Attack). */
	void ExecuteHeroCombat(AKWHeroCharacter* Hero, AKWHeroCharacter* Target, AKWHeroCharacter* PriorityAlly, bool bTeamFocus);
	/** True when Location is inside the enemy base deck of MyTeam (bots never fight in there). */
	bool IsInEnemyBase(uint8 MyTeam, const FVector& Location) const;
	void TryShop(double Now);
	/** Next class-build item not owned yet (NAME_None when the build is complete). */
	FName NextBuildItem() const;
	bool TryEscape(const FVector& AwayFrom);
	int32 CountHeroesNear(uint8 Team, const FVector& Center, float Radius) const;
	int32 CountAlliesOnCamp(int32 CampIndex) const;
	/** Fight strength estimate: (level + 4) x (0.3 + 0.7 HP%) x (1 + item value / 40k). */
	static float HeroPower(const AKWHeroCharacter* H);
	/** Sum of HeroPower of live heroes of Team within Radius of Center (+ AlwaysInclude wherever it is). */
	float TeamPowerNear(uint8 Team, const FVector& Center, float Radius, const AKWHeroCharacter* AlwaysInclude) const;
	/** Fight strength including allies already in FightRadius (100%) plus converging healthy allies in ConvergeRadius (65%). */
	float TeamPowerConverging(uint8 Team, const FVector& Center, float FightRadius, float ConvergeRadius, const AKWHeroCharacter* AlwaysInclude) const;
	/** Where to fall back to when a fight is lost: the nearest ally away from Danger, else toward the fountain. */
	FVector FallbackPoint(const FVector& Danger) const;
	bool IsAllyFightingBoss(const FVector& BossLoc) const;
	AKWArenaDirector* GetDirector() const;
	void MoveGoal(const FVector& Dest, EKWBotGoal InGoal);
	/** Attack Target if visible through Fog of War, otherwise walk toward Target's location until revealed (prevents FoW camp/boss freeze). */
	void IssueAttackOrApproach(AKWUnitBase* Target, EKWBotGoal InGoal);
	/** Stuck recovery: a bot that wants to move but made no progress for 1.6 s snaps back onto the navmesh when it is wedged
	 *  off it, otherwise marks its target / destination unreachable for a few seconds so the brain picks something else. */
	void CheckStuck(AKWHeroCharacter* Hero, double Now);
	bool IsUnreachable(const AActor* A) const;
	/** Nearest enemy unit of Kind within Radius that is not marked unreachable (and not inside the enemy base). */
	AKWUnitBase* FindNearestReachableEnemy(uint8 Team, const FVector& Center, float Radius, EKWUnitKind Kind) const;
	/** Shared per-team plan (refreshed every 1.5 s by whichever bot thinks first): Hunt a beatable visible enemy together,
	 *  Regroup (fall back as a group) when out-powered, otherwise Sweep the map as a squad (camps, runes, centre, flanks,
	 *  last seen enemy). Returns false when there is nothing for the team to do (never in practice). */
	bool ExecuteTeamPlan(AKWHeroCharacter* Hero, UKWEventsSubsystem* Events, AKWArenaDirector* Director, double Now, bool bHuntOnly);
	void UpdateTeamPlan(AKWHeroCharacter* Hero, UKWEventsSubsystem* Events, AKWArenaDirector* Director, double Now);
	/** Formation offset of this bot around a rally point (stable per bot, ~3.4 m ring). */
	FVector FormationOffset(const AKWHeroCharacter* Hero) const;

	EKWOrder Order = EKWOrder::None;
	FVector OrderLocation = FVector::ZeroVector;
	TWeakObjectPtr<AKWUnitBase> OrderTarget;
	FVector LastMoveDest = FVector(BIG_NUMBER);
	/** Nav-projected (and Skybridge-clamped) point of the last MoveToLocation / direct move (a click inside a wall ends here). */
	FVector LastNavDest = FVector(BIG_NUMBER);
	double LastMoveTime = -10.0;
	bool bBrainEnabled = false;
	bool bHoldPosition = false;
	bool bAttackMoveHeroesOnly = false;
	/** The current Attack / AttackMove came from A on a target: when it dies, pick the next one from where the hero stands. */
	bool bRetargetAfterKill = false;
	bool bRetreating = false;
	bool bFrozen = false;
	bool bThreeLaneMode = false;
	bool bSkybridgeMode = false;
	TArray<FVector> ThreeLanePath;
	int32 ThreeLaneWpIdx = 0;
	FVector EnemyFountainLoc = FVector::ZeroVector;
	EKWBotGoal Goal = EKWBotGoal::Idle;
	int32 ClaimedCamp = INDEX_NONE;
	double NextShopTime = 0.0;
	double NextRecallCheck = 0.0;
	/** -KWBotTrace: next time this bot logs its goal / order / position. */
	double NextTraceTime = 0.0;
	FVector StuckCheckLoc = FVector(BIG_NUMBER);
	double StuckCheckTime = 0.0;
	TMap<TWeakObjectPtr<AActor>, double> UnreachableUntil;
	TMap<int32, double> UnreachableCampUntil;
	double LastKiteTime = -10.0;
	/** Defend-ally state (log once per new target, measure response time). */
	TWeakObjectPtr<AKWUnitBase> DefendTarget;
	TWeakObjectPtr<AKWHeroCharacter> DefendAllyHero;
	double NextDefendRefuseLog = 0.0;
	/** Blocked-move re-path: one fresh path request after 0.7 s without progress, before the 1.6 s stuck recovery. */
	bool bRepathTried = false;
	FTimerHandle OrderTimer;
	FTimerHandle ThinkTimer;
	TArray<AKWUnitBase*> Scratch;
};
