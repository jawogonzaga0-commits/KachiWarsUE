// Kachi Wars — Pokémon UNITE Goal Zone actor (100% pure C++, WebGPU/Wasm-safe, replicated).
// Glowing holographic perimeter ring + vertical light barrier + center scoring sigil.
// Supports Outer (80 pts), Inner (100 pts), and Home Base (Unlimited) tiers, 30s Golden Weakened state
// after Central Legendary defeat, score burst VFX, and dim shattered-ring state when broken.
// Zero Tick overhead on Dedicated Server.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWTypes.h"
#include "KWGoalZone.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWGoalZone : public AActor
{
	GENERATED_BODY()

public:
	AKWGoalZone();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Configure owning team, goal tier (1=Outer 80, 2=Inner 100, 3=Base Infinite), lane, point cap (0=Unlimited), and radius (cm). */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite")
	void InitGoal(uint8 InTeam, int32 InTier, FName InLane, int32 InMaxPoints, float InRadiusCm = 420.f);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite")
	bool IsUnlimited() const { return MaxPoints <= 0; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite")
	bool IsBroken() const { return bBroken; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite")
	bool IsWeakened(double ServerTime) const { return !bBroken && WeakenedUntilTime > ServerTime; }

	/** Convenience check using replicated server world time (safe on server & clients). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite")
	bool IsWeakenedNow() const;

	/** Remaining weakened duration in seconds (0 when not weakened or broken). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite")
	float GetWeakenedRemaining() const;

	/** Authority: mark this goal weakened (golden defenses down -> faster scoring) for Seconds. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite")
	void SetWeakenedFor(float Seconds);

	/** 2D XY containment test against GoalRadiusCm. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite")
	bool IsPointInside(const FVector& WorldPos) const;

	/** Authority: apply dunked points, drain RemainingPoints (overcap allowed), break goal at <= 0 if non-unlimited,
	 *  and trigger MulticastGoalScored VFX/SFX burst. Returns points applied (0 if invalid/broken/non-authority). */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite")
	int32 ApplyScoredPoints(int32 Points, bool& bOutBrokeGoal);

	/** Replicated score / goal-break VFX & audio burst on all clients. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastGoalScored(int32 Points, bool bBrokeGoal);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") uint8 GetTeam() const { return TeamId; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetGoalTier() const { return GoalTier; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") FName GetLaneId() const { return LaneId; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") float GetGoalRadiusCm() const { return GoalRadiusCm; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetMaxPoints() const { return MaxPoints; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetRemainingPoints() const { return RemainingPoints; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite")
	float GetRemainingRatio() const { return IsUnlimited() ? 1.f : (MaxPoints > 0 ? FMath::Clamp((float)RemainingPoints / (float)MaxPoints, 0.f, 1.f) : 0.f); }
	float GetScoreFlashAlpha() const { return FMath::Clamp(ScoreFlashRemaining / ScoreFlashDuration, 0.f, 1.f); }

	static constexpr float ScoreFlashDuration = 1.15f;

	// ---- Replicated goal state ----
	UPROPERTY(ReplicatedUsing = OnRep_GoalState, EditAnywhere, BlueprintReadOnly, Category = "KW|Unite")
	uint8 TeamId = 0;

	/** 1 = Outer (80 pts), 2 = Inner (100 pts), 3 = Home Base (Infinite). */
	UPROPERTY(ReplicatedUsing = OnRep_GoalState, EditAnywhere, BlueprintReadOnly, Category = "KW|Unite")
	int32 GoalTier = 1;

	/** Top, Bot, or Base. */
	UPROPERTY(ReplicatedUsing = OnRep_GoalState, EditAnywhere, BlueprintReadOnly, Category = "KW|Unite")
	FName LaneId = TEXT("Top");

	UPROPERTY(ReplicatedUsing = OnRep_GoalState, EditAnywhere, BlueprintReadOnly, Category = "KW|Unite")
	float GoalRadiusCm = 420.f;

	/** 0 = Unlimited Home-Base Goal. */
	UPROPERTY(ReplicatedUsing = OnRep_GoalState, EditAnywhere, BlueprintReadOnly, Category = "KW|Unite")
	int32 MaxPoints = 80;

	UPROPERTY(ReplicatedUsing = OnRep_GoalState, BlueprintReadOnly, Category = "KW|Unite")
	int32 RemainingPoints = 80;

	UPROPERTY(ReplicatedUsing = OnRep_GoalState, BlueprintReadOnly, Category = "KW|Unite")
	bool bBroken = false;

	/** Server world time until which this goal is weakened (golden ring, 65% faster scoring). */
	UPROPERTY(ReplicatedUsing = OnRep_GoalState, BlueprintReadOnly, Category = "KW|Unite")
	double WeakenedUntilTime = 0.0;

protected:
	UFUNCTION() void OnRep_GoalState();
	double GetSyncedServerTime() const;
	void EnsureDynamicMaterials();
	void ApplyGeometryScale();
	void UpdateVisualState(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> OuterRing;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> InnerRing;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PerimeterCylinder;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> CoreEmblem;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> OrbitRing;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> ShatterShards;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> GoalLight;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> OuterRingMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> InnerRingMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PerimeterCylMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CoreEmblemMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> OrbitRingMid;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ShatterMid;

	float VisualPhase = 0.f;
	float InnerRingYaw = 0.f;
	float OrbitRingYaw = 0.f;
	float ScoreFlashRemaining = 0.f;
	bool bMaterialsCreated = false;
	bool bUsesHoloRing = false;
	bool bUsesHoloCyl = false;
	bool bUsesHoloMat = false;
	bool bUsesGlowMat = false;
};
