// Kachi Wars — Kachi Blaze kit as Gameplay Abilities.
// Each ability reads its numbers from FKWSkillDef (UKWHeroData::GetKachiBlazeSkills), plays the Contracts §5 montage
// (AM_Kachi_<Slot>) and applies its effect on the montage's PlayMontageNotify "Hit" (fallback: 0.25 s after start when the
// montage asset is missing, 1.2 s safety if the montage has no Hit notify). VFX are spawned by Contracts §5 Niagara names.
#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "KWTypes.h"
#include "KWAbilities.generated.h"

class AKWHeroCharacter;
class AKWUnitBase;
class UAnimMontage;
struct FBranchingPointNotifyPayload;

UCLASS(Abstract)
class KACHIWARS_API UKWGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UKWGameplayAbility();

	EKWSkillSlot GetSlot() const { return Slot; }

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual bool CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	static AKWHeroCharacter* HeroFromInfo(const FGameplayAbilityActorInfo* ActorInfo);
	AKWHeroCharacter* GetHero() const;

	/** Return false to cancel (cost/cooldown are already committed). */
	virtual bool BeginAction(AKWHeroCharacter* Hero) { return true; }
	/** Damage frame. */
	virtual void OnHit(AKWHeroCharacter* Hero) {}

	/** Play AM_Kachi_<MontageName> (section optional) or the fallback mannequin sequence; arms the Hit trigger.
	 *  MoveLock >= 0: moving cuts the montage after max(MoveLock, hit time + MoveLockAfterHit) s (old game clip lock); < 0 = never. */
	void PlayAction(AKWHeroCharacter* Hero, FName MontageName, FName Section, const TCHAR* FallbackSequence, float Rate,
		float MoveLock = -1.f, float MoveLockAfterHit = 0.f);
	void FinishAfter(float Seconds);
	void FinishNow();
	void TriggerHit();

	UFUNCTION()
	void HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	static const TCHAR* FallbackForArchetype(FName Archetype);

	EKWSkillSlot Slot = EKWSkillSlot::Basic;
	float FallbackHitDelay = 0.25f;
	/** seconds from the start of the running action to its hit (set by PlayAction) */
	float ActionHitDelay = 0.25f;
	float SafetyHitDelay = 1.2f;
	float RecoveryAfterHit = 0.12f;

	FTimerHandle HitTimer;
	FTimerHandle EndTimer;
	FTimerHandle ExtraTimer;
	TWeakObjectPtr<UAnimMontage> ActiveMontage;
	TWeakObjectPtr<class UAnimInstance> BoundAnim;
	bool bHitDone = false;
};

/** Basic attack: melee combo jab/cross/kick (A3 kick x1.08), ranged classes fire a pooled bolt. Damage = ATK x U(0.95,1.05). */
UCLASS()
class KACHIWARS_API UKWAbility_BasicAttack : public UKWGameplayAbility
{
	GENERATED_BODY()
public:
	UKWAbility_BasicAttack();
protected:
	virtual bool BeginAction(AKWHeroCharacter* Hero) override;
	virtual void OnHit(AKWHeroCharacter* Hero) override;
	TWeakObjectPtr<AKWUnitBase> Target;
	bool bKick = false;
};

/** Data-driven skill (Q..F) — the shape logic is in FKWSkillDef::Shape. */
UCLASS(Abstract)
class KACHIWARS_API UKWAbility_Skill : public UKWGameplayAbility
{
	GENERATED_BODY()
public:
	UKWAbility_Skill();
protected:
	virtual bool BeginAction(AKWHeroCharacter* Hero) override;
	virtual void OnHit(AKWHeroCharacter* Hero) override;
	void ExecuteCircle(AKWHeroCharacter* Hero, const FVector& Center, bool bSelf);
	void ExecuteCorridor(AKWHeroCharacter* Hero);
	void ExecuteLine(AKWHeroCharacter* Hero);
	void ExecuteSkyImpact();
	/** Magnet skills (Def.MagnetSeconds): drags every enemy in Def.Radius to the caster, then the slam. */
	void BeginMagnet(AKWHeroCharacter* Hero);
	void TickMagnet();
	/** After all targets of a cast were hit: heals that depend on the hits, hit-count passives. */
	void ResolveHits(AKWHeroCharacter* Hero);
	/** Heals, shields and buffs with an ally scope, timed buffs. */
	void ApplyScopedEffects(AKWHeroCharacter* Hero);
	TArray<AKWHeroCharacter*> CollectAllies(AKWHeroCharacter* Hero, EKWAllyScope Scope, float ReachM) const;
	/** Rank, spell amp and heal power on a heal / shield base value. */
	float ScaleSupport(const AKWHeroCharacter* Hero, float Base) const;
	void SpawnLayers(AKWHeroCharacter* Hero, const FVector& StartGround, const FVector& ImpactGround, float RadiusCm, bool bTelegraph);
	bool HasRadiusTeamDefense() const { return Def.TeamDefenseBonus > 0.f && Def.AllyRadius > 0.f; }
	void ApplySelfEffects(AKWHeroCharacter* Hero, int32 Rank);
	void TrySeraphinaSynergyReset(AKWHeroCharacter* Hero, int32 EnemiesHit);
	void SpawnSeraphinaCastVfx(AKWHeroCharacter* Hero, float HitDelaySec);
	void SpawnSeraphinaImpactVfx(AKWHeroCharacter* Hero, const FVector& Ground, float RadiusCm);
	float ComputeDamage(const AKWHeroCharacter* Hero, int32 Rank) const;
	void DamageUnit(AKWHeroCharacter* Hero, AKWUnitBase* Target, float Damage, const FVector& Center);

	FKWSkillDef Def;
	FVector CastOrigin = FVector::ZeroVector;
	FVector CastTarget = FVector::ZeroVector;
	int32 CastRank = 1;
	// running totals of the current cast (DamageDealt counts non-heroes at a third)
	int32 CastEnemiesHit = 0;
	int32 HeroesHit = 0;
	float DamageDealt = 0.f;
	bool bCooldownRefunded = false;
	int32 MagnetTicks = 0;
};

UCLASS() class KACHIWARS_API UKWAbility_FastestFist : public UKWAbility_Skill { GENERATED_BODY() public: UKWAbility_FastestFist(); };
UCLASS() class KACHIWARS_API UKWAbility_WindCyclone : public UKWAbility_Skill { GENERATED_BODY() public: UKWAbility_WindCyclone(); };
UCLASS() class KACHIWARS_API UKWAbility_OneHandSmash : public UKWAbility_Skill { GENERATED_BODY() public: UKWAbility_OneHandSmash(); };
UCLASS() class KACHIWARS_API UKWAbility_PowerEnhancement : public UKWAbility_Skill { GENERATED_BODY() public: UKWAbility_PowerEnhancement(); };
UCLASS() class KACHIWARS_API UKWAbility_MeteorStrike : public UKWAbility_Skill { GENERATED_BODY() public: UKWAbility_MeteorStrike(); };
UCLASS() class KACHIWARS_API UKWAbility_SupercyanAura : public UKWAbility_Skill { GENERATED_BODY() public: UKWAbility_SupercyanAura(); };

/** Space: 6.2 m blink toward the cursor, 0.20 s i-frames, 10 s CD. */
UCLASS()
class KACHIWARS_API UKWAbility_FlashStep : public UKWGameplayAbility
{
	GENERATED_BODY()
public:
	UKWAbility_FlashStep();
protected:
	virtual bool BeginAction(AKWHeroCharacter* Hero) override;
};

/** G: 0.6 s guard (-60 %), first 0.22 s perfect parry (100 % block, 0.8 s stun on attacker, 50 % CD refund, +25 LB). 12 s CD. */
UCLASS()
class KACHIWARS_API UKWAbility_Guard : public UKWGameplayAbility
{
	GENERATED_BODY()
public:
	UKWAbility_Guard();
protected:
	virtual bool BeginAction(AKWHeroCharacter* Hero) override;
};

/** B: 4.0 s channel to the own fountain, cancelled by moving, damage or stun. */
UCLASS()
class KACHIWARS_API UKWAbility_Recall : public UKWGameplayAbility
{
	GENERATED_BODY()
public:
	UKWAbility_Recall();
protected:
	virtual bool BeginAction(AKWHeroCharacter* Hero) override;
};

/** Alt+F at 100 % gauge: 10 s Limit Break + 14 s Awakening (+25 % value), cleanse, 0.5 s unstoppable, fires F if ready. */
UCLASS()
class KACHIWARS_API UKWAbility_LimitBurst : public UKWGameplayAbility
{
	GENERATED_BODY()
public:
	UKWAbility_LimitBurst();
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
protected:
	virtual bool BeginAction(AKWHeroCharacter* Hero) override;
};
