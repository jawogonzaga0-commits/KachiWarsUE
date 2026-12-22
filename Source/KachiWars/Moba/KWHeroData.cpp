#include "KWHeroData.h"
#include "KachiWars.h"
#include "KWNewHeroes.h"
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

	FText BuildFallbackSkillDescription(const FKWSkillDef& S)
	{
		const TCHAR* DmgWord = S.DamageType == EKWDamageType::Magical ? TEXT("Magical")
			: (S.DamageType == EKWDamageType::Pure ? TEXT("Pure")
				: (S.DamageType == EKWDamageType::Siege ? TEXT("Siege") : TEXT("Physical")));

		FString Desc;
		switch (S.Shape)
		{
		case EKWSkillShape::DashCorridor:
			Desc = FString::Printf(TEXT("Dashes %.1fm forward, striking enemies along the corridor"), S.DashDist > 0.f ? S.DashDist : S.Range);
			break;
		case EKWSkillShape::SelfCircle:
			Desc = FString::Printf(TEXT("Unleashes a %.1fm burst around the caster"), S.Radius);
			break;
		case EKWSkillShape::SkyStrike:
			Desc = S.DashDist > 0.f
				? FString::Printf(TEXT("Leaps up to %.1fm and calls down a delayed aerial strike (%.1fm radius)"), S.DashDist, S.Radius)
				: FString::Printf(TEXT("Calls down a delayed aerial strike across a %.1fm target zone"), S.Radius);
			break;
		default:
			Desc = S.DashDist > 0.f
				? FString::Printf(TEXT("Surges up to %.1fm toward the target and detonates a %.1fm zone"), S.DashDist, S.Radius)
				: FString::Printf(TEXT("Detonates a %.1fm target zone"), S.Radius);
			break;
		}

		if (S.BaseDamage > 0.f)
		{
			Desc += FString::Printf(TEXT(" for %s damage"), DmgWord);
		}

		TArray<FString> Effects;
		if (S.PullStrength > 0.f) Effects.Add(FString::Printf(TEXT("pulls enemies %.1fm inward"), S.PullStrength));
		else if (S.Knockback > 0.f) Effects.Add(FString::Printf(TEXT("knocks enemies back %.1fm"), S.Knockback));
		if (S.Stun > 0.f) Effects.Add(FString::Printf(TEXT("stuns for %.1fs"), S.Stun));
		if (S.HealAmount > 0.f) Effects.Add(TEXT("heals self and nearby allies"));
		if (S.ShieldAmount > 0.f) Effects.Add(TEXT("grants a 6.5s protective shield"));
		if (S.bGrantsOverdrive) Effects.Add(TEXT("triggers 5.5s Overdrive (+35% AS, +1.2 m/s)"));
		if (S.AwakeningDuration > 0.f)
		{
			Effects.Add(FString::Printf(TEXT("Awakens (+25%% all stats) for %.0fs%s"),
				S.AwakeningDuration,
				S.LimitBreakBonusPct > 0.f ? *FString::Printf(TEXT(" and grants +%d%% Limit Break"), FMath::RoundToInt(S.LimitBreakBonusPct * 100.f)) : TEXT("")));
		}

		if (Effects.Num() > 0)
		{
			Desc += TEXT("; ") + FString::Join(Effects, TEXT(", "));
		}
		Desc += TEXT(".");
		return FText::FromString(Desc);
	}

	void TuneSkillDamage(FName ClassId, TArray<FKWSkillDef>& Skills)
	{
		for (FKWSkillDef& S : Skills)
		{
			const float Mult = UKWHeroData::SkillDamageTuning(ClassId, S.Slot);
			S.BaseDamage = FMath::RoundToFloat(S.BaseDamage * Mult);
			S.DamagePerRank = FMath::RoundToFloat(S.DamagePerRank * Mult);
		}
	}

	// Mana pressure: every skill costs more, and heroes whose damage comes from physical weapon attacks (melee and ranged
	// STR/AGI heroes that are not supports) pay the most, so they can't chain skills and lean on basic attacks instead.
	// Casters (INT) and supports keep a smaller rise because their kits are their damage / healing.
	constexpr float SkillManaAll = 1.25f;
	constexpr float SkillManaPhysical = 1.6f;

	bool IsPhysicalAttacker(FName ClassId)
	{
		if (UKWHeroData::IsSupportClass(ClassId))
		{
			return false;
		}
		const FKWHeroClassDef* D = UKWHeroData::GetClasses().FindByPredicate([ClassId](const FKWHeroClassDef& C) { return C.Id == ClassId; });
		return D && D->Classification != EKWHeroAttr::Intelligence;
	}

	void TuneSkillMana(FName ClassId, TArray<FKWSkillDef>& Skills)
	{
		const float Mult = IsPhysicalAttacker(ClassId) ? SkillManaPhysical : SkillManaAll;
		for (FKWSkillDef& S : Skills)
		{
			S.Mana = FMath::RoundToFloat(S.Mana * Mult / 5.f) * 5.f;
		}
	}

	FKWSkillDef WithDesc(FKWSkillDef S, const TCHAR* Desc)
	{
		if (Desc && *Desc)
		{
			S.Description = FText::FromString(Desc);
		}
		if (S.Description.IsEmpty())
		{
			S.Description = BuildFallbackSkillDescription(S);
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
		Classes.Add(MakeClass(TEXT("kachi"), TEXT("Kachi Blaze"), TEXT("Martial Striker"), TEXT("AGI"), 0.6f, 1280, 540, 82, 8, 6.6f, 0.62f, 0.34f, 26, 34, 20, 2.8f, 3.9f, 2.0f, 6.8f, 4.4f, 2.66f, TEXT("CF151A")));
		Classes.Add(MakeClass(TEXT("ryuji"), TEXT("Kachi Kurogane"), TEXT("Cyber Blade Duelist"), TEXT("AGI"), 1.1f, 1180, 520, 92, 7, 6.75f, 0.58f, 0.42f, 23, 38, 19, 2.4f, 4.3f, 1.8f, 5.8f, 4.2f, 2.66f, TEXT("E11D48")));
		Classes.Add(MakeClass(TEXT("aegis"), TEXT("Kachi Aegis"), TEXT("Iron Vanguard"), TEXT("STR"), 1.0f, 1720, 560, 74, 14, 5.75f, 0.78f, 0.08f, 40, 17, 21, 4.4f, 1.7f, 2.1f, 11.5f, 4.5f, 2.82f, TEXT("0C304A")));
		Classes.Add(MakeClass(TEXT("seraphina"), TEXT("Kachi Seraphina"), TEXT("Prism Radiant Cleric"), TEXT("INT"), 9.5f, 1120, 860, 44, 6, 6.25f, 0.72f, 0.08f, 18, 21, 41, 2.0f, 2.0f, 4.8f, 6.4f, 8.8f, 2.58f, TEXT("FBBF24")));
		Classes.Add(MakeClass(TEXT("vex"), TEXT("Kachi Chronos"), TEXT("Astral Archmage"), TEXT("INT"), 10.5f, 1050, 920, 68, 5, 6.2f, 0.70f, 0.10f, 16, 22, 44, 1.8f, 2.1f, 5.2f, 5.2f, 9.2f, 2.64f, TEXT("8B5CF6")));
		Classes.Add(MakeClass(TEXT("nova"), TEXT("Kachi Nova"), TEXT("Orbital Rail Sniper"), TEXT("AGI"), 11.5f, 1020, 540, 74, 5, 6.55f, 0.64f, 0.16f, 18, 36, 20, 1.9f, 4.0f, 2.0f, 5.0f, 4.6f, 2.62f, TEXT("1D8FE1")));
		Classes.Add(MakeClass(TEXT("kage"), TEXT("Kachi Viper"), TEXT("Abyssal Phantom"), TEXT("AGI"), 0.6f, 1080, 510, 98, 6, 7.05f, 0.54f, 0.48f, 20, 44, 20, 2.1f, 5.0f, 1.9f, 5.5f, 4.5f, 2.58f, TEXT("9333EA")));
		Classes.Add(MakeClass(TEXT("freya"), TEXT("Kachi Frost"), TEXT("Glacier Warden"), TEXT("INT"), 9.0f, 1180, 840, 70, 8, 6.25f, 0.68f, 0.10f, 20, 22, 40, 2.3f, 2.2f, 4.6f, 6.2f, 8.2f, 2.64f, TEXT("06B6D4")));
		Classes.Add(MakeClass(TEXT("ignis"), TEXT("Kachi Ignis"), TEXT("Inferno Warlord"), TEXT("STR"), 1.3f, 1470, 620, 88, 11, 6.1f, 0.72f, 0.14f, 37, 20, 26, 4.1f, 2.0f, 2.8f, 9.2f, 5.4f, 2.82f, TEXT("F97316")));
		Classes.Add(MakeClass(TEXT("volt"), TEXT("Kachi Volt"), TEXT("Cyber Orbital Tactician"), TEXT("INT"), 10.0f, 1150, 880, 56, 7, 6.35f, 0.74f, 0.08f, 19, 25, 36, 2.1f, 2.5f, 4.1f, 6.0f, 8.6f, 2.66f, TEXT("00E5FF")));
		Classes.Add(MakeClass(TEXT("titan"), TEXT("Kachi Titan"), TEXT("Seismic Mech Brawler"), TEXT("STR"), 1.1f, 1680, 560, 80, 12, 5.85f, 0.76f, 0.10f, 42, 18, 20, 4.5f, 1.8f, 2.0f, 10.6f, 4.6f, 2.88f, TEXT("10B981")));
		Classes.Add(MakeClass(TEXT("brutus"), TEXT("Kachi Brutus"), TEXT("Crimson War-Axe Berserker"), TEXT("STR"), 1.2f, 1520, 580, 84, 12, 6.05f, 0.72f, 0.14f, 39, 21, 20, 4.2f, 2.2f, 2.0f, 10.2f, 4.8f, 2.84f, TEXT("FF2E63")));
		KWNewHeroes::AddClasses(Classes);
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
	case EKWHeroAttr::Strength: return TEXT("STR/POW: +1 ATK (Primary) · +22 HP · Tank Cap (High HP/ARM/MR, Crit 35%, SpellAmp 20%) · Off-spec AGI/INT items -10% DMG");
	case EKWHeroAttr::Agility: return TEXT("AGI: +1 ATK (Primary) · Melee +15% DMG · +1.2% AS · +0.17 ARM · +0.08% Crit · Carry Cap (Mod HP/ARM, SpellAmp 20%) · Off-spec STR/INT items -10% DMG");
	case EKWHeroAttr::Intelligence: return TEXT("INT: +1 ATK (Primary) · +15 MP · +0.20% Spell Amp (less the more you own) · Glass-Cannon Cap (Low HP/ARM, MR 45%) · Off-spec STR/AGI items -12% DMG");
	default: return TEXT("All attributes scale hero survivability, speed, and spell power");
	}
}

FString UKWHeroData::GetClassAttrBonusSummary(const FKWHeroClassDef& Def)
{
	FString Out = GetAttrBonusSummary(Def.Classification);
	if (IsSupportClass(Def.Id))
	{
		Out.ReplaceInline(TEXT("+1 ATK (Primary)"), *FString::Printf(TEXT("+%.1f ATK (Support)"), SupportAttackPerPoint));
	}
	return Out;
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
		Q.DashDist = 5.f; Q.StunImmuneSeconds = 1.5f; Q.AudioArchetype = TEXT("fist_flurry");
		Q.Description = FText::FromString(TEXT("Surges 5m forward in a rapid kinetic fist flurry, dealing Physical damage to every enemy caught along the dash corridor and impact zone. Immune to stun and freeze for 1.5s on cast."));
		// W Wind Cyclone — pull (dashDist 4.5, knockback 3, pullStrength 2.2)
		FKWSkillDef W = MakeSkill(S::W, TEXT("wind_cyclone"), TEXT("Wind Cyclone"), Sh::GroundCircle, T::Physical, TEXT("wind"), 85, 7.8f, 10.5f, 5.2f, 235, 96, TEXT("SpinKick"), TEXT("NS_CycloneVortex"), TEXT("00FF9D"));
		W.DashDist = 4.5f; W.Knockback = 3.f; W.PullStrength = 2.2f; W.StunImmuneSeconds = 1.5f; W.AudioArchetype = TEXT("cyclone_vortex");
		W.Description = FText::FromString(TEXT("Vaults toward the target area and unleashes a spinning cyclone kick that deals Physical damage and pulls nearby enemies inward. Immune to stun and freeze for 1.5s on cast."));
		// E One-Hand Smash — stun (knockback 2.6, stun 1.5)
		FKWSkillDef E = MakeSkill(S::E, TEXT("one_hand_smash"), TEXT("One-Hand Smash"), Sh::GroundCircle, T::Physical, TEXT("kinetic"), 95, 10.5f, 6.5f, 5.4f, 260, 105, TEXT("Uppercut"), TEXT("NS_GroundSmash"), TEXT("FFC83D"));
		E.Knockback = 2.6f; E.Stun = 1.5f; E.bGrantsOverdrive = true; E.AudioArchetype = TEXT("meteor_crash");
		E.Description = FText::FromString(TEXT("Slams the arena floor with crushing kinetic force, dealing Physical damage, knocking back and stunning enemies for 1.5s while triggering 5.5s Overdrive (+35% AS, +1.2 m/s)."));
		// D Power Enhancement — self buff + shield
		FKWSkillDef D = MakeSkill(S::D, TEXT("power_enhancement"), TEXT("Power Enhancement"), Sh::SelfCircle, T::Physical, TEXT("kinetic"), 80, 12.5f, 0.f, 5.0f, 165, 65, TEXT("Idle"), TEXT("NS_PowerEnhancement"), TEXT("FF5A5F"));
		D.HealAmount = 190.f; D.ShieldAmount = 220.f; D.bGrantsOverdrive = true; D.AudioArchetype = TEXT("guardian_shield");
		D.Description = FText::FromString(TEXT("Channels martial overdrive in a burst around Kachi, damaging nearby foes while restoring HP to self and nearby allies, raising a protective shield, and granting 5.5s Overdrive. Passive (Last Ember): a hit that leaves Blaze below 50% HP makes her invulnerable for 2s (20s cooldown), and she gains +5% lifesteal while below 50% HP."));
		// R Meteor Strike — delayed sky strike (dashDist 11.5, knockback 4.2, stun 1.8)
		FKWSkillDef R = MakeSkill(S::R, TEXT("meteor_strike"), TEXT("Meteor Strike"), Sh::SkyStrike, T::Magical, TEXT("fire"), 195, 24.f, 13.5f, 7.4f, 615, 255, TEXT("PowerSmash"), TEXT("NS_MeteorCrash"), TEXT("FF5A1F"));
		R.DashDist = 11.5f; R.Knockback = 4.2f; R.Stun = 1.8f; R.AudioArchetype = TEXT("meteor_crash");
		R.Description = FText::FromString(TEXT("Leaps toward the target zone and calls down a blazing meteor impact after 0.36s, dealing massive Magical fire damage with 4.2m knockback and a 1.8s stun."));
		// F Supercyan Aura — awakening (knockback 2.8, heal 360, shield 650, 14 s, +30 % Limit Break)
		FKWSkillDef F = MakeSkill(S::F, TEXT("supercyan_aura"), TEXT("Supercyan Aura"), Sh::SelfCircle, T::Pure, TEXT("lightning"), 260, 58.f, 0.f, 5.8f, 720, 310, TEXT("Uppercut"), TEXT("NS_SupercyanAura_Loop"), TEXT("00E5FF"));
		F.Knockback = 2.8f; F.HealAmount = 360.f; F.ShieldAmount = 650.f; F.AwakeningDuration = 14.f; F.LimitBreakBonusPct = 0.3f; F.bGrantsOverdrive = true; F.AudioArchetype = TEXT("lightning_emp");
		F.Description = FText::FromString(TEXT("Erupts with Supercyan Pure lightning energy, knocking back foes while healing self and allies, raising a massive shield, charging +30% Limit Break, and Awakening (+25% all stats) for 14s."));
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
						const FName PrevId = Skills[Idx].Id;
						const FText PrevDesc = Skills[Idx].Description;
						Skills[Idx] = *Row;
						if (Skills[Idx].Description.IsEmpty())
						{
							Skills[Idx].Description = (Skills[Idx].Id == PrevId && !PrevDesc.IsEmpty())
								? PrevDesc
								: BuildFallbackSkillDescription(Skills[Idx]);
						}
					}
				}
				UE_LOG(LogKachiWars, Log, TEXT("KW: skill table override %s (%d rows)"), *TablePath, Rows.Num());
			}
		}
		TuneSkillDamage(TEXT("kachi"), Skills);
		TuneSkillMana(TEXT("kachi"), Skills);
		for (FKWSkillDef& Sk : Skills)
		{
			if (Sk.Description.IsEmpty())
			{
				Sk.Description = BuildFallbackSkillDescription(Sk);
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
		if (S.Description.IsEmpty())
		{
			S.Description = BuildFallbackSkillDescription(S);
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
			WithDesc(Row(S::Q, TEXT("ground_slash"), TEXT("Ground Slash"), TEXT("blade_slash"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 70, 5.8f, 10.5f, 4.5f, 240, 96, TEXT("E11D48"), 4.2f),
				TEXT("Dashes 4.2m forward with a razor-sharp cyber-katana draw, slicing through enemies along the corridor for crisp Physical damage.")),
			WithDesc(Row(S::W, TEXT("shining_slash_dance"), TEXT("Shining Slash Dance"), TEXT("blade_slash"), TEXT("SpinKick"), Ph, TEXT("kinetic"), 85, 7.5f, 10.f, 5.2f, 265, 104, TEXT("E11D48"), 5.5f),
				TEXT("Weaves 5.5m forward in a high-speed spinning blade flurry, cutting down every enemy caught along the dash path for heavy Physical damage.")),
			WithDesc(Row(S::E, TEXT("massive_slash"), TEXT("Massive Slash"), TEXT("blade_slash"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 95, 10.f, 9.5f, 5.8f, 315, 118, TEXT("E11D48"), 0, 3.2f),
				TEXT("Unleashes a wide crimson crescent cleave at the target zone, dealing heavy Physical damage and launching enemies back 3.2m (can trigger Wall Slam).")),
			WithDesc(Row(S::D, TEXT("intangible_slash"), TEXT("Intangible Slash"), TEXT("blade_slash"), TEXT("PunchCombo"), Ph, TEXT("shadow"), 80, 7.2f, 11.f, 4.6f, 255, 100, TEXT("E11D48"), 6.5f),
				TEXT("Phases through shadow along a 6.5m line, striking every enemy in the blade corridor with rapid Physical damage.")),
			WithDesc(Row(S::R, TEXT("dimension_cutter"), TEXT("Dimension Cutter"), TEXT("blade_slash"), TEXT("PowerSmash"), Pu, TEXT("arcane"), 200, 25.f, 14.f, 7.2f, 660, 270, TEXT("E11D48"), 9.5f, 0, 0, 1.4f),
				TEXT("Rends space across a 9.5m cyber-blade corridor, inflicting massive Pure arcane damage and stunning every enemy caught in the rift for 1.4s.")),
			WithDesc(Row(S::F, TEXT("sword_boundary"), TEXT("Sword Boundary"), TEXT("blade_slash"), TEXT("Uppercut"), Pu, TEXT("arcane"), 280, 62.f, 0.f, 6.4f, 780, 340, TEXT("E11D48"), 0, 0, 0, 1.8f, 0, 480, 14.f),
				TEXT("Manifests an omnidirectional cyber-blade domain around Kurogane, dealing Pure damage, stunning foes for 1.8s, raising a shield, and Awakening (+25% all stats, +30% Limit Break) for 14s.")) });
		// own katana clips from the owner's kata mocap; Hit times equal the shared Q..F montages
		if (TArray<FKWSkillDef>* Ryuji = Kits.Find(FName(TEXT("ryuji"))))
		{
			(*Ryuji)[KWSkillIndex(S::Q)].Montage = TEXT("AM_Kachi_KatanaGround");
			(*Ryuji)[KWSkillIndex(S::W)].Montage = TEXT("AM_Kachi_KatanaDance");
			(*Ryuji)[KWSkillIndex(S::E)].Montage = TEXT("AM_Kachi_KatanaCleave");
			(*Ryuji)[KWSkillIndex(S::D)].Montage = TEXT("AM_Kachi_KatanaPhase");
			(*Ryuji)[KWSkillIndex(S::R)].Montage = TEXT("AM_Kachi_KatanaCutter");
			(*Ryuji)[KWSkillIndex(S::F)].Montage = TEXT("AM_Kachi_KatanaBoundary");
		}
		Kits.Add(FName(TEXT("aegis")), TArray<FKWSkillDef>{
			WithDesc(Row(S::Q, TEXT("ground_scatter"), TEXT("Ground Scatter"), TEXT("meteor_crash"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 75, 7.6f, 8.5f, 5.2f, 215, 82, TEXT("22618A"), 0, 2.4f, 0, 0.9f),
				TEXT("Shatters the ground at the target location with a gravity hammer slam, dealing Physical damage, knocking enemies back 2.4m, and stunning them for 0.9s.")),
			WithDesc(Row(S::W, TEXT("guardian_shield"), TEXT("Guardian Shield"), TEXT("guardian_shield"), TEXT("Idle"), Ma, TEXT("holy"), 80, 10.5f, 0.f, 5.f, 135, 55, TEXT("22618A"), 0, 0, 0, 0, 0, 340),
				TEXT("Projects a fortified hexagonal Aegis barrier around the vanguard, damaging nearby enemies and absorbing heavy incoming damage with a 6.5s shield.")),
			WithDesc(Row(S::E, TEXT("lion_roar"), TEXT("Lion Roar"), TEXT("lightning_emp"), TEXT("Uppercut"), Ma, TEXT("kinetic"), 95, 13.f, 0.f, 6.4f, 230, 88, TEXT("22618A"), 0, 0, 3.6f, 1.3f),
				TEXT("Unleashes a thunderous shockwave roar around Aegis, dealing Magical damage while dragging nearby enemies 3.6m inward and stunning them for 1.3s.")),
			WithDesc(Row(S::D, TEXT("inner_core_release"), TEXT("Inner Core Release"), TEXT("meteor_crash"), TEXT("Uppercut"), Ma, TEXT("lightning"), 95, 12.f, 0.f, 6.2f, 270, 100, TEXT("22618A"), 0, 3.8f, 0, 0, 0, 200),
				TEXT("Vents supercharged reactor energy in a 6.2m ring around Aegis, dealing Magical lightning damage, knocking enemies back 3.8m, and activating a protective shield.")),
			WithDesc(Row(S::R, TEXT("planet_crash"), TEXT("Planet Crash"), TEXT("meteor_crash"), TEXT("PowerSmash"), Ph, TEXT("kinetic"), 210, 28.f, 12.5f, 8.2f, 560, 230, TEXT("22618A"), 10.f, 4.2f, 0, 1.6f),
				TEXT("Catapults up to 10m toward the target zone and slams down after 0.36s with seismic Physical force, knocking back foes and stunning all targets in an 8.2m radius for 1.6s.")),
			WithDesc(Row(S::F, TEXT("planet_disaster"), TEXT("Planet Disaster"), TEXT("meteor_crash"), TEXT("PowerSmash"), Pu, TEXT("fire"), 290, 64.f, 12.f, 7.5f, 740, 320, TEXT("22618A"), 0, 4.8f, 0, 1.7f, 0, 480, 14.f),
				TEXT("Calls down a cataclysmic planetary impact after 0.36s that deals Pure fire damage, knocks back 4.8m and stuns foes for 1.7s, raises a heavy shield, and Awakens Aegis for 14s (+30% Limit Break).")) });
		// the war hammer does the work: sweeping blow (Q) and leaping overhead slams (R, F)
		if (TArray<FKWSkillDef>* Aegis = Kits.Find(FName(TEXT("aegis"))))
		{
			(*Aegis)[KWSkillIndex(S::Q)].Montage = TEXT("AM_Kachi_BrutusCleave");
			(*Aegis)[KWSkillIndex(S::R)].Montage = TEXT("AM_Kachi_BrutusGuillotine");
			(*Aegis)[KWSkillIndex(S::F)].Montage = TEXT("AM_Kachi_BrutusGuillotine");
		}
		auto MakeSeraphinaSkill = [](FKWSkillDef Sk, bool bGlobalHeal, float DefBreakPerHit, float TeamDefBonus, float TeamDefDur, const TCHAR* Desc)
		{
			Sk.bGlobalHeal = bGlobalHeal;
			Sk.DefenseBreakPctPerHit = DefBreakPerHit;
			Sk.TeamDefenseBonus = TeamDefBonus;
			Sk.TeamDefenseDuration = TeamDefDur;
			Sk.bSynergyFullReset = true;
			Sk.Description = FText::FromString(Desc);
			return Sk;
		};
		Kits.Add(FName(TEXT("seraphina")), TArray<FKWSkillDef>{
			MakeSeraphinaSkill(
				Row(S::Q, TEXT("holy_emission"), TEXT("Holy Emission"), TEXT("recovery_field"), TEXT("PunchCombo"), Ma, TEXT("holy"), 75, 6.2f, 12.f, 5.2f, 90, 35, TEXT("FBBF24"), 0, 0, 0, 1.25f, 215),
				true, 0.f, 0.f, 0.f,
				TEXT("Detonates a radiant holy burst at the target zone, dealing light Magical damage and AoE STUNNING enemies for 1.25s while GLOBALLY healing all living allies map-wide. Hitting 2-5 enemies with both AGI & POW (STR) allies on your side resets cooldown by 100%.")),
			MakeSeraphinaSkill(
				Row(S::W, TEXT("recovery_field"), TEXT("Recovery Field"), TEXT("recovery_field"), TEXT("Uppercut"), Ma, TEXT("holy"), 90, 10.5f, 0.f, 6.8f, 65, 25, TEXT("FBBF24"), 0, 0, 0, 0, 430),
				true, 0.f, 0.f, 0.f,
				TEXT("Consecrates a 6.8m sanctuary that sears nearby enemies for Magical damage while unleashing a major GLOBAL heal to Seraphina and every living ally across the map. Hitting 2-5 enemies with AGI & POW (STR) allies on your side resets cooldown by 100%.")),
			MakeSeraphinaSkill(
				Row(S::E, TEXT("radiant_dash"), TEXT("Radiant Dash"), TEXT("blade_slash"), TEXT("SpinKick"), Ma, TEXT("holy"), 80, 8.5f, 10.5f, 4.8f, 80, 30, TEXT("FBBF24"), 7.5f, 0, 0, 0, 140, 340),
				true, 0.04f, 0.f, 0.f,
				TEXT("Opener prism dash 7.5m through enemies, dealing Magical damage, raising a 6.5s holy shield, healing allies globally, and inflicting -4% Defense Break on each hit (stacks up to -60% for 6s on every follow-up hit). Resets CD by 100% on 2-5 hits with AGI & POW allies.")),
			MakeSeraphinaSkill(
				Row(S::D, TEXT("purifier_beam"), TEXT("Purifier Beam"), TEXT("orbital_beam"), TEXT("KickHigh"), Ma, TEXT("holy"), 105, 11.5f, 14.f, 4.8f, 145, 55, TEXT("FBBF24"), 0, 0, 0, 0, 185),
				true, 0.04f, 0.f, 0.f,
				TEXT("Calls down a 14m celestial laser onto enemies for light Magical damage and -4% Defense Break per hit while GLOBALLY healing all living allies map-wide. Hitting 2-5 enemies with AGI & POW (STR) allies on your side resets cooldown by 100%.")),
			MakeSeraphinaSkill(
				Row(S::R, TEXT("light_in_full_bloom"), TEXT("Light In Full Bloom"), TEXT("recovery_field"), TEXT("PowerSmash"), Ma, TEXT("holy"), 195, 26.f, 13.f, 8.5f, 215, 85, TEXT("FBBF24"), 0, 0, 0, 1.5f, 640),
				true, 0.f, 9999.f, 3.0f,
				TEXT("Unleashes an 8.5m radiant blossom that deals modest Magical damage, AoE stuns enemies for 1.5s, GLOBALLY heals all allies, and grants the ENTIRE TEAM +9999 Defense for 3.0s. Hitting 2-5 enemies with AGI & POW (STR) allies on your side resets cooldown by 100%.")),
			MakeSeraphinaSkill(
				Row(S::F, TEXT("holy_redemption"), TEXT("Holy Redemption"), TEXT("recovery_field"), TEXT("PowerSmash"), Pu, TEXT("holy"), 290, 62.f, 0.f, 7.5f, 300, 125, TEXT("FBBF24"), 0, 0, 0, 0, 950, 680, 14.f),
				true, 0.f, 9999.f, 3.0f,
				TEXT("Ascends in divine radiance: blasts nearby foes for modest Pure damage, unleashes a massive GLOBAL team heal, grants the ENTIRE TEAM +9999 Defense for 3.0s, raises a heavy shield, and Awakens for 14s (+30% Limit Break). Resets CD by 100% on 2-5 hits with AGI & POW allies.")) });
		Kits.Add(FName(TEXT("vex")), TArray<FKWSkillDef>{
			WithDesc(Row(S::Q, TEXT("storm_tornado"), TEXT("Storm Tornado"), TEXT("cyclone_vortex"), TEXT("PunchCombo"), Ma, TEXT("wind"), 85, 6.5f, 13.f, 5.4f, 245, 98, TEXT("8B5CF6"), 0, 0, 3.6f),
				TEXT("Conjures a whirling astral vortex at the target point, dealing Magical wind damage and pulling enemies 3.6m into the eye of the storm.")),
			WithDesc(Row(S::W, TEXT("time_field"), TEXT("Time Field"), TEXT("time_warp"), TEXT("Uppercut"), Ma, TEXT("arcane"), 95, 10.5f, 13.f, 6.f, 220, 90, TEXT("8B5CF6"), 0, 0, 0, 2.f),
				TEXT("Freezes temporal flow inside a 6.0m zone, dealing Magical arcane damage and locking every caught enemy in a 2.0s stasis stun.")),
			WithDesc(Row(S::E, TEXT("space_warp_portal"), TEXT("Space Warp Portal"), TEXT("time_warp"), TEXT("SpinKick"), Ma, TEXT("arcane"), 90, 11.f, 13.5f, 5.f, 255, 98, TEXT("8B5CF6"), 11.5f),
				TEXT("Tears open a spatial rift that warps Chronos up to 11.5m toward the target area and detonates an arcane blast for Magical damage.")),
			WithDesc(Row(S::D, TEXT("phantom_show"), TEXT("Phantom Show"), TEXT("time_warp"), TEXT("SpinKick"), Ma, TEXT("arcane"), 95, 10.f, 12.5f, 5.6f, 290, 112, TEXT("8B5CF6"), 7.5f, 0, 0, 1.2f),
				TEXT("Blinks up to 7.5m into an illusory arcane burst at the target zone, dealing high Magical damage and stunning disoriented enemies for 1.2s.")),
			WithDesc(Row(S::R, TEXT("black_hole"), TEXT("Black Hole"), TEXT("cyclone_vortex"), TEXT("PowerSmash"), Pu, TEXT("arcane"), 220, 27.f, 14.5f, 8.2f, 640, 265, TEXT("8B5CF6"), 0, 0, 7.4f, 1.8f),
				TEXT("Collapses space into a crushing 8.2m singularity, dealing heavy Pure arcane damage while violently pulling enemies 7.4m inward and stunning them for 1.8s.")),
			WithDesc(Row(S::F, TEXT("universe_eater"), TEXT("Universe Eater"), TEXT("cyclone_vortex"), TEXT("PowerSmash"), Pu, TEXT("arcane"), 320, 66.f, 14.5f, 7.8f, 840, 360, TEXT("8B5CF6"), 0, 0, 7.5f, 2.4f, 0, 0, 14.f),
				TEXT("Unleashes a cosmic devourer at the target zone that inflicts devastating Pure damage, drags enemies 7.5m inward, stuns for 2.4s, and Awakens Chronos for 14s (+30% Limit Break).")) });
		Kits.Add(FName(TEXT("nova")), TArray<FKWSkillDef>{
			WithDesc(Row(S::Q, TEXT("rapid_fire"), TEXT("Rapid Fire"), TEXT("projectile_barrage"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 70, 5.5f, 14.5f, 4.2f, 180, 72, TEXT("1D8FE1")),
				TEXT("Fires a concentrated volley of high-velocity rail rounds into a 4.2m target zone for crisp, low-cooldown Physical damage.")),
			WithDesc(Row(S::W, TEXT("rain_of_arrow"), TEXT("Rain Of Arrow"), TEXT("projectile_barrage"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 90, 9.f, 15.f, 6.4f, 215, 84, TEXT("1D8FE1")),
				TEXT("Launches a wide aerial barrage across a 6.4m zone at long range, saturating enemies with sustained Physical kinetic damage.")),
			WithDesc(Row(S::E, TEXT("precise_shot"), TEXT("Precise Shot"), TEXT("orbital_beam"), TEXT("KickHigh"), Ph, TEXT("kinetic"), 95, 10.f, 16.5f, 4.f, 265, 98, TEXT("1D8FE1"), 0, 2.8f),
				TEXT("Locks onto a distant target up to 16.5m away and fires a piercing rail slug that deals heavy Physical damage and blasts enemies back 2.8m.")),
			WithDesc(Row(S::D, TEXT("brandishing_gun_fire"), TEXT("Brandishing Gun Fire"), TEXT("projectile_barrage"), TEXT("SpinKick"), Ph, TEXT("fire"), 90, 9.2f, 13.5f, 5.6f, 225, 86, TEXT("1D8FE1"), 4.5f),
				TEXT("Repositions up to 4.5m while spraying incendiary railgun fire into a 5.6m zone, scorching caught enemies for heavy Physical damage.")),
			WithDesc(Row(S::R, TEXT("orbital_annihilation_beam"), TEXT("Orbital Annihilation Beam"), TEXT("orbital_beam"), TEXT("PowerSmash"), Ma, TEXT("lightning"), 210, 26.f, 17.5f, 7.4f, 520, 205, TEXT("1D8FE1"), 0, 0, 0, 1.4f),
				TEXT("Paints an extreme-range 17.5m strike zone for an orbital laser barrage that lands after 0.36s, dealing massive Magical lightning damage and stunning targets for 1.4s.")),
			WithDesc(Row(S::F, TEXT("charge_shot"), TEXT("Charge Shot"), TEXT("projectile_barrage"), TEXT("PowerSmash"), Pu, TEXT("lightning"), 270, 60.f, 16.f, 5.4f, 625, 260, TEXT("1D8FE1"), 0, 4.5f, 0, 1.5f, 0, 0, 14.f),
				TEXT("Overcharges the orbital rail cannon for a devastating Pure lightning blast that knocks enemies back 4.5m, stuns for 1.5s, and Awakens Nova for 14s (+30% Limit Break).")) });
		Kits.Add(FName(TEXT("kage")), TArray<FKWSkillDef>{
			WithDesc(Row(S::Q, TEXT("critical_slash"), TEXT("Critical Slash"), TEXT("blade_slash"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 65, 5.2f, 9.5f, 4.2f, 265, 108, TEXT("9333EA"), 5.8f),
				TEXT("Lunges 5.8m along a lethal shadow corridor, carving through enemies with rapid high-impact Physical damage.")),
			WithDesc(Row(S::W, TEXT("dark_chain_swamp"), TEXT("Dark Chain Swamp"), TEXT("dark_chain"), TEXT("SpinKick"), Ma, TEXT("shadow"), 85, 9.5f, 11.f, 5.6f, 240, 96, TEXT("9333EA"), 0, 0, 3.2f, 1.7f),
				TEXT("Erupts abyssal chains beneath the target zone, dealing Magical shadow damage while yanking enemies 3.2m inward and stunning them for 1.7s.")),
			WithDesc(Row(S::E, TEXT("fearness_of_abyss"), TEXT("Abyss Dread"), TEXT("dark_chain"), TEXT("Uppercut"), Ma, TEXT("shadow"), 90, 10.5f, 10.5f, 5.4f, 275, 108, TEXT("9333EA"), 6.f, 0, 0, 1.5f),
				TEXT("Dashes up to 6.0m toward the target zone in a surge of abyssal terror, dealing Magical shadow damage and stunning frightened enemies for 1.5s.")),
			WithDesc(Row(S::D, TEXT("dark_draw"), TEXT("Dark Draw"), TEXT("dark_chain"), TEXT("SpinKick"), Ma, TEXT("shadow"), 90, 10.5f, 12.f, 5.8f, 270, 106, TEXT("9333EA"), 0, 0, 5.f, 1.3f),
				TEXT("Snaps shadowy tendrils across a 5.8m zone, inflicting Magical damage while dragging enemies 5.0m inward and stunning them for 1.3s.")),
			WithDesc(Row(S::R, TEXT("death_wave"), TEXT("Death Wave"), TEXT("dark_chain"), TEXT("PowerSmash"), Pu, TEXT("shadow"), 190, 24.f, 13.f, 7.4f, 690, 280, TEXT("9333EA"), 8.5f, 3.6f),
				TEXT("Surges up to 8.5m into an abyssal shockwave detonation that tears through foes across a 7.4m radius for massive Pure shadow damage and 3.6m knockback.")),
			WithDesc(Row(S::F, TEXT("madness_blood_boom"), TEXT("Madness Blood Boom"), TEXT("dark_chain"), TEXT("PowerSmash"), Pu, TEXT("shadow"), 275, 62.f, 11.f, 6.4f, 830, 355, TEXT("9333EA"), 0, 3.8f, 0, 0, 420, 0, 14.f),
				TEXT("Triggers a violent abyssal blood eruption for massive Pure damage and 3.8m knockback, siphoning life to heal self and nearby allies while Awakening for 14s (+30% Limit Break).")) });
		Kits.Add(FName(TEXT("freya")), TArray<FKWSkillDef>{
			WithDesc(Row(S::Q, TEXT("ice_fatal_wheel"), TEXT("Ice Fatal Wheel"), TEXT("ice_shatter"), TEXT("SpinKick"), Ma, TEXT("ice"), 75, 6.2f, 12.5f, 4.8f, 235, 94, TEXT("06B6D4"), 0, 2.4f),
				TEXT("Hurls a spinning cryo-blade disk to the target zone, dealing Magical ice damage and knocking enemies back 2.4m.")),
			WithDesc(Row(S::W, TEXT("ice_field"), TEXT("Ice Field"), TEXT("ice_shatter"), TEXT("PunchCombo"), Ma, TEXT("ice"), 90, 10.f, 13.f, 6.2f, 245, 96, TEXT("06B6D4"), 0, 0, 0, 1.8f),
				TEXT("Flash-freezes a 6.2m glacial zone at range, inflicting Magical ice damage and encasing caught enemies in a 1.8s freeze stun.")),
			WithDesc(Row(S::E, TEXT("ice_block_crash"), TEXT("Ice Block Crash"), TEXT("ice_shatter"), TEXT("Uppercut"), Ma, TEXT("ice"), 95, 10.5f, 12.5f, 5.6f, 295, 114, TEXT("06B6D4"), 0, 2.8f, 0, 1.6f),
				TEXT("Drops a towering glacier monolith onto the target area, dealing high Magical ice damage with 2.8m knockback and a 1.6s stun.")),
			WithDesc(Row(S::D, TEXT("ice_ring"), TEXT("Ice Ring"), TEXT("ice_shatter"), TEXT("Idle"), Ma, TEXT("ice"), 85, 11.f, 0.f, 5.8f, 215, 85, TEXT("06B6D4"), 0, 0, 0, 1.4f, 0, 290),
				TEXT("Expands a crystalline frost barrier around Freya, dealing Magical damage, freezing nearby foes for 1.4s, and raising a 6.5s protective shield.")),
			WithDesc(Row(S::R, TEXT("purifier_water"), TEXT("Purifier Water"), TEXT("recovery_field"), TEXT("PowerSmash"), Ma, TEXT("ice"), 205, 26.f, 13.5f, 8.f, 560, 230, TEXT("06B6D4"), 0, 4.f, 0, 1.5f, 380),
				TEXT("Unleashes a surging 8.0m cryo-tidal wave that blasts enemies back 4.0m with Magical damage and a 1.5s stun while healing Freya and nearby allies.")),
			WithDesc(Row(S::F, TEXT("lightning_tornado"), TEXT("Lightning Tornado"), TEXT("lightning_emp"), TEXT("PowerSmash"), Pu, TEXT("lightning"), 295, 62.f, 13.5f, 6.6f, 790, 340, TEXT("06B6D4"), 0, 0, 5.f, 2.f, 0, 0, 14.f),
				TEXT("Summons a raging thunder-frost maelstrom that deals devastating Pure lightning damage, drags enemies 5.0m inward, stuns for 2.0s, and Awakens Freya for 14s (+30% Limit Break).")) });
		Kits.Add(FName(TEXT("ignis")), TArray<FKWSkillDef>{
			WithDesc(Row(S::Q, TEXT("fire_ball"), TEXT("Fire Ball"), TEXT("projectile_barrage"), TEXT("PunchCombo"), Ma, TEXT("fire"), 75, 5.8f, 12.5f, 4.6f, 245, 96, TEXT("F97316"), 0, 2.2f),
				TEXT("Launches a blazing magma orb to the target area that explodes for Magical fire damage and knocks enemies back 2.2m.")),
			WithDesc(Row(S::W, TEXT("flame_prison"), TEXT("Flame Prison"), TEXT("flame_wave"), TEXT("Uppercut"), Ma, TEXT("fire"), 90, 10.5f, 11.f, 5.8f, 270, 105, TEXT("F97316"), 0, 0, 0, 1.3f),
				TEXT("Traps enemies inside a scorching ring of fire across a 5.8m zone, dealing Magical fire damage and stunning targets for 1.3s.")),
			WithDesc(Row(S::E, TEXT("flame_breath"), TEXT("Flame Breath"), TEXT("flame_wave"), TEXT("KickHigh"), Ma, TEXT("fire"), 95, 9.5f, 10.5f, 5.5f, 300, 115, TEXT("F97316"), 0, 3.f),
				TEXT("Exhales a roaring wave of inferno flame at the target zone, scorching enemies for heavy Magical fire damage and knocking them back 3.0m.")),
			WithDesc(Row(S::D, TEXT("flame_wall"), TEXT("Flame Wall"), TEXT("flame_wave"), TEXT("Idle"), Ma, TEXT("fire"), 85, 10.5f, 11.f, 5.8f, 255, 98, TEXT("F97316"), 0, 2.6f, 0, 0, 0, 190),
				TEXT("Ignites a defensive curtain of fire at the target area that deals Magical damage, pushes enemies back 2.6m, and wraps Ignis in a molten 6.5s shield.")),
			WithDesc(Row(S::R, TEXT("flame_tsunami"), TEXT("Flame Tsunami"), TEXT("flame_wave"), TEXT("PowerSmash"), Ma, TEXT("fire"), 210, 26.f, 14.f, 8.2f, 670, 275, TEXT("F97316"), 0, 5.f, 0, 1.1f),
				TEXT("Unleashes an 8.2m tidal surge of molten fire that inflicts massive Magical damage, hurls enemies back 5.0m, and stuns them for 1.1s.")),
			WithDesc(Row(S::F, TEXT("blast_flame"), TEXT("Blast Flame"), TEXT("flame_wave"), TEXT("PowerSmash"), Pu, TEXT("fire"), 290, 64.f, 12.f, 6.6f, 810, 350, TEXT("F97316"), 0, 4.8f, 0, 1.2f, 0, 0, 14.f),
				TEXT("Triggers a superheated volcanic detonation that inflicts colossal Pure fire damage, blasts enemies back 4.8m, stuns for 1.2s, and Awakens Ignis for 14s (+30% Limit Break).")) });
		Kits.Add(FName(TEXT("volt")), TArray<FKWSkillDef>{
			WithDesc(Row(S::Q, TEXT("electric_field"), TEXT("Electric Field"), TEXT("lightning_emp"), TEXT("PunchCombo"), Ma, TEXT("lightning"), 75, 6.2f, 12.5f, 5.4f, 180, 70, TEXT("00E5FF"), 0, 0, 0, 1.3f),
				TEXT("Deploys a crackling high-voltage plasma grid at the target zone, dealing Magical lightning damage and jolting enemies with a 1.3s stun.")),
			WithDesc(Row(S::W, TEXT("emp_attack"), TEXT("EMP Attack"), TEXT("lightning_emp"), TEXT("SpinKick"), Ma, TEXT("lightning"), 95, 10.5f, 12.5f, 6.5f, 200, 78, TEXT("00E5FF"), 0, 0, 0, 1.9f),
				TEXT("Detonates a wide 6.5m electromagnetic pulse at range, dealing Magical lightning damage and shutting down caught enemies with a 1.9s stun.")),
			WithDesc(Row(S::E, TEXT("cyber_storm"), TEXT("Cyber Storm"), TEXT("cyclone_vortex"), TEXT("Uppercut"), Ma, TEXT("arcane"), 100, 11.2f, 13.5f, 6.2f, 225, 86, TEXT("00E5FF"), 0, 0, 3.8f),
				TEXT("Activates a swirling digital storm across a 6.2m area, dealing high Magical arcane damage while pulling enemies 3.8m toward the vortex core.")),
			WithDesc(Row(S::D, TEXT("holo_shield"), TEXT("Holo Shield"), TEXT("guardian_shield"), TEXT("Idle"), Ma, TEXT("arcane"), 85, 11.5f, 0.f, 5.2f, 120, 48, TEXT("00E5FF"), 0, 0, 0, 0, 0, 450),
				TEXT("Projects a reinforced holographic energy dome around Volt, jolting adjacent enemies for Magical damage while granting a heavy 6.5s protective shield.")),
			WithDesc(Row(S::R, TEXT("satellite_cannon"), TEXT("Satellite Cannon"), TEXT("orbital_beam"), TEXT("PowerSmash"), Ma, TEXT("lightning"), 215, 27.f, 16.5f, 8.f, 515, 205, TEXT("00E5FF"), 0, 0, 0, 1.6f),
				TEXT("Targets a long-range 16.5m orbital strike that fires after 0.36s across an 8.0m blast radius, dealing massive Magical lightning damage and stunning targets for 1.6s.")),
			WithDesc(Row(S::F, TEXT("space_fleet_call"), TEXT("Space Fleet Call"), TEXT("meteor_crash"), TEXT("PowerSmash"), Pu, TEXT("lightning"), 300, 64.f, 15.5f, 7.6f, 620, 265, TEXT("00E5FF"), 0, 3.8f, 0, 1.9f, 0, 0, 14.f),
				TEXT("Calls down a devastating orbital fleet bombardment after 0.36s that deals massive Pure lightning damage, knocks back 3.8m and stuns foes for 1.9s, and Awakens Volt for 14s (+30% Limit Break).")) });
		auto MakeCustomMelee = [](FKWSkillDef Sk, const TCHAR* MontageName, const TCHAR* VfxName, const TCHAR* VfxHex, float DefBreakPct, bool bOverdrive, const TCHAR* Desc)
		{
			Sk.Montage = FName(MontageName);
			Sk.Vfx = FName(VfxName);
			Sk.VfxColor = KWColors::Hex(VfxHex);
			Sk.DefenseBreakPctPerHit = DefBreakPct;
			Sk.bGrantsOverdrive = bOverdrive;
			Sk.Description = FText::FromString(Desc);
			return Sk;
		};
		auto Magnet = [](FKWSkillDef Sk, float Seconds, float BurstRadius)
		{
			Sk.MagnetSeconds = Seconds;
			Sk.MagnetBurstRadius = BurstRadius;
			Sk.StunImmuneSeconds = Seconds + 0.5f;	// also covers the wind-up
			return Sk;
		};
		Kits.Add(FName(TEXT("titan")), TArray<FKWSkillDef>{
			MakeCustomMelee(
				Row(S::Q, TEXT("piston_haymaker"), TEXT("Piston Haymaker"), TEXT("fist_flurry"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 70, 7.0f, 8.5f, 4.6f, 235, 92, TEXT("10B981"), 5.5f, 2.8f, 0, 0.7f),
				TEXT("AM_Kachi_TitanKiWave"), TEXT("NS_TitanPistonRush"), TEXT("10B981"), 0.f, false,
				TEXT("Rockets 5.5m forward behind a two-palm energy wave that tears through foes for Physical damage, blasting enemies back 2.8m (triggers Wall Slam) and stunning for 0.7s. Passive: every 3rd strike unleashes a 3.6m hydraulic cleave shockwave.")),
			MakeCustomMelee(
				Row(S::W, TEXT("seismic_rupture"), TEXT("Seismic Rupture"), TEXT("meteor_crash"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 85, 9.5f, 0.f, 5.8f, 245, 96, TEXT("10B981"), 0, 0, 0, 0.9f),
				TEXT("AM_Kachi_TitanQuake"), TEXT("NS_TitanSeismicSlam"), TEXT("10B981"), 0.f, false,
				TEXT("Draws energy down and drives a kneeling palm into the arena floor, shattering a 5.8m zone for Physical seismic damage and stunning every caught enemy for 0.9s.")),
			MakeCustomMelee(
				Row(S::E, TEXT("hydraulic_guard"), TEXT("Hydraulic Guard"), TEXT("guardian_shield"), TEXT("Idle"), Ma, TEXT("kinetic"), 80, 12.0f, 0.f, 5.4f, 175, 68, TEXT("10B981"), 0, 0, 3.2f, 0, 0, 330),
				TEXT("AM_Kachi_TitanKiField"), TEXT("NS_TitanSeismicSlam"), TEXT("F59E0B"), 0.f, false,
				TEXT("Pressurizes the hydraulic exo-frame into a heavy 6.5s barrier while firing an electromagnetic pulse that drags enemies 3.2m inward into melee brawling range.")),
			MakeCustomMelee(
				Row(S::D, TEXT("tectonic_uppercut"), TEXT("Tectonic Uppercut"), TEXT("meteor_crash"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 90, 9.8f, 7.5f, 5.0f, 285, 112, TEXT("10B981"), 4.5f, 3.4f, 0, 0.9f),
				TEXT("AM_Kachi_TitanUppercut"), TEXT("NS_TitanSeismicSlam"), TEXT("10B981"), 0.f, true,
				TEXT("Vaults 4.5m forward and erupts with a sky-shattering rising palm, dealing heavy Physical damage, launching foes 3.4m, stunning for 0.9s, and triggering 5.5s Overdrive.")),
			MakeCustomMelee(
				Row(S::R, TEXT("colossus_cataclysm"), TEXT("Colossus Cataclysm"), TEXT("meteor_crash"), TEXT("PowerSmash"), Ph, TEXT("kinetic"), 200, 27.f, 12.5f, 8.4f, 595, 245, TEXT("10B981"), 10.5f, 4.0f, 0, 1.3f),
				TEXT("AM_Kachi_TitanCataclysm"), TEXT("NS_TitanSeismicSlam"), TEXT("10B981"), 0.f, false,
				TEXT("Launches high overhead and drives both palms into the ground after 0.36s, unleashing a colossal 8.4m seismic shockwave dome for massive Physical damage, 4.0m knockback, and a 1.3s stun.")),
			Magnet(MakeCustomMelee(
				Row(S::F, TEXT("overclocked_juggernaut"), TEXT("Overclocked Juggernaut"), TEXT("meteor_crash"), TEXT("PowerSmash"), Pu, TEXT("kinetic"), 280, 62.f, 0.f, 14.f, 735, 315, TEXT("10B981"), 0, 0, 14.f, 1.3f, 380, 460, 14.f),
				TEXT("AM_Kachi_TitanKiBurst"), TEXT("NS_TitanSeismicSlam"), TEXT("F59E0B"), 0.f, true,
				TEXT("Turns both back reactors into a giant magnet: for 1.5s every enemy within 14m is dragged to Titan, then a Pure hydraulic slam hits everyone within 7.2m and stuns for 1.3s. Titan cannot be stunned during the pull, heals, raises a 460 shield and Awakens (+25% all stats, +30% Limit Break) for 14s to the PC Worth anthem.")), 1.5f, 7.2f) });
		Kits.Add(FName(TEXT("brutus")), TArray<FKWSkillDef>{
			MakeCustomMelee(
				Row(S::Q, TEXT("rupture_rush"), TEXT("Rupture Rush"), TEXT("blade_slash"), TEXT("PunchCombo"), Ph, TEXT("kinetic"), 65, 5.8f, 9.0f, 4.6f, 255, 102, TEXT("FF2E63"), 5.6f, 0, 0, 0, 110),
				TEXT("AM_Kachi_BrutusCleave"), TEXT("NS_BrutusCrimsonCleave"), TEXT("FF2E63"), 0.f, false,
				TEXT("Charges 5.6m forward sweeping the plasma executioner greataxe across a wide corridor for Physical damage while siphoning vitality. Passive: heals for 8% of hero damage dealt and deals +15% Execute damage to foes below 40% HP.")),
			MakeCustomMelee(
				Row(S::W, TEXT("executioner_whirlwind"), TEXT("Executioner Whirlwind"), TEXT("cyclone_vortex"), TEXT("SpinKick"), Ph, TEXT("kinetic"), 80, 8.8f, 0.f, 5.6f, 270, 108, TEXT("FF2E63"), 0, 0, 3.0f, 0, 125),
				TEXT("AM_Kachi_BrutusWhirlwind"), TEXT("NS_BrutusBloodWhirlwind"), TEXT("FF2E63"), 0.f, false,
				TEXT("Spins 720 degrees with the double-bladed greataxe extended, dragging nearby foes 3.0m inward and shredding them for heavy Physical damage while healing Brutus.")),
			MakeCustomMelee(
				Row(S::E, TEXT("warlord_chain_ram"), TEXT("Warlord Chain-Ram"), TEXT("blade_slash"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 85, 10.2f, 8.5f, 5.0f, 260, 102, TEXT("FF2E63"), 6.0f, 2.6f, 0, 1.1f),
				TEXT("AM_Kachi_BrutusCleave"), TEXT("NS_BrutusCrimsonCleave"), TEXT("F59E0B"), 0.f, false,
				TEXT("Lunges up to 6.0m leading with his spiked ripper claw-vambrace and greataxe haft, slamming enemies for Physical damage, knocking them back 2.6m, and stunning for 1.1s.")),
			MakeCustomMelee(
				Row(S::D, TEXT("sunder_cleave"), TEXT("Sunder Cleave"), TEXT("blade_slash"), TEXT("Uppercut"), Ph, TEXT("kinetic"), 85, 9.0f, 6.5f, 5.2f, 305, 118, TEXT("FF2E63"), 0, 0, 0, 0.6f),
				TEXT("AM_Kachi_BrutusCleave"), TEXT("NS_BrutusCrimsonCleave"), TEXT("FF2E63"), 0.16f, false,
				TEXT("Brings the plasma greataxe down in a crushing overhead split that shatters enemy Armor (-16% Defense Break for 6s), stuns for 0.6s, and deals +25% Execute damage to targets below 40% HP.")),
			MakeCustomMelee(
				Row(S::R, TEXT("guillotine_descent"), TEXT("Guillotine Descent"), TEXT("meteor_crash"), TEXT("PowerSmash"), Pu, TEXT("kinetic"), 195, 25.f, 12.0f, 7.4f, 650, 270, TEXT("FF2E63"), 9.5f, 3.2f, 0, 1.3f),
				TEXT("AM_Kachi_BrutusGuillotine"), TEXT("NS_BrutusCrimsonCleave"), TEXT("FF2E63"), 0.f, false,
				TEXT("Vaults skyward and slams the executioner greataxe down after 0.36s for devastating Pure damage (+25% Execute bonus vs enemies below 40% HP), 3.2m knockback, and a 1.3s stun.")),
			MakeCustomMelee(
				Row(S::F, TEXT("bloodforged_rampage"), TEXT("Bloodforged Rampage"), TEXT("cyclone_vortex"), TEXT("PowerSmash"), Pu, TEXT("kinetic"), 275, 60.f, 0.f, 6.8f, 790, 340, TEXT("FF2E63"), 0, 0, 3.8f, 0, 400, 400, 14.f),
				TEXT("AM_Kachi_BrutusWhirlwind"), TEXT("NS_BrutusBloodWhirlwind"), TEXT("FF2E63"), 0.f, true,
				TEXT("Erupts in a berserk crimson plasma cyclone pulling enemies 3.8m inward for colossal Pure damage, restoring massive HP & Shield, triggering Overdrive, and Awakening (+25% all stats, +30% Limit Break) for 14s.")) });
		KWNewHeroes::AddKits(Kits);
		for (TPair<FName, TArray<FKWSkillDef>>& Pair : Kits)
		{
			TuneSkillDamage(Pair.Key, Pair.Value);
			TuneSkillMana(Pair.Key, Pair.Value);
		}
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

bool UKWHeroData::IsMeleeCarryClass(FName ClassId)
{
	const FKWHeroClassDef D = GetClassDef(ClassId);
	return (D.Classification == EKWHeroAttr::Agility || D.Classification == EKWHeroAttr::Intelligence) && D.AttackRange < 6.f;
}

namespace
{
	/** Balance row of one hero: basic skills, ultimates (R / F), attack damage. Checked with kw.TestDamage. */
	struct FKWHeroTuning { const TCHAR* Id; float Skill; float Ult; float Attack; };
	const FKWHeroTuning HeroTuning[] =
	{
		//                    skill  ult    attack
		{ TEXT("kachi"),      0.72f, 0.65f, 0.90f },
		{ TEXT("ryuji"),      0.64f, 0.57f, 0.88f },
		{ TEXT("kage"),       0.60f, 0.53f, 0.80f },
		{ TEXT("nova"),       0.80f, 0.72f, 1.00f },
		{ TEXT("vex"),        0.55f, 0.49f, 1.00f },
		{ TEXT("freya"),      0.58f, 0.51f, 1.00f },
		{ TEXT("volt"),       0.74f, 0.66f, 1.00f },
		{ TEXT("seraphina"),  0.92f, 0.83f, 1.00f },
		{ TEXT("ignis"),      0.63f, 0.56f, 1.00f },
		{ TEXT("brutus"),     0.61f, 0.55f, 1.00f },
		{ TEXT("titan"),      0.66f, 0.60f, 1.00f },
		{ TEXT("aegis"),      0.68f, 0.61f, 1.00f },
		// KWNewHeroes.cpp
		{ TEXT("reaper"),     0.84f, 0.75f, 1.00f },
		{ TEXT("vanguard"),   0.8245f, 0.7469f, 0.97f },	// -3% all damage (2026-12-22)
		{ TEXT("havoc"),      0.82f, 0.73f, 1.00f },
		{ TEXT("azure"),      0.85f, 0.77f, 1.00f },
		{ TEXT("shogun"),     0.83f, 0.75f, 1.00f },
		{ TEXT("sylvan"),     0.95f, 0.85f, 1.00f },
		{ TEXT("glacia"),     0.80f, 0.72f, 1.00f },
		{ TEXT("nightshade"), 0.84f, 0.75f, 0.80f },
		{ TEXT("tigra"),      0.78f, 0.70f, 0.90f },
		{ TEXT("maverick"),   0.97f, 0.88f, 1.00f },
		{ TEXT("pulsar"),     0.72f, 0.64f, 1.00f },
		{ TEXT("stella"),     0.76f, 0.67f, 1.00f },
		{ TEXT("ember"),      0.53f, 0.47f, 1.00f },
		{ TEXT("jade"),       0.92f, 0.83f, 1.00f },
		{ TEXT("raven"),      0.74f, 0.66f, 1.00f },
	};

	const FKWHeroTuning& FindTuning(FName ClassId)
	{
		for (const FKWHeroTuning& T : HeroTuning)
		{
			if (ClassId == T.Id) return T;
		}
		return HeroTuning[0];
	}
}

float UKWHeroData::SkillDamageTuning(FName ClassId, EKWSkillSlot Slot)
{
	const FKWHeroTuning& T = FindTuning(ClassId);
	return Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F ? T.Ult : T.Skill;
}

float UKWHeroData::AttackTuning(FName ClassId)
{
	return FindTuning(ClassId).Attack;
}

float UKWHeroData::MaxHeroHitPct(EKWSkillSlot Slot)
{
	switch (Slot)
	{
	case EKWSkillSlot::F: return 0.50f;
	case EKWSkillSlot::R: return 0.45f;
	default: return 0.30f;
	}
}

bool UKWHeroData::IsSupportClass(FName ClassId)
{
	if (ClassId == TEXT("seraphina"))
	{
		return true;
	}
	const FKWHeroClassDef* D = GetClasses().FindByPredicate([ClassId](const FKWHeroClassDef& C) { return C.Id == ClassId; });
	return D && D->bSupport;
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
