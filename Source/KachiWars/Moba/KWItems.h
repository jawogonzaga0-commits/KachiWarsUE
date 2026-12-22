// Kachi Wars — item catalog for the PC Worth shop (T1..T6 builds, Lv.1-Lv.5 upgradeable Core items, Supplies & Secret Tier).
// Numbers are calibrated from the web build (itemsCatalog.js) and extended through T4-T6 Singularity tiers + Unite Core gear.
// Stats are aggregated per hero by UKWItemComponent (using level-scaled GetStatsAtLevel) and folded into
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
	/** Outgoing heal & shield amplification fraction (Support items, e.g. 0.25 = +25% heal & shield power). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HealPower = 0.f;
	/** Flat Tenacity bonus fraction (Tank items, stacks toward archetype Tenacity cap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Tenacity = 0.f;
	/** Thornmail reflection fraction (Tank items, reflects incoming Physical/Basic damage back to attackers as Magical damage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DamageReflect = 0.f;
	/** Guardian Aura Armor granted to nearby allied heroes within 12m (plus AllyAuraArmor * 0.5% Magic Resist). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AllyAuraArmor = 0.f;
	/** Fraction of physical damage dealt that heals the hero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Lifesteal = 0.f;
	/** Fraction of magical / pure damage dealt that heals the hero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SpellLifesteal = 0.f;
	/** Size of the shield that absorbs magical damage only (recharges 8 s after the last magical hit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MagicShield = 0.f;
	/** Fraction of physical damage removed after armour (capped at 35 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PhysicalReduction = 0.f;
	/** Minus armor: each hit takes this many armor points from the enemy for 4 s (strongest source counts, not summed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ArmorShred = 0.f;

	// ---------------- effect parts (Wave 1). Every field: the strongest item counts, never summed ----------------
	/** Physical hits on enemy heroes THROTTLE them (healing, regen, lifesteal, new shields cut by this fraction) for 3 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ThrottleOnPhysical = 0.f;
	/** Magical skill hits on enemy heroes THROTTLE them by this fraction for 3 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ThrottleOnMagic = 0.f;
	/** Magical skill hits burn this fraction of the target's max HP over 3 s (Overheat; capped on minions, camps and bosses). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float OverheatPctMaxHp = 0.f;
	/** Aura: enemy heroes within 6 m attack this fraction slower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AuraAttackSlow = 0.f;
	/** Aura: enemy heroes within 6 m are THROTTLED by this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AuraThrottle = 0.f;
	/** Ignores this fraction of the target's armor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ArmorPen = 0.f;
	/** Ignores this fraction of the target's magic resist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MagicPen = 0.f;
	/** Each magical hit taken: this fraction less magical damage for 4 s, up to 4 stacks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MagicStackReduction = 0.f;
	/** Dropping below 35 % HP from an enemy hit: a shield this big for 5 s and 20 % less damage for 3 s (75 s cooldown). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float LowHpShield = 0.f;
	/** After a skill, the next basic attack within 5 s deals this much extra pure damage (+10 % move speed 2 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ChargedHitDamage = 0.f;
	/** Your hits shut down enemy heroes left below this fraction of max HP. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ExecuteHpPct = 0.f;
	/** An ally hero within 12 m drops below 30 % HP in a fight: a shield this big for 5 s (45 s cooldown). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AllyRescueShield = 0.f;
	/** Kill or assist: R and F lose this fraction of their remaining cooldown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float TakedownUltCut = 0.f;
	/** Thornmail: basic attackers are slowed by this fraction for 1 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackerSlow = 0.f;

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
	/** basic | core | consumables | tier2 | tier3 | tier4 | tier5 | tier6 | secret */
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
	/** Active ability id: blink | heal_potion | mana_drink | overclock | town_portal | place_ward | team_barrier | cleanse_haste | fortress_stance | sleep_mode (NAME_None = passive only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ActiveId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ActiveCooldown = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor::White;
	/** True for Core items upgradeable in-slot from Lv.1 up to MaxUpgradeLevel (Lv.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bIsCoreUpgradeable = false;
	/** Maximum upgrade level (1 = non-upgradeable, 5 = Lv.1..Lv.5 Core item). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MaxUpgradeLevel = 1;
	/** Bonus Unite scoring speed fraction at Lv.1 (e.g. 0.20 = +20% faster dunking; scales with upgrade level). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ScoreSpeedBonus = 0.f;
	/** Dedicated role tags for quick Shop filtering (TANK / SUP tabs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bIsSupportItem = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bIsTankItem = false;

	bool IsFusion() const { return Components.Num() > 0; }
	/** Stats scaled cleanly by 1.0 + 0.35 * (Level - 1) with safe caps on CDR/MR/Crit and gentle CritMult scaling. */
	FKWItemStats GetStatsAtLevel(int32 Level) const;
	/** Gold cost to upgrade from CurrentLevel -> CurrentLevel + 1 (0 if non-upgradeable or >= MaxUpgradeLevel). */
	int32 GetUpgradeCostFromLevel(int32 CurrentLevel) const;
	/** Total base + upgrade gold invested to reach Level. */
	int32 GetTotalInvestedCostAtLevel(int32 Level) const;
	/** Level-scaled Unite scoring speed bonus fraction. */
	float GetScoreSpeedBonusAtLevel(int32 Level) const;
	/** Level-scaled active cooldown (e.g. Blink Charm reduces CD by 1.5s per upgrade level: 14s -> 8s at Lv.5). */
	float GetActiveCooldownAtLevel(int32 Level) const;
};

/** One stage in the start-of-match Recommended PC Build guide (Starter -> T2 -> T3 -> T4 -> T5 -> T6). */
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
	/** True for all upgradeable Lv.1-Lv.5 Core items (7 universal PC parts + 3 Unite Core gears). */
	static bool IsCoreItem(const FKWItemDef& D) { return D.bIsCoreUpgradeable; }
	UFUNCTION(BlueprintCallable, Category = "KW|Items") static bool IsCoreItemById(FName ItemId);
	/** True for Jungle Secret-Shop items (distinguishes Secret Tier=4 from T4 PC Worth builds). */
	static bool IsSecretItem(const FKWItemDef& D) { return D.Shop == TEXT("secret"); }
	/** True for Support-role items (Heal/Shield Power, Cleanse/Barrier actives, Guardian Aura). */
	static bool IsSupportItem(const FKWItemDef& D);
	/** True for Tank-role frontline items (Thornmail, Fortress DR, Armor/HP/Tenacity). */
	static bool IsTankItem(const FKWItemDef& D);
	/** All upgradeable Core item definitions in catalog order. */
	static TArray<const FKWItemDef*> GetCoreItems();
	/** Compact tier tag ("T1".."T6", "CORE", "USE", "SECRET"). */
	static FString GetTierLabel(const FKWItemDef& D);

	// ---------------- Archetype item limitations & role stat caps ----------------
	/** Global hero passive HP regeneration scale (10% of legacy baseline for tighter tactical combat). */
	static constexpr float GlobalHpRegenScale = 0.10f;
	/** True when an item's AttrFocus mismatches a hero's primary archetype (e.g. INT hero equipping STR or AGI item). */
	static bool IsOffSpecItem(const FKWItemDef& Item, EKWHeroAttr HeroAttr);
	/** Item stats adjusted for HeroAttr (on-spec / universal = 100%; off-spec dampened to prevent cross-role abuse). */
	static FKWItemStats GetEffectiveStatsForHero(const FKWItemDef& Item, int32 Level, EKWHeroAttr HeroAttr);
	/** Damage output penalty fraction per off-spec item equipped (INT: 12%, STR/AGI: 10%). */
	static float GetOffSpecDamagePenaltyPerItem(EKWHeroAttr HeroAttr);
	/** Maximum cumulative off-spec damage penalty fraction (INT: 50%, STR/AGI: 45%). */
	static float GetOffSpecMaxDamagePenalty(EKWHeroAttr HeroAttr);
	/** Archetype Max HP ceiling (INT stays glass-cannon, AGI stays mobile carry, STR/POW is the true frontline tank). */
	/** Unchanged up to half the ceiling, then every further point gives less and the value approaches the ceiling. */
	static float SoftCap(float Value, float Ceiling);
	static constexpr float MaxCritMultiplier = 2.5f;
	static constexpr float MinAttackInterval = 0.25f;
	/** Attack damage ceiling before the per-hero multiplier. */
	static float GetArchetypeMaxAttackCap(EKWHeroAttr HeroAttr, int32 HeroLevel);
	static float GetArchetypeMaxHpCap(EKWHeroAttr HeroAttr, int32 HeroLevel);
	/** Archetype Armor ceiling. */
	static float GetArchetypeMaxArmorCap(EKWHeroAttr HeroAttr, int32 HeroLevel);
	/** Archetype Magic Resist ceiling (fraction 0..1). */
	static float GetArchetypeMaxMrCap(EKWHeroAttr HeroAttr);
	/** Archetype Tenacity ceiling (fraction 0..1). */
	static float GetArchetypeMaxTenacityCap(EKWHeroAttr HeroAttr);
	/** Archetype Crit Chance ceiling (fraction 0..1). */
	static float GetArchetypeMaxCritCap(EKWHeroAttr HeroAttr);
	/** Archetype Spell Amplification ceiling (fraction). */
	static float GetArchetypeMaxSpellAmpCap(EKWHeroAttr HeroAttr);
	/** Spell amp from INT and items with diminishing returns: grows toward the archetype cap but never reaches it. */
	static float GetEffectiveSpellAmp(EKWHeroAttr HeroAttr, float IntValue, float ItemAmp);
	/** Archetype Cooldown Reduction ceiling (fraction 0..1). */
	static float GetArchetypeMaxCdrCap(EKWHeroAttr HeroAttr);
	/** Archetype Attack Speed bonus ceiling (fraction). */
	static float GetArchetypeMaxAsBonusCap(EKWHeroAttr HeroAttr);
	/** Player-facing tooltip warning when hovering an off-spec item (empty if on-spec or universal). */
	static FString GetOffSpecWarningText(const FKWItemDef& Item, EKWHeroAttr HeroAttr, int32 HeroLevel);
	/** Compact role-cap summary for hero tooltips. */
	static FString GetArchetypeRuleSummary(EKWHeroAttr HeroAttr, int32 HeroLevel);

	/** Bot build order for a class role (spec §4 "auto-shop from class recommended build", T1 -> T6). */
	static const TArray<FName>& GetBotBuild(FName ClassId);

	/** Curated multi-stage Recommended PC Build guide tailored to each hero class (T1 -> T6 progression). */
	static const TArray<FKWBuildGuideStage>& GetRecommendedBuildStages(FName ClassId);

	static constexpr float SellRefund = 0.70f;
};
