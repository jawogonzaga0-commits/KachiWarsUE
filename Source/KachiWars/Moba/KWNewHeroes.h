// Kachi Wars - the 15 heroes added after the first 12 (Docs/Handoff/new_heroes_kits.md).
// KWNewHeroes.cpp: class rows and the skill builder. KWNewHeroKits.cpp: the 90 skills. KWHeroPassives.cpp: passives and timed buffs.
#pragma once

#include "CoreMinimal.h"
#include "KWTypes.h"

namespace KWNewHeroes
{
	void AddClasses(TArray<FKWHeroClassDef>& Classes);
	/** Adds the kit (Q W E D R F) of every new hero, before the damage tuning of KWHeroData.cpp. */
	void AddKits(TMap<FName, TArray<FKWSkillDef>>& Kits);

	/** Builds one skill. Only facts go in; the description is written from them, so it always says what the skill does. */
	struct FSkill
	{
		FKWSkillDef S;

		FSkill(EKWSkillSlot Slot, const TCHAR* Id, const TCHAR* Name, EKWSkillShape Shape, EKWDamageType Type, const TCHAR* Element, const TCHAR* Audio,
			float Mana, float Cd, float Range, float Radius, float Base = 0.f, float PerRank = 0.f);

		FSkill& Dash(float M, EKWSkillMove Mode = EKWSkillMove::Dash) { S.DashDist = M; S.MoveMode = Mode; return *this; }
		FSkill& Knock(float M) { S.Knockback = M; return *this; }
		FSkill& Pull(float M) { S.PullStrength = M; return *this; }
		FSkill& Stun(float Sec) { S.Stun = Sec; return *this; }
		FSkill& Slow(float P, float Sec) { S.SlowPct = P; S.SlowSeconds = Sec; return *this; }
		FSkill& Dot(EKWDotKind Kind, float P, float Sec) { S.DotKind = Kind; S.DotPct = P; S.DotSeconds = Sec; return *this; }
		FSkill& Execute(float Bonus, float Hp) { S.ExecuteBonusPct = Bonus; S.ExecuteHpPct = Hp; return *this; }
		FSkill& VsControlled(float Bonus) { S.ControlledBonusPct = Bonus; return *this; }
		FSkill& Mark(int32 Hits, float P, float Sec) { S.MarkHits = Hits; S.MarkPct = P; S.MarkSeconds = Sec; return *this; }
		FSkill& Shred(float P, float Sec) { S.ResistShred = P; S.ResistShredSeconds = Sec; return *this; }
		FSkill& Heal(float Amount, EKWAllyScope Scope, float AllyM = 0.f) { S.HealAmount = Amount; S.HealScope = Scope; return Reach(AllyM); }
		FSkill& HealPerHero(float Amount) { S.HealPerHeroHit = Amount; return *this; }
		FSkill& HealByDamage(float P) { S.HealPctOfDamage = P; return *this; }
		FSkill& Shield(float Amount, EKWAllyScope Scope = EKWAllyScope::SelfOnly, float AllyM = 0.f) { S.ShieldAmount = Amount; S.ShieldScope = Scope; return Reach(AllyM); }
		FSkill& TeamDef(float Bonus, float Sec, float AllyM) { S.TeamDefenseBonus = Bonus; S.TeamDefenseDuration = Sec; return Reach(AllyM); }
		FSkill& Overdrive() { S.bGrantsOverdrive = true; return *this; }
		FSkill& MoveSpeed(float P, float Sec, bool bAllies = false, float AllyM = 0.f) { S.MoveSpeedPct = P; S.MoveSpeedSeconds = Sec; S.bMoveSpeedAllies = bAllies; return Reach(AllyM); }
		FSkill& AttackSpeed(float P, float Sec) { S.AttackSpeedPct = P; S.AttackSpeedSeconds = Sec; return *this; }
		FSkill& BurnAmp(float P, float Sec) { S.BurnAmpPct = P; S.BurnAmpSeconds = Sec; return *this; }
		FSkill& StunImmune(float Sec) { S.StunImmuneSeconds = Sec; return *this; }
		FSkill& Crits(int32 N) { S.ForcedCrits = N; return *this; }
		FSkill& KillRefund(float P) { S.KillRefundPct = P; return *this; }
		/** One effect layer. Hex null = the hero colour; RadiusScale is relative to the skill radius. */
		FSkill& Fx(const TCHAR* System, EKWVfxAnchor At, float Scale = 1.f, float RadiusScale = 1.f, const TCHAR* Hex = nullptr, float Duration = 0.f);
		/** Times and turns the last Fx layer to the weapon swing: seconds after the cast, swing-plane rotation (degrees, local to the facing), height in cm. */
		FSkill& Swing(float Delay, float Pitch = 0.f, float Yaw = 0.f, float Roll = 0.f, float HeightCm = 0.f)
		{
			if (S.VfxLayers.Num() > 0)
			{
				FKWSkillVfxLayer& L = S.VfxLayers.Last();
				L.Delay = Delay; L.RotOffset = FRotator(Pitch, Yaw, Roll); L.HeightCm = HeightCm;
			}
			return *this;
		}

	private:
		FSkill& Reach(float M) { S.AllyRadius = FMath::Max(S.AllyRadius, M); return *this; }
	};

	/** Montage of one skill slot without the AM_Kachi_ prefix: the hero's own clip and the existing one used until it is there. */
	struct FClip { const TCHAR* Name; const TCHAR* Fallback; const TCHAR* FallbackSection = nullptr; };

	void AddKit(TMap<FName, TArray<FKWSkillDef>>& Kits, const TCHAR* Id, const TCHAR* Hex, std::initializer_list<FClip> Clips, std::initializer_list<FSkill> Skills);

	/** "35%" and "5" / "5.5" */
	FString Pct(float V);
	FString Num(float V);
}

/** Numbers of the passives. The texts are built from them. */
namespace KWPassive
{
	constexpr float BloodHarvestPct = 0.08f, BloodHarvestLowPct = 0.16f, BloodHarvestLowHp = 0.40f;
	constexpr int32 ReactorHits = 4;
	constexpr float ReactorShieldPct = 0.05f, ReactorShieldSeconds = 4.f, ReactorCooldown = 6.f;
	constexpr float SiegeSplashPct = 0.35f, SiegeSplashRadius = 2.5f, SiegeStructurePct = 0.20f;
	constexpr float RoyalOathArmor = 6.f, RoyalOathRadius = 8.f;
	constexpr float DragonPerStack = 0.03f;
	constexpr int32 DragonMaxStacks = 5;
	constexpr float RhythmPerStack = 0.06f, RhythmSeconds = 3.f;
	constexpr int32 RhythmMaxStacks = 5;
	constexpr float FrostSlowPct = 0.20f, FrostSlowSeconds = 1.5f, FrostFreezeSeconds = 0.6f, FrostFreezeCooldown = 8.f;
	constexpr int32 FrostHits = 5;
	constexpr float AmbushBonus = 0.35f, AmbushSeconds = 5.f;
	constexpr int32 FeralHits = 3;
	constexpr float FeralBleedPct = 0.45f, FeralBleedSeconds = 3.f;
	constexpr int32 LuckyHits = 4;
	constexpr int32 IonCharges = 4;
	constexpr float IonBonus = 0.25f;
	constexpr int32 StarlightEnemies = 2;
	constexpr float StarlightManaPct = 0.20f, StarlightCooldown = 0.8f;
	constexpr float KindleBonus = 0.10f, KindleBurnPct = 0.30f, KindleSeconds = 3.f;
	constexpr float SpiritBondShieldPct = 0.25f, SpiritBondSeconds = 4.f;
	constexpr float RavenIntPct = 0.35f, RavenShredPerHit = 0.03f, RavenShredMax = 0.15f, RavenSeconds = 4.f;
}
