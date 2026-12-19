// Kachi Wars - skills of the 15 new heroes. Base / per-rank damage is before the tuning row in KWHeroData.cpp.
#include "KWNewHeroes.h"

#define T_(S) TEXT(S)

void KWNewHeroes::AddKits(TMap<FName, TArray<FKWSkillDef>>& Kits)
{
	using enum EKWSkillSlot;
	using enum EKWSkillShape;
	using Move = EKWSkillMove;
	using Ally = EKWAllyScope;
	using Dot = EKWDotKind;
	using At = EKWVfxAnchor;
	const EKWDamageType Ph = EKWDamageType::Physical, Ma = EKWDamageType::Magical, Pu = EKWDamageType::Pure;
	const EKWDamageType No = EKWDamageType::Heal; // deals no damage

	//     slot, id, name, shape, damage, element, audio, mana, cooldown, range, radius, base, per rank

	AddKit(Kits, T_("reaper"), T_("DC2626"),
		{ { T_("ScytheSpin"), T_("BrutusCleave") }, { T_("ScytheReap"), T_("BrutusCleave") }, { T_("ScytheReap"), T_("BrutusCleave") }, { T_("ScytheReap"), T_("D") }, { T_("ScytheSpin"), T_("BrutusWhirlwind") }, { T_("ScytheReap"), T_("BrutusGuillotine") } },
		{
			FSkill(Q, T_("crimson_sweep"), T_("Crimson Sweep"), GroundCircle, Ph, T_("kinetic"), T_("blade_slash"), 65, 6.2f, 4.5f, 4.6f, 215, 84).Dot(Dot::Bleed, 0.30f, 3.f)
				.Fx(T_("NS_BrutusCrimsonCleave"), At::Impact).Swing(0.06f, 0.f, 0.f, 0.f, 136.f).Fx(T_("NS_HitImpact"), At::Impact, 1.2f, 0.5f, T_("7F1D1D")),
			FSkill(W, T_("soul_hook"), T_("Soul Hook"), GroundCircle, Ph, T_("shadow"), T_("dark_chain"), 80, 9.5f, 8.f, 4.8f, 185, 72).Pull(5.f)
				.Fx(T_("NS_Death"), At::Impact, 0.8f, 0.8f, T_("7F1D1D")).Fx(T_("NS_BasicProjectile"), At::Travel, 1.3f),
			FSkill(E, T_("grave_step"), T_("Grave Step"), DashCorridor, Ph, T_("shadow"), T_("blade_slash"), 80, 9.f, 5.f, 4.2f, 205, 80).Dash(5.f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.2f).Fx(T_("NS_BrutusCrimsonCleave"), At::Impact, 0.9f, 0.8f, T_("450A0A")).Swing(0.f, 0.f, 0.f, 0.f, 40.f),
			FSkill(D, T_("blood_pact"), T_("Blood Pact"), SelfCircle, No, T_("shadow"), T_("guardian_shield"), 80, 12.f, 0.f, 3.f).Shield(300).AttackSpeed(0.40f, 5.f)
				.Fx(T_("NS_PowerEnhancement"), At::Caster).Fx(T_("NS_Parry"), At::Caster, 0.9f, 0.7f, T_("7F1D1D")),
			FSkill(R, T_("harvest_moon"), T_("Harvest Moon"), SelfCircle, Ph, T_("kinetic"), T_("cyclone_vortex"), 195, 25.f, 0.f, 7.f, 600, 245).HealPerHero(170)
				.Fx(T_("NS_BrutusBloodWhirlwind"), At::Caster, 1.25f).Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 1.f, T_("7F1D1D"), 0.9f),
			FSkill(F, T_("reapers_verdict"), T_("Reaper's Verdict"), GroundCircle, Pu, T_("shadow"), T_("blade_slash"), 275, 60.f, 7.f, 3.f, 800, 340).Execute(0.40f, 0.35f)
				.Fx(T_("NS_BrutusCrimsonCleave"), At::Impact, 1.6f, 1.8f).Swing(0.f, 0.f, 0.f, 0.f, 40.f).Fx(T_("NS_Death"), At::Impact, 1.2f).Fx(T_("NS_CritImpact"), At::Impact, 1.6f, 1.f, T_("FCA5A5")),
		});

	AddKit(Kits, T_("vanguard"), T_("38BDF8"),
		{ { T_("MechRush"), T_("TitanKiWave") }, { T_("MechMelt"), T_("TitanQuake") }, { T_("MechRush"), T_("TitanUppercut") }, { T_("MechMelt"), T_("TitanKiField") }, { T_("MechSlam"), T_("TitanCataclysm") }, { T_("MechMelt"), T_("TitanKiBurst") } },
		{
			FSkill(Q, T_("rocket_jab"), T_("Rocket Jab"), DashCorridor, Ph, T_("kinetic"), T_("fist_flurry"), 70, 7.f, 5.f, 4.4f, 225, 88).Dash(5.f).Knock(2.6f)
				.Fx(T_("NS_TitanPistonRush"), At::DashStart).Fx(T_("NS_KnockbackStrike"), At::Impact, 0.9f),
			FSkill(W, T_("reactor_vent"), T_("Reactor Vent"), SelfCircle, Ma, T_("lightning"), T_("lightning_emp"), 85, 9.5f, 0.f, 5.6f, 195, 76).Slow(0.30f, 2.5f)
				.Fx(T_("NS_Parry"), At::Caster, 1.2f, 0.9f).Fx(T_("NS_ThunderSurge"), At::Caster, 0.8f),
			FSkill(E, T_("titan_grip"), T_("Titan Grip"), GroundCircle, Ph, T_("kinetic"), T_("fist_flurry"), 85, 11.f, 6.f, 4.4f, 175, 68).Pull(4.f).Stun(1.f)
				.Fx(T_("NS_TitanSeismicSlam"), At::Impact, 0.8f).Fx(T_("NS_Parry"), At::Impact, 1.f, 0.6f, T_("F97316")),
			FSkill(D, T_("armor_overload"), T_("Armor Overload"), SelfCircle, No, T_("kinetic"), T_("guardian_shield"), 90, 13.f, 0.f, 3.f).Shield(440).TeamDef(20.f, 4.f, 8.f)
				.Fx(T_("NS_PowerEnhancement"), At::Caster, 1.2f).Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 2.67f, T_("F1F5F9"), 0.8f),
			FSkill(R, T_("meteor_knuckle"), T_("Meteor Knuckle"), SkyStrike, Ph, T_("kinetic"), T_("meteor_crash"), 200, 27.f, 11.f, 7.6f, 575, 235).Dash(9.5f).Stun(1.3f)
				.Fx(T_("NS_MeteorCrash"), At::Telegraph, 1.f, 1.f, T_("F97316")).Fx(T_("NS_TitanSeismicSlam"), At::Impact, 1.3f),
			FSkill(F, T_("core_meltdown"), T_("Core Meltdown"), SelfCircle, Pu, T_("kinetic"), T_("meteor_crash"), 280, 62.f, 0.f, 7.2f, 720, 305).Knock(4.2f).Shield(560)
				.Fx(T_("NS_CoreExplosion"), At::Caster, 1.f, 1.f, T_("F97316")).Fx(T_("NS_TitanSeismicSlam"), At::Caster, 1.1f).Fx(T_("NS_GroundSmash"), At::Caster, 0.8f, 0.7f, T_("64748B")),
		});

	AddKit(Kits, T_("havoc"), T_("A3C93A"),
		{ { T_("CannonSkill"), T_("GunSkill") }, { T_("CannonSkill"), T_("GunSkill") }, { T_("CannonSkill"), T_("GunSkill") }, { T_("CannonSkill"), T_("GunSkill") }, { T_("CannonUlt"), T_("GunUlt") }, { T_("CannonUlt"), T_("GunUlt") } },
		{
			FSkill(Q, T_("cannon_shot"), T_("Cannon Shot"), GroundCircle, Ph, T_("fire"), T_("projectile_barrage"), 70, 6.f, 11.5f, 3.4f, 225, 88).Knock(2.2f)
				.Fx(T_("NS_BolterBurst"), At::DashStart).Fx(T_("NS_GroundSmash"), At::Impact, 0.9f, 1.f, T_("F59E0B")),
			FSkill(W, T_("napalm_barrage"), T_("Napalm Barrage"), GroundCircle, Ma, T_("fire"), T_("flame_wave"), 95, 10.f, 11.f, 5.4f, 175, 68).Dot(Dot::Burn, 0.60f, 4.f)
				.Fx(T_("NS_EmberMissile"), At::DashStart, 1.f, 1.f, T_("F97316"), 0.55f).Fx(T_("NS_CoreExplosion"), At::Impact, 0.7f, 1.f, T_("F97316")).Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, T_("EA580C"), 2.f),
			FSkill(E, T_("recoil_blast"), T_("Recoil Blast"), DashCorridor, Ph, T_("fire"), T_("projectile_barrage"), 80, 11.f, 5.f, 4.f, 180, 70).Dash(5.f, Move::DashBack).Knock(3.f)
				.Fx(T_("NS_GroundSmash"), At::Caster, 1.1f).Fx(T_("NS_CritImpact"), At::Caster, 1.4f, 0.6f, T_("F59E0B")),
			FSkill(D, T_("bunker_down"), T_("Bunker Down"), SelfCircle, No, T_("kinetic"), T_("guardian_shield"), 85, 12.5f, 0.f, 3.f).Shield(320).Overdrive()
				.Fx(T_("NS_Parry"), At::Caster, 1.1f).Fx(T_("NS_PowerEnhancement"), At::Caster, 0.9f, 1.f, T_("F59E0B")),
			FSkill(R, T_("carpet_bombing"), T_("Carpet Bombing"), SkyStrike, Ph, T_("fire"), T_("meteor_crash"), 210, 26.f, 14.f, 8.f, 590, 240).Slow(0.35f, 2.5f)
				.Fx(T_("NS_MeteorCrash"), At::Telegraph, 1.1f).Fx(T_("NS_GroundSmash"), At::Impact, 1.3f, 1.f, T_("F59E0B")).Fx(T_("NS_PillarBreak"), At::Impact, 1.f, 0.7f),
			FSkill(F, T_("doomsday_round"), T_("Doomsday Round"), SkyStrike, Pu, T_("fire"), T_("orbital_beam"), 290, 64.f, 14.f, 6.f, 690, 290).Stun(1.4f)
				.Fx(T_("NS_MeteorCrash"), At::Telegraph, 1.4f, 0.8f, T_("EF4444")).Fx(T_("NS_CoreExplosion"), At::Impact, 1.1f, 1.1f, T_("F97316")),
		});

	AddKit(Kits, T_("azure"), T_("3B82F6"),
		{ { T_("KnightThrust"), T_("KatanaBasic"), T_("A2") }, { T_("KnightJudgement"), T_("D") }, { T_("KnightThrust"), T_("Q") }, { T_("KnightJudgement"), T_("TitanKiField") }, { T_("KnightJudgement"), T_("GreatswordSlam") }, { T_("KnightJudgement"), T_("F") } },
		{
			FSkill(Q, T_("azure_cleave"), T_("Azure Cleave"), GroundCircle, Ph, T_("kinetic"), T_("blade_slash"), 65, 6.f, 3.5f, 4.4f, 225, 88)
				.Fx(T_("NS_BrutusCrimsonCleave"), At::Impact).Swing(0.f, 0.f, 0.f, 0.f, 88.f).Fx(T_("NS_HitImpact"), At::Impact, 1.2f, 0.5f, T_("BFDBFE")),
			FSkill(W, T_("shield_of_dawn"), T_("Shield of Dawn"), SelfCircle, No, T_("holy"), T_("guardian_shield"), 95, 13.f, 0.f, 3.f).Shield(260, Ally::SelfAndNearby, 7.f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 2.33f, T_("FDE68A"), 1.f).Fx(T_("NS_Parry"), At::Caster, 1.2f),
			FSkill(E, T_("kings_charge"), T_("King's Charge"), DashCorridor, Ph, T_("kinetic"), T_("blade_slash"), 85, 10.5f, 6.f, 4.2f, 185, 72).Dash(6.f).Stun(0.9f)
				.Fx(T_("NS_TitanPistonRush"), At::DashStart).Fx(T_("NS_Parry"), At::Impact, 1.f, 0.7f, T_("FDE68A")),
			FSkill(D, T_("taunting_banner"), T_("Taunting Banner"), SelfCircle, Ma, T_("holy"), T_("cyclone_vortex"), 85, 11.f, 0.f, 6.f, 160, 62).Pull(3.5f).Slow(0.30f, 2.f)
				.Fx(T_("NS_HammerQuake"), At::Caster, 0.6f).Fx(T_("NS_LevelUp"), At::Caster, 0.9f, 0.4f, T_("FDE68A")),
			FSkill(R, T_("judgement_blade"), T_("Judgement Blade"), SkyStrike, Ph, T_("holy"), T_("blade_slash"), 200, 27.f, 10.f, 7.f, 560, 230).Stun(1.3f)
				.Fx(T_("NS_GpuLaser"), At::SkyBeam, 2.2f, 1.f, T_("93C5FD"), 0.7f).Fx(T_("NS_HammerQuake"), At::Impact, 1.1f).Fx(T_("NS_Respawn"), At::Impact, 1.1f, 0.5f, T_("FDE68A")),
			FSkill(F, T_("azure_sanctum"), T_("Azure Sanctum"), SelfCircle, Pu, T_("holy"), T_("recovery_field"), 285, 64.f, 0.f, 7.5f, 620, 260).Heal(380, Ally::SelfAndNearby, 8.f).TeamDef(40.f, 5.f, 8.f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 1.f, nullptr, 2.f).Fx(T_("NS_PowerEnhancement"), At::Caster, 1.7f, 1.f, T_("FDE68A")).Fx(T_("NS_Respawn"), At::Caster, 1.3f, 0.6f),
		});

	AddKit(Kits, T_("shogun"), T_("EF4444"),
		{ { T_("OdachiDraw"), T_("GreatswordSpin") }, { T_("OdachiDragon"), T_("GreatswordSlam") }, { T_("OdachiDraw"), T_("GreatswordSpin") }, { T_("OdachiDraw"), T_("D") }, { T_("OdachiDragon"), T_("GreatswordSlam") }, { T_("OdachiCuts"), T_("GreatswordSpin") } },
		{
			FSkill(Q, T_("iaido_draw"), T_("Iaido Draw"), DashCorridor, Ph, T_("kinetic"), T_("blade_slash"), 65, 6.2f, 5.f, 4.f, 230, 90).Dash(5.f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.1f).Fx(T_("NS_CritImpact"), At::Impact, 1.2f, 0.6f, T_("FCA5A5")),
			FSkill(W, T_("rising_dragon"), T_("Rising Dragon"), GroundCircle, Ph, T_("fire"), T_("flame_wave"), 85, 10.f, 4.f, 4.4f, 190, 74).Stun(0.9f)
				.Fx(T_("NS_LevelUp"), At::Impact, 1.3f, 0.6f).Fx(T_("NS_GroundSmash"), At::Impact, 0.8f, 1.f, T_("F97316")),
			FSkill(E, T_("crescent_wave"), T_("Crescent Wave"), GroundCircle, Ph, T_("kinetic"), T_("blade_slash"), 80, 8.5f, 9.f, 4.f, 215, 84)
				.Fx(T_("NS_BrutusCrimsonCleave"), At::Impact, 1.f, 1.f, T_("FACC15")).Swing(0.f, 0.f, 0.f, 0.f, 165.f).Fx(T_("NS_BasicProjectile"), At::Travel, 1.6f),
			FSkill(D, T_("war_cry"), T_("War Cry"), SelfCircle, No, T_("fire"), T_("time_warp"), 80, 12.5f, 0.f, 3.f).Overdrive().StunImmune(2.f)
				.Fx(T_("NS_PowerEnhancement"), At::Caster, 1.3f).Fx(T_("NS_GroundSmash"), At::Caster, 0.7f, 1.f, T_("FACC15")),
			FSkill(R, T_("dragon_descent"), T_("Dragon Descent"), SkyStrike, Ph, T_("fire"), T_("meteor_crash"), 205, 26.f, 11.f, 7.2f, 560, 230).Dash(9.f).Stun(1.2f).Dot(Dot::Burn, 0.25f, 3.f)
				.Fx(T_("NS_MeteorCrash"), At::Telegraph, 1.1f).Fx(T_("NS_KnockbackStrike"), At::Impact, 1.1f).Fx(T_("NS_GroundSmash"), At::Impact, 1.2f),
			FSkill(F, T_("thousand_cuts"), T_("Thousand Cuts"), SelfCircle, Pu, T_("kinetic"), T_("blade_slash"), 285, 62.f, 0.f, 6.8f, 780, 330).Execute(0.25f, 0.35f)
				.Fx(T_("NS_CrimsonSlashCombo"), At::Caster, 1.2f).Swing(0.05f, 0.f, -40.f, 0.f, 165.f).Fx(T_("NS_CritImpact"), At::Caster, 1.6f, 0.8f)
				.Fx(T_("NS_BrutusCrimsonCleave"), At::Caster, 1.4f).Swing(0.36f, 0.f, 0.f, 0.f, 136.f),
		});

	AddKit(Kits, T_("sylvan"), T_("22C55E"),
		{ { T_("BowSkill"), T_("GunSkill") }, { T_("BowSkill"), T_("GunSkill") }, { T_("BowSkill"), T_("W") }, { T_("BowSkill"), T_("GunSkill") }, { T_("BowUlt"), T_("GunUlt") }, { T_("BowUlt"), T_("GunUlt") } },
		{
			FSkill(Q, T_("piercing_arrow"), T_("Piercing Arrow"), LineShot, Ph, T_("kinetic"), T_("projectile_barrage"), 65, 6.f, 13.f, 1.2f, 235, 92)
				.Fx(T_("NS_VerdantArrowShot"), At::DashStart).Fx(T_("NS_FlashStep"), At::DashStart, 0.8f),
			FSkill(W, T_("thorn_snare"), T_("Thorn Snare"), GroundCircle, Ma, T_("arcane"), T_("dark_chain"), 90, 10.5f, 11.f, 5.f, 160, 62).Slow(0.45f, 2.5f).Stun(0.6f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, nullptr, 1.6f).Fx(T_("NS_PillarBreak"), At::Impact, 0.8f, 0.8f, T_("4D7C0F")),
			FSkill(E, T_("leaf_step"), T_("Leaf Step"), DashCorridor, No, T_("kinetic"), T_("time_warp"), 60, 11.f, 5.f, 3.f).Dash(5.f, Move::DashBack).MoveSpeed(0.25f, 2.5f)
				.Fx(T_("NS_FlashStep"), At::DashStart),
			FSkill(D, T_("eagle_volley"), T_("Eagle Volley"), GroundCircle, Ph, T_("kinetic"), T_("projectile_barrage"), 85, 9.5f, 12.f, 6.2f, 235, 90)
				.Fx(T_("NS_BasicProjectile"), At::SkyBeam, 1.6f, 1.f, nullptr, 0.25f).Fx(T_("NS_GroundSmash"), At::Impact, 0.9f, 1.f, T_("FACC15")),
			FSkill(R, T_("forest_barrage"), T_("Forest Barrage"), SkyStrike, Ph, T_("kinetic"), T_("projectile_barrage"), 200, 25.f, 15.f, 7.5f, 610, 250)
				.Fx(T_("NS_MeteorCrash"), At::Telegraph, 0.9f).Fx(T_("NS_TribalArrowRain"), At::Impact).Fx(T_("NS_LevelUp"), At::Impact, 1.2f, 0.7f, T_("86EFAC")),
			FSkill(F, T_("heart_of_the_wild"), T_("Heart of the Wild"), GroundCircle, Ph, T_("arcane"), T_("recovery_field"), 275, 62.f, 13.f, 6.6f, 700, 295).Overdrive().Heal(320, Ally::SelfOnly)
				.Fx(T_("NS_Respawn"), At::Impact, 1.5f, 0.8f).Fx(T_("NS_PowerEnhancement"), At::Caster, 1.2f, 0.5f),
		});

	AddKit(Kits, T_("glacia"), T_("7DD3FC"),
		{ { T_("BowSkill"), T_("GunSkill") }, { T_("BowSkill"), T_("GunSkill") }, { T_("BowSkill"), T_("Q") }, { T_("BowSkill"), T_("GunSkill") }, { T_("BowUlt"), T_("GunUlt") }, { T_("BowUlt"), T_("GunUlt") } },
		{
			FSkill(Q, T_("ice_arrow"), T_("Ice Arrow"), GroundCircle, Ph, T_("ice"), T_("ice_shatter"), 65, 6.2f, 13.f, 3.f, 210, 82).Slow(0.35f, 2.f)
				.Fx(T_("NS_BasicProjectile"), At::Travel, 1.5f).Fx(T_("NS_HitImpact"), At::Impact, 1.5f, 0.8f, T_("E0F2FE")),
			FSkill(W, T_("frozen_ground"), T_("Frozen Ground"), GroundCircle, Ma, T_("ice"), T_("ice_shatter"), 90, 10.f, 11.5f, 5.8f, 175, 68).Slow(0.40f, 3.f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, nullptr, 2.f).Fx(T_("NS_BlizzardBurst"), At::Impact, 0.7f),
			FSkill(E, T_("glacial_slide"), T_("Glacial Slide"), DashCorridor, Ph, T_("ice"), T_("ice_shatter"), 75, 10.f, 5.f, 3.6f, 150, 58).Dash(5.f).Slow(0.30f, 2.f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.2f).Fx(T_("NS_CritImpact"), At::Impact, 0.8f, 0.7f, T_("E0F2FE")),
			FSkill(D, T_("shatter_shot"), T_("Shatter Shot"), GroundCircle, Ph, T_("ice"), T_("ice_shatter"), 85, 9.f, 12.5f, 3.6f, 235, 92).VsControlled(0.25f)
				.Fx(T_("NS_BasicProjectile"), At::Travel, 1.9f, 1.f, T_("E0F2FE")).Fx(T_("NS_PillarBreak"), At::Impact, 0.9f).Fx(T_("NS_CritImpact"), At::Impact, 1.2f, 0.6f),
			FSkill(R, T_("blizzard_rain"), T_("Blizzard Rain"), SkyStrike, Ma, T_("ice"), T_("meteor_crash"), 205, 26.f, 15.f, 8.f, 560, 230).Slow(0.50f, 3.f)
				.Fx(T_("NS_MeteorCrash"), At::Telegraph).Fx(T_("NS_BlizzardBurst"), At::Impact).Fx(T_("NS_PillarBreak"), At::Impact, 1.f, 0.6f),
			FSkill(F, T_("absolute_zero"), T_("Absolute Zero"), GroundCircle, Pu, T_("ice"), T_("ice_shatter"), 285, 64.f, 13.f, 6.4f, 620, 260).Stun(1.6f)
				.Fx(T_("NS_Parry"), At::Impact, 1.8f).Fx(T_("NS_CoreExplosion"), At::Impact, 0.8f, 0.9f).Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, T_("E0F2FE"), 1.6f),
		});

	AddKit(Kits, T_("nightshade"), T_("8B5CF6"),
		{ { T_("TwinDash"), T_("KarambitBasic"), T_("A3") }, { T_("TwinUlt"), T_("KarambitBasic"), T_("A2") }, { T_("TwinDash"), T_("FlashStep") }, { T_("TwinDash"), T_("KarambitBasic"), T_("A1") }, { T_("TwinDash"), T_("R") }, { T_("TwinUlt"), T_("F") } },
		{
			FSkill(Q, T_("shadow_slash"), T_("Shadow Slash"), DashCorridor, Ph, T_("shadow"), T_("blade_slash"), 65, 5.8f, 5.5f, 3.8f, 225, 88).Dash(5.5f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.2f).Fx(T_("NS_VioletSlashes"), At::Impact, 0.8f).Swing(0.f, 0.f, 81.f, 0.f, 101.f),
			FSkill(W, T_("poison_edge"), T_("Poison Edge"), GroundCircle, Ph, T_("shadow"), T_("blade_slash"), 80, 9.f, 5.5f, 4.2f, 180, 70).Dot(Dot::Poison, 0.60f, 4.f)
				.Fx(T_("NS_VioletSlashes"), At::Impact, 0.7f, 1.f, T_("84CC16")).Swing(0.f, 0.f, 116.f, 0.f, 137.f).Fx(T_("NS_HitImpact"), At::Impact, 1.3f, 0.6f),
			FSkill(E, T_("night_step"), T_("Night Step"), DashCorridor, No, T_("shadow"), T_("time_warp"), 70, 12.f, 6.f, 3.f).Dash(6.f, Move::Blink).StunImmune(1.f).MoveSpeed(0.25f, 2.5f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.4f).Fx(T_("NS_Parry"), At::Impact, 0.7f, 0.6f, T_("312E81")),
			FSkill(D, T_("silent_mark"), T_("Silent Mark"), GroundCircle, Ph, T_("shadow"), T_("dark_chain"), 80, 9.f, 6.5f, 3.4f, 195, 76).Mark(3, 0.12f, 5.f)
				.Fx(T_("NS_BasicProjectile"), At::Travel, 1.1f).Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 0.7f, T_("C4B5FD"), 1.2f),
			FSkill(R, T_("moonless_execution"), T_("Moonless Execution"), DashCorridor, Ph, T_("shadow"), T_("blade_slash"), 190, 24.f, 8.f, 4.2f, 620, 255).Dash(8.f).KillRefund(0.5f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.7f).Fx(T_("NS_FistFlurry"), At::DashStart, 1.1f, 1.f, T_("312E81")).Fx(T_("NS_CritImpact"), At::Impact, 1.7f, 1.f, T_("C4B5FD")),
			FSkill(F, T_("curtain_of_night"), T_("Curtain of Night"), SelfCircle, Pu, T_("shadow"), T_("cyclone_vortex"), 275, 60.f, 0.f, 7.f, 680, 285).Slow(0.40f, 3.f).Heal(300, Ally::SelfOnly)
				.Fx(T_("NS_Death"), At::Caster, 1.4f, 1.f, T_("312E81")).Fx(T_("NS_VioletSlashes"), At::Caster, 1.3f).Swing(0.f, 0.f, 116.f, 0.f, 68.f).Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 1.f, T_("4C1D95"), 2.5f),
		});

	AddKit(Kits, T_("tigra"), T_("F97316"),
		{ { T_("TigerPounce"), T_("Q") }, { T_("TigerUlt"), T_("ClawBasic"), T_("A3") }, { T_("TigerPounce"), T_("E") }, { T_("TigerUlt"), T_("D") }, { T_("TigerPounce"), T_("R") }, { T_("TigerUlt"), T_("F") } },
		{
			FSkill(Q, T_("pounce"), T_("Pounce"), GroundCircle, Ph, T_("kinetic"), T_("fist_flurry"), 65, 6.f, 7.f, 3.8f, 220, 86).Dash(5.5f)
				.Fx(T_("NS_FistFlurry"), At::DashStart, 0.9f).Fx(T_("NS_GroundSmash"), At::Impact, 0.8f),
			FSkill(W, T_("claw_frenzy"), T_("Claw Frenzy"), SelfCircle, Ph, T_("kinetic"), T_("blade_slash"), 80, 9.5f, 0.f, 4.4f, 195, 76).Overdrive()
				.Fx(T_("NS_CrimsonSlashCombo"), At::Caster, 0.8f).Swing(0.12f, 0.f, 55.f, 0.f, 95.f).Fx(T_("NS_HitImpact"), At::Caster, 1.4f, 0.8f, T_("FACC15")),
			FSkill(E, T_("savage_uppercut"), T_("Savage Uppercut"), GroundCircle, Ph, T_("kinetic"), T_("fist_flurry"), 80, 9.5f, 4.f, 3.8f, 180, 70).Stun(0.9f)
				.Fx(T_("NS_LevelUp"), At::Impact, 1.f, 0.6f).Fx(T_("NS_CritImpact"), At::Impact, 1.3f, 0.7f, T_("FACC15")),
			FSkill(D, T_("tiger_roar"), T_("Tiger Roar"), SelfCircle, Ma, T_("kinetic"), T_("time_warp"), 80, 11.f, 0.f, 5.6f, 150, 58).Slow(0.35f, 2.5f).Shield(220)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 1.f, T_("FACC15"), 0.8f).Fx(T_("NS_Parry"), At::Caster, 1.3f, 0.8f),
			FSkill(R, T_("predator_rush"), T_("Predator Rush"), DashCorridor, Ph, T_("kinetic"), T_("fist_flurry"), 190, 25.f, 9.f, 4.4f, 550, 225).Dash(9.f).Dot(Dot::Bleed, 0.30f, 3.f)
				.Fx(T_("NS_FistFlurry"), At::DashStart, 1.4f).Fx(T_("NS_BrutusCrimsonCleave"), At::Impact, 1.2f, 1.2f, T_("EF4444")).Swing(0.11f, 0.f, 0.f, 0.f, 15.f).Fx(T_("NS_GroundSmash"), At::Impact),
			FSkill(F, T_("beast_unleashed"), T_("Beast Unleashed"), SelfCircle, Pu, T_("kinetic"), T_("fist_flurry"), 275, 60.f, 0.f, 6.4f, 720, 305).HealByDamage(0.35f)
				.Fx(T_("NS_KnockbackStrike"), At::Caster, 1.3f, 1.f, T_("FACC15")).Fx(T_("NS_GroundSmash"), At::Caster, 1.3f).Fx(T_("NS_PowerEnhancement"), At::Caster, 1.4f, 0.6f),
		});

	AddKit(Kits, T_("maverick"), T_("FACC15"),
		{ { T_("PistolFan"), T_("GunSkill") }, { T_("PistolFan"), T_("GunSkill") }, { T_("PistolFan"), T_("GunSkill") }, { T_("PistolFan"), T_("GunSkill") }, { T_("PistolUlt"), T_("GunUlt") }, { T_("PistolUlt"), T_("GunUlt") } },
		{
			FSkill(Q, T_("double_tap"), T_("Double Tap"), GroundCircle, Ph, T_("kinetic"), T_("projectile_barrage"), 50, 4.6f, 10.f, 3.f, 180, 70)
				.Fx(T_("NS_BasicProjectile"), At::Travel, 1.1f).Fx(T_("NS_HitImpact"), At::Impact, 1.2f, 0.6f, T_("FFFBEB")),
			FSkill(W, T_("tumble_shot"), T_("Tumble Shot"), DashCorridor, Ph, T_("kinetic"), T_("projectile_barrage"), 70, 6.5f, 4.5f, 3.6f, 185, 72).Dash(4.5f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 0.9f).Fx(T_("NS_BasicProjectile"), At::Travel, 1.2f, 1.f, T_("FFFBEB")).Fx(T_("NS_HitImpact"), At::Impact, 1.f, 0.7f),
			FSkill(E, T_("flash_bang"), T_("Flash Bang"), GroundCircle, Ma, T_("lightning"), T_("lightning_emp"), 85, 11.f, 10.f, 4.6f, 140, 54).Stun(1.f)
				.Fx(T_("NS_Parry"), At::Impact, 1.6f, 0.8f, T_("FFFBEB")).Fx(T_("NS_LevelUp"), At::Impact, 1.f, 0.5f),
			FSkill(D, T_("reload"), T_("Reload"), SelfCircle, No, T_("kinetic"), T_("time_warp"), 70, 12.f, 0.f, 3.f).Overdrive().Crits(2)
				.Fx(T_("NS_PowerEnhancement"), At::Caster, 0.9f).Fx(T_("NS_HitImpact"), At::Caster, 1.f, 0.6f),
			FSkill(R, T_("bullet_storm"), T_("Bullet Storm"), SelfCircle, Ph, T_("kinetic"), T_("projectile_barrage"), 195, 25.f, 0.f, 8.f, 590, 240)
				.Fx(T_("NS_BolterBurst"), At::Caster, 1.2f).Fx(T_("NS_GroundSmash"), At::Caster, 1.1f, 1.f, T_("F97316")).Fx(T_("NS_HitImpact"), At::Caster, 1.6f, 0.8f, T_("FFFBEB")),
			FSkill(F, T_("high_noon"), T_("High Noon"), GroundCircle, Pu, T_("kinetic"), T_("orbital_beam"), 280, 62.f, 14.f, 3.f, 760, 320).Execute(0.30f, 0.40f)
				.Fx(T_("NS_GpuLaser"), At::Travel, 1.4f, 1.f, nullptr, 0.5f).Fx(T_("NS_CritImpact"), At::Impact, 2.f, 1.2f).Fx(T_("NS_LevelUp"), At::Impact, 1.4f, 0.8f, T_("F97316")),
		});

	AddKit(Kits, T_("pulsar"), T_("22D3EE"),
		{ { T_("RifleSkill"), T_("GunSkill") }, { T_("RifleSkill"), T_("GunSkill") }, { T_("RifleSkill"), T_("FlashStep") }, { T_("RifleSkill"), T_("GunSkill") }, { T_("RifleUlt"), T_("GunUlt") }, { T_("RifleUlt"), T_("GunUlt") } },
		{
			FSkill(Q, T_("plasma_bolt"), T_("Plasma Bolt"), GroundCircle, Ma, T_("lightning"), T_("projectile_barrage"), 75, 5.6f, 15.f, 3.2f, 235, 92)
				.Fx(T_("NS_BasicProjectile"), At::Travel, 1.6f).Fx(T_("NS_Parry"), At::Impact, 0.8f, 0.7f),
			FSkill(W, T_("ion_field"), T_("Ion Field"), GroundCircle, Ma, T_("lightning"), T_("lightning_emp"), 95, 10.5f, 12.5f, 5.8f, 185, 72).Slow(0.35f, 3.f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, nullptr, 1.8f).Fx(T_("NS_ThunderSurge"), At::Impact),
			FSkill(E, T_("phase_shift"), T_("Phase Shift"), DashCorridor, No, T_("arcane"), T_("time_warp"), 85, 13.f, 6.f, 3.f).Dash(6.f, Move::Blink).Shield(160)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.3f).Fx(T_("NS_LevelUp"), At::Impact, 0.6f, 0.5f),
			FSkill(D, T_("overcharge_beam"), T_("Overcharge Beam"), LineShot, Ma, T_("lightning"), T_("orbital_beam"), 90, 9.5f, 13.f, 1.2f, 225, 88).Shred(0.12f, 4.f)
				.Fx(T_("NS_GpuLaser"), At::Travel, 1.6f, 1.f, nullptr, 0.45f).Fx(T_("NS_HitImpact"), At::Impact, 1.6f, 1.f, T_("A5F3FC")),
			FSkill(R, T_("fusion_cannon"), T_("Fusion Cannon"), SkyStrike, Ma, T_("lightning"), T_("orbital_beam"), 215, 27.f, 16.f, 7.6f, 560, 230).Stun(1.2f)
				.Fx(T_("NS_GpuLaser"), At::SkyBeam, 2.4f, 1.f, nullptr, 0.8f).Fx(T_("NS_CoreExplosion"), At::Impact, 0.8f).Fx(T_("NS_GroundSmash"), At::Impact, 1.2f, 1.f, T_("A5F3FC")),
			FSkill(F, T_("singularity_core"), T_("Singularity Core"), GroundCircle, Pu, T_("arcane"), T_("cyclone_vortex"), 300, 64.f, 14.f, 7.2f, 690, 290).Pull(6.f)
				.Fx(T_("NS_CycloneVortex"), At::Impact, 1.5f, 1.f, T_("4338CA")).Fx(T_("NS_Parry"), At::Impact, 1.6f, 0.8f).Fx(T_("NS_BasicProjectile"), At::Travel, 2.2f),
		});

	AddKit(Kits, T_("stella"), T_("60A5FA"),
		{ { T_("WandSkill"), T_("GrimoireBasic"), T_("A2") }, { T_("WandSkill"), T_("GrimoireBasic"), T_("A2") }, { T_("WandSkill"), T_("Q") }, { T_("WandSkill"), T_("D") }, { T_("WandUlt"), T_("GrimoireBasic"), T_("A2") }, { T_("WandUlt"), T_("GrimoireBasic"), T_("A2") } },
		{
			FSkill(Q, T_("star_shard"), T_("Star Shard"), GroundCircle, Ma, T_("arcane"), T_("projectile_barrage"), 75, 5.8f, 12.5f, 4.2f, 230, 90)
				.Fx(T_("NS_BasicProjectile"), At::Travel, 1.4f, 1.f, T_("FDE68A")).Fx(T_("NS_GroundSmash"), At::Impact, 0.8f),
			FSkill(W, T_("constellation"), T_("Constellation"), GroundCircle, Ma, T_("arcane"), T_("lightning_emp"), 95, 10.5f, 12.f, 5.2f, 170, 66).Stun(1.1f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, T_("FDE68A"), 1.2f).Fx(T_("NS_LevelUp"), At::Impact, 1.f, 0.7f),
			FSkill(E, T_("comet_trail"), T_("Comet Trail"), DashCorridor, Ma, T_("arcane"), T_("time_warp"), 85, 11.f, 6.f, 3.6f, 160, 62).Dash(6.f)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.1f, 1.f, T_("FDE68A")).Fx(T_("NS_FistFlurry"), At::DashStart, 0.8f),
			FSkill(D, T_("nebula_veil"), T_("Nebula Veil"), SelfCircle, No, T_("arcane"), T_("guardian_shield"), 90, 12.5f, 0.f, 3.f).Shield(280, Ally::SelfAndLowest, 9.f)
				.Fx(T_("NS_LevelUp"), At::Caster, 0.8f, 1.f, T_("818CF8")).Fx(T_("NS_PowerEnhancement"), At::Caster, 0.8f, 0.8f, T_("FDE68A")),
			FSkill(R, T_("starfall"), T_("Starfall"), SkyStrike, Ma, T_("arcane"), T_("meteor_crash"), 215, 26.f, 15.f, 8.5f, 620, 255)
				.Fx(T_("NS_MeteorCrash"), At::Telegraph, 1.f, 1.f, T_("FDE68A")).Fx(T_("NS_LevelUp"), At::Impact, 1.5f, 0.9f).Fx(T_("NS_GroundSmash"), At::Impact, 1.1f, 1.f, T_("818CF8")),
			FSkill(F, T_("supernova"), T_("Supernova"), GroundCircle, Pu, T_("arcane"), T_("meteor_crash"), 300, 64.f, 13.f, 6.8f, 630, 265).Knock(4.f).Stun(1.4f)
				.Fx(T_("NS_CoreExplosion"), At::Impact, 1.1f, 1.f, T_("FDE68A")).Fx(T_("NS_Parry"), At::Impact, 1.7f, 0.9f).Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, T_("818CF8"), 1.5f),
		});

	AddKit(Kits, T_("ember"), T_("FB923C"),
		{ { T_("WandSkill"), T_("GrimoireBasic"), T_("A2") }, { T_("WandSkill"), T_("GrimoireBasic"), T_("A1") }, { T_("WandSkill"), T_("Q") }, { T_("WandSkill"), T_("GrimoireBasic"), T_("A2") }, { T_("WandUlt"), T_("R") }, { T_("WandUlt"), T_("GrimoireBasic"), T_("A2") } },
		{
			FSkill(Q, T_("ember_lance"), T_("Ember Lance"), GroundCircle, Ma, T_("fire"), T_("projectile_barrage"), 75, 5.6f, 12.5f, 3.4f, 240, 94)
				.Fx(T_("NS_EmberMissile"), At::DashStart, 1.f, 1.f, nullptr, 0.55f).Fx(T_("NS_CritImpact"), At::Impact, 1.1f, 0.8f),
			FSkill(W, T_("fire_ring"), T_("Fire Ring"), SelfCircle, Ma, T_("fire"), T_("flame_wave"), 90, 10.5f, 0.f, 5.4f, 195, 76).Knock(3.f)
				.Fx(T_("NS_CoreExplosion"), At::Caster, 0.6f).Fx(T_("NS_GroundSmash"), At::Caster, 1.f, 1.f, T_("EF4444")),
			FSkill(E, T_("searing_heat"), T_("Searing Heat"), SelfCircle, No, T_("fire"), T_("flame_wave"), 85, 12.f, 0.f, 3.f).BurnAmp(0.60f, 6.f)
				.Fx(T_("NS_PowerEnhancement"), At::Caster, 1.f, 1.f, T_("EF4444")).Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 1.f, T_("FB923C"), 1.f),
			FSkill(D, T_("wildfire"), T_("Wildfire"), GroundCircle, Ma, T_("fire"), T_("flame_wave"), 95, 9.5f, 11.5f, 5.4f, 180, 70).Dot(Dot::Burn, 0.90f, 4.f)
				.Fx(T_("NS_EmberMissile"), At::DashStart, 1.f, 1.f, T_("EF4444"), 0.55f).Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, nullptr, 2.f),
			FSkill(R, T_("phoenix_dive"), T_("Phoenix Dive"), SkyStrike, Ma, T_("fire"), T_("meteor_crash"), 215, 27.f, 12.f, 7.f, 560, 230).Dash(8.f).Stun(1.1f)
				.Fx(T_("NS_MeteorCataclysm"), At::Telegraph).Fx(T_("NS_LevelUp"), At::Impact, 1.6f, 0.8f, T_("FACC15")).Fx(T_("NS_GroundSmash"), At::Impact, 1.2f, 1.f, T_("EF4444")),
			FSkill(F, T_("inferno_crown"), T_("Inferno Crown"), GroundCircle, Pu, T_("fire"), T_("flame_wave"), 295, 62.f, 12.5f, 6.6f, 700, 295).Dot(Dot::Burn, 0.60f, 4.f)
				.Fx(T_("NS_CoreExplosion"), At::Impact).Fx(T_("NS_HammerQuake"), At::Impact, 1.2f, 1.f, T_("FACC15")).Fx(T_("NS_Respawn"), At::Impact, 1.4f, 0.7f, T_("EF4444")),
		});

	AddKit(Kits, T_("jade"), T_("34D399"),
		{ { T_("SpiritSkill"), T_("StaffBasic"), T_("A1") }, { T_("SpiritSkill"), T_("W") }, { T_("SpiritSkill"), T_("Q") }, { T_("SpiritSkill"), T_("D") }, { T_("SpiritUlt"), T_("R") }, { T_("SpiritUlt"), T_("F") } },
		{
			FSkill(Q, T_("spirit_bolt"), T_("Spirit Bolt"), GroundCircle, Ma, T_("holy"), T_("projectile_barrage"), 70, 6.f, 11.f, 3.4f, 95, 37).Heal(110, Ally::Lowest, 10.f)
				.Fx(T_("NS_BasicProjectile"), At::Travel, 1.3f).Fx(T_("NS_HitImpact"), At::Impact, 1.1f, 0.8f, T_("A7F3D0")),
			FSkill(W, T_("jade_blessing"), T_("Jade Blessing"), SelfCircle, No, T_("holy"), T_("recovery_field"), 100, 10.5f, 0.f, 7.f).Heal(185, Ally::SelfAndNearby, 7.f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 1.f, nullptr, 1.5f).Fx(T_("NS_Respawn"), At::Caster, 1.f, 0.4f, T_("A7F3D0")),
			FSkill(E, T_("wind_walk"), T_("Wind Walk"), DashCorridor, No, T_("holy"), T_("time_warp"), 80, 12.f, 5.f, 3.f).Dash(5.f).MoveSpeed(0.22f, 3.f, true, 8.f)
				.Fx(T_("NS_FlashStep"), At::DashStart).Fx(T_("NS_AirTornado"), At::Impact, 0.6f, 0.8f),
			FSkill(D, T_("ancestral_ward"), T_("Ancestral Ward"), SelfCircle, No, T_("holy"), T_("guardian_shield"), 95, 12.5f, 0.f, 3.f).Shield(250, Ally::SelfAndNearby, 8.f)
				.Fx(T_("NS_Parry"), At::Caster, 1.3f).Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 2.67f, T_("FDE68A"), 1.f),
			FSkill(R, T_("spirit_totem"), T_("Spirit Totem"), GroundCircle, Ma, T_("holy"), T_("recovery_field"), 210, 27.f, 12.f, 7.4f, 225, 90).Slow(0.40f, 3.f).Heal(260, Ally::SelfAndNearby, 10.f)
				.Fx(T_("NS_Respawn"), At::Impact, 1.4f, 0.7f).Fx(T_("NS_PillarBreak"), At::Impact, 0.8f, 0.5f, T_("FDE68A")).Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, nullptr, 2.f),
			FSkill(F, T_("great_harmony"), T_("Great Harmony"), SelfCircle, Ma, T_("holy"), T_("recovery_field"), 300, 64.f, 0.f, 8.f, 310, 130).Heal(520, Ally::SelfAndNearby, 9.f).TeamDef(60.f, 4.f, 9.f)
				.Fx(T_("NS_PowerEnhancement"), At::Caster, 1.8f).Fx(T_("NS_Respawn"), At::Caster, 1.2f, 1.f, T_("A7F3D0")).Fx(T_("NS_BossTelegraph_Circle"), At::Caster, 1.f, 1.125f, T_("FDE68A"), 2.f),
		});

	AddKit(Kits, T_("raven"), T_("A78BFA"),
		{ { T_("SpearSweep"), T_("BrutusCleave") }, { T_("SpearSweep"), T_("BrutusWhirlwind") }, { T_("SpearSweep"), T_("Q") }, { T_("SpearSweep"), T_("GrimoireBasic"), T_("A2") }, { T_("SpearUlt"), T_("BrutusWhirlwind") }, { T_("SpearUlt"), T_("F") } },
		{
			FSkill(Q, T_("talon_thrust"), T_("Talon Thrust"), DashCorridor, Ma, T_("shadow"), T_("blade_slash"), 70, 6.2f, 5.f, 4.f, 225, 88).Dash(5.f)
				.Fx(T_("NS_SpearLance"), At::DashStart).Swing(0.f, 0.f, 0.f, 0.f, 47.f).Fx(T_("NS_HitImpact"), At::Impact, 1.4f, 0.7f, T_("4C1D95")),
			FSkill(W, T_("feather_storm"), T_("Feather Storm"), SelfCircle, Ma, T_("shadow"), T_("cyclone_vortex"), 85, 8.5f, 0.f, 5.2f, 230, 90)
				.Fx(T_("NS_AirTornado"), At::Caster),
			FSkill(E, T_("black_wing"), T_("Black Wing"), DashCorridor, No, T_("shadow"), T_("time_warp"), 75, 12.f, 6.f, 3.f).Dash(6.f).Shield(200)
				.Fx(T_("NS_FlashStep"), At::DashStart, 1.3f, 1.f, T_("4C1D95")).Fx(T_("NS_PowerEnhancement"), At::Impact, 0.7f, 0.8f),
			FSkill(D, T_("hex_of_ravens"), T_("Hex of Ravens"), GroundCircle, Ma, T_("shadow"), T_("dark_chain"), 90, 10.f, 8.5f, 4.8f, 175, 68).Slow(0.35f, 2.5f).Mark(2, 0.12f, 5.f)
				.Fx(T_("NS_BossTelegraph_Circle"), At::Impact, 1.f, 1.f, nullptr, 1.4f).Fx(T_("NS_Death"), At::Impact, 0.9f, 0.6f, T_("4C1D95")),
			FSkill(R, T_("murder_of_crows"), T_("Murder of Crows"), SelfCircle, Ma, T_("shadow"), T_("cyclone_vortex"), 205, 26.f, 0.f, 7.f, 570, 235).Pull(4.f)
				.Fx(T_("NS_VioletSlashes"), At::Caster, 1.2f, 1.f, T_("4C1D95")).Swing(0.f, 0.f, 166.f, 0.f, 0.f).Fx(T_("NS_Death"), At::Caster, 1.1f, 0.7f),
			FSkill(F, T_("raven_king"), T_("Spirit of the Raven King"), SelfCircle, Pu, T_("shadow"), T_("dark_chain"), 290, 62.f, 0.f, 6.8f, 700, 295).HealByDamage(0.40f)
				.Fx(T_("NS_CoreExplosion"), At::Caster, 0.9f).Fx(T_("NS_Respawn"), At::Caster, 1.5f, 0.7f, T_("C4B5FD")).Fx(T_("NS_GroundSmash"), At::Caster, 1.2f, 1.f, T_("4C1D95")),
		});
}

#undef T_
