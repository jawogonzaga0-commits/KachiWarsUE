// Kachi Wars — item catalog for the vertical-slice shop (spec §8): 13 basic / consumable items + 2 tier-2 fusions.
// Numbers are the web build's (itemsCatalog.js). Stats are aggregated per hero by UKWItemComponent and folded into
// AKWHeroCharacter::RecomputeStats (same formulas as computeHeroStats: STR/AGI/INT feed HP/armour/AS/ATK).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KWTypes.h"
#include "KWItems.generated.h"

/** Summed item / buff stat bonuses (units as in the spec: MoveSpeed is GDD = m/s x 50, fractions for %). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWItemStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Atk = 0.f;
	/** +fraction attack speed (0.25 = +25 %) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Armor = 0.f;
	/** flat move speed in GDD units (1/50 m/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoveSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Crit = 0.f;
	/** crit multiplier (max of sources, not summed) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float CritMult = 0.f;
	/** cooldown reduction fraction (multiplicative stacking) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Cdr = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SpellAmp = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Hp = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HpRegen = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Mp = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MpRegen = 0.f;
	/** magic resist fraction (multiplicative stacking with the 25 % base) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MagicResist = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Str = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Agi = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Int = 0.f;

	void Accumulate(const FKWItemStats& O);
};

/** One shop item (row struct usable in a DataTable). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWItemDef : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	/** 3-letter symbol the HUD can show without icons (e.g. "BTS"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Symbol;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Description;
	/** basic | consumables | tier2 | tier3 | secret */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Shop;
	/** Hero classification affinity (Strength / Agility / Intelligence / None for universal). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWHeroAttr AttrFocus = EKWHeroAttr::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Tier = 1;
	/** Full price in gold (for fusions: components + fee). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Cost = 0;
	/** Fusion recipe components (auto-forge buys the missing ones). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FName> Components;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RecipeFee = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FKWItemStats Stats;
	/** Charges for consumables (0 = not consumable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Charges = 0;
	/** Active ability id: blink | heal_potion | mana_drink | overclock | town_portal | place_ward (NAME_None = passive only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ActiveId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ActiveCooldown = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor::White;

	bool IsFusion() const { return Components.Num() > 0; }
};

/** One stage in the start-of-match Recommended PC Build guide (Starter -> Mid-Range T2 -> Flagship T3). */
struct KACHIWARS_API FKWBuildGuideStage
{
	FString StageTitle;
	TArray<FName> ItemIds;
};

UCLASS()
class KACHIWARS_API UKWItemData : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Whole slice catalog in shop order. */
	static const TArray<FKWItemDef>& GetItems();
	/** nullptr if unknown. */
	static const FKWItemDef* Find(FName ItemId);

	UFUNCTION(BlueprintCallable, Category = "KW|Items") static TArray<FKWItemDef> GetShopCatalog() { return GetItems(); }
	UFUNCTION(BlueprintCallable, Category = "KW|Items") static FKWItemDef GetItemDef(FName ItemId);
	UFUNCTION(BlueprintCallable, Category = "KW|Items") static bool IsValidItem(FName ItemId) { return Find(ItemId) != nullptr; }

	/** Bot build order for a class role (spec §4 "auto-shop from class recommended build"). */
	static const TArray<FName>& GetBotBuild(FName ClassId);

	/** Curated 3-stage Recommended PC Build guide tailored to each hero class (STR / AGI Striker / AGI Marksman / INT). */
	static const TArray<FKWBuildGuideStage>& GetRecommendedBuildStages(FName ClassId);

	static constexpr float SellRefund = 0.70f;
};
