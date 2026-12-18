// Kachi Wars — stackable 3-lane jungle neutral camp spawner (C++ parent for BP_NeutralCamp).
// Features Dota 2-style SpawnBox pull-stacking on every 60s minute mark (pull creeps out at :53-:59 to stack 2x/3x,
// blocked if any living hero, creep, minion, or ward occupies SpawnBox) and a Global 5-Minute Upgrade Timer
// (+22% HP, +4 Armor, +18% ATK, +20% Gold/XP bounty per tier every 300s).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWNeutralCampSpawner.generated.h"

class AKWNeutralUnit;
class UBoxComponent;

/** Base archetype row for a jungle camp difficulty (1=Small, 2=Medium, 3=Large, 4=Ancient). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWCampArchetype
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText CampName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText CreepName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BaseHP = 520.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BaseATK = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BaseArmor = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MoveSpeedMps = 4.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float RangeM = 2.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BaseGold = 240.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BaseXp = 140.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float CreepHeightCm = 140.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float CapsuleRadiusCm = 42.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Tint = FLinearColor(0.2f, 0.85f, 0.55f);
	/** Jungle model (AKWNeutralUnit::MonsterKind): RamChomper, CpuSpider, SsdScorpion, GpuTitan. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName MonsterKind = NAME_None;
};

UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWNeutralCampSpawner : public AActor
{
	GENERATED_BODY()

public:
	AKWNeutralCampSpawner();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Configure camp id, difficulty (1=Small..4=Ancient), and stack limits (callable by KWGameMode or Blueprints). */
	UFUNCTION(BlueprintCallable, Category = "KW|NeutralCamp")
	void InitCamp(FName InCampId, int32 InDifficulty, int32 InCreepsPerSpawn = 3, int32 InMaxStackedCreeps = 9);

	/** Start / stop the 0.2s AI + 60s minute-mark stacking loop. */
	UFUNCTION(BlueprintCallable, Category = "KW|NeutralCamp")
	void StartCamp();

	UFUNCTION(BlueprintCallable, Category = "KW|NeutralCamp")
	void StopCamp();

	/** Dota 2 pull-box check: true ONLY when no living hero, creep, minion, or ward is inside SpawnBox. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|NeutralCamp")
	bool IsSpawnBoxEmpty() const;

	/** True if a world point (with optional horizontal radius) overlaps SpawnBox. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|NeutralCamp")
	bool IsPointInsideSpawnBox(const FVector& WorldLocation, float ExtraRadiusCm = 0.f) const;

	/** Count of living creeps currently owned by this spawner (up to MaxStackedCreeps). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|NeutralCamp")
	int32 GetLivingCreepCount() const;

	/** Current global 5-minute jungle upgrade tier (Floor(MatchTime / 300s)). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|NeutralCamp")
	int32 GetGlobalUpgradeTier() const { return GlobalUpgradeTier; }

	/** Number of extra stacked waves currently accumulated in this camp (0 = single wave or empty, 1 = 2x stack, 2 = 3x stack). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|NeutralCamp")
	int32 GetStackCount() const { return CurrentStackCount; }

	/** Seconds remaining until the next minute-mark spawn/stack evaluation. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|NeutralCamp")
	float GetSecondsUntilNextSpawn() const;

	/** Best living creep to target from FromLocation (lowest HP%, then closest), or nullptr if empty. */
	UFUNCTION(BlueprintCallable, Category = "KW|NeutralCamp")
	AKWNeutralUnit* GetBestTarget(const FVector& FromLocation) const;

	/** Immediately attempts to spawn one wave respecting MaxStackedCreeps (bypasses SpawnBox check if bIgnoreBlock). */
	UFUNCTION(BlueprintCallable, Category = "KW|NeutralCamp")
	int32 ForceSpawnWave(bool bIgnoreBlock = false);

	/** Archetype defaults for Difficulty 1=Small, 2=Medium, 3=Large, 4=Ancient. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|NeutralCamp")
	static FKWCampArchetype GetArchetypeForDifficulty(int32 InDifficulty);

	/** Gather all active camp spawners in the given world. */
	UFUNCTION(BlueprintCallable, Category = "KW|NeutralCamp", meta = (WorldContext = "WorldContext"))
	static void GetAllCampSpawners(const UObject* WorldContext, TArray<AKWNeutralCampSpawner*>& OutSpawners);

	/** Nearest camp spawner with living creeps of difficulty <= MaxDifficulty within MaxDistCm. */
	UFUNCTION(BlueprintCallable, Category = "KW|NeutralCamp", meta = (WorldContext = "WorldContext"))
	static AKWNeutralCampSpawner* FindNearestActiveCamp(const UObject* WorldContext, const FVector& Location, float MaxDistCm, int32 MaxDifficulty = 4);

	/** Dota 2 pull-box trigger volume (pull creeps out before :00 to stack!). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|NeutralCamp")
	TObjectPtr<UBoxComponent> SpawnBox;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp")
	FName CampId = TEXT("Camp3L");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp")
	FText CampDisplayName;

	/** 1 = Small, 2 = Medium, 3 = Large, 4 = Ancient. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp", meta = (ClampMin = "1", ClampMax = "4"))
	int32 CampDifficulty = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp", meta = (ClampMin = "1", ClampMax = "6"))
	int32 CreepsPerSpawn = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp", meta = (ClampMin = "1", ClampMax = "15"))
	int32 MaxStackedCreeps = 9;

	/** Synced minute-mark spawn/stack check interval (default 60s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp", meta = (ClampMin = "5.0"))
	float SpawnIntervalSeconds = 60.f;

	/** Global jungle monster scaling interval (default 300s = 5 minutes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp", meta = (ClampMin = "30.0"))
	float GlobalUpgradeIntervalSeconds = 300.f;

	/** Automatically starts the camp loop on BeginPlay (server authority). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|NeutralCamp")
	bool bAutoStartOnBeginPlay = true;

protected:
	void ThinkCamp();
	void UpdateGlobalUpgradeTier(float MatchTime);
	void ApplyTierStatsToCreep(AKWNeutralUnit* Creep, const FKWCampArchetype& Arch, int32 Tier, bool bPreserveHealthPct) const;
	int32 SpawnWaveInternal(int32 CountToSpawn);
	FVector GroundAt(const FVector& P, float HalfHeight) const;
	float GetEffectiveMatchTime() const;
	bool IsMatchActiveForSpawning() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|NeutralCamp")
	TObjectPtr<USceneComponent> Root;

	TArray<TWeakObjectPtr<AKWNeutralUnit>> ActiveCreeps;

	UPROPERTY()
	TArray<TObjectPtr<AKWNeutralUnit>> CreepPool;

	int32 GlobalUpgradeTier = 0;
	int32 NextSpawnIndex = 1;
	int32 CurrentStackCount = 0;
	bool bRunning = false;
	bool bInitialSpawnDone = false;
	double StartWorldTime = 0.0;
	double LastThinkTime = 0.0;
	FTimerHandle ThinkTimer;

	static TArray<TWeakObjectPtr<AKWNeutralCampSpawner>> ActiveSpawners;
	static TMap<TWeakObjectPtr<UWorld>, int32> WorldLoggedUpgradeTier;
};
