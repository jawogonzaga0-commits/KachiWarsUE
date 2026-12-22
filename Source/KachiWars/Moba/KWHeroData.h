// Kachi Wars — static game data mirroring the spec numbers (spec §3, §8, §9).
// The skill/class rows are FTableRowBase structs: a DataTable asset (row struct FKWSkillDef) named by
// [KachiWars.Gameplay] SkillTable=... in DefaultGame.ini overrides the built-in Kachi Blaze kit (see KWHeroData.cpp).
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KWTypes.h"
#include "KWHeroData.generated.h"

UCLASS()
class KACHIWARS_API UKWHeroData : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** All class forms in roster order: the first 12 (kachi, ryuji, aegis, seraphina, vex, nova, kage, freya, ignis, volt, titan, brutus), then the 15 of KWNewHeroes.cpp. */
	static const TArray<FKWHeroClassDef>& GetClasses();
	UFUNCTION(BlueprintCallable, Category = "KW|Data") static FKWHeroClassDef GetClassDef(FName ClassId);

	/** Kachi Blaze active loadout Q W E D R F (spec §3). Optional DataTable override: [KachiWars.Gameplay] SkillTable in DefaultGame.ini. */
	static const TArray<FKWSkillDef>& GetKachiBlazeSkills();
	UFUNCTION(BlueprintCallable, Category = "KW|Data") static FKWSkillDef GetKachiSkill(EKWSkillSlot Slot);
	/** Active loadout Q W E D R F of any class form (spec §3 tables; kachi = GetKachiBlazeSkills). */
	static const TArray<FKWSkillDef>& GetClassSkills(FName ClassId);
	UFUNCTION(BlueprintCallable, Category = "KW|Data") static FKWSkillDef GetClassSkill(FName ClassId, EKWSkillSlot Slot);
	/** Ranged class (attack range >= 6 m) — fires bolts, kites. */
	UFUNCTION(BlueprintPure, Category = "KW|Data") static bool IsRangedClass(FName ClassId);
	/** Support / healer class forms (heal allies with self-centred heal skills). */
	UFUNCTION(BlueprintPure, Category = "KW|Data") static bool IsSupportClass(FName ClassId);
	/** Short-range AGI and INT heroes (Blaze, Kurogane, Viper, Nightshade, Tigra, Raven): deal MeleeCarryDamageMult times the
	 *  damage, attacks and skills alike. They have to walk into the fight that ranged heroes of the same attribute start from afar. */
	static bool IsMeleeCarryClass(FName ClassId);
	static constexpr float MeleeCarryDamageMult = 1.25f;
	/** Attack damage gained per point of the primary attribute. Supports gain far less, so INT items buy healing, not burst. */
	static constexpr float PrimaryAttackPerPoint = 1.0f;
	static constexpr float SupportAttackPerPoint = 0.6f;
	/** Share of the attack damage added to a physical skill hit. Magical and pure skills use spell amp only (Dota 2). */
	static constexpr float SkillAttackShare = 0.35f;
	/** Armor per point of agility (Dota 2: one per 6). */
	static constexpr float ArmorPerAgility = 1.f / 6.f;
	/** Per-hero damage tuning (table in KWHeroData.cpp): multiplies the skill table entry / the attack damage. */
	static float SkillDamageTuning(FName ClassId, EKWSkillSlot Slot);
	static float AttackTuning(FName ClassId);
	/** One hit of a hero never takes more than this share of another hero's full health, so nobody dies from full health in one hit. */
	static float MaxHeroHitPct(EKWSkillSlot Slot);
	/** Hero classification helpers (STR / AGI / INT). */
	UFUNCTION(BlueprintPure, Category = "KW|Data") static EKWHeroAttr AttrFromName(FName AttrName);
	UFUNCTION(BlueprintPure, Category = "KW|Data") static FString GetAttrShort(EKWHeroAttr Attr);
	UFUNCTION(BlueprintPure, Category = "KW|Data") static FString GetAttrFullName(EKWHeroAttr Attr);
	UFUNCTION(BlueprintPure, Category = "KW|Data") static FLinearColor GetAttrColor(EKWHeroAttr Attr);
	UFUNCTION(BlueprintPure, Category = "KW|Data") static FString GetAttrBonusSummary(EKWHeroAttr Attr);
	/** Same text for one class form (supports gain less attack from their primary attribute). */
	static FString GetClassAttrBonusSummary(const FKWHeroClassDef& Def);

	/** XP needed to go from level L to L+1: 200 + 110 L + 18 L^2 (spec §3). */
	UFUNCTION(BlueprintPure, Category = "KW|Data") static int32 XpToNextLevel(int32 Level);
	/** Respawn seconds = min(38, 5 + 1.25 * level). */
	UFUNCTION(BlueprintPure, Category = "KW|Data") static float RespawnTime(int32 Level);
	/** Streak bonus gold when reaching a streak tier (3..12+), 0 below 3. */
	UFUNCTION(BlueprintPure, Category = "KW|Data") static int32 StreakBonusGold(int32 Streak);
	/** Original streak tier names (Contracts §4b — no franchise announcer phrases). */
	UFUNCTION(BlueprintPure, Category = "KW|Data") static FText StreakName(int32 Streak);
	UFUNCTION(BlueprintPure, Category = "KW|Data") static FText MultiKillName(int32 Count);

	static constexpr int32 MaxLevel = 30;
};
