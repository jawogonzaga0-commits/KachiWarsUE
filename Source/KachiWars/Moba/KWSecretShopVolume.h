// Kachi Wars — hidden jungle Secret Shop alcove volume (C++ parent for BP_SecretShop).
// Tucked into subterranean cyberpunk jungle alcoves: autonomous hovering black-market Drone Kiosk,
// flickering holographic neon sign light, subtle ground glow pad, and hero proximity tracking that
// unlocks the SECRET TIER black-market shop tab when a living hero enters ShopRadiusCm (750 cm).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KWSecretShopVolume.generated.h"

class AKWHeroCharacter;
class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

UCLASS(Blueprintable, BlueprintType)
class KACHIWARS_API AKWSecretShopVolume : public AActor
{
	GENERATED_BODY()

public:
	AKWSecretShopVolume();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Configure shop identifier and trigger radius (callable by KWGameMode or Blueprints). */
	UFUNCTION(BlueprintCallable, Category = "KW|SecretShop")
	void InitSecretShop(FName InShopId, float InRadiusCm = 750.f);

	/** True if Hero is alive and within ShopRadiusCm of this Secret Shop kiosk. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|SecretShop")
	bool IsHeroInside(const AKWHeroCharacter* Hero) const;

	/** True if WorldLocation is within ShopRadiusCm (+ optional ExtraRadiusCm) in 2D. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|SecretShop")
	bool IsLocationInside(const FVector& WorldLocation, float ExtraRadiusCm = 0.f) const;

	/** All living heroes currently inside this Secret Shop volume. */
	UFUNCTION(BlueprintCallable, Category = "KW|SecretShop")
	TArray<AKWHeroCharacter*> GetHeroesInside() const;

	/** True if Hero is currently inside any active Secret Shop volume in their world. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|SecretShop")
	static bool IsHeroInAnySecretShop(const AKWHeroCharacter* Hero);

	/** Returns the Secret Shop volume currently containing Hero, or nullptr. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|SecretShop")
	static AKWSecretShopVolume* FindSecretShopContainingHero(const AKWHeroCharacter* Hero);

	/** Gather all active Secret Shop volumes in the given world. */
	UFUNCTION(BlueprintCallable, Category = "KW|SecretShop", meta = (WorldContext = "WorldContext"))
	static void GetAllSecretShops(const UObject* WorldContext, TArray<AKWSecretShopVolume*>& OutShops);

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|SecretShop")
	FName ShopId = TEXT("SecretShop");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|SecretShop")
	FText ShopDisplayName;

	/** Proximity radius in cm (default 7.5 m) to unlock the Black-Market Secret Tier. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "KW|SecretShop", meta = (ClampMin = "150.0", ClampMax = "2500.0"))
	float ShopRadiusCm = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|SecretShop|Visual")
	FLinearColor NeonPrimaryColor = FLinearColor(0.68f, 0.22f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|SecretShop|Visual")
	FLinearColor NeonAccentColor = FLinearColor(0.0f, 0.90f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|SecretShop|Visual")
	float BaseLightIntensity = 12000.f;

protected:
	void SetupMaterials();
	void UpdateVisuals(float DeltaSeconds);
	void RefreshTrackedHeroes(double Now);
	bool IsLocalPlayerHero(const AKWHeroCharacter* Hero) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop")
	TObjectPtr<USphereComponent> ProximitySphere;

	/** Subterranean black-market Drone Kiosk static mesh subcomponents. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> KioskBase;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> KioskPillar;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> KioskScreen;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> DroneCore;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> DroneWingL;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> DroneWingR;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> HoloSignBoard;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UStaticMeshComponent> GroundRing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW|SecretShop|Visual")
	TObjectPtr<UPointLightComponent> NeonSignLight;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> KioskBaseMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> KioskPillarMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ScreenMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DroneMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HoloSignMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GroundRingMid;

	TSet<TWeakObjectPtr<AKWHeroCharacter>> TrackedHeroesInside;
	bool bLocalHeroInside = false;
	double LastEntryToastTime = -100.0;
	double NextTrackTime = 0.0;
	float VisualPhase = 0.f;

	static TArray<TWeakObjectPtr<AKWSecretShopVolume>> ActiveVolumes;
};
