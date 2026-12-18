// Kachi Wars - spawns and animates a Kachi class form's armour + weapons on a character (characters area, "kachi classes").
//
// Gameplay hook (one call, after the body mesh is set up):
//     UKWClassEquipmentComponent::EquipClass(this, ClassId, TeamColor);
// Data: DataTable /Game/KachiWars/Characters/Kachi/Gear/DT_KachiClassGear (row = class id, struct FKWClassGearRow).
//
// What it spawns per hero (all attached to the body mesh, no collision, no overlap events):
//   - 1 USkeletalMeshComponent: the merged armour set, leader-posed to the body (so it follows every animation / ragdoll).
//   - static mesh pieces on sockets (weapons, off-hand items, orbiting ornaments) with optional spin / bob idle motion.
//   - cloth strips (sash, drape, coat tails, scarf, cloak) as damped verlet chains of rigid segments.
// Team colour is pushed through Custom Primitive Data [0..2] (no dynamic material instances on gear).
// Motion only updates while the body was rendered recently (crowds off-screen cost nothing).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Moba/Equipment/KWClassEquipmentTypes.h"
#include "KWClassEquipmentComponent.generated.h"

class ACharacter;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class USceneComponent;
class UPrimitiveComponent;
class UDataTable;

DECLARE_LOG_CATEGORY_EXTERN(LogKWGear, Log, All);

UCLASS(ClassGroup = (KachiWars), meta = (BlueprintSpawnableComponent))
class KACHIWARS_API UKWClassEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKWClassEquipmentComponent();

	/** Finds (or creates) the component on Character and applies the class form. Returns null only if Character is null. */
	UFUNCTION(BlueprintCallable, Category = "KW|Gear")
	static UKWClassEquipmentComponent* EquipClass(ACharacter* Character, FName ClassId, FLinearColor TeamColor);

	/**
	 * Skeletal mesh path of a class form: its own outfit body (Kachi/Classes/SKM_Kachi_<id>, same SK_Kachi skeleton) or the
	 * shared SKM_Kachi when there is none. -KWClassicBodies restores the old shared body + armour pieces.
	 */
	static FString GetBodyMeshPath(FName ClassId);
	/** Locomotion graph of a class: the gun graph, its own copy with the class idle stance, or the shared one. */
	static FString GetAnimClassPath(FName ClassId);
	/** True when Mesh is a class outfit body (armour is modelled in, so only weapons are attached). */
	static bool IsClassBody(const USkeletalMesh* Mesh);

	/** Applies a class form to BodyMesh (defaults to the owner's ACharacter mesh). Clears previous gear. */
	UFUNCTION(BlueprintCallable, Category = "KW|Gear")
	bool ApplyClass(FName ClassId, FLinearColor TeamColor, USkeletalMeshComponent* BodyMesh = nullptr);

	UFUNCTION(BlueprintCallable, Category = "KW|Gear")
	void SetTeamColor(FLinearColor TeamColor);

	UFUNCTION(BlueprintCallable, Category = "KW|Gear")
	void SetWeaponsVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "KW|Gear")
	void ClearGear();

	/** World position of the main weapon tip (falls back to the weapon socket / body location). */
	UFUNCTION(BlueprintPure, Category = "KW|Gear")
	FVector GetWeaponTipLocation() const;

	/** World position of the hand bone holding the main weapon (falls back to the tip). */
	FVector GetWeaponGripLocation() const;

	UFUNCTION(BlueprintPure, Category = "KW|Gear")
	FName GetEquippedClass() const { return EquippedClass; }

	UFUNCTION(BlueprintPure, Category = "KW|Gear")
	USkeletalMeshComponent* GetArmorComponent() const { return ArmorComp; }

	/** Gear data table (soft, loaded on first ApplyClass). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Gear")
	TSoftObjectPtr<UDataTable> GearTable;

	/** Spin/bob/cloth motion stops when the body has not been rendered for this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Gear")
	float RenderedGraceSeconds = 0.3f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Floating spellbook parts (book, magic circle). */
	struct FBookPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Comp;
		TWeakObjectPtr<class UMaterialInstanceDynamic> Glow;
		FQuat ToAnchor = FQuat::Identity;
		float SpinDegPerSec = 0.f;
		float Drop = 0.f;
	};
	TArray<FBookPiece> BookPieces;
	struct FSpinner
	{
		TWeakObjectPtr<UStaticMeshComponent> Comp;
		FTransform InvSocketRef;   // mesh space -> socket space
		FKWGearPiece Def;
	};
	struct FChainSim
	{
		TWeakObjectPtr<USceneComponent> Anchor;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Segs;
		TArray<FVector> RestLocal;   // points relative to Points[0], mesh space (unscaled)
		TArray<FVector> P, PPrev;
		TArray<float> RestLen;       // unscaled
		FKWGearChain Def;
		bool bInit = false;
		FVector LastAnchor = FVector::ZeroVector;
		float Phase = 0.f;
	};

	USkeletalMeshComponent* ResolveBody(USkeletalMeshComponent* BodyMesh) const;
	const FKWClassGearRow* FindRow(FName ClassId);
	static FTransform RefPoseSocketCS(const USkeletalMeshComponent* Body, FName SocketOrBone, FName& OutAttachName);
	UStaticMeshComponent* SpawnStatic(UStaticMesh* Mesh, USceneComponent* Parent, FName Socket, const FTransform& Rel, bool bShadow, FName DebugName);
	void ApplyBodyParams(const FKWClassGearRow& Row, const FLinearColor& Team);
	void StepChain(FChainSim& C, float Dt, float Time);
	void PoseChainRest(FChainSim& C);

	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Body = nullptr;
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> ArmorComp = nullptr;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Spawned;
	UPROPERTY(Transient) TObjectPtr<UDataTable> LoadedTable = nullptr;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> WeaponComps;

	TArray<FSpinner> Spinners;
	TArray<FChainSim> Chains;
	FName EquippedClass;
	FLinearColor CurrentTeam = FLinearColor::White;
	FTransform WeaponTipSocketLocal = FTransform::Identity;
	FName WeaponTipAttach;
	float SimAccumulator = 0.f;
};
