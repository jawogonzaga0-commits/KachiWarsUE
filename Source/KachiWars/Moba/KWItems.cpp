#include "KWItems.h"
#include "KWTypes.h"
#include "KWHeroData.h"

void FKWItemStats::Accumulate(const FKWItemStats& O)
{
	Atk += O.Atk;
	AttackSpeed += O.AttackSpeed;
	Armor += O.Armor;
	MoveSpeed += O.MoveSpeed;
	Crit += O.Crit;
	CritMult = FMath::Max(CritMult, O.CritMult);
	Cdr = 1.f - (1.f - Cdr) * (1.f - FMath::Clamp(O.Cdr, 0.f, 1.f));
	SpellAmp += O.SpellAmp;
	Hp += O.Hp;
	HpRegen += O.HpRegen;
	Mp += O.Mp;
	MpRegen += O.MpRegen;
	MagicResist = 1.f - (1.f - MagicResist) * (1.f - FMath::Clamp(O.MagicResist, 0.f, 1.f));
	Str += O.Str;
	Agi += O.Agi;
	Int += O.Int;
	HealPower += O.HealPower;
	Tenacity += O.Tenacity;
	DamageReflect = FMath::Min(0.50f, DamageReflect + O.DamageReflect);
	AllyAuraArmor = FMath::Max(AllyAuraArmor, O.AllyAuraArmor);
	Lifesteal += O.Lifesteal;
	SpellLifesteal += O.SpellLifesteal;
	MagicShield += O.MagicShield;
	PhysicalReduction = FMath::Min(0.35f, PhysicalReduction + O.PhysicalReduction);
	ArmorShred = FMath::Max(ArmorShred, O.ArmorShred);
	ThrottleOnPhysical = FMath::Max(ThrottleOnPhysical, O.ThrottleOnPhysical);
	ThrottleOnMagic = FMath::Max(ThrottleOnMagic, O.ThrottleOnMagic);
	OverheatPctMaxHp = FMath::Max(OverheatPctMaxHp, O.OverheatPctMaxHp);
	AuraAttackSlow = FMath::Max(AuraAttackSlow, O.AuraAttackSlow);
	AuraThrottle = FMath::Max(AuraThrottle, O.AuraThrottle);
	ArmorPen = FMath::Max(ArmorPen, O.ArmorPen);
	MagicPen = FMath::Max(MagicPen, O.MagicPen);
	MagicStackReduction = FMath::Max(MagicStackReduction, O.MagicStackReduction);
	LowHpShield = FMath::Max(LowHpShield, O.LowHpShield);
	ChargedHitDamage = FMath::Max(ChargedHitDamage, O.ChargedHitDamage);
	ExecuteHpPct = FMath::Max(ExecuteHpPct, O.ExecuteHpPct);
	AllyRescueShield = FMath::Max(AllyRescueShield, O.AllyRescueShield);
	TakedownUltCut = FMath::Max(TakedownUltCut, O.TakedownUltCut);
	AttackerSlow = FMath::Max(AttackerSlow, O.AttackerSlow);
}

FKWItemStats FKWItemDef::GetStatsAtLevel(int32 Level) const
{
	if (!bIsCoreUpgradeable || MaxUpgradeLevel <= 1)
	{
		return Stats;
	}
	const int32 Steps = FMath::Clamp(Level - 1, 0, FMath::Max(0, MaxUpgradeLevel - 1));
	if (Steps <= 0)
	{
		return Stats;
	}
	const float Mult = 1.0f + 0.35f * (float)Steps;
	FKWItemStats Out = Stats;
	Out.Atk *= Mult;
	Out.AttackSpeed *= Mult;
	Out.Armor *= Mult;
	Out.MoveSpeed *= Mult;
	Out.Crit = FMath::Min(0.85f, Out.Crit * Mult);
	if (Out.CritMult > 0.f)
	{
		// Scale bonus multiplier above 1.0x gently so crit damage stays balanced.
		Out.CritMult = 1.0f + (Out.CritMult - 1.0f) * (1.0f + 0.12f * (float)Steps);
	}
	Out.Cdr = FMath::Min(0.45f, Out.Cdr * Mult);
	Out.SpellAmp *= Mult;
	Out.Hp *= Mult;
	Out.HpRegen *= Mult;
	Out.Mp *= Mult;
	Out.MpRegen *= Mult;
	Out.MagicResist = FMath::Min(0.65f, Out.MagicResist * Mult);
	Out.Str *= Mult;
	Out.Agi *= Mult;
	Out.Int *= Mult;
	Out.HealPower = FMath::Min(0.90f, Out.HealPower * Mult);
	Out.Tenacity = FMath::Min(0.35f, Out.Tenacity * Mult);
	Out.DamageReflect = FMath::Min(0.45f, Out.DamageReflect * Mult);
	Out.AllyAuraArmor *= Mult;
	Out.Lifesteal *= Mult;
	Out.SpellLifesteal *= Mult;
	Out.MagicShield *= Mult;
	Out.PhysicalReduction *= Mult;
	Out.ArmorShred = FMath::RoundToFloat(Out.ArmorShred * Mult);
	Out.ThrottleOnPhysical = FMath::Min(0.60f, Out.ThrottleOnPhysical * Mult);
	Out.ThrottleOnMagic = FMath::Min(0.60f, Out.ThrottleOnMagic * Mult);
	Out.OverheatPctMaxHp *= Mult;
	Out.AuraAttackSlow = FMath::Min(0.30f, Out.AuraAttackSlow * Mult);
	Out.AuraThrottle = FMath::Min(0.40f, Out.AuraThrottle * Mult);
	Out.ArmorPen = FMath::Min(0.35f, Out.ArmorPen * Mult);
	Out.MagicPen = FMath::Min(0.25f, Out.MagicPen * Mult);
	Out.MagicStackReduction = FMath::Min(0.08f, Out.MagicStackReduction * Mult);
	Out.LowHpShield *= Mult;
	Out.ChargedHitDamage *= Mult;
	Out.ExecuteHpPct = FMath::Min(0.08f, Out.ExecuteHpPct * Mult);
	Out.AllyRescueShield *= Mult;
	Out.TakedownUltCut = FMath::Min(0.35f, Out.TakedownUltCut * Mult);
	return Out;
}

int32 FKWItemDef::GetUpgradeCostFromLevel(int32 CurrentLevel) const
{
	if (!bIsCoreUpgradeable || MaxUpgradeLevel <= 1 || CurrentLevel < 1 || CurrentLevel >= MaxUpgradeLevel)
	{
		return 0;
	}
	return FMath::RoundToInt((float)Cost * (0.55f + 0.25f * (float)(CurrentLevel - 1)));
}

int32 FKWItemDef::GetTotalInvestedCostAtLevel(int32 Level) const
{
	int32 Total = Cost;
	if (bIsCoreUpgradeable && MaxUpgradeLevel > 1)
	{
		const int32 ClampedLevel = FMath::Clamp(Level, 1, MaxUpgradeLevel);
		for (int32 L = 1; L < ClampedLevel; ++L)
		{
			Total += GetUpgradeCostFromLevel(L);
		}
	}
	return Total;
}

float FKWItemDef::GetScoreSpeedBonusAtLevel(int32 Level) const
{
	if (ScoreSpeedBonus <= 0.f)
	{
		return 0.f;
	}
	if (!bIsCoreUpgradeable || MaxUpgradeLevel <= 1)
	{
		return ScoreSpeedBonus;
	}
	const int32 Steps = FMath::Clamp(Level - 1, 0, FMath::Max(0, MaxUpgradeLevel - 1));
	return ScoreSpeedBonus * (1.0f + 0.35f * (float)Steps);
}

float FKWItemDef::GetActiveCooldownAtLevel(int32 Level) const
{
	if (ActiveCooldown <= 0.f || !bIsCoreUpgradeable || MaxUpgradeLevel <= 1)
	{
		return ActiveCooldown;
	}
	const int32 Steps = FMath::Clamp(Level - 1, 0, FMath::Max(0, MaxUpgradeLevel - 1));
	if (Id == TEXT("blink_charm") || ActiveId == TEXT("blink"))
	{
		return FMath::Max(4.f, ActiveCooldown - 1.5f * (float)Steps);
	}
	if (ActiveId == TEXT("sleep_mode"))
	{
		return FMath::Max(70.f, ActiveCooldown - 5.0f * (float)Steps);
	}
	if (ActiveId == TEXT("team_barrier") || ActiveId == TEXT("fortress_stance") || ActiveId == TEXT("cleanse_haste"))
	{
		return FMath::Max(16.f, ActiveCooldown - 2.0f * (float)Steps);
	}
	return ActiveCooldown;
}

namespace
{
	FKWItemDef MakeItem(const TCHAR* Id, const TCHAR* Name, const TCHAR* Symbol, const TCHAR* Shop, int32 Tier, int32 Cost, const TCHAR* ColorHex, const TCHAR* Desc, EKWHeroAttr AttrFocus = EKWHeroAttr::None)
	{
		FKWItemDef D;
		D.Id = Id;
		D.DisplayName = FText::FromString(Name);
		D.Symbol = Symbol;
		D.Shop = Shop;
		D.AttrFocus = AttrFocus;
		D.Tier = Tier;
		D.Cost = Cost;
		D.Color = KWColors::Hex(ColorHex);
		D.Description = FText::FromString(Desc);
		return D;
	}
}

const TArray<FKWItemDef>& UKWItemData::GetItems()
{
	static TArray<FKWItemDef> Items;
	if (Items.Num() > 0)
	{
		return Items;
	}
	// =========================================================================
	// STRENGTH (STR) PC PARTS & TANK BUILDS — Chassis, Cooling, Mainframes (+1 ATK/STR on STR heroes)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("champion_belt"), TEXT("Tower Frame Chassis"), TEXT("TWR"), TEXT("basic"), 1, 4000, TEXT("FF5A36"), TEXT("Reinforced steel full-tower case. +40 STR (+880 HP, +7.2 HP/s, +4.8% Tenacity)."), EKWHeroAttr::Strength);
		D.Stats.Str = 40.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("titan_gauntlet"), TEXT("360mm Liquid Cooler"), TEXT("AIO"), TEXT("basic"), 1, 4800, TEXT("F97316"), TEXT("Triple-radiator AIO water loop. +32 STR, +450 Max HP, +12 HP/s Regen."), EKWHeroAttr::Strength);
		D.Stats.Str = 32.f; D.Stats.Hp = 450.f; D.Stats.HpRegen = 12.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("colossus_heart"), TEXT("Titan Mainframe Build"), TEXT("MNF"), TEXT("tier2"), 2, 12200, TEXT("EF4444"), TEXT("Tower Frame Chassis + 360mm Liquid Cooler + 3,400 g. Flagship tank server rig: +88 STR, +1,200 HP, +32 HP/s, +16 Armor."), EKWHeroAttr::Strength);
		D.Components = { TEXT("champion_belt"), TEXT("titan_gauntlet") };
		D.RecipeFee = 3400;
		D.Stats.Str = 88.f; D.Stats.Hp = 1200.f; D.Stats.HpRegen = 32.f; D.Stats.Armor = 16.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("imperial_sword"), TEXT("Overclocked Battle Rig"), TEXT("BRG"), TEXT("tier2"), 2, 12500, TEXT("FFC83D"), TEXT("RTX Flagship GPU + M.2 Armor Heatsink + 2,500 g. Armored bruiser PC build: +35 STR, +145 ATK, +40 Armor, +550 HP, +25% AS."), EKWHeroAttr::Strength);
		D.Components = { TEXT("warriors_axe"), TEXT("mithril_shield") };
		D.RecipeFee = 2500;
		D.Stats.Str = 35.f; D.Stats.Atk = 145.f; D.Stats.Armor = 40.f; D.Stats.Hp = 550.f; D.Stats.AttackSpeed = 0.25f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_juggernaut_rig"), TEXT("PC Worth Juggernaut Server"), TEXT("JUG"), TEXT("tier3"), 3, 19500, TEXT("FF5A36"), TEXT("Upgraded Flagship STR Build: Titan Mainframe Build + 1000W Gold PSU + 4,100 g. Unstoppable tank server: +135 STR, +2,800 HP, +58 HP/s, +30 Armor, +18% MR."), EKWHeroAttr::Strength);
		D.Components = { TEXT("colossus_heart"), TEXT("stone_of_health") };
		D.RecipeFee = 4100;
		D.Stats.Str = 135.f; D.Stats.Hp = 2800.f; D.Stats.HpRegen = 58.f; D.Stats.Armor = 30.f; D.Stats.MagicResist = 0.18f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_warlord_rig"), TEXT("RTX Titan Warlord Rig"), TEXT("WLR"), TEXT("tier3"), 3, 20200, TEXT("F59E0B"), TEXT("Upgraded Flagship STR Build: Overclocked Battle Rig + 360mm Liquid Cooler + 2,900 g. Dual-GPU bruiser powerhouse: +85 STR, +210 ATK, +56 Armor, +1,400 HP, +22 HP/s, +40% AS."), EKWHeroAttr::Strength);
		D.Components = { TEXT("imperial_sword"), TEXT("titan_gauntlet") };
		D.RecipeFee = 2900;
		D.Stats.Str = 85.f; D.Stats.Atk = 210.f; D.Stats.Armor = 56.f; D.Stats.Hp = 1400.f; D.Stats.HpRegen = 22.f; D.Stats.AttackSpeed = 0.40f;
		Items.Add(D);
	}
	// STR Tier 4..6 High-Tier PC Worth Builds (T3 -> T4 -> T5 -> T6)
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_behemoth_rack"), TEXT("PC Worth Behemoth Rack"), TEXT("BHM"), TEXT("tier4"), 4, 29000, TEXT("FF4D2E"), TEXT("Tier-4 Exascale STR Build: PC Worth Juggernaut Server + Tower Frame Chassis + 5,500 g. +215 STR, +4,200 HP, +85 HP/s, +44 Armor, +24% MR."), EKWHeroAttr::Strength);
		D.Components = { TEXT("pcworth_juggernaut_rig"), TEXT("champion_belt") };
		D.RecipeFee = 5500;
		D.Stats.Str = 215.f; D.Stats.Hp = 4200.f; D.Stats.HpRegen = 85.f; D.Stats.Armor = 44.f; D.Stats.MagicResist = 0.24f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_liquid_titan"), TEXT("Liquid-Cooled Titan Rig"), TEXT("LQT"), TEXT("tier4"), 4, 29800, TEXT("F59E0B"), TEXT("Tier-4 Exascale STR Build: RTX Titan Warlord Rig + M.2 Armor Heatsink + 5,100 g. +128 STR, +295 ATK, +92 Armor, +2,400 HP, +36 HP/s, +55% AS."), EKWHeroAttr::Strength);
		D.Components = { TEXT("pcworth_warlord_rig"), TEXT("mithril_shield") };
		D.RecipeFee = 5100;
		D.Stats.Str = 128.f; D.Stats.Atk = 295.f; D.Stats.Armor = 92.f; D.Stats.Hp = 2400.f; D.Stats.HpRegen = 36.f; D.Stats.AttackSpeed = 0.55f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_aegis_fortress"), TEXT("Aegis Exascale Fortress"), TEXT("AFX"), TEXT("tier5"), 5, 40000, TEXT("FF3B30"), TEXT("Tier-5 Omega STR Build: PC Worth Behemoth Rack + 1000W Gold PSU + 7,800 g. +295 STR, +6,600 HP, +128 HP/s, +64 Armor, +32% MR."), EKWHeroAttr::Strength);
		D.Components = { TEXT("pcworth_t4_behemoth_rack"), TEXT("stone_of_health") };
		D.RecipeFee = 7800;
		D.Stats.Str = 295.f; D.Stats.Hp = 6600.f; D.Stats.HpRegen = 128.f; D.Stats.Armor = 64.f; D.Stats.MagicResist = 0.32f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_omega_warframe"), TEXT("Omega RTX Warframe"), TEXT("OMW"), TEXT("tier5"), 5, 41800, TEXT("FB923C"), TEXT("Tier-5 Omega STR Build: Liquid-Cooled Titan Rig + RTX Flagship GPU + 6,500 g. +180 STR, +445 ATK, +122 Armor, +3,600 HP, +54 HP/s, +85% AS."), EKWHeroAttr::Strength);
		D.Components = { TEXT("pcworth_t4_liquid_titan"), TEXT("warriors_axe") };
		D.RecipeFee = 6500;
		D.Stats.Str = 180.f; D.Stats.Atk = 445.f; D.Stats.Armor = 122.f; D.Stats.Hp = 3600.f; D.Stats.HpRegen = 54.f; D.Stats.AttackSpeed = 0.85f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_singularity_monolith"), TEXT("Singularity Monolith"), TEXT("SGM"), TEXT("tier6"), 6, 55000, TEXT("FF2D55"), TEXT("Tier-6 Singularity STR Flagship: Aegis Exascale Fortress + 360mm Liquid Cooler + 10,200 g. +410 STR, +9,800 HP, +195 HP/s, +92 Armor, +42% MR."), EKWHeroAttr::Strength);
		D.Components = { TEXT("pcworth_t5_aegis_fortress"), TEXT("titan_gauntlet") };
		D.RecipeFee = 10200;
		D.Stats.Str = 410.f; D.Stats.Hp = 9800.f; D.Stats.HpRegen = 195.f; D.Stats.Armor = 92.f; D.Stats.MagicResist = 0.42f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_sovereign_colossus"), TEXT("Sovereign Colossus Rig"), TEXT("SVC"), TEXT("tier6"), 6, 57000, TEXT("FFD60A"), TEXT("Tier-6 Singularity STR Flagship: Omega RTX Warframe + Tower Frame Chassis + 11,200 g. +275 STR, +620 ATK, +165 Armor, +5,400 HP, +84 HP/s, +115% AS."), EKWHeroAttr::Strength);
		D.Components = { TEXT("pcworth_t5_omega_warframe"), TEXT("champion_belt") };
		D.RecipeFee = 11200;
		D.Stats.Str = 275.f; D.Stats.Atk = 620.f; D.Stats.Armor = 165.f; D.Stats.Hp = 5400.f; D.Stats.HpRegen = 84.f; D.Stats.AttackSpeed = 1.15f;
		Items.Add(D);
	}

	// =========================================================================
	// AGILITY (AGI) PC PARTS & ESPORTS BUILDS — Peripherals, Fans, Pro Rigs (+1 ATK/AGI on AGI heroes)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("blade_of_alacrity"), TEXT("Speed Switch Keyboard"), TEXT("SWK"), TEXT("basic"), 1, 4000, TEXT("22C55E"), TEXT("Rapid-trigger optical mechanical keyboard. +40 AGI (+48% AS, +7 Armor, +3.2% Crit)."), EKWHeroAttr::Agility);
		D.Stats.Agi = 40.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("gloves_of_haste"), TEXT("High-RPM Case Fans"), TEXT("FAN"), TEXT("basic"), 1, 4500, TEXT("FACC15"), TEXT("High-airflow RGB PWM cooling fans. +24 AGI, +45% Attack Speed."), EKWHeroAttr::Agility);
		D.Stats.Agi = 24.f; D.Stats.AttackSpeed = 0.45f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("crimson_claws"), TEXT("Pro Esports Mouse"), TEXT("MSE"), TEXT("basic"), 1, 5000, TEXT("CF151A"), TEXT("8000 Hz ultralight wireless gaming mouse. +18 AGI, +55 ATK, +20% Crit (1.80x)."), EKWHeroAttr::Agility);
		D.Stats.Agi = 18.f; D.Stats.Atk = 55.f; D.Stats.Crit = 0.20f; D.Stats.CritMult = 1.85f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("phantom_demon_edge"), TEXT("Kachi Battlestation"), TEXT("BTS"), TEXT("tier2"), 2, 12500, TEXT("E879F9"), TEXT("Pro Esports Mouse + High-RPM Case Fans + 3,000 g. Tournament esports PC rig: +46 AGI, +115 ATK, +60% AS, +30% Crit (1.98x)."), EKWHeroAttr::Agility);
		D.Components = { TEXT("crimson_claws"), TEXT("gloves_of_haste") };
		D.RecipeFee = 3000;
		D.Stats.Agi = 46.f; D.Stats.Atk = 115.f; D.Stats.AttackSpeed = 0.60f; D.Stats.Crit = 0.30f; D.Stats.CritMult = 2.25f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("zephyr_butterfly"), TEXT("Ray-Traced Pro Rig"), TEXT("RTR"), TEXT("tier2"), 2, 12200, TEXT("10B981"), TEXT("Speed Switch Keyboard + RTX Flagship GPU + 2,700 g. Zero-bottleneck flagship build: +75 AGI, +95 ATK, +50% AS, +60 Move Speed."), EKWHeroAttr::Agility);
		D.Components = { TEXT("blade_of_alacrity"), TEXT("warriors_axe") };
		D.RecipeFee = 2700;
		D.Stats.Agi = 75.f; D.Stats.Atk = 95.f; D.Stats.AttackSpeed = 0.50f; D.Stats.MoveSpeed = 60.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_esports_apex"), TEXT("PC Worth 540Hz Esports Apex"), TEXT("APX"), TEXT("tier3"), 3, 19800, TEXT("22C55E"), TEXT("Upgraded Flagship AGI Build: Kachi Battlestation + Speed Switch Keyboard + 3,300 g. World-class esports build: +105 AGI, +175 ATK, +95% AS, +42% Crit (2.10x), +45 MS."), EKWHeroAttr::Agility);
		D.Components = { TEXT("phantom_demon_edge"), TEXT("blade_of_alacrity") };
		D.RecipeFee = 3300;
		D.Stats.Agi = 105.f; D.Stats.Atk = 175.f; D.Stats.AttackSpeed = 0.95f; D.Stats.Crit = 0.42f; D.Stats.CritMult = 2.50f; D.Stats.MoveSpeed = 45.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_overdrive_rig"), TEXT("Gen5 Overdrive Super-Rig"), TEXT("OVR"), TEXT("tier3"), 3, 19200, TEXT("06D6A0"), TEXT("Upgraded Flagship AGI Build: Ray-Traced Pro Rig + Gen5 NVMe SSD + 3,800 g. Hyper-velocity carry rig: +118 AGI, +160 ATK, +78% AS, +165 Move Speed, +22% Crit."), EKWHeroAttr::Agility);
		D.Components = { TEXT("zephyr_butterfly"), TEXT("boots_of_speed") };
		D.RecipeFee = 3800;
		D.Stats.Agi = 118.f; D.Stats.Atk = 160.f; D.Stats.AttackSpeed = 0.78f; D.Stats.MoveSpeed = 165.f; D.Stats.Crit = 0.22f;
		Items.Add(D);
	}
	// AGI Tier 4..6 High-Tier PC Worth Builds (T3 -> T4 -> T5 -> T6)
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_hyperion_720hz"), TEXT("Hyperion 720Hz Apex"), TEXT("HYP"), TEXT("tier4"), 4, 29800, TEXT("22C55E"), TEXT("Tier-4 Exascale AGI Build: PC Worth 540Hz Esports Apex + Pro Esports Mouse + 5,000 g. +152 AGI, +270 ATK, +125% AS, +54% Crit (2.22x), +65 MS."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_esports_apex"), TEXT("crimson_claws") };
		D.RecipeFee = 5000;
		D.Stats.Agi = 152.f; D.Stats.Atk = 270.f; D.Stats.AttackSpeed = 1.25f; D.Stats.Crit = 0.54f; D.Stats.CritMult = 2.75f; D.Stats.MoveSpeed = 65.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_nvme_phantom"), TEXT("NVMe Gen6 Phantom Rig"), TEXT("PHM"), TEXT("tier4"), 4, 28800, TEXT("10B981"), TEXT("Tier-4 Exascale AGI Build: Gen5 Overdrive Super-Rig + High-RPM Case Fans + 5,100 g. +175 AGI, +235 ATK, +135% AS, +205 Move Speed, +32% Crit (1.91x)."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_overdrive_rig"), TEXT("gloves_of_haste") };
		D.RecipeFee = 5100;
		D.Stats.Agi = 175.f; D.Stats.Atk = 235.f; D.Stats.AttackSpeed = 1.35f; D.Stats.MoveSpeed = 205.f; D.Stats.Crit = 0.32f; D.Stats.CritMult = 2.10f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_lightspeed_apex"), TEXT("Lightspeed 1000Hz Apex"), TEXT("LSP"), TEXT("tier5"), 5, 42000, TEXT("4ADE80"), TEXT("Tier-5 Omega AGI Build: Hyperion 720Hz Apex + RTX Flagship GPU + 6,700 g. +210 AGI, +430 ATK, +165% AS, +65% Crit (2.34x), +85 MS."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t4_hyperion_720hz"), TEXT("warriors_axe") };
		D.RecipeFee = 6700;
		D.Stats.Agi = 210.f; D.Stats.Atk = 430.f; D.Stats.AttackSpeed = 1.65f; D.Stats.Crit = 0.65f; D.Stats.CritMult = 3.00f; D.Stats.MoveSpeed = 85.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_chronos_overdrive"), TEXT("Chronos Overdrive Array"), TEXT("CHR"), TEXT("tier5"), 5, 40200, TEXT("2DD4BF"), TEXT("Tier-5 Omega AGI Build: NVMe Gen6 Phantom Rig + Speed Switch Keyboard + 7,400 g. +255 AGI, +335 ATK, +175% AS, +245 Move Speed, +44% Crit (2.08x)."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t4_nvme_phantom"), TEXT("blade_of_alacrity") };
		D.RecipeFee = 7400;
		D.Stats.Agi = 255.f; D.Stats.Atk = 335.f; D.Stats.AttackSpeed = 1.75f; D.Stats.MoveSpeed = 245.f; D.Stats.Crit = 0.44f; D.Stats.CritMult = 2.45f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_infinity_esports"), TEXT("Infinity Frame Esports"), TEXT("INF"), TEXT("tier6"), 6, 57800, TEXT("00FF88"), TEXT("Tier-6 Singularity AGI Flagship: Lightspeed 1000Hz Apex + Pro Esports Mouse + 10,800 g. +295 AGI, +610 ATK, +220% AS, +78% Crit (2.50x), +115 MS."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t5_lightspeed_apex"), TEXT("crimson_claws") };
		D.RecipeFee = 10800;
		D.Stats.Agi = 295.f; D.Stats.Atk = 610.f; D.Stats.AttackSpeed = 2.20f; D.Stats.Crit = 0.78f; D.Stats.CritMult = 3.35f; D.Stats.MoveSpeed = 115.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_tachyon_striker"), TEXT("Tachyon Zero-Latency"), TEXT("TCH"), TEXT("tier6"), 6, 54000, TEXT("00F5D4"), TEXT("Tier-6 Singularity AGI Flagship: Chronos Overdrive Array + Gen5 NVMe SSD + 10,600 g. +350 AGI, +470 ATK, +230% AS, +340 Move Speed, +58% Crit (2.22x)."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t5_chronos_overdrive"), TEXT("boots_of_speed") };
		D.RecipeFee = 10600;
		D.Stats.Agi = 350.f; D.Stats.Atk = 470.f; D.Stats.AttackSpeed = 2.30f; D.Stats.MoveSpeed = 340.f; D.Stats.Crit = 0.58f; D.Stats.CritMult = 2.75f;
		Items.Add(D);
	}

	// =========================================================================
	// INTELLIGENCE (INT) PC PARTS & WORKSTATIONS — CPUs, AI Chips, Supercomputers (+1 ATK/INT on INT heroes)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("staff_of_wizardry"), TEXT("Ryzen Core CPU"), TEXT("CPU"), TEXT("basic"), 1, 4000, TEXT("38BDF8"), TEXT("Multi-core flagship desktop processor. +40 INT (+600 MP, +5.6 MP/s, +8% Spell Amp)."), EKWHeroAttr::Intelligence);
		D.Stats.Int = 40.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("arcane_codex"), TEXT("Neural AI Accelerator"), TEXT("NPU"), TEXT("basic"), 1, 4800, TEXT("6366F1"), TEXT("Dedicated tensor compute PCIe module. +30 INT, +10% CDR, +10% Spell Amp, +12 MP/s Regen."), EKWHeroAttr::Intelligence);
		D.Stats.Int = 30.f; D.Stats.Cdr = 0.10f; D.Stats.SpellAmp = 0.10f; D.Stats.MpRegen = 12.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("chrono_gem"), TEXT("Hyperthread Clock Chip"), TEXT("CLK"), TEXT("basic"), 1, 5000, TEXT("00E5FF"), TEXT("Silicon clock-multiplier chip. +20 INT, +12% CDR, +14% Spell Amplification."), EKWHeroAttr::Intelligence);
		D.Stats.Int = 20.f; D.Stats.Cdr = 0.12f; D.Stats.SpellAmp = 0.14f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("ethereal_scepter"), TEXT("Quantum Workstation"), TEXT("QWS"), TEXT("tier2"), 2, 12200, TEXT("8B5CF6"), TEXT("Ryzen Core CPU + Hyperthread Clock Chip + 3,200 g. Flagship render workstation: +85 INT, +20% CDR, +28% Spell Amp, +500 MP, +18 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("staff_of_wizardry"), TEXT("chrono_gem") };
		D.RecipeFee = 3200;
		D.Stats.Int = 85.f; D.Stats.Cdr = 0.20f; D.Stats.SpellAmp = 0.28f; D.Stats.Mp = 500.f; D.Stats.MpRegen = 18.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("void_aegis_grimoire"), TEXT("Firewall Mainframe"), TEXT("FWL"), TEXT("tier2"), 2, 12200, TEXT("A855F7"), TEXT("Neural AI Accelerator + UPS Surge Protector + 2,900 g. Enterprise security server: +65 INT, +900 HP, +32% MR, +15% CDR, +18% Spell Amp."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("arcane_codex"), TEXT("spellweaver_cloak") };
		D.RecipeFee = 2900;
		D.Stats.Int = 65.f; D.Stats.Hp = 900.f; D.Stats.MagicResist = 0.32f; D.Stats.Cdr = 0.15f; D.Stats.SpellAmp = 0.18f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_quantum_cluster"), TEXT("PC Worth Quantum AI Cluster"), TEXT("QAI"), TEXT("tier3"), 3, 19600, TEXT("38BDF8"), TEXT("Upgraded Flagship INT Build: Quantum Workstation + DDR5 RGB RAM Kit + 4,400 g. Apex AI compute cluster: +142 INT, +30% CDR, +45% Spell Amp, +1,400 MP, +38 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("ethereal_scepter"), TEXT("mana_crystal") };
		D.RecipeFee = 4400;
		D.Stats.Int = 142.f; D.Stats.Cdr = 0.30f; D.Stats.SpellAmp = 0.45f; D.Stats.Mp = 1400.f; D.Stats.MpRegen = 38.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_cyber_datacenter"), TEXT("Neural Datacenter Core"), TEXT("NDC"), TEXT("tier3"), 3, 19800, TEXT("C084FC"), TEXT("Upgraded Flagship INT Build: Firewall Mainframe + Hyperthread Clock Chip + 2,600 g. Fortified neural core: +112 INT, +1,500 HP, +42% MR, +26% CDR, +36% Spell Amp, +22 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("void_aegis_grimoire"), TEXT("chrono_gem") };
		D.RecipeFee = 2600;
		D.Stats.Int = 112.f; D.Stats.Hp = 1500.f; D.Stats.MagicResist = 0.42f; D.Stats.Cdr = 0.26f; D.Stats.SpellAmp = 0.36f; D.Stats.MpRegen = 22.f;
		Items.Add(D);
	}
	// INT Tier 4..6 High-Tier PC Worth Builds (T3 -> T4 -> T5 -> T6)
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_tensor_superpod"), TEXT("Tensor AI Superpod"), TEXT("TNS"), TEXT("tier4"), 4, 29600, TEXT("38BDF8"), TEXT("Tier-4 Exascale INT Build: PC Worth Quantum AI Cluster + Neural AI Accelerator + 5,200 g. +205 INT, +36% CDR, +65% Spell Amp, +2,100 MP, +60 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("pcworth_quantum_cluster"), TEXT("arcane_codex") };
		D.RecipeFee = 5200;
		D.Stats.Int = 205.f; D.Stats.Cdr = 0.36f; D.Stats.SpellAmp = 0.65f; D.Stats.Mp = 2100.f; D.Stats.MpRegen = 60.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_zero_trust_core"), TEXT("Zero-Trust Cyber Core"), TEXT("ZTC"), TEXT("tier4"), 4, 29400, TEXT("A855F7"), TEXT("Tier-4 Exascale INT Build: Neural Datacenter Core + UPS Surge Protector + 5,100 g. +160 INT, +2,650 HP, +52% MR, +32% CDR, +52% Spell Amp, +36 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("pcworth_cyber_datacenter"), TEXT("spellweaver_cloak") };
		D.RecipeFee = 5100;
		D.Stats.Int = 160.f; D.Stats.Hp = 2650.f; D.Stats.MagicResist = 0.52f; D.Stats.Cdr = 0.32f; D.Stats.SpellAmp = 0.52f; D.Stats.MpRegen = 36.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_neural_nexus"), TEXT("Neural Exa-Nexus"), TEXT("NXS"), TEXT("tier5"), 5, 41000, TEXT("0EA5E9"), TEXT("Tier-5 Omega INT Build: Tensor AI Superpod + Ryzen Core CPU + 7,400 g. +295 INT, +40% CDR, +90% Spell Amp, +3,100 MP, +88 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("pcworth_t4_tensor_superpod"), TEXT("staff_of_wizardry") };
		D.RecipeFee = 7400;
		D.Stats.Int = 295.f; D.Stats.Cdr = 0.40f; D.Stats.SpellAmp = 0.90f; D.Stats.Mp = 3100.f; D.Stats.MpRegen = 88.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_quantum_citadel"), TEXT("Quantum Bastion Citadel"), TEXT("QCT"), TEXT("tier5"), 5, 39800, TEXT("C084FC"), TEXT("Tier-5 Omega INT Build: Zero-Trust Cyber Core + DDR5 RGB RAM Kit + 7,400 g. +225 INT, +3,900 HP, +1,600 MP, +60% MR, +38% CDR, +72% Spell Amp, +64 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("pcworth_t4_zero_trust_core"), TEXT("mana_crystal") };
		D.RecipeFee = 7400;
		D.Stats.Int = 225.f; D.Stats.Hp = 3900.f; D.Stats.Mp = 1600.f; D.Stats.MagicResist = 0.60f; D.Stats.Cdr = 0.38f; D.Stats.SpellAmp = 0.72f; D.Stats.MpRegen = 64.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_asi_mainframe"), TEXT("ASI Singularity Mainframe"), TEXT("ASI"), TEXT("tier6"), 6, 57000, TEXT("00E5FF"), TEXT("Tier-6 Singularity INT Flagship: Neural Exa-Nexus + Hyperthread Clock Chip + 11,000 g. +415 INT, +45% CDR, +128% Spell Amp, +4,500 MP, +128 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("pcworth_t5_neural_nexus"), TEXT("chrono_gem") };
		D.RecipeFee = 11000;
		D.Stats.Int = 415.f; D.Stats.Cdr = 0.45f; D.Stats.SpellAmp = 1.28f; D.Stats.Mp = 4500.f; D.Stats.MpRegen = 128.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_eternal_protocol"), TEXT("Eternal Zero-Day Protocol"), TEXT("ETP"), TEXT("tier6"), 6, 55000, TEXT("E879F9"), TEXT("Tier-6 Singularity INT Flagship: Quantum Bastion Citadel + Neural AI Accelerator + 10,400 g. +325 INT, +5,600 HP, +2,400 MP, +68% MR, +44% CDR, +105% Spell Amp, +96 MP/s."), EKWHeroAttr::Intelligence);
		D.Components = { TEXT("pcworth_t5_quantum_citadel"), TEXT("arcane_codex") };
		D.RecipeFee = 10400;
		D.Stats.Int = 325.f; D.Stats.Hp = 5600.f; D.Stats.Mp = 2400.f; D.Stats.MagicResist = 0.68f; D.Stats.Cdr = 0.44f; D.Stats.SpellAmp = 1.05f; D.Stats.MpRegen = 96.f;
		Items.Add(D);
	}

	// =========================================================================
	// CORE PC PARTS & UNITE CORE GEAR (Upgradeable Lv.1 -> Lv.5!)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("boots_of_speed"), TEXT("Gen5 NVMe SSD"), TEXT("SSD"), TEXT("basic"), 1, 3200, TEXT("38BDF8"), TEXT("Blazing PCIe 5.0 solid-state drive. +125 Move Speed."));
		D.Stats.MoveSpeed = 125.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("stone_of_health"), TEXT("1000W Gold PSU"), TEXT("PSU"), TEXT("basic"), 1, 3200, TEXT("22C55E"), TEXT("80+ Gold modular power supply unit. +1,100 Max HP, +18 HP/s Regen."));
		D.Stats.Hp = 1100.f; D.Stats.HpRegen = 18.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("mana_crystal"), TEXT("DDR5 RGB RAM Kit"), TEXT("RAM"), TEXT("basic"), 1, 3000, TEXT("3B82F6"), TEXT("Dual-channel 64GB high-frequency memory. +750 Max MP, +16 MP/s Regen."));
		D.Stats.Mp = 750.f; D.Stats.MpRegen = 16.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("warriors_axe"), TEXT("RTX Flagship GPU"), TEXT("GPU"), TEXT("basic"), 1, 5500, TEXT("EF4444"), TEXT("Triple-fan discrete flagship graphics card. +110 Attack Damage, +20% Attack Speed."));
		D.Stats.Atk = 110.f; D.Stats.AttackSpeed = 0.20f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("mithril_shield"), TEXT("M.2 Armor Heatsink"), TEXT("HSK"), TEXT("basic"), 1, 4500, TEXT("94A3B8"), TEXT("CNC-milled aluminum thermal armor plating. +26 Armor, +400 Max HP."));
		D.Stats.Armor = 26.f; D.Stats.Hp = 400.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("spellweaver_cloak"), TEXT("UPS Surge Protector"), TEXT("UPS"), TEXT("basic"), 1, 4500, TEXT("A855F7"), TEXT("Uninterruptible power & voltage regulator. +25% Magic Resistance, +650 Max HP."));
		D.Stats.MagicResist = 0.25f; D.Stats.Hp = 650.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("blink_charm"), TEXT("RAID Turbo Blink Drive"), TEXT("RTD"), TEXT("basic"), 1, 5500, TEXT("7EF4FF"), TEXT("Active (SSD Blink): instant teleport up to 14 m toward cursor (14s CD; disabled 3s after hero damage)."));
		D.ActiveId = TEXT("blink"); D.ActiveCooldown = 14.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	// 3 NEW Unite-ready Core Items (Upgradeable Lv.1 -> Lv.5)
	{
		FKWItemDef D = MakeItem(TEXT("core_score_shield"), TEXT("Aeos Score Shield"), TEXT("SHD"), TEXT("core"), 1, 3800, TEXT("FBBF24"), TEXT("Unite Core Gear (Upgradeable Lv.1-5). +900 HP, +18 Armor, +20% Scoring Speed (scales up to Lv.5!)."));
		D.Stats.Hp = 900.f; D.Stats.Armor = 18.f;
		D.ScoreSpeedBonus = 0.20f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_energy_amp"), TEXT("Energy Amplifier Core"), TEXT("AMP"), TEXT("core"), 1, 4000, TEXT("C084FC"), TEXT("Unite Core Gear (Upgradeable Lv.1-5). +28 INT, +12% CDR, +14% Spell Amp (scales up to Lv.5!)."));
		D.Stats.Int = 28.f; D.Stats.Cdr = 0.12f; D.Stats.SpellAmp = 0.14f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_focus_band"), TEXT("Hyper Focus Band"), TEXT("BND"), TEXT("core"), 1, 3800, TEXT("FB7185"), TEXT("Unite Core Gear (Upgradeable Lv.1-5). +45 ATK, +25% AS, +16 Armor, +18 HP/s (scales up to Lv.5!)."));
		D.Stats.Atk = 45.f; D.Stats.AttackSpeed = 0.25f; D.Stats.Armor = 16.f; D.Stats.HpRegen = 18.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}

	// =========================================================================
	// PC WORTH STORE SUPPLIES (Snack Bar & Express Service Counter)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("greater_healing_potion"), TEXT("Thermal Paste Tube"), TEXT("PST"), TEXT("consumables"), 0, 500, TEXT("34D399"), TEXT("2 charges. Apply Paste: restores 300 HP instantly + 450 HP over 9s (50 HP/s, 25s CD)."));
		D.Charges = 2; D.ActiveId = TEXT("heal_potion"); D.ActiveCooldown = 25.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("energy_drink"), TEXT("PC Worth Energy Drink"), TEXT("NRG"), TEXT("consumables"), 0, 400, TEXT("38BDF8"), TEXT("2 charges. Chug: restores 600 MP instantly to keep casting skills."));
		D.Charges = 2; D.ActiveId = TEXT("mana_drink"); D.ActiveCooldown = 3.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("overclock_chip"), TEXT("Overclock Boost Chip"), TEXT("OCC"), TEXT("consumables"), 0, 750, TEXT("FF5A36"), TEXT("1 charge. Overclock: grants 6.5s Overdrive (+35% Attack Speed & +1.2 m/s Move Speed)."));
		D.Charges = 1; D.ActiveId = TEXT("overclock"); D.ActiveCooldown = 15.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("town_portal_scroll"), TEXT("Recall Service Ticket"), TEXT("RCL"), TEXT("consumables"), 0, 400, TEXT("60A5FA"), TEXT("1 charge. Express RMA Recall: channel 2.5s to warp back to base PC Worth counter. Kept if the recall is interrupted."));
		D.Charges = 1; D.ActiveId = TEXT("town_portal"); D.ActiveCooldown = 30.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("ward_cam"), TEXT("Observer Ward Cam"), TEXT("WRD"), TEXT("consumables"), 0, 300, TEXT("2DD4BF"), TEXT("2 charges. Place Ward: deploys a live cyber camera revealing high-ground & river Fog of War for 180s."));
		D.Charges = 2; D.ActiveId = TEXT("place_ward"); D.ActiveCooldown = 5.f;
		Items.Add(D);
	}

	// =========================================================================
	// SUPPORT ROLE PC PARTS & TEAM SANCTUARY BUILDS (T1..T6 + CORE LV.1-5, Universal 0% Off-Spec Penalty)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("sup_t1_med_ups"), TEXT("UPS Med-Relay"), TEXT("UPS"), TEXT("basic"), 1, 3400, TEXT("34D399"), TEXT("Emergency medical UPS relay for supports. +180 HP, +220 MP, +6 MP/s, +10% CDR, +12% Heal & Shield Power."), EKWHeroAttr::None);
		D.Stats.Hp = 180.f; D.Stats.Mp = 220.f; D.Stats.MpRegen = 6.f; D.Stats.Cdr = 0.10f; D.Stats.HealPower = 0.12f;
		D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_t1_aegis_link"), TEXT("ECC Guardian Link"), TEXT("ECC"), TEXT("basic"), 1, 3800, TEXT("2DD4BF"), TEXT("Team defensive memory relay. +220 HP, +160 MP, +6 ARM, +10% MR. Guardian Aura: nearby allies (12m) gain +8 ARM & +4% MR."), EKWHeroAttr::None);
		D.Stats.Hp = 220.f; D.Stats.Mp = 160.f; D.Stats.Armor = 6.f; D.Stats.MagicResist = 0.10f; D.Stats.AllyAuraArmor = 8.f;
		D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_core_sanctuary_hub"), TEXT("Sanctuary Med-Hub"), TEXT("SAN"), TEXT("core"), 1, 4600, TEXT("10B981"), TEXT("Upgradeable Support Core (Lv.1-5). +200 HP, +240 MP, +10% CDR, +15% Heal/Shield Power. Active (Sanctuary Wave): heals & shields self + allies within 12m (28s -> 20s CD at Lv.5)."), EKWHeroAttr::None);
		D.Stats.Hp = 200.f; D.Stats.Mp = 240.f; D.Stats.Cdr = 0.10f; D.Stats.HealPower = 0.15f;
		D.ActiveId = TEXT("team_barrier"); D.ActiveCooldown = 28.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5; D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_t2_prism_beacon"), TEXT("Prism Support Beacon"), TEXT("PRB"), TEXT("tier2"), 2, 10800, TEXT("34D399"), TEXT("UPS Med-Relay + ECC Guardian Link + 3,600 g. +520 HP, +550 MP, +14 MP/s, +14 ARM, +16% MR, +16% CDR, +22% Heal/Shield Power, +14 Aura ARM. Active (Sanctuary Wave, 26s CD)."), EKWHeroAttr::None);
		D.Components = { TEXT("sup_t1_med_ups"), TEXT("sup_t1_aegis_link") };
		D.RecipeFee = 3600;
		D.Stats.Hp = 520.f; D.Stats.Mp = 550.f; D.Stats.MpRegen = 14.f; D.Stats.Armor = 14.f; D.Stats.MagicResist = 0.16f; D.Stats.Cdr = 0.16f; D.Stats.HealPower = 0.22f; D.Stats.AllyAuraArmor = 14.f;
		D.ActiveId = TEXT("team_barrier"); D.ActiveCooldown = 26.f; D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_t3_cleanse_router"), TEXT("Zero-Lag Rescue Array"), TEXT("ZLR"), TEXT("tier3"), 3, 18600, TEXT("2DD4BF"), TEXT("Prism Support Beacon + 64GB DDR5 RAM Kit + 3,800 g. +820 HP, +900 MP, +22 MP/s, +22 ARM, +22% MR, +25% CDR, +32% Heal/Shield Power, +20 Aura ARM. Active (Rescue Cleanse): cleanses stun/debuffs + team shield & haste (28s CD)."), EKWHeroAttr::None);
		D.Components = { TEXT("sup_t2_prism_beacon"), TEXT("chrono_gem") };
		D.RecipeFee = 3800;
		D.Stats.Hp = 820.f; D.Stats.Mp = 900.f; D.Stats.MpRegen = 22.f; D.Stats.Armor = 22.f; D.Stats.MagicResist = 0.22f; D.Stats.Cdr = 0.25f; D.Stats.HealPower = 0.32f; D.Stats.AllyAuraArmor = 20.f;
		D.ActiveId = TEXT("cleanse_haste"); D.ActiveCooldown = 28.f; D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_t4_valkyrie_rack"), TEXT("Valkyrie Support Rack"), TEXT("VSR"), TEXT("tier4"), 4, 28400, TEXT("6EE7B7"), TEXT("Tier 4 Exascale Support: Zero-Lag Rescue Array + Surge Firewall + 5,300 g. +1,250 HP, +1,350 MP, +32 MP/s, +32 ARM, +30% MR, +32% CDR, +45% Heal/Shield Power, +28 Aura ARM. Active (Sanctuary Wave, 24s CD)."), EKWHeroAttr::None);
		D.Components = { TEXT("sup_t3_cleanse_router"), TEXT("spellweaver_cloak") };
		D.RecipeFee = 5300;
		D.Stats.Hp = 1250.f; D.Stats.Mp = 1350.f; D.Stats.MpRegen = 32.f; D.Stats.Armor = 32.f; D.Stats.MagicResist = 0.30f; D.Stats.Cdr = 0.32f; D.Stats.HealPower = 0.45f; D.Stats.AllyAuraArmor = 28.f;
		D.ActiveId = TEXT("team_barrier"); D.ActiveCooldown = 24.f; D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_t5_seraph_mainframe"), TEXT("Seraphim Support Core"), TEXT("SSC"), TEXT("tier5"), 5, 40800, TEXT("FDE047"), TEXT("Tier 5 Omega Support: Valkyrie Support Rack + UPS Med-Relay + 9,000 g. +1,750 HP, +1,850 MP, +44 MP/s, +44 ARM, +36% MR, +38% CDR, +60% Heal/Shield Power, +36 Aura ARM. Active (Rescue Cleanse, 24s CD)."), EKWHeroAttr::None);
		D.Components = { TEXT("sup_t4_valkyrie_rack"), TEXT("sup_t1_med_ups") };
		D.RecipeFee = 9000;
		D.Stats.Hp = 1750.f; D.Stats.Mp = 1850.f; D.Stats.MpRegen = 44.f; D.Stats.Armor = 44.f; D.Stats.MagicResist = 0.36f; D.Stats.Cdr = 0.38f; D.Stats.HealPower = 0.60f; D.Stats.AllyAuraArmor = 36.f;
		D.ActiveId = TEXT("cleanse_haste"); D.ActiveCooldown = 24.f; D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_t6_genesis_sanctuary"), TEXT("Genesis Sanctuary Array"), TEXT("GSA"), TEXT("tier6"), 6, 55000, TEXT("FBBF24"), TEXT("Tier 6 Singularity Support Ultimate: Seraphim Support Core + ECC Guardian Link + 10,400 g. +2,300 HP, +2,500 MP, +60 MP/s, +58 ARM, +42% MR, +45% CDR, +80% Heal/Shield Power, +48 Aura ARM. Active (Sanctuary Wave, 20s CD)."), EKWHeroAttr::None);
		D.Components = { TEXT("sup_t5_seraph_mainframe"), TEXT("sup_t1_aegis_link") };
		D.RecipeFee = 10400;
		D.Stats.Hp = 2300.f; D.Stats.Mp = 2500.f; D.Stats.MpRegen = 60.f; D.Stats.Armor = 58.f; D.Stats.MagicResist = 0.42f; D.Stats.Cdr = 0.45f; D.Stats.HealPower = 0.80f; D.Stats.AllyAuraArmor = 48.f;
		D.ActiveId = TEXT("team_barrier"); D.ActiveCooldown = 20.f; D.bIsSupportItem = true;
		Items.Add(D);
	}

	// =========================================================================
	// TANK FRONTLINE PC PARTS & THORNMAIL / FORTRESS BUILDS (T1..T6 + CORE LV.1-5, STR Focus)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("tank_t1_thorn_heatsink"), TEXT("Spiked Heatsink Plate"), TEXT("THN"), TEXT("basic"), 1, 3900, TEXT("EF4444"), TEXT("Spiked reactive tank armor. +14 STR, +320 HP, +16 ARM. Thornmail: reflects 16% of incoming Physical/Basic damage back to attackers as Magical damage."), EKWHeroAttr::Strength);
		D.Stats.Str = 14.f; D.Stats.Hp = 320.f; D.Stats.Armor = 16.f; D.Stats.DamageReflect = 0.16f;
		D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_t1_cryo_bulkhead"), TEXT("Cryo-Steel Bulkhead"), TEXT("BLK"), TEXT("basic"), 1, 4200, TEXT("38BDF8"), TEXT("Cryo-reinforced anti-CC tank plating. +12 STR, +360 HP, +10 ARM, +14% MR, +10% Tenacity (reduces stun duration)."), EKWHeroAttr::Strength);
		D.Stats.Str = 12.f; D.Stats.Hp = 360.f; D.Stats.Armor = 10.f; D.Stats.MagicResist = 0.14f; D.Stats.Tenacity = 0.10f;
		D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_core_fortress_module"), TEXT("Fortress Surge Module"), TEXT("FRT"), TEXT("core"), 1, 4800, TEXT("F59E0B"), TEXT("Upgradeable Tank Core (Lv.1-5). +16 STR, +420 HP, +14 ARM, +12% MR, +10% Tenacity. Active (Fortress Mode): Unstoppable + 35% Damage Reduction + Shield for 3.5s (30s -> 22s CD at Lv.5)."), EKWHeroAttr::Strength);
		D.Stats.Str = 16.f; D.Stats.Hp = 420.f; D.Stats.Armor = 14.f; D.Stats.MagicResist = 0.12f; D.Stats.Tenacity = 0.10f;
		D.ActiveId = TEXT("fortress_stance"); D.ActiveCooldown = 30.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5; D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_t2_thornmail_chassis"), TEXT("Thornmail Armored Tower"), TEXT("TMT"), TEXT("tier2"), 2, 11800, TEXT("DC2626"), TEXT("Spiked Heatsink Plate + M.2 Armor Heatsink + 3,400 g. +28 STR, +820 HP, +36 ARM, +14% MR, +12% Tenacity. Thornmail: reflects 24% Physical/Basic damage. Basic attackers are slowed 15% for 1s."), EKWHeroAttr::Strength);
		D.Components = { TEXT("tank_t1_thorn_heatsink"), TEXT("mithril_shield") };
		D.RecipeFee = 3400;
		D.Stats.Str = 28.f; D.Stats.Hp = 820.f; D.Stats.Armor = 36.f; D.Stats.MagicResist = 0.14f; D.Stats.Tenacity = 0.12f; D.Stats.DamageReflect = 0.24f; D.Stats.AttackerSlow = 0.15f;
		D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_t3_cryo_bulwark"), TEXT("Cryo-Fortress Chassis"), TEXT("CFC"), TEXT("tier3"), 3, 19400, TEXT("0EA5E9"), TEXT("Thornmail Armored Tower + Cryo-Steel Bulkhead + 3,400 g. +46 STR, +1,450 HP, +54 ARM, +26% MR, +18% Tenacity, 30% Thornmail, +14 Aura ARM. Active (Fortress Mode, 28s CD). Basic attackers are slowed 15% for 1s."), EKWHeroAttr::Strength);
		D.Components = { TEXT("tank_t2_thornmail_chassis"), TEXT("tank_t1_cryo_bulkhead") };
		D.RecipeFee = 3400;
		D.Stats.Str = 46.f; D.Stats.Hp = 1450.f; D.Stats.Armor = 54.f; D.Stats.MagicResist = 0.26f; D.Stats.Tenacity = 0.18f; D.Stats.DamageReflect = 0.30f; D.Stats.AllyAuraArmor = 14.f; D.Stats.AttackerSlow = 0.15f;
		D.ActiveId = TEXT("fortress_stance"); D.ActiveCooldown = 28.f; D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_t4_obsidian_bastion"), TEXT("Obsidian Citadel Rig"), TEXT("OCR"), TEXT("tier4"), 4, 29800, TEXT("F97316"), TEXT("Tier 4 Exascale Tank: Cryo-Fortress Chassis + 1000W Gold PSU + 6,200 g. +68 STR, +2,350 HP, +78 ARM, +34% MR, +24% Tenacity, 34% Thornmail, +20 Aura ARM. Active (Fortress Mode, 26s CD). Basic attackers are slowed 15% for 1s."), EKWHeroAttr::Strength);
		D.Components = { TEXT("tank_t3_cryo_bulwark"), TEXT("stone_of_health") };
		D.RecipeFee = 6200;
		D.Stats.Str = 68.f; D.Stats.Hp = 2350.f; D.Stats.Armor = 78.f; D.Stats.MagicResist = 0.34f; D.Stats.Tenacity = 0.24f; D.Stats.DamageReflect = 0.34f; D.Stats.AllyAuraArmor = 20.f; D.Stats.AttackerSlow = 0.15f;
		D.ActiveId = TEXT("fortress_stance"); D.ActiveCooldown = 26.f; D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_t5_leviathan_hull"), TEXT("Leviathan Dreadnought"), TEXT("LVD"), TEXT("tier5"), 5, 42600, TEXT("FB7185"), TEXT("Tier 5 Omega Tank: Obsidian Citadel Rig + Spiked Heatsink Plate + 8,900 g. +95 STR, +3,450 HP, +108 ARM, +42% MR, +30% Tenacity, 38% Thornmail, +28 Aura ARM. Active (Fortress Mode, 24s CD). Basic attackers are slowed 15% for 1s."), EKWHeroAttr::Strength);
		D.Components = { TEXT("tank_t4_obsidian_bastion"), TEXT("tank_t1_thorn_heatsink") };
		D.RecipeFee = 8900;
		D.Stats.Str = 95.f; D.Stats.Hp = 3450.f; D.Stats.Armor = 108.f; D.Stats.MagicResist = 0.42f; D.Stats.Tenacity = 0.30f; D.Stats.DamageReflect = 0.38f; D.Stats.AllyAuraArmor = 28.f; D.Stats.AttackerSlow = 0.15f;
		D.ActiveId = TEXT("fortress_stance"); D.ActiveCooldown = 24.f; D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_t6_immortal_colossus"), TEXT("Immortal Titan Bastion"), TEXT("ITB"), TEXT("tier6"), 6, 57800, TEXT("FF2D55"), TEXT("Tier 6 Singularity Tank Ultimate: Leviathan Dreadnought + Cryo-Steel Bulkhead + 11,000 g. +130 STR, +4,900 HP, +145 ARM, +50% MR, +35% Tenacity, 45% Thornmail, +38 Aura ARM. Active (Fortress Mode, 22s CD). Basic attackers are slowed 15% for 1s."), EKWHeroAttr::Strength);
		D.Components = { TEXT("tank_t5_leviathan_hull"), TEXT("tank_t1_cryo_bulkhead") };
		D.RecipeFee = 11000;
		D.Stats.Str = 130.f; D.Stats.Hp = 4900.f; D.Stats.Armor = 145.f; D.Stats.MagicResist = 0.50f; D.Stats.Tenacity = 0.35f; D.Stats.DamageReflect = 0.45f; D.Stats.AllyAuraArmor = 38.f; D.Stats.AttackerSlow = 0.15f;
		D.ActiveId = TEXT("fortress_stance"); D.ActiveCooldown = 22.f; D.bIsTankItem = true;
		Items.Add(D);
	}

	// =========================================================================
	// LIFESTEAL & DAMAGE-TYPE DEFENCE CORES (Lv.1-5, so they stay useful next to T5/T6 builds)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("core_blood_loop_gpu"), TEXT("Blood-Loop GPU"), TEXT("BLD"), TEXT("core"), 1, 4800, TEXT("E11D48"), TEXT("Upgradeable Lifesteal Core (Lv.1-5). +35 ATK. Physical Lifesteal: heals 10% of the physical damage you deal (24% at Lv.5), attacks and skills. Reduced on minions."));
		D.Stats.Atk = 35.f; D.Stats.Lifesteal = 0.10f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_soul_drain_chip"), TEXT("Soul-Drain AI Chip"), TEXT("SOU"), TEXT("core"), 1, 4800, TEXT("A855F7"), TEXT("Upgradeable Spell Lifesteal Core (Lv.1-5). +10% Spell Amp, +200 MP. Magic Lifesteal: heals 10% of the magic damage you deal (24% at Lv.5), pure damage included. Reduced on minions."), EKWHeroAttr::Intelligence);
		D.Stats.SpellAmp = 0.10f; D.Stats.Mp = 200.f; D.Stats.SpellLifesteal = 0.10f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_core_arcane_firewall"), TEXT("Arcane Firewall Shield"), TEXT("AFW"), TEXT("core"), 1, 4600, TEXT("38BDF8"), TEXT("Upgradeable Tank Core (Lv.1-5). +300 HP, +8% MR. Magic Shield: absorbs 400 magic damage (960 at Lv.5). Recharges after 8s without taking magic damage."), EKWHeroAttr::Strength);
		D.Stats.Hp = 300.f; D.Stats.MagicResist = 0.08f; D.Stats.MagicShield = 400.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5; D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_core_blast_plate"), TEXT("Titanium Blast Plate"), TEXT("TBP"), TEXT("core"), 1, 4600, TEXT("F59E0B"), TEXT("Upgradeable Tank Core (Lv.1-5). +300 HP, +10 ARM. Physical Reduction: takes 10% less physical damage (24% at Lv.5), on top of armor."), EKWHeroAttr::Strength);
		D.Stats.Hp = 300.f; D.Stats.Armor = 10.f; D.Stats.PhysicalReduction = 0.10f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5; D.bIsTankItem = true;
		Items.Add(D);
	}

	{
		FKWItemDef D = MakeItem(TEXT("core_breach_leech"), TEXT("Breach Leech Exploit"), TEXT("BLX"), TEXT("core"), 1, 5600, TEXT("F97316"), TEXT("Upgradeable Hybrid Core (Lv.1-5). +30 ATK, +8% Spell Amp. Minus Armor: every hit strips 6 armor from the enemy for 4s (14 at Lv.5), so your whole team hits it harder. Physical + Magic Lifesteal: heals 8% of all damage you deal (19% at Lv.5). Reduced on minions."));
		D.Stats.Atk = 30.f; D.Stats.SpellAmp = 0.08f; D.Stats.ArmorShred = 6.f; D.Stats.Lifesteal = 0.08f; D.Stats.SpellLifesteal = 0.08f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}

	// ---------------- Wave 1 effect parts (Kachi_Wars_Equipment_Update_Plan.md). Values at Lv.1, x2.4 at Lv.5 ----------------
	{
		FKWItemDef D = MakeItem(TEXT("core_dust_filter"), TEXT("Dust-Clogged Filter"), TEXT("DCF"), TEXT("core"), 1, 4600, TEXT("A8A29E"), TEXT("Upgradeable Anti-Heal Core (Lv.1-5). +30 ATK, +200 HP. THROTTLED: your physical hits on enemy heroes cut their healing, regen, lifesteal and new shields by 20% for 3s (48% at Lv.5). Strongest source counts."));
		D.Stats.Atk = 30.f; D.Stats.Hp = 200.f; D.Stats.ThrottleOnPhysical = 0.20f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_thermal_throttler"), TEXT("Thermal Throttler"), TEXT("THR"), TEXT("core"), 1, 4800, TEXT("F97316"), TEXT("Upgradeable Mage Anti-Heal Core (Lv.1-5). +8% Spell Amp, +150 MP. Magic skill hits OVERHEAT the target: 1.5% of its max HP as magic damage over 3s (3.6% at Lv.5; capped on minions, camps and bosses) and THROTTLE enemy heroes 20% (48% at Lv.5)."), EKWHeroAttr::Intelligence);
		D.Stats.SpellAmp = 0.08f; D.Stats.Mp = 150.f; D.Stats.OverheatPctMaxHp = 0.015f; D.Stats.ThrottleOnMagic = 0.20f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_core_subambient_chiller"), TEXT("Sub-Ambient Chiller"), TEXT("SAC"), TEXT("core"), 1, 4800, TEXT("7DD3FC"), TEXT("Upgradeable Tank Core (Lv.1-5). +300 HP, +10 Armor. Cold aura: enemy heroes within 6m attack 8% slower (19% at Lv.5) and are THROTTLED 12% (29% at Lv.5)."), EKWHeroAttr::Strength);
		D.Stats.Hp = 300.f; D.Stats.Armor = 10.f; D.Stats.AuraAttackSlow = 0.08f; D.Stats.AuraThrottle = 0.12f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5; D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_chassis_toolkit"), TEXT("Chassis-Breaker Toolkit"), TEXT("CBT"), TEXT("core"), 1, 5200, TEXT("EAB308"), TEXT("Upgradeable Penetration Core (Lv.1-5). +30 ATK. Your physical damage ignores 12% of the target's armor (29% at Lv.5). Strongest penetration item counts."));
		D.Stats.Atk = 30.f; D.Stats.ArmorPen = 0.12f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_root_access_key"), TEXT("Root Access Key"), TEXT("RAK"), TEXT("core"), 1, 5200, TEXT("8B5CF6"), TEXT("Upgradeable Mage Penetration Core (Lv.1-5). +10% Spell Amp. Your magic damage ignores 8% of the target's magic resist (19% at Lv.5)."), EKWHeroAttr::Intelligence);
		D.Stats.SpellAmp = 0.10f; D.Stats.MagicPen = 0.08f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("tank_core_voltage_regulator"), TEXT("Adaptive Voltage Regulator"), TEXT("AVR"), TEXT("core"), 1, 4600, TEXT("38BDF8"), TEXT("Upgradeable Tank Core (Lv.1-5). +300 HP, +8% MR. Each magic hit you take: 3% less magic damage for 4s (7% at Lv.5), up to 4 stacks."), EKWHeroAttr::Strength);
		D.Stats.Hp = 300.f; D.Stats.MagicResist = 0.08f; D.Stats.MagicStackReduction = 0.03f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5; D.bIsTankItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_thermal_failsafe"), TEXT("Thermal Failsafe"), TEXT("TFS"), TEXT("core"), 1, 5000, TEXT("FB923C"), TEXT("Upgradeable Survival Core (Lv.1-5). +250 HP, +8 Armor. Dropping below 35% HP from an enemy hit: a 400 shield for 5s (960 at Lv.5) and 20% less damage for 3s. 75s cooldown."));
		D.Stats.Hp = 250.f; D.Stats.Armor = 8.f; D.Stats.LowHpShield = 400.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_sleep_mode"), TEXT("Sleep Mode Switch"), TEXT("SLP"), TEXT("core"), 1, 5400, TEXT("93C5FD"), TEXT("Upgradeable Mage Core (Lv.1-5). +20 INT, +8 Armor. Active (Sleep Mode): 2s untouchable, but you cannot move, attack or cast. Cooldown 90s (70s at Lv.5)."), EKWHeroAttr::Intelligence);
		D.Stats.Int = 20.f; D.Stats.Armor = 8.f;
		D.ActiveId = TEXT("sleep_mode"); D.ActiveCooldown = 90.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_macro_pad"), TEXT("Combo Macro Pad"), TEXT("CMP"), TEXT("core"), 1, 5200, TEXT("A78BFA"), TEXT("Upgradeable Spellblade Core (Lv.1-5). +30 ATK, +6% CDR. After a skill, your next basic attack within 5s deals +40 pure damage (96 at Lv.5) and gives 10% move speed for 2s."));
		D.Stats.Atk = 30.f; D.Stats.Cdr = 0.06f; D.Stats.ChargedHitDamage = 40.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_blue_screen"), TEXT("Blue Screen Exploit"), TEXT("BSE"), TEXT("core"), 1, 5400, TEXT("3B82F6"), TEXT("Upgradeable Finisher Core (Lv.1-5). +40 ATK. Your hits shut down enemy heroes left below 3% max HP (7% at Lv.5). Does not beat untouchable or revive effects."), EKWHeroAttr::Agility);
		D.Stats.Atk = 40.f; D.Stats.ExecuteHpPct = 0.03f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("sup_core_hotswap_battery"), TEXT("Hot-Swap Battery"), TEXT("HSB"), TEXT("core"), 1, 5000, TEXT("34D399"), TEXT("Upgradeable Support Core (Lv.1-5). +200 HP, +8% Heal/Shield Power. An ally hero within 12m (or you) drops below 30% HP in a fight: a 350 shield for 5s (840 at Lv.5). 45s cooldown."));
		D.Stats.Hp = 200.f; D.Stats.HealPower = 0.08f; D.Stats.AllyRescueShield = 350.f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5; D.bIsSupportItem = true;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("core_quickboot_chip"), TEXT("Quick-Boot Chip"), TEXT("QBC"), TEXT("core"), 1, 4800, TEXT("22D3EE"), TEXT("Upgradeable Cooldown Core (Lv.1-5). +8% CDR, +150 MP. Kill or assist: your R and F lose 12% of their remaining cooldown (29% at Lv.5)."));
		D.Stats.Cdr = 0.08f; D.Stats.Mp = 150.f; D.Stats.TakedownUltCut = 0.12f;
		D.bIsCoreUpgradeable = true; D.MaxUpgradeLevel = 5;
		Items.Add(D);
	}

	// =========================================================================
	// SECRET-TIER BLACK-MARKET CYBER ITEMS (Unlocked ONLY inside Jungle Secret Shops!)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("secret_rtx_6090"), TEXT("Black-Market 6090 Prototype"), TEXT("609"), TEXT("secret"), 4, 14500, TEXT("F43F5E"), TEXT("Secret-Tier contraband GPU prototype. +195 ATK, +55% AS, +32% Crit (2.06x), +45 AGI."), EKWHeroAttr::Agility);
		D.Stats.Atk = 195.f; D.Stats.AttackSpeed = 0.55f; D.Stats.Crit = 0.32f; D.Stats.CritMult = 2.40f; D.Stats.Agi = 45.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("secret_liquid_metal"), TEXT("Sub-Zero Liquid Metal Core"), TEXT("LMC"), TEXT("secret"), 4, 14200, TEXT("06B6D4"), TEXT("Secret-Tier cryogenic mainframe core. +110 STR, +2,200 HP, +45 ARM, +25% MR, +40 HP/s."), EKWHeroAttr::Strength);
		D.Stats.Str = 110.f; D.Stats.Hp = 2200.f; D.Stats.Armor = 45.f; D.Stats.MagicResist = 0.25f; D.Stats.HpRegen = 40.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("secret_zeroday_chip"), TEXT("Dark-Web Zero-Day Chip"), TEXT("ZDC"), TEXT("secret"), 4, 14400, TEXT("A855F7"), TEXT("Secret-Tier exploit silicon module. +125 INT, +32% CDR, +42% Spell Amp, +1,100 MP, +30 MP/s."), EKWHeroAttr::Intelligence);
		D.Stats.Int = 125.f; D.Stats.Cdr = 0.32f; D.Stats.SpellAmp = 0.42f; D.Stats.Mp = 1100.f; D.Stats.MpRegen = 30.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("secret_ghost_router"), TEXT("Stealth Quantum Router"), TEXT("GHR"), TEXT("secret"), 4, 12800, TEXT("22D3EE"), TEXT("Secret-Tier phantom router. +180 Move Speed, +35 All Stats, +20% CDR. Active (Blink): 14m warp (10s CD)."), EKWHeroAttr::None);
		D.Stats.MoveSpeed = 180.f; D.Stats.Str = 35.f; D.Stats.Agi = 35.f; D.Stats.Int = 35.f; D.Stats.Cdr = 0.20f;
		D.ActiveId = TEXT("blink"); D.ActiveCooldown = 10.f;
		Items.Add(D);
	}
	// Crit multipliers squeezed into 1.75 .. 2.5
	for (FKWItemDef& D : Items)
	{
		if (D.Stats.CritMult > 1.75f) D.Stats.CritMult = 1.75f + (D.Stats.CritMult - 1.75f) * 0.47f;
	}
	return Items;
}

const FKWItemDef* UKWItemData::Find(FName ItemId)
{
	if (ItemId.IsNone())
	{
		return nullptr;
	}
	for (const FKWItemDef& D : GetItems())
	{
		if (D.Id == ItemId)
		{
			return &D;
		}
	}
	return nullptr;
}

FKWItemDef UKWItemData::GetItemDef(FName ItemId)
{
	const FKWItemDef* D = Find(ItemId);
	return D ? *D : FKWItemDef();
}

bool UKWItemData::IsCoreItemById(FName ItemId)
{
	const FKWItemDef* D = Find(ItemId);
	return D && IsCoreItem(*D);
}

bool UKWItemData::IsSupportItem(const FKWItemDef& D)
{
	return D.bIsSupportItem || D.Stats.HealPower > 0.f || D.ActiveId == TEXT("team_barrier") || D.ActiveId == TEXT("cleanse_haste")
		|| D.Id == TEXT("ward_cam") || D.Id == TEXT("core_energy_amp") || D.Id == TEXT("mana_crystal");
}

bool UKWItemData::IsTankItem(const FKWItemDef& D)
{
	return D.bIsTankItem || D.Stats.DamageReflect > 0.f || D.Stats.Tenacity > 0.f || D.ActiveId == TEXT("fortress_stance")
		|| D.AttrFocus == EKWHeroAttr::Strength || D.Id == TEXT("mithril_shield") || D.Id == TEXT("stone_of_health")
		|| D.Id == TEXT("core_score_shield") || D.Id == TEXT("core_focus_band");
}

TArray<const FKWItemDef*> UKWItemData::GetCoreItems()
{
	TArray<const FKWItemDef*> Out;
	for (const FKWItemDef& D : GetItems())
	{
		if (IsCoreItem(D))
		{
			Out.Add(&D);
		}
	}
	return Out;
}

FString UKWItemData::GetTierLabel(const FKWItemDef& D)
{
	if (IsSecretItem(D))
	{
		return TEXT("SECRET");
	}
	if (D.Tier <= 0 || D.Shop == TEXT("consumables"))
	{
		return TEXT("USE");
	}
	if (D.Shop == TEXT("core"))
	{
		return TEXT("CORE");
	}
	return FString::Printf(TEXT("T%d"), D.Tier);
}

bool UKWItemData::IsOffSpecItem(const FKWItemDef& Item, EKWHeroAttr HeroAttr)
{
	return Item.AttrFocus != EKWHeroAttr::None
		&& HeroAttr != EKWHeroAttr::None
		&& Item.AttrFocus != HeroAttr;
}

FKWItemStats UKWItemData::GetEffectiveStatsForHero(const FKWItemDef& Item, int32 Level, EKWHeroAttr HeroAttr)
{
	FKWItemStats S = Item.GetStatsAtLevel(Level);
	if (!IsOffSpecItem(Item, HeroAttr))
	{
		return S;
	}

	// Cross-archetype dampening keeps every role honest:
	//  - INT building STR/AGI: loses 55% of off-spec stats + cannot inherit AGI crit multipliers (plus -12% dmg penalty/item & strict HP/ARM/MR caps)
	//  - AGI building STR/INT: loses 50% of off-spec tank/mage stats (plus -10% dmg penalty/item & carry HP/ARM/SpellAmp caps)
	//  - STR building AGI/INT: loses 50% of off-spec carry/mage stats + cannot inherit AGI crit multipliers (plus -10% dmg penalty/item & tank Crit/AS/SpellAmp caps)
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence:
		S.Str *= 0.45f;
		S.Agi *= 0.45f;
		S.Hp *= 0.45f;
		S.HpRegen *= 0.45f;
		S.Armor *= 0.45f;
		S.MagicResist *= 0.45f;
		S.Atk *= 0.45f;
		S.AttackSpeed *= 0.45f;
		S.Crit *= 0.45f;
		S.CritMult = 0.f;
		S.Tenacity *= 0.45f;
		S.DamageReflect *= 0.45f;
		S.Lifesteal *= 0.45f;
		S.MagicShield *= 0.45f;
		S.PhysicalReduction *= 0.45f;
		S.AllyAuraArmor *= 0.50f;
		break;
	case EKWHeroAttr::Agility:
		S.Str *= 0.50f;
		S.Int *= 0.50f;
		S.Hp *= 0.50f;
		S.HpRegen *= 0.50f;
		S.Armor *= 0.50f;
		S.MagicResist *= 0.50f;
		S.SpellAmp *= 0.50f;
		S.Cdr *= 0.50f;
		S.Mp *= 0.50f;
		S.MpRegen *= 0.50f;
		S.Tenacity *= 0.50f;
		S.DamageReflect *= 0.50f;
		S.SpellLifesteal *= 0.50f;
		S.MagicShield *= 0.50f;
		S.PhysicalReduction *= 0.50f;
		S.AllyAuraArmor *= 0.50f;
		break;
	case EKWHeroAttr::Strength:
		S.Agi *= 0.50f;
		S.Int *= 0.50f;
		S.Atk *= 0.55f;
		S.AttackSpeed *= 0.50f;
		S.Crit *= 0.50f;
		S.CritMult = 0.f;
		S.SpellAmp *= 0.50f;
		S.Cdr *= 0.50f;
		S.Mp *= 0.50f;
		S.MpRegen *= 0.50f;
		S.SpellLifesteal *= 0.50f;
		break;
	default:
		break;
	}
	return S;
}

float UKWItemData::GetOffSpecDamagePenaltyPerItem(EKWHeroAttr HeroAttr)
{
	return HeroAttr == EKWHeroAttr::Intelligence ? 0.12f : 0.10f;
}

float UKWItemData::GetOffSpecMaxDamagePenalty(EKWHeroAttr HeroAttr)
{
	return HeroAttr == EKWHeroAttr::Intelligence ? 0.50f : 0.45f;
}

float UKWItemData::SoftCap(float Value, float Ceiling)
{
	const float Knee = Ceiling * 0.5f;
	return Value <= Knee ? Value : Knee + (Ceiling - Knee) * (1.f - FMath::Exp(-(Value - Knee) / (Ceiling - Knee)));
}

float UKWItemData::GetArchetypeMaxAttackCap(EKWHeroAttr HeroAttr, int32 HeroLevel)
{
	const float L = (float)FMath::Clamp(HeroLevel, 1, 30);
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 140.f + L * 8.5f;
	case EKWHeroAttr::Strength:     return 165.f + L * 11.5f;
	default:                        return 160.f + L * 7.5f;
	}
}

float UKWItemData::GetArchetypeMaxHpCap(EKWHeroAttr HeroAttr, int32 HeroLevel)
{
	const float L = (float)FMath::Clamp(HeroLevel, 1, 30);
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 2300.f + L * 60.f;   // Lv30: 4,100 (glass-cannon caster)
	case EKWHeroAttr::Agility:      return 3600.f + L * 135.f;  // Lv30: 7,650 (mobile carry)
	case EKWHeroAttr::Strength:     return 4500.f + L * 220.f;  // Lv30: 11,100 (frontline tank)
	default:                        return 12000.f + L * 400.f;
	}
}

float UKWItemData::GetArchetypeMaxArmorCap(EKWHeroAttr HeroAttr, int32 HeroLevel)
{
	const float L = (float)FMath::Clamp(HeroLevel, 1, 30);
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 16.f + L * 0.4f; // Lv30: 28
	case EKWHeroAttr::Agility:      return 18.f + L * 0.6f; // Lv30: 36
	case EKWHeroAttr::Strength:     return 24.f + L * 1.0f; // Lv30: 54
	default:                        return 120.f + L * 3.0f;
	}
}

float UKWItemData::GetArchetypeMaxMrCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 0.45f;
	case EKWHeroAttr::Agility:      return 0.55f;
	case EKWHeroAttr::Strength:     return 0.60f;
	default:                        return 0.65f;
	}
}

float UKWItemData::GetArchetypeMaxTenacityCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 0.12f;
	case EKWHeroAttr::Agility:      return 0.18f;
	case EKWHeroAttr::Strength:     return 0.35f;
	default:                        return 0.25f;
	}
}

float UKWItemData::GetArchetypeMaxCritCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 0.25f;
	case EKWHeroAttr::Strength:     return 0.35f;
	default:                        return 0.55f;
	}
}

float UKWItemData::GetArchetypeMaxSpellAmpCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Agility:
	case EKWHeroAttr::Strength: return 0.20f;
	default:                    return 0.45f;
	}
}

float UKWItemData::GetEffectiveSpellAmp(EKWHeroAttr HeroAttr, float IntValue, float ItemAmp)
{
	const float Cap = GetArchetypeMaxSpellAmpCap(HeroAttr);
	const float Raw = FMath::Max(0.f, IntValue * 0.0020f + ItemAmp);
	return Cap * Raw / (Cap + Raw);
}

float UKWItemData::GetArchetypeMaxCdrCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 0.45f;
	default:                        return 0.30f;
	}
}

float UKWItemData::GetArchetypeMaxAsBonusCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 0.90f;
	case EKWHeroAttr::Strength:     return 1.00f;
	default:                        return 1.10f;
	}
}

FString UKWItemData::GetOffSpecWarningText(const FKWItemDef& Item, EKWHeroAttr HeroAttr, int32 HeroLevel)
{
	if (!IsOffSpecItem(Item, HeroAttr))
	{
		return FString();
	}
	const int32 PenPct = FMath::RoundToInt(GetOffSpecDamagePenaltyPerItem(HeroAttr) * 100.f);
	const int32 DampPct = (HeroAttr == EKWHeroAttr::Intelligence) ? 55 : 50;
	const int32 HpCap = FMath::RoundToInt(GetArchetypeMaxHpCap(HeroAttr, HeroLevel));
	const TCHAR* HeroTag = HeroAttr == EKWHeroAttr::Strength ? TEXT("STR/POW") : (HeroAttr == EKWHeroAttr::Intelligence ? TEXT("INT") : TEXT("AGI"));
	const TCHAR* ItemTag = Item.AttrFocus == EKWHeroAttr::Strength ? TEXT("STR") : (Item.AttrFocus == EKWHeroAttr::Intelligence ? TEXT("INT") : TEXT("AGI"));
	return FString::Printf(TEXT("OFF-SPEC (%s on %s): -%d%% Total DMG, -%d%% off-spec stats, HP cap %d"),
		ItemTag, HeroTag, PenPct, DampPct, HpCap);
}

FString UKWItemData::GetArchetypeRuleSummary(EKWHeroAttr HeroAttr, int32 HeroLevel)
{
	const int32 HpCap = FMath::RoundToInt(GetArchetypeMaxHpCap(HeroAttr, HeroLevel));
	const int32 ArmCap = FMath::RoundToInt(GetArchetypeMaxArmorCap(HeroAttr, HeroLevel));
	const int32 MrCap = FMath::RoundToInt(GetArchetypeMaxMrCap(HeroAttr) * 100.f);
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence:
		return FString::Printf(TEXT("INT Caps: HP %d · ARM %d · MR %d%% · CDR 45%% · Off-spec STR/AGI: -12%% DMG/item"), HpCap, ArmCap, MrCap);
	case EKWHeroAttr::Agility:
		return FString::Printf(TEXT("AGI Caps: HP %d · ARM %d · MR %d%% · Crit 55%% · Off-spec STR/INT: -10%% DMG/item"), HpCap, ArmCap, MrCap);
	case EKWHeroAttr::Strength:
		return FString::Printf(TEXT("STR/POW Tank Caps: HP %d · ARM %d · MR %d%% · Crit 35%% · Off-spec AGI/INT: -10%% DMG/item"), HpCap, ArmCap, MrCap);
	default:
		return FString();
	}
}

const TArray<FName>& UKWItemData::GetBotBuild(FName ClassId)
{
	// Balanced per-classification builds (STR / AGI / INT): each builds its signature Tier-1 attribute items and auto-forges
	// all the way through T2 -> T3 -> T4 -> T5 -> T6 Singularity flagships so late-game scaling stays smooth.
	static const TArray<FName> AgiStriker = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("crimson_claws"), TEXT("gloves_of_haste"), TEXT("phantom_demon_edge"),
		TEXT("core_blood_loop_gpu"), TEXT("core_blue_screen"), TEXT("blade_of_alacrity"), TEXT("pcworth_esports_apex"), TEXT("warriors_axe"), TEXT("zephyr_butterfly"), TEXT("pcworth_overdrive_rig"),
		TEXT("blink_charm"),
		TEXT("pcworth_t4_hyperion_720hz"), TEXT("pcworth_t4_nvme_phantom"),
		TEXT("pcworth_t5_lightspeed_apex"), TEXT("pcworth_t5_chronos_overdrive"),
		TEXT("pcworth_t6_infinity_esports"), TEXT("pcworth_t6_tachyon_striker")
	};
	static const TArray<FName> AgiMarksman = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("blade_of_alacrity"), TEXT("warriors_axe"), TEXT("zephyr_butterfly"),
		TEXT("core_blood_loop_gpu"), TEXT("core_chassis_toolkit"), TEXT("pcworth_overdrive_rig"), TEXT("crimson_claws"), TEXT("gloves_of_haste"), TEXT("phantom_demon_edge"), TEXT("pcworth_esports_apex"),
		TEXT("blink_charm"),
		TEXT("pcworth_t4_nvme_phantom"), TEXT("pcworth_t4_hyperion_720hz"),
		TEXT("pcworth_t5_chronos_overdrive"), TEXT("pcworth_t5_lightspeed_apex"),
		TEXT("pcworth_t6_tachyon_striker"), TEXT("pcworth_t6_infinity_esports")
	};
	static const TArray<FName> TankBastion = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("tank_core_fortress_module"), TEXT("tank_t1_thorn_heatsink"), TEXT("mithril_shield"),
		TEXT("tank_core_blast_plate"), TEXT("tank_t2_thornmail_chassis"), TEXT("tank_core_subambient_chiller"), TEXT("tank_core_arcane_firewall"), TEXT("tank_t1_cryo_bulkhead"), TEXT("tank_t3_cryo_bulwark"), TEXT("champion_belt"), TEXT("titan_gauntlet"),
		TEXT("colossus_heart"), TEXT("stone_of_health"), TEXT("tank_t4_obsidian_bastion"), TEXT("pcworth_juggernaut_rig"),
		TEXT("tank_t5_leviathan_hull"), TEXT("pcworth_t4_behemoth_rack"),
		TEXT("tank_t6_immortal_colossus"), TEXT("pcworth_t5_aegis_fortress"), TEXT("pcworth_t6_singularity_monolith")
	};
	static const TArray<FName> SupportSanctuary = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("sup_core_sanctuary_hub"), TEXT("sup_t1_med_ups"), TEXT("sup_t1_aegis_link"),
		TEXT("sup_t2_prism_beacon"), TEXT("sup_core_hotswap_battery"), TEXT("chrono_gem"), TEXT("sup_t3_cleanse_router"), TEXT("staff_of_wizardry"), TEXT("ethereal_scepter"),
		TEXT("spellweaver_cloak"), TEXT("sup_t4_valkyrie_rack"), TEXT("pcworth_quantum_cluster"),
		TEXT("sup_t5_seraph_mainframe"), TEXT("pcworth_t4_tensor_superpod"),
		TEXT("sup_t6_genesis_sanctuary"), TEXT("pcworth_t5_neural_nexus"), TEXT("pcworth_t6_asi_mainframe")
	};
	static const TArray<FName> StrVanguard = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("champion_belt"), TEXT("titan_gauntlet"), TEXT("colossus_heart"),
		TEXT("tank_t1_thorn_heatsink"), TEXT("mithril_shield"), TEXT("tank_t2_thornmail_chassis"), TEXT("warriors_axe"), TEXT("imperial_sword"),
		TEXT("core_blood_loop_gpu"), TEXT("core_thermal_failsafe"), TEXT("pcworth_warlord_rig"), TEXT("tank_t1_cryo_bulkhead"), TEXT("tank_t3_cryo_bulwark"),
		TEXT("pcworth_t4_liquid_titan"), TEXT("tank_t4_obsidian_bastion"),
		TEXT("pcworth_t5_omega_warframe"), TEXT("tank_t5_leviathan_hull"),
		TEXT("pcworth_t6_sovereign_colossus"), TEXT("tank_t6_immortal_colossus")
	};
	static const TArray<FName> IntArchmage = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("staff_of_wizardry"), TEXT("chrono_gem"), TEXT("ethereal_scepter"),
		TEXT("core_soul_drain_chip"), TEXT("core_root_access_key"), TEXT("core_sleep_mode"), TEXT("mana_crystal"), TEXT("pcworth_quantum_cluster"), TEXT("arcane_codex"), TEXT("spellweaver_cloak"), TEXT("void_aegis_grimoire"), TEXT("pcworth_cyber_datacenter"),
		TEXT("pcworth_t4_tensor_superpod"), TEXT("pcworth_t4_zero_trust_core"),
		TEXT("pcworth_t5_neural_nexus"), TEXT("pcworth_t5_quantum_citadel"),
		TEXT("pcworth_t6_asi_mainframe"), TEXT("pcworth_t6_eternal_protocol")
	};
	switch (UKWHeroData::GetClassDef(ClassId).BuildRole)
	{
	case EKWBuildRole::Tank: return TankBastion;
	case EKWBuildRole::Bruiser: return StrVanguard;
	case EKWBuildRole::Support: return SupportSanctuary;
	case EKWBuildRole::Mage: return IntArchmage;
	case EKWBuildRole::Marksman: return AgiMarksman;
	case EKWBuildRole::Striker: return AgiStriker;
	default: break;
	}
	if (ClassId == TEXT("aegis") || ClassId == TEXT("titan"))
	{
		return TankBastion;
	}
	if (ClassId == TEXT("ignis") || ClassId == TEXT("brutus"))
	{
		return StrVanguard;
	}
	if (ClassId == TEXT("seraphina"))
	{
		return SupportSanctuary;
	}
	if (ClassId == TEXT("vex") || ClassId == TEXT("freya") || ClassId == TEXT("volt"))
	{
		return IntArchmage;
	}
	if (ClassId == TEXT("nova"))
	{
		return AgiMarksman;
	}
	return AgiStriker;
}

const TArray<FKWBuildGuideStage>& UKWItemData::GetRecommendedBuildStages(FName ClassId)
{
	static const TArray<FKWBuildGuideStage> TankBastionStages = {
		{ TEXT("STAGE 1  \u00B7  TANK STARTER & CORE"), { TEXT("tank_core_fortress_module"), TEXT("tank_t1_thorn_heatsink"), TEXT("tank_t1_cryo_bulkhead") } },
		{ TEXT("STAGE 2  \u00B7  THORNMAIL & CHASSIS (T2)"), { TEXT("tank_t2_thornmail_chassis"), TEXT("colossus_heart"), TEXT("tank_core_blast_plate") } },
		{ TEXT("STAGE 3  \u00B7  CRYO-FORTRESS RIG (T3)"), { TEXT("tank_t3_cryo_bulwark"), TEXT("pcworth_juggernaut_rig"), TEXT("tank_core_arcane_firewall") } },
		{ TEXT("STAGE 4  \u00B7  OBSIDIAN CITADEL (T4)"), { TEXT("tank_t4_obsidian_bastion"), TEXT("pcworth_t4_behemoth_rack") } },
		{ TEXT("STAGE 5  \u00B7  LEVIATHAN OMEGA (T5)"), { TEXT("tank_t5_leviathan_hull"), TEXT("pcworth_t5_aegis_fortress") } },
		{ TEXT("STAGE 6  \u00B7  IMMORTAL TITAN (T6)"), { TEXT("tank_t6_immortal_colossus"), TEXT("pcworth_t6_singularity_monolith") } }
	};
	static const TArray<FKWBuildGuideStage> SupportStages = {
		{ TEXT("STAGE 1  \u00B7  SUPPORT STARTER & CORE"), { TEXT("sup_core_sanctuary_hub"), TEXT("sup_t1_med_ups"), TEXT("sup_t1_aegis_link") } },
		{ TEXT("STAGE 2  \u00B7  PRISM BEACON BUILD (T2)"), { TEXT("sup_t2_prism_beacon"), TEXT("ethereal_scepter") } },
		{ TEXT("STAGE 3  \u00B7  RESCUE CLEANSE ARRAY (T3)"), { TEXT("sup_t3_cleanse_router"), TEXT("pcworth_quantum_cluster") } },
		{ TEXT("STAGE 4  \u00B7  VALKYRIE SUPPORT (T4)"), { TEXT("sup_t4_valkyrie_rack"), TEXT("pcworth_t4_tensor_superpod") } },
		{ TEXT("STAGE 5  \u00B7  SERAPHIM CORE (T5)"), { TEXT("sup_t5_seraph_mainframe"), TEXT("pcworth_t5_neural_nexus") } },
		{ TEXT("STAGE 6  \u00B7  GENESIS SANCTUARY (T6)"), { TEXT("sup_t6_genesis_sanctuary"), TEXT("pcworth_t6_asi_mainframe") } }
	};
	static const TArray<FKWBuildGuideStage> StrStages = {
		{ TEXT("STAGE 1  \u00B7  BRUISER STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("champion_belt"), TEXT("tank_t1_thorn_heatsink") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("imperial_sword"), TEXT("tank_t2_thornmail_chassis"), TEXT("core_blood_loop_gpu") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_warlord_rig"), TEXT("tank_t3_cryo_bulwark") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_liquid_titan"), TEXT("tank_t4_obsidian_bastion") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_omega_warframe"), TEXT("tank_t5_leviathan_hull") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_sovereign_colossus"), TEXT("tank_t6_immortal_colossus") } }
	};
	static const TArray<FKWBuildGuideStage> AgiStrikerStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("crimson_claws"), TEXT("gloves_of_haste") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("phantom_demon_edge"), TEXT("zephyr_butterfly"), TEXT("core_blood_loop_gpu") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_esports_apex"), TEXT("pcworth_overdrive_rig") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_hyperion_720hz"), TEXT("pcworth_t4_nvme_phantom") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_lightspeed_apex"), TEXT("pcworth_t5_chronos_overdrive") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_infinity_esports"), TEXT("pcworth_t6_tachyon_striker") } }
	};
	static const TArray<FKWBuildGuideStage> AgiMarksmanStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("blade_of_alacrity"), TEXT("warriors_axe") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("zephyr_butterfly"), TEXT("phantom_demon_edge"), TEXT("core_blood_loop_gpu") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_overdrive_rig"), TEXT("pcworth_esports_apex") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_nvme_phantom"), TEXT("pcworth_t4_hyperion_720hz") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_chronos_overdrive"), TEXT("pcworth_t5_lightspeed_apex") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_tachyon_striker"), TEXT("pcworth_t6_infinity_esports") } }
	};
	static const TArray<FKWBuildGuideStage> IntStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("staff_of_wizardry"), TEXT("chrono_gem") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("ethereal_scepter"), TEXT("void_aegis_grimoire"), TEXT("core_soul_drain_chip") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_quantum_cluster"), TEXT("pcworth_cyber_datacenter") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_tensor_superpod"), TEXT("pcworth_t4_zero_trust_core") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_neural_nexus"), TEXT("pcworth_t5_quantum_citadel") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_asi_mainframe"), TEXT("pcworth_t6_eternal_protocol") } }
	};

	switch (UKWHeroData::GetClassDef(ClassId).BuildRole)
	{
	case EKWBuildRole::Tank: return TankBastionStages;
	case EKWBuildRole::Bruiser: return StrStages;
	case EKWBuildRole::Support: return SupportStages;
	case EKWBuildRole::Mage: return IntStages;
	case EKWBuildRole::Marksman: return AgiMarksmanStages;
	case EKWBuildRole::Striker: return AgiStrikerStages;
	default: break;
	}
	if (ClassId == TEXT("aegis") || ClassId == TEXT("titan"))
	{
		return TankBastionStages;
	}
	if (ClassId == TEXT("ignis") || ClassId == TEXT("brutus"))
	{
		return StrStages;
	}
	if (ClassId == TEXT("seraphina"))
	{
		return SupportStages;
	}
	if (ClassId == TEXT("vex") || ClassId == TEXT("freya") || ClassId == TEXT("volt"))
	{
		return IntStages;
	}
	if (ClassId == TEXT("nova"))
	{
		return AgiMarksmanStages;
	}
	return AgiStrikerStages;
}
