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

	// =========================================================================
	// CORE PC PARTS (Universal Hardware — Fits Every PC Build!)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("boots_of_speed"), TEXT("Gen5 NVMe SSD"), TEXT("SSD"), TEXT("basic"), 1, 3200, TEXT("38BDF8"), TEXT("Blazing PCIe 5.0 solid-state drive. +125 Move Speed."));
		D.Stats.MoveSpeed = 125.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("stone_of_health"), TEXT("1000W Gold PSU"), TEXT("PSU"), TEXT("basic"), 1, 3200, TEXT("22C55E"), TEXT("80+ Gold modular power supply unit. +1,100 Max HP, +18 HP/s Regen."));
		D.Stats.Hp = 1100.f; D.Stats.HpRegen = 18.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("mana_crystal"), TEXT("DDR5 RGB RAM Kit"), TEXT("RAM"), TEXT("basic"), 1, 3000, TEXT("3B82F6"), TEXT("Dual-channel 64GB high-frequency memory. +750 Max MP, +16 MP/s Regen."));
		D.Stats.Mp = 750.f; D.Stats.MpRegen = 16.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("warriors_axe"), TEXT("RTX Flagship GPU"), TEXT("GPU"), TEXT("basic"), 1, 5500, TEXT("EF4444"), TEXT("Triple-fan discrete flagship graphics card. +110 Attack Damage, +20% Attack Speed."));
		D.Stats.Atk = 110.f; D.Stats.AttackSpeed = 0.20f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("mithril_shield"), TEXT("M.2 Armor Heatsink"), TEXT("HSK"), TEXT("basic"), 1, 4500, TEXT("94A3B8"), TEXT("CNC-milled aluminum thermal armor plating. +26 Armor, +400 Max HP."));
		D.Stats.Armor = 26.f; D.Stats.Hp = 400.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("spellweaver_cloak"), TEXT("UPS Surge Protector"), TEXT("UPS"), TEXT("basic"), 1, 4500, TEXT("A855F7"), TEXT("Uninterruptible power & voltage regulator. +25% Magic Resistance, +650 Max HP."));
		D.Stats.MagicResist = 0.25f; D.Stats.Hp = 650.f;
		Items.Add(D);
	}
	{
		FKWItemDef D = MakeItem(TEXT("blink_charm"), TEXT("RAID Turbo Blink Drive"), TEXT("RTD"), TEXT("basic"), 1, 5500, TEXT("7EF4FF"), TEXT("Active (SSD Blink): instant teleport up to 14 m toward cursor (14s CD; disabled 3s after hero damage)."));
		D.ActiveId = TEXT("blink"); D.ActiveCooldown = 14.f;
		Items.Add(D);
	}

	// =========================================================================
	// PC WORTH STORE SUPPLIES (Snack Bar & Express Service Counter)
	// =========================================================================
	{
		FKWItemDef D = MakeItem(TEXT("greater_healing_potion"), TEXT("Thermal Paste Tube"), TEXT("PST"), TEXT("consumables"), 0, 500, TEXT("34D399"), TEXT("2 charges. Apply Paste: restores 500 HP instantly + 1,500 HP over 3s."));
		D.Charges = 2; D.ActiveId = TEXT("heal_potion"); D.ActiveCooldown = 3.f;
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

const TArray<FName>& UKWItemData::GetBotBuild(FName ClassId)
{
	// Balanced per-classification builds (STR / AGI / INT): each builds its signature Tier-1 attribute items and auto-forges
	// into Tier-2 classification capstones so all 3 archetypes scale evenly from early to late game.
	static const TArray<FName> AgiStriker = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("crimson_claws"), TEXT("gloves_of_haste"), TEXT("phantom_demon_edge"),
		TEXT("blade_of_alacrity"), TEXT("pcworth_esports_apex"), TEXT("warriors_axe"), TEXT("zephyr_butterfly"), TEXT("pcworth_overdrive_rig"), TEXT("blink_charm")
	};
	static const TArray<FName> AgiMarksman = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("blade_of_alacrity"), TEXT("warriors_axe"), TEXT("zephyr_butterfly"),
		TEXT("pcworth_overdrive_rig"), TEXT("crimson_claws"), TEXT("gloves_of_haste"), TEXT("phantom_demon_edge"), TEXT("pcworth_esports_apex"), TEXT("blink_charm")
	};
	static const TArray<FName> StrVanguard = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("champion_belt"), TEXT("titan_gauntlet"), TEXT("colossus_heart"),
		TEXT("stone_of_health"), TEXT("pcworth_juggernaut_rig"), TEXT("mithril_shield"), TEXT("warriors_axe"), TEXT("imperial_sword"), TEXT("pcworth_warlord_rig")
	};
	static const TArray<FName> IntArchmage = {
		TEXT("greater_healing_potion"), TEXT("boots_of_speed"), TEXT("staff_of_wizardry"), TEXT("chrono_gem"), TEXT("ethereal_scepter"),
		TEXT("mana_crystal"), TEXT("pcworth_quantum_cluster"), TEXT("arcane_codex"), TEXT("spellweaver_cloak"), TEXT("void_aegis_grimoire"), TEXT("pcworth_cyber_datacenter")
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
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_juggernaut_rig"), TEXT("pcworth_warlord_rig") } }
	};
	static const TArray<FKWBuildGuideStage> AgiStrikerStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("crimson_claws"), TEXT("gloves_of_haste") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("phantom_demon_edge"), TEXT("zephyr_butterfly") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_esports_apex"), TEXT("pcworth_overdrive_rig") } }
	};
	static const TArray<FKWBuildGuideStage> AgiMarksmanStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("blade_of_alacrity"), TEXT("warriors_axe") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("zephyr_butterfly"), TEXT("phantom_demon_edge") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_overdrive_rig"), TEXT("pcworth_esports_apex") } }
	};
	static const TArray<FKWBuildGuideStage> IntStages = {
		{ TEXT("STAGE 1  \u00B7  STARTER PARTS"), { TEXT("boots_of_speed"), TEXT("staff_of_wizardry"), TEXT("chrono_gem") } },
		{ TEXT("STAGE 2  \u00B7  MID-RANGE PC BUILD (T2)"), { TEXT("ethereal_scepter"), TEXT("void_aegis_grimoire") } },
		{ TEXT("STAGE 3  \u00B7  FLAGSHIP UPGRADE (T3)"), { TEXT("pcworth_quantum_cluster"), TEXT("pcworth_cyber_datacenter") } }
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
