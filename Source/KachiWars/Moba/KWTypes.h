// Kachi Wars — shared gameplay types (enums, data rows, event payloads).
// Units: the spec is in metres; everything here that says "(m)" is metres and is converted with KW_M (×100) at use.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "KWTypes.generated.h"

class AKWUnitBase;
class AKWHeroCharacter;

/** 1 m = 100 cm (Contracts §3). */
#define KW_M(x) ((x) * 100.f)

namespace KWTeam
{
	constexpr uint8 Red = 0;      // player team, WEST base (x = -42 m)
	constexpr uint8 Blue = 1;     // enemy, EAST base (x = +42 m)
	constexpr uint8 Neutral = 2;

	KACHIWARS_API FLinearColor Color(uint8 Team);
	KACHIWARS_API FString Name(uint8 Team);
	/** +1 for red (marches toward +X), -1 for blue. */
	inline float MarchSign(uint8 Team) { return Team == Red ? 1.f : -1.f; }
}

namespace KWColors
{
	KACHIWARS_API FLinearColor Hex(const TCHAR* InHex);
}

UENUM(BlueprintType)
enum class EKWDamageType : uint8
{
	Physical,
	Magical,
	Pure,
	Siege,
	Heal	UMETA(ToolTip = "Only used in damage events for heal popups"),
};

UENUM(BlueprintType)
enum class EKWSkillSlot : uint8
{
	Basic,
	Q,
	W,
	E,
	D,
	R,
	F,
	FlashStep,
	Guard,
	Recall,
	LimitBurst,
	MAX	UMETA(Hidden)
};

/** Index into the 6 learnable skill slots (Q..F) or INDEX_NONE. */
inline int32 KWSkillIndex(EKWSkillSlot Slot)
{
	const int32 V = (int32)Slot - (int32)EKWSkillSlot::Q;
	return (V >= 0 && V < 6) ? V : INDEX_NONE;
}
inline EKWSkillSlot KWSlotFromIndex(int32 Index) { return (EKWSkillSlot)((int32)EKWSkillSlot::Q + Index); }

UENUM(BlueprintType)
enum class EKWSkillShape : uint8
{
	GroundCircle	UMETA(ToolTip = "Circle of Radius at the cursor clamped to Range"),
	SelfCircle		UMETA(ToolTip = "Circle of Radius around the caster"),
	DashCorridor	UMETA(ToolTip = "Caster dashes DashDist; hits along the corridor (perp radius*0.78, -0.8..len+3.2 m) or within Radius of the end"),
	SkyStrike		UMETA(ToolTip = "Delayed (0.36 s) impact at the target point"),
	LineShot		UMETA(ToolTip = "Straight lane of length Range and half width Radius in front of the caster; the caster does not move"),
};

/** How a skill with DashDist moves its caster. */
UENUM(BlueprintType)
enum class EKWSkillMove : uint8
{
	Dash		UMETA(ToolTip = "Toward the aim point"),
	DashBack	UMETA(ToolTip = "Away from the aim point, still facing it"),
	Blink		UMETA(ToolTip = "Instant, toward the aim point"),
};

/** Who gets a skill's heal or shield. */
UENUM(BlueprintType)
enum class EKWAllyScope : uint8
{
	Default			UMETA(ToolTip = "Heal: caster + 72 % to allies nearby (or everywhere with bGlobalHeal). Shield: caster only"),
	SelfOnly,
	SelfAndNearby	UMETA(ToolTip = "Caster and every ally within AllyRadius, full amount"),
	Lowest			UMETA(ToolTip = "The ally (or the caster) with the lowest health share within AllyRadius"),
	SelfAndLowest	UMETA(ToolTip = "Caster and the other ally with the lowest health share within AllyRadius"),
};

/** Damage over time effects. Burn is magical, Bleed and Poison are physical. */
UENUM(BlueprintType)
enum class EKWDotKind : uint8 { None, Burn, Bleed, Poison, Overheat };

/** Innate passive of a hero (the first 12 heroes have theirs in their own code paths). */
UENUM(BlueprintType)
enum class EKWHeroPassive : uint8
{
	None, BloodHarvest, ReactorCore, SiegeShells, RoyalOath, DragonSpirit, HuntersRhythm, Frostbite, Ambush,
	FeralWounds, LuckyRound, IonCharge, Starlight, Kindle, SpiritBond, RavenCurse
};

/** How a hero holds the weapon (animation stance, grip). */
UENUM(BlueprintType)
enum class EKWWeaponStyle : uint8
{
	Default		UMETA(ToolTip = "One hand, or whatever the gear row says"),
	Gun			UMETA(ToolTip = "Gun stance"),
	Worn		UMETA(ToolTip = "Gauntlets / claws: the hand is inside the weapon"),
	TwoHand		UMETA(ToolTip = "Long weapon, left hand on the same shaft"),
	Twin		UMETA(ToolTip = "One weapon in each hand"),
	Bow,
	Staff
};

/** Item build family used by bots and the build guide. */
UENUM(BlueprintType)
enum class EKWBuildRole : uint8 { Auto, Tank, Bruiser, Support, Mage, Marksman, Striker };

/** Where one layer of a skill effect is spawned. */
UENUM(BlueprintType)
enum class EKWVfxAnchor : uint8
{
	Impact		UMETA(ToolTip = "Ground of the hit zone"),
	Caster		UMETA(ToolTip = "Feet of the caster"),
	Travel		UMETA(ToolTip = "Weapon tip to the hit zone (User.Target)"),
	SkyBeam		UMETA(ToolTip = "From the sky down to the hit zone (User.Target)"),
	DashStart	UMETA(ToolTip = "Dash start, User.Target = dash end"),
	Telegraph	UMETA(ToolTip = "Sky strikes only: hit zone at the cast, before the impact"),
};

/** One Niagara layer of a skill effect. A skill with layers uses only these. */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWSkillVfxLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName System;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWVfxAnchor Anchor = EKWVfxAnchor::Impact;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Scale = 1.f;
	/** times the skill radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RadiusScale = 1.f;
	/** seconds, 0 = the system's own length */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Duration = 0.f;
	/** seconds after the cast: lines a slash up with the weapon swing of the montage (Caster / Impact / DashStart anchors) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Delay = 0.f;
	/** added to the anchor rotation (local to the caster facing): the plane of the weapon swing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRotator RotOffset = FRotator::ZeroRotator;
	/** cm above the anchor point (e.g. chest height for a sword arc) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HeightCm = 0.f;
};

/** Timed effects on a unit. Replicated; the End values are server world seconds, so nothing has to be sent while they run down. */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWUnitStatus
{
	GENERATED_BODY()

	/** 0.35 = 35 % slower */
	UPROPERTY() float SlowPct = 0.f;
	UPROPERTY() float SlowEnd = 0.f;
	UPROPERTY() float BurnEnd = 0.f;
	UPROPERTY() float BleedEnd = 0.f;
	UPROPERTY() float PoisonEnd = 0.f;
	/** Marked: the next MarkHits hero hits deal MarkPct more damage. */
	UPROPERTY() uint8 MarkHits = 0;
	UPROPERTY() float MarkPct = 0.f;
	UPROPERTY() float MarkEnd = 0.f;
	/** Magic resist points taken away (0.12 = -12 points of percent). */
	UPROPERTY() float ResistShred = 0.f;
	UPROPERTY() float ResistShredEnd = 0.f;
	/** Armor points taken away (flat, e.g. 8 = -8 armor; armor can go below zero). */
	UPROPERTY() float ArmorShred = 0.f;
	UPROPERTY() float ArmorShredEnd = 0.f;
	/** Item burn (Thermal Throttler): magical damage over time, separate from the heroes' own burns. */
	UPROPERTY() float OverheatEnd = 0.f;
	/** THROTTLED (item anti-heal): healing, regeneration, lifesteal and new shields are cut by ThrottlePct. Strongest counts. */
	UPROPERTY() float ThrottlePct = 0.f;
	UPROPERTY() float ThrottleEnd = 0.f;
	/** Attack interval longer by AttackSlowPct (Sub-Ambient Chiller aura). Strongest counts. */
	UPROPERTY() float AttackSlowPct = 0.f;
	UPROPERTY() float AttackSlowEnd = 0.f;
};

UENUM(BlueprintType)
enum class EKWUnitKind : uint8
{
	Hero,
	Minion,
	Structure,
	Pillar,
	Neutral,
};

/** Pokémon UNITE objective / wild monster classification for Tropical Arena camps & bosses. */
UENUM(BlueprintType)
enum class EKWUniteObjKind : uint8
{
	Wild = 0			UMETA(DisplayName = "Wild Monster"),
	BuffAttack			UMETA(DisplayName = "Attack Buff"),
	BuffSpeed			UMETA(DisplayName = "Speed Buff"),
	TopObjective		UMETA(DisplayName = "Top Objective"),
	BotObjective		UMETA(DisplayName = "Bot Objective"),
	CenterLegendary		UMETA(DisplayName = "Center Legendary"),
};

/** One landing target selectable from a Base Jump Pad (Top / Mid / Bot lane launch). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWJumpPadTarget
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Unite") FName Label = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KW|Unite") FVector Location = FVector::ZeroVector;
};

UENUM(BlueprintType)
enum class EKWAiDifficulty : uint8
{
	Easy = 0		UMETA(DisplayName = "Easy"),
	Normal = 1		UMETA(DisplayName = "Normal"),
	Hard = 2		UMETA(DisplayName = "Hard"),
	Extreme = 3		UMETA(DisplayName = "Extreme"),
};

inline const TCHAR* KWAiDifficultyName(EKWAiDifficulty Diff)
{
	switch (Diff)
	{
	case EKWAiDifficulty::Easy: return TEXT("EASY");
	case EKWAiDifficulty::Hard: return TEXT("HARD");
	case EKWAiDifficulty::Extreme: return TEXT("EXTREME");
	default: return TEXT("NORMAL");
	}
}

UENUM(BlueprintType)
enum class EKWHeroAttr : uint8
{
	Strength		UMETA(DisplayName = "Strength (STR)"),
	Agility			UMETA(DisplayName = "Agility (AGI)"),
	Intelligence	UMETA(DisplayName = "Intelligence (INT)"),
	None			UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EKWMatchPhase : uint8
{
	Lobby,      // Local Title / Main Menu
	RoomLobby,  // Multiplayer Pre-Match Lobby (Red vs Blue seats, AI toggles, Chat)
	HeroSelect, // Multiplayer Character Selection (Team rosters, 10-Kachi Grid, Countdown, Lock-In)
	PreMatch,   // Pre-Match Loading Animation -> Waiting for Other Players (X/Y READY) -> 3-2-1-FIGHT! Countdown
	Active,     // Live Arena Match
	Ended,      // Post-Match Victory / MVP
};

/** Replicated sub-stage for PreMatch loading animation, multiplayer ready sync, and 3-2-1-FIGHT! countdown. */
UENUM(BlueprintType)
enum class EKWPreMatchStage : uint8
{
	None = 0,
	Loading,    // Local/Match arena loading progress & spinning rings
	Waiting,    // Multiplayer "WAITING FOR OTHER PLAYERS... (X/Y READY)" sync screen
	Countdown,  // Synchronized 3 -> 2 -> 1 countdown before gates open
	Fight,      // Brief "FIGHT!" flash as combat unlocks
};

/** Transport backing a lobby / match session (LAN active now; Online reserved for future server backend). */
UENUM(BlueprintType)
enum class EKWSessionTransport : uint8
{
	Local,
	Lan,
	Online,
};

/** One seated player or broadcast spectator in the pre-match Room Lobby and Hero Selection screens. */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWLobbyPlayer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 PlayerId = 0;
	UPROPERTY(BlueprintReadOnly) FString PlayerName;
	/** 0 = Red Team, 1 = Blue Team, 2 = Broadcast Spectator, 255 = Unassigned */
	UPROPERTY(BlueprintReadOnly) uint8 Team = 0;
	/** 0..4 for Red/Blue team seat, 0..3 for Broadcast Channel 1..4 */
	UPROPERTY(BlueprintReadOnly) int32 SlotIndex = 0;
	UPROPERTY(BlueprintReadOnly) FName SelectedClass = TEXT("kachi");
	UPROPERTY(BlueprintReadOnly) bool bReady = false;
	UPROPERTY(BlueprintReadOnly) bool bLockedIn = false;
	UPROPERTY(BlueprintReadOnly) bool bArenaLoaded = false;
	UPROPERTY(BlueprintReadOnly) bool bIsHost = false;
};

/** One replicated line in the pre-match Lobby / Hero Select chat & event log. */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWLobbyChatMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FString Sender;
	UPROPERTY(BlueprintReadOnly) FString Text;
	/** 0 = Red, 1 = Blue, 2 = Spectator, 255 = System */
	UPROPERTY(BlueprintReadOnly) uint8 Team = 255;
};

/** One replicated line in Live In-Game Chat (All Chat / Team Chat / Spectator / System). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWMatchChatMessage
{
	GENERATED_BODY()

	/** Monotonic server sequence number (0 for system/local). */
	UPROPERTY(BlueprintReadOnly) int32 SequenceId = 0;
	/** Authoritative player display name. */
	UPROPERTY(BlueprintReadOnly) FString SenderName;
	/** Short hero name (e.g. "Kachi", "Ryuji", "Seraphina"), empty for Spectator/System. */
	UPROPERTY(BlueprintReadOnly) FString HeroName;
	/** Sanitized chat body (max 140 chars). */
	UPROPERTY(BlueprintReadOnly) FString Text;
	/** 0 = Red, 1 = Blue, 2 = Spectator, 255 = System */
	UPROPERTY(BlueprintReadOnly) uint8 Team = 255;
	/** True = Team-only chat (delivered only to teammates + spectators); False = All Chat. */
	UPROPERTY(BlueprintReadOnly) bool bTeamOnly = false;
	/** Server match clock in seconds when sent. */
	UPROPERTY(BlueprintReadOnly) float MatchTimeSeconds = 0.f;
};

/** One learnable skill (mirrors the spec §3 PACK_SKILLS rows). Usable as a DataTable row. */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWSkillDef : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWSkillSlot Slot = EKWSkillSlot::Q;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWSkillShape Shape = EKWSkillShape::GroundCircle;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWDamageType DamageType = EKWDamageType::Physical;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Element;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Mana = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Cooldown = 0.f;
	/** metres */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Range = 0.f;
	/** metres */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Radius = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BaseDamage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DamagePerRank = 0.f;
	/** metres */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DashDist = 0.f;
	/** metres */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Knockback = 0.f;
	/** metres pulled toward the AoE centre */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PullStrength = 0.f;
	/** Self circle only: for this long every enemy inside Radius is dragged to the caster, then the damage lands within MagnetBurstRadius (metres). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MagnetSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MagnetBurstRadius = 0.f;
	/** seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Stun = 0.f;
	/** Caster ignores stuns and stasis freezes for this long, from the moment the cast starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float StunImmuneSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HealAmount = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ShieldAmount = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AwakeningDuration = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float LimitBreakBonusPct = 0.f;
	/** Grants the 5.5 s Overdrive buff (+35 % AS, +1.2 m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bGrantsOverdrive = false;
	/** When true (Kachi Seraphina revamp), heals ALL living allied heroes globally across the entire map while damaging nearby enemies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bGlobalHeal = false;
	/** Bonus flat Defense (+Armor & equivalent Magic mitigation) granted globally to all living allies (e.g. Seraphina Ult +9999 for 3 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float TeamDefenseBonus = 0.f;
	/** Duration (seconds) of TeamDefenseBonus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float TeamDefenseDuration = 0.f;
	/** Fractional Defense Break applied per hit on enemies struck (e.g. 0.04 = -4% Defense per hit, stacking). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DefenseBreakPctPerHit = 0.f;
	/** When true (Seraphina Synergy Reset), hitting 2-5+ enemies while having both AGI & POW (STR) allies on her team reduces cooldown by 100%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bSynergyFullReset = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UnlockLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MaxRank = 5;
	/** Hero level needed for rank N (index N-1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<int32> RankGates;
	/** Montage asset name in /Game/KachiWars/Characters/Kachi/Montages/ (Contracts §5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Montage;
	/** Niagara asset name in /Game/KachiWars/VFX/ (Contracts §5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Vfx;
	/** Web-build animation archetype (PunchCombo, SpinKick, Uppercut, PowerSmash, Idle) — used to pick a fallback anim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName AnimArchetype;
	/** Original Three.js soundEngine.js VFX audio archetype (fist_flurry, blade_slash, meteor_crash, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName AudioArchetype;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor VfxColor = FLinearColor(0.f, 0.9f, 1.f);

	// ---- effects used by the heroes of KWNewHeroes.cpp (all off by default) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWSkillMove MoveMode = EKWSkillMove::Dash;
	/** Enemies hit move this much slower (0.35 = -35 %) for SlowSeconds. Shortened by tenacity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SlowPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SlowSeconds = 0.f;
	/** Damage over time: DotPct of the skill's own damage, spread over DotSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWDotKind DotKind = EKWDotKind::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DotPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DotSeconds = 0.f;
	/** More damage to targets under ExecuteHpPct health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ExecuteBonusPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ExecuteHpPct = 0.f;
	/** More damage to slowed or stunned targets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ControlledBonusPct = 0.f;
	/** Marks enemies hit: the next MarkHits hero hits deal MarkPct more damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MarkHits = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MarkPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MarkSeconds = 0.f;
	/** Magic resist points removed (0.12 = 12). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ResistShred = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ResistShredSeconds = 0.f;
	/** Heals the caster by this much per enemy hero hit (scales like HealAmount). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HealPerHeroHit = 0.f;
	/** Heals the caster by this share of the damage dealt (a third of it on non-heroes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HealPctOfDamage = 0.f;
	/** Cooldown share given back when the skill kills a hero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float KillRefundPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWAllyScope HealScope = EKWAllyScope::Default;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWAllyScope ShieldScope = EKWAllyScope::Default;
	/** metres, reach of HealScope / ShieldScope / bMoveSpeedAllies and of TeamDefenseBonus (0 there = the whole map) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AllyRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoveSpeedPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoveSpeedSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bMoveSpeedAllies = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackSpeedPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackSpeedSeconds = 0.f;
	/** Self buff: the caster's burns deal +BurnAmpPct damage for BurnAmpSeconds (every tick, also of burns already on enemies). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BurnAmpPct = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BurnAmpSeconds = 0.f;
	/** The next N basic attacks always crit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ForcedCrits = 0;
	/** Used while Montage does not exist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName MontageFallback;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName MontageFallbackSection;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MontageRate = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FKWSkillVfxLayer> VfxLayers;
};

/** One Kachi class form (spec §3 table). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWHeroClassDef : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Role;
	/** STR / AGI / INT */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName PrimaryAttribute = TEXT("AGI");
	/** Formal hero classification (Strength / Agility / Intelligence). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWHeroAttr Classification = EKWHeroAttr::Agility;
	/** metres */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackRange = 3.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BaseHP = 1280.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BaseMP = 540.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BaseATK = 82.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BaseArmor = 8.f;
	/** m/s */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoveSpeed = 6.6f;
	/** seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AttackCD = 0.62f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Crit = 0.14f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Str = 26.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Agi = 34.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Int = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float StrGain = 2.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AgiGain = 3.9f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float IntGain = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HpRegen = 6.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MpRegen = 4.4f;
	/** metres (web heightMeters) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Height = 2.66f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor::Red;

	// ---- data of the heroes of KWNewHeroes.cpp (the first 12 keep the defaults) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWHeroPassive Passive = EKWHeroPassive::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText PassiveName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText PassiveText;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWWeaponStyle WeaponStyle = EKWWeaponStyle::Default;
	/** cm between the hands on a TwoHand shaft */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float TwoHandSpacing = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EKWBuildRole BuildRole = EKWBuildRole::Auto;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bSupport = false;
	/** Basic attack montage with sections A1 A2 A3, and the one used while it does not exist. None = the built-in choice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BasicMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BasicMontageFallback;
	/** Sounds of a basic attack (normal / crit). None = attack_1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BasicSound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BasicCritSound;
	/** Shown when the gear table has no row for the hero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText WeaponName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText ArmorName;
};

/** Everything the UI needs to show a damage / heal popup. Broadcast by UKWEventsSubsystem::OnDamage. */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWDamageEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) TObjectPtr<AKWUnitBase> Instigator = nullptr;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<AKWUnitBase> Target = nullptr;
	/** Final health damage (after mitigation and shield). For Heal events: amount healed. */
	UPROPERTY(BlueprintReadOnly) float Amount = 0.f;
	UPROPERTY(BlueprintReadOnly) float ShieldAbsorbed = 0.f;
	UPROPERTY(BlueprintReadOnly) EKWDamageType Type = EKWDamageType::Physical;
	UPROPERTY(BlueprintReadOnly) EKWSkillSlot Slot = EKWSkillSlot::Basic;
	UPROPERTY(BlueprintReadOnly) bool bCrit = false;
	UPROPERTY(BlueprintReadOnly) bool bDodged = false;
	UPROPERTY(BlueprintReadOnly) bool bParried = false;
	UPROPERTY(BlueprintReadOnly) bool bGuarded = false;
	UPROPERTY(BlueprintReadOnly) bool bWallSlam = false;
	UPROPERTY(BlueprintReadOnly) bool bKilled = false;
	/** Extra damage that is not a hit of its own: a burn, bleed or poison tick, a splash, a curse. */
	UPROPERTY(BlueprintReadOnly) bool bDamageOverTime = false;
	/** World location for the popup (top of the target). */
	UPROPERTY(BlueprintReadOnly) FVector Location = FVector::ZeroVector;
	/** Spec §7 popup colour (physical white, crit gold, magical cyan, pure pink, siege amber, heal green, parry yellow, blocked grey). */
	UPROPERTY(BlueprintReadOnly) FLinearColor PopupColor = FLinearColor::White;
	/** Optional short text ("WALL SLAM!", "PARRY!", "DODGE") */
	UPROPERTY(BlueprintReadOnly) FText PopupText;
};

/** Input to the damage pipeline (UKWCombat::ApplyDamage). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWDamageSpec
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite) float RawAmount = 0.f;
	UPROPERTY(BlueprintReadWrite) EKWDamageType Type = EKWDamageType::Physical;
	UPROPERTY(BlueprintReadWrite) EKWSkillSlot Slot = EKWSkillSlot::Basic;
	/** Basic attacks roll crit (PRD) and are parryable by the perfect window. */
	UPROPERTY(BlueprintReadWrite) bool bBasicAttack = false;
	/** Prevents Thornmail / reflected damage from recursively re-triggering reflection or lifesteal. */
	UPROPERTY(BlueprintReadWrite) bool bIsReflectedDamage = false;
	/** One tick of a burn, bleed or poison: no dodge / parry, crit, reflect, lifesteal, passives, crowd control or per-hit limit. */
	UPROPERTY(BlueprintReadWrite) bool bDamageOverTime = false;
	/** Extra damage caused by another hit (splash, curse): does not trigger hero passives again or use up a Mark. */
	UPROPERTY(BlueprintReadWrite) bool bSecondaryHit = false;
	/** Basic attacks only: crits without a roll. */
	UPROPERTY(BlueprintReadWrite) bool bForceCrit = false;
	UPROPERTY(BlueprintReadWrite) float ExecuteBonusPct = 0.f;
	UPROPERTY(BlueprintReadWrite) float ExecuteHpPct = 0.f;
	UPROPERTY(BlueprintReadWrite) float ControlledBonusPct = 0.f;
	/** Fractional defense penetration (0..1): ignores this fraction of positive target Armor / Magic Resist. */
	UPROPERTY(BlueprintReadWrite) float ArmorPenPct = 0.f;
	/** Skips the hero's own damage reductions too (guard, Fortress Mode, Thermal Failsafe). Shields, dodges and parries still work. */
	UPROPERTY(BlueprintReadWrite) bool bIgnoreReductions = false;
	/** seconds (before tenacity) */
	UPROPERTY(BlueprintReadWrite) float Stun = 0.f;
	/** metres, pushed away from KnockOrigin; wall slam if it hits a pillar / wall */
	UPROPERTY(BlueprintReadWrite) float Knockback = 0.f;
	UPROPERTY(BlueprintReadWrite) FVector KnockOrigin = FVector::ZeroVector;
	/** metres pulled toward PullCenter */
	UPROPERTY(BlueprintReadWrite) float PullStrength = 0.f;
	UPROPERTY(BlueprintReadWrite) FVector PullCenter = FVector::ZeroVector;
};

/** Kill payload (UKWEventsSubsystem::OnUnitKilled / OnHeroKilled). */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWKillEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) TObjectPtr<AKWUnitBase> Victim = nullptr;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<AKWUnitBase> Killer = nullptr;
	UPROPERTY(BlueprintReadOnly) TArray<TObjectPtr<AKWHeroCharacter>> Assisters;
	UPROPERTY(BlueprintReadOnly) int32 KillerGold = 0;
	UPROPERTY(BlueprintReadOnly) int32 KillerXp = 0;
	UPROPERTY(BlueprintReadOnly) bool bFirstBlood = false;
	UPROPERTY(BlueprintReadOnly) int32 ShutdownGold = 0;
	/** Killer's streak after this kill */
	UPROPERTY(BlueprintReadOnly) int32 KillerStreak = 0;
	/** 2 = double ... (0/1 = none) */
	UPROPERTY(BlueprintReadOnly) int32 MultiKill = 0;
	UPROPERTY(BlueprintReadOnly) float VictimRespawnTime = 0.f;
};

/** Banner / announcer payload (UKWEventsSubsystem::OnAnnouncement). Matches voice announcer & web broadcast card. */
USTRUCT(BlueprintType)
struct KACHIWARS_API FKWAnnouncement
{
	GENERATED_BODY()

	/** first_blood, streak_3..streak_12, multi_2..multi_6, shutdown, ownage, boss_spawn, boss_slain, runes, match_start, victory, defeat */
	UPROPERTY(BlueprintReadOnly) FName Id;
	UPROPERTY(BlueprintReadOnly) FText Title;
	UPROPERTY(BlueprintReadOnly) FText Subtitle;
	UPROPERTY(BlueprintReadOnly) FLinearColor Color = FLinearColor::White;
	UPROPERTY(BlueprintReadOnly) uint8 Team = 0;
	UPROPERTY(BlueprintReadOnly) int32 Priority = 6;
	UPROPERTY(BlueprintReadOnly) float Duration = 3.6f;
	UPROPERTY(BlueprintReadOnly) int32 StreakCount = 0;
	UPROPERTY(BlueprintReadOnly) int32 MultiKillCount = 0;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<AKWUnitBase> Killer = nullptr;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<AKWUnitBase> Victim = nullptr;
};
