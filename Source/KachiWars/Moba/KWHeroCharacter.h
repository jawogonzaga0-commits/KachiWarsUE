// Kachi Wars — hero unit (player Kachi and AI bots): stats (spec §3 computeHeroStats), level 1-30 XP curve,
// skill ranks / unlocks / cooldowns / mana, Limit Break gauge, buffs (overdrive, awakening, limit break), guard/parry,
// recall, respawn. Abilities are GAS abilities granted at spawn (KWAbilities.h); casting goes through CastSlot().
#pragma once

#include "CoreMinimal.h"
#include "KWUnitBase.h"
#include "GameplayAbilitySpecHandle.h"
#include "KWHeroCharacter.generated.h"

class UKWItemComponent;
class UKWClassEquipmentComponent;
class UNiagaraComponent;
class AKWHeroAIController;
class AKWGoalZone;

UCLASS()
class KACHIWARS_API AKWHeroCharacter : public AKWUnitBase
{
	GENERATED_BODY()

public:
	AKWHeroCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Configure class form + team before / right after spawn (spawns visuals, grants abilities, full stats). */
	void InitHero(FName ClassId, uint8 InTeam, bool bInPlayerHero);
	/** Live-swap class appearance, scale, ring colour and Three.js class equipment (used on the Main Menu dais). */
	void SwapPreviewClass(FName ClassId);
	/** Set the owning player's PC Worth Profile name so DisplayName becomes "<Profile> (<Kachi Name>)" everywhere. */
	void SetPlayerProfileName(const FString& InProfileName);
	/** Owning player's raw PC Worth Profile name (empty for AI bots). */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") const FString& GetPlayerProfileName() const { return PlayerProfileName; }
	/** Combine PC Worth Profile + Kachi class name (e.g. "Jawo (Kachi Blaze)"), avoiding duplicates and keeping bots clean. */
	static FString BuildCharacterDisplayName(const FString& InProfileName, const FText& ClassDisplayName);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Die(AKWUnitBase* Killer) override;
	virtual void OnRep_Dead() override;
	virtual void OnDamaged(const FKWDamageEvent& Event) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual int32 GetUnitLevel() const override { return Level; }
	virtual float GetGoldBounty() const override;
	virtual float GetXpBounty() const override;

	// ---------------- queries (UI) ----------------
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") FKWHeroClassDef GetClassDef() const { return ClassDef; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") FKWSkillDef GetSkillDef(EKWSkillSlot Slot) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") int32 GetHeroLevel() const { return Level; }
	/** XP earned inside the current level and XP needed for the next. */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetXpIntoLevel() const { return Xp; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetXpForNextLevel() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") int32 GetSkillPoints() const { return SkillPoints; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") int32 GetSkillRank(EKWSkillSlot Slot) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") int32 GetSkillMaxRank(EKWSkillSlot Slot) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool IsSkillUnlocked(EKWSkillSlot Slot) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool CanLevelSkill(EKWSkillSlot Slot) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool LevelUpSkill(EKWSkillSlot Slot);
	/** Seconds left (0 = ready) / total of the last cooldown started. Works for Basic, Q..F, FlashStep, Guard, Recall. */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetCooldownRemaining(EKWSkillSlot Slot) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetCooldownDuration(EKWSkillSlot Slot) const;
	/** Mana cost after reductions (0 for universal slots). */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetManaCost(EKWSkillSlot Slot) const;
	/** Cooldown the slot would get if cast now (CDR applied). */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float ComputeCooldown(EKWSkillSlot Slot) const;
	/** Learned, off cooldown, enough mana, not stunned/dead. */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool IsSlotReady(EKWSkillSlot Slot) const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetLimitBreak() const { return LimitBreak; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool IsLimitBreakActive() const { return LimitBreakRemaining > 0.f; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool IsAwakened() const { return AwakeningRemaining > 0.f; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetAwakeningRemaining() const { return AwakeningRemaining; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetOverdriveRemaining() const { return OverdriveRemaining; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool IsRecalling() const { return HasAuthority() ? (RecallRemaining > 0.f) : (bRepRecalling || RecallRemaining > 0.f); }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetRecallProgress() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetRespawnRemaining() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool IsPlayerHero() const { return bPlayerHero; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") UKWItemComponent* GetItems() const { return Items; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") UKWClassEquipmentComponent* GetClassEquipment() const { return ClassEquipment; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool IsGunHero() const;
	FString GetHeroAnimClassPath() const;
	FVector GetWeaponTipLocation() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetStrength() const { return CurStr; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetAgility() const { return CurAgi; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetIntelligence() const { return CurInt; }
	// ---------------- Archetype balance & mixed-type pairing synergy ----------------
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") uint8 GetPairingSynergyMask() const { return PairingSynergyMask; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") bool HasPairingSynergy() const { return PairingSynergyMask != 0; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") FString GetPairingSynergyLabel() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") FString GetPairingSynergyDetail() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") int32 GetOffSpecItemCount() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") float GetOffSpecDamagePenaltyPct() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") float GetSkillDamageScale() const { return RepSkillDamageScale; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Balance") float GetMaxHpCap() const;
	/** Raw damage of one hit of a skill (before the target's armor / magic resist) with this hero's current stats. */
	float ComputeSkillDamage(EKWSkillSlot Slot, int32 Rank) const;
	/** Attack and armor above the ceilings still count against minions, monsters and buildings, so farming and pushing keep their pace (server only). */
	float NonHeroAttackScale = 1.f;
	float CreepArmorBonus = 0.f;
	static constexpr float SynergyRadiusCm = 1600.f;

	// ---------------- Kachi Seraphina revamped passives & Divine Team Defense ----------------
	/** True when this hero's team has both an AGI hero and a POW (STR) hero on its side. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") bool HasTeamAgiAndPowAllies() const;
	/** Grant massive flat Defense (+9999 Armor & equivalent Magic mitigation) for Duration seconds (Seraphina Ult). */
	void GrantDivineDefense(float BonusDefense, float Duration);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") bool HasDivineDefense() const { return DivineDefenseRemaining > 0.f && DivineDefenseBonus > 0.f; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") float GetDivineDefenseBonus() const { return DivineDefenseRemaining > 0.f ? DivineDefenseBonus : 0.f; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") float GetDivineDefenseRemaining() const { return DivineDefenseRemaining; }
	/** Stacking +3% Defense per enemy hit received on Seraphina (up to 20 stacks = +60% Defense). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") int32 GetSeraphinaDefStacks() const { return SeraphinaDefStackTimer > 0.f ? SeraphinaDefStacks : 0; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") float GetSeraphinaDefStackTimer() const { return SeraphinaDefStackTimer; }
	/** Extra regenerative power (+20% when hit multiple times, +20% during 3s 1-HP fatal survival surge). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") float GetSeraphinaRegenPowerBonus() const;
	/** Passive: 1-hit or fatal attack always leaves Seraphina at 1 HP and triggers +20% regenerative surge for 3s. */
	bool IsSeraphinaFatalGraceActive() const { return SeraphinaFatalGraceRemaining > 0.f; }
	bool CanTriggerSeraphinaFatalSurvive() const;
	void TriggerSeraphinaFatalSurvive();
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") float GetSeraphinaFatalRegenRemaining() const { return SeraphinaFatalRegenRemaining; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Seraphina") float GetSeraphinaFatalCooldownRemaining() const { return SeraphinaFatalCooldownRemaining; }

	// ---------------- Support & Tank item actives, auras & passives ----------------
	/** Kachi Blaze passive "Last Ember": a hit that leaves her below 50% HP makes her invulnerable for 2 s (20 s cooldown),
	 *  and she has +5% lifesteal on all damage while below 50% HP. */
	static constexpr float BlazeEmberHpPct = 0.5f;
	static constexpr float BlazeEmberInvulnSeconds = 2.f;
	static constexpr float BlazeEmberCooldownSeconds = 20.f;
	static constexpr float BlazeEmberLifesteal = 0.05f;
	bool IsBlazeEmberLow() const;
	bool CanTriggerBlazeEmber() const;
	void TriggerBlazeEmber();
	float GetBlazeEmberRemaining() const { return FMath::Max(0.f, BlazeEmberCooldownRemaining - (BlazeEmberCooldownSeconds - BlazeEmberInvulnSeconds)); }
	/** Stuns and stasis freezes do nothing for Duration seconds (Kachi Blaze Q / W). Knockback and pull still apply. */
	void GrantStunImmunity(float Duration);
	float GetStunImmuneRemaining() const { return StunImmuneRemaining; }
	/** Grant Fortress Mode (Unstoppable + 35% Damage Reduction) for Duration seconds (Tank item active). */
	void GrantFortressStance(float Duration);
	/** Item shield against magical damage only; refills MagicShieldRechargeSeconds after the last magical hit. */
	static constexpr float MagicShieldRechargeSeconds = 8.f;
	float GetMagicShield() const { return MagicShield; }
	/** Server: takes a magical hit, returns the damage the magic shield absorbed. */
	float AbsorbMagicDamage(float Amount);
	float GetPhysicalReduction() const;
	/** Armor taken from enemies on each hit by minus-armor items (KWCombat). */
	float GetItemArmorShred() const;
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Items") bool HasFortressStance() const { return FortressDrRemaining > 0.f; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Items") float GetFortressDrRemaining() const { return FortressDrRemaining; }
	/** Combined outgoing Heal & Shield amplification fraction (Support items + Seraphina regen power). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Items") float GetTotalHealPowerBonus() const;
	/** Combined Thornmail Physical/Basic damage reflection fraction (0..0.50). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Items") float GetDamageReflectPct() const;
	/** Live Guardian Aura Armor received from self or nearby Support/Tank allies within 12m. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Items") float GetNearbyAllyAuraArmor() const { return NearbyAllyAuraArmor; }
	AKWHeroAIController* GetHeroController() const;
	/** Power-rune buffs (spec §6): Haste (+240 MS, +45 %, 20 s) and Double Damage (+80 % base ATK, 25 s). Seconds left (0 = none). */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetHasteRemaining() const { return HasteRemaining; }
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetDoubleDamageRemaining() const { return DoubleDamageRemaining; }
	/** Teleport pad cooldown (45 s per hero). */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetTeleportCooldownRemaining() const;
	/** Seconds since this hero last took damage from an enemy hero (Blink Charm lock-out). */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetSecondsSinceHeroDamage() const;
	/** Rough net worth (gold + item value), for bots / scoreboards. */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetNetWorth() const;

	// ---------------- Pokémon UNITE scoring, energy & jump pad queries ----------------
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetCarriedEnergy() const { return CarriedEnergy; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") int32 GetMaxEnergyCapacity() const { return MaxEnergyCapacity; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsScoring() const { return bIsScoring; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") float GetScoreChannelProgress() const { return ScoreChannelProgress; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") float GetScoreChannelDuration() const { return ScoreChannelDuration; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") AKWGoalZone* GetScoringGoal() const { return ScoringGoal.Get(); }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsOnJumpPad() const { return bOnJumpPad; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") bool IsJumpingFromPad() const { return bIsJumpingFromPad; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unite") float GetJumpPadCooldownRemaining() const { return JumpPadCooldownRemaining; }
	/** Checks if hero is inside an active enemy Goal Zone and enforces unlock chain (T1 -> T2 same lane -> Base after any T2). */
	AKWGoalZone* FindScorableEnemyGoal(FText* OutBlocker = nullptr) const;

	// ---------------- Pokémon UNITE scoring, energy & jump pad commands ----------------
	/** Authority: add Aeos Energy clamped to MaxEnergyCapacity; returns actual energy added. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") int32 AddCarriedEnergy(int32 Amount);
	/** Authority: drop half of CarriedEnergy (min 2 if > 0) as AKWEnergyOrbs on death in Unite mode. Returns dropped amount. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") int32 DropHalfEnergyOnDeath();
	/** Authority: begin vulnerable channel-to-score inside an unlocked enemy Goal Zone. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") bool StartScoreChannel();
	/** Authority: abort an active score channel (shows interruption toast if interrupted by enemy damage). */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") void CancelScoreChannel(bool bInterruptedByDamage = false);
	/** Authority: launch hero along a 0.95s high-arc parabolic jump pad trajectory with landing stun/knockback. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unite") bool LaunchFromJumpPad(const FVector& TargetWorldLoc);
	void SetOnJumpPad(bool bInOnPad);

	// ---------------- commands ----------------
	/** Cast Q..F / FlashStep / Guard / Recall / LimitBurst at a world point (+ optional unit). Auto-learns an unlearned skill if a point is available. */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") bool CastSlot(EKWSkillSlot Slot, FVector TargetLocation, AKWUnitBase* TargetUnit = nullptr);
	/** One basic attack on Target if in range and ready. */
	bool TryBasicAttack(AKWUnitBase* Target);
	/** Cancel any in-progress basic attack windup cleanly (used by Stop / S hotkey). */
	void CancelBasicAttack();
	// ---------------- passives and buffs of the heroes of KWNewHeroes.cpp (implemented there; no effect on the first 12) ----------------
	/** Damage multiplier of the passive (Dragon Spirit, Ambush, Kindle, Siege Shells, Ion Charge) for one hit on Target. */
	float GetPassiveDamageMultiplier(const AKWUnitBase* Target, const FKWDamageSpec& Spec) const;
	/** Extra lifesteal of the passive (Blood Harvest). */
	float GetPassiveLifesteal(const AKWUnitBase* Target) const;
	/** Server: a hit of this hero was resolved (Target may be dead by now; TargetLocation is where it stood). */
	void OnPassiveHitDealt(AKWUnitBase* Target, const FVector& TargetLocation, const FKWDamageSpec& Spec, const FKWDamageEvent& Event);
	void OnPassiveSkillCast(const FKWSkillDef& Skill);
	void OnPassiveSkillHit(AKWUnitBase* Target, const FKWSkillDef& Skill, float RawDamage);
	void OnPassiveSkillResolved(const FKWSkillDef& Skill, int32 EnemiesHit);
	void OnPassiveAllyHealed(AKWHeroCharacter* Ally, float Amount);
	/** Kill or assist. */
	void OnTakedown();

	// ---------------- effect parts (Wave 1 items, KWItemEffects.cpp). Server only unless noted ----------------
	/** A direct (not secondary, not reflected, not over-time) hit of this hero on an enemy was resolved: Throttle, Overheat, charged hit. */
	void OnItemHitDealt(AKWUnitBase* Target, const FKWDamageSpec& Spec, const FKWDamageEvent& Event);
	/** This hero cast a skill: charges the next basic attack (Combo Macro Pad). */
	void OnItemSkillCast();
	/** Kill or assist: Quick-Boot Chip cuts R and F. */
	void OnItemTakedown();
	/** This hero took an enemy hit and lived: Thermal Failsafe and Adaptive Voltage Regulator stacks. */
	void OnItemDamageTaken(const FKWDamageSpec& Spec, const FKWDamageEvent& Event);
	/** Every 0.25 s: Sub-Ambient Chiller aura and Hot-Swap Battery rescue shields. */
	void TickItemEffects(float DeltaSeconds);
	/** Fractions of armor / magic resist this hero's hits ignore (strongest item). */
	float GetItemArmorPen() const;
	float GetItemMagicPen() const;
	/** Enemy heroes left below this fraction of max HP by this hero's hits are shut down (Blue Screen Exploit). */
	float GetItemExecutePct() const;
	/** Magical damage taken multiplier from Adaptive Voltage Regulator stacks (1 = none). */
	float GetMagicStackMultiplier() const;
	/** Damage taken multiplier while the Thermal Failsafe is on (0.8) or 1. */
	float GetFailsafeDamageMult() const { return GetStatusTime() < FailsafeDrEnd ? 0.8f : 1.f; }
	/** The next basic attack is charged (Combo Macro Pad). Works on clients (replicated). */
	bool HasChargedHit() const { return GetStatusTime() < ChargedHitEnd; }
	int32 GetRegulatorStacks() const { return GetStatusTime() < RegulatorEnd ? RegulatorStacks : 0; }
	void GetItemBadges(TArray<FStatusBadge>& Out) const;
	UPROPERTY(Replicated) float ChargedHitEnd = 0.f;
	UPROPERTY(Replicated) int32 RegulatorStacks = 0;
	UPROPERTY(Replicated) float RegulatorEnd = 0.f;
	UPROPERTY(Replicated) float FailsafeDrEnd = 0.f;
	float ChargedHitReadyTime = 0.f;
	float ItemEffectAccum = 0.f;
	/** The next Count basic attacks always crit. */
	/** Armor aura of a nearby Kachi Azure is on. Server only. */
	bool HasRoyalOath() const { return RoyalOathArmor > 0.f; }
	void AddForcedCrits(int32 Count) { ForcedCrits = FMath::Max(ForcedCrits, Count); }
	/** Called once per basic attack: true when this one always crits. */
	bool ConsumeForcedCrit();
	void GrantMoveSpeed(float Pct, float Seconds);
	void GrantAttackSpeed(float Pct, float Seconds);
	/** Searing Heat: this hero's burns deal +Pct damage for Seconds. */
	void GrantBurnAmp(float Pct, float Seconds);
	/** Damage multiplier for one tick of this hero's burns. */
	float GetBurnDamageMult() const { return BurnAmpRemaining > 0.f ? 1.f + BurnAmpPct : 1.f; }
	/** Bonus armor for Seconds, plus half a percent of magic resist per point (up to 30 %). */
	void GrantTeamArmor(float Bonus, float Seconds);
	void ReduceCooldownSeconds(EKWSkillSlot Slot, float Seconds);
	int32 GetPassiveStacks() const;
	/** Badges of the running buffs and the passive ("RHYTHM 3/5"). */
	void GetBuffBadges(TArray<FStatusBadge>& Out) const;

	bool IsBasicAttackReady() const { return GetCooldownRemaining(EKWSkillSlot::Basic) <= 0.f; }
	float GetAttackRangeCm() const;
	bool IsBusy() const;

	// ---------------- progression / economy ----------------
	void AddXp(float Amount);
	void AddGold(float Amount);
	float GetGold() const;
	void RecomputeStats();
	/** Spend skill points automatically: R > F > D > Q > W > E (bots / autoplay). */
	void AutoLevelSkills();

	// ---------------- ability hooks ----------------
	void StartCooldown(EKWSkillSlot Slot, float Seconds);
	void ReduceCooldown(EKWSkillSlot Slot, float Fraction);
	FVector PendingTargetLocation = FVector::ZeroVector;
	TWeakObjectPtr<AKWUnitBase> PendingTargetUnit;
	int32 BasicComboIndex = 0;
	/** World time until which a skill montage owns the body (basic attacks wait instead of cutting it). */
	double SkillAnimLockUntil = 0.0;
	void GrantOverdrive(float Seconds);
	void Awaken(float Seconds, float StatPct = 0.25f);
	void StartLimitBreak(float Seconds);
	void AddLimitBreak(float Amount);
	void AddLimitBreakFromDamage(float FinalDamage, bool bDealt);
	void BeginGuard();
	void OnPerfectParry(AKWUnitBase* Attacker);
	void SetIFrames(float Seconds);
	/** bTicket: started by a Recall Service Ticket, which is used up only when the hero arrives. */
	void BeginRecall(float Seconds, bool bTicket = false);
	bool IsTicketRecall() const { return bRecallFromTicket; }
	float GetRecallRemaining() const { return RecallRemaining; }
	void CancelRecall();
	void SetInvulnerable(float Seconds);
	void Respawn(const FVector& Location, const FRotator& Rotation);
	FVector GetFountainLocation() const;
	bool IsInFountain() const { return bInFountain; }
	void SetInFountain(bool bIn);
	/** Power rune pick-up: "haste" | "double_damage". */
	void ApplyRune(FName RuneId);
	/** Regeneration rune: 5% of health and mana per second until full or hit by an enemy hero. */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetRuneRegenRemaining() const { return RuneRegenRemaining; }
	/** Invisibility rune: enemies, their minions and their towers do not see the hero until it attacks or casts. */
	UFUNCTION(BlueprintCallable, Category = "KW|Hero") float GetInvisibleRemaining() const { return InvisibleRemaining; }
	void EndInvisibility();
	/** Instant blink toward Target (max MaxDistCm), projected on the nav mesh; NS_FlashStep. */
	bool BlinkTo(const FVector& Target, float MaxDistCm, bool bVfx = true);
	/** Blink/flash destination on the navmesh connected to the hero's floor: never onto nav islands on top of hidden blockers, never across walls. Returns capsule-centre location. */
	bool ResolveGroundedBlinkDest(const FVector& WantedCenter, FVector& OutCenter) const;
	/** Heal Total HP spread over Seconds (healing potion). */
	void AddHealOverTime(float Total, float Seconds);
	/** Teleport pads (AKWArenaDirector): instant move + 45 s cooldown. */
	void TeleportViaPad(const FVector& Destination, float CooldownSeconds);
	UPROPERTY(Replicated) double TeleportReadyTime = 0.0;
	double LastHeroDamageTime = -100.0;

	// ---------------- match stats (scoreboard) ----------------
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Stats") int32 Kills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Stats") int32 Deaths = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Stats") int32 Assists = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Stats") int32 LastHits = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Stats") int32 Streak = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Stats") float HeroDamageDealt = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Stats") float DamageTaken = 0.f;
	int32 MultiKillCount = 0;
	double LastKillTime = -100.0;
	UPROPERTY(Replicated) double RespawnAtTime = 0.0;
	UPROPERTY(Replicated) bool bBot = true;
	/** Player gameplay option (Options -> Game -> Auto attack): controls idle auto-acquisition for human heroes. */
	bool bAutoAttackEnabled = true;

	/** Server-synced time helper (identical on host and LAN clients). */
	double GetSyncedTime() const;
	/** Reassign this hero between human LAN player and AI bot cleanly on the server. */
	void SetPlayerControlledState(bool bInPlayerHero);
	/** Called on clients when replicated inventory slots change so HUD/stat strip/movement speed stay synced immediately. */
	void OnClientItemsReplicated();

protected:
	virtual void ApplyTint(const FLinearColor& Tint) override;
	virtual void OnRep_TeamId() override;
	virtual void OnStunChanged(bool bStunned) override;
	virtual void OnSlowChanged() override;
	virtual void OnAttackSlowChanged() override;
	/** Runs down passive stacks and timed buffs; true when the stats have to be recomputed. */
	bool UpdatePassive(float DeltaSeconds);
	void SetPassiveStacks(int32 Stacks, float Seconds = 0.f);
	void ResetPassive();
	void OnPassiveDamaged(const FKWDamageEvent& Event);
	/** Attack speed from stacks and timed buffs (server). */
	float GetPassiveAttackSpeed() const;
	void GrantAbilities();
	void LevelUp();
	void UpdateBuffs(float DeltaSeconds);
	void UpdatePairingSynergy(float DeltaSeconds);
	void UpdateUniteSystems(float DeltaSeconds);
	void UpdateJumpPadArc(float DeltaSeconds);
	void CompleteScoreChannel();
	void NotifyOwnerToast(const FText& Message) const;
	void ApplyClientClassVisuals();
	void RefreshHeroDisplayName();
	UFUNCTION() void OnRep_ClassId();
	UFUNCTION() void OnRep_PlayerProfileName();
	UFUNCTION() void OnRep_CombatStats();
	UFUNCTION() void OnRep_SynergyState();
	UFUNCTION() void OnRep_SkillRanks();
	UFUNCTION() void OnRep_Cooldowns();
	UFUNCTION() void OnRep_Recalling();
	UFUNCTION() void OnRep_RecallRemaining();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW") TObjectPtr<UKWItemComponent> Items;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW") TObjectPtr<UKWClassEquipmentComponent> ClassEquipment;
	/** Inner emissive ring in the class-form colour (tells the Kachi forms apart from the RTS camera). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW") TObjectPtr<UStaticMeshComponent> ClassRing;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ClassRingMid;

	UPROPERTY(ReplicatedUsing = OnRep_ClassId) FName RepClassId;
	UPROPERTY(ReplicatedUsing = OnRep_PlayerProfileName) FString PlayerProfileName;
	FName AppliedClientClassId;
	FKWHeroClassDef ClassDef;
	TArray<FKWSkillDef> Skills;
	UPROPERTY(Replicated) int32 Level = 1;
	UPROPERTY(Replicated) float Xp = 0.f;
	UPROPERTY(Replicated) int32 SkillPoints = 1;
	UPROPERTY(ReplicatedUsing = OnRep_SkillRanks) int32 SkillRanks[6] = { 0, 0, 0, 0, 0, 0 };
	UPROPERTY(ReplicatedUsing = OnRep_Cooldowns) TArray<double> CooldownEnd;
	UPROPERTY(Replicated) TArray<float> CooldownTotal;
	TArray<FGameplayAbilitySpecHandle> AbilityHandles;
	UPROPERTY(Replicated) bool bPlayerHero = false;
	UPROPERTY(Replicated) float CurStr = 0.f;
	UPROPERTY(Replicated) float CurAgi = 0.f;
	UPROPERTY(Replicated) float CurInt = 0.f;

	// Replicated combat attributes for LAN client HUD stat strips & attack-range indicators
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepAtk = 80.f;
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepArmor = 8.f;
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepMagicResist = 0.25f;
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepMoveSpeed = 660.f;
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepCritChance = 0.14f;
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepHealthRegen = 6.8f;
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepManaRegen = 4.4f;
	UPROPERTY(ReplicatedUsing = OnRep_CombatStats) float RepAttackRange = 340.f;
	/** Bitmask of distinct allied primary types nearby (bit0=STR/POW, bit1=AGI, bit2=INT), strictly excluding own type (same-type pairs = 0). */
	UPROPERTY(ReplicatedUsing = OnRep_SynergyState) uint8 PairingSynergyMask = 0;
	UPROPERTY(Replicated) int32 RepOffSpecItemCount = 0;
	UPROPERTY(Replicated) float RepSkillDamageScale = 1.f;
	float SynergyCheckAccum = 0.f;

	UPROPERTY(Replicated) float LimitBreak = 0.f;
	double LastCombatTime = -100.0;
	UPROPERTY(Replicated) float OverdriveRemaining = 0.f;
	UPROPERTY(Replicated) float AwakeningRemaining = 0.f;
	float AwakeningStatPct = 0.25f;
	UPROPERTY(Replicated) float LimitBreakRemaining = 0.f;
	float GuardRemaining = 0.f;
	float PerfectParryRemaining = 0.f;
	float IFramesRemaining = 0.f;
	float InvulnRemaining = 0.f;
	float UnstoppableRemaining = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Recalling) bool bRepRecalling = false;
	UPROPERTY(ReplicatedUsing = OnRep_RecallRemaining) float RecallRemaining = 0.f;
	UPROPERTY(Replicated) float RecallTotal = 4.f;
	bool bLowHpPassive = false;
	UPROPERTY(Replicated) bool bInFountain = false;
	float HideCorpseTimer = 0.f;
	UPROPERTY(Replicated) float HasteRemaining = 0.f;
	UPROPERTY(Replicated) float DoubleDamageRemaining = 0.f;
	UPROPERTY(Replicated) float RuneRegenRemaining = 0.f;
	UPROPERTY(Replicated) float InvisibleRemaining = 0.f;
	double RuneRegenFrom = 0.0;
	UPROPERTY(Replicated) float DivineDefenseBonus = 0.f;
	UPROPERTY(Replicated) float DivineDefenseRemaining = 0.f;
	UPROPERTY(Replicated) int32 SeraphinaDefStacks = 0;
	UPROPERTY(Replicated) float SeraphinaDefStackTimer = 0.f;
	UPROPERTY(Replicated) float SeraphinaFatalRegenRemaining = 0.f;
	UPROPERTY(Replicated) float SeraphinaFatalCooldownRemaining = 0.f;
	float SeraphinaFatalGraceRemaining = 0.f;
	UPROPERTY(Replicated) float FortressDrRemaining = 0.f;
	UPROPERTY(Replicated) float MagicShield = 0.f;
	float MagicShieldMax = 0.f;
	float MagicShieldRecharge = 0.f;
	UPROPERTY(Replicated) float StunImmuneRemaining = 0.f;
	UPROPERTY(Replicated) float BlazeEmberCooldownRemaining = 0.f;
	UPROPERTY(Replicated) float NearbyAllyAuraArmor = 0.f;
	/** Royal Oath of a nearby Kachi Azure. */
	float RoyalOathArmor = 0.f;
	UPROPERTY(Replicated) float TeamArmorBonus = 0.f;
	UPROPERTY(Replicated) float TeamArmorRemaining = 0.f;
	UPROPERTY(Replicated) float MoveSpeedBuffPct = 0.f;
	UPROPERTY(Replicated) float MoveSpeedBuffRemaining = 0.f;
	float AttackSpeedBuffPct = 0.f;
	UPROPERTY(Replicated) float AttackSpeedBuffRemaining = 0.f;
	UPROPERTY(Replicated) float BurnAmpPct = 0.f;
	UPROPERTY(Replicated) float BurnAmpRemaining = 0.f;
	/** Total attack speed of passive stacks and timed buffs, for the client's attack interval. */
	UPROPERTY(ReplicatedUsing = OnRep_SynergyState) float RepBuffAttackSpeed = 0.f;
	UPROPERTY(Replicated) int32 ForcedCrits = 0;
	UPROPERTY(Replicated) int32 PassiveStacks = 0;
	/** Server world seconds (GetStatusTime); 0 = the stacks do not run out. */
	UPROPERTY(Replicated) float PassiveEnd = 0.f;
	/** Server world seconds until the passive can trigger again. */
	UPROPERTY(Replicated) float PassiveReadyTime = 0.f;
	/** Ion Charge: the running skill is the empowered one. */
	bool bPassiveEmpowered = false;
	/** Ambush: last damage dealt, and the value before this frame (one skill can hit a minion and a hero at once). */
	float LastDamageDealtTime = -100.f;
	float PrevDamageDealtTime = -100.f;
	uint64 LastDamageDealtFrame = 0;
	/** Frostbite: hits on each hero and when it can freeze again. */
	struct FFrostbiteRecord { int32 Hits = 0; float ReadyTime = 0.f; };
	TMap<TWeakObjectPtr<const AKWUnitBase>, FFrostbiteRecord> FrostbiteHits;
	bool bRecallFromTicket = false;
	float HotRemaining = 0.f;
	float HotRate = 0.f;

	// ---------------- Pokémon UNITE replicated state ----------------
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") int32 CarriedEnergy = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") int32 MaxEnergyCapacity = 30;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") bool bIsScoring = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float ScoreChannelProgress = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float ScoreChannelDuration = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") TObjectPtr<AKWGoalZone> ScoringGoal = nullptr;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") bool bOnJumpPad = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") bool bIsJumpingFromPad = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "KW|Unite") float JumpPadCooldownRemaining = 0.f;

	FVector ScoreChannelStartLoc = FVector::ZeroVector;
	FVector JumpPadStartLoc = FVector::ZeroVector;
	FVector JumpPadEndLoc = FVector::ZeroVector;
	float JumpPadElapsed = 0.f;
	float JumpPadDuration = 0.95f;
	float UniteOrbCheckAccum = 0.f;
	float UniteGoalBuffAccum = 0.f;

	UPROPERTY() TObjectPtr<UNiagaraComponent> HasteVfx;
	UPROPERTY() TObjectPtr<UNiagaraComponent> DoubleDamageVfx;
	UPROPERTY() TObjectPtr<UNiagaraComponent> AuraVfx;
	UPROPERTY() TObjectPtr<UNiagaraComponent> RecallVfx;
	UPROPERTY() TObjectPtr<UNiagaraComponent> ScoreVfx;
	UPROPERTY() TObjectPtr<UNiagaraComponent> FountainVfx;
	UPROPERTY() TObjectPtr<UNiagaraComponent> GuardVfx;
};
