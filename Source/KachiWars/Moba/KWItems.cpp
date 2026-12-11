#include "KWItems.h"
#include "KWTypes.h"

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
	// STRENGTH (STR) PC PARTS & TANK BUILDS — Chassis, Cooling, Mainframes (+1.5 ATK/STR on STR heroes)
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
	// AGILITY (AGI) PC PARTS & ESPORTS BUILDS — Peripherals, Fans, Pro Rigs (+1.5 ATK/AGI on AGI heroes)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("blade_of_alacrity"), TEXT("Speed Switch Keyboard"), TEXT("SWK"), TEXT("basic"), 1, 4000, TEXT("22C55E"), TEXT("Rapid-trigger optical mechanical keyboard. +40 AGI (+48% AS, +10 Armor, +3.2% Crit)."), EKWHeroAttr::Agility);
		D.Stats.Agi = 40.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("gloves_of_haste"), TEXT("High-RPM Case Fans"), TEXT("FAN"), TEXT("basic"), 1, 4500, TEXT("FACC15"), TEXT("High-airflow RGB PWM cooling fans. +24 AGI, +45% Attack Speed."), EKWHeroAttr::Agility);
		D.Stats.Agi = 24.f; D.Stats.AttackSpeed = 0.45f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("crimson_claws"), TEXT("Pro Esports Mouse"), TEXT("MSE"), TEXT("basic"), 1, 5000, TEXT("CF151A"), TEXT("8000 Hz ultralight wireless gaming mouse. +18 AGI, +55 ATK, +20% Crit (1.85x)."), EKWHeroAttr::Agility);
		D.Stats.Agi = 18.f; D.Stats.Atk = 55.f; D.Stats.Crit = 0.20f; D.Stats.CritMult = 1.85f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("phantom_demon_edge"), TEXT("Kachi Battlestation"), TEXT("BTS"), TEXT("tier2"), 2, 12500, TEXT("E879F9"), TEXT("Pro Esports Mouse + High-RPM Case Fans + 3,000 g. Tournament esports PC rig: +46 AGI, +115 ATK, +60% AS, +30% Crit (2.25x)."), EKWHeroAttr::Agility);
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
		FKWItemDef D = MakeItem(TEXT("pcworth_esports_apex"), TEXT("PC Worth 540Hz Esports Apex"), TEXT("APX"), TEXT("tier3"), 3, 19800, TEXT("22C55E"), TEXT("Upgraded Flagship AGI Build: Kachi Battlestation + Speed Switch Keyboard + 3,300 g. World-class esports build: +105 AGI, +175 ATK, +95% AS, +42% Crit (2.50x), +45 MS."), EKWHeroAttr::Agility);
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
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_hyperion_720hz"), TEXT("Hyperion 720Hz Apex"), TEXT("HYP"), TEXT("tier4"), 4, 29800, TEXT("22C55E"), TEXT("Tier-4 Exascale AGI Build: PC Worth 540Hz Esports Apex + Pro Esports Mouse + 5,000 g. +152 AGI, +270 ATK, +125% AS, +54% Crit (2.75x), +65 MS."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_esports_apex"), TEXT("crimson_claws") };
		D.RecipeFee = 5000;
		D.Stats.Agi = 152.f; D.Stats.Atk = 270.f; D.Stats.AttackSpeed = 1.25f; D.Stats.Crit = 0.54f; D.Stats.CritMult = 2.75f; D.Stats.MoveSpeed = 65.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t4_nvme_phantom"), TEXT("NVMe Gen6 Phantom Rig"), TEXT("PHM"), TEXT("tier4"), 4, 28800, TEXT("10B981"), TEXT("Tier-4 Exascale AGI Build: Gen5 Overdrive Super-Rig + High-RPM Case Fans + 5,100 g. +175 AGI, +235 ATK, +135% AS, +205 Move Speed, +32% Crit (2.10x)."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_overdrive_rig"), TEXT("gloves_of_haste") };
		D.RecipeFee = 5100;
		D.Stats.Agi = 175.f; D.Stats.Atk = 235.f; D.Stats.AttackSpeed = 1.35f; D.Stats.MoveSpeed = 205.f; D.Stats.Crit = 0.32f; D.Stats.CritMult = 2.10f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_lightspeed_apex"), TEXT("Lightspeed 1000Hz Apex"), TEXT("LSP"), TEXT("tier5"), 5, 42000, TEXT("4ADE80"), TEXT("Tier-5 Omega AGI Build: Hyperion 720Hz Apex + RTX Flagship GPU + 6,700 g. +210 AGI, +430 ATK, +165% AS, +65% Crit (3.00x), +85 MS."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t4_hyperion_720hz"), TEXT("warriors_axe") };
		D.RecipeFee = 6700;
		D.Stats.Agi = 210.f; D.Stats.Atk = 430.f; D.Stats.AttackSpeed = 1.65f; D.Stats.Crit = 0.65f; D.Stats.CritMult = 3.00f; D.Stats.MoveSpeed = 85.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t5_chronos_overdrive"), TEXT("Chronos Overdrive Array"), TEXT("CHR"), TEXT("tier5"), 5, 40200, TEXT("2DD4BF"), TEXT("Tier-5 Omega AGI Build: NVMe Gen6 Phantom Rig + Speed Switch Keyboard + 7,400 g. +255 AGI, +335 ATK, +175% AS, +245 Move Speed, +44% Crit (2.45x)."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t4_nvme_phantom"), TEXT("blade_of_alacrity") };
		D.RecipeFee = 7400;
		D.Stats.Agi = 255.f; D.Stats.Atk = 335.f; D.Stats.AttackSpeed = 1.75f; D.Stats.MoveSpeed = 245.f; D.Stats.Crit = 0.44f; D.Stats.CritMult = 2.45f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_infinity_esports"), TEXT("Infinity Frame Esports"), TEXT("INF"), TEXT("tier6"), 6, 57800, TEXT("00FF88"), TEXT("Tier-6 Singularity AGI Flagship: Lightspeed 1000Hz Apex + Pro Esports Mouse + 10,800 g. +295 AGI, +610 ATK, +220% AS, +78% Crit (3.35x), +115 MS."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t5_lightspeed_apex"), TEXT("crimson_claws") };
		D.RecipeFee = 10800;
		D.Stats.Agi = 295.f; D.Stats.Atk = 610.f; D.Stats.AttackSpeed = 2.20f; D.Stats.Crit = 0.78f; D.Stats.CritMult = 3.35f; D.Stats.MoveSpeed = 115.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("pcworth_t6_tachyon_striker"), TEXT("Tachyon Zero-Latency"), TEXT("TCH"), TEXT("tier6"), 6, 54000, TEXT("00F5D4"), TEXT("Tier-6 Singularity AGI Flagship: Chronos Overdrive Array + Gen5 NVMe SSD + 10,600 g. +350 AGI, +470 ATK, +230% AS, +340 Move Speed, +58% Crit (2.75x)."), EKWHeroAttr::Agility);
		D.Components = { TEXT("pcworth_t5_chronos_overdrive"), TEXT("boots_of_speed") };
		D.RecipeFee = 10600;
		D.Stats.Agi = 350.f; D.Stats.Atk = 470.f; D.Stats.AttackSpeed = 2.30f; D.Stats.MoveSpeed = 340.f; D.Stats.Crit = 0.58f; D.Stats.CritMult = 2.75f;
		Items.Add(D);
	}

	// =========================================================================
	// INTELLIGENCE (INT) PC PARTS & WORKSTATIONS — CPUs, AI Chips, Supercomputers (+1.5 ATK/INT on INT heroes)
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
		FKWItemDef D = MakeItem(TEXT("town_portal_scroll"), TEXT("Recall Service Ticket"), TEXT("RCL"), TEXT("consumables"), 0, 400, TEXT("60A5FA"), TEXT("1 charge. Express RMA Recall: channel 2.5s to warp back to base PC Worth counter."));
		D.Charges = 1; D.ActiveId = TEXT("town_portal"); D.ActiveCooldown = 30.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("ward_cam"), TEXT("Observer Ward Cam"), TEXT("WRD"), TEXT("consumables"), 0, 300, TEXT("2DD4BF"), TEXT("2 charges. Place Ward: deploys a live cyber camera revealing high-ground & river Fog of War for 180s."));
		D.Charges = 2; D.ActiveId = TEXT("place_ward"); D.ActiveCooldown = 5.f;
		Items.Add(D);
	}

	// =========================================================================
	// SECRET-TIER BLACK-MARKET CYBER ITEMS (Unlocked ONLY inside Jungle Secret Shops!)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("secret_rtx_6090"), TEXT("Black-Market 6090 Prototype"), TEXT("609"), TEXT("secret"), 4, 14500, TEXT("F43F5E"), TEXT("Secret-Tier contraband GPU prototype. +195 ATK, +55% AS, +32% Crit (2.40x), +45 AGI."), EKWHeroAttr::Agility);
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

float UKWItemData::GetArchetypeMaxHpCap(EKWHeroAttr HeroAttr, int32 HeroLevel)
{
	const float L = (float)FMath::Clamp(HeroLevel, 1, 30);
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 2600.f + L * 95.f;   // Lv1: 2,695 -> Lv30: 5,450 (glass-cannon caster ceiling)
	case EKWHeroAttr::Agility:      return 3200.f + L * 125.f;  // Lv1: 3,325 -> Lv30: 6,950 (mobile carry ceiling)
	case EKWHeroAttr::Strength:     return 9000.f + L * 500.f;  // Lv1: 9,500 -> Lv30: 24,000 (true frontline tank)
	default:                        return 12000.f + L * 400.f;
	}
}

float UKWItemData::GetArchetypeMaxArmorCap(EKWHeroAttr HeroAttr, int32 HeroLevel)
{
	const float L = (float)FMath::Clamp(HeroLevel, 1, 30);
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 32.f + L * 1.2f;  // Lv1: 33 -> Lv30: 68
	case EKWHeroAttr::Agility:      return 52.f + L * 2.0f;  // Lv1: 54 -> Lv30: 112
	case EKWHeroAttr::Strength:     return 160.f + L * 4.0f; // Lv1: 164 -> Lv30: 280
	default:                        return 120.f + L * 3.0f;
	}
}

float UKWItemData::GetArchetypeMaxMrCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Intelligence: return 0.50f;
	case EKWHeroAttr::Agility:      return 0.55f;
	case EKWHeroAttr::Strength:     return 0.75f;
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
	default:                        return 0.85f;
	}
}

float UKWItemData::GetArchetypeMaxSpellAmpCap(EKWHeroAttr HeroAttr)
{
	switch (HeroAttr)
	{
	case EKWHeroAttr::Agility:  return 0.35f;
	case EKWHeroAttr::Strength: return 0.40f;
	default:                    return 3.50f;
	}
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
	case EKWHeroAttr::Intelligence: return 1.35f;
	case EKWHeroAttr::Strength:     return 1.60f;
	default:                        return 5.00f;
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
		return FString::Printf(TEXT("AGI Caps: HP %d · ARM %d · MR %d%% · Crit 85%% · Off-spec STR/INT: -10%% DMG/item"), HpCap, ArmCap, MrCap);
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
		TEXT("blade_of_alacrity"), TEXT("pcworth_esports_apex"), TEXT("warriors_axe"), TEXT("zephyr_butterfly"), TEXT("pcworth_overdrive_rig"),
		TEXT("blink_charm"),
		TEXT("pcworth_t4_hyperion_720hz"), TEXT("pcworth_t4_nvme_phantom"),
		TEXT("pcworth_t5_lightspeed_apex"), TEXT("pcworth_t5_chronos_overdrive"),
		TEXT("pcworth_t6_infinity_esports"), TEXT("pcworth_t6_tachyon_striker")
	};
	static const TArray<FName> AgiMarksman = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("blade_of_alacrity"), TEXT("warriors_axe"), TEXT("zephyr_butterfly"),
		TEXT("pcworth_overdrive_rig"), TEXT("crimson_claws"), TEXT("gloves_of_haste"), TEXT("phantom_demon_edge"), TEXT("pcworth_esports_apex"),
		TEXT("blink_charm"),
		TEXT("pcworth_t4_nvme_phantom"), TEXT("pcworth_t4_hyperion_720hz"),
		TEXT("pcworth_t5_chronos_overdrive"), TEXT("pcworth_t5_lightspeed_apex"),
		TEXT("pcworth_t6_tachyon_striker"), TEXT("pcworth_t6_infinity_esports")
	};
	static const TArray<FName> StrVanguard = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("champion_belt"), TEXT("titan_gauntlet"), TEXT("colossus_heart"),
		TEXT("stone_of_health"), TEXT("pcworth_juggernaut_rig"), TEXT("mithril_shield"), TEXT("warriors_axe"), TEXT("imperial_sword"), TEXT("pcworth_warlord_rig"),
		TEXT("pcworth_t4_behemoth_rack"), TEXT("pcworth_t4_liquid_titan"),
		TEXT("pcworth_t5_aegis_fortress"), TEXT("pcworth_t5_omega_warframe"),
		TEXT("pcworth_t6_singularity_monolith"), TEXT("pcworth_t6_sovereign_colossus")
	};
	static const TArray<FName> IntArchmage = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("staff_of_wizardry"), TEXT("chrono_gem"), TEXT("ethereal_scepter"),
		TEXT("mana_crystal"), TEXT("pcworth_quantum_cluster"), TEXT("arcane_codex"), TEXT("spellweaver_cloak"), TEXT("void_aegis_grimoire"), TEXT("pcworth_cyber_datacenter"),
		TEXT("pcworth_t4_tensor_superpod"), TEXT("pcworth_t4_zero_trust_core"),
		TEXT("pcworth_t5_neural_nexus"), TEXT("pcworth_t5_quantum_citadel"),
		TEXT("pcworth_t6_asi_mainframe"), TEXT("pcworth_t6_eternal_protocol")
	};
	if (ClassId == TEXT("aegis") || ClassId == TEXT("ignis"))
	{
		return StrVanguard;
	}
	if (ClassId == TEXT("seraphina") || ClassId == TEXT("vex") || ClassId == TEXT("freya") || ClassId == TEXT("volt"))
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
	static const TArray<FKWBuildGuideStage> StrStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("champion_belt"), TEXT("titan_gauntlet") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("colossus_heart"), TEXT("imperial_sword") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_juggernaut_rig"), TEXT("pcworth_warlord_rig") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_behemoth_rack"), TEXT("pcworth_t4_liquid_titan") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_aegis_fortress"), TEXT("pcworth_t5_omega_warframe") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_singularity_monolith"), TEXT("pcworth_t6_sovereign_colossus") } }
	};
	static const TArray<FKWBuildGuideStage> AgiStrikerStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("crimson_claws"), TEXT("gloves_of_haste") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("phantom_demon_edge"), TEXT("zephyr_butterfly") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_esports_apex"), TEXT("pcworth_overdrive_rig") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_hyperion_720hz"), TEXT("pcworth_t4_nvme_phantom") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_lightspeed_apex"), TEXT("pcworth_t5_chronos_overdrive") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_infinity_esports"), TEXT("pcworth_t6_tachyon_striker") } }
	};
	static const TArray<FKWBuildGuideStage> AgiMarksmanStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("blade_of_alacrity"), TEXT("warriors_axe") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("zephyr_butterfly"), TEXT("phantom_demon_edge") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_overdrive_rig"), TEXT("pcworth_esports_apex") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_nvme_phantom"), TEXT("pcworth_t4_hyperion_720hz") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_chronos_overdrive"), TEXT("pcworth_t5_lightspeed_apex") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_tachyon_striker"), TEXT("pcworth_t6_infinity_esports") } }
	};
	static const TArray<FKWBuildGuideStage> IntStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("staff_of_wizardry"), TEXT("chrono_gem") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("ethereal_scepter"), TEXT("void_aegis_grimoire") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_quantum_cluster"), TEXT("pcworth_cyber_datacenter") } },
		{ TEXT("STAGE 4  \u00B7  EXASCALE TIER 4 (T4)"), { TEXT("pcworth_t4_tensor_superpod"), TEXT("pcworth_t4_zero_trust_core") } },
		{ TEXT("STAGE 5  \u00B7  OMEGA TIER 5 (T5)"), { TEXT("pcworth_t5_neural_nexus"), TEXT("pcworth_t5_quantum_citadel") } },
		{ TEXT("STAGE 6  \u00B7  SINGULARITY ULTIMATE (T6)"), { TEXT("pcworth_t6_asi_mainframe"), TEXT("pcworth_t6_eternal_protocol") } }
	};

	if (ClassId == TEXT("aegis") || ClassId == TEXT("ignis"))
	{
		return StrStages;
	}
	if (ClassId == TEXT("seraphina") || ClassId == TEXT("vex") || ClassId == TEXT("freya") || ClassId == TEXT("volt"))
	{
		return IntStages;
	}
	if (ClassId == TEXT("nova"))
	{
		return AgiMarksmanStages;
	}
	return AgiStrikerStages;
}
