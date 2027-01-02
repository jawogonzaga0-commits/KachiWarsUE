// Written by Tools/Scripts/godot_port/g14_ported_bodies.py from the Godot project. Do not edit by hand.
{
	FKWPortedBody& B = Bodies.Add(TEXT("aegis")); B.Id = TEXT("aegis"); B.Scale = 1.6784f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-23.8694, -0.0767, 74.5128); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("BrutusBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("BrutusCleave"), 1.2f, INDEX_NONE }, { TEXT("W_WindCyclone"), 1.2f, INDEX_NONE }, { TEXT("E_OneHandSmash"), 1.2f, INDEX_NONE }, { TEXT("D_PowerEnhancement"), 1.2f, INDEX_NONE }, { TEXT("BrutusGuillotine"), 1.6f, INDEX_NONE }, { TEXT("BrutusGuillotine"), 1.6f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("azure")); B.Id = TEXT("azure"); B.Scale = 1.735f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-15.4430, 22.1157, 114.0650); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("KnightBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("KnightThrust"), 1.25f, INDEX_NONE }, { TEXT("KnightJudgement"), 1.25f, INDEX_NONE }, { TEXT("KnightThrust"), 1.25f, INDEX_NONE }, { TEXT("KnightJudgement"), 1.25f, INDEX_NONE }, { TEXT("KnightJudgement"), 1.15f, INDEX_NONE }, { TEXT("KnightJudgement"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("brutus")); B.Id = TEXT("brutus"); B.Scale = 1.7065f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-18.1248, 15.1972, 109.8120); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("BrutusBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("BrutusCleave"), 1.2f, INDEX_NONE }, { TEXT("BrutusWhirlwind"), 1.2f, INDEX_NONE }, { TEXT("BrutusCleave"), 1.2f, INDEX_NONE }, { TEXT("BrutusCleave"), 1.2f, INDEX_NONE }, { TEXT("BrutusGuillotine"), 1.6f, INDEX_NONE }, { TEXT("BrutusWhirlwind"), 1.6f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("ember")); B.Id = TEXT("ember"); B.Scale = 1.6357f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-14.1125, 20.0288, 96.1494); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("WandBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandUlt"), 1.15f, INDEX_NONE }, { TEXT("WandUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("freya")); B.Id = TEXT("freya"); B.Scale = 1.568f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-15.1890, 16.7930, 85.4466); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("StaffBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("WandSkill"), 1.6f, INDEX_NONE }, { TEXT("WandSkill"), 1.6f, INDEX_NONE }, { TEXT("WandSkill"), 1.f, INDEX_NONE }, { TEXT("D_PowerEnhancement"), 1.2f, INDEX_NONE }, { TEXT("WandSkill"), 1.665f, INDEX_NONE }, { TEXT("WandUlt"), 1.745f, INDEX_NONE } };
	B.Kits.Add({ TEXT("kit_0_freya"), 66.f, FVector(0.0000, -1.0000, 0.0000), 0.f, 0.f, FVector::ZeroVector, 2.0603f, 0.41f, FVector(0.0000, -1.0000, 0.0000), 0 });
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("glacia")); B.Id = TEXT("glacia"); B.Scale = 1.7159f; B.TipBone = TEXT("hand_l"); B.Tip = FVector(21.6704, 1.5082, 1.4439); B.Grip = FVector(0.0000, -0.0000, 0.0000); B.bBook = false;
	B.Basic = { TEXT("BowBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowUlt"), 1.15f, INDEX_NONE }, { TEXT("BowUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("havoc")); B.Id = TEXT("havoc"); B.Scale = 1.7227f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-13.6594, 0.7480, 86.7561); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("CannonBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("CannonSkill"), 1.25f, INDEX_NONE }, { TEXT("CannonSkill"), 1.25f, INDEX_NONE }, { TEXT("CannonSkill"), 1.25f, INDEX_NONE }, { TEXT("CannonSkill"), 1.25f, INDEX_NONE }, { TEXT("CannonUlt"), 1.15f, INDEX_NONE }, { TEXT("CannonUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("ignis")); B.Id = TEXT("ignis"); B.Scale = 1.6791f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-30.5630, 14.8883, 124.6689); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("GreatswordBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("GreatswordSpin"), 1.2f, INDEX_NONE }, { TEXT("GreatswordSlam"), 1.2f, INDEX_NONE }, { TEXT("GreatswordSpin"), 1.2f, INDEX_NONE }, { TEXT("GreatswordSlam"), 1.2f, INDEX_NONE }, { TEXT("GreatswordSlam"), 1.6f, INDEX_NONE }, { TEXT("GreatswordSlam"), 1.6f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("jade")); B.Id = TEXT("jade"); B.Scale = 1.5996f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-14.6597, 19.7763, 100.0514); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("SpiritBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("SpiritSkill"), 1.25f, INDEX_NONE }, { TEXT("SpiritSkill"), 1.25f, INDEX_NONE }, { TEXT("SpiritSkill"), 1.25f, INDEX_NONE }, { TEXT("SpiritSkill"), 1.25f, INDEX_NONE }, { TEXT("SpiritUlt"), 1.15f, INDEX_NONE }, { TEXT("SpiritUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("kachi")); B.Id = TEXT("kachi"); B.Scale = 1.5744f; B.TipBone = TEXT("lowerarm_r"); B.Tip = FVector(-39.5688, -1.5383, 4.1040); B.Grip = FVector(0.0000, -0.0000, 0.0000); B.bBook = false;
	B.Basic = { TEXT("ClawBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("Q_DashPunch"), 1.f, INDEX_NONE }, { TEXT("W_WindCyclone"), 1.2f, INDEX_NONE }, { TEXT("E_OneHandSmash"), 1.2f, INDEX_NONE }, { TEXT("D_PowerEnhancement"), 1.2f, INDEX_NONE }, { TEXT("R_MeteorStrike"), 1.6f, INDEX_NONE }, { TEXT("F_SupercyanAura"), 1.2f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("kage")); B.Id = TEXT("kage"); B.Scale = 1.5361f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-18.0965, -3.8636, -24.0666); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("KarambitBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("KarambitBasic"), 1.2f, 2 }, { TEXT("KarambitBasic"), 1.2f, 2 }, { TEXT("KarambitBasic"), 1.2f, 2 }, { TEXT("KarambitBasic"), 1.2f, 2 }, { TEXT("R_MeteorStrike"), 1.6f, INDEX_NONE }, { TEXT("F_SupercyanAura"), 1.6f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("maverick")); B.Id = TEXT("maverick"); B.Scale = 1.6365f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-44.8865, -1.4111, 7.6750); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("PistolBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("PistolFan"), 1.25f, INDEX_NONE }, { TEXT("PistolFan"), 1.25f, INDEX_NONE }, { TEXT("PistolFan"), 1.25f, INDEX_NONE }, { TEXT("PistolFan"), 1.25f, INDEX_NONE }, { TEXT("PistolUlt"), 1.15f, INDEX_NONE }, { TEXT("HighNoon"), 1.f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("nightshade")); B.Id = TEXT("nightshade"); B.Scale = 1.5854f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-16.0910, 11.4738, 56.7243); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("TwinBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("TwinDash"), 1.25f, INDEX_NONE }, { TEXT("TwinUlt"), 1.25f, INDEX_NONE }, { TEXT("TwinDash"), 1.25f, INDEX_NONE }, { TEXT("TwinDash"), 1.25f, INDEX_NONE }, { TEXT("TwinDash"), 1.15f, INDEX_NONE }, { TEXT("TwinUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("nova")); B.Id = TEXT("nova"); B.Scale = 1.5599f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-12.5080, -0.5748, 77.2508); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("Gun_BasicAttack"), 1.15f, INDEX_NONE };
	B.Skills = { { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Ult"), 1.15f, INDEX_NONE }, { TEXT("Gun_Ult"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("pulsar")); B.Id = TEXT("pulsar"); B.Scale = 1.6247f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-15.6447, -0.7529, 80.9588); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("RifleBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("RifleSkill"), 1.25f, INDEX_NONE }, { TEXT("RifleSkill"), 1.25f, INDEX_NONE }, { TEXT("RifleSkill"), 1.25f, INDEX_NONE }, { TEXT("RifleSkill"), 1.25f, INDEX_NONE }, { TEXT("RifleUlt"), 1.15f, INDEX_NONE }, { TEXT("RifleUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("raven")); B.Id = TEXT("raven"); B.Scale = 1.6392f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-17.1739, 22.0963, 112.5624); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("SpearBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("SpearTalon"), 1.25f, INDEX_NONE }, { TEXT("SpearStorm"), 1.25f, INDEX_NONE }, { TEXT("SpearWing"), 1.25f, INDEX_NONE }, { TEXT("SpearHex"), 1.25f, INDEX_NONE }, { TEXT("SpearMurder"), 1.15f, INDEX_NONE }, { TEXT("SpearKing"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("reaper")); B.Id = TEXT("reaper"); B.Scale = 1.7227f; B.TipBone = TEXT("weapon_reaper"); B.Tip = FVector(-17.8843, 25.5368, 112.8227); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("ReaperBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("ReaperSweep"), 1.25f, INDEX_NONE }, { TEXT("ReaperControl"), 1.25f, INDEX_NONE }, { TEXT("ReaperStep"), 1.25f, INDEX_NONE }, { TEXT("ReaperPact"), 1.25f, INDEX_NONE }, { TEXT("ReaperMoon"), 1.15f, INDEX_NONE }, { TEXT("ReaperVerdict"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("ryuji")); B.Id = TEXT("ryuji"); B.Scale = 1.5767f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-13.8395, 14.0654, 109.6544); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("KatanaBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("KatanaGround"), 1.2f, INDEX_NONE }, { TEXT("KatanaDance"), 1.2f, INDEX_NONE }, { TEXT("KatanaCleave"), 1.2f, INDEX_NONE }, { TEXT("KatanaPhase"), 1.2f, INDEX_NONE }, { TEXT("KatanaCutter"), 1.6f, INDEX_NONE }, { TEXT("KatanaBoundary"), 1.2f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("seraphina")); B.Id = TEXT("seraphina"); B.Scale = 1.4259f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-14.5221, 12.9806, 95.7449); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("StaffBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("Q_FastestFist"), 1.2f, INDEX_NONE }, { TEXT("W_WindCyclone"), 1.2f, INDEX_NONE }, { TEXT("E_OneHandSmash"), 1.2f, INDEX_NONE }, { TEXT("D_PowerEnhancement"), 1.2f, INDEX_NONE }, { TEXT("R_MeteorStrike"), 1.6f, INDEX_NONE }, { TEXT("F_SupercyanAura"), 1.6f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("shogun")); B.Id = TEXT("shogun"); B.Scale = 1.6718f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-13.2610, 23.2052, 114.5971); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("OdachiBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("OdachiDraw"), 1.25f, INDEX_NONE }, { TEXT("OdachiDragon"), 1.25f, INDEX_NONE }, { TEXT("OdachiDraw"), 1.25f, INDEX_NONE }, { TEXT("OdachiDraw"), 1.25f, INDEX_NONE }, { TEXT("OdachiDragon"), 1.15f, INDEX_NONE }, { TEXT("OdachiCuts"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("stella")); B.Id = TEXT("stella"); B.Scale = 1.6124f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-15.4113, 17.8916, 81.9536); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("WandBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandSkill"), 1.25f, INDEX_NONE }, { TEXT("WandUlt"), 1.15f, INDEX_NONE }, { TEXT("WandUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("sylvan")); B.Id = TEXT("sylvan"); B.Scale = 1.6877f; B.TipBone = TEXT("hand_l"); B.Tip = FVector(23.2164, 1.4247, 1.5832); B.Grip = FVector(0.0000, -0.0000, 0.0000); B.bBook = false;
	B.Basic = { TEXT("BowBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowSkill"), 1.25f, INDEX_NONE }, { TEXT("BowUlt"), 1.15f, INDEX_NONE }, { TEXT("BowUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("tigra")); B.Id = TEXT("tigra"); B.Scale = 1.5864f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-34.0315, -2.4220, -1.1062); B.Grip = FVector(0.0000, -0.0000, 0.0000); B.bBook = false;
	B.Basic = { TEXT("TigerBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("TigerPounce"), 1.25f, INDEX_NONE }, { TEXT("TigerSpin"), 1.25f, INDEX_NONE }, { TEXT("TigerKick"), 1.25f, INDEX_NONE }, { TEXT("TigerRoar"), 1.25f, INDEX_NONE }, { TEXT("TigerRush"), 1.15f, INDEX_NONE }, { TEXT("TigerUlt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("titan")); B.Id = TEXT("titan"); B.Scale = 1.6998f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-27.5289, -5.3360, -1.2015); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("TitanBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("TitanKiWave"), 1.2f, INDEX_NONE }, { TEXT("TitanQuake"), 1.2f, INDEX_NONE }, { TEXT("TitanKiField"), 1.2f, INDEX_NONE }, { TEXT("TitanUppercut"), 1.2f, INDEX_NONE }, { TEXT("TitanCataclysm"), 1.6f, INDEX_NONE }, { TEXT("TitanKiBurst"), 1.6f, INDEX_NONE } };
	B.Kits.Add({ TEXT("kit_0_titan"), 165.f, FVector(0.0000, -0.0000, -1.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
	B.Kits.Add({ TEXT("kit_1_titan"), -220.f, FVector(-1.0000, -0.0000, 0.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
	B.Kits.Add({ TEXT("kit_3_titan"), 220.f, FVector(-1.0000, -0.0000, 0.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("vanguard")); B.Id = TEXT("vanguard"); B.Scale = 1.7446f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-11.5169, -2.6045, -2.4053); B.Grip = FVector(0.0000, -0.0000, 0.0000); B.bBook = false;
	B.Basic = { TEXT("MechBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("MechRush"), 1.25f, INDEX_NONE }, { TEXT("MechMelt"), 1.25f, INDEX_NONE }, { TEXT("MechRush"), 1.25f, INDEX_NONE }, { TEXT("MechMelt"), 1.25f, INDEX_NONE }, { TEXT("MechSlam"), 1.15f, INDEX_NONE }, { TEXT("MechMelt"), 1.15f, INDEX_NONE } };
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("vex")); B.Id = TEXT("vex"); B.Scale = 1.5738f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-9.7358, 15.6112, 106.8350); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = true;
	B.Basic = { TEXT("GrimoireBasic"), 1.25f, INDEX_NONE };
	B.Skills = { { TEXT("GrimoireBasic"), 1.f, 1 }, { TEXT("GrimoireBasic"), 1.f, 1 }, { TEXT("GrimoireBasic"), 1.f, 1 }, { TEXT("GrimoireBasic"), 1.f, 1 }, { TEXT("GrimoireBasic"), 0.75f, 1 }, { TEXT("GrimoireBasic"), 0.75f, 1 } };
	B.Kits.Add({ TEXT("kit_0_vex"), -137.f, FVector(-1.0000, -0.0000, 0.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
	B.Kits.Add({ TEXT("kit_1_vex"), 137.f, FVector(-1.0000, -0.0000, 0.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
	B.Kits.Add({ TEXT("kit_2_vex"), 97.f, FVector(0.0000, -0.0000, -1.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 2 });
	B.Kits.Add({ TEXT("kit_4_vex"), 0.f, FVector::ZeroVector, 14.f, 0.25f, FVector(0.0000, -1.0000, 0.0000), 2.2663f, 0.45f, FVector(0.0000, -1.0000, 0.0000), 1 });
}
{
	FKWPortedBody& B = Bodies.Add(TEXT("volt")); B.Id = TEXT("volt"); B.Scale = 1.6165f; B.TipBone = TEXT("hand_r"); B.Tip = FVector(-13.4001, 4.6900, 57.4611); B.Grip = FVector(-5.7806, 0.6560, -0.5994); B.bBook = false;
	B.Basic = { TEXT("Gun_BasicAttack"), 1.15f, INDEX_NONE };
	B.Skills = { { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Skill"), 1.25f, INDEX_NONE }, { TEXT("Gun_Ult"), 1.15f, INDEX_NONE }, { TEXT("Gun_Ult"), 1.15f, INDEX_NONE } };
	B.Kits.Add({ TEXT("kit_0_volt"), 0.f, FVector::ZeroVector, 18.f, 0.18f, FVector(0.0000, -1.0000, 0.0000), 4.1206f, 0.52f, FVector(0.0000, -1.0000, 0.0000), 0 });
	B.Kits.Add({ TEXT("kit_1_volt"), 183.f, FVector(0.0000, -1.0000, 0.0000), 0.f, 0.f, FVector::ZeroVector, 4.1206f, 0.52f, FVector(0.0000, -1.0000, 0.0000), 0 });
	B.Kits.Add({ TEXT("kit_3_volt"), 130.f, FVector(0.0000, -0.0000, -1.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
	B.Kits.Add({ TEXT("kit_4_volt"), -165.f, FVector(0.0000, -0.0000, -1.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
	B.Kits.Add({ TEXT("kit_5_volt"), 200.f, FVector(0.0000, -0.0000, -1.0000), 0.f, 0.f, FVector::ZeroVector, 0.f, 0.f, FVector::ZeroVector, 0 });
}
