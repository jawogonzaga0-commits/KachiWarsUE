// Kachi Wars — hero wallet + 6-slot inventory + shop (spec §8 slice: ~15 items, 2 fusions with auto-forge).
//  * Gold: passive 45 g/s (player) / bot profile, bounties (AKWGameMode).
//  * BuyItem(Id): only inside the own base shop range (x <= -24 m red / >= +24 m blue, |y| <= 20 m) or within 7.5 m of a
//    secret shop (KW.SecretShop.*). Fusions auto-forge: owned components are consumed, missing ones + the fee are paid.
//  * Item stats are summed into GetItemStats() and folded into the hero's attributes (AKWHeroCharacter::RecomputeStats).
//  * Keys 1-6 -> UseItemSlot / UseItemSlotAt: Blink Charm (14 m blink), Greater Healing Potion (500 + 1,500 HP over 3 s),
//    Town Portal Scroll (2.5 s channel home). Consumables lose a charge per use and vanish at 0.
//  * Every purchase / sale / use is logged as "KWShop: ..." (unattended verification).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KWItems.h"
#include "KWItemComponent.generated.h"

class AKWHeroCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKWOnGoldChanged, float, NewGold);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKWOnInventoryChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKWOnItemPurchased, FName, ItemId, int32, GoldSpent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKWOnItemUsed, int32, SlotIndex, FName, ItemId);

UCLASS(ClassGroup = (KachiWars), meta = (BlueprintSpawnableComponent))
class KACHIWARS_API UKWItemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKWItemComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr int32 NumSlots = 6;

	// ---------------- wallet ----------------
	UFUNCTION(BlueprintCallable, Category = "KW|Items") float GetGold() const { return Gold; }
	UFUNCTION(BlueprintCallable, Category = "KW|Items") void AddGold(float Amount);
	UFUNCTION(BlueprintCallable, Category = "KW|Items") bool SpendGold(float Amount);

	// ---------------- inventory ----------------
	/** Item id in slot 0..5 (NAME_None = empty). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") FName GetItemInSlot(int32 SlotIndex) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Items") const TArray<FName>& GetSlots() const { return Slots; }
	/** Upgrade level of the item in slot 0..5 (0 = empty, 1..MaxUpgradeLevel when occupied). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 GetSlotLevel(int32 SlotIndex) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Items") const TArray<int32>& GetSlotLevels() const { return SlotLevels; }
	/** Max upgrade level of the item in slot 0..5 (0 = empty, 1 = standard, 5 = upgradeable Core item). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 GetSlotMaxLevel(int32 SlotIndex) const;
	/** Remaining charges of a consumable in the slot (0 for non-consumables). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 GetSlotCharges(int32 SlotIndex) const;
	/** Active-item cooldown (seconds left / total), for the 1-6 slot overlay. */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") float GetSlotCooldownRemaining(int32 SlotIndex) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Items") float GetSlotCooldownDuration(int32 SlotIndex) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 GetFreeSlotCount() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 FindSlot(FName ItemId) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Items") bool HasItem(FName ItemId) const { return FindSlot(ItemId) != INDEX_NONE; }
	/** True if the hero directly owns ItemId OR owns a higher-tier upgrade/fusion built from ItemId. */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") bool HasItemOrUpgrade(FName ItemId) const;
	/** Put an item id in the first free slot (no gold involved). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") bool AddItem(FName ItemId);
	/** Sum of all level-scaled item stats (passives), adjusted for hero archetype limitations. */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") FKWItemStats GetItemStats() const { return CachedStats; }
	/** Number of equipped off-archetype items (e.g. STR/AGI items on an INT hero). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 GetOffSpecItemCount() const { return OffSpecItemCount; }
	/** Recompute cached item stats using the owning hero's current archetype (called after InitHero / client class replication). */
	void RefreshStatsForHero() { RecomputeCachedStatsFromSlots(); }
	/** Sum of level-scaled Unite scoring speed bonuses across all equipped items (e.g. 0.20 = +20% faster dunking). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") float GetTotalScoreSpeedBonus() const;

	// ---------------- shop ----------------
	/** Inside the own base shop zone or a secret shop (spec §8). */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") bool IsInShopRange() const;
	/** Gold this purchase would cost now (auto-forge: owned components & sub-parts are subtracted; owned Core items return next upgrade cost). */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") int32 GetPurchaseCost(FName ItemId) const;
	/** Collect inventory slots that would be consumed to craft/upgrade ItemId (recursive across T1 -> T6 builds). */
	void CollectOwnedRecipeSlots(FName ItemId, TArray<int32>& OutSlots, int32& OutDiscount) const;
	/** True if this hero owns the component directly or owns all of its sub-parts. */
	bool HasRecipeComponentOwned(FName ComponentId) const;
	/** Empty text = can buy; otherwise the reason (not in shop range / not enough gold / inventory full / max level / unknown item). */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") FText GetBuyBlocker(FName ItemId) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") bool CanBuyItem(FName ItemId) const { return GetBuyBlocker(ItemId).IsEmpty(); }
	/** Recommended build rows worth showing now, T1-T6: bought items are left out (the next upgrade takes over) and an owned
	 *  Core item only comes back when the gold for its next level is there. While a slot is free the list never runs dry: after the
	 *  guide, the hero's role build fills in. With a full inventory only rows that fit are shown (Core upgrades, and recipes that
	 *  use an owned part). Stages without rows are skipped; OutStageIdx = tier - 1. */
	TArray<FKWBuildGuideStage> GetSuggestedBuild(int32 MaxStages, TArray<int32>& OutStageIdx) const;
	static constexpr int32 SuggestedBuildMaxTier = 6;
	/** Buy (with auto-forge for fusions, or upgrades in-place if buying an already-owned Core item below max level). Returns false with a toast when blocked. */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") bool BuyItem(FName ItemId);
	/** Gold cost to upgrade the Core item in SlotIndex to the next level (0 if not upgradeable or already Lv.5). */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") int32 GetUpgradeSlotCost(int32 SlotIndex) const;
	/** Empty text = can upgrade SlotIndex; otherwise the reason (empty / not core / max level / shop range / not enough gold). */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") FText GetUpgradeBlocker(int32 SlotIndex) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") bool CanUpgradeSlot(int32 SlotIndex) const { return GetUpgradeBlocker(SlotIndex).IsEmpty(); }
	/** Upgrade the Core item in SlotIndex by +1 level (Lv.1 -> Lv.5). Returns false with a toast when blocked. */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") bool UpgradeSlot(int32 SlotIndex);
	/** Gold refunded if selling the item in SlotIndex (70% of total invested base + upgrade cost, scaled by remaining charges for consumables). */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") int32 GetSellValue(int32 SlotIndex) const;
	/** Sell the item in a slot for 70 % of its cost (shop range only). */
	UFUNCTION(BlueprintCallable, Category = "KW|Shop") bool SellItem(int32 SlotIndex);
	/** Shop zones can be disabled (e.g. a Turbo mode: shop anywhere). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Shop") bool bRequireShopRange = true;

	// ---------------- actives (keys 1-6) ----------------
	/** Use the item in a slot; targeted actives (Blink) aim along the hero's facing. */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") virtual bool UseItemSlot(int32 SlotIndex);
	/** Use the item in a slot aimed at a world point (cursor). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") bool UseItemSlotAt(int32 SlotIndex, FVector TargetLocation);
	/** Same as UseItemSlotAt, but hands back what to tell the player (why nothing happened, or what a team item did) instead of showing
	 *  it. On a server the caller sends it to the owning client: a toast raised here would never reach that screen. */
	bool TryUseItemSlotAt(int32 SlotIndex, FVector TargetLocation, FText& OutMessage);
	/** Aim point along the hero's facing, for actives used without a cursor position. */
	FVector GetFacingAim(int32 SlotIndex) const;
	/** The channel of a Recall Service Ticket finished: only now is the ticket used up. */
	void OnTicketRecallFinished();
	/** Passive effect parts with a cooldown (Thermal Failsafe, Hot-Swap Battery): first slot whose item has Field > 0 and is off
	 *  cooldown, or -1. The slot's cooldown sweep shows the passive's cooldown. */
	int32 FindReadyEffectSlot(TFunctionRef<float(const FKWItemStats&)> Field) const;
	/** Starts the cooldown sweep of a passive effect part in SlotIndex (no charge is used). */
	void StartEffectCooldown(int32 SlotIndex, float Seconds);
	/** First slot holding an item with this active id (blink, heal_potion, town_portal) or -1. */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 FindActiveSlot(FName ActiveId) const;

	UPROPERTY(BlueprintAssignable) FKWOnGoldChanged OnGoldChanged;
	UPROPERTY(BlueprintAssignable) FKWOnInventoryChanged OnInventoryChanged;
	UPROPERTY(BlueprintAssignable) FKWOnItemPurchased OnItemPurchased;
	UPROPERTY(BlueprintAssignable) FKWOnItemUsed OnItemUsed;

	/** Total gold spent on items (net worth helper). */
	UFUNCTION(BlueprintCallable, Category = "KW|Items") int32 GetItemValue() const;

protected:
	AKWHeroCharacter* GetHero() const;
	int32 FindUpgradeableCoreSlot(FName ItemId) const;
	void SetSlot(int32 SlotIndex, FName ItemId);
	void RecomputeCachedStatsFromSlots();
	void InventoryChanged();
	void Toast(const FText& Message) const;
	void PlayUseCue(const FKWItemDef& Def) const;
	/** Starts the cooldown and takes one charge. */
	void SpendUse(int32 SlotIndex, const FKWItemDef& Def);

	UPROPERTY(ReplicatedUsing = OnRep_Gold, VisibleAnywhere, BlueprintReadOnly, Category = "KW|Items") float Gold = 4500.f;
	UPROPERTY(ReplicatedUsing = OnRep_Slots, VisibleAnywhere, BlueprintReadOnly, Category = "KW|Items") TArray<FName> Slots;
	UPROPERTY(ReplicatedUsing = OnRep_SlotLevels, VisibleAnywhere, BlueprintReadOnly, Category = "KW|Items") TArray<int32> SlotLevels;
	UPROPERTY(ReplicatedUsing = OnRep_Charges, VisibleAnywhere, BlueprintReadOnly, Category = "KW|Items") TArray<int32> Charges;
	int32 OffSpecItemCount = 0;
	UPROPERTY(Replicated) TArray<double> CooldownEnd;
	UPROPERTY(Replicated) TArray<float> CooldownTotal;
	UFUNCTION() void OnRep_Gold();
	UFUNCTION() void OnRep_Slots();
	UFUNCTION() void OnRep_SlotLevels();
	UFUNCTION() void OnRep_Charges();
	FKWItemStats CachedStats;
};
