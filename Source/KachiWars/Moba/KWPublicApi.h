// =====================================================================================================================
// Kachi Wars — gameplay public API for the UI area (include this one header).
// =====================================================================================================================
//
// WORLD / MATCH
//   AKWGameState (GetWorld()->GetGameState<AKWGameState>())
//     GetTeamScore(Team) · GetKillLimit() · GetMatchTime() (s) · GetPhase() (Lobby/Active/Ended) · GetWinningTeam() (-1 running)
//     GetEndReason() · IsFirstBloodTaken() · GetTeamHeroes(Team) · GetPlayerHero() · GetNextWaveIn() · ModeName
//   AKWGameMode (server/standalone only): GetPlayerHero(), IsAutoPlay(), GetFountainLocation(Team), GetCameraBounds(), KillLimit
//   Teams: KWTeam::Red = 0 (player, west), KWTeam::Blue = 1, KWTeam::Neutral = 2; KWTeam::Color(Team) gives the brand colour.
//
// EVENTS — UKWEventsSubsystem::Get(WorldContext) (UWorldSubsystem, all delegates are dynamic multicast / BlueprintAssignable)
//   OnDamage(FKWDamageEvent)           every damage / heal / dodge / parry: Amount, ShieldAbsorbed, Type (Physical/Magical/Pure/
//                                      Siege/Heal), bCrit, bDodged, bParried, bGuarded, bWallSlam, bKilled, Location (popup anchor),
//                                      PopupColor (spec §7 colours), PopupText ("WALL SLAM!", "PARRY!", "DODGE"), Instigator, Target
//   OnUnitKilled / OnHeroKilled(FKWKillEvent)  Victim, Killer, Assisters, KillerGold, KillerXp, bFirstBlood, ShutdownGold,
//                                      KillerStreak, MultiKill, VictimRespawnTime  (kill feed: OnHeroKilled)
//   OnAnnouncement(FKWAnnouncement)    banners: Id (first_blood, streak_N, multi_N, shutdown, ownage, match_start, victory,
//                                      defeat), Title, Subtitle, Color, Team, Priority, Duration, Killer, Victim — text only
//   OnHeroLevelUp(Hero, NewLevel) · OnHeroDied(Hero, RespawnSeconds) · OnHeroRespawn(Hero)
//   OnScoreChanged(Red, Blue) · OnMatchEnd(WinningTeam, Reason) · OnSkillCast(Hero, Slot) · OnToast(Text)
//   Registry: GetAllUnits(), GetHeroes() (for overhead bars / minimap; units are AKWUnitBase).
//   VFX: SpawnVfx(Name, GroundLocation, Rot, Color, Scale, RadiusCm, &Target, Duration) / SpawnVfxAttached(Name, Unit->GetRootComponent(), ...)
//        (pooled Contracts §5 Niagara; attaching to a unit's capsule places the system at its feet).
//
// PLAYER
//   AKWPlayerController (GetFirstPlayerController): GetHero() (the player's AKWHeroCharacter), GetSelectedUnit(),
//     OnSelectionChanged(Unit) (LMB inspect), GetCameraPawn() (AKWCameraPawn: GetZoom, GetFocus, IsLocked, CenterOn),
//     MappingContext (runtime Enhanced Input context; actions IA_Command, IA_Select, IA_SkillQ..F, IA_FlashStep, IA_Guard,
//     IA_Recall, IA_Item1..6, IA_CameraLock, IA_CenterHero, IA_Zoom, IA_DragPan, IA_PanKeys).
//
// UNITS — AKWUnitBase (heroes, minions, cores, pillars, neutrals)
//   GetTeam() · GetKind() (Hero/Minion/Structure/Pillar/Neutral) · GetDisplayName() · GetUnitLevel() · IsDead() · IsTargetable()
//   GetHealth()/GetMaxHealth()/GetHealthPct() · GetMana()/GetMaxMana() · GetShield() · IsStunned()/GetStunRemaining()
//   GetPopupLocation() (overhead bar anchor) · GetAttributes() -> UKWAttributeSet
//   UKWAttributeSet attributes (GAS, read with GetX()): Health, MaxHealth, Mana, MaxMana, HealthRegen, ManaRegen, Shield,
//     AttackDamage, AttackInterval (s), AttackRange (cm), CritChance, CritMultiplier, CooldownReduction, SpellAmp, Armor,
//     MagicResist (fraction), Tenacity, MoveSpeed (cm/s). Bind changes via
//     GetAbilitySystemComponent()->GetGameplayAttributeValueChangeDelegate(UKWAttributeSet::GetHealthAttribute()).
//
// HERO — AKWHeroCharacter
//   GetClassDef() (FKWHeroClassDef: DisplayName, Role, Color...) · GetHeroLevel() · GetXpIntoLevel() / GetXpForNextLevel()
//   GetStrength()/GetAgility()/GetIntelligence() · GetGold() / GetItems() · Kills/Deaths/Assists/LastHits/Streak/HeroDamageDealt
//   Skill slots (EKWSkillSlot: Basic, Q, W, E, D, R, F, FlashStep, Guard, Recall, LimitBurst):
//     GetSkillDef(Slot) (FKWSkillDef: DisplayName, Mana, Cooldown, Range, Radius, ...) · GetSkillRank(Slot) · GetSkillMaxRank(Slot)
//     IsSkillUnlocked(Slot) · CanLevelSkill(Slot) / LevelUpSkill(Slot) · GetSkillPoints()
//     GetCooldownRemaining(Slot) / GetCooldownDuration(Slot) (CD overlay = remaining / duration) · GetManaCost(Slot) · IsSlotReady(Slot)
//   GetLimitBreak() (0..100) · IsLimitBreakActive() · IsAwakened()/GetAwakeningRemaining() · GetOverdriveRemaining()
//   IsRecalling()/GetRecallProgress() (0..1) · GetRespawnRemaining() · IsPlayerHero() · IsInFountain()
//   CastSlot(Slot, WorldPoint, OptionalUnit) — same path the player input uses.
//
// INVENTORY + SHOP — UKWItemComponent (Hero->GetItems()), catalog UKWItemData (KWItems.h)
//   GetGold() · AddGold() · SpendGold() · GetItemInSlot(0..5) · GetSlots() · GetSlotCharges(i) · GetSlotCooldownRemaining(i) /
//   GetSlotCooldownDuration(i) · GetItemStats() (FKWItemStats summed bonuses) · GetItemValue() · HasItem(Id) · GetFreeSlotCount()
//   Shop: UKWItemData::GetShopCatalog() (FKWItemDef: Id, DisplayName, Symbol, Description, Shop basic|consumables|tier2, Cost,
//     Components (fusion recipe), RecipeFee, Stats, Charges, ActiveId, ActiveCooldown, Color) · IsInShopRange() ·
//     GetPurchaseCost(Id) (auto-forge price) · GetBuyBlocker(Id) (empty = OK, else reason text) · CanBuyItem(Id) · BuyItem(Id) · SellItem(i)
//   Actives (keys 1-6): UseItemSlot(i) / UseItemSlotAt(i, WorldPoint) (Blink Charm, Greater Healing Potion, Town Portal Scroll)
//   OnGoldChanged(NewGold) · OnInventoryChanged() · OnItemPurchased(ItemId, Gold) · OnItemUsed(Slot, ItemId)
//   AKWGameMode::IsInShopZone(Team, Location) (base zone x <= -24 m red / >= +24 m blue, |y| <= 20 m, or 7.5 m from a secret shop)
//
// ARENA OBJECTIVES — AKWArenaDirector (AKWGameMode::GetArenaDirector())
//   GetCamps() (FKWCampState: Id, DisplayName, Tier, Center, Count, RespawnIn, ...) · GetCreepCount() · GetBoss() (AKWWorldBoss or null:
//   GetTelegraphProgress() 0..1, GetSkillName(), health via AKWUnitBase) · GetBossRespawnIn() · GetActiveRunes() (AKWPowerRune:
//   GetRuneId haste|double_damage, GetRuneName, GetRuneColor) · GetNextRuneIn() · GetPad(Team, bBase, Out)
//   Neutral units are AKWNeutralUnit (Kind Neutral, team 2; GetCampId(), GetTier(), IsBoss()). Banners: OnAnnouncement ids
//   boss_spawn, boss_slain, runes. Hero rune buffs: AKWHeroCharacter::GetHasteRemaining() / GetDoubleDamageRemaining();
//   GetTeleportCooldownRemaining(); GetNetWorth().
//
// EXTENSION POINTS
//   FKWBotProfile on AKWHeroAIController (difficulty) · GetGoal() (EKWBotGoal: what a bot is doing)
//   AKWHeroAIController::IssueMove / IssueAttack / IssueStop / SetBrainEnabled · UKWCombat::ApplyDamage (damage pipeline)
//   UKWHeroData (class table, per-class kits GetClassSkills(ClassId), XP curve, respawn, streak tables)
// =====================================================================================================================
#pragma once

#include "KWTypes.h"
#include "KWAttributeSet.h"
#include "KWEventsSubsystem.h"
#include "KWUnitBase.h"
#include "KWHeroCharacter.h"
#include "KWHeroAIController.h"
#include "KWHeroData.h"
#include "KWItemComponent.h"
#include "KWGameState.h"
#include "KWGameMode.h"
#include "KWPlayerController.h"
#include "KWCameraPawn.h"
#include "KWCombat.h"
#include "KWNeutralUnit.h"
#include "KWMinion.h"
#include "KWStructures.h"
#include "KWItems.h"
#include "KWArenaDirector.h"
#include "KWLanSubsystem.h"
#include "KWOnlineSubsystem.h"
#include "KWSettingsSubsystem.h"
#include "KWAudioSubsystem.h"
#include "KWOtaUpdateSubsystem.h"
