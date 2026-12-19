#include "KWNewHeroes.h"
#include "KWHeroData.h"

namespace KWNewHeroes
{
	FString Pct(float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f)); }

	FString Num(float V)
	{
		return FMath::IsNearlyEqual(V, FMath::RoundToFloat(V), 0.01f) ? FString::FromInt(FMath::RoundToInt(V)) : FString::Printf(TEXT("%.1f"), V);
	}
}

// =====================================================================================================================
// Class rows
// =====================================================================================================================

namespace
{
	struct FClassRow
	{
		const TCHAR* Id; const TCHAR* Name; const TCHAR* Role; const TCHAR* Primary;
		float Range, HP, MP, ATK, Armor, MS, AtkCD, Crit, S, A, I, SG, AG, IG, HpR, MpR, Height;
		const TCHAR* Hex;
		EKWHeroPassive Passive; EKWWeaponStyle Weapon; EKWBuildRole Build;
		const TCHAR* Basic; const TCHAR* BasicFallback; const TCHAR* Sound; const TCHAR* CritSound;
		const TCHAR* WeaponName; const TCHAR* ArmorName;
	};

	const FClassRow ClassRows[] =
	{
		//  id                 name                      role                      prim        range  HP    MP   ATK Arm  MS     AtkCD  Crit   STR AGI INT  +S    +A    +I    HPr    MPr   H
		{ TEXT("reaper"),     TEXT("Kachi Reaper"),     TEXT("Blood Harvester"),  TEXT("STR"),  4.4f, 1560, 580, 90, 11, 6.1f,  0.74f, 0.14f, 38, 21, 20, 4.1f, 2.2f, 2.0f, 10.0f, 4.8f, 2.80f, TEXT("B91C1C"),
			EKWHeroPassive::BloodHarvest, EKWWeaponStyle::TwoHand, EKWBuildRole::Bruiser, TEXT("AM_Kachi_ScytheBasic"), TEXT("AM_Kachi_BrutusBasic"), TEXT("slash_hit"), TEXT("sword_hit"),
			TEXT("Crimson Scythe"), TEXT("Crimson Reaper Garb") },
		{ TEXT("vanguard"),   TEXT("Kachi Vanguard"),   TEXT("Reactor Brawler"),  TEXT("STR"),  3.6f, 1750, 560, 80, 14, 5.85f, 0.76f, 0.10f, 42, 18, 20, 4.5f, 1.8f, 2.0f, 11.6f, 4.6f, 2.88f, TEXT("F1F5F9"),
			EKWHeroPassive::ReactorCore, EKWWeaponStyle::Worn, EKWBuildRole::Tank, TEXT("AM_Kachi_MechBasic"), TEXT("AM_Kachi_TitanBasic"), TEXT("punch_2"), TEXT("thud_impact"),
			TEXT("Mech Fists"), TEXT("Titan Mech Plating") },
		{ TEXT("havoc"),      TEXT("Kachi Havoc"),      TEXT("Siege Cannoneer"),  TEXT("STR"),  9.5f, 1280, 620, 80, 9,  5.9f,  0.82f, 0.10f, 33, 20, 24, 3.4f, 2.0f, 2.4f, 8.0f,  5.4f, 2.80f, TEXT("84A332"),
			EKWHeroPassive::SiegeShells, EKWWeaponStyle::Gun, EKWBuildRole::Bruiser, TEXT("AM_Kachi_CannonBasic"), TEXT("AM_Kachi_GunAttack"), TEXT("explosion_1"), TEXT("explosion_1"),
			TEXT("Heavy Cannon"), TEXT("Siege Trooper Armor") },
		{ TEXT("azure"),      TEXT("Kachi Azure"),      TEXT("Royal Guardian"),   TEXT("STR"),  3.9f, 1700, 580, 76, 14, 5.8f,  0.76f, 0.08f, 40, 18, 21, 4.4f, 1.8f, 2.1f, 11.2f, 4.7f, 2.82f, TEXT("2563EB"),
			EKWHeroPassive::RoyalOath, EKWWeaponStyle::Default, EKWBuildRole::Tank, TEXT("AM_Kachi_KnightBasic"), TEXT("AM_Kachi_KatanaBasic"), TEXT("sword_hit"), TEXT("sword_clash"),
			TEXT("Azure Knight Sword"), TEXT("Royal Azure Plate") },
		{ TEXT("shogun"),     TEXT("Kachi Shogun"),     TEXT("Dragon Warlord"),   TEXT("STR"),  4.2f, 1480, 600, 88, 11, 6.15f, 0.72f, 0.15f, 37, 22, 22, 4.1f, 2.2f, 2.3f, 9.3f,  5.0f, 2.80f, TEXT("DC2626"),
			EKWHeroPassive::DragonSpirit, EKWWeaponStyle::TwoHand, EKWBuildRole::Bruiser, TEXT("AM_Kachi_OdachiBasic"), TEXT("AM_Kachi_GreatswordBasic"), TEXT("slash_hit"), TEXT("sword_hit"),
			TEXT("Dragon Odachi"), TEXT("Dragon Samurai Armor") },
		{ TEXT("sylvan"),     TEXT("Kachi Sylvan"),     TEXT("Forest Ranger"),    TEXT("AGI"), 11.5f, 1020, 540, 72, 5,  6.5f,  0.66f, 0.14f, 18, 36, 20, 1.9f, 4.0f, 2.0f, 5.0f,  4.6f, 2.62f, TEXT("22C55E"),
			EKWHeroPassive::HuntersRhythm, EKWWeaponStyle::Bow, EKWBuildRole::Marksman, TEXT("AM_Kachi_BowBasic"), TEXT("AM_Kachi_GunAttack"), TEXT("dodge_whoosh"), TEXT("knife_blade_hit"),
			TEXT("Emerald Longbow"), TEXT("Emerald Ranger Leathers") },
		{ TEXT("glacia"),     TEXT("Kachi Glacia"),     TEXT("Frost Hunter"),     TEXT("AGI"), 11.0f, 1040, 560, 72, 5,  6.45f, 0.68f, 0.14f, 19, 35, 21, 2.0f, 3.9f, 2.1f, 5.2f,  4.8f, 2.62f, TEXT("7DD3FC"),
			EKWHeroPassive::Frostbite, EKWWeaponStyle::Bow, EKWBuildRole::Marksman, TEXT("AM_Kachi_BowBasic"), TEXT("AM_Kachi_GunAttack"), TEXT("ice_beam"), TEXT("shattering_ice"),
			TEXT("Frost Bow"), TEXT("Frost Hunter Mantle") },
		{ TEXT("nightshade"), TEXT("Kachi Nightshade"), TEXT("Shadow Assassin"),  TEXT("AGI"),  3.4f, 1080, 520, 96, 6,  7.0f,  0.55f, 0.44f, 20, 43, 20, 2.1f, 4.9f, 1.9f, 5.5f,  4.5f, 2.58f, TEXT("7C3AED"),
			EKWHeroPassive::Ambush, EKWWeaponStyle::Twin, EKWBuildRole::Striker, TEXT("AM_Kachi_TwinBasic"), TEXT("AM_Kachi_KarambitBasic"), TEXT("knife_blade_hit"), TEXT("knife_blade_hit"),
			TEXT("Twin Night Blades"), TEXT("Nightshade Shroud") },
		{ TEXT("tigra"),      TEXT("Kachi Tigra"),      TEXT("Feral Striker"),    TEXT("AGI"),  3.3f, 1270, 530, 82, 8,  6.7f,  0.61f, 0.32f, 26, 34, 19, 2.8f, 3.9f, 1.9f, 6.8f,  4.4f, 2.66f, TEXT("F97316"),
			EKWHeroPassive::FeralWounds, EKWWeaponStyle::Worn, EKWBuildRole::Striker, TEXT("AM_Kachi_TigerBasic"), TEXT("AM_Kachi_ClawBasic"), TEXT("slash_hit"), TEXT("punch_2"),
			TEXT("Tiger Claws"), TEXT("Tiger Hide Wraps") },
		{ TEXT("maverick"),   TEXT("Kachi Maverick"),   TEXT("Gunslinger"),       TEXT("AGI"),  9.0f, 1100, 530, 74, 6,  6.6f,  0.62f, 0.20f, 20, 36, 20, 2.1f, 4.0f, 2.0f, 5.4f,  4.6f, 2.66f, TEXT("D4A017"),
			EKWHeroPassive::LuckyRound, EKWWeaponStyle::Gun, EKWBuildRole::Marksman, TEXT("AM_Kachi_PistolBasic"), TEXT("AM_Kachi_GunAttack"), TEXT("machine_gun"), TEXT("machine_gun"),
			TEXT("Twin Revolvers"), TEXT("Gunslinger Duster") },
		{ TEXT("pulsar"),     TEXT("Kachi Pulsar"),     TEXT("Plasma Scientist"), TEXT("INT"), 11.0f, 1060, 900, 62, 5,  6.2f,  0.74f, 0.08f, 16, 23, 43, 1.8f, 2.2f, 5.0f, 5.4f,  9.0f, 2.64f, TEXT("22D3EE"),
			EKWHeroPassive::IonCharge, EKWWeaponStyle::Gun, EKWBuildRole::Mage, TEXT("AM_Kachi_RifleBasic"), TEXT("AM_Kachi_GunAttack"), TEXT("laser_gun"), TEXT("laser_gun"),
			TEXT("Plasma Rifle"), TEXT("Plasma Lab Suit") },
		{ TEXT("stella"),     TEXT("Kachi Stella"),     TEXT("Star Mage"),        TEXT("INT"), 10.5f, 1080, 920, 60, 5,  6.2f,  0.74f, 0.08f, 17, 22, 42, 1.9f, 2.1f, 5.0f, 5.4f,  9.1f, 2.62f, TEXT("3B82F6"),
			EKWHeroPassive::Starlight, EKWWeaponStyle::Staff, EKWBuildRole::Mage, TEXT("AM_Kachi_WandBasic"), TEXT("AM_Kachi_GrimoireBasic"), TEXT("magi_sound"), TEXT("magi_sound"),
			TEXT("Star Wand"), TEXT("Arcane Star Robe") },
		{ TEXT("ember"),      TEXT("Kachi Ember"),      TEXT("Flame Witch"),      TEXT("INT"), 10.0f, 1080, 890, 66, 5,  6.25f, 0.72f, 0.10f, 17, 22, 43, 1.9f, 2.1f, 5.1f, 5.4f,  8.9f, 2.62f, TEXT("FB923C"),
			EKWHeroPassive::Kindle, EKWWeaponStyle::Staff, EKWBuildRole::Mage, TEXT("AM_Kachi_WandBasic"), TEXT("AM_Kachi_GrimoireBasic"), TEXT("explosion_1"), TEXT("explosion_1"),
			TEXT("Ember Staff"), TEXT("Ember Witch Robe") },
		{ TEXT("jade"),       TEXT("Kachi Jade"),       TEXT("Spirit Healer"),    TEXT("INT"),  9.5f, 1140, 880, 46, 6,  6.25f, 0.74f, 0.08f, 19, 21, 41, 2.1f, 2.0f, 4.8f, 6.4f,  8.9f, 2.60f, TEXT("10B981"),
			EKWHeroPassive::SpiritBond, EKWWeaponStyle::Staff, EKWBuildRole::Support, TEXT("AM_Kachi_SpiritBasic"), TEXT("AM_Kachi_StaffBasic"), TEXT("magi_sound"), TEXT("magi_sound"),
			TEXT("Jade Orb Staff"), TEXT("Jade Spirit Vestments") },
		{ TEXT("raven"),      TEXT("Kachi Raven"),      TEXT("Raven Shaman"),     TEXT("INT"),  4.6f, 1360, 820, 72, 10, 6.35f, 0.70f, 0.12f, 24, 22, 38, 2.9f, 2.1f, 4.4f, 7.6f,  7.6f, 2.68f, TEXT("A78BFA"),
			EKWHeroPassive::RavenCurse, EKWWeaponStyle::TwoHand, EKWBuildRole::Mage, TEXT("AM_Kachi_SpearBasic"), TEXT("AM_Kachi_BrutusBasic"), TEXT("slash_hit"), TEXT("sword_hit"),
			TEXT("Raven Spear"), TEXT("Raven Feather Regalia") },
	};

	void DescribePassive(EKWHeroPassive P, FString& Name, FString& Text)
	{
		using namespace KWPassive;
		using KWNewHeroes::Pct;
		using KWNewHeroes::Num;
		switch (P)
		{
		case EKWHeroPassive::BloodHarvest:
			Name = TEXT("Blood Harvest");
			Text = FString::Printf(TEXT("Attacks and skill hits on heroes heal %s of the damage dealt, %s while below %s health."), *Pct(BloodHarvestPct), *Pct(BloodHarvestLowPct), *Pct(BloodHarvestLowHp));
			break;
		case EKWHeroPassive::ReactorCore:
			Name = TEXT("Reactor Core");
			Text = FString::Printf(TEXT("Every %dth hit taken releases a shield of %s max health for %ss (%ss cooldown)."), ReactorHits, *Pct(ReactorShieldPct), *Num(ReactorShieldSeconds), *Num(ReactorCooldown));
			break;
		case EKWHeroPassive::SiegeShells:
			Name = TEXT("Siege Shells");
			Text = FString::Printf(TEXT("Basic attacks splash %s attack damage to enemies within %sm of the target. +%s damage to structures."), *Pct(SiegeSplashPct), *Num(SiegeSplashRadius), *Pct(SiegeStructurePct));
			break;
		case EKWHeroPassive::RoyalOath:
			Name = TEXT("Royal Oath");
			Text = FString::Printf(TEXT("Allied heroes within %sm get +%s armor."), *Num(RoyalOathRadius), *Num(RoyalOathArmor));
			break;
		case EKWHeroPassive::DragonSpirit:
			Name = TEXT("Dragon Spirit");
			Text = FString::Printf(TEXT("Each kill or assist gives +%s damage, up to +%s. Lost on death."), *Pct(DragonPerStack), *Pct(DragonPerStack * DragonMaxStacks));
			break;
		case EKWHeroPassive::HuntersRhythm:
			Name = TEXT("Hunter's Rhythm");
			Text = FString::Printf(TEXT("Each basic attack gives +%s attack speed for %ss, up to %d times."), *Pct(RhythmPerStack), *Num(RhythmSeconds), RhythmMaxStacks);
			break;
		case EKWHeroPassive::Frostbite:
			Name = TEXT("Frostbite");
			Text = FString::Printf(TEXT("Basic attacks slow by %s for %ss. Every %dth one on the same hero freezes it for %ss (%ss cooldown per hero)."), *Pct(FrostSlowPct), *Num(FrostSlowSeconds), FrostHits, *Num(FrostFreezeSeconds), *Num(FrostFreezeCooldown));
			break;
		case EKWHeroPassive::Ambush:
			Name = TEXT("Ambush");
			Text = FString::Printf(TEXT("After %ss without dealing damage, the first hit on a hero deals +%s damage."), *Num(AmbushSeconds), *Pct(AmbushBonus));
			break;
		case EKWHeroPassive::FeralWounds:
			Name = TEXT("Feral Wounds");
			Text = FString::Printf(TEXT("Every %drd basic attack bleeds the target for %s attack damage over %ss."), FeralHits, *Pct(FeralBleedPct), *Num(FeralBleedSeconds));
			break;
		case EKWHeroPassive::LuckyRound:
			Name = TEXT("Lucky Round");
			Text = FString::Printf(TEXT("Every %dth basic attack always crits."), LuckyHits);
			break;
		case EKWHeroPassive::IonCharge:
			Name = TEXT("Ion Charge");
			Text = FString::Printf(TEXT("Each skill cast adds a charge. At %d charges the next damaging skill uses them up and deals +%s damage."), IonCharges, *Pct(IonBonus));
			break;
		case EKWHeroPassive::Starlight:
			Name = TEXT("Starlight");
			Text = FString::Printf(TEXT("Skills that hit %d or more enemies give back %s of their mana and %ss of their cooldown."), StarlightEnemies, *Pct(StarlightManaPct), *Num(StarlightCooldown));
			break;
		case EKWHeroPassive::Kindle:
			Name = TEXT("Kindle");
			Text = FString::Printf(TEXT("Skill hits burn for %s of their damage over %ss. Hits on burning enemies deal +%s damage."), *Pct(KindleBurnPct), *Num(KindleSeconds), *Pct(KindleBonus));
			break;
		case EKWHeroPassive::SpiritBond:
			Name = TEXT("Spirit Bond");
			Text = FString::Printf(TEXT("Skill heals on an ally also give it %s of the heal as a shield for %ss."), *Pct(SpiritBondShieldPct), *Num(SpiritBondSeconds));
			break;
		case EKWHeroPassive::RavenCurse:
			Name = TEXT("Raven Curse");
			Text = FString::Printf(TEXT("Basic attacks add %s of intelligence as magical damage and take %d magic resistance, up to %d, for %ss."), *Pct(RavenIntPct),
				FMath::RoundToInt(RavenShredPerHit * 100.f), FMath::RoundToInt(RavenShredMax * 100.f), *Num(RavenSeconds));
			break;
		default: break;
		}
	}
}

void KWNewHeroes::AddClasses(TArray<FKWHeroClassDef>& Classes)
{
	for (const FClassRow& R : ClassRows)
	{
		FKWHeroClassDef D;
		D.Id = R.Id;
		D.DisplayName = FText::FromString(R.Name);
		D.Role = FText::FromString(R.Role);
		D.PrimaryAttribute = R.Primary;
		D.Classification = UKWHeroData::AttrFromName(FName(R.Primary));
		D.AttackRange = R.Range;
		D.BaseHP = R.HP; D.BaseMP = R.MP; D.BaseATK = R.ATK; D.BaseArmor = R.Armor; D.MoveSpeed = R.MS; D.AttackCD = R.AtkCD; D.Crit = R.Crit;
		D.Str = R.S; D.Agi = R.A; D.Int = R.I; D.StrGain = R.SG; D.AgiGain = R.AG; D.IntGain = R.IG;
		D.HpRegen = R.HpR; D.MpRegen = R.MpR; D.Height = R.Height;
		D.Color = KWColors::Hex(R.Hex);
		D.Passive = R.Passive;
		D.WeaponStyle = R.Weapon;
		D.TwoHandSpacing = R.Passive == EKWHeroPassive::BloodHarvest ? 28.f : R.Passive == EKWHeroPassive::DragonSpirit ? 16.f : 0.f; // raven: the clips hold the left hand in front, where the solver cannot put it
		D.BuildRole = R.Build;
		D.bSupport = R.Build == EKWBuildRole::Support;
		D.BasicMontage = R.Basic;
		D.BasicMontageFallback = R.BasicFallback;
		D.BasicSound = R.Sound;
		D.BasicCritSound = R.CritSound;
		D.WeaponName = FText::FromString(R.WeaponName);
		D.ArmorName = FText::FromString(R.ArmorName);
		FString Name, Text;
		DescribePassive(R.Passive, Name, Text);
		D.PassiveName = FText::FromString(Name);
		D.PassiveText = FText::FromString(Text);
		Classes.Add(MoveTemp(D));
	}
}

// =====================================================================================================================
// Skill builder
// =====================================================================================================================

KWNewHeroes::FSkill::FSkill(EKWSkillSlot Slot, const TCHAR* Id, const TCHAR* Name, EKWSkillShape Shape, EKWDamageType Type, const TCHAR* Element, const TCHAR* Audio,
	float Mana, float Cd, float Range, float Radius, float Base, float PerRank)
{
	S.Slot = Slot; S.Id = Id; S.DisplayName = FText::FromString(Name); S.Shape = Shape; S.DamageType = Type; S.Element = Element; S.AudioArchetype = Audio;
	S.Mana = Mana; S.Cooldown = Cd; S.Range = Range; S.Radius = Radius; S.BaseDamage = Base; S.DamagePerRank = PerRank;
	S.RankGates.Reset();
	const bool bUlt = Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F;
	S.UnlockLevel = Slot == EKWSkillSlot::D ? 3 : Slot == EKWSkillSlot::R ? 6 : Slot == EKWSkillSlot::F ? 10 : 1;
	S.MaxRank = Slot == EKWSkillSlot::D ? 5 : Slot == EKWSkillSlot::R ? 4 : Slot == EKWSkillSlot::F ? 3 : 6;
	S.AnimArchetype = bUlt ? TEXT("PowerSmash") : TEXT("PunchCombo");
	S.MontageRate = bUlt ? 1.15f : 1.25f;
	if (Slot == EKWSkillSlot::F)
	{
		S.AwakeningDuration = 14.f;
		S.LimitBreakBonusPct = 0.30f;
	}
}

KWNewHeroes::FSkill& KWNewHeroes::FSkill::Fx(const TCHAR* System, EKWVfxAnchor At, float Scale, float RadiusScale, const TCHAR* Hex, float Duration)
{
	FKWSkillVfxLayer& L = S.VfxLayers.AddDefaulted_GetRef();
	L.System = System; L.Anchor = At; L.Scale = Scale; L.RadiusScale = RadiusScale; L.Duration = Duration;
	L.Color = Hex ? KWColors::Hex(Hex) : FLinearColor(-1.f, 0.f, 0.f); // AddKit fills in the hero colour
	return *this;
}

namespace
{
	FString DescribeSkill(const FKWSkillDef& S)
	{
		using KWNewHeroes::Pct;
		using KWNewHeroes::Num;
		const bool bDamage = S.BaseDamage > 0.f;
		const FString Damage = !bDamage ? FString() : FString::Printf(TEXT(" for %s damage"),
			S.DamageType == EKWDamageType::Magical ? TEXT("Magical") : S.DamageType == EKWDamageType::Pure ? TEXT("Pure") : TEXT("Physical"));
		const FString R = Num(FMath::Max(3.f, S.Radius)), Dash = Num(S.DashDist);
		TArray<FString> Lines;

		FString Lead;
		switch (S.Shape)
		{
		case EKWSkillShape::LineShot:
			Lead = FString::Printf(TEXT("Shoots through every enemy in a %sm long, %sm wide line"), *Num(S.Range), *Num(S.Radius * 2.f));
			break;
		case EKWSkillShape::DashCorridor:
			if (S.MoveMode == EKWSkillMove::Blink) Lead = FString::Printf(TEXT("Blinks %sm toward the cursor"), *Dash);
			else if (S.MoveMode == EKWSkillMove::DashBack) Lead = bDamage
				? FString::Printf(TEXT("Hits enemies within %sm and jumps %sm away from the cursor"), *R, *Dash)
				: FString::Printf(TEXT("Jumps %sm away from the cursor"), *Dash);
			else Lead = bDamage ? FString::Printf(TEXT("Dashes %sm and hits every enemy on the way"), *Dash) : FString::Printf(TEXT("Dashes %sm toward the cursor"), *Dash);
			break;
		case EKWSkillShape::SelfCircle:
			if (bDamage) Lead = FString::Printf(TEXT("Hits all enemies within %sm"), *R);
			break;
		case EKWSkillShape::SkyStrike:
			Lead = S.DashDist > 0.f ? FString::Printf(TEXT("Leaps up to %sm and strikes a %sm zone after 0.36s"), *Dash, *R)
				: FString::Printf(TEXT("Strikes a %sm zone up to %sm away after 0.36s"), *R, *Num(S.Range));
			break;
		default:
			Lead = S.DashDist > 0.f ? FString::Printf(TEXT("Leaps up to %sm and hits a %sm zone"), *Dash, *R)
				: FString::Printf(TEXT("Hits a %sm zone up to %sm away"), *R, *Num(S.Range));
			break;
		}
		if (!Lead.IsEmpty())
		{
			Lines.Add(Lead + Damage);
		}

		TArray<FString> Enemy;
		if (S.PullStrength > 0.f) Enemy.Add(FString::Printf(TEXT("pulled %sm in"), *Num(S.PullStrength)));
		if (S.Knockback > 0.f) Enemy.Add(FString::Printf(TEXT("knocked back %sm"), *Num(S.Knockback)));
		if (S.Stun > 0.f) Enemy.Add(FString::Printf(TEXT("stunned for %ss"), *Num(S.Stun)));
		if (S.SlowPct > 0.f) Enemy.Add(FString::Printf(TEXT("slowed by %s for %ss"), *Pct(S.SlowPct), *Num(S.SlowSeconds)));
		if (Enemy.Num() > 0)
		{
			Lines.Add(TEXT("Enemies hit are ") + FString::Join(Enemy, TEXT(", ")));
		}
		if (S.DotKind != EKWDotKind::None)
		{
			Lines.Add(FString::Printf(TEXT("%s for another %s of the damage over %ss"), S.DotKind == EKWDotKind::Burn ? TEXT("Burns") : S.DotKind == EKWDotKind::Bleed ? TEXT("Bleeds") : TEXT("Poisons"),
				*Pct(S.DotPct), *Num(S.DotSeconds)));
		}
		if (S.ExecuteBonusPct > 0.f) Lines.Add(FString::Printf(TEXT("+%s damage to targets below %s health"), *Pct(S.ExecuteBonusPct), *Pct(S.ExecuteHpPct)));
		if (S.ControlledBonusPct > 0.f) Lines.Add(FString::Printf(TEXT("+%s damage to slowed or stunned targets"), *Pct(S.ControlledBonusPct)));
		if (S.MarkHits > 0) Lines.Add(FString::Printf(TEXT("Marks them: the next %d hero hits within %ss deal +%s damage"), S.MarkHits, *Num(S.MarkSeconds), *Pct(S.MarkPct)));
		if (S.ResistShred > 0.f) Lines.Add(FString::Printf(TEXT("Takes %d magic resistance for %ss"), FMath::RoundToInt(S.ResistShred * 100.f), *Num(S.ResistShredSeconds)));
		if (S.HealPerHeroHit > 0.f) Lines.Add(TEXT("Heals you for each hero hit"));
		if (S.HealPctOfDamage > 0.f) Lines.Add(FString::Printf(TEXT("Heals you for %s of the damage dealt to heroes (a third of that on other units)"), *Pct(S.HealPctOfDamage)));

		auto Who = [&S](EKWAllyScope Scope) -> FString
		{
			switch (Scope)
			{
			case EKWAllyScope::SelfAndNearby: return FString::Printf(TEXT("you and allies within %sm"), *Num(S.AllyRadius));
			case EKWAllyScope::Lowest: return FString::Printf(TEXT("the lowest-health hero of your team within %sm (you included)"), *Num(S.AllyRadius));
			case EKWAllyScope::SelfAndLowest: return FString::Printf(TEXT("you and the lowest-health ally within %sm"), *Num(S.AllyRadius));
			default: return TEXT("you");
			}
		};
		if (S.HealAmount > 0.f) Lines.Add(TEXT("Heals ") + Who(S.HealScope));
		if (S.ShieldAmount > 0.f) Lines.Add(FString::Printf(TEXT("Shields %s for 6.5s"), *Who(S.ShieldScope)));
		if (S.TeamDefenseBonus > 0.f)
		{
			Lines.Add(FString::Printf(TEXT("You and allies within %sm get +%d armor and +%d%% magic resistance for %ss"), *Num(S.AllyRadius), FMath::RoundToInt(S.TeamDefenseBonus),
				FMath::RoundToInt(FMath::Min(30.f, S.TeamDefenseBonus * 0.5f)), *Num(S.TeamDefenseDuration)));
		}
		if (S.bGrantsOverdrive) Lines.Add(TEXT("Overdrive for 5.5s (+35% attack speed, +1.2 m/s)"));
		if (S.BurnAmpPct > 0.f) Lines.Add(FString::Printf(TEXT("Your burns deal +%s damage for %ss"), *Pct(S.BurnAmpPct), *Num(S.BurnAmpSeconds)));
		if (S.AttackSpeedPct > 0.f) Lines.Add(FString::Printf(TEXT("+%s attack speed for %ss"), *Pct(S.AttackSpeedPct), *Num(S.AttackSpeedSeconds)));
		if (S.MoveSpeedPct > 0.f)
		{
			const FString Team = S.bMoveSpeedAllies ? FString::Printf(TEXT("You and allies within %sm get "), *Num(S.AllyRadius)) : FString();
			Lines.Add(FString::Printf(TEXT("%s+%s movement speed for %ss"), *Team, *Pct(S.MoveSpeedPct), *Num(S.MoveSpeedSeconds)));
		}
		if (S.StunImmuneSeconds > 0.f) Lines.Add(FString::Printf(TEXT("Immune to stuns for %ss"), *Num(S.StunImmuneSeconds)));
		if (S.ForcedCrits > 0) Lines.Add(FString::Printf(TEXT("The next %d basic attacks always crit"), S.ForcedCrits));
		if (S.KillRefundPct > 0.f) Lines.Add(FString::Printf(TEXT("Killing a hero gives back %s of the cooldown"), *Pct(S.KillRefundPct)));
		if (S.AwakeningDuration > 0.f) Lines.Add(FString::Printf(TEXT("Awakens you (+25%% all stats) for %ss and gives +%s Limit Break"), *Num(S.AwakeningDuration), *Pct(S.LimitBreakBonusPct)));
		return FString::Join(Lines, TEXT(". ")) + TEXT(".");
	}
}

void KWNewHeroes::AddKit(TMap<FName, TArray<FKWSkillDef>>& Kits, const TCHAR* Id, const TCHAR* Hex, std::initializer_list<FClip> Clips, std::initializer_list<FSkill> Skills)
{
	check(Clips.size() == 6 && Skills.size() == 6);
	TArray<FKWSkillDef>& Kit = Kits.Add(FName(Id));
	const FLinearColor Color = KWColors::Hex(Hex);
	const FClip* Clip = Clips.begin();
	for (const FSkill& In : Skills)
	{
		FKWSkillDef S = In.S;
		S.VfxColor = Color;
		for (FKWSkillVfxLayer& L : S.VfxLayers)
		{
			if (L.Color.R < 0.f) L.Color = Color;
		}
		if (S.VfxLayers.Num() > 0)
		{
			S.Vfx = S.VfxLayers[0].System;
		}
		S.Montage = FName(*(FString(TEXT("AM_Kachi_")) + Clip->Name));
		S.MontageFallback = FName(*(FString(TEXT("AM_Kachi_")) + Clip->Fallback));
		S.MontageFallbackSection = Clip->FallbackSection ? FName(Clip->FallbackSection) : FName();
		++Clip;
		S.Description = FText::FromString(DescribeSkill(S));
		Kit.Add(MoveTemp(S));
	}
}
