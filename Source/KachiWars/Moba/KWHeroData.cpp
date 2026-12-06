#include "KWHeroData.h"
#include "KachiWars.h"
#include "Engine/DataTable.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	FKWHeroClassDef MakeClass(const TCHAR* Id, const TCHAR* Name, const TCHAR* Role, const TCHAR* Primary, float Range,
		float HP, float MP, float ATK, float Armor, float MS, float AtkCD, float Crit,
		float S, float A, float I, float SG, float AG, float IG, float HpR, float MpR, float Height, const TCHAR* Hex)
	{
		FKWHeroClassDef D;
		D.Id = Id;
		D.DisplayName = FText::FromString(Name);
		D.Role = FText::FromString(Role);
		D.PrimaryAttribute = Primary;
		D.Classification = UKWHeroData::AttrFromName(FName(Primary));
		D.AttackRange = Range;
		D.BaseHP = HP; D.BaseMP = MP; D.BaseATK = ATK; D.BaseArmor = Armor; D.MoveSpeed = MS; D.AttackCD = AtkCD; D.Crit = Crit;
		D.Str = S; D.Agi = A; D.Int = I; D.StrGain = SG; D.AgiGain = AG; D.IntGain = IG;
		D.HpRegen = HpR; D.MpRegen = MpR; D.Height = Height;
		D.Color = KWColors::Hex(Hex);
		return D;
	}

	FKWSkillDef MakeSkill(EKWSkillSlot Slot, const TCHAR* Id, const TCHAR* Name, EKWSkillShape Shape, EKWDamageType Type, const TCHAR* Element,
		float Mana, float Cd, float Range, float Radius, float Base, float PerRank, const TCHAR* Anim, const TCHAR* Vfx, const TCHAR* ColorHex)
	{
		FKWSkillDef S;
		S.Slot = Slot; S.Id = Id; S.DisplayName = FText::FromString(Name); S.Shape = Shape; S.DamageType = Type; S.Element = Element;
		S.Mana = Mana; S.Cooldown = Cd; S.Range = Range; S.Radius = Radius; S.BaseDamage = Base; S.DamagePerRank = PerRank;
		S.AnimArchetype = Anim; S.Vfx = Vfx; S.VfxColor = KWColors::Hex(ColorHex);
		switch (Slot)
		{
		case EKWSkillSlot::D: S.UnlockLevel = 3; S.MaxRank = 5; S.RankGates.Reset(); S.Montage = TEXT("AM_Kachi_D"); break;
		case EKWSkillSlot::R: S.UnlockLevel = 6; S.MaxRank = 4; S.RankGates.Reset(); S.Montage = TEXT("AM_Kachi_R"); break;
		case EKWSkillSlot::F: S.UnlockLevel = 10; S.MaxRank = 3; S.RankGates.Reset(); S.Montage = TEXT("AM_Kachi_F"); break;
		default:
			S.UnlockLevel = 1; S.MaxRank = 6; S.RankGates.Reset();
			S.Montage = Slot == EKWSkillSlot::Q ? TEXT("AM_Kachi_Q") : Slot == EKWSkillSlot::W ? TEXT("AM_Kachi_W") : TEXT("AM_Kachi_E");
			break;
		}
		return S;
	}
}

FLinearColor KWColors::Hex(const TCHAR* InHex)
{
	return FLinearColor(FColor::FromHex(InHex));
}

FLinearColor KWTeam::Color(uint8 Team)
{
	static const FLinearColor RedC = KWColors::Hex(TEXT("CF151A"));
	static const FLinearColor BlueC = KWColors::Hex(TEXT("1D8FE1"));
	static const FLinearColor NeutralC = KWColors::Hex(TEXT("FFC83D"));
	return Team == Red ? RedC : Team == Blue ? BlueC : NeutralC;
}

FString KWTeam::Name(uint8 Team)
{
	return Team == Red ? TEXT("Red") : Team == Blue ? TEXT("Blue") : TEXT("Neutral");
}

const TArray<FKWHeroClassDef>& UKWHeroData::GetClasses()
{
	static TArray<FKWHeroClassDef> Classes;
	if (Classes.Num() == 0)
	{
		//                    id            name                                         role           prim   range  HP    MP   ATK  Arm  MS    AtkCD Crit  STR AGI INT  +S   +A   +I   HPr  MPr  H     colour
		Classes.Add(MakeClass(TEXT("kachi"), TEXT("Kachi Blaze"), TEXT("Martial Striker"), TEXT("AGI"), 3.4f, 1280, 540, 82, 8, 6.6f, 0.62f, 0.14f, 26, 34, 20, 2.8f, 3.9f, 2.0f, 6.8f, 4.4f, 2.66f, TEXT("CF151A")));
		Classes.Add(MakeClass(TEXT("ryuji"), TEXT("Kachi Kurogane"), TEXT("Cyber Blade Duelist"), TEXT("AGI"), 3.9f, 1180, 520, 92, 7, 6.75f, 0.58f, 0.22f, 23, 38, 19, 2.4f, 4.3f, 1.8f, 5.8f, 4.2f, 2.66f, TEXT("E11D48")));
		Classes.Add(MakeClass(TEXT("aegis"), TEXT("Kachi Aegis"), TEXT("Iron Vanguard"), TEXT("STR"), 3.6f, 1860, 560, 74, 16, 5.75f, 0.78f, 0.08f, 40, 17, 21, 4.8f, 1.7f, 2.1f, 11.5f, 4.5f, 2.82f, TEXT("0C304A")));
		Classes.Add(MakeClass(TEXT("seraphina"), TEXT("Kachi Seraphina"), TEXT("Prism Radiant Cleric"), TEXT("INT"), 9.5f, 1120, 860, 64, 6, 6.25f, 0.72f, 0.08f, 18, 21, 41, 2.0f, 2.0f, 4.8f, 6.4f, 8.8f, 2.58f, TEXT("FBBF24")));
		Classes.Add(MakeClass(TEXT("vex"), TEXT("Kachi Chronos"), TEXT("Astral Archmage"), TEXT("INT"), 10.5f, 1050, 920, 68, 5, 6.2f, 0.70f, 0.10f, 16, 22, 44, 1.8f, 2.1f, 5.2f, 5.2f, 9.2f, 2.64f, TEXT("8B5CF6")));
		Classes.Add(MakeClass(TEXT("nova"), TEXT("Kachi Nova"), TEXT("Orbital Rail Sniper"), TEXT("AGI"), 11.5f, 1020, 540, 96, 5, 6.55f, 0.56f, 0.25f, 18, 42, 20, 1.9f, 4.8f, 2.0f, 5.0f, 4.6f, 2.62f, TEXT("1D8FE1")));
		Classes.Add(MakeClass(TEXT("kage"), TEXT("Kachi Viper"), TEXT("Abyssal Phantom"), TEXT("AGI"), 3.5f, 1080, 510, 98, 6, 7.05f, 0.54f, 0.28f, 20, 44, 20, 2.1f, 5.0f, 1.9f, 5.5f, 4.5f, 2.58f, TEXT("9333EA")));
		Classes.Add(MakeClass(TEXT("freya"), TEXT("Kachi Frost"), TEXT("Glacier Warden"), TEXT("INT"), 9.0f, 1180, 840, 70, 8, 6.25f, 0.68f, 0.10f, 20, 22, 40, 2.3f, 2.2f, 4.6f, 6.2f, 8.2f, 2.64f, TEXT("06B6D4")));
		Classes.Add(MakeClass(TEXT("ignis"), TEXT("Kachi Ignis"), TEXT("Inferno Warlord"), TEXT("STR"), 4.2f, 1580, 620, 88, 12, 6.1f, 0.72f, 0.14f, 37, 20, 26, 4.4f, 2.0f, 2.8f, 9.2f, 5.4f, 2.82f, TEXT("F97316")));
		Classes.Add(MakeClass(TEXT("volt"), TEXT("Kachi Volt"), TEXT("Cyber Orbital Tactician"), TEXT("INT"), 10.0f, 1150, 880, 72, 7, 6.35f, 0.66f, 0.12f, 19, 25, 42, 2.1f, 2.5f, 4.9f, 6.0f, 8.6f, 2.66f, TEXT("00E5FF")));
	}
	return Classes;
}

FKWHeroClassDef UKWHeroData::GetClassDef(FName ClassId)
{
	for (const FKWHeroClassDef& D : GetClasses())
	{
		if (D.Id == ClassId)
		{
			return D;
		}
	}
	return GetClasses()[0];
}

EKWHeroAttr UKWHeroData::AttrFromName(FName AttrName)
{
	if (AttrName == TEXT("STR") || AttrName == TEXT("Strength")) return EKWHeroAttr::Strength;
	if (AttrName == TEXT("INT") || AttrName == TEXT("Intelligence")) return EKWHeroAttr::Intelligence;
	if (AttrName == TEXT("AGI") || AttrName == TEXT("Agility")) return EKWHeroAttr::Agility;
	return EKWHeroAttr::None;
}

FString UKWHeroData::GetAttrShort(EKWHeroAttr Attr)
{
	switch (Attr)
	{
	case EKWHeroAttr::Strength: return TEXT("STR");
	case EKWHeroAttr::Agility: return TEXT("AGI");
	case EKWHeroAttr::Intelligence: return TEXT("INT");
	default: return TEXT("ALL");
	}
}

FString UKWHeroData::GetAttrFullName(EKWHeroAttr Attr)
{
	switch (Attr)
	{
	case EKWHeroAttr::Strength: return TEXT("STRENGTH");
	case EKWHeroAttr::Agility: return TEXT("AGILITY");
	case EKWHeroAttr::Intelligence: return TEXT("INTELLIGENCE");
	default: return TEXT("UNIVERSAL");
	}
}

FLinearColor UKWHeroData::GetAttrColor(EKWHeroAttr Attr)
{
	switch (Attr)
	{
	case EKWHeroAttr::Strength: return KWColors::Hex(TEXT("FF5A36"));
	case EKWHeroAttr::Agility: return KWColors::Hex(TEXT("22C55E"));
	case EKWHeroAttr::Intelligence: return KWColors::Hex(TEXT("38BDF8"));
	default: return KWColors::Hex(TEXT("FFC83D"));
	}
}

FString UKWHeroData::GetAttrBonusSummary(EKWHeroAttr Attr)
{
	switch (Attr)
	{
	case EKWHeroAttr::Strength: return TEXT("STR: +1.5 ATK (Primary) · +22 HP · +0.18 HP/s · +0.12% Tenacity");
	case EKWHeroAttr::Agility: return TEXT("AGI: +1.5 ATK (Primary) · +1.2% AS · +0.25 ARM · +0.08% Crit");
	case EKWHeroAttr::Intelligence: return TEXT("INT: +1.5 ATK (Primary) · +15 MP · +0.14 MP/s · +0.20% Spell Amp · +0.06% MR");
	default: return TEXT("All attributes scale hero survivability, speed, and spell power");
	}
}

const TArray<FKWSkillDef>& UKWHeroData::GetKachiBlazeSkills()
{
	static TArray<FKWSkillDef> Skills;
	if (Skills.Num() == 0)
	{
		using S = EKWSkillSlot;
		using Sh = EKWSkillShape;
		using T = EKWDamageType;
		// Q Fastest Fist — dash corridor (spec: ground-target, dashDist 5)
		FKWSkillDef Q = MakeSkill(S::Q, TEXT("fastest_fist"), TEXT("Fastest Fist"), Sh::DashCorridor, T::Physical, TEXT("kinetic"), 75, 6.0f, 9.5f, 4.4f, 225, 92, TEXT("PunchCombo"), TEXT("NS_FistFlurry"), TEXT("FF5A5F"));
		Q.DashDist = 5.f; Q.AudioArchetype = TEXT("fist_flurry");
		// W Wind Cyclone — pull (dashDist 4.5, knockback 3, pullStrength 2.2)
		FKWSkillDef W = MakeSkill(S::W, TEXT("wind_cyclone"), TEXT("Wind Cyclone"), Sh::GroundCircle, T::Physical, TEXT("wind"), 85, 7.8f, 10.5f, 5.2f, 235, 96, TEXT("SpinKick"), TEXT("NS_CycloneVortex"), TEXT("00FF9D"));
		W.DashDist = 4.5f; W.Knockback = 3.f; W.PullStrength = 2.2f; W.AudioArchetype = TEXT("cyclone_vortex");
		// E One-Hand Smash — stun (knockback 2.6, stun 1.5)
		FKWSkillDef E = MakeSkill(S::E, TEXT("one_hand_smash"), TEXT("One-Hand Smash"), Sh::GroundCircle, T::Physical, TEXT("kinetic"), 95, 10.5f, 6.5f, 5.4f, 260, 105, TEXT("Uppercut"), TEXT("NS_GroundSmash"), TEXT("FFC83D"));
		E.Knockback = 2.6f; E.Stun = 1.5f; E.bGrantsOverdrive = true; E.AudioArchetype = TEXT("meteor_crash");
		// D Power Enhancement — self buff + shield
		FKWSkillDef D = MakeSkill(S::D, TEXT("power_enhancement"), TEXT("Power Enhancement"), Sh::SelfCircle, T::Physical, TEXT("kinetic"), 80, 12.5f, 0.f, 5.0f, 165, 65, TEXT("Idle"), TEXT("NS_PowerEnhancement"), TEXT("FF5A5F"));
		D.HealAmount = 190.f; D.ShieldAmount = 220.f; D.bGrantsOverdrive = true; D.AudioArchetype = TEXT("guardian_shield");
		// R Meteor Strike — delayed sky strike (dashDist 11.5, knockback 4.2, stun 1.8)
		FKWSkillDef R = MakeSkill(S::R, TEXT("meteor_strike"), TEXT("Meteor Strike"), Sh::SkyStrike, T::Magical, TEXT("fire"), 195, 24.f, 13.5f, 7.4f, 615, 255, TEXT("PowerSmash"), TEXT("NS_MeteorCrash"), TEXT("FF5A1F"));
		R.DashDist = 11.5f; R.Knockback = 4.2f; R.Stun = 1.8f; R.AudioArchetype = TEXT("meteor_crash");
		// F Supercyan Aura — awakening (knockback 2.8, heal 360, shield 650, 14 s, +30 % Limit Break)
		FKWSkillDef F = MakeSkill(S::F, TEXT("supercyan_aura"), TEXT("Supercyan Aura"), Sh::SelfCircle, T::Pure, TEXT("lightning"), 260, 58.f, 0.f, 5.8f, 720, 310, TEXT("Uppercut"), TEXT("NS_SupercyanAura_Loop"), TEXT("00E5FF"));
		F.Knockback = 2.8f; F.HealAmount = 360.f; F.ShieldAmount = 650.f; F.AwakeningDuration = 14.f; F.LimitBreakBonusPct = 0.3f; F.bGrantsOverdrive = true; F.AudioArchetype = TEXT("lightning_emp");
		Skills = { Q, W, E, D, R, F };

		// Optional DataTable override (row struct FKWSkillDef): [KachiWars.Gameplay] SkillTable=/Game/...DT_X.DT_X in DefaultGame.ini
		FString TablePath;
		if (GConfig && GConfig->GetString(TEXT("KachiWars.Gameplay"), TEXT("SkillTable"), TablePath, GGameIni) && !TablePath.IsEmpty())
		{
			if (const UDataTable* Table = LoadObject<UDataTable>(nullptr, *TablePath))
			{
				TArray<FKWSkillDef*> Rows;
				Table->GetAllRows<FKWSkillDef>(TEXT("KWSkills"), Rows);
				for (const FKWSkillDef* Row : Rows)
				{
					const int32 Idx = Row ? KWSkillIndex(Row->Slot) : INDEX_NONE;
					if (Idx != INDEX_NONE)
					{
						Skills[Idx] = *Row;
					}
				}
				UE_LOG(LogKachiWars, Log, TEXT("KW: skill table override %s (%d rows)"), *TablePath, Rows.Num());
			}
		}
	}
	return Skills;
}

FKWSkillDef UKWHeroData::GetKachiSkill(EKWSkillSlot Slot)
{
	const int32 Idx = KWSkillIndex(Slot);
	return Idx != INDEX_NONE ? GetKachiBlazeSkills()[Idx] : FKWSkillDef();
}

namespace
{
	const TCHAR* ElementColor(const TCHAR* Element, const TCHAR* ClassHex)
	{
		const FString E(Element);
		if (E == TEXT("fire")) return TEXT("FF5A1F");
		if (E == TEXT("wind")) return TEXT("00FF9D");
		if (E == TEXT("holy")) return TEXT("FBBF24");
		if (E == TEXT("arcane")) return TEXT("A855F7");
		if (E == TEXT("shadow")) return TEXT("9333EA");
		if (E == TEXT("ice")) return TEXT("7EF4FF");
		if (E == TEXT("lightning")) return TEXT("00E5FF");
		return ClassHex;
	}

	/** One spec §3 row -> FKWSkillDef. Shape / VFX follow the web build's rules (kachi.js castSkill):
	 *  range 0 => self circle; fist_flurry / blade_slash with dashDist => dash corridor; meteor_crash / orbital_beam with the
	 *  PowerSmash anim => delayed sky strike; otherwise a ground circle (dashDist moves the caster toward the target). */
	FKWSkillDef Row(EKWSkillSlot Slot, const TCHAR* Id, const TCHAR* Name, const TCHAR* Archetype, const TCHAR* Anim, EKWDamageType Type, const TCHAR* Element,
		float Mana, float Cd, float Range, float Radius, float Base, float PerRank, const TCHAR* ClassHex,
		float Dash = 0.f, float Knock = 0.f, float Pull = 0.f, float Stun = 0.f, float Heal = 0.f, float Shield = 0.f, float Awaken = 0.f)
	{
		const FString A(Archetype);
		EKWSkillShape Shape = EKWSkillShape::GroundCircle;
		if (Range <= 0.f) Shape = EKWSkillShape::SelfCircle;
		else if ((A == TEXT("fist_flurry") || A == TEXT("blade_slash")) && Dash > 0.f) Shape = EKWSkillShape::DashCorridor;
		else if ((A == TEXT("meteor_crash") || A == TEXT("orbital_beam")) && FString(Anim) == TEXT("PowerSmash")) Shape = EKWSkillShape::SkyStrike;

		const TCHAR* Vfx = TEXT("NS_GroundSmash");
		if (Shape == EKWSkillShape::DashCorridor) Vfx = TEXT("NS_FistFlurry");
		else if (A == TEXT("meteor_crash") && Shape == EKWSkillShape::SkyStrike) Vfx = TEXT("NS_MeteorCrash");
		else if (A == TEXT("orbital_beam")) Vfx = TEXT("NS_Respawn");
		else if (A == TEXT("cyclone_vortex") || A == TEXT("time_warp") || A == TEXT("dark_chain")) Vfx = TEXT("NS_CycloneVortex");
		else if (A == TEXT("guardian_shield")) Vfx = TEXT("NS_Parry");
		else if (A == TEXT("recovery_field")) Vfx = TEXT("NS_LevelUp");
		else if (A == TEXT("projectile_barrage")) Vfx = TEXT("NS_BasicProjectile");

		FKWSkillDef S = MakeSkill(Slot, Id, Name, Shape, Type, Element, Mana, Cd, Range, Radius, Base, PerRank, Anim, Vfx, ElementColor(Element, ClassHex));
		S.AudioArchetype = FName(Archetype);
		S.DashDist = Dash; S.Knockback = Knock; S.PullStrength = Pull; S.Stun = Stun; S.HealAmount = Heal; S.ShieldAmount = Shield;
		if (Awaken > 0.f)
		{
			S.AwakeningDuration = Awaken;
			S.LimitBreakBonusPct = 0.3f;
		}
		return S;
	}
}

const TArray<FKWSkillDef>& UKWHeroData::GetClassSkills(FName ClassId)
{
	static TMap<FName, TArray<FKWSkillDef>> Kits;
	if (Kits.Num() == 0)
	{
		using S = EKWSkillSlot;
		using T = EKWDamageType;
		const T Ph = T::Physical, Ma = T::Magical, Pu = T::Pure;
		//                                       slot  id                  name                         archetype            anim          type elem         mana  cd     range radius base per  hex      dash knock pull stun heal shield awaken
		Kits.Add(FName(TEXT("ryuji")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("ground_slash"), TEXT("Ground Slash"), TEXT("blade_slash"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 70, 5.8f, 10.5f, 4.5f, 240, 96, TEXT("E11D48"), 4.2f),
			Row(S::W, TEXT("shining_slash_dance"), TEXT("Shining Slash Dance"), TEXT("blade_slash"), TEXT("SpinKick"), Ph, TEXT("kinetic"), 85, 7.5f, 10.f, 5.2f, 265, 104, TEXT("E11D48"), 5.5f),
			Row(S::E, TEXT("massive_slash"), TEXT("Massive Slash"), TEXT("blade_slash"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 95, 10.f, 9.5f, 5.8f, 315, 118, TEXT("E11D48"), 0, 3.2f),
			Row(S::D, TEXT("intangible_slash"), TEXT("Intangible Slash"), TEXT("blade_slash"), TEXT("PunchCombo"), Ph, TEXT("shadow"), 80, 7.2f, 11.f, 4.6f, 255, 100, TEXT("E11D48"), 6.5f),
			Row(S::R, TEXT("dimension_cutter"), TEXT("Dimension Cutter"), TEXT("blade_slash"), TEXT("PowerSmash"), Pu, TEXT("arcane"), 200, 25.f, 14.f, 7.2f, 660, 270, TEXT("E11D48"), 9.5f, 0, 0, 1.4f),
			Row(S::F, TEXT("sword_boundary"), TEXT("Sword Boundary"), TEXT("blade_slash"), TEXT("Uppercut"), Pu, TEXT("arcane"), 280, 62.f, 0.f, 6.4f, 780, 340, TEXT("E11D48"), 0, 0, 0, 1.8f, 0, 480, 14.f) });
		Kits.Add(FName(TEXT("aegis")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("ground_scatter"), TEXT("Ground Scatter"), TEXT("meteor_crash"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 75, 6.8f, 8.5f, 5.2f, 215, 82, TEXT("22618A"), 0, 2.4f, 0, 1.2f),
			Row(S::W, TEXT("guardian_shield"), TEXT("Guardian Shield"), TEXT("guardian_shield"), TEXT("Idle"), Ma, TEXT("holy"), 80, 10.5f, 0.f, 5.f, 135, 55, TEXT("22618A"), 0, 0, 0, 0, 0, 440),
			Row(S::E, TEXT("lion_roar"), TEXT("Lion Roar"), TEXT("lightning_emp"), TEXT("Uppercut"), Ma, TEXT("kinetic"), 95, 11.5f, 0.f, 6.4f, 230, 88, TEXT("22618A"), 0, 0, 3.6f, 1.9f),
			Row(S::D, TEXT("inner_core_release"), TEXT("Inner Core Release"), TEXT("meteor_crash"), TEXT("Uppercut"), Ma, TEXT("lightning"), 95, 12.f, 0.f, 6.2f, 270, 100, TEXT("22618A"), 0, 3.8f, 0, 0, 0, 260),
			Row(S::R, TEXT("planet_crash"), TEXT("Planet Crash"), TEXT("meteor_crash"), TEXT("PowerSmash"), Ph, TEXT("kinetic"), 210, 28.f, 12.5f, 8.2f, 560, 230, TEXT("22618A"), 10.f, 4.2f, 0, 2.2f),
			Row(S::F, TEXT("planet_disaster"), TEXT("Planet Disaster"), TEXT("meteor_crash"), TEXT("PowerSmash"), Pu, TEXT("fire"), 290, 64.f, 12.f, 7.5f, 740, 320, TEXT("22618A"), 0, 4.8f, 0, 2.3f, 0, 600, 14.f) });
		Kits.Add(FName(TEXT("seraphina")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("holy_emission"), TEXT("Holy Emission"), TEXT("recovery_field"), TEXT("PunchCombo"), Ma, TEXT("holy"), 75, 6.2f, 12.f, 5.2f, 195, 78, TEXT("FBBF24"), 0, 0, 0, 0, 215),
			Row(S::W, TEXT("recovery_field"), TEXT("Recovery Field"), TEXT("recovery_field"), TEXT("Uppercut"), Ma, TEXT("holy"), 90, 10.5f, 0.f, 6.8f, 140, 55, TEXT("FBBF24"), 0, 0, 0, 0, 430),
			Row(S::E, TEXT("holy_shield"), TEXT("Holy Shield"), TEXT("guardian_shield"), TEXT("Idle"), Ma, TEXT("holy"), 85, 11.f, 0.f, 5.4f, 150, 60, TEXT("FBBF24"), 0, 0, 0, 0, 140, 400),
			Row(S::D, TEXT("purifier_beam"), TEXT("Purifier Beam"), TEXT("orbital_beam"), TEXT("KickHigh"), Ma, TEXT("holy"), 105, 11.5f, 14.f, 4.8f, 325, 122, TEXT("FBBF24"), 0, 0, 0, 0, 185),
			Row(S::R, TEXT("light_in_full_bloom"), TEXT("Light In Full Bloom"), TEXT("recovery_field"), TEXT("PowerSmash"), Ma, TEXT("holy"), 195, 26.f, 13.f, 8.5f, 480, 195, TEXT("FBBF24"), 0, 0, 0, 1.5f, 640),
			Row(S::F, TEXT("holy_redemption"), TEXT("Holy Redemption"), TEXT("recovery_field"), TEXT("PowerSmash"), Pu, TEXT("holy"), 290, 62.f, 0.f, 7.5f, 660, 280, TEXT("FBBF24"), 0, 0, 0, 0, 950, 680, 14.f) });
		Kits.Add(FName(TEXT("vex")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("storm_tornado"), TEXT("Storm Tornado"), TEXT("cyclone_vortex"), TEXT("PunchCombo"), Ma, TEXT("wind"), 85, 6.5f, 13.f, 5.4f, 245, 98, TEXT("8B5CF6"), 0, 0, 3.6f),
			Row(S::W, TEXT("time_field"), TEXT("Time Field"), TEXT("time_warp"), TEXT("Uppercut"), Ma, TEXT("arcane"), 95, 10.5f, 13.f, 6.f, 220, 90, TEXT("8B5CF6"), 0, 0, 0, 2.f),
			Row(S::E, TEXT("space_warp_portal"), TEXT("Space Warp Portal"), TEXT("time_warp"), TEXT("SpinKick"), Ma, TEXT("arcane"), 90, 11.f, 13.5f, 5.f, 255, 98, TEXT("8B5CF6"), 11.5f),
			Row(S::D, TEXT("phantom_show"), TEXT("Phantom Show"), TEXT("time_warp"), TEXT("SpinKick"), Ma, TEXT("arcane"), 95, 10.f, 12.5f, 5.6f, 290, 112, TEXT("8B5CF6"), 7.5f, 0, 0, 1.2f),
			Row(S::R, TEXT("black_hole"), TEXT("Black Hole"), TEXT("cyclone_vortex"), TEXT("PowerSmash"), Pu, TEXT("arcane"), 220, 27.f, 14.5f, 8.2f, 640, 265, TEXT("8B5CF6"), 0, 0, 7.4f, 1.8f),
			Row(S::F, TEXT("universe_eater"), TEXT("Universe Eater"), TEXT("cyclone_vortex"), TEXT("PowerSmash"), Pu, TEXT("arcane"), 320, 66.f, 14.5f, 7.8f, 840, 360, TEXT("8B5CF6"), 0, 0, 7.5f, 2.4f, 0, 0, 14.f) });
		Kits.Add(FName(TEXT("nova")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("rapid_fire"), TEXT("Rapid Fire"), TEXT("projectile_barrage"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 70, 5.5f, 14.5f, 4.2f, 235, 95, TEXT("1D8FE1")),
			Row(S::W, TEXT("rain_of_arrow"), TEXT("Rain Of Arrow"), TEXT("projectile_barrage"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 90, 9.f, 15.f, 6.4f, 285, 112, TEXT("1D8FE1")),
			Row(S::E, TEXT("precise_shot"), TEXT("Precise Shot"), TEXT("orbital_beam"), TEXT("KickHigh"), Ph, TEXT("kinetic"), 95, 10.f, 16.5f, 4.f, 345, 132, TEXT("1D8FE1"), 0, 2.8f),
			Row(S::D, TEXT("brandishing_gun_fire"), TEXT("Brandishing Gun Fire"), TEXT("projectile_barrage"), TEXT("SpinKick"), Ph, TEXT("fire"), 90, 9.2f, 13.5f, 5.6f, 295, 115, TEXT("1D8FE1"), 4.5f),
			Row(S::R, TEXT("orbital_annihilation_beam"), TEXT("Orbital Annihilation Beam"), TEXT("orbital_beam"), TEXT("PowerSmash"), Ma, TEXT("lightning"), 210, 26.f, 17.5f, 7.4f, 680, 275, TEXT("1D8FE1"), 0, 0, 0, 1.4f),
			Row(S::F, TEXT("charge_shot"), TEXT("Charge Shot"), TEXT("projectile_barrage"), TEXT("PowerSmash"), Pu, TEXT("lightning"), 270, 60.f, 16.f, 5.4f, 820, 350, TEXT("1D8FE1"), 0, 4.5f, 0, 1.5f, 0, 0, 14.f) });
		Kits.Add(FName(TEXT("kage")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("critical_slash"), TEXT("Critical Slash"), TEXT("blade_slash"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 65, 5.2f, 9.5f, 4.2f, 265, 108, TEXT("9333EA"), 5.8f),
			Row(S::W, TEXT("dark_chain_swamp"), TEXT("Dark Chain Swamp"), TEXT("dark_chain"), TEXT("SpinKick"), Ma, TEXT("shadow"), 85, 9.5f, 11.f, 5.6f, 240, 96, TEXT("9333EA"), 0, 0, 3.2f, 1.7f),
			Row(S::E, TEXT("fearness_of_abyss"), TEXT("Abyss Dread"), TEXT("dark_chain"), TEXT("Uppercut"), Ma, TEXT("shadow"), 90, 10.5f, 10.5f, 5.4f, 275, 108, TEXT("9333EA"), 6.f, 0, 0, 1.5f),
			Row(S::D, TEXT("dark_draw"), TEXT("Dark Draw"), TEXT("dark_chain"), TEXT("SpinKick"), Ma, TEXT("shadow"), 90, 10.5f, 12.f, 5.8f, 270, 106, TEXT("9333EA"), 0, 0, 5.f, 1.3f),
			Row(S::R, TEXT("death_wave"), TEXT("Death Wave"), TEXT("dark_chain"), TEXT("PowerSmash"), Pu, TEXT("shadow"), 190, 24.f, 13.f, 7.4f, 690, 280, TEXT("9333EA"), 8.5f, 3.6f),
			Row(S::F, TEXT("madness_blood_boom"), TEXT("Madness Blood Boom"), TEXT("dark_chain"), TEXT("PowerSmash"), Pu, TEXT("shadow"), 275, 62.f, 11.f, 6.4f, 830, 355, TEXT("9333EA"), 0, 3.8f, 0, 0, 420, 0, 14.f) });
		Kits.Add(FName(TEXT("freya")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("ice_fatal_wheel"), TEXT("Ice Fatal Wheel"), TEXT("ice_shatter"), TEXT("SpinKick"), Ma, TEXT("ice"), 75, 6.2f, 12.5f, 4.8f, 235, 94, TEXT("06B6D4"), 0, 2.4f),
			Row(S::W, TEXT("ice_field"), TEXT("Ice Field"), TEXT("ice_shatter"), TEXT("PunchCombo"), Ma, TEXT("ice"), 90, 10.f, 13.f, 6.2f, 245, 96, TEXT("06B6D4"), 0, 0, 0, 1.8f),
			Row(S::E, TEXT("ice_block_crash"), TEXT("Ice Block Crash"), TEXT("ice_shatter"), TEXT("Uppercut"), Ma, TEXT("ice"), 95, 10.5f, 12.5f, 5.6f, 295, 114, TEXT("06B6D4"), 0, 2.8f, 0, 1.6f),
			Row(S::D, TEXT("ice_ring"), TEXT("Ice Ring"), TEXT("ice_shatter"), TEXT("Idle"), Ma, TEXT("ice"), 85, 11.f, 0.f, 5.8f, 215, 85, TEXT("06B6D4"), 0, 0, 0, 1.4f, 0, 290),
			Row(S::R, TEXT("purifier_water"), TEXT("Purifier Water"), TEXT("recovery_field"), TEXT("PowerSmash"), Ma, TEXT("ice"), 205, 26.f, 13.5f, 8.f, 560, 230, TEXT("06B6D4"), 0, 4.f, 0, 1.5f, 380),
			Row(S::F, TEXT("lightning_tornado"), TEXT("Lightning Tornado"), TEXT("lightning_emp"), TEXT("PowerSmash"), Pu, TEXT("lightning"), 295, 62.f, 13.5f, 6.6f, 790, 340, TEXT("06B6D4"), 0, 0, 5.f, 2.f, 0, 0, 14.f) });
		Kits.Add(FName(TEXT("ignis")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("fire_ball"), TEXT("Fire Ball"), TEXT("projectile_barrage"), TEXT("PunchCombo"), Ma, TEXT("fire"), 75, 5.8f, 12.5f, 4.6f, 245, 96, TEXT("F97316"), 0, 2.2f),
			Row(S::W, TEXT("flame_prison"), TEXT("Flame Prison"), TEXT("flame_wave"), TEXT("Uppercut"), Ma, TEXT("fire"), 90, 10.5f, 11.f, 5.8f, 270, 105, TEXT("F97316"), 0, 0, 0, 1.7f),
			Row(S::E, TEXT("flame_breath"), TEXT("Flame Breath"), TEXT("flame_wave"), TEXT("KickHigh"), Ma, TEXT("fire"), 95, 9.5f, 10.5f, 5.5f, 300, 115, TEXT("F97316"), 0, 3.f),
			Row(S::D, TEXT("flame_wall"), TEXT("Flame Wall"), TEXT("flame_wave"), TEXT("Idle"), Ma, TEXT("fire"), 85, 10.5f, 11.f, 5.8f, 255, 98, TEXT("F97316"), 0, 2.6f, 0, 0, 0, 240),
			Row(S::R, TEXT("flame_tsunami"), TEXT("Flame Tsunami"), TEXT("flame_wave"), TEXT("PowerSmash"), Ma, TEXT("fire"), 210, 26.f, 14.f, 8.2f, 670, 275, TEXT("F97316"), 0, 5.f, 0, 1.4f),
			Row(S::F, TEXT("blast_flame"), TEXT("Blast Flame"), TEXT("flame_wave"), TEXT("PowerSmash"), Pu, TEXT("fire"), 290, 64.f, 12.f, 6.6f, 810, 350, TEXT("F97316"), 0, 4.8f, 0, 1.5f, 0, 0, 14.f) });
		Kits.Add(FName(TEXT("volt")), TArray<FKWSkillDef>{
			Row(S::Q, TEXT("electric_field"), TEXT("Electric Field"), TEXT("lightning_emp"), TEXT("PunchCombo"), Ma, TEXT("lightning"), 75, 6.2f, 12.5f, 5.4f, 235, 94, TEXT("00E5FF"), 0, 0, 0, 1.3f),
			Row(S::W, TEXT("emp_attack"), TEXT("EMP Attack"), TEXT("lightning_emp"), TEXT("SpinKick"), Ma, TEXT("lightning"), 95, 10.5f, 12.5f, 6.5f, 265, 104, TEXT("00E5FF"), 0, 0, 0, 1.9f),
			Row(S::E, TEXT("cyber_storm"), TEXT("Cyber Storm"), TEXT("cyclone_vortex"), TEXT("Uppercut"), Ma, TEXT("arcane"), 100, 11.2f, 13.5f, 6.2f, 295, 116, TEXT("00E5FF"), 0, 0, 3.8f),
			Row(S::D, TEXT("holo_shield"), TEXT("Holo Shield"), TEXT("guardian_shield"), TEXT("Idle"), Ma, TEXT("arcane"), 85, 11.5f, 0.f, 5.2f, 155, 62, TEXT("00E5FF"), 0, 0, 0, 0, 0, 450),
			Row(S::R, TEXT("satellite_cannon"), TEXT("Satellite Cannon"), TEXT("orbital_beam"), TEXT("PowerSmash"), Ma, TEXT("lightning"), 215, 27.f, 16.5f, 8.f, 675, 275, TEXT("00E5FF"), 0, 0, 0, 1.6f),
			Row(S::F, TEXT("space_fleet_call"), TEXT("Space Fleet Call"), TEXT("meteor_crash"), TEXT("PowerSmash"), Pu, TEXT("lightning"), 300, 64.f, 15.5f, 7.6f, 815, 355, TEXT("00E5FF"), 0, 3.8f, 0, 1.9f, 0, 0, 14.f) });
	}
	if (const TArray<FKWSkillDef>* Kit = Kits.Find(ClassId))
	{
		return *Kit;
	}
	return GetKachiBlazeSkills();
}

FKWSkillDef UKWHeroData::GetClassSkill(FName ClassId, EKWSkillSlot Slot)
{
	const int32 Idx = KWSkillIndex(Slot);
	const TArray<FKWSkillDef>& Kit = GetClassSkills(ClassId);
	return Kit.IsValidIndex(Idx) ? Kit[Idx] : FKWSkillDef();
}

bool UKWHeroData::IsRangedClass(FName ClassId)
{
	return GetClassDef(ClassId).AttackRange >= 6.f;
}

bool UKWHeroData::IsSupportClass(FName ClassId)
{
	return ClassId == TEXT("seraphina");
}

int32 UKWHeroData::XpToNextLevel(int32 Level)
{
	const int32 L = FMath::Clamp(Level, 1, MaxLevel);
	return 200 + 110 * L + 18 * L * L;
}

float UKWHeroData::RespawnTime(int32 Level)
{
	return FMath::Min(38.f, 5.f + 1.25f * FMath::Clamp(Level, 1, MaxLevel));
}

int32 UKWHeroData::StreakBonusGold(int32 Streak)
{
	static const int32 Table[] = { 500, 750, 1000, 1300, 1650, 2000, 2500, 3000, 3500 }; // streak 3..11
	if (Streak < 3) return 0;
	if (Streak >= 12) return 3000;
	return Table[Streak - 3];
}

FText UKWHeroData::StreakName(int32 Streak)
{
	// Matches exact UE Announcer voice clips (KWAudioSubsystem::HandleAnnouncement) & web Vercel banner callouts.
	switch (Streak)
	{
	case 3:  return FText::FromString(TEXT("KILLING SPREE!"));
	case 4:  return FText::FromString(TEXT("DOMINATING!"));
	case 5:  return FText::FromString(TEXT("MEGA KILL!"));
	case 6:  return FText::FromString(TEXT("UNSTOPPABLE!"));
	case 7:  return FText::FromString(TEXT("WICKED SICK!"));
	case 8:  return FText::FromString(TEXT("MONSTER KILL!"));
	case 9:  return FText::FromString(TEXT("BLOOD LUST!"));
	case 10: return FText::FromString(TEXT("GODLIKE!"));
	default: return Streak >= 11 ? FText::FromString(TEXT("BEYOND GODLIKE!")) : FText::GetEmpty();
	}
}

FText UKWHeroData::MultiKillName(int32 Count)
{
	// Matches exact UE Announcer voice clips (double_kill, triple_kill, quadra_kill, ultra_kill, rampage) & web Vercel banner.
	switch (Count)
	{
	case 2:  return FText::FromString(TEXT("DOUBLE KILL!"));
	case 3:  return FText::FromString(TEXT("TRIPLE KILL!"));
	case 4:  return FText::FromString(TEXT("QUADRA KILL!"));
	case 5:  return FText::FromString(TEXT("ULTRA KILL!"));
	default: return Count >= 6 ? FText::FromString(TEXT("RAMPAGE!")) : FText::GetEmpty();
	}
}
