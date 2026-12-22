#include "KWItemComponent.h"
#include "KachiWars.h"
#include "KWAudioSubsystem.h"
#include "KWEventsSubsystem.h"
#include "KWFogOfWar.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "KWSecretShopVolume.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

UKWItemComponent::UKWItemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	Slots.Init(NAME_None, NumSlots);
	SlotLevels.Init(0, NumSlots);
	Charges.Init(0, NumSlots);
	CooldownEnd.Init(0.0, NumSlots);
	CooldownTotal.Init(0.f, NumSlots);
}

void UKWItemComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UKWItemComponent, Gold);
	DOREPLIFETIME(UKWItemComponent, Slots);
	DOREPLIFETIME(UKWItemComponent, SlotLevels);
	DOREPLIFETIME(UKWItemComponent, Charges);
	DOREPLIFETIME(UKWItemComponent, CooldownEnd);
	DOREPLIFETIME(UKWItemComponent, CooldownTotal);
}

void UKWItemComponent::OnRep_Gold()
{
	OnGoldChanged.Broadcast(Gold);
}

void UKWItemComponent::RecomputeCachedStatsFromSlots()
{
	FKWItemStats Sum;
	int32 OffSpec = 0;
	const AKWHeroCharacter* Hero = GetHero();
	const EKWHeroAttr HeroAttr = Hero ? Hero->GetClassDef().Classification : EKWHeroAttr::None;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (const FKWItemDef* D = UKWItemData::Find(Slots[i]))
		{
			if (UKWItemData::IsOffSpecItem(*D, HeroAttr))
			{
				++OffSpec;
			}
			Sum.Accumulate(UKWItemData::GetEffectiveStatsForHero(*D, GetSlotLevel(i), HeroAttr));
		}
	}
	CachedStats = Sum;
	OffSpecItemCount = OffSpec;
}

void UKWItemComponent::OnRep_Slots()
{
	RecomputeCachedStatsFromSlots();
	if (AKWHeroCharacter* H = GetHero())
	{
		H->OnClientItemsReplicated();
	}
	OnInventoryChanged.Broadcast();
}

void UKWItemComponent::OnRep_SlotLevels()
{
	RecomputeCachedStatsFromSlots();
	if (AKWHeroCharacter* H = GetHero())
	{
		H->OnClientItemsReplicated();
	}
	OnInventoryChanged.Broadcast();
}

void UKWItemComponent::OnRep_Charges()
{
	OnInventoryChanged.Broadcast();
}

AKWHeroCharacter* UKWItemComponent::GetHero() const
{
	return Cast<AKWHeroCharacter>(GetOwner());
}

void UKWItemComponent::AddGold(float Amount)
{
	if (Amount != 0.f)
	{
		Gold = FMath::Max(0.f, Gold + Amount);
		OnGoldChanged.Broadcast(Gold);
	}
}

bool UKWItemComponent::SpendGold(float Amount)
{
	if (Amount < 0.f || Gold < Amount)
	{
		return false;
	}
	Gold -= Amount;
	OnGoldChanged.Broadcast(Gold);
	return true;
}

FName UKWItemComponent::GetItemInSlot(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) ? Slots[SlotIndex] : NAME_None;
}

int32 UKWItemComponent::GetSlotLevel(int32 SlotIndex) const
{
	if (!Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsNone())
	{
		return 0;
	}
	const int32 RawLvl = (SlotLevels.IsValidIndex(SlotIndex) && SlotLevels[SlotIndex] > 0) ? SlotLevels[SlotIndex] : 1;
	const FKWItemDef* D = UKWItemData::Find(Slots[SlotIndex]);
	const int32 MaxLvl = D ? FMath::Max(1, D->MaxUpgradeLevel) : 1;
	return FMath::Clamp(RawLvl, 1, MaxLvl);
}

int32 UKWItemComponent::GetSlotMaxLevel(int32 SlotIndex) const
{
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	return D ? FMath::Max(1, D->MaxUpgradeLevel) : 0;
}

float UKWItemComponent::GetTotalScoreSpeedBonus() const
{
	float Total = 0.f;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (const FKWItemDef* D = UKWItemData::Find(Slots[i]))
		{
			Total += D->GetScoreSpeedBonusAtLevel(GetSlotLevel(i));
		}
	}
	return Total;
}

int32 UKWItemComponent::GetSlotCharges(int32 SlotIndex) const
{
	return Charges.IsValidIndex(SlotIndex) ? Charges[SlotIndex] : 0;
}

float UKWItemComponent::GetSlotCooldownRemaining(int32 SlotIndex) const
{
	const UWorld* World = GetWorld();
	if (!World || !CooldownEnd.IsValidIndex(SlotIndex))
	{
		return 0.f;
	}
	const AKWGameState* GS = World->GetGameState<AKWGameState>();
	const double Now = GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	return FMath::Max(0.f, (float)(CooldownEnd[SlotIndex] - Now));
}

float UKWItemComponent::GetSlotCooldownDuration(int32 SlotIndex) const
{
	return CooldownTotal.IsValidIndex(SlotIndex) ? CooldownTotal[SlotIndex] : 0.f;
}

int32 UKWItemComponent::GetFreeSlotCount() const
{
	int32 N = 0;
	for (const FName& S : Slots)
	{
		N += S.IsNone() ? 1 : 0;
	}
	return N;
}

int32 UKWItemComponent::FindSlot(FName ItemId) const
{
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i] == ItemId)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

int32 UKWItemComponent::FindUpgradeableCoreSlot(FName ItemId) const
{
	const FKWItemDef* D = UKWItemData::Find(ItemId);
	if (!D || !D->bIsCoreUpgradeable || D->MaxUpgradeLevel <= 1)
	{
		return INDEX_NONE;
	}
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i] == ItemId && GetSlotLevel(i) < D->MaxUpgradeLevel)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

int32 UKWItemComponent::FindActiveSlot(FName ActiveId) const
{
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const FKWItemDef* D = UKWItemData::Find(Slots[i]);
		if (D && D->ActiveId == ActiveId)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UKWItemComponent::SetSlot(int32 SlotIndex, FName ItemId)
{
	if (!Slots.IsValidIndex(SlotIndex))
	{
		return;
	}
	if (SlotLevels.Num() < NumSlots)
	{
		SlotLevels.SetNumZeroed(NumSlots);
	}
	Slots[SlotIndex] = ItemId;
	const FKWItemDef* D = UKWItemData::Find(ItemId);
	SlotLevels[SlotIndex] = D ? 1 : 0;
	Charges[SlotIndex] = D ? D->Charges : 0;
	CooldownEnd[SlotIndex] = 0.0;
	CooldownTotal[SlotIndex] = 0.f;
}

void UKWItemComponent::InventoryChanged()
{
	RecomputeCachedStatsFromSlots();
	if (AKWHeroCharacter* Hero = GetHero())
	{
		const bool bWasDead = Hero->IsDead();
		Hero->RecomputeStats();
		if (bWasDead)
		{
			Hero->SetHealth(0.f);
		}
	}
	OnInventoryChanged.Broadcast();
}

bool UKWItemComponent::AddItem(FName ItemId)
{
	const int32 Free = FindSlot(NAME_None);
	if (Free == INDEX_NONE || !UKWItemData::Find(ItemId))
	{
		return false;
	}
	SetSlot(Free, ItemId);
	InventoryChanged();
	return true;
}

int32 UKWItemComponent::GetItemValue() const
{
	int32 V = 0;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (const FKWItemDef* D = UKWItemData::Find(Slots[i]))
		{
			V += D->GetTotalInvestedCostAtLevel(GetSlotLevel(i));
		}
	}
	return V;
}

void UKWItemComponent::Toast(const FText& Message) const
{
	const AKWHeroCharacter* Hero = GetHero();
	if (Hero && Hero->IsPlayerHero())
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->Toast(Message);
		}
	}
}

bool UKWItemComponent::IsInShopRange() const
{
	if (!bRequireShopRange)
	{
		return true;
	}
	const AKWHeroCharacter* Hero = GetHero();
	// Dead players can always buy & sell base shop items while waiting to respawn (fixes mid-lane corpse blocking shop).
	if (Hero && Hero->IsDead())
	{
		return true;
	}
	const UWorld* World = GetWorld();
	if (!Hero || !World)
	{
		return true;
	}
	if (AKWSecretShopVolume::IsHeroInAnySecretShop(Hero))
	{
		return true;
	}
	if (const AKWGameMode* GM = World->GetAuthGameMode<AKWGameMode>())
	{
		return GM->IsInShopZone(Hero->GetTeam(), Hero->GetActorLocation());
	}
	if (const AKWGameState* GS = World->GetGameState<AKWGameState>())
	{
		return GS->IsInShopZone(Hero->GetTeam(), Hero->GetActorLocation());
	}
	return true;
}

namespace
{
	bool RecipeContainsItem(FName CandidateId, FName TargetId, int32 Depth)
	{
		if (Depth > 8 || CandidateId.IsNone() || TargetId.IsNone())
		{
			return false;
		}
		const FKWItemDef* D = UKWItemData::Find(CandidateId);
		if (!D || !D->IsFusion())
		{
			return false;
		}
		for (const FName& CompId : D->Components)
		{
			if (CompId == TargetId || RecipeContainsItem(CompId, TargetId, Depth + 1))
			{
				return true;
			}
		}
		return false;
	}

	void CollectRecipeRecursive(const TArray<FName>& Slots, const TArray<int32>& SlotLevels, FName ItemId, TArray<int32>& UsedSlots, int32& OutDiscount, int32 Depth)
	{
		if (Depth > 8)
		{
			return;
		}
		const FKWItemDef* D = UKWItemData::Find(ItemId);
		if (!D || !D->IsFusion())
		{
			return;
		}
		for (const FName& CompId : D->Components)
		{
			bool bFoundDirect = false;
			for (int32 i = 0; i < Slots.Num(); ++i)
			{
				if (Slots[i] == CompId && !UsedSlots.Contains(i))
				{
					UsedSlots.Add(i);
					if (const FKWItemDef* CD = UKWItemData::Find(CompId))
					{
						const int32 CompLvl = (SlotLevels.IsValidIndex(i) && SlotLevels[i] > 0) ? SlotLevels[i] : 1;
						OutDiscount += CD->GetTotalInvestedCostAtLevel(CompLvl);
					}
					bFoundDirect = true;
					break;
				}
			}
			// Multi-tier upgrade support (T1 -> T6): if player owns lower-tier parts of a component, discount & consume them too!
			if (!bFoundDirect)
			{
				CollectRecipeRecursive(Slots, SlotLevels, CompId, UsedSlots, OutDiscount, Depth + 1);
			}
		}
	}

	bool HasRecipeComponentOwnedRecursive(const TArray<FName>& Slots, FName ComponentId, TArray<int32>& UsedSlots, int32 Depth)
	{
		if (Depth > 8 || ComponentId.IsNone())
		{
			return false;
		}
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			if (Slots[i] == ComponentId && !UsedSlots.Contains(i))
			{
				UsedSlots.Add(i);
				return true;
			}
		}
		const FKWItemDef* CD = UKWItemData::Find(ComponentId);
		if (!CD || !CD->IsFusion())
		{
			return false;
		}
		for (const FName& Sub : CD->Components)
		{
			if (!HasRecipeComponentOwnedRecursive(Slots, Sub, UsedSlots, Depth + 1))
			{
				return false;
			}
		}
		return true;
	}
}

bool UKWItemComponent::HasItemOrUpgrade(FName ItemId) const
{
	if (ItemId.IsNone())
	{
		return false;
	}
	if (FindSlot(ItemId) != INDEX_NONE)
	{
		return true;
	}
	for (const FName& SlotId : Slots)
	{
		if (!SlotId.IsNone() && RecipeContainsItem(SlotId, ItemId, 0))
		{
			return true;
		}
	}
	return false;
}

void UKWItemComponent::CollectOwnedRecipeSlots(FName ItemId, TArray<int32>& OutSlots, int32& OutDiscount) const
{
	OutSlots.Reset();
	OutDiscount = 0;
	CollectRecipeRecursive(Slots, SlotLevels, ItemId, OutSlots, OutDiscount, 0);
}

bool UKWItemComponent::HasRecipeComponentOwned(FName ComponentId) const
{
	TArray<int32> Used;
	return HasRecipeComponentOwnedRecursive(Slots, ComponentId, Used, 0);
}

int32 UKWItemComponent::GetPurchaseCost(FName ItemId) const
{
	const FKWItemDef* D = UKWItemData::Find(ItemId);
	if (!D)
	{
		return 0;
	}
	if (D->bIsCoreUpgradeable)
	{
		const int32 UpgradeSlotIdx = FindUpgradeableCoreSlot(ItemId);
		if (UpgradeSlotIdx != INDEX_NONE)
		{
			return GetUpgradeSlotCost(UpgradeSlotIdx);
		}
		if (FindSlot(ItemId) != INDEX_NONE)
		{
			return 0;
		}
	}
	int32 Discount = 0;
	if (D->IsFusion())
	{
		TArray<int32> Used;
		CollectOwnedRecipeSlots(ItemId, Used, Discount);
	}
	return FMath::Max(0, D->Cost - Discount);
}

FText UKWItemComponent::GetBuyBlocker(FName ItemId) const
{
	const FKWItemDef* D = UKWItemData::Find(ItemId);
	if (!D)
	{
		return NSLOCTEXT("KW", "ShopUnknown", "Unknown item");
	}
	if (D->bIsCoreUpgradeable)
	{
		const int32 UpgradeSlotIdx = FindUpgradeableCoreSlot(ItemId);
		if (UpgradeSlotIdx != INDEX_NONE)
		{
			return GetUpgradeBlocker(UpgradeSlotIdx);
		}
		if (FindSlot(ItemId) != INDEX_NONE)
		{
			return NSLOCTEXT("KW", "UpgradeMaxed", "Already max level (Lv.5)");
		}
	}
	const AKWHeroCharacter* Hero = GetHero();
	if (Hero && Hero->IsDead() && !Hero->IsPlayerHero())
	{
		return NSLOCTEXT("KW", "ShopDead", "Dead");
	}
	if (D->Shop == TEXT("secret"))
	{
		if (!Hero || !AKWSecretShopVolume::IsHeroInAnySecretShop(Hero))
		{
			return NSLOCTEXT("KW", "ShopSecretOnly", "Requires Secret Shop in jungle!");
		}
	}
	else if (!IsInShopRange())
	{
		return NSLOCTEXT("KW", "ShopRange", "Not in shop range (return to base)");
	}
	if (Gold + 0.01f < GetPurchaseCost(ItemId))
	{
		return NSLOCTEXT("KW", "ShopGold", "Not enough gold");
	}
	// Slot check: consumables stack into an existing stack; fusions free the slots of their owned components.
	if (D->Charges > 0 && FindSlot(ItemId) != INDEX_NONE)
	{
		return FText::GetEmpty();
	}
	int32 Freed = 0;
	if (D->IsFusion())
	{
		TArray<int32> Used;
		int32 DummyDiscount = 0;
		CollectOwnedRecipeSlots(ItemId, Used, DummyDiscount);
		Freed = Used.Num();
	}
	if (GetFreeSlotCount() + Freed < 1)
	{
		return NSLOCTEXT("KW", "ShopFull", "Inventory full");
	}
	return FText::GetEmpty();
}

int32 UKWItemComponent::GetUpgradeSlotCost(int32 SlotIndex) const
{
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	if (!D || !D->bIsCoreUpgradeable || D->MaxUpgradeLevel <= 1)
	{
		return 0;
	}
	return D->GetUpgradeCostFromLevel(GetSlotLevel(SlotIndex));
}

FText UKWItemComponent::GetUpgradeBlocker(int32 SlotIndex) const
{
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	if (!D)
	{
		return NSLOCTEXT("KW", "UpgradeEmpty", "Empty slot");
	}
	if (!D->bIsCoreUpgradeable || D->MaxUpgradeLevel <= 1)
	{
		return NSLOCTEXT("KW", "UpgradeNotCore", "Item cannot be upgraded");
	}
	const int32 CurLvl = GetSlotLevel(SlotIndex);
	if (CurLvl >= D->MaxUpgradeLevel)
	{
		return NSLOCTEXT("KW", "UpgradeMaxed", "Already max level (Lv.5)");
	}
	const AKWHeroCharacter* Hero = GetHero();
	if (Hero && Hero->IsDead() && !Hero->IsPlayerHero())
	{
		return NSLOCTEXT("KW", "ShopDead", "Dead");
	}
	if (!IsInShopRange())
	{
		return NSLOCTEXT("KW", "ShopRange", "Not in shop range (return to base)");
	}
	const int32 Cost = GetUpgradeSlotCost(SlotIndex);
	if (Gold + 0.01f < Cost)
	{
		return NSLOCTEXT("KW", "ShopGold", "Not enough gold");
	}
	return FText::GetEmpty();
}

bool UKWItemComponent::UpgradeSlot(int32 SlotIndex)
{
	const FText Blocker = GetUpgradeBlocker(SlotIndex);
	const AKWHeroCharacter* Hero = GetHero();
	const FString Who = Hero ? Hero->GetDisplayName().ToString() : GetNameSafe(GetOwner());
	if (!Blocker.IsEmpty())
	{
		Toast(Blocker);
		UE_LOG(LogKachiWars, Verbose, TEXT("KWShop: %s cannot upgrade slot %d: %s"), *Who, SlotIndex + 1, *Blocker.ToString());
		return false;
	}
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	const int32 OldLvl = GetSlotLevel(SlotIndex);
	const int32 NewLvl = OldLvl + 1;
	const int32 Cost = GetUpgradeSlotCost(SlotIndex);
	if (!SpendGold((float)Cost))
	{
		return false;
	}
	if (SlotLevels.Num() < NumSlots)
	{
		SlotLevels.SetNumZeroed(NumSlots);
	}
	SlotLevels[SlotIndex] = NewLvl;
	InventoryChanged();
	OnItemPurchased.Broadcast(D->Id, Cost);
	UE_LOG(LogKachiWars, Display, TEXT("KWShop: Upgrade %s %s Lv %d -> Lv %d for %d g, gold left %.0f"),
		*Who, *D->DisplayName.ToString(), OldLvl, NewLvl, Cost, Gold);
	if (Hero && Hero->IsPlayerHero())
	{
		Toast(FText::Format(NSLOCTEXT("KW", "CoreUpgraded", "Upgraded {0} to Lv.{1}!"), D->DisplayName, FText::AsNumber(NewLvl)));
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayUiSfx(TEXT("shop_forge"));
		}
	}
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
	{
		Owner->ForceNetUpdate();
	}
	return true;
}

bool UKWItemComponent::BuyItem(FName ItemId)
{
	if (const FKWItemDef* CoreDef = UKWItemData::Find(ItemId); CoreDef && CoreDef->bIsCoreUpgradeable)
	{
		const int32 ExistingCoreSlot = FindUpgradeableCoreSlot(ItemId);
		if (ExistingCoreSlot != INDEX_NONE)
		{
			return UpgradeSlot(ExistingCoreSlot);
		}
	}
	const FText Blocker = GetBuyBlocker(ItemId);
	const AKWHeroCharacter* Hero = GetHero();
	const FString Who = Hero ? Hero->GetDisplayName().ToString() : GetNameSafe(GetOwner());
	if (!Blocker.IsEmpty())
	{
		Toast(Blocker);
		UE_LOG(LogKachiWars, Verbose, TEXT("KWShop: %s cannot buy %s: %s"), *Who, *ItemId.ToString(), *Blocker.ToString());
		return false;
	}
	const FKWItemDef* D = UKWItemData::Find(ItemId);
	const int32 Cost = GetPurchaseCost(ItemId);
	if (!SpendGold((float)Cost))
	{
		return false;
	}
	FString Forged;
	if (D->Charges > 0)
	{
		const int32 Existing = FindSlot(ItemId);
		if (Existing != INDEX_NONE)
		{
			Charges[Existing] += D->Charges;
			InventoryChanged();
			OnItemPurchased.Broadcast(ItemId, Cost);
			if (Hero && Hero->IsPlayerHero())
			{
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("shop_buy")); }
			}
			UE_LOG(LogKachiWars, Display, TEXT("KWShop: %s bought %s (+%d charges) for %d g, gold left %.0f"), *Who, *D->DisplayName.ToString(), D->Charges, Cost, Gold);
			if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
			{
				Owner->ForceNetUpdate();
			}
			return true;
		}
	}
	if (D->IsFusion())
	{
		TArray<int32> Used;
		int32 DummyDiscount = 0;
		CollectOwnedRecipeSlots(ItemId, Used, DummyDiscount);
		for (int32 S : Used)
		{
			if (Slots.IsValidIndex(S) && !Slots[S].IsNone())
			{
				const FName ConsumedId = Slots[S];
				SetSlot(S, NAME_None);
				Forged += FString::Printf(TEXT("%s%s"), Forged.IsEmpty() ? TEXT("") : TEXT("+"), *ConsumedId.ToString());
			}
		}
	}
	SetSlot(FindSlot(NAME_None), ItemId);
	InventoryChanged();
	OnItemPurchased.Broadcast(ItemId, Cost);
	UE_LOG(LogKachiWars, Display, TEXT("KWShop: %s bought %s for %d g%s, gold left %.0f, slots=[%s]"), *Who, *D->DisplayName.ToString(), Cost,
		Forged.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (auto-forge used %s)"), *Forged), Gold,
		*FString::JoinBy(Slots, TEXT(","), [](const FName& N) { return N.IsNone() ? FString(TEXT("-")) : N.ToString(); }));
	if (Hero && Hero->IsPlayerHero())
	{
		const FText Msg = (D->Tier >= 6 && D->IsFusion())
			? FText::Format(NSLOCTEXT("KW", "ShopSingularity", "Forged Singularity T6: {0}!"), D->DisplayName)
			: ((D->Tier >= 3 && D->IsFusion())
				? FText::Format(NSLOCTEXT("KW", "ShopUpgraded", "Upgraded T{0} Build: {1}!"), FText::AsNumber(D->Tier), D->DisplayName)
				: (D->IsFusion()
					? FText::Format(NSLOCTEXT("KW", "ShopBuilt", "Built {0}!"), D->DisplayName)
					: FText::Format(NSLOCTEXT("KW", "ShopBought", "Purchased {0}"), D->DisplayName)));
		Toast(Msg);
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayUiSfx(D->IsFusion() ? TEXT("shop_forge") : TEXT("shop_buy"));
		}
	}
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
	{
		Owner->ForceNetUpdate();
	}
	return true;
}

int32 UKWItemComponent::GetSellValue(int32 SlotIndex) const
{
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	if (!D)
	{
		return 0;
	}
	const int32 Invested = D->GetTotalInvestedCostAtLevel(GetSlotLevel(SlotIndex));
	int32 Refund = FMath::RoundToInt((float)Invested * UKWItemData::SellRefund);
	if (D->Charges > 0 && Charges.IsValidIndex(SlotIndex))
	{
		Refund = FMath::RoundToInt(Refund * (float)Charges[SlotIndex] / (float)FMath::Max(1, D->Charges));
	}
	return FMath::Max(0, Refund);
}

bool UKWItemComponent::SellItem(int32 SlotIndex)
{
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	if (!D)
	{
		return false;
	}
	if (!IsInShopRange())
	{
		Toast(NSLOCTEXT("KW", "ShopSellRange", "Not in shop range (return to base to sell)"));
		return false;
	}
	const int32 Refund = GetSellValue(SlotIndex);
	SetSlot(SlotIndex, NAME_None);
	AddGold((float)Refund);
	InventoryChanged();
	const AKWHeroCharacter* Hero = GetHero();
	UE_LOG(LogKachiWars, Display, TEXT("KWShop: %s sold %s for %d g"), Hero ? *Hero->GetDisplayName().ToString() : TEXT("?"), *D->DisplayName.ToString(), Refund);
	if (Hero && Hero->IsPlayerHero())
	{
		Toast(FText::Format(NSLOCTEXT("KW", "ShopSold", "Sold {0} for +{1} g"), D->DisplayName, FText::AsNumber(Refund)));
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayUiSfx(TEXT("shop_sell"));
		}
	}
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
	{
		Owner->ForceNetUpdate();
	}
	return true;
}

bool UKWItemComponent::UseItemSlot(int32 SlotIndex)
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero)
	{
		return false;
	}
	return UseItemSlotAt(SlotIndex, GetFacingAim(SlotIndex));
}

FVector UKWItemComponent::GetFacingAim(int32 SlotIndex) const
{
	const AKWHeroCharacter* Hero = GetHero();
	if (!Hero)
	{
		return FVector::ZeroVector;
	}
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	const float ForwardDist = (D && D->ActiveId == TEXT("place_ward")) ? KW_M(2.5f) : KW_M(14.f);
	return Hero->GetActorLocation() + Hero->GetActorForwardVector().GetSafeNormal2D() * ForwardDist;
}

bool UKWItemComponent::UseItemSlotAt(int32 SlotIndex, FVector TargetLocation)
{
	FText Message;
	const bool bUsed = TryUseItemSlotAt(SlotIndex, TargetLocation, Message);
	if (!Message.IsEmpty())
	{
		Toast(Message);
	}
	return bUsed;
}

bool UKWItemComponent::TryUseItemSlotAt(int32 SlotIndex, FVector TargetLocation, FText& OutMessage)
{
	OutMessage = FText::GetEmpty();
	AKWHeroCharacter* Hero = GetHero();
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	if (!Hero || !D)
	{
		return false;
	}
	if (D->ActiveId.IsNone())
	{
		OutMessage = FText::Format(NSLOCTEXT("KW", "ItemPassive", "{0} is always active: no key needed"), D->DisplayName);
		return false;
	}
	if (Hero->IsDead())
	{
		OutMessage = NSLOCTEXT("KW", "ItemDead", "Items cannot be used while dead");
		return false;
	}
	if (Hero->IsStunned() && D->ActiveId != TEXT("cleanse_haste"))
	{
		OutMessage = NSLOCTEXT("KW", "ItemStunned", "Stunned: items cannot be used");
		return false;
	}
	if (const float Cd = GetSlotCooldownRemaining(SlotIndex); Cd > 0.f)
	{
		OutMessage = FText::Format(NSLOCTEXT("KW", "ItemCdLeft", "{0} ready in {1} s"), D->DisplayName, FText::AsNumber(FMath::CeilToInt(Cd)));
		return false;
	}
	bool bUsed = false;
	if (D->ActiveId == TEXT("blink"))
	{
		if (const float Since = Hero->GetSecondsSinceHeroDamage(); Since < 3.f)
		{
			OutMessage = FText::Format(NSLOCTEXT("KW", "BlinkDisabledLeft", "Hit by a hero: blink works again in {0} s"), FText::AsNumber(FMath::Max(1, FMath::CeilToInt(3.f - Since))));
			return false;
		}
		bUsed = Hero->BlinkTo(TargetLocation, KW_M(14.f));
		if (!bUsed)
		{
			OutMessage = NSLOCTEXT("KW", "BlinkBlocked", "No room to blink that way");
		}
	}
	else if (D->ActiveId == TEXT("heal_potion"))
	{
		if (Hero->GetHealth() >= Hero->GetMaxHealth() - 1.f)
		{
			OutMessage = NSLOCTEXT("KW", "HealthFull", "Health is already full");
			return false;
		}
		Hero->Heal(300.f, Hero);
		Hero->AddHealOverTime(450.f, 9.f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("34D399")), 0.8f, Hero->GetUnitRadius() * 2.f);
		}
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("mana_drink"))
	{
		if (Hero->GetMana() >= Hero->GetMaxMana() - 1.f)
		{
			OutMessage = NSLOCTEXT("KW", "ManaFull", "Mana is already full");
			return false;
		}
		Hero->SetMana(FMath::Min(Hero->GetMaxMana(), Hero->GetMana() + 600.f));
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("38BDF8")), 0.8f, Hero->GetUnitRadius() * 2.f);
		}
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("overclock"))
	{
		Hero->GrantOverdrive(6.5f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("FF5A36")), 1.0f, Hero->GetUnitRadius() * 2.4f);
		}
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("town_portal"))
	{
		// A slower recall (B key) that is already running is replaced by the ticket's.
		if (Hero->GetRecallRemaining() > 0.f && (Hero->IsTicketRecall() || Hero->GetRecallRemaining() <= 2.5f))
		{
			OutMessage = NSLOCTEXT("KW", "AlreadyRecalling", "Already recalling");
			return false;
		}
		Hero->BeginRecall(2.5f, true);
		if (!Hero->IsRecalling())
		{
			OutMessage = NSLOCTEXT("KW", "RecallBlocked", "Cannot recall right now");
			return false;
		}
		// The ticket is spent when the hero arrives (OnTicketRecallFinished): a hit or a step during the channel does not cost it.
		PlayUseCue(*D);
		return true;
	}
	else if (D->ActiveId == TEXT("team_barrier"))
	{
		const int32 HeroLvl = FMath::Max(1, Hero->GetHeroLevel());
		const float PowerMult = 1.f + Hero->GetTotalHealPowerBonus();
		const float HealAmt = (320.f + 18.f * (float)HeroLvl) * PowerMult;
		const float ShieldAmt = (380.f + 22.f * (float)HeroLvl) * PowerMult;
		Hero->Heal(HealAmt, Hero);
		Hero->AddShield(ShieldAmt, 6.0f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("34D399")), 1.f, KW_M(12.f), nullptr, 1.0f);
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("34D399")), 1.3f, KW_M(5.f));
			for (AKWHeroCharacter* Ally : Events->GetHeroes())
			{
				if (Ally && Ally != Hero && Ally->GetTeam() == Hero->GetTeam() && Ally->IsTargetable() && Hero->DistanceTo2D(Ally) <= KW_M(12.f))
				{
					Ally->Heal(HealAmt * 0.90f, Hero);
					Ally->AddShield(ShieldAmt * 0.90f, 6.0f);
					Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Ally->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("34D399")), 0.85f, Ally->GetUnitRadius() * 2.2f);
				}
			}
		}
		OutMessage = NSLOCTEXT("KW", "SanctuaryWave", "SANCTUARY WAVE: Team Heal & Shield deployed!");
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("cleanse_haste"))
	{
		const int32 HeroLvl = FMath::Max(1, Hero->GetHeroLevel());
		const float PowerMult = 1.f + Hero->GetTotalHealPowerBonus();
		const float ShieldAmt = (280.f + 15.f * (float)HeroLvl) * PowerMult;
		Hero->ClearStun();
		Hero->ClearStatusEffects();
		Hero->ClearDefenseBreak();
		Hero->GrantOverdrive(4.0f);
		Hero->AddShield(ShieldAmt, 4.5f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_Parry"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("2DD4BF")), 1.4f, KW_M(5.f));
			for (AKWHeroCharacter* Ally : Events->GetHeroes())
			{
				if (Ally && Ally != Hero && Ally->GetTeam() == Hero->GetTeam() && Ally->IsTargetable() && Hero->DistanceTo2D(Ally) <= KW_M(10.f))
				{
					Ally->ClearStun();
					Ally->ClearStatusEffects();
					Ally->ClearDefenseBreak();
					Ally->GrantOverdrive(4.0f);
					Ally->AddShield(ShieldAmt * 0.90f, 4.5f);
					Events->SpawnVfx(TEXT("NS_Parry"), Ally->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("2DD4BF")), 0.95f, Ally->GetUnitRadius() * 2.2f);
				}
			}
		}
		OutMessage = NSLOCTEXT("KW", "RescueCleanse", "RESCUE CLEANSE: Stuns purged + Team Haste & Shield!");
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("fortress_stance"))
	{
		const int32 HeroLvl = FMath::Max(1, Hero->GetHeroLevel());
		const float ShieldAmt = (450.f + 25.f * (float)HeroLvl) * (1.f + Hero->GetTotalHealPowerBonus());
		Hero->GrantFortressStance(3.5f);
		Hero->AddShield(ShieldAmt, 4.5f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_Parry"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("F59E0B")), 1.55f, KW_M(4.5f));
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("EF4444")), 1.25f, KW_M(3.8f));
		}
		OutMessage = NSLOCTEXT("KW", "FortressStance", "FORTRESS MODE: Unstoppable + 35% Damage Reduction (3.5s)!");
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("sleep_mode"))
	{
		// Sleep Mode Switch: 2 s untouchable, but the hero cannot act (the Aegis stasis pattern: invulnerable + stun).
		const float Seconds = 2.f;
		Hero->CancelRecall();
		Hero->ClearForcedMove();
		Hero->SetInvulnerable(Seconds);
		Hero->ApplyStun(Seconds, true, true); // a self-stasis: stun immunity does not let the hero act through it
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_Parry"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("93C5FD")), 1.3f, Hero->GetUnitRadius() * 2.6f);
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("BFDBFE")), 1.1f, Hero->GetUnitRadius() * 2.2f);
		}
		OutMessage = NSLOCTEXT("KW", "SleepMode", "SLEEP MODE: untouchable for 2 s");
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("place_ward"))
	{
		if (UWorld* PlaceWorld = GetWorld())
		{
			const FVector HeroLoc = Hero->GetActorLocation();
			FVector PlaceLoc = TargetLocation;
			if (PlaceLoc.IsNearlyZero())
			{
				PlaceLoc = HeroLoc + Hero->GetActorForwardVector().GetSafeNormal2D() * KW_M(2.5f);
			}
			else
			{
				const FVector Delta2D(PlaceLoc.X - HeroLoc.X, PlaceLoc.Y - HeroLoc.Y, 0.f);
				const float MaxWardRange = KW_M(6.5f);
				if (Delta2D.Size() > MaxWardRange)
				{
					const FVector Clamped = HeroLoc + Delta2D.GetSafeNormal() * MaxWardRange;
					PlaceLoc.X = Clamped.X;
					PlaceLoc.Y = Clamped.Y;
				}
			}
			// Trace vertically onto high-ground cliffs or river/boss pit terrain so wards reveal elevated areas cleanly.
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(KWWardPlace), false);
			Q.AddIgnoredActor(Hero);
			if (PlaceWorld->LineTraceSingleByChannel(Hit, FVector(PlaceLoc.X, PlaceLoc.Y, HeroLoc.Z + 1200.f), FVector(PlaceLoc.X, PlaceLoc.Y, HeroLoc.Z - 1200.f), ECC_WorldStatic, Q))
			{
				PlaceLoc = Hit.ImpactPoint;
			}
			else
			{
				PlaceLoc.Z = Hero->GetFeetLocation().Z;
			}

			AKWVisionWard* Ward = nullptr;
			if (AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(PlaceWorld))
			{
				Ward = Fow->SpawnWard(Hero->GetTeam(), PlaceLoc, false);
			}
			else
			{
				Ward = AKWVisionWard::SpawnWardDirect(PlaceWorld, Hero->GetTeam(), PlaceLoc, false);
			}
			if (Ward)
			{
				if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
				{
					Events->SpawnVfx(TEXT("NS_PowerEnhancement"), PlaceLoc, FRotator::ZeroRotator, KWColors::Hex(TEXT("2DD4BF")), 0.7f, 180.f);
				}
				OutMessage = NSLOCTEXT("KW", "WardPlaced", "Observer Ward Cam deployed (180s vision)");
				bUsed = true;
			}
		}
	}
	if (!bUsed)
	{
		return false;
	}
	PlayUseCue(*D);
	SpendUse(SlotIndex, *D);
	return true;
}

int32 UKWItemComponent::FindReadyEffectSlot(TFunctionRef<float(const FKWItemStats&)> Field) const
{
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const FKWItemDef* D = UKWItemData::Find(Slots[i]);
		if (D && Field(D->Stats) > 0.f && GetSlotCooldownRemaining(i) <= 0.f)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UKWItemComponent::StartEffectCooldown(int32 SlotIndex, float Seconds)
{
	if (!CooldownEnd.IsValidIndex(SlotIndex) || Seconds <= 0.f)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	const double Now = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	CooldownEnd[SlotIndex] = Now + Seconds;
	CooldownTotal[SlotIndex] = Seconds;
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
	{
		Owner->ForceNetUpdate();
	}
}

void UKWItemComponent::OnTicketRecallFinished()
{
	const int32 SlotIndex = FindActiveSlot(TEXT("town_portal"));
	if (const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex)))
	{
		SpendUse(SlotIndex, *D);
	}
}

void UKWItemComponent::PlayUseCue(const FKWItemDef& Def) const
{
	const AKWHeroCharacter* Hero = GetHero();
	const UWorld* World = GetWorld();
	const FKWItemDef* D = &Def;
	if (!Hero)
	{
		return;
	}
	const FName UseCue = (D->ActiveId == TEXT("blink")) ? FName(TEXT("flash_step"))
		: (D->ActiveId == TEXT("heal_potion") || D->ActiveId == TEXT("mana_drink") || D->ActiveId == TEXT("place_ward") || D->ActiveId == TEXT("team_barrier")) ? FName(TEXT("rune_pickup"))
		: (D->ActiveId == TEXT("overclock") || D->ActiveId == TEXT("cleanse_haste") || D->ActiveId == TEXT("fortress_stance") || D->ActiveId == TEXT("sleep_mode")) ? FName(TEXT("energy_beam"))
		: (D->ActiveId == TEXT("town_portal")) ? FName(TEXT("recall_cast"))
		: FName(TEXT("item_use"));
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(UseCue, Hero->GetActorLocation(), 1.f, 0.90f);
	}
	if (World && (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer))
	{
		if (AKWGameState* MutGS = World->GetGameState<AKWGameState>())
		{
			MutGS->MulticastWorldSfx(UseCue, Hero->GetActorLocation(), 1.f);
		}
	}
}

void UKWItemComponent::SpendUse(int32 SlotIndex, const FKWItemDef& Def)
{
	const AKWHeroCharacter* Hero = GetHero();
	const UWorld* World = GetWorld();
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	const double Now = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	const float EffectiveCooldown = Def.GetActiveCooldownAtLevel(GetSlotLevel(SlotIndex));
	CooldownEnd[SlotIndex] = Now + EffectiveCooldown;
	CooldownTotal[SlotIndex] = EffectiveCooldown;
	const FName UsedId = Def.Id;
	UE_LOG(LogKachiWars, Display, TEXT("KWShop: %s used %s (slot %d)"), Hero ? *Hero->GetDisplayName().ToString() : TEXT("?"), *Def.DisplayName.ToString(), SlotIndex + 1);
	if (Def.Charges > 0)
	{
		Charges[SlotIndex]--;
		if (Charges[SlotIndex] <= 0)
		{
			SetSlot(SlotIndex, NAME_None);
			InventoryChanged();
		}
		else
		{
			OnInventoryChanged.Broadcast();
		}
	}
	OnItemUsed.Broadcast(SlotIndex, UsedId);
	if (AActor* Owner = GetOwner(); Owner && Owner->HasAuthority())
	{
		Owner->ForceNetUpdate();
	}
}

TArray<FKWBuildGuideStage> UKWItemComponent::GetSuggestedBuild(int32 MaxStages, TArray<int32>& OutStageIdx) const
{
	TArray<FKWBuildGuideStage> Out;
	OutStageIdx.Reset();
	const AKWHeroCharacter* Hero = GetHero();
	if (!Hero)
	{
		return Out;
	}
	const bool bFull = GetFreeSlotCount() <= 0;
	auto ShouldShow = [&](const FKWItemDef& Def) -> bool
	{
		const int32 CoreSlot = Def.bIsCoreUpgradeable ? FindSlot(Def.Id) : INDEX_NONE;
		if (CoreSlot != INDEX_NONE)
		{
			return GetSlotLevel(CoreSlot) < Def.MaxUpgradeLevel && Gold + 0.01f >= (float)GetUpgradeSlotCost(CoreSlot);
		}
		if (HasItemOrUpgrade(Def.Id))
		{
			return false;
		}
		if (bFull)
		{
			// No room: only a recipe that uses up an owned part still fits.
			TArray<int32> PartSlots;
			int32 Discount = 0;
			CollectOwnedRecipeSlots(Def.Id, PartSlots, Discount);
			return PartSlots.Num() > 0;
		}
		return true;
	};
	const FName ClassId = Hero->GetClassDef().Id;
	const TArray<FKWBuildGuideStage>& Stages = UKWItemData::GetRecommendedBuildStages(ClassId);
	TSet<FName> Listed;
	for (int32 SIdx = 0; SIdx < FMath::Min(Stages.Num(), SuggestedBuildMaxTier); ++SIdx)
	{
		FKWBuildGuideStage Rows;
		Rows.StageTitle = Stages[SIdx].StageTitle;
		for (const FName& Id : Stages[SIdx].ItemIds)
		{
			Listed.Add(Id);
			const FKWItemDef* Def = UKWItemData::Find(Id);
			if (Def && ShouldShow(*Def))
			{
				Rows.ItemIds.Add(Id);
			}
		}
		if (Rows.ItemIds.Num() > 0 && Out.Num() < MaxStages)
		{
			Out.Add(MoveTemp(Rows));
			OutStageIdx.Add(SIdx);
		}
	}
	// The guide is done but a slot is still free: keep suggesting the next items of the hero's role build.
	if (Out.Num() < MaxStages && !bFull)
	{
		FKWBuildGuideStage Fill;
		Fill.StageTitle = TEXT("NEXT  \u00B7  FILL YOUR FREE SLOTS");
		for (const FName& Id : UKWItemData::GetBotBuild(ClassId))
		{
			const FKWItemDef* Def = UKWItemData::Find(Id);
			if (Def && !Listed.Contains(Id) && Def->Shop != TEXT("consumables") && Def->Shop != TEXT("secret") && ShouldShow(*Def))
			{
				Listed.Add(Id);
				Fill.ItemIds.Add(Id);
				if (Fill.ItemIds.Num() >= 3)
				{
					break;
				}
			}
		}
		// Still room: Core items that suit the hero (its attribute or universal; tank / support Cores only for heroes whose guide has them).
		bool bRoleTank = false, bRoleSupport = false;
		for (const FName& Id : Listed)
		{
			if (const FKWItemDef* Def = UKWItemData::Find(Id)) { bRoleTank |= Def->bIsTankItem; bRoleSupport |= Def->bIsSupportItem; }
		}
		const EKWHeroAttr HeroAttr = Hero->GetClassDef().Classification;
		for (const FKWItemDef& Def : UKWItemData::GetItems())
		{
			if (Fill.ItemIds.Num() >= 3)
			{
				break;
			}
			if (Def.bIsCoreUpgradeable && !Listed.Contains(Def.Id) && !UKWItemData::IsOffSpecItem(Def, HeroAttr)
				&& (!Def.bIsTankItem || bRoleTank) && (!Def.bIsSupportItem || bRoleSupport) && ShouldShow(Def))
			{
				Listed.Add(Def.Id);
				Fill.ItemIds.Add(Def.Id);
			}
		}
		if (Fill.ItemIds.Num() > 0)
		{
			Out.Add(MoveTemp(Fill));
			OutStageIdx.Add(Stages.Num() > 0 ? Stages.Num() - 1 : 0);
		}
	}
	return Out;
}
