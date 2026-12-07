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
	Charges.Init(0, NumSlots);
	CooldownEnd.Init(0.0, NumSlots);
	CooldownTotal.Init(0.f, NumSlots);
}

void UKWItemComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UKWItemComponent, Gold);
	DOREPLIFETIME(UKWItemComponent, Slots);
	DOREPLIFETIME(UKWItemComponent, Charges);
	DOREPLIFETIME(UKWItemComponent, CooldownEnd);
	DOREPLIFETIME(UKWItemComponent, CooldownTotal);
}

void UKWItemComponent::OnRep_Gold()
{
	OnGoldChanged.Broadcast(Gold);
}

void UKWItemComponent::OnRep_Slots()
{
	FKWItemStats Sum;
	for (const FName& Id : Slots)
	{
		if (const FKWItemDef* D = UKWItemData::Find(Id))
		{
			Sum.Accumulate(D->Stats);
		}
	}
	CachedStats = Sum;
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
	Slots[SlotIndex] = ItemId;
	const FKWItemDef* D = UKWItemData::Find(ItemId);
	Charges[SlotIndex] = D ? D->Charges : 0;
	CooldownEnd[SlotIndex] = 0.0;
	CooldownTotal[SlotIndex] = 0.f;
}

void UKWItemComponent::InventoryChanged()
{
	FKWItemStats Sum;
	for (const FName& Id : Slots)
	{
		if (const FKWItemDef* D = UKWItemData::Find(Id))
		{
			Sum.Accumulate(D->Stats);
		}
	}
	CachedStats = Sum;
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
	for (const FName& Id : Slots)
	{
		if (const FKWItemDef* D = UKWItemData::Find(Id))
		{
			V += D->Cost;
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
		if (Depth > 4 || CandidateId.IsNone() || TargetId.IsNone())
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

	void CollectRecipeRecursive(const TArray<FName>& Slots, FName ItemId, TArray<int32>& UsedSlots, int32& OutDiscount, int32 Depth)
	{
		if (Depth > 4)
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
						OutDiscount += CD->Cost;
					}
					bFoundDirect = true;
					break;
				}
			}
			// Multi-tier upgrade support: if player owns the Tier-1 parts of a Tier-2 component, discount & consume them too!
			if (!bFoundDirect)
			{
				CollectRecipeRecursive(Slots, CompId, UsedSlots, OutDiscount, Depth + 1);
			}
		}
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
	CollectRecipeRecursive(Slots, ItemId, OutSlots, OutDiscount, 0);
}

bool UKWItemComponent::HasRecipeComponentOwned(FName ComponentId) const
{
	if (FindSlot(ComponentId) != INDEX_NONE)
	{
		return true;
	}
	const FKWItemDef* CD = UKWItemData::Find(ComponentId);
	if (!CD || !CD->IsFusion())
	{
		return false;
	}
	for (const FName& Sub : CD->Components)
	{
		if (FindSlot(Sub) == INDEX_NONE)
		{
			return false;
		}
	}
	return true;
}

int32 UKWItemComponent::GetPurchaseCost(FName ItemId) const
{
	const FKWItemDef* D = UKWItemData::Find(ItemId);
	if (!D)
	{
		return 0;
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

bool UKWItemComponent::BuyItem(FName ItemId)
{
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
		const FText Msg = D->Tier >= 3
			? FText::Format(NSLOCTEXT("KW", "ShopUpgraded", "Upgraded Build: {0}!"), D->DisplayName)
			: (D->IsFusion()
				? FText::Format(NSLOCTEXT("KW", "ShopBuilt", "Built {0}!"), D->DisplayName)
				: FText::Format(NSLOCTEXT("KW", "ShopBought", "Purchased {0}"), D->DisplayName));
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
	int32 Refund = FMath::RoundToInt(D->Cost * UKWItemData::SellRefund);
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
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	const float ForwardDist = (D && D->ActiveId == TEXT("place_ward")) ? KW_M(2.5f) : KW_M(14.f);
	const FVector Aim = Hero->GetActorLocation() + Hero->GetActorForwardVector().GetSafeNormal2D() * ForwardDist;
	return UseItemSlotAt(SlotIndex, Aim);
}

bool UKWItemComponent::UseItemSlotAt(int32 SlotIndex, FVector TargetLocation)
{
	AKWHeroCharacter* Hero = GetHero();
	const FKWItemDef* D = UKWItemData::Find(GetItemInSlot(SlotIndex));
	if (!Hero || !D || D->ActiveId.IsNone() || Hero->IsDead() || Hero->IsStunned())
	{
		return false;
	}
	if (GetSlotCooldownRemaining(SlotIndex) > 0.f)
	{
		Toast(NSLOCTEXT("KW", "ItemCd", "Item on cooldown"));
		return false;
	}
	bool bUsed = false;
	if (D->ActiveId == TEXT("blink"))
	{
		if (Hero->GetSecondsSinceHeroDamage() < 3.f)
		{
			Toast(NSLOCTEXT("KW", "BlinkDisabled", "Blink disabled by recent hero damage"));
			return false;
		}
		bUsed = Hero->BlinkTo(TargetLocation, KW_M(14.f));
	}
	else if (D->ActiveId == TEXT("heal_potion"))
	{
		Hero->Heal(500.f, Hero);
		Hero->AddHealOverTime(1500.f, 3.f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("34D399")), 0.8f, Hero->GetUnitRadius() * 2.f);
		}
		bUsed = true;
	}
	else if (D->ActiveId == TEXT("mana_drink"))
	{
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
		if (!Hero->IsRecalling())
		{
			Hero->BeginRecall(2.5f);
			bUsed = Hero->IsRecalling();
		}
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
				Toast(NSLOCTEXT("KW", "WardPlaced", "Observer Ward Cam deployed (180s vision)"));
				bUsed = true;
			}
		}
	}
	if (!bUsed)
	{
		return false;
	}
	const UWorld* World = GetWorld();
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	const double Now = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	CooldownEnd[SlotIndex] = Now + D->ActiveCooldown;
	CooldownTotal[SlotIndex] = D->ActiveCooldown;
	const FName UsedId = D->Id;
	const FName UseCue = (D->ActiveId == TEXT("blink")) ? FName(TEXT("flash_step"))
		: (D->ActiveId == TEXT("heal_potion") || D->ActiveId == TEXT("mana_drink") || D->ActiveId == TEXT("place_ward")) ? FName(TEXT("rune_pickup"))
		: (D->ActiveId == TEXT("overclock")) ? FName(TEXT("energy_beam"))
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
	UE_LOG(LogKachiWars, Display, TEXT("KWShop: %s used %s (slot %d)"), *Hero->GetDisplayName().ToString(), *D->DisplayName.ToString(), SlotIndex + 1);
	if (D->Charges > 0)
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
	return true;
}
