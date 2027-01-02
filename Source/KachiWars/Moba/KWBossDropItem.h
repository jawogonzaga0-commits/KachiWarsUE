// Kachi Wars — progressive World Boss loot drops spawned inside the containment pit on boss death:
//  * Kill 1+: AegisRevive      (Aegis Backup Core — 5-minute fatal-damage stasis + 3.0s in-place 100% HP/MP revive!)
//  * Kill 2+: OverclockCheese  (Liquid Nitrogen Cheese — instant 100% HP & 100% MP restore!)
//  * Kill 3+: RefresherCore    (Overclock Refresher — instant reset of all Q/W/E/D/R/F cooldowns!)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWBossDropItem.generated.h"

class AKWHeroCharacter;
class AKWUnitBase;
class UStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EKWBossDropType : uint8
{
	AegisRevive		UMETA(DisplayName = "Aegis Backup Core"),
	OverclockCheese	UMETA(DisplayName = "Liquid Nitrogen Cheese"),
	RefresherCore	UMETA(DisplayName = "Overclock Refresher"),
};

UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWBossDropItem : public AActor
{
	GENERATED_BODY()

public:
	AKWBossDropItem();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Configure drop type, color, beacon, and visuals (server-side after spawn). */
	UFUNCTION(BlueprintCallable, Category = "KW|BossDrop")
	void InitDrop(EKWBossDropType InDropType);

	/** Convenience spawner (C++): snaps to ground inside the boss pit and initializes drop visuals. */
	static AKWBossDropItem* SpawnDrop(UWorld* World, EKWBossDropType InDropType, const FVector& Location);

	/** Blueprint-friendly spawner: snaps to ground inside the boss pit and initializes drop visuals. */
	UFUNCTION(BlueprintCallable, Category = "KW|BossDrop", meta = (WorldContext = "WorldContext"))
	static AKWBossDropItem* SpawnDropInWorld(const UObject* WorldContext, EKWBossDropType InDropType, const FVector& Location);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|BossDrop")
	EKWBossDropType GetDropType() const { return DropType; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|BossDrop")
	FText GetDropDisplayName() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|BossDrop")
	FLinearColor GetDropColor() const;

	// ---------------- Aegis Backup Core static helpers (zero KWHeroCharacter edits required) ----------------

	/** Grant Hero an Aegis Backup Core revive token lasting DurationSeconds (default 300s = 5 minutes). */
	UFUNCTION(BlueprintCallable, Category = "KW|BossDrop")
	static void SetAegisRevive(AKWHeroCharacter* Hero, float DurationSeconds = 300.f);

	/** True if Hero currently holds an active (unexpired) Aegis Backup Core revive token. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|BossDrop")
	static bool HasAegisRevive(const AKWHeroCharacter* Hero);

	/** Remaining seconds on Hero's Aegis Backup Core (0 if none or expired). Safe on host and LAN clients. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|BossDrop")
	static float GetAegisReviveRemaining(const AKWHeroCharacter* Hero);

	/** True while Hero is inside the 3.0s golden Aegis resurrection stasis. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|BossDrop")
	static bool IsAegisStasisActive(const AKWHeroCharacter* Hero);

	/** Hook for AKWHeroCharacter::Die(): if Hero holds Aegis, consumes it, counts death & enemy kill points,
	 *  puts Hero into 3.0s stasis, and resurrects in-place at 100% HP & 100% MP. Returns true to skip fountain respawn. */
	UFUNCTION(BlueprintCallable, Category = "KW|BossDrop")
	static bool TryTriggerAegisRevive(AKWHeroCharacter* Hero, AKWUnitBase* Killer = nullptr);

	/** Clear Aegis state for a hero (e.g. match reset). */
	UFUNCTION(BlueprintCallable, Category = "KW|BossDrop")
	static void ClearAegisRevive(AKWHeroCharacter* Hero);

	/** Pickup trigger distance in cm (default 220 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|BossDrop")
	float PickupRadiusCm = 220.f;

	/** Brief grace delay after drop spawn before heroes vacuum it up (lets players see the loot pop!). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|BossDrop")
	float PickupDelaySeconds = 0.45f;

	/** Auto-expire duration if left uncollected on the pit floor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|BossDrop")
	float DropLifetimeSeconds = 300.f;

	/** Duration of the Aegis Backup Core buff when picked up (default 300s = 5 minutes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|BossDrop")
	float AegisDurationSeconds = 300.f;

	static constexpr float AegisStasisSeconds = 3.0f;

protected:
	void ApplyDropVisual();
	bool bSculpted = false;		// GroundRing = the plate with its beam, ArtifactCore = what hovers over it
	void SetDropVisualsVisible(bool bVisible);
	void CheckHeroPickup();
	void CollectByHero(AKWHeroCharacter* Hero);
	void ReleaseLoopVfx();
	static double GetHeroSyncedTime(const AKWHeroCharacter* Hero);
	static void CompleteAegisRevive(TWeakObjectPtr<AKWHeroCharacter> HeroPtr);
	static void SendHeroToast(AKWHeroCharacter* Hero, const FText& Message);
	static void PlayDropWorldSfx(const UObject* WorldContext, FName CueId, const FVector& Location, float Pitch = 1.f, float Volume = 0.95f);

	UFUNCTION()
	void OnRep_DropType();

	UFUNCTION()
	void OnRep_PickedUp();

	UFUNCTION()
	void OnRep_AegisState();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|BossDrop")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|BossDrop")
	TObjectPtr<UStaticMeshComponent> ArtifactCore;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|BossDrop")
	TObjectPtr<UStaticMeshComponent> ArtifactRing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|BossDrop")
	TObjectPtr<UStaticMeshComponent> BeaconBeam;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|BossDrop")
	TObjectPtr<UStaticMeshComponent> GroundRing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|BossDrop")
	TObjectPtr<UPointLightComponent> BeaconLight;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> LoopVfx;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CoreMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RingMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BeamMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GroundMid;

	UPROPERTY(ReplicatedUsing = OnRep_DropType, EditAnywhere, BlueprintReadWrite, Category = "KW|BossDrop")
	EKWBossDropType DropType = EKWBossDropType::AegisRevive;

	UPROPERTY(ReplicatedUsing = OnRep_PickedUp)
	bool bPickedUp = false;

	/** Replicated Aegis holder & server expiry time (keeps HUD badge synced on LAN clients without touching KWHeroCharacter). */
	UPROPERTY(ReplicatedUsing = OnRep_AegisState)
	TObjectPtr<AKWHeroCharacter> RepAegisHolder;

	UPROPERTY(ReplicatedUsing = OnRep_AegisState)
	double RepAegisExpireTime = 0.0;

	TWeakObjectPtr<AKWHeroCharacter> LastReplicatedAegisHolder;
	bool bVisualApplied = false;
	double SpawnWorldTime = 0.0;
	double NextPickupCheckTime = 0.0;
	float VisualPhase = 0.f;

	static TMap<TWeakObjectPtr<AKWHeroCharacter>, double> AegisExpiryMap;
	static TMap<TWeakObjectPtr<AKWHeroCharacter>, double> AegisStasisMap;
	static TMap<TWeakObjectPtr<AKWHeroCharacter>, TWeakObjectPtr<AKWBossDropItem>> AegisReplicationProxies;
};
