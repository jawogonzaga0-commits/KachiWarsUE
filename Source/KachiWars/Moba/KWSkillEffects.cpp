#include "KWSkillEffects.h"
#include "KachiWars.h"
#include "KWGameState.h"
#include "KWHeroCharacter.h"
#include "KWHeroData.h"
#include "KWSmallFx.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#if WITH_KW_EFFEKSEER
#include "EffekseerEffect.h"
#include "EffekseerSystemComponent.h"
#endif

static TAutoConsoleVariable<int32> CVarKWSkillEffects(
	TEXT("kw.SkillEffects"), 1, TEXT("1 = Effekseer skill effects, 0 = the older Niagara effects."));
static TAutoConsoleVariable<int32> CVarKWHeroAuras(
	TEXT("kw.HeroAuras"), 1, TEXT("1 = some heroes carry a magic circle or shield, 0 = none."));

// <folder>/<effect> under /Game/KachiWars/EffekseerVFX. Tools/Scripts/vfx/import_effekseer.py reads these names from this file.
#define EFK(x) TEXT(x)

namespace
{
	using P = EKWEfkPlace;
	using S = EKWSkillSlot;
	const FKWSkillEffectDef Table[] =
	{
		// hero, skill, effect, place, size, hit frame, tail speed, reach, hit effect
		{ TEXT("kachi"), S::E, EFK("EarthSpikes/EarthSpikes"), P::Area, 6.f, 14.f, 1.4f },
		{ TEXT("kachi"), S::R, EFK("Meteor/Meteor"), P::Area, 11.f, 50.f, 2.2f },
		{ TEXT("kachi"), S::F, EFK("LotusAuraCyan/LotusAuraCyan"), P::Caster, 1.15f, 2.f },
		{ TEXT("ryuji"), S::W, EFK("CrimsonLine/CrimsonLine"), P::Forward, 11.4f, 14.f, 1.f, 0.5f },
		{ TEXT("ryuji"), S::F, EFK("BladeBloomRed/BladeBloomRed"), P::Area, 5.5f, 12.f },
		{ TEXT("ryuji"), S::R, EFK("DimensionCut/DimensionCut"), P::Area, 6.5f, 38.f },
		{ TEXT("aegis"), S::W, EFK("LionGuard/LionGuard_Shield"), P::Caster, 1.2f, 6.f, 0.8f },
		{ TEXT("aegis"), S::D, EFK("StormRing/StormRing"), P::Area, 6.5f, 20.f },
		{ TEXT("seraphina"), S::W, EFK("SpiritCall/SpiritCall"), P::Area, 5.5f, 34.f },
		{ TEXT("seraphina"), S::D, EFK("GoldenRain/GoldenRain"), P::Area, 7.f, 14.f, 1.3f },
		{ TEXT("seraphina"), S::R, EFK("PinkLotus/PinkLotus"), P::Area, 5.5f, 38.f, 1.1f },
		{ TEXT("vex"), S::W, EFK("TimeWarp/TimeWarp"), P::Area, 5.5f, 12.f, 1.5f },
		{ TEXT("vex"), S::R, EFK("BlackHole/BlackHole"), P::Area, 6.5f, 15.f, 1.1f },
		{ TEXT("nova"), S::W, EFK("AzureSpears/AzureSpears"), P::Area, 6.5f, 18.f },
		{ TEXT("nova"), S::F, EFK("ArcaneBeam/ArcaneBeam"), P::Beam, 14.f, 30.f, 1.f, 0.4f },
		{ TEXT("nova"), S::R, EFK("OrbitalLasers/OrbitalLasers"), P::Area, 6.5f, 44.f },
		{ TEXT("kage"), S::W, EFK("ChainMaces/ChainMaces"), P::Area, 7.5f, 60.f },
		{ TEXT("kage"), S::D, EFK("OctopusBind/OctopusBind"), P::Area, 5.5f, 20.f, 1.6f },
		{ TEXT("freya"), S::Q, EFK("IceBeam/IceBeam"), P::Beam, 10.f, 19.f, 1.3f },
		{ TEXT("freya"), S::W, EFK("FrostNova/FrostNova"), P::Area, 7.f, 16.f },
		{ TEXT("freya"), S::R, EFK("TidalBurst/TidalBurst"), P::Area, 7.f, 12.f },
		{ TEXT("ignis"), S::Q, EFK("FireBlast/FireBlast_Orb"), P::Missile, 0.75f, 0.f, 1.2f, 50.f, EFK("FireBlast/FireBlast_Hit") },
		{ TEXT("ignis"), S::W, EFK("FlameRing/FlameRing"), P::Area, 6.f, 26.f },
		{ TEXT("ignis"), S::E, EFK("Flamethrower/Flamethrower"), P::Beam, 12.f, 25.f, 1.2f, 0.3f },
		{ TEXT("ignis"), S::D, EFK("FireLine/FireLine"), P::Forward, 11.6f, 16.f, 1.2f, 0.4f },
		{ TEXT("volt"), S::W, EFK("StormRing/StormRing"), P::Area, 6.5f, 20.f },
		{ TEXT("volt"), S::D, EFK("WaterShield/WaterShield"), P::Caster, 0.95f, 2.f },
		{ TEXT("volt"), S::R, EFK("LightningStorm/LightningStorm"), P::Area, 6.2f, 8.f },
		{ TEXT("titan"), S::W, EFK("EarthSpikes/EarthSpikes"), P::Area, 6.f, 14.f, 1.4f },
		{ TEXT("titan"), S::R, EFK("SandBurst/SandBurst"), P::Area, 6.f, 12.f },
		{ TEXT("brutus"), S::R, EFK("BloodDrop/BloodDrop"), P::Area, 4.5f, 45.f },
		{ TEXT("reaper"), S::Q, EFK("BloodReap/BloodReap"), P::Forward, 7.5f, 8.f, 1.f, 0.4f },
		{ TEXT("reaper"), S::W, nullptr, P::Blood, 1.f, 0.f },
		{ TEXT("reaper"), S::R, nullptr, P::Blood, 1.f, 0.f },
		{ TEXT("reaper"), S::F, EFK("BloodVerdict/BloodVerdict"), P::Area, 3.8f, 26.f },
		{ TEXT("vanguard"), S::Q, EFK("ComicHit/ComicHit"), P::Target, 1.2f, 2.f },
		{ TEXT("vanguard"), S::F, EFK("NuclearExplosion/NuclearExplosion"), P::Area, 8.f, 3.f, 1.6f },
		{ TEXT("havoc"), S::W, EFK("FireLine/FireLine"), P::Forward, 11.6f, 16.f, 1.f, 0.4f },
		{ TEXT("havoc"), S::R, EFK("FallingFire/FallingFire"), P::Area, 7.f, 13.f, 1.3f },
		{ TEXT("azure"), S::Q, EFK("AzureBlades/AzureBlades"), P::Forward, 10.f, 12.f, 1.f, 0.8f },
		{ TEXT("azure"), S::R, EFK("HeavensJudgment/HeavensJudgment"), P::Area, 7.5f, 93.f, 1.1f },
		{ TEXT("azure"), S::W, EFK("WingAura/WingAura_Small"), P::Caster, 1.f, 4.f, 1.f, 0.f, EFK("WingAura/WingAura_SmallBack") },
		{ TEXT("azure"), S::F, EFK("WingAura/WingAura"), P::Caster, 1.15f, 4.f, 1.f, 0.f, EFK("WingAura/WingAura_Back") },
		{ TEXT("shogun"), S::W, EFK("FlameSlash/FlameSlash"), P::Forward, 2.6f, 49.f },
		{ TEXT("shogun"), S::R, EFK("BladeComet/BladeComet"), P::Forward, 10.f, 42.f },
		{ TEXT("shogun"), S::D, EFK("LotusAura/LotusAura"), P::Caster, 1.f, 2.f },
		{ TEXT("sylvan"), S::Basic, EFK("BowArrow/BowArrow_Missile"), P::Missile, 0.75f, 0.f, 1.5f, 0.f, EFK("BowArrow/BowArrow_Hit") },
		{ TEXT("sylvan"), S::Q, EFK("BowArrow/BowArrow_Missile"), P::Missile, 1.f, 0.f, 1.f, 0.f, EFK("BowArrow/BowArrow_Hit") },
		{ TEXT("sylvan"), S::W, EFK("BindingVines/BindingVines"), P::Area, 6.5f, 20.f, 1.8f },
		{ TEXT("sylvan"), S::F, EFK("LotusField/LotusField"), P::Area, 5.2f, 32.f, 1.2f },
		{ TEXT("sylvan"), S::R, EFK("ArrowRain/ArrowRain"), P::Area, 6.7f, 14.f },
		{ TEXT("glacia"), S::Basic, EFK("IceArrow/IceArrow_Missile"), P::Missile, 0.75f, 0.f, 1.6f, 0.f, EFK("IceArrow/IceArrow_Hit") },
		{ TEXT("glacia"), S::Q, EFK("IceArrow/IceArrow_Missile"), P::Missile, 1.f, 0.f, 1.3f, 0.f, EFK("IceArrow/IceArrow_Hit") },
		{ TEXT("glacia"), S::R, EFK("IceRain/IceRain"), P::Area, 5.f, 24.f, 1.2f },
		{ TEXT("glacia"), S::F, EFK("FrostNova/FrostNova"), P::Area, 7.f, 16.f },
		{ TEXT("glacia"), S::W, EFK("CrystalFlower/CrystalFlower"), P::Area, 6.f, 14.f },
		{ TEXT("nightshade"), S::W, EFK("VenomClaw/VenomClaw"), P::Forward, 5.f, 6.f, 1.f, 0.5f },
		{ TEXT("nightshade"), S::R, EFK("ShadowRush/ShadowRush"), P::Target, 1.f, 9.f },
		{ TEXT("tigra"), S::W, EFK("FlameClaw/FlameClaw"), P::Forward, 5.f, 6.f, 1.f, 1.f },
		{ TEXT("tigra"), S::D, EFK("ClawOrb/ClawOrb"), P::Caster, 1.f, 12.f },
		{ TEXT("maverick"), S::E, nullptr, P::Guns, 1.f, 0.f },
		{ TEXT("pulsar"), S::W, EFK("ThunderCircle/ThunderCircle"), P::Area, 6.f, 19.f },
		{ TEXT("pulsar"), S::D, EFK("ArcaneBeam/ArcaneBeam"), P::Beam, 14.f, 30.f },
		{ TEXT("pulsar"), S::F, EFK("GravityOrb/GravityOrb"), P::Area, 7.f, 14.f },
		{ TEXT("stella"), S::W, EFK("StarSpires/StarSpires"), P::Area, 6.5f, 20.f, 1.1f },
		{ TEXT("stella"), S::D, EFK("StarVeil/StarVeil"), P::Caster, 0.6f, 12.f },
		{ TEXT("stella"), S::R, EFK("StarfallCircle/StarfallCircle"), P::Area, 6.f, 29.f, 1.2f },
		{ TEXT("stella"), S::F, EFK("StarOrbs/StarOrbs"), P::Area, 5.5f, 60.f, 1.1f },
		{ TEXT("ember"), S::W, EFK("FlameRing/FlameRing"), P::Area, 6.f, 26.f },
		{ TEXT("ember"), S::F, EFK("SunTotem/SunTotem"), P::Area, 7.5f, 20.f, 1.1f },
		{ TEXT("ember"), S::D, EFK("LavaBurst/LavaBurst"), P::Area, 5.f, 8.f },
		{ TEXT("jade"), S::R, EFK("FrostTotemJade/FrostTotemJade"), P::Area, 7.5f, 20.f, 1.1f },
		{ TEXT("jade"), S::W, EFK("HealBloom/HealBloom"), P::Area, 7.f, 4.f },
		{ TEXT("jade"), S::D, EFK("JadeWard/JadeWard"), P::Caster, 1.f, 12.f },
		{ TEXT("jade"), S::F, EFK("LotusAuraJade/LotusAuraJade"), P::Caster, 1.3f, 2.f },
		{ TEXT("raven"), S::E, EFK("ShadowWings/ShadowWings_Ally"), P::Caster, 1.1f, 2.f, 1.f, 0.f, EFK("ShadowWings/ShadowWings_AllyBack") },
		{ TEXT("raven"), S::D, EFK("SoulBurst/SoulBurst"), P::Area, 5.f, 14.f },
		{ TEXT("raven"), S::F, EFK("ClawOrbPurple/ClawOrbPurple"), P::Caster, 1.1f, 12.f },
		// fourth set (buildset4.py)
		{ TEXT("kachi"), S::W, EFK("WindFunnel/WindFunnel"), P::Area, 4.2f, 8.f },
		{ TEXT("kachi"), S::D, EFK("BlessingLight/BlessingLight_Sun"), P::Caster, 1.f, 2.f },
		{ TEXT("ryuji"), S::Q, EFK("CrossBlades/CrossBlades_Missile"), P::Missile, 1.f, 0.f, 1.f, 0.f, EFK("CrossBlades/CrossBlades_Hit") },
		{ TEXT("ryuji"), S::D, EFK("PrismSlash/PrismSlash"), P::Area, 3.8f, 6.f },
		{ TEXT("seraphina"), S::Q, EFK("HeartCharm/HeartCharm_Missile"), P::Missile, 1.f, 0.f, 1.f, 0.f, EFK("HeartCharm/HeartCharm_Hit") },
		{ TEXT("seraphina"), S::F, EFK("BlessingLight/BlessingLight_Pink"), P::Caster, 1.f, 2.f },
		{ TEXT("vex"), S::Q, EFK("GreenGale/GreenGale"), P::Area, 4.3f, 8.f },
		{ TEXT("vex"), S::E, EFK("DuckPond/DuckPond"), P::Area, 5.f, 4.f },
		{ TEXT("vex"), S::D, EFK("VoidLink/VoidLink"), P::Beam, 10.f, 8.f },
		{ TEXT("vex"), S::F, EFK("CosmicVortex/CosmicVortex"), P::Area, 4.9f, 8.f },
		{ TEXT("kage"), S::E, EFK("ThornRing/ThornRing"), P::Area, 5.f, 12.f },
		{ TEXT("ignis"), S::F, EFK("LightTrap/LightTrap"), P::Area, 4.3f, 40.f },
		{ TEXT("volt"), S::Q, EFK("ThunderHoop/ThunderHoop"), P::Area, 4.6f, 8.f },
		{ TEXT("volt"), S::E, EFK("SparkSwarm/SparkSwarm"), P::Area, 4.4f, 8.f },
		{ TEXT("volt"), S::F, EFK("SummonGate/SummonGate"), P::Area, 4.2f, 10.f },
		{ TEXT("titan"), S::E, EFK("BubbleShield/BubbleShield"), P::Caster, 1.f, 5.f },
		{ TEXT("reaper"), S::D, EFK("BloodDrop/BloodDrop"), P::Area, 4.5f, 45.f, 1.2f },
		{ TEXT("vanguard"), S::E, EFK("ManaLeash/ManaLeash"), P::Beam, 9.f, 9.f },
		{ TEXT("havoc"), S::F, EFK("SunLaser/SunLaser"), P::Beam, 12.f, 10.f },
		{ TEXT("havoc"), S::D, EFK("BlessingLight/BlessingLight_Green"), P::Caster, 1.f, 2.f },
		{ TEXT("azure"), S::D, EFK("BlessingLight/BlessingLight_Frost"), P::Caster, 1.f, 2.f },
		{ TEXT("sylvan"), S::E, EFK("VerdantRise/VerdantRise"), P::Caster, 1.f, 4.f },
		{ TEXT("glacia"), S::D, EFK("FrostLance/FrostLance_Missile"), P::Missile, 0.9f, 0.f, 1.f, 0.f, EFK("FrostLance/FrostLance_Hit") },
		{ TEXT("nightshade"), S::D, EFK("SwordMark/SwordMark"), P::Area, 3.7f, 18.f },
		{ TEXT("nightshade"), S::F, EFK("BlessingLight/BlessingLight_Violet"), P::Caster, 1.f, 2.f },
		{ TEXT("maverick"), S::D, EFK("BlessingLight/BlessingLight"), P::Caster, 1.f, 2.f },
		{ TEXT("pulsar"), S::E, EFK("BlessingLight/BlessingLight_Aqua"), P::Caster, 1.f, 2.f },
		{ TEXT("ember"), S::Q, EFK("EmberMark/EmberMark"), P::Beam, 10.f, 8.f },
		{ TEXT("ember"), S::E, EFK("BlessingLight/BlessingLight_Ember"), P::Caster, 1.f, 2.f },
		{ TEXT("jade"), S::Q, EFK("SpiritOrb/SpiritOrb"), P::Forward, 9.f, 24.f },
		{ TEXT("jade"), S::E, EFK("SpiritMist/SpiritMist"), P::Caster, 1.f, 2.f },
		// Cosmic combat set (CosmicVoid, CosmicRed, CosmicRose, CosmicGhost): one picture set per colour, on skills that had no Effekseer effect.
		{ TEXT("kachi"), S::Q, EFK("FireBlast/FireBlast_Comet"), P::Fist, 0.3f, 0.f, 1.f, 0.4f, EFK("FireBlast/FireBlast_Hit") },
		{ TEXT("aegis"), S::E, EFK("CosmicGhost/GhostBurst"), P::Area, 5.f, 1.f },
		{ TEXT("vanguard"), S::D, EFK("BlessingLight/BlessingLight_Aqua"), P::Caster, 1.f, 2.f },
		{ TEXT("ryuji"), S::E, EFK("CosmicRed/RedCurl"), P::Area, 4.2f, 4.f },
		{ TEXT("aegis"), S::Q, EFK("CosmicGhost/GhostFang"), P::Area, 4.3f, 6.f },
		{ TEXT("aegis"), S::R, EFK("CosmicGhost/GhostBurst"), P::Area, 5.f, 1.f },
		{ TEXT("aegis"), S::F, EFK("CosmicRed/RedMeteor"), P::Area, 5.6f, 14.f },
		{ TEXT("seraphina"), S::E, EFK("CosmicRose/RoseMeteor"), P::Area, 4.4f, 14.f },
		{ TEXT("nova"), S::Q, EFK("CosmicGhost/GhostBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("nova"), S::E, EFK("CosmicVoid/VoidBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("nova"), S::D, EFK("CosmicRed/RedSparks"), P::Beam, 10.f, 6.f },
		{ TEXT("kage"), S::Q, EFK("CosmicVoid/VoidSparks"), P::Beam, 10.f, 6.f },
		{ TEXT("kage"), S::R, EFK("CosmicVoid/VoidBurst"), P::Area, 5.f, 1.f },
		{ TEXT("kage"), S::F, EFK("CosmicRed/RedNova"), P::Area, 4.5f, 2.f },
		{ TEXT("freya"), S::E, EFK("CosmicGhost/GhostFang"), P::Area, 4.3f, 6.f },
		{ TEXT("freya"), S::D, EFK("CosmicGhost/GhostBurst"), P::Area, 5.f, 1.f },
		{ TEXT("freya"), S::F, EFK("CosmicVoid/VoidBolts"), P::Area, 4.5f, 6.f },
		{ TEXT("ignis"), S::R, EFK("CosmicRed/RedWeb"), P::Area, 4.4f, 8.f },
		{ TEXT("titan"), S::Q, EFK("CosmicGhost/GhostBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("titan"), S::D, EFK("CosmicGhost/GhostFang"), P::Area, 4.3f, 6.f },
		{ TEXT("titan"), S::F, EFK("CosmicGhost/GhostBurst"), P::Area, 5.f, 1.f },
		{ TEXT("brutus"), S::Q, EFK("CosmicRed/RedBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("brutus"), S::W, EFK("CosmicRed/RedCurl"), P::Area, 4.2f, 4.f },
		{ TEXT("brutus"), S::E, EFK("CosmicRed/RedComet"), P::Beam, 10.f, 9.f },
		{ TEXT("brutus"), S::D, EFK("CosmicRed/RedNova"), P::Area, 4.5f, 2.f },
		{ TEXT("brutus"), S::F, EFK("CosmicRed/RedHalo"), P::Area, 4.5f, 5.f },
		{ TEXT("reaper"), S::E, nullptr, P::Blood, 1.f, 0.f },
		{ TEXT("vanguard"), S::W, EFK("CosmicVoid/VoidRift"), P::Area, 4.4f, 3.f },
		{ TEXT("vanguard"), S::R, EFK("CosmicVoid/VoidBurst"), P::Area, 5.f, 1.f },
		{ TEXT("havoc"), S::Q, EFK("CosmicRed/RedComet"), P::Beam, 10.f, 9.f },
		{ TEXT("havoc"), S::E, EFK("CosmicRed/RedNova"), P::Area, 4.5f, 2.f },
		{ TEXT("azure"), S::E, EFK("CosmicGhost/GhostBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("shogun"), S::Q, EFK("CosmicRed/RedBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("shogun"), S::E, EFK("CosmicRed/RedCurl"), P::Area, 4.2f, 4.f },
		{ TEXT("shogun"), S::F, EFK("CosmicRed/RedHalo"), P::Area, 4.5f, 5.f },
		{ TEXT("sylvan"), S::D, EFK("CosmicGhost/GhostFang"), P::Area, 4.3f, 6.f },
		{ TEXT("glacia"), S::E, EFK("CosmicGhost/GhostBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("nightshade"), S::Q, EFK("CosmicVoid/VoidRail"), P::Beam, 10.f, 8.f },
		{ TEXT("nightshade"), S::E, EFK("CosmicVoid/VoidHalo"), P::Caster, 0.7f, 5.f },
		{ TEXT("tigra"), S::Q, EFK("CosmicRed/RedCurl"), P::Area, 4.2f, 4.f },
		{ TEXT("tigra"), S::E, EFK("CosmicRed/RedNova"), P::Area, 4.5f, 2.f },
		{ TEXT("tigra"), S::R, EFK("CosmicRed/RedComet"), P::Beam, 10.f, 9.f },
		{ TEXT("tigra"), S::F, EFK("CosmicRed/RedWeb"), P::Area, 4.4f, 8.f },
		{ TEXT("maverick"), S::Q, nullptr, P::Guns, 1.f, 0.f },
		{ TEXT("maverick"), S::W, nullptr, P::Guns, 1.f, 0.f },
		{ TEXT("maverick"), S::R, EFK("CosmicRed/RedWeb"), P::Area, 4.4f, 8.f },
		{ TEXT("maverick"), S::F, nullptr, P::Guns, 1.f, 0.f },
		{ TEXT("maverick"), S::Basic, nullptr, P::Guns, 1.f, 0.f },
		{ TEXT("pulsar"), S::Q, EFK("CosmicGhost/GhostBeam"), P::Beam, 10.f, 10.f },
		{ TEXT("pulsar"), S::R, EFK("CosmicVoid/VoidBolts"), P::Area, 4.5f, 6.f },
		{ TEXT("stella"), S::Q, EFK("CosmicVoid/VoidBlade"), P::Area, 4.2f, 8.f },
		{ TEXT("stella"), S::E, EFK("CosmicVoid/VoidSparks"), P::Beam, 10.f, 6.f },
		{ TEXT("ember"), S::R, EFK("CosmicRed/RedMeteor"), P::Area, 5.6f, 14.f },
		{ TEXT("raven"), S::Q, EFK("CosmicVoid/VoidFang"), P::Area, 4.3f, 6.f },
		{ TEXT("raven"), S::W, EFK("CosmicVoid/VoidHalo"), P::Area, 4.5f, 5.f },
		{ TEXT("raven"), S::R, EFK("CosmicVoid/VoidPortal"), P::Area, 4.4f, 10.f },
	};

	// hero -> looping aura (buildset5.py)
	const TPair<const TCHAR*, const TCHAR*> AuraTable[] =
	{
		{ TEXT("sylvan"), EFK("HeroAuras/LeafCircle") },
		{ TEXT("pulsar"), EFK("HeroAuras/CellCircle") },
		{ TEXT("ember"), EFK("HeroAuras/BurnCircle") },
		{ TEXT("azure"), EFK("HeroAuras/TideCircle") },
		{ TEXT("kachi"), EFK("HeroAuras/GoldFlame") },
		{ TEXT("seraphina"), EFK("HeroAuras/ThornCircle") },
		{ TEXT("vex"), EFK("HeroAuras/CardRing") },
		{ TEXT("stella"), EFK("HeroAuras/StarCircle") },
		{ TEXT("ignis"), EFK("HeroAuras/LavaCircle") },
		{ TEXT("volt"), EFK("HeroAuras/VoltSpikes") },
		{ TEXT("reaper"), EFK("HeroAuras/BloodRings") },
		{ TEXT("aegis"), EFK("HeroAuras/SunShield") },
		{ TEXT("shogun"), EFK("HeroAuras/SunBurst") },
		{ TEXT("jade"), EFK("HeroAuras/SpiritEye") },
		{ TEXT("ryuji"), EFK("HeroAuras/EightSigns") },
		{ TEXT("nightshade"), EFK("HeroAuras/RoseSphere") },
	};
	constexpr float MissileCmPerSec = 3000.f;
	constexpr float BeamSpeed = 2.2f;	// beams are over quickly: a long one would swing about with the weapon of a caster who walks on
	constexpr float MostTurn = 1.f;		// radians a beam turns to keep pointing at its spot when the caster walks past it

	/** Their beams and shots leave the tip of the staff or the mouth of the gun; the others' come from the chest. */
	bool FromWeapon(FName Id)
	{
		static const TSet<FName> Ids = { TEXT("freya"), TEXT("nova"), TEXT("volt"), TEXT("havoc"), TEXT("pulsar"), TEXT("maverick"), TEXT("ember"), TEXT("seraphina"), TEXT("stella"), TEXT("jade"), TEXT("sylvan"), TEXT("glacia") };
		return Ids.Contains(Id);
	}
	/** Their dashes leave a streak. */
	bool LeavesStreak(FName Id)
	{
		static const TSet<FName> Ids = { TEXT("vanguard"), TEXT("havoc"), TEXT("azure"), TEXT("shogun"), TEXT("sylvan"), TEXT("glacia"), TEXT("nightshade"), TEXT("tigra"), TEXT("pulsar"), TEXT("stella"), TEXT("ember"), TEXT("jade"), TEXT("raven") };
		return Ids.Contains(Id);
	}
	/** The other beams are drawn 1 m above their own origin. */
	bool IsFlatBeam(const TCHAR* Asset)
	{
		const FStringView A(Asset);
		return A == TEXTVIEW("IceBeam/IceBeam") || A == TEXTVIEW("ArcaneBeam/ArcaneBeam") || A == TEXTVIEW("Flamethrower/Flamethrower");
	}
	const FKWSkillDef* SkillOf(FName Id, EKWSkillSlot Slot)
	{
		return UKWHeroData::GetClassSkills(Id).FindByPredicate([Slot](const FKWSkillDef& D) { return D.Slot == Slot; });
	}
	FVector FistOf(const AKWHeroCharacter& Hero)
	{
		static const FName Bone(TEXT("hand_r"));
		const USkeletalMeshComponent* Mesh = Hero.GetMesh();
		return Mesh && Mesh->GetBoneIndex(Bone) != INDEX_NONE ? Mesh->GetBoneLocation(Bone) : Hero.GetActorLocation() + Hero.GetActorForwardVector() * 80.f;
	}

	/** The point between the shoulder blades, where worn wings are fixed. It follows the animated body. */
	FVector BackOf(const AKWHeroCharacter& Hero)
	{
		const USkeletalMeshComponent* Mesh = Hero.GetMesh();
		for (const TCHAR* Bone : { TEXT("spine_05"), TEXT("spine_04"), TEXT("spine_03") })
		{
			if (Mesh && Mesh->GetBoneIndex(Bone) != INDEX_NONE)
			{
				return Mesh->GetBoneLocation(Bone);
			}
		}
		return Hero.GetFeetLocation() + FVector(0.f, 0.f, 135.f);
	}
}

UKWSkillEffectSubsystem* UKWSkillEffectSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UKWSkillEffectSubsystem>() : nullptr;
}

const FKWSkillEffectDef* UKWSkillEffectSubsystem::Find(FName Hero, EKWSkillSlot Slot)
{
	for (const FKWSkillEffectDef& D : Table)
	{
		if (D.Slot == Slot && Hero == D.Hero)
		{
			return &D;
		}
	}
	return nullptr;
}

bool UKWSkillEffectSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && !IsRunningDedicatedServer();
}

TStatId UKWSkillEffectSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UKWSkillEffectSubsystem, STATGROUP_Tickables);
}

bool UKWSkillEffectSubsystem::IsReady() const
{
	return SystemComponent != nullptr && CVarKWSkillEffects.GetValueOnGameThread() != 0;
}

void UKWSkillEffectSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!FApp::CanEverRender())
	{
		return;		// headless game server (-nullrhi): nothing would ever draw or finish the effects
	}
	// menus have no units and need no effects
	if (!InWorld.GetGameState<AKWGameState>() && InWorld.GetNetMode() != NM_Client)
	{
		return;
	}
	for (const FKWSkillEffectDef& D : Table)
	{
		if (D.Slot != EKWSkillSlot::Basic || !D.Asset)
		{
			continue;
		}
		const FString Name = FPaths::GetPath(D.Asset);
		for (const FString& N : { Name, Name + TEXT("Trail") })
		{
			if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/KachiWars/VFX/Arrows/SM_KW_%s.SM_KW_%s"), *N, *N)))
			{
				ArrowMeshes.Add(N, M);
			}
			else
			{
				UE_LOG(LogKachiWars, Warning, TEXT("KW: arrow mesh missing: %s"), *N);
			}
		}
	}
#if WITH_KW_EFFEKSEER
	UClass* Cls = LoadClass<AActor>(nullptr, TEXT("/Effekseer/BluePrints/BP_EffekseerSystem.BP_EffekseerSystem_C"));
	if (!Cls)
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KW: Effekseer system blueprint missing, the skills use their Niagara effects"));
		return;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SystemActor = InWorld.SpawnActor<AActor>(Cls, FTransform::Identity, Params);
	if (UEffekseerSystemComponent* Sys = SystemActor ? SystemActor->FindComponentByClass<UEffekseerSystemComponent>() : nullptr)
	{
		Sys->bDrawAllEffects = true;
		Sys->MarkRenderStateDirty();
		SystemComponent = Sys;
	}
	for (const FKWSkillEffectDef& D : Table)
	{
		if (D.Asset)
		{
			LoadQueue.AddUnique(D.Asset);
		}
		if (D.HitAsset)
		{
			LoadQueue.AddUnique(D.HitAsset);
		}
	}
	for (const auto& A : AuraTable)
	{
		LoadQueue.AddUnique(A.Value);
	}
#endif
}

UObject* UKWSkillEffectSubsystem::LoadEffect(const TCHAR* Asset)
{
#if WITH_KW_EFFEKSEER
	if (const TObjectPtr<UObject>* Found = Effects.Find(Asset))
	{
		return *Found;
	}
	FString Folder, Name;
	FString(Asset).Split(TEXT("/"), &Folder, &Name);
	UEffekseerEffect* E = LoadObject<UEffekseerEffect>(nullptr, *FString::Printf(TEXT("/Game/KachiWars/EffekseerVFX/%s/%s.%s"), *Folder, *Name, *Name));
	if (E)
	{
		// creates the materials now instead of in the first cast
		CastChecked<UEffekseerSystemComponent>(SystemComponent)->AssignMaterials(E, nullptr);
	}
	else
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KW: skill effect missing: %s"), Asset);
	}
	Effects.Add(Asset, E);
	return E;
#else
	return nullptr;
#endif
}

int32 UKWSkillEffectSubsystem::Start(const TCHAR* Asset, const FVector& Location, const FQuat& Rot, float Scale, float Rate)
{
#if WITH_KW_EFFEKSEER
	UEffekseerEffect* E = Cast<UEffekseerEffect>(LoadEffect(Asset));
	UEffekseerSystemComponent* Sys = Cast<UEffekseerSystemComponent>(SystemComponent);
	if (E && Sys)
	{
		const FEffekseerHandle H = Sys->Play(E, Location);
		Sys->SetEffectRotation(H, Rot);
		Sys->SetEffectScaling(H, FVector(Scale));
		Sys->SetEffectSpeed(H, Rate);
		return H.ID;
	}
#endif
	return -1;
}

void UKWSkillEffectSubsystem::PlayCast(AKWHeroCharacter* Hero, const FKWSkillDef& Skill, const FVector& Origin, const FVector& Target, float HitDelay)
{
	const FKWSkillEffectDef* Def = Hero ? Find(Hero->GetClassDef().Id, Skill.Slot) : nullptr;
	if (!Def)
	{
		return;
	}
	const FVector Feet(0.f, 0.f, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float RadiusCm = KW_M(FMath::Max(3.f, Skill.Radius));
	FVector Dir = (Target - Origin).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = Hero->GetActorForwardVector().GetSafeNormal2D();
	}
	FVector To = Target - Feet;
	if (Skill.Shape == EKWSkillShape::DashCorridor)
	{
		To = Origin - Feet + Dir * KW_M(Skill.DashDist);
	}
	else if (Skill.Shape == EKWSkillShape::LineShot)
	{
		To = Origin - Feet + Dir * KW_M(Skill.Range);
	}
	else if (Skill.Shape == EKWSkillShape::SelfCircle)
	{
		To = Origin - Feet;
	}
	FVector From = Origin - Feet;
	float Scale = Def->SizeM;
	switch (Def->Place)
	{
	case EKWEfkPlace::Guns:
	case EKWEfkPlace::Blood:
		From = To;
		Scale = RadiusCm;
		break;
	case EKWEfkPlace::Area:
		Scale = FMath::Clamp(RadiusCm / KW_M(Def->SizeM), 0.4f, 1.8f);
		From = To;
		break;
	case EKWEfkPlace::Target:
		From = To;
		break;
	case EKWEfkPlace::Beam:
		From = Origin + Dir * 70.f;
		To.Z = From.Z;
		[[fallthrough]];
	case EKWEfkPlace::Forward:
		Scale = FMath::Clamp((FVector::Dist2D(From, To) + Def->Reach * RadiusCm) / KW_M(Def->SizeM), 0.45f, Def->SizeM < 4.f ? 1.8f : 1.3f);
		if (Def->Place == EKWEfkPlace::Forward)
		{
			To = From + Dir * 100.f;	// only the direction is used
		}
		break;
	case EKWEfkPlace::Missile:
		From = Origin + Dir * 70.f;
		To.Z = From.Z;
		break;
	default:
		break;
	}
	if (UKWSkillEffectSubsystem* Self = Get(Hero))
	{
		Self->PlayLocal(*Def, Hero, From, To, Scale, HitDelay);
	}
	const UWorld* W = Hero->GetWorld();
	if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
	{
		if (AKWGameState* GS = W->GetGameState<AKWGameState>())
		{
			GS->MulticastSkillEffect(Hero, Hero->GetClassDef().Id, Skill.Slot, From, To, Scale, HitDelay, nullptr);
		}
	}
}

void UKWSkillEffectSubsystem::PlayBasicMissile(AKWHeroCharacter* Hero, AActor* Aim, const FVector& From, const FVector& To, float FlightTime)
{
	const FKWSkillEffectDef* Def = Hero ? Find(Hero->GetClassDef().Id, EKWSkillSlot::Basic) : nullptr;
	if (!Def)
	{
		return;
	}
	if (UKWSkillEffectSubsystem* Self = Get(Hero))
	{
		Self->PlayLocal(*Def, Hero, From, To, Def->SizeM, FlightTime, Aim);
	}
	const UWorld* W = Hero->GetWorld();
	if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
	{
		if (AKWGameState* GS = W->GetGameState<AKWGameState>())
		{
			GS->MulticastSkillEffect(Hero, Hero->GetClassDef().Id, EKWSkillSlot::Basic, From, To, Def->SizeM, FlightTime, Aim);
		}
	}
}

void UKWSkillEffectSubsystem::PlayLocal(const FKWSkillEffectDef& Def, AKWHeroCharacter* Hero, const FVector& Location, const FVector& Target, float Scale, float HitDelay, AActor* Aim)
{
	UKWSmallFxSubsystem* Small = UKWSmallFxSubsystem::Get(this);
	if (Def.Place == EKWEfkPlace::Guns)
	{
		if (Small && (IsReady() || Def.Slot == EKWSkillSlot::Basic))
		{
			Small->CastGuns(Hero, Def.Slot, Target, Scale, HitDelay, Aim);
		}
		return;
	}
	if (Small && IsReady() && Hero && Def.Slot != EKWSkillSlot::Basic && FCString::Strcmp(Def.Hero, TEXT("reaper")) == 0)
	{
		// the blood adds to the other effects of Reaper
		const FKWSkillDef* Skill = SkillOf(Def.Hero, Def.Slot);
		Small->CastBlood(Hero, Def.Slot, Target, Skill ? KW_M(Skill->Radius) : 300.f, HitDelay);
	}
	if (!Def.Asset)
	{
		return;
	}
	if (!IsReady())
	{
		if (Def.Slot == EKWSkillSlot::Basic)
		{
			LaunchArrow(Def.Asset, Aim, Location, Target, Scale, HitDelay);
		}
		return;
	}
	FPlaying& X = Playing.AddDefaulted_GetRef();
	X.Def = &Def;
	X.Hero = Hero;
	X.Aim = Aim;
	X.From = Location;
	X.To = Target;
	X.Scale = Scale;
	X.HitDelay = FMath::Max(0.02f, HitDelay);
	FVector Dir = (Target - Location).GetSafeNormal();
	if (Dir.IsNearlyZero() && Hero)
	{
		Dir = Hero->GetActorForwardVector();
	}
	// the effects face +Z in Effekseer, which is +Y in Unreal
	X.Rot = FQuat(FVector::UpVector, FMath::Atan2(Dir.Y, Dir.X) - UE_HALF_PI);
	X.Lead = Def.Slot == EKWSkillSlot::Basic ? X.HitDelay : Def.Place == EKWEfkPlace::Missile
		? FMath::Clamp((float)FVector::Dist(Location, Target) / MissileCmPerSec, 0.08f, X.HitDelay)
		: Def.Place == EKWEfkPlace::Fist ? X.HitDelay
		: Def.HitFrame / 60.f / (Def.Place == EKWEfkPlace::Beam ? BeamSpeed : 1.f);
	if (!Hero || Def.Slot == EKWSkillSlot::Basic)
	{
		return;
	}
	const FName Id(Def.Hero);
	const FKWSkillDef* Skill = SkillOf(Id, Def.Slot);
	const bool bDash = Skill && Skill->Shape == EKWSkillShape::DashCorridor;
	X.Start = Hero->GetActorLocation();
	X.Dir = Dir.GetSafeNormal2D();
	X.bStreak = bDash && LeavesStreak(Id);
	if (Def.Place == EKWEfkPlace::Beam)
	{
		X.bHeld = true;
		X.bTip = FromWeapon(Id) && !bDash;
		X.bAims = Skill && (Skill->Shape == EKWSkillShape::GroundCircle || Skill->Shape == EKWSkillShape::SkyStrike);
		X.Length = KW_M(Def.SizeM);
	}
	else
	{
		X.bLeavesTip = FromWeapon(Id) && Def.Place == EKWEfkPlace::Missile;
		if (Small && FromWeapon(Id) && Def.Place == EKWEfkPlace::Area && Skill && Skill->Shape != EKWSkillShape::SelfCircle && !bDash && FVector::Dist2D(X.Start, Target) > 250.0)
		{
			// a spell that lands elsewhere is shot there
			const FLinearColor Color = Hero->GetClassDef().Color;
			Small->Play(TEXT("muzzle"), Hero->GetWeaponTipLocation(), Color, 0.8f);
			Small->Streak(Hero->GetWeaponTipLocation(), Target + FVector(0, 0, 40.f), Color, 70.f, 0.3f);
		}
	}
}

FVector UKWSkillEffectSubsystem::BeamOrigin(const FPlaying& X)
{
	return IsFlatBeam(X.Def->Asset) ? X.From : X.From - X.Rot.RotateVector(FVector(0, 0, 100.f * X.Scale));
}

void UKWSkillEffectSubsystem::HoldBeam(FPlaying& X, const AKWHeroCharacter& Hero, float DeltaTime) const
{
	const FVector Chest = Hero.GetActorLocation();
	if (X.bHit)
	{
		X.From = Chest + X.Arm;		// fired: it only moves with the caster, whatever the weapon does now
		return;
	}
	float Yaw = FMath::Atan2(X.Dir.Y, X.Dir.X);
	double Way = FVector::Dist2D(X.To, X.Start);
	if (X.bAims && FVector::Dist2D(X.To, Chest) > 100.0)
	{
		const FVector D = X.To - Chest;
		Yaw += FMath::Clamp(FMath::FindDeltaAngleRadians(Yaw, static_cast<float>(FMath::Atan2(D.Y, D.X))), -MostTurn, MostTurn);
		Way = D.Size2D();
	}
	const FVector Dir(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.f);
	if (X.bTip)
	{
		const FVector Arm = Hero.GetWeaponTipLocation() - Chest;
		X.Arm = X.bArm ? FMath::Lerp(X.Arm, Arm, 1.f - FMath::Exp(-60.f * DeltaTime)) : Arm;
		X.bArm = true;
	}
	else
	{
		X.Arm = Dir * 70.f;
	}
	X.From = Chest + X.Arm;
	const FVector End = Chest + Dir * FMath::Max(Way, 300.0), Shot = X.bTip ? End - X.From : Dir;
	// +Y of the effect looks along the shot
	X.Rot = FRotationMatrix::MakeFromYZ(Shot.GetSafeNormal(), FVector::UpVector).ToQuat();
	const FKWSkillDef* Skill = SkillOf(X.Def->Hero, X.Def->Slot);
	const float Radius = KW_M(FMath::Max(3.f, Skill ? Skill->Radius : 3.f));
	X.Scale = FMath::Clamp(static_cast<float>(FVector::Dist(X.From, End) + X.Def->Reach * Radius) / FMath::Max(1.f, X.Length), 0.45f, X.Def->SizeM < 4.f ? 1.8f : 1.3f);
}

void UKWSkillEffectSubsystem::LaunchArrow(const TCHAR* Asset, AActor* Aim, const FVector& From, const FVector& To, float Scale, float FlightTime)
{
	const FString Name = FPaths::GetPath(Asset);
	UStaticMesh* Meshes[2] = { ArrowMeshes.FindRef(Name), ArrowMeshes.FindRef(Name + TEXT("Trail")) };
	if (!Meshes[0] || !Meshes[1])
	{
		return;
	}
	if (!ArrowActor)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		ArrowActor = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
		if (!ArrowActor)
		{
			return;
		}
	}
	int32 Index = Arrows.IndexOfByPredicate([](const FArrow& A) { return !A.bFlying; });
	if (Index == INDEX_NONE)
	{
		Index = Arrows.AddDefaulted();
		for (int32 i = 0; i < 2; ++i)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(ArrowActor);
			C->SetMobility(EComponentMobility::Movable);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			C->SetCastShadow(false);
			C->RegisterComponent();
			ArrowParts.Add(C);
		}
	}
	FArrow& A = Arrows[Index];
	A.Aim = Aim;
	A.From = From;
	A.To = To;
	A.Age = 0.f;
	A.FlightTime = FMath::Max(0.05f, FlightTime);
	A.Scale = Scale;
	A.bFlying = true;
	for (int32 i = 0; i < 2; ++i)
	{
		ArrowParts[2 * Index + i]->SetStaticMesh(Meshes[i]);
	}
	PlaceArrow(Index);
	for (int32 i = 0; i < 2; ++i)
	{
		ArrowParts[2 * Index + i]->SetVisibility(true);
	}
}

void UKWSkillEffectSubsystem::PlaceArrow(int32 Index)
{
	const FArrow& A = Arrows[Index];
	const FVector Pos = FMath::Lerp(A.From, A.To, FMath::Clamp(A.Age / A.FlightTime, 0.f, 1.f));
	const FQuat Rot = (A.To - A.From).ToOrientationQuat();
	// the trail is 520 cm long and grows out of the bow
	const float Grown = FMath::Clamp((float)FVector::Dist(A.From, Pos) / (520.f * A.Scale), 0.05f, 1.f);
	ArrowParts[2 * Index]->SetWorldTransform(FTransform(Rot, Pos, FVector(A.Scale)));
	ArrowParts[2 * Index + 1]->SetWorldTransform(FTransform(Rot, Pos, FVector(A.Scale * Grown, A.Scale, A.Scale)));
}

void UKWSkillEffectSubsystem::TickArrows(float DeltaTime)
{
	for (int32 i = 0; i < Arrows.Num(); ++i)
	{
		FArrow& A = Arrows[i];
		if (!A.bFlying)
		{
			continue;
		}
		A.Age += DeltaTime;
		if (A.Age >= A.FlightTime)
		{
			A.bFlying = false;
			ArrowParts[2 * i]->SetVisibility(false);
			ArrowParts[2 * i + 1]->SetVisibility(false);
			continue;
		}
		if (const AActor* Aim = A.Aim.Get(); Aim && !Aim->IsHidden())
		{
			A.To = Aim->GetActorLocation();
		}
		PlaceArrow(i);
	}
}

bool UKWSkillEffectSubsystem::HasAura(FName HeroId)
{
	for (const auto& A : AuraTable)
	{
		if (HeroId == A.Key)
		{
			return true;
		}
	}
	return false;
}

void UKWSkillEffectSubsystem::CountAuras(const AKWHeroCharacter* Of, int32& Tracked, int32& Drawn) const
{
	Tracked = Drawn = 0;
#if WITH_KW_EFFEKSEER
	for (const auto& A : Auras)
	{
		if (Of && A.Key.Get() != Of)
		{
			continue;
		}
		++Tracked;
		FEffekseerHandle H;
		H.Effect = Cast<UEffekseerEffect>(Effects.FindRef(A.Value.Key));
		H.System = Cast<UEffekseerSystemComponent>(SystemComponent);
		H.ID = A.Value.Value;
		Drawn += H.System && H.System->Exists(H) ? 1 : 0;
	}
#endif
}

void UKWSkillEffectSubsystem::TickAuras()
{
#if WITH_KW_EFFEKSEER
	UEffekseerSystemComponent* Sys = Cast<UEffekseerSystemComponent>(SystemComponent);
	if (!Sys)
	{
		return;
	}
	const bool bOn = IsReady() && CVarKWHeroAuras.GetValueOnGameThread() != 0 && LoadQueue.Num() == 0;
	auto Handle = [this, Sys](const TPair<const TCHAR*, int32>& A)
	{
		FEffekseerHandle H;
		H.Effect = Cast<UEffekseerEffect>(LoadEffect(A.Key));
		H.System = Sys;
		H.ID = A.Value;
		return H;
	};
	auto Wanted = [bOn](const AKWHeroCharacter* Hero) -> const TCHAR*
	{
		if (!bOn || !IsValid(Hero) || Hero->IsHidden() || Hero->IsDead())
		{
			return nullptr;
		}
		const FName Id = Hero->GetClassDef().Id;
		for (const auto& A : AuraTable)
		{
			if (Id == A.Key)
			{
				return A.Value;
			}
		}
		return nullptr;
	};
	for (auto It = Auras.CreateIterator(); It; ++It)
	{
		const AKWHeroCharacter* Hero = It.Key().Get();
		if (Wanted(Hero) != It.Value().Key)
		{
			Sys->Stop(Handle(It.Value()));	// not StopRoot: the parts of a looping effect would live on
			It.RemoveCurrent();
		}
	}
	for (TActorIterator<AKWHeroCharacter> It(GetWorld()); It; ++It)
	{
		const TCHAR* Asset = Wanted(*It);
		if (!Asset)
		{
			continue;
		}
		const FQuat Rot(FVector::UpVector, FMath::DegreesToRadians(It->GetActorRotation().Yaw) - UE_HALF_PI);
		if (const TPair<const TCHAR*, int32>* A = Auras.Find(*It))
		{
			const FEffekseerHandle H = Handle(*A);
			Sys->SetEffectPosition(H, It->GetFeetLocation());
			Sys->SetEffectRotation(H, Rot);
		}
		else if (const int32 Id = Start(Asset, It->GetFeetLocation(), Rot, 1.f, 1.f); Id >= 0)
		{
			Auras.Add(*It, { Asset, Id });
		}
	}
#endif
}

void UKWSkillEffectSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TickArrows(DeltaTime);
#if WITH_KW_EFFEKSEER
	UEffekseerSystemComponent* Sys = Cast<UEffekseerSystemComponent>(SystemComponent);
	if (!Sys)
	{
		return;
	}
	if (LoadQueue.Num() > 0)
	{
		LoadEffect(LoadQueue.Pop(EAllowShrinking::No));	// one per frame, behind the loading screen
	}
	TickAuras();
	auto Handle = [Sys](const FPlaying& X, const TCHAR* Asset, UObject* E)
	{
		FEffekseerHandle H;
		H.Effect = Cast<UEffekseerEffect>(E);
		H.System = Sys;
		H.ID = X.Handle;
		return H;
	};
	for (int32 i = Playing.Num() - 1; i >= 0; --i)
	{
		FPlaying& X = Playing[i];
		X.Age += DeltaTime;
		const EKWEfkPlace Place = X.Def->Place;
		const AKWHeroCharacter* Hero = X.Hero.Get();
		// a basic attack that has left the weapon lands even if the shooter dies
		const bool bGone = X.Def->Slot != EKWSkillSlot::Basic && (!Hero || Hero->IsDead());
		if (!X.bStarted)
		{
			if (bGone)
			{
				Playing.RemoveAtSwap(i);
				continue;
			}
			if (X.Age < X.HitDelay - X.Lead)
			{
				continue;
			}
			if (X.bHeld && Hero)
			{
				HoldBeam(X, *Hero, DeltaTime);
			}
			else if (X.bLeavesTip && Hero)
			{
				X.From = Hero->GetWeaponTipLocation();
				if (UKWSmallFxSubsystem* Small = UKWSmallFxSubsystem::Get(this))
				{
					Small->Play(TEXT("muzzle"), X.From, Hero->GetClassDef().Color, 0.8f);
				}
			}
			else if (Place == EKWEfkPlace::Fist && Hero)
			{
				X.From = FistOf(*Hero);
			}
			// an effect with a longer wind-up than the skill plays its wind-up faster, so its hit lands with the damage
			const float Left = FMath::Max(0.02f, X.HitDelay - X.Age);
			const float Pace = Place == EKWEfkPlace::Beam ? BeamSpeed : 1.f;
			X.Handle = Start(X.Def->Asset, X.bHeld ? BeamOrigin(X) : X.From, X.Rot, X.Scale, Place == EKWEfkPlace::Missile || Place == EKWEfkPlace::Fist ? 1.f : FMath::Clamp(Pace * X.Lead / Left, 0.5f, 6.f));
			X.bStarted = true;
			if (Place == EKWEfkPlace::Caster && X.Def->HitAsset)
			{
				X.BackHandle = Start(X.Def->HitAsset, BackOf(*Hero), X.Rot, X.Scale, 1.f);
			}
			if (X.Handle < 0)
			{
				Playing.RemoveAtSwap(i);
				continue;
			}
		}
		const FEffekseerHandle H = Handle(X, X.Def->Asset, LoadEffect(X.Def->Asset));
		FEffekseerHandle Back;
		if (X.BackHandle >= 0)
		{
			Back = Handle(X, X.Def->HitAsset, LoadEffect(X.Def->HitAsset));
			Back.ID = X.BackHandle;
		}
		if (!X.bHit && bGone)
		{
			Sys->Stop(H);	// the caster died in the wind-up: the skill never lands
			if (X.BackHandle >= 0)
			{
				Sys->Stop(Back);
			}
			Playing.RemoveAtSwap(i);
			continue;
		}
		if (Place == EKWEfkPlace::Caster && Hero)
		{
			Sys->SetEffectPosition(H, Hero->GetFeetLocation());
			const FQuat Facing(FVector::UpVector, FMath::DegreesToRadians(Hero->GetActorRotation().Yaw) - UE_HALF_PI);
			Sys->SetEffectRotation(H, Facing);
			if (X.BackHandle >= 0)
			{
				Sys->SetEffectPosition(Back, BackOf(*Hero));
				Sys->SetEffectRotation(Back, Facing);
			}
			if (bGone)
			{
				Sys->StopRoot(H);
				if (X.BackHandle >= 0)
				{
					Sys->Stop(Back);
					X.BackHandle = -1;
				}
			}
		}
		if (X.bHeld && Hero)
		{
			HoldBeam(X, *Hero, DeltaTime);
			Sys->SetEffectPosition(H, BeamOrigin(X));
			Sys->SetEffectRotation(H, X.Rot);
			Sys->SetEffectScaling(H, FVector(X.Scale));
			if (bGone || Hero->IsHidden())
			{
				Sys->Stop(H);		// into the fog or the grass: nothing may lead there
			}
		}
		if (Place == EKWEfkPlace::Fist && Hero)
		{
			Sys->SetEffectPosition(H, FistOf(*Hero));
		}
		if (Place == EKWEfkPlace::Missile && !X.bHit)
		{
			if (const AActor* Aim = X.Aim.Get(); Aim && !Aim->IsHidden())
			{
				X.To = Aim->GetActorLocation();
				const FVector D = X.To - X.From;
				X.Rot = FQuat(FVector::UpVector, FMath::Atan2(D.Y, D.X) - UE_HALF_PI);
				Sys->SetEffectRotation(H, X.Rot);
			}
			const float T = FMath::Clamp(1.f - (X.HitDelay - X.Age) / X.Lead, 0.f, 1.f);
			Sys->SetEffectPosition(H, FMath::Lerp(X.From, X.To, T));
		}
		if (!X.bHit && X.Age >= X.HitDelay)
		{
			X.bHit = true;
			if (X.bStreak && Hero)
			{
				if (UKWSmallFxSubsystem* Small = UKWSmallFxSubsystem::Get(this))
				{
					Small->Streak(X.Start, Hero->GetActorLocation(), Hero->GetClassDef().Color, 100.f, 0.4f);
				}
			}
			if (Place == EKWEfkPlace::Fist)
			{
				Sys->Stop(H);	// the flame dies down on the fist
				Start(X.Def->HitAsset, FistOf(*Hero) + Hero->GetActorForwardVector() * 40.f, X.Rot, X.Def->Reach, 1.f);
			}
			else if (Place != EKWEfkPlace::Missile)
			{
				Sys->SetEffectSpeed(H, X.Def->TailRate * (Place == EKWEfkPlace::Beam ? BeamSpeed : 1.f));
				const FKWSkillDef* Skill = X.bHeld ? SkillOf(X.Def->Hero, X.Def->Slot) : nullptr;
				X.bHeld = X.bHeld && !(Skill && Skill->DashDist > 0.f);		// the caster now flies along it: it stays as their trail
			}
			else if (X.Def->HitAsset)
			{
				// Reach of a missile row = how far its burst leans back (degrees), so the high game camera sees its face
				const FQuat Lean(X.Rot.GetAxisX(), FMath::DegreesToRadians(X.Def->Reach));
				Start(X.Def->HitAsset, X.To, Lean * X.Rot, X.Scale, X.Def->TailRate);
			}
		}
		if (Place == EKWEfkPlace::Missile && X.bHit)
		{
			// the missile loops until stopped: fade it out inside the flash of the burst
			const float Fade = 1.f - (X.Age - X.HitDelay) / 0.12f;
			if (Fade > 0.f)
			{
				Sys->SetEffectAllColor(H, FColor(255, 255, 255, (uint8)(255.f * Fade)));
				continue;
			}
			Sys->Stop(H);
		}
		if (X.bHit && ((!Sys->Exists(H) && (X.BackHandle < 0 || !Sys->Exists(Back))) || X.Age > 12.f || (Place != EKWEfkPlace::Caster && !X.bHeld)))
		{
			Playing.RemoveAtSwap(i);
		}
	}
#endif
}
