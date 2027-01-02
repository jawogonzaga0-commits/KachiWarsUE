#include "KWAbilities.h"
#include "Moba/Equipment/KWPortedBodies.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWAudioSubsystem.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWSkillEffects.h"
#include "KWGameState.h"
#include "KWGameplayTags.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWProjectile.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Engine/World.h"

namespace
{
	const TCHAR* KachiMontages = TEXT("/Game/KachiWars/Characters/Kachi/Montages");
	const TCHAR* AnimAttack1 = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01");
	const TCHAR* AnimAttack2 = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02");
	const TCHAR* AnimAttack3 = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03");
	const TCHAR* AnimCharged = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack");
	const TCHAR* AnimDash = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash");

	/** Time (relative to Section start) of the first "Hit"/"Release" notify in Section, < 0 if none. Lets the hit land on time
	 *  where the mesh does not tick (dedicated server / off-screen: OnlyTickPoseWhenRendered) and the notify never fires. */
	float FindHitNotifyTime(const UAnimMontage* M, FName Section)
	{
		float SecStart = 0.f;
		float SecEnd = M->GetPlayLength();
		const int32 SecIdx = Section.IsNone() ? 0 : M->GetSectionIndex(Section);
		if (SecIdx != INDEX_NONE && M->CompositeSections.IsValidIndex(SecIdx))
		{
			M->GetSectionStartAndEndTime(SecIdx, SecStart, SecEnd);
		}
		float Best = -1.f;
		for (const FAnimNotifyEvent& N : M->Notifies)
		{
			const FString Name = N.Notify ? N.Notify->GetNotifyName() : N.NotifyName.ToString();
			const float T = N.GetTriggerTime();
			if ((Name == TEXT("Hit") || Name == TEXT("Release")) && T >= SecStart && T < SecEnd && (Best < 0.f || T - SecStart < Best))
			{
				Best = T - SecStart;
			}
		}
		return Best;
	}

	/** Own when its asset exists, else Fallback (and its section). */
	FName OwnMontageOr(const UObject* Ctx, FName Own, FName Fallback, FName FallbackSection, FName& InOutSection)
	{
		UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Ctx);
		if (Fallback.IsNone() || (Events && Events->GetMontage(KachiMontages, Own)))
		{
			return Own;
		}
		if (!FallbackSection.IsNone())
		{
			InOutSection = FallbackSection;
		}
		return Fallback;
	}
}

// =====================================================================================================================
// Base
// =====================================================================================================================

UKWGameplayAbility::UKWGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ActivationBlockedTags.AddTag(KWTags::State_Dead);
	ActivationBlockedTags.AddTag(KWTags::State_Stunned);
}

AKWHeroCharacter* UKWGameplayAbility::HeroFromInfo(const FGameplayAbilityActorInfo* ActorInfo)
{
	return ActorInfo ? Cast<AKWHeroCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
}

AKWHeroCharacter* UKWGameplayAbility::GetHero() const
{
	return HeroFromInfo(GetCurrentActorInfo());
}

bool UKWGameplayAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo);
	if (!Hero || Hero->IsDead() || !Hero->IsSkillUnlocked(Slot))
	{
		return false;
	}
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UKWGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo);
	return Hero && Hero->GetMana() + 0.01f >= Hero->GetManaCost(Slot);
}

void UKWGameplayAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo))
	{
		const float Cost = Hero->GetManaCost(Slot);
		if (Cost > 0.f)
		{
			Hero->SetMana(Hero->GetMana() - Cost);
		}
	}
}

bool UKWGameplayAbility::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo);
	return Hero && Hero->GetCooldownRemaining(Slot) <= 0.f;
}

void UKWGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo))
	{
		Hero->StartCooldown(Slot, Hero->ComputeCooldown(Slot));
	}
}

void UKWGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	bHitDone = false;
	ActiveMontage = nullptr;
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
		return;
	}
	AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo);
	if (!Hero || !BeginAction(Hero))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
	}
}

void UKWGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& TM = World->GetTimerManager();
		TM.ClearTimer(HitTimer);
		TM.ClearTimer(EndTimer);
		TM.ClearTimer(ExtraTimer);
	}
	if (UAnimInstance* Anim = BoundAnim.Get())
	{
		Anim->OnPlayMontageNotifyBegin.RemoveDynamic(this, &UKWGameplayAbility::HandleMontageNotify);
	}
	if (bWasCancelled && ActiveMontage.IsValid())
	{
		if (AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo))
		{
			Hero->StopUnitMontage(ActiveMontage.Get(), 0.08f);
		}
	}
	BoundAnim = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

const TCHAR* UKWGameplayAbility::FallbackForArchetype(FName Archetype)
{
	if (Archetype == TEXT("PunchCombo")) return AnimAttack1;
	if (Archetype == TEXT("KickHigh") || Archetype == TEXT("SpinKick")) return AnimAttack2;
	if (Archetype == TEXT("Uppercut")) return AnimAttack3;
	if (Archetype == TEXT("PowerSmash")) return AnimCharged;
	return AnimAttack3;
}

void UKWGameplayAbility::PlayAction(AKWHeroCharacter* Hero, FName MontageName, FName Section, const TCHAR* FallbackSequence, float Rate,
	float MoveLock, float MoveLockAfterHit)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	UAnimMontage* M = Events ? Events->GetMontage(KachiMontages, MontageName, Hero->GetClassDef().Id) : nullptr;
	float Delay = FallbackHitDelay;
	float MontageDelay = 0.f;
	if (M)
	{
		const float HitT = FindHitNotifyTime(M, Section);
		MontageDelay = (HitT >= 0.f ? HitT : SafetyHitDelay) / FMath::Max(0.2f, Rate);
	}
	// Never cut before the hit (or a dash started on it) has played out.
	const float MoveCancelAfter = MoveLock >= 0.f ? FMath::Max(MoveLock, MontageDelay + MoveLockAfterHit) : -1.f;
	if (M && Hero->PlayUnitMontage(M, Rate, Section, MoveCancelAfter))
	{
		ActiveMontage = M;
		if (UAnimInstance* Anim = Hero->GetMesh()->GetAnimInstance())
		{
			Anim->OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &UKWGameplayAbility::HandleMontageNotify);
			BoundAnim = Anim;
		}
		Delay = MontageDelay;
	}
	else if (FallbackSequence)
	{
		Hero->PlayFallbackAnim(FallbackSequence, Rate);
	}
	ActionHitDelay = FMath::Max(0.01f, Delay);
	GetWorld()->GetTimerManager().SetTimer(HitTimer, FTimerDelegate::CreateUObject(this, &UKWGameplayAbility::TriggerHit), ActionHitDelay, false);
}

void UKWGameplayAbility::HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	static const FName HitName(TEXT("Hit"));
	static const FName ReleaseName(TEXT("Release"));
	if ((NotifyName == HitName || NotifyName == ReleaseName) && (!ActiveMontage.IsValid() || Payload.SequenceAsset == ActiveMontage.Get()))
	{
		TriggerHit();
	}
}

void UKWGameplayAbility::TriggerHit()
{
	if (bHitDone || !IsActive())
	{
		return;
	}
	bHitDone = true;
	GetWorld()->GetTimerManager().ClearTimer(HitTimer);
	if (AKWHeroCharacter* Hero = GetHero())
	{
		OnHit(Hero);
	}
	if (IsActive() && !GetWorld()->GetTimerManager().IsTimerActive(EndTimer))
	{
		FinishAfter(RecoveryAfterHit);
	}
}

void UKWGameplayAbility::FinishAfter(float Seconds)
{
	GetWorld()->GetTimerManager().SetTimer(EndTimer, FTimerDelegate::CreateUObject(this, &UKWGameplayAbility::FinishNow), FMath::Max(0.01f, Seconds), false);
}

void UKWGameplayAbility::FinishNow()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
	}
}

// =====================================================================================================================
// Basic attack
// =====================================================================================================================

UKWAbility_BasicAttack::UKWAbility_BasicAttack()
{
	Slot = EKWSkillSlot::Basic;
	FGameplayTagContainer Tags;
	Tags.AddTag(KWTags::Ability_Basic);
	SetAssetTags(Tags);
	ActivationOwnedTags.AddTag(KWTags::State_Casting);
	ActivationBlockedTags.AddTag(KWTags::State_Dashing);
	RecoveryAfterHit = 0.04f;
}

bool UKWAbility_BasicAttack::BeginAction(AKWHeroCharacter* Hero)
{
	Target = Hero->PendingTargetUnit;
	AKWUnitBase* T = Target.Get();
	if (!T || !T->IsTargetable())
	{
		return false;
	}
	// Clean MOBA slight stop on basic attack start: plant feet immediately (zero momentum slide) and face the target.
	Hero->ClearDirectMove();
	if (AController* C = Hero->GetController())
	{
		C->StopMovement();
	}
	if (UCharacterMovementComponent* Move = Hero->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	Hero->TrackFacing(T, 0.55f);
	const float Interval = Hero->GetAttributes()->GetAttackInterval();
	const float Rate = FMath::Clamp(Hero->GetClassDef().AttackCD / FMath::Max(0.2f, Interval), 1.f, 2.5f);
	const FName HeroId = Hero->GetClassDef().Id;
	const bool bTitan = (HeroId == TEXT("titan"));
	const bool bBrutus = (HeroId == TEXT("brutus"));
	const bool bGun = Hero->IsGunHero();
	const bool bRanged = Hero->GetAttackRangeCm() >= 600.f;
	const int32 Combo = Hero->BasicComboIndex++;
	const FName OwnBasic = Hero->GetClassDef().BasicMontage;
	bKick = OwnBasic.IsNone() && !bRanged && !bTitan && !bBrutus && HeroId != TEXT("aegis") && (Combo % 2 == 1);
	static const FName Sections[] = { TEXT("A1"), TEXT("A2"), TEXT("A3") };
	FallbackHitDelay = FMath::Clamp((bGun ? 0.11f : 0.25f) / Rate, 0.08f, 0.25f);
	SafetyHitDelay = 0.6f;
	static const TMap<FName, FName> ClassBasics = {
		{ TEXT("titan"), TEXT("AM_Kachi_TitanBasic") },
		{ TEXT("brutus"), TEXT("AM_Kachi_BrutusBasic") },
		{ TEXT("aegis"), TEXT("AM_Kachi_BrutusBasic") },		// hammer cleave, shield bash, overhead slam
		{ TEXT("ignis"), TEXT("AM_Kachi_GreatswordBasic") },
		{ TEXT("kage"), TEXT("AM_Kachi_KarambitBasic") },
		{ TEXT("vex"), TEXT("AM_Kachi_GrimoireBasic") },
		{ TEXT("ryuji"), TEXT("AM_Kachi_KatanaBasic") },
		{ TEXT("kachi"), TEXT("AM_Kachi_ClawBasic") },
		{ TEXT("seraphina"), TEXT("AM_Kachi_StaffBasic") },
	};
	const FName* ClassBasic = ClassBasics.Find(HeroId);
	FName Section = Sections[Combo % 3];
	FName BasicMontage = !OwnBasic.IsNone() ? OwnMontageOr(Hero, OwnBasic, Hero->GetClassDef().BasicMontageFallback, NAME_None, Section) : bGun ? FName(TEXT("AM_Kachi_GunAttack")) : (ClassBasic ? *ClassBasic : FName(TEXT("AM_Kachi_BasicAttack")));
	if (const FKWPortedBody* Ported = KWPorted::Find(HeroId))
	{
		BasicMontage = FName(*(FString(TEXT("AM_Kachi_")) + Ported->Basic.Clip));
	}
	// v1.3.8 basic attack feel: play the full A1/A2/A3 attack montage cleanly without MoveCancel cutting swings off mid-animation.
	PlayAction(Hero, BasicMontage, Section,
		bKick ? AnimAttack2 : AnimAttack1, Rate * (bGun ? 1.15f : 1.25f));
	return true;
}

void UKWAbility_BasicAttack::OnHit(AKWHeroCharacter* Hero)
{
	AKWUnitBase* T = Target.Get();
	// Melee swings only connect while the target is still within weapon reach (+0.5 m); projectiles keep the wider slack.
	const float HitSlack = Hero->GetAttackRangeCm() >= 600.f ? 160.f : 50.f;
	if (!T || !T->IsTargetable() || Hero->EdgeDistanceTo(T) > Hero->GetAttackRangeCm() + HitSlack)
	{
		return;
	}
	FKWDamageSpec Spec;
	Spec.RawAmount = Hero->GetAttributes()->GetAttackDamage() * FMath::FRandRange(0.95f, 1.05f) * (bKick ? 1.08f : 1.f);
	Spec.Type = T->GetKind() == EKWUnitKind::Structure ? EKWDamageType::Siege : EKWDamageType::Physical;
	Spec.bBasicAttack = true;
	Spec.Slot = EKWSkillSlot::Basic;
	Spec.bForceCrit = Hero->ConsumeForcedCrit();
	if (Hero->GetAttackRangeCm() >= 600.f)
	{
		UKWProjectilePool::Fire(Hero, T, Spec, Hero->GetClassDef().Color);
		if (Hero->IsGunHero() || Hero->GetClassDef().Id == TEXT("seraphina") || !Hero->GetClassDef().BasicMontage.IsNone())
		{
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
			{
				const FVector Muzzle = Hero->GetWeaponTipLocation();
				const FLinearColor FlareCol = (Hero->GetClassDef().Id == TEXT("seraphina")) ? KWColors::Hex(TEXT("FDE68A")) : Hero->GetClassDef().Color;
				Events->SpawnVfx(TEXT("NS_HitImpact"), Muzzle, (T->GetActorLocation() - Muzzle).Rotation(),
					FlareCol, 0.55f, 45.f);
			}
		}
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(Hero))
		{
			Audio->PlayHeroBasicAttack(Hero->GetClassDef().Id, Hero->GetActorLocation(), false);
		}
		return;
	}
	const FKWDamageEvent Ev = UKWCombat::ApplyDamage(Hero, T, Spec);
	const FName HeroId = Hero->GetClassDef().Id;
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		const FVector P = T->GetActorLocation() + FVector(0, 0, 20.f);
		const FLinearColor HitCol = Ev.bCrit ? KWColors::Hex(TEXT("FFC83D"))
			: (HeroId == TEXT("titan") ? KWColors::Hex(TEXT("10B981"))
				: (HeroId == TEXT("brutus") ? KWColors::Hex(TEXT("FF2E63")) : KWColors::Hex(TEXT("FF5A5F"))));
		Events->SpawnVfx(Ev.bCrit ? TEXT("NS_CritImpact") : TEXT("NS_HitImpact"), P, (P - Hero->GetActorLocation()).Rotation(),
			HitCol, Ev.bCrit ? 1.3f : 1.f, 80.f);

		// Kachi Titan Passive — Hydraulic Momentum: every 3rd melee punch (A3 Double-Fist Crush) unleashes a 3.6m seismic cleave shockwave!
		if (HeroId == TEXT("titan") && ((Hero->BasicComboIndex - 1) % 3) == 2)
		{
			const FVector ImpactGround = T->GetFeetLocation();
			Events->SpawnVfx(TEXT("NS_TitanSeismicSlam"), ImpactGround, Hero->GetActorRotation(), KWColors::Hex(TEXT("10B981")), 0.65f, KW_M(3.6f));
			TArray<AKWUnitBase*> Splash;
			Events->QueryEnemies(Hero->GetTeam(), T->GetActorLocation(), KW_M(3.6f), Splash, true);
			for (AKWUnitBase* Other : Splash)
			{
				if (Other && Other != T && Other->IsTargetable() && Other->GetKind() != EKWUnitKind::Structure)
				{
					FKWDamageSpec CleaveSpec;
					CleaveSpec.RawAmount = Hero->GetAttributes()->GetAttackDamage() * 0.35f;
					CleaveSpec.Type = EKWDamageType::Physical;
					CleaveSpec.Slot = EKWSkillSlot::Basic;
					UKWCombat::ApplyDamage(Hero, Other, CleaveSpec);
				}
			}
		}
	}
}

// =====================================================================================================================
// Data-driven skills
// =====================================================================================================================

UKWAbility_Skill::UKWAbility_Skill()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(KWTags::Ability_Skill);
	SetAssetTags(Tags);
	ActivationOwnedTags.AddTag(KWTags::State_Casting);
	CancelAbilitiesWithTag.AddTag(KWTags::Ability_Basic);
	BlockAbilitiesWithTag.AddTag(KWTags::Ability_Skill);
	BlockAbilitiesWithTag.AddTag(KWTags::Ability_Basic);
	FallbackHitDelay = 0.25f;
	RecoveryAfterHit = 0.15f;
}

UKWAbility_FastestFist::UKWAbility_FastestFist() { Slot = EKWSkillSlot::Q; }
UKWAbility_WindCyclone::UKWAbility_WindCyclone() { Slot = EKWSkillSlot::W; }
UKWAbility_OneHandSmash::UKWAbility_OneHandSmash() { Slot = EKWSkillSlot::E; }
UKWAbility_PowerEnhancement::UKWAbility_PowerEnhancement() { Slot = EKWSkillSlot::D; }
UKWAbility_MeteorStrike::UKWAbility_MeteorStrike() { Slot = EKWSkillSlot::R; }
UKWAbility_SupercyanAura::UKWAbility_SupercyanAura() { Slot = EKWSkillSlot::F; }

float UKWAbility_Skill::ComputeDamage(const AKWHeroCharacter* Hero, int32 Rank) const
{
	return Hero->ComputeSkillDamage(Slot, Rank);
}

bool UKWAbility_Skill::BeginAction(AKWHeroCharacter* Hero)
{
	Def = Hero->GetSkillDef(Slot);
	CastRank = FMath::Max(1, Hero->GetSkillRank(Slot));
	CastEnemiesHit = HeroesHit = 0;
	DamageDealt = 0.f;
	bCooldownRefunded = false;
	Hero->OnPassiveSkillCast(Def);
	if (Def.StunImmuneSeconds > 0.f)
	{
		Hero->GrantStunImmunity(Def.StunImmuneSeconds);
	}
	// Root the caster for the wind-up: path following keeps running while busy (UpdateOrder is skipped) and
	// bOrientRotationToMovement would turn the hero away from the target mid-montage. Bots resume their order after the
	// cast; player heroes stand still (old game: resuming the old walk turned the hero round right after the cast).
	if (AController* C = Hero->GetController()) { C->StopMovement(); }
	if (AKWHeroAIController* HC = Hero->GetHeroController()) { HC->StopAfterSkillCast(); }
	Hero->ClearDirectMove();
	Hero->GetCharacterMovement()->StopMovementImmediately();
	CastOrigin = Hero->GetActorLocation();
	FVector Target = Hero->PendingTargetLocation;
	if (AKWUnitBase* U = Hero->PendingTargetUnit.Get())
	{
		Target = U->GetActorLocation();
	}
	Target.Z = CastOrigin.Z;
	if (Def.Range > 0.f)
	{
		FVector To = Target - CastOrigin;
		const float MaxR = KW_M(Def.Range);
		if (To.Size2D() > MaxR)
		{
			To = To.GetSafeNormal2D() * MaxR;
		}
		if (To.Size2D() < 50.f)
		{
			To = Hero->GetActorForwardVector() * FMath::Min(MaxR, 300.f);
		}
		CastTarget = CastOrigin + To;
		if (AKWUnitBase* U = Hero->PendingTargetUnit.Get())
		{
			Hero->TrackFacing(U, 0.65f);
		}
		else
		{
			Hero->FaceLocation(CastTarget);
		}
	}
	else
	{
		CastTarget = CastOrigin;
		if (AKWUnitBase* U = Hero->PendingTargetUnit.Get())
		{
			Hero->TrackFacing(U, 0.55f);
		}
	}
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		Events->OnSkillCast.Broadcast(Hero, Slot);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(Hero))
	{
		Audio->PlaySkillAudio(Hero->GetClassDef().Id, Slot, CastTarget, true);
	}
	if (UWorld* W = Hero->GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastSkillAudio(Hero->GetClassDef().Id, Slot, CastTarget, true);
			}
		}
	}
	FName MontageToPlay = Def.Montage;
	FName MontageSection = NAME_None;
	float MontageRate = Def.AnimArchetype == TEXT("PowerSmash") ? 1.6f : 1.2f;
	if (!Def.MontageFallback.IsNone())
	{
		MontageToPlay = OwnMontageOr(Hero, Def.Montage, Def.MontageFallback, Def.MontageFallbackSection, MontageSection);
		MontageRate = Def.MontageRate;
		FallbackHitDelay = 0.25f;
	}
	else if (Hero->IsGunHero())
	{
		const bool bUlt = (Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F);
		MontageToPlay = bUlt ? TEXT("AM_Kachi_GunUlt") : TEXT("AM_Kachi_GunSkill");
		MontageRate = bUlt ? 1.15f : 1.25f;
		FallbackHitDelay = bUlt ? 0.32f : 0.20f;
	}
	else
	{
		FallbackHitDelay = Def.Shape == EKWSkillShape::SkyStrike ? 0.3f : 0.25f;
		// weapon classes cast with their weapon instead of bare fists and kicks
		const FName CasterId = Hero->GetClassDef().Id;
		if (CasterId == TEXT("ignis"))
		{
			MontageToPlay = (Slot == EKWSkillSlot::Q || Slot == EKWSkillSlot::E) ? TEXT("AM_Kachi_GreatswordSpin") : TEXT("AM_Kachi_GreatswordSlam");
		}
		else if (CasterId == TEXT("kage") && Slot != EKWSkillSlot::R && Slot != EKWSkillSlot::F)
		{
			MontageToPlay = TEXT("AM_Kachi_KarambitBasic");
			MontageSection = TEXT("A3");
		}
		else if (CasterId == TEXT("vex"))
		{
			MontageToPlay = TEXT("AM_Kachi_GrimoireBasic");
			MontageSection = TEXT("A2");
			MontageRate = (Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F) ? 0.75f : 1.f;
		}
	}
	const FKWPortedBody* Ported = KWPorted::Find(Hero->GetClassDef().Id);
	if (Ported && Ported->Skills.IsValidIndex(KWSkillIndex(Slot)))
	{
		const FKWPortedPlay& Play = Ported->Skills[KWSkillIndex(Slot)];
		MontageToPlay = FName(*(FString(TEXT("AM_Kachi_")) + Play.Clip));
		MontageSection = Play.Section == INDEX_NONE ? NAME_None : FName(*FString::Printf(TEXT("A%d"), Play.Section + 1));
		MontageRate = Play.Rate;
	}
	// Match v1.3.8: play each character's full skill montage (Q/W/E/D/R/F & GunSkill/GunUlt) without MoveLock cutting off follow-through.
	PlayAction(Hero, MontageToPlay, MontageSection, FallbackForArchetype(Def.AnimArchetype), MontageRate);
	Hero->SkillAnimLockUntil = 0.0;
	UKWSkillEffectSubsystem::PlayCast(Hero, Def, CastOrigin, CastTarget, ActionHitDelay + (Def.Shape == EKWSkillShape::SkyStrike ? 0.36f : 0.f));
	if (Hero->GetClassDef().Id == TEXT("seraphina"))
	{
		SpawnSeraphinaCastVfx(Hero, FallbackHitDelay);
	}
	return true;
}

void UKWAbility_Skill::SpawnSeraphinaCastVfx(AKWHeroCharacter* Hero, float HitDelaySec)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	if (!Events || !Hero)
	{
		return;
	}
	const TGuardValue<bool> Covered(Events->bCoveredBySkillEffect, UKWSkillEffectSubsystem::Find(Hero->GetClassDef().Id, Slot) != nullptr);
	const FVector StaffTip = Hero->GetWeaponTipLocation();
	const FVector Ground = CastTarget - FVector(0.f, 0.f, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float RadiusCm = KW_M(FMath::Max(3.f, Def.Radius));
	const float Delay = FMath::Clamp(HitDelaySec, 0.16f, 0.45f);
	const FLinearColor SolarGold = KWColors::Hex(TEXT("FDE68A"));
	const FLinearColor PureGold = KWColors::Hex(TEXT("FBBF24"));

	// Prism Radiant Staff cast flare on every skill cast
	Events->SpawnVfx(TEXT("NS_HitImpact"), StaffTip, (CastTarget - StaffTip).Rotation(), SolarGold, 0.72f, 55.f);

	if (Slot == EKWSkillSlot::Q)
	{
		// Holy Emission: launch radiant prism orb from staff tip to target stun zone
		Events->SpawnVfx(TEXT("NS_BasicProjectile"), StaffTip, (Ground - StaffTip).Rotation(), SolarGold, 1.30f, 80.f, &Ground, Delay);
	}
	else if (Slot == EKWSkillSlot::D)
	{
		// Purifier Beam: sacred sky-lock ring + overhead celestial charge orb
		const FVector SkyOrigin = Ground + FVector(0.f, 0.f, 1550.f);
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, SolarGold, 1.f, RadiusCm, nullptr, Delay);
		Events->SpawnVfx(TEXT("NS_GpuLaserCharge"), SkyOrigin, (Ground - SkyOrigin).Rotation(), KWColors::Hex(TEXT("FFFBEB")), 1.85f, 0.f, &Ground, Delay);
	}
	else if (Slot == EKWSkillSlot::R)
	{
		// Light In Full Bloom: wide 8.5m golden mandala telegraph + prism orb arc
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, PureGold, 1.f, RadiusCm, nullptr, Delay);
		Events->SpawnVfx(TEXT("NS_BasicProjectile"), StaffTip, (Ground - StaffTip).Rotation(), PureGold, 1.50f, 95.f, &Ground, Delay);
	}
}

void UKWAbility_Skill::SpawnSeraphinaImpactVfx(AKWHeroCharacter* Hero, const FVector& Ground, float RadiusCm)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	if (!Events || !Hero)
	{
		return;
	}
	const FLinearColor Gold = KWColors::Hex(TEXT("FBBF24"));
	const FLinearColor SolarWhite = KWColors::Hex(TEXT("FFFBEB"));
	const FLinearColor Emerald = KWColors::Hex(TEXT("34D399"));
	const FLinearColor PrismCyan = KWColors::Hex(TEXT("67E8F9"));

	switch (Slot)
	{
	case EKWSkillSlot::Q:
		// Holy Emission: golden starburst + radiant stun mandala + rising holy pillar
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, Gold, 1.f, RadiusCm, nullptr, 0.75f);
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Ground, FRotator::ZeroRotator, Gold, 1.25f, RadiusCm);
		Events->SpawnVfx(TEXT("NS_Parry"), Ground, FRotator::ZeroRotator, PrismCyan, 1.15f, RadiusCm * 0.7f);
		break;
	case EKWSkillSlot::W:
		// Recovery Field: wide consecrated emerald-gold sanctuary ring + restorative vortex + blessing pillar
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, Emerald, 1.f, RadiusCm, nullptr, 1.85f);
		Events->SpawnVfx(TEXT("NS_CycloneVortex"), Ground, FRotator::ZeroRotator, Gold, 0.95f, RadiusCm);
		Events->SpawnVfx(TEXT("NS_Respawn"), Ground, FRotator::ZeroRotator, SolarWhite, 1.10f, RadiusCm * 0.45f);
		break;
	case EKWSkillSlot::D:
	{
		// Purifier Beam: vertical orbital sky-beam laser plunging straight down from +1700 cm onto target
		const FVector SkyTop = Ground + FVector(0.f, 0.f, 1700.f);
		Events->SpawnVfx(TEXT("NS_GpuLaser"), SkyTop, (Ground - SkyTop).Rotation(), SolarWhite, 2.35f, 0.f, &Ground, 0.78f);
		Events->SpawnVfx(TEXT("NS_Respawn"), Ground, FRotator::ZeroRotator, Gold, 1.35f, RadiusCm * 0.85f);
		Events->SpawnVfx(TEXT("NS_CritImpact"), Ground + FVector(0.f, 0.f, 30.f), FRotator::ZeroRotator, Gold, 1.45f, RadiusCm * 0.55f);
		break;
	}
	case EKWSkillSlot::R:
		// Light In Full Bloom: massive 8.5m golden blossom vortex + sanctuary burst + twin pillars
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, Gold, 1.f, RadiusCm, nullptr, 1.65f);
		Events->SpawnVfx(TEXT("NS_CycloneVortex"), Ground, FRotator::ZeroRotator, KWColors::Hex(TEXT("FDE68A")), 1.15f, RadiusCm);
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Ground, FRotator::ZeroRotator, Gold, 1.65f, RadiusCm);
		Events->SpawnVfx(TEXT("NS_Respawn"), Ground, FRotator::ZeroRotator, SolarWhite, 1.50f, RadiusCm * 0.65f);
		break;
	case EKWSkillSlot::F:
	{
		// Holy Redemption: grand divine ascension sky-pillar + 7.5m golden sanctuary supernova
		const FVector SkyTop = Ground + FVector(0.f, 0.f, 1900.f);
		Events->SpawnVfx(TEXT("NS_GpuLaser"), SkyTop, (Ground - SkyTop).Rotation(), SolarWhite, 2.75f, 0.f, &Ground, 1.05f);
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, Gold, 1.f, RadiusCm, nullptr, 2.10f);
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Ground, FRotator::ZeroRotator, KWColors::Hex(TEXT("FDE68A")), 1.85f, RadiusCm);
		Events->SpawnVfx(TEXT("NS_Respawn"), Ground, FRotator::ZeroRotator, Emerald, 1.45f, RadiusCm * 0.65f);
		break;
	}
	default:
		Events->SpawnVfx(Def.Vfx, Ground, Hero->GetActorRotation(), Def.VfxColor, 1.f, RadiusCm);
		break;
	}
}

void UKWAbility_Skill::TrySeraphinaSynergyReset(AKWHeroCharacter* Hero, int32 EnemiesHit)
{
	if (!Hero || !Def.bSynergyFullReset || Hero->GetClassDef().Id != TEXT("seraphina"))
	{
		return;
	}
	// Synergy Cooldown Reset: hitting 2 to 5+ enemies while having both an AGI and a POW (STR) hero on Seraphina's side resets cooldown by 100%.
	if (EnemiesHit >= 2 && Hero->HasTeamAgiAndPowAllies())
	{
		Hero->StartCooldown(Slot, 0.f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
		{
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator,
				KWColors::Hex(TEXT("FFE27A")), 0.95f, Hero->GetUnitRadius() * 2.6f);
			FKWDamageEvent PopupEv;
			PopupEv.Instigator = Hero;
			PopupEv.Target = Hero;
			PopupEv.Type = EKWDamageType::Heal;
			PopupEv.Slot = Slot;
			PopupEv.Location = Hero->GetPopupLocation() + FVector(0.f, 0.f, 28.f);
			PopupEv.PopupText = NSLOCTEXT("KW", "SeraphinaCdReset", "CD RESET 100%!");
			PopupEv.PopupColor = KWColors::Hex(TEXT("FFE27A"));
			Events->BroadcastDamage(PopupEv);
		}
	}
}

void UKWAbility_Skill::DamageUnit(AKWHeroCharacter* Hero, AKWUnitBase* Target, float Damage, const FVector& Center)
{
	FKWDamageSpec Spec;
	Spec.RawAmount = Damage;
	Spec.Type = Def.DamageType;
	Spec.Slot = Slot;
	Spec.Stun = Def.Stun;
	if (Def.PullStrength > 0.f)
	{
		Spec.PullStrength = Def.PullStrength;
		Spec.PullCenter = Center;
	}
	else if (Def.Knockback > 0.f)
	{
		Spec.Knockback = Def.Knockback;
		Spec.KnockOrigin = Center;
	}
	Spec.ExecuteBonusPct = Def.ExecuteBonusPct;
	Spec.ExecuteHpPct = Def.ExecuteHpPct;
	Spec.ControlledBonusPct = Def.ControlledBonusPct;
	const bool bHeroTarget = Target->IsHero();
	const FKWDamageEvent Ev = UKWCombat::ApplyDamage(Hero, Target, Spec);
	const float Landed = Ev.Amount + Ev.ShieldAbsorbed;
	if (Landed > 0.f)
	{
		++CastEnemiesHit;
		HeroesHit += bHeroTarget ? 1 : 0;
		DamageDealt += Landed * (bHeroTarget ? 1.f : 1.f / 3.f);
		if (Ev.bKilled)
		{
			if (bHeroTarget && Def.KillRefundPct > 0.f && !bCooldownRefunded)
			{
				bCooldownRefunded = true;
				Hero->ReduceCooldown(Slot, Def.KillRefundPct);
			}
		}
		else
		{
			if (Def.SlowPct > 0.f) Target->ApplySlow(Def.SlowPct, Def.SlowSeconds);
			if (Def.DotKind != EKWDotKind::None) Target->ApplyDamageOverTime(Def.DotKind, Damage * Def.DotPct, Def.DotSeconds, Hero, Slot);
			if (Def.MarkHits > 0) Target->ApplyMark(Def.MarkHits, Def.MarkPct, Def.MarkSeconds);
			if (Def.ResistShred > 0.f) Target->ApplyResistShred(Def.ResistShred, Def.ResistShred, Def.ResistShredSeconds);
			Hero->OnPassiveSkillHit(Target, Def, Damage);
		}
	}
	// Apply skill-driven Defense Break stacks (e.g. Brutus D Sunder Cleave: -16% = 4 stacks of -4% Defense Break for 6s)
	if (Def.DefenseBreakPctPerHit > 0.f && Hero->GetClassDef().Id != TEXT("seraphina")
		&& Target && !Target->IsDead() && Target->GetKind() != EKWUnitKind::Structure)
	{
		const int32 Stacks = FMath::Max(1, FMath::RoundToInt(Def.DefenseBreakPctPerHit / 0.04f));
		Target->ApplyDefenseBreak(Stacks, 6.0f);
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
		{
			Events->SpawnVfx(TEXT("NS_CritImpact"), Target->GetActorLocation() + FVector(0.f, 0.f, 30.f),
				FRotator::ZeroRotator, KWColors::Hex(TEXT("F59E0B")), 0.85f, 80.f);
		}
	}
}

float UKWAbility_Skill::ScaleSupport(const AKWHeroCharacter* Hero, float Base) const
{
	return (Base + (CastRank - 1) * FMath::RoundToFloat(Base * 0.22f)) * (1.f + Hero->GetAttributes()->GetSpellAmp()) * (1.f + Hero->GetTotalHealPowerBonus());
}

void UKWAbility_Skill::ResolveHits(AKWHeroCharacter* Hero)
{
	Hero->Heal(ScaleSupport(Hero, Def.HealPerHeroHit) * HeroesHit + Def.HealPctOfDamage * DamageDealt, Hero);
	Hero->OnPassiveSkillResolved(Def, CastEnemiesHit);
}

TArray<AKWHeroCharacter*> UKWAbility_Skill::CollectAllies(AKWHeroCharacter* Hero, EKWAllyScope Scope, float ReachM) const
{
	TArray<AKWHeroCharacter*> Out;
	if (Scope != EKWAllyScope::Lowest)
	{
		Out.Add(Hero);
	}
	if (Scope == EKWAllyScope::Default || Scope == EKWAllyScope::SelfOnly)
	{
		return Out;
	}
	AKWHeroCharacter* Lowest = Scope == EKWAllyScope::Lowest ? Hero : nullptr;
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		for (AKWHeroCharacter* A : Events->GetHeroes())
		{
			if (!A || A == Hero || A->GetTeam() != Hero->GetTeam() || !A->IsTargetable() || Hero->DistanceTo2D(A) > KW_M(ReachM))
			{
				continue;
			}
			if (Scope == EKWAllyScope::SelfAndNearby)
			{
				Out.Add(A);
			}
			else if (!Lowest || A->GetHealthPct() < Lowest->GetHealthPct())
			{
				Lowest = A;
			}
		}
	}
	if (Lowest)
	{
		Out.Add(Lowest);
	}
	return Out;
}

void UKWAbility_Skill::ApplyScopedEffects(AKWHeroCharacter* Hero)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	auto Flare = [&](AKWHeroCharacter* A, const TCHAR* Hex)
	{
		if (Events && A != Hero)
		{
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), A->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(Hex), 0.6f, A->GetUnitRadius() * 2.2f);
		}
	};
	if (Def.HealAmount > 0.f && Def.HealScope != EKWAllyScope::Default)
	{
		const float H = ScaleSupport(Hero, Def.HealAmount);
		for (AKWHeroCharacter* A : CollectAllies(Hero, Def.HealScope, Def.AllyRadius))
		{
			A->Heal(H, Hero);
			Hero->OnPassiveAllyHealed(A, H);
			Flare(A, TEXT("34D399"));
		}
	}
	if (Def.ShieldAmount > 0.f && Def.ShieldScope != EKWAllyScope::Default)
	{
		const float S = ScaleSupport(Hero, Def.ShieldAmount);
		for (AKWHeroCharacter* A : CollectAllies(Hero, Def.ShieldScope, Def.AllyRadius))
		{
			A->AddShield(S, 6.5f);
			Flare(A, TEXT("93C5FD"));
		}
	}
	if (HasRadiusTeamDefense())
	{
		for (AKWHeroCharacter* A : CollectAllies(Hero, EKWAllyScope::SelfAndNearby, Def.AllyRadius))
		{
			A->GrantTeamArmor(Def.TeamDefenseBonus, Def.TeamDefenseDuration);
		}
		if (Events)
		{
			FKWDamageEvent Pop;
			Pop.Instigator = Hero;
			Pop.Target = Hero;
			Pop.Type = EKWDamageType::Heal;
			Pop.Slot = Slot;
			Pop.Location = Hero->GetPopupLocation() + FVector(0.f, 0.f, 18.f);
			Pop.PopupText = FText::FromString(FString::Printf(TEXT("TEAM DEF +%d (%ds)"), FMath::RoundToInt(Def.TeamDefenseBonus), FMath::RoundToInt(Def.TeamDefenseDuration)));
			Pop.PopupColor = KWColors::Hex(TEXT("60A5FA"));
			Events->BroadcastDamage(Pop);
		}
	}
	if (Def.MoveSpeedPct > 0.f)
	{
		for (AKWHeroCharacter* A : CollectAllies(Hero, Def.bMoveSpeedAllies ? EKWAllyScope::SelfAndNearby : EKWAllyScope::SelfOnly, Def.AllyRadius))
		{
			A->GrantMoveSpeed(Def.MoveSpeedPct, Def.MoveSpeedSeconds);
			Flare(A, TEXT("86EFAC"));
		}
	}
	Hero->GrantAttackSpeed(Def.AttackSpeedPct, Def.AttackSpeedSeconds);
	Hero->GrantBurnAmp(Def.BurnAmpPct, Def.BurnAmpSeconds);
	if (Def.ForcedCrits > 0)
	{
		Hero->AddForcedCrits(Def.ForcedCrits);
	}
}

void UKWAbility_Skill::SpawnLayers(AKWHeroCharacter* Hero, const FVector& StartGround, const FVector& ImpactGround, float RadiusCm, bool bTelegraph)
{
	if (!UKWEventsSubsystem::Get(Hero))
	{
		return;
	}
	const EKWSkillShape Shape = Def.Shape;
	for (const FKWSkillVfxLayer& L : Def.VfxLayers)
	{
		if ((L.Anchor == EKWVfxAnchor::Telegraph) != bTelegraph)
		{
			continue;
		}
		const float R = RadiusCm * L.RadiusScale;
		// Runs now, or after L.Delay so a slash lines up with the weapon swing; a Caster layer then follows the hero.
		// the streak of a dash stays; everything else gives way to the skill's Effekseer effect
		const bool bCovered = UKWSkillEffectSubsystem::Find(Hero->GetClassDef().Id, Slot) && !(L.Anchor == EKWVfxAnchor::DashStart && Shape == EKWSkillShape::DashCorridor);
		auto Spawn = [L, R, Shape, StartGround, ImpactGround, bCovered](AKWHeroCharacter* H)
		{
			UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(H);
			if (!Events)
			{
				return;
			}
			const TGuardValue<bool> Covered(Events->bCoveredBySkillEffect, bCovered);
			const FRotator Facing = H->GetActorRotation();
			const FVector Up(0.f, 0.f, L.HeightCm);
			auto Turn = [&L](const FRotator& Base) { return (Base.Quaternion() * L.RotOffset.Quaternion()).Rotator(); };
			switch (L.Anchor)
			{
			case EKWVfxAnchor::Caster:
				Events->SpawnVfx(L.System, H->GetFeetLocation() + Up, Turn(Facing), L.Color, L.Scale, R, nullptr, L.Duration);
				break;
			case EKWVfxAnchor::DashStart:
				Events->SpawnVfx(L.System, StartGround + Up, Turn((ImpactGround - StartGround).Rotation()), L.Color, L.Scale, R, &ImpactGround, L.Duration);
				break;
			case EKWVfxAnchor::Travel:
			case EKWVfxAnchor::SkyBeam:
			{
				const bool bSky = L.Anchor == EKWVfxAnchor::SkyBeam;
				const bool bLaser = L.System == TEXT("NS_GpuLaser");
				const FVector From = bSky ? ImpactGround + FVector(0.f, 0.f, 1700.f) : H->GetWeaponTipLocation();
				// a lane shot stays at weapon height, everything else lands on the ground
				const FVector To = Shape == EKWSkillShape::LineShot ? FVector(ImpactGround.X, ImpactGround.Y, From.Z) : ImpactGround;
				Events->SpawnVfx(L.System, From, (To - From).Rotation(), L.Color, L.Scale, bLaser ? 0.f : 70.f * L.Scale, &To, L.Duration > 0.f ? L.Duration : 0.2f);
				if (!bSky)
				{
					Events->SpawnVfx(TEXT("NS_HitImpact"), From, (To - From).Rotation(), L.Color, 0.65f, 50.f);
				}
				break;
			}
			default:
				Events->SpawnVfx(L.System, ImpactGround + Up, Turn(Facing), L.Color, L.Scale, R, nullptr, L.Duration);
				break;
			}
		};
		if (L.Delay <= 0.f)
		{
			Spawn(Hero);
		}
		else
		{
			TWeakObjectPtr<AKWHeroCharacter> Weak(Hero);
			FTimerHandle Handle;
			Hero->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak, Spawn]()
			{
				if (AKWHeroCharacter* H = Weak.Get())
				{
					Spawn(H);
				}
			}), L.Delay, false);
		}
	}
}

void UKWAbility_Skill::ApplySelfEffects(AKWHeroCharacter* Hero, int32 Rank)
{
	const float Amp = 1.f + Hero->GetAttributes()->GetSpellAmp();
	const float HealPowerMult = 1.f + Hero->GetTotalHealPowerBonus();
	auto Scale = [Rank, Amp](float Base) { return (Base + (Rank - 1) * FMath::RoundToFloat(Base * 0.22f)) * Amp; };
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	ApplyScopedEffects(Hero);
	if (Def.HealAmount > 0.f && Def.HealScope == EKWAllyScope::Default)
	{
		const float H = Scale(Def.HealAmount) * HealPowerMult;
		Hero->Heal(H, Hero);
		if (Events)
		{
			const bool bGlobal = Def.bGlobalHeal;
			const float HealRadius = FMath::Max(KW_M(Def.Radius), KW_M(6.5f));
			if (Hero->GetClassDef().Id == TEXT("seraphina"))
			{
				Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator,
					KWColors::Hex(TEXT("34D399")), 0.65f, Hero->GetUnitRadius() * 2.2f);
			}
			for (AKWUnitBase* U : Events->GetUnits())
			{
				if (U && U != Hero && U->IsHero() && U->GetTeam() == Hero->GetTeam() && U->IsTargetable()
					&& (bGlobal || Hero->DistanceTo2D(U) <= HealRadius))
				{
					U->Heal(H * (bGlobal ? 0.85f : 0.72f), Hero);
					if (bGlobal)
					{
						Events->SpawnVfx(TEXT("NS_PowerEnhancement"), U->GetFeetLocation(), FRotator::ZeroRotator,
							KWColors::Hex(TEXT("34D399")), 0.68f, U->GetUnitRadius() * 2.2f);
					}
				}
			}
		}
	}
	if (Def.TeamDefenseBonus > 0.f && Def.TeamDefenseDuration > 0.f && !HasRadiusTeamDefense())
	{
		Hero->GrantDivineDefense(Def.TeamDefenseBonus, Def.TeamDefenseDuration);
		if (Events)
		{
			for (AKWHeroCharacter* Ally : Events->GetHeroes())
			{
				if (Ally && Ally != Hero && Ally->GetTeam() == Hero->GetTeam() && Ally->IsTargetable())
				{
					Ally->GrantDivineDefense(Def.TeamDefenseBonus, Def.TeamDefenseDuration);
				}
			}
			FKWDamageEvent DefEv;
			DefEv.Instigator = Hero;
			DefEv.Target = Hero;
			DefEv.Type = EKWDamageType::Heal;
			DefEv.Slot = Slot;
			DefEv.Location = Hero->GetPopupLocation() + FVector(0.f, 0.f, 18.f);
			DefEv.PopupText = NSLOCTEXT("KW", "TeamDef9999", "TEAM DEF +9999 (3s)!");
			DefEv.PopupColor = KWColors::Hex(TEXT("FBBF24"));
			Events->BroadcastDamage(DefEv);
		}
	}
	if (Def.ShieldAmount > 0.f && Def.ShieldScope == EKWAllyScope::Default)
	{
		Hero->AddShield(Scale(Def.ShieldAmount) * HealPowerMult, 6.5f);
	}
	if (Def.bGrantsOverdrive)
	{
		Hero->GrantOverdrive(5.5f);
	}
	if (Def.AwakeningDuration > 0.f)
	{
		Hero->Awaken(Def.AwakeningDuration);
		Hero->AddLimitBreak(Def.LimitBreakBonusPct * 100.f);
	}
}

void UKWAbility_Skill::ExecuteCircle(AKWHeroCharacter* Hero, const FVector& Center, bool bSelf)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	if (!Events)
	{
		return;
	}
	const float RadiusCm = KW_M(FMath::Max(3.f, Def.Radius));
	TArray<AKWUnitBase*, TInlineAllocator<32>> Hits;
	if (Def.VfxLayers.IsEmpty() || Def.BaseDamage > 0.f)
	{
		TArray<AKWUnitBase*> Tmp;
		Events->QueryEnemies(Hero->GetTeam(), Center, RadiusCm, Tmp, true);
		Hits.Append(Tmp);
	}
	const float Damage = ComputeDamage(Hero, CastRank);
	for (AKWUnitBase* U : Hits)
	{
		DamageUnit(Hero, U, Damage, Center);
	}
	ResolveHits(Hero);
	const FVector Ground = Center - FVector(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (Def.VfxLayers.Num() > 0)
	{
		SpawnLayers(Hero, Hero->GetFeetLocation(), bSelf ? Hero->GetFeetLocation() : Ground, RadiusCm, false);
		return;
	}
	const TGuardValue<bool> Covered(Events->bCoveredBySkillEffect, UKWSkillEffectSubsystem::Find(Hero->GetClassDef().Id, Slot) != nullptr);
	static const FName MeteorName(TEXT("NS_MeteorCrash"));
	static const FName ProjectileName(TEXT("NS_BasicProjectile"));
	if (Hero->GetClassDef().Id == TEXT("seraphina"))
	{
		SpawnSeraphinaImpactVfx(Hero, bSelf ? Hero->GetFeetLocation() : Ground, RadiusCm);
		TrySeraphinaSynergyReset(Hero, Hits.Num());
		return;
	}
	if (Hero->GetClassDef().Id == TEXT("titan"))
	{
		const FVector Anchor = bSelf ? Hero->GetFeetLocation() : Ground;
		Events->SpawnVfx(Def.Vfx, Anchor, Hero->GetActorRotation(), Def.VfxColor, (Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F) ? 1.35f : 1.05f, RadiusCm);
		if (Slot == EKWSkillSlot::E)
		{
			Events->SpawnVfx(TEXT("NS_Parry"), Anchor, Hero->GetActorRotation(), KWColors::Hex(TEXT("10B981")), 1.25f, RadiusCm * 0.85f);
		}
		else if (Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F)
		{
			Events->SpawnVfx(TEXT("NS_GroundSmash"), Anchor, FRotator::ZeroRotator, KWColors::Hex(TEXT("F59E0B")), 1.35f, RadiusCm);
		}
		return;
	}
	if (Hero->GetClassDef().Id == TEXT("brutus"))
	{
		const FVector Anchor = bSelf ? Hero->GetFeetLocation() : Ground;
		Events->SpawnVfx(Def.Vfx, Anchor, Hero->GetActorRotation(), Def.VfxColor, (Slot == EKWSkillSlot::R || Slot == EKWSkillSlot::F) ? 1.35f : 1.1f, RadiusCm);
		if (Slot == EKWSkillSlot::R)
		{
			Events->SpawnVfx(TEXT("NS_GroundSmash"), Anchor, FRotator::ZeroRotator, KWColors::Hex(TEXT("FF2E63")), 1.35f, RadiusCm);
		}
		else if (Slot == EKWSkillSlot::F)
		{
			Events->SpawnVfx(TEXT("NS_BrutusCrimsonCleave"), Anchor, Hero->GetActorRotation(), KWColors::Hex(TEXT("F59E0B")), 1.35f, RadiusCm);
		}
		return;
	}
	if (bSelf && Slot == EKWSkillSlot::F && Def.Vfx.ToString().EndsWith(TEXT("_Loop")))
	{
		// Awakening aura loops are attached by AKWHeroCharacter::Awaken; the cast itself gets a ground burst.
		Events->SpawnVfx(TEXT("NS_GroundSmash"), Ground, FRotator::ZeroRotator, Def.VfxColor, 1.2f, RadiusCm);
	}
	else if (bSelf)
	{
		// One-shot systems are spawned at the feet (auto-release pool) rather than attached (attached = manual release).
		Events->SpawnVfx(Def.Vfx, Hero->GetFeetLocation(), Hero->GetActorRotation(), Def.VfxColor, 1.f, RadiusCm);
		if (Def.Vfx != TEXT("NS_GroundSmash") && Hits.Num() > 0)
		{
			Events->SpawnVfx(TEXT("NS_GroundSmash"), Hero->GetFeetLocation(), FRotator::ZeroRotator, Def.VfxColor, 0.8f, RadiusCm);
		}
	}
	else if (Def.Vfx == ProjectileName)
	{
		// projectile_barrage: a volley from the gun muzzle / caster to the target circle + an impact burst there.
		const FVector From = Hero->IsGunHero() ? Hero->GetWeaponTipLocation() : (Hero->GetActorLocation() + Hero->GetActorForwardVector() * 60.f);
		if (Hero->IsGunHero())
		{
			Events->SpawnVfx(TEXT("NS_HitImpact"), From, (Ground - From).Rotation(), Def.VfxColor, 0.7f, 55.f);
		}
		Events->SpawnVfx(ProjectileName, From, (Ground - From).Rotation(), Def.VfxColor, 1.4f, RadiusCm * 0.3f, &Ground, 0.22f);
		Events->SpawnVfx(TEXT("NS_GroundSmash"), Ground, FRotator::ZeroRotator, Def.VfxColor, 0.8f, RadiusCm);
	}
	else if (Def.Shape != EKWSkillShape::SkyStrike || Def.Vfx != MeteorName) // NS_MeteorCrash is spawned at cast time (it falls for 0.36 s by itself)
	{
		if (Hero->IsGunHero() && !bSelf)
		{
			const FVector From = Hero->GetWeaponTipLocation();
			Events->SpawnVfx(TEXT("NS_HitImpact"), From, (Ground - From).Rotation(), Def.VfxColor, 0.65f, 55.f);
			Events->SpawnVfx(ProjectileName, From, (Ground - From).Rotation(), Def.VfxColor, 1.25f, 70.f, &Ground, 0.18f);
		}
		Events->SpawnVfx(Def.Vfx, Ground, Hero->GetActorRotation(), Def.VfxColor, 1.f, RadiusCm);
	}
}

void UKWAbility_Skill::ExecuteCorridor(AKWHeroCharacter* Hero)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	if (!Events)
	{
		return;
	}
	FVector Dir = (CastTarget - CastOrigin).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = Hero->GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Start = Hero->GetActorLocation();
	const float Len = KW_M(Def.DashDist);
	const float RadiusCm = KW_M(Def.Radius);
	if (Def.MoveMode == EKWSkillMove::DashBack)
	{
		// hits around the start, then leaves it
		if (Def.BaseDamage > 0.f)
		{
			TArray<AKWUnitBase*> Around;
			Events->QueryEnemies(Hero->GetTeam(), Start, RadiusCm, Around, true);
			const float Damage = ComputeDamage(Hero, CastRank);
			for (AKWUnitBase* U : Around)
			{
				DamageUnit(Hero, U, Damage, Start);
			}
		}
		ResolveHits(Hero);
		const FVector FeetOffset(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		SpawnLayers(Hero, Start - FeetOffset, Start - Dir * Len - FeetOffset, RadiusCm, false);
		Hero->StartForcedMove(-Dir * Len, 0.2f, true, true);
		return;
	}
	FVector End = Start + Dir * Len;
	if (Def.MoveMode == EKWSkillMove::Blink && Hero->BlinkTo(End, Len, false))
	{
		End = Hero->GetActorLocation();
	}
	else
	{
		Hero->StartForcedMove(Dir * Len, 0.16f, true);
	}

	TArray<AKWUnitBase*> Near;
	if (Def.VfxLayers.IsEmpty() || Def.BaseDamage > 0.f)
	Events->QueryEnemies(Hero->GetTeam(), Start, Len + KW_M(3.2f) + RadiusCm, Near, true);
	const float Damage = ComputeDamage(Hero, CastRank);
	int32 InCorridor = 0;
	for (AKWUnitBase* U : Near)
	{
		const FVector Rel = (U->GetActorLocation() - Start) * FVector(1, 1, 0);
		const float T = FVector::DotProduct(Rel, Dir);
		const float Perp = (Rel - Dir * T).Size();
		const bool bInCorridor = T >= -KW_M(0.8f) && T <= Len + KW_M(3.2f) && Perp <= RadiusCm * 0.78f + U->GetUnitRadius();
		const bool bAtEnd = FVector::Dist2D(U->GetActorLocation(), End) <= RadiusCm + U->GetUnitRadius();
		if (bInCorridor || bAtEnd)
		{
			++InCorridor;
			DamageUnit(Hero, U, Damage, Start);
		}
	}
	// NS_FistFlurry: origin = dash start at ground level, User.Target = dash end (ground).
	const FVector Feet(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector EndGround = End - Feet;
	ResolveHits(Hero);
	if (Def.VfxLayers.Num() > 0)
	{
		SpawnLayers(Hero, Start - Feet, EndGround, RadiusCm, false);
		return;
	}
	Events->SpawnVfx(Def.Vfx, Start - Feet, Dir.Rotation(), Def.VfxColor, 1.f, RadiusCm, &EndGround);
	if (Hero->GetClassDef().Id == TEXT("brutus"))
	{
		Events->SpawnVfx(TEXT("NS_BrutusCrimsonCleave"), EndGround, Dir.Rotation(), KWColors::Hex(TEXT("FF2E63")), 1.15f, RadiusCm);
	}
	else if (Hero->GetClassDef().Id == TEXT("titan"))
	{
		Events->SpawnVfx(TEXT("NS_TitanSeismicSlam"), EndGround, Dir.Rotation(), KWColors::Hex(TEXT("F59E0B")), 0.85f, RadiusCm);
	}
	if (Hero->GetClassDef().Id == TEXT("seraphina"))
	{
		Events->SpawnVfx(TEXT("NS_FlashStep"), Start - Feet, Dir.Rotation(), KWColors::Hex(TEXT("FDE68A")), 1.1f, RadiusCm * 0.75f, &EndGround);
		Events->SpawnVfx(TEXT("NS_Parry"), EndGround, Dir.Rotation(), KWColors::Hex(TEXT("67E8F9")), 1.15f, RadiusCm * 0.8f);
		TrySeraphinaSynergyReset(Hero, InCorridor);
	}
}

void UKWAbility_Skill::ExecuteLine(AKWHeroCharacter* Hero)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	if (!Events)
	{
		return;
	}
	FVector Dir = (CastTarget - CastOrigin).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = Hero->GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Start = Hero->GetActorLocation();
	const float Len = KW_M(Def.Range);
	const float HalfWidth = KW_M(Def.Radius);
	TArray<AKWUnitBase*> Near;
	Events->QueryEnemies(Hero->GetTeam(), Start, Len, Near, true);
	const float Damage = ComputeDamage(Hero, CastRank);
	for (AKWUnitBase* U : Near)
	{
		const FVector Rel = (U->GetActorLocation() - Start) * FVector(1, 1, 0);
		const float T = FVector::DotProduct(Rel, Dir);
		if (T >= -U->GetUnitRadius() && T <= Len + U->GetUnitRadius() && (Rel - Dir * T).Size() <= HalfWidth + U->GetUnitRadius())
		{
			DamageUnit(Hero, U, Damage, Start);
		}
	}
	ResolveHits(Hero);
	const FVector Feet(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	SpawnLayers(Hero, Start - Feet, Start + Dir * Len - Feet, HalfWidth, false);
}

void UKWAbility_Skill::ExecuteSkyImpact()
{
	AKWHeroCharacter* Hero = GetHero();
	if (!Hero || Hero->IsDead())
	{
		FinishNow();
		return;
	}
	ExecuteCircle(Hero, CastTarget, false);
	FinishAfter(0.15f);
}

namespace
{
	constexpr float MagnetTick = 0.1f;
	constexpr float MagnetSpeedMps = 11.f;		// 14 m in under 1.3 s
	constexpr float MagnetHoldM = 1.7f;			// enemies stop at arm's length
	const FName MagnetSlamMontage(TEXT("AM_Kachi_TitanQuake"));
	constexpr float MagnetSlamLead = 0.32f;		// the slam montage's Hit (0.38 s at rate 1.2) lands with the damage
}

void UKWAbility_Skill::BeginMagnet(AKWHeroCharacter* Hero)
{
	MagnetTicks = 0;
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		const FVector Ground = Hero->GetFeetLocation();
		Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, KWColors::Hex(TEXT("10B981")), 1.f, KW_M(Def.Radius), nullptr, Def.MagnetSeconds);
		Events->SpawnVfx(TEXT("NS_CycloneVortex"), Ground, FRotator::ZeroRotator, KWColors::Hex(TEXT("10B981")), 1.2f, KW_M(Def.MagnetBurstRadius));
	}
	GetWorld()->GetTimerManager().SetTimer(ExtraTimer, FTimerDelegate::CreateUObject(this, &UKWAbility_Skill::TickMagnet), MagnetTick, true, 0.01f);
	FinishAfter(Def.MagnetSeconds + 0.35f);
}

void UKWAbility_Skill::TickMagnet()
{
	AKWHeroCharacter* Hero = GetHero();
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	if (!Hero || Hero->IsDead() || !Events)
	{
		FinishNow();
		return;
	}
	const FVector Center = Hero->GetActorLocation();
	const int32 Tick = MagnetTicks++;
	const int32 LastTick = FMath::RoundToInt(Def.MagnetSeconds / MagnetTick);
	if (Tick >= LastTick)
	{
		GetWorld()->GetTimerManager().ClearTimer(ExtraTimer);
		// the slam is an ordinary self circle with the small radius; the enemies are already here, so nothing is pulled again
		const FKWSkillDef Full = Def;
		Def.Radius = Full.MagnetBurstRadius;
		Def.PullStrength = 0.f;
		ExecuteCircle(Hero, Center, true);
		Def = Full;
		return;
	}
	if (Tick == FMath::RoundToInt((Def.MagnetSeconds - MagnetSlamLead) / MagnetTick))
	{
		if (UAnimMontage* M = Events->GetMontage(KachiMontages, MagnetSlamMontage, Hero->GetClassDef().Id))
		{
			Hero->PlayUnitMontage(M, 1.2f);
		}
	}
	TArray<AKWUnitBase*> Enemies;
	Events->QueryEnemies(Hero->GetTeam(), Center, KW_M(Def.Radius), Enemies, true);
	for (AKWUnitBase* U : Enemies)
	{
		const EKWUnitKind Kind = U->GetKind();
		const UAbilitySystemComponent* TargetAsc = U->GetAbilitySystemComponent();
		if ((Kind != EKWUnitKind::Hero && Kind != EKWUnitKind::Minion && Kind != EKWUnitKind::Neutral)
			|| (TargetAsc && TargetAsc->HasMatchingGameplayTag(KWTags::Buff_Unstoppable)))
		{
			continue;
		}
		const FVector To = (Center - U->GetActorLocation()) * FVector(1, 1, 0);
		// one steady speed for everybody; each move outlasts the tick, so nothing is lost on long frames
		const float Left = To.Size() - KW_M(MagnetHoldM);
		if (Left > 5.f)
		{
			const float Time = FMath::Min(MagnetTick * 3.f, Left / KW_M(MagnetSpeedMps));
			U->StartForcedMove(To.GetSafeNormal() * KW_M(MagnetSpeedMps) * Time, Time);
		}
		if (Tick % 4 == 0 && Kind == EKWUnitKind::Hero)
		{
			const FVector From = U->GetActorLocation();
			Events->SpawnVfx(TEXT("NS_BasicProjectile"), From, To.Rotation(), KWColors::Hex(TEXT("F59E0B")), 1.1f, 60.f, &Center, 0.3f);
		}
	}
}

void UKWAbility_Skill::OnHit(AKWHeroCharacter* Hero)
{
	switch (Def.Shape)
	{
	case EKWSkillShape::DashCorridor:
		ExecuteCorridor(Hero);
		break;
	case EKWSkillShape::LineShot:
		ExecuteLine(Hero);
		break;
	case EKWSkillShape::GroundCircle:
		if (Def.DashDist > 0.f)
		{
			const FVector To = (CastTarget - Hero->GetActorLocation()) * FVector(1, 1, 0);
			const float Dist = FMath::Min(KW_M(Def.DashDist), To.Size() - KW_M(1.5f));
			if (Dist > 50.f)
			{
				Hero->StartForcedMove(To.GetSafeNormal() * Dist, 0.18f, true);
			}
		}
		ExecuteCircle(Hero, CastTarget, false);
		break;
	case EKWSkillShape::SelfCircle:
		if (Def.MagnetSeconds > 0.f)
		{
			BeginMagnet(Hero);
			break;
		}
		ExecuteCircle(Hero, Hero->GetActorLocation(), true);
		break;
	case EKWSkillShape::SkyStrike:
	{
		// Leap toward the target; impact lands 0.36 s later at the target point.
		const FVector To = (CastTarget - Hero->GetActorLocation()) * FVector(1, 1, 0);
		const float Dist = FMath::Min(KW_M(Def.DashDist), To.Size() - KW_M(2.f));
		if (Dist > 50.f)
		{
			Hero->StartForcedMove(To.GetSafeNormal() * Dist, 0.36f, true);
		}
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
		{
			const FVector Ground = CastTarget - FVector(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			Events->SpawnVfx(TEXT("NS_BossTelegraph_Circle"), Ground, FRotator::ZeroRotator, Def.VfxColor, 1.f, KW_M(Def.Radius), nullptr, 0.36f);
			if (Def.VfxLayers.Num() > 0)
			{
				SpawnLayers(Hero, Hero->GetFeetLocation(), Ground, KW_M(FMath::Max(3.f, Def.Radius)), true);
			}
			else if (Def.Vfx == TEXT("NS_MeteorCrash"))
			{
				const TGuardValue<bool> Covered(Events->bCoveredBySkillEffect, UKWSkillEffectSubsystem::Find(Hero->GetClassDef().Id, Slot) != nullptr);
				Events->SpawnVfx(Def.Vfx, Ground, Hero->GetActorRotation(), Def.VfxColor, 1.f, KW_M(Def.Radius));
			}
		}
		GetWorld()->GetTimerManager().SetTimer(ExtraTimer, FTimerDelegate::CreateUObject(this, &UKWAbility_Skill::ExecuteSkyImpact), 0.36f, false);
		FinishAfter(0.6f);
		break;
	}
	}
	ApplySelfEffects(Hero, CastRank);
}

// =====================================================================================================================
// Universal abilities
// =====================================================================================================================

UKWAbility_FlashStep::UKWAbility_FlashStep()
{
	Slot = EKWSkillSlot::FlashStep;
	FGameplayTagContainer Tags;
	Tags.AddTag(KWTags::Ability_Universal);
	SetAssetTags(Tags);
	CancelAbilitiesWithTag.AddTag(KWTags::Ability_Basic);
}

bool UKWAbility_FlashStep::BeginAction(AKWHeroCharacter* Hero)
{
	const FVector From = Hero->GetActorLocation();
	FVector Dir = (Hero->PendingTargetLocation - From) * FVector(1, 1, 0);
	const float CursorDist = Dir.Size();
	Dir = CursorDist > 10.f ? Dir / CursorDist : Hero->GetActorForwardVector().GetSafeNormal2D();
	// Old game: always the full 6.2 m in the cursor direction (walls / blockers still stop it in ResolveGroundedBlinkDest).
	FVector Dest;
	if (!Hero->ResolveGroundedBlinkDest(From + Dir * KW_M(6.2f), Dest))
	{
		Hero->StartCooldown(Slot, 0.f);   // CommitAbility already started the cooldown; refund it when nothing happens
		return false;   // never teleport to an unchecked point (inside a wall or onto a hidden blocker top)
	}
	Hero->CancelRecall();
	Hero->CancelScoreChannel(false);
	Hero->ClearForcedMove();
	Hero->SkillAnimLockUntil = 0.0;
	if (AController* C = Hero->GetController()) { C->StopMovement(); }
	// Old game: Flash Step drops the move order but keeps chasing an attack target.
	if (AKWHeroAIController* HC = Hero->GetHeroController()) { HC->ClearMoveOrder(); }
	Hero->FaceLocation(Dest);
	Hero->TeleportTo(Dest, Hero->GetActorRotation(), false, false);
	Hero->GroundMovementAfterTeleport();
	Hero->SetIFrames(0.20f);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		const FVector Feet(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FVector End = Hero->GetActorLocation() - Feet;
		Events->SpawnVfx(TEXT("NS_FlashStep"), From - Feet, Dir.Rotation(), KWColors::Hex(TEXT("00E5FF")), 1.f, Hero->GetUnitRadius() * 2.f, &End);
		if (UAnimMontage* M = Events->GetMontage(KachiMontages, TEXT("AM_Kachi_FlashStep"), Hero->GetClassDef().Id))
		{
			Hero->PlayUnitMontage(M);
		}
		else
		{
			Hero->PlayFallbackAnim(AnimDash, 1.4f);
		}
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(Hero))
	{
		Audio->PlaySkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::FlashStep, From, false);
	}
	if (UWorld* W = Hero->GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastSkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::FlashStep, From, false);
			}
		}
	}
	FinishAfter(0.14f);
	return true;
}

UKWAbility_Guard::UKWAbility_Guard()
{
	Slot = EKWSkillSlot::Guard;
	FGameplayTagContainer Tags;
	Tags.AddTag(KWTags::Ability_Universal);
	SetAssetTags(Tags);
	CancelAbilitiesWithTag.AddTag(KWTags::Ability_Basic);
}

bool UKWAbility_Guard::BeginAction(AKWHeroCharacter* Hero)
{
	Hero->BeginGuard();
	Hero->SkillAnimLockUntil = 0.0;
	// Old game: guarding stops the walk and drops the move order (an attack order is kept).
	if (AKWHeroAIController* HC = Hero->GetHeroController()) { HC->ClearMoveOrder(); }
	if (AController* C = Hero->GetController()) { C->StopMovement(); }
	Hero->ClearDirectMove();
	Hero->GetCharacterMovement()->StopMovementImmediately();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		if (UAnimMontage* M = Events->GetMontage(KachiMontages, TEXT("AM_Kachi_Parry"), Hero->GetClassDef().Id))
		{
			Hero->PlayUnitMontage(M);
		}
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(Hero))
	{
		Audio->PlaySkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::Guard, Hero->GetActorLocation(), false);
	}
	if (UWorld* W = Hero->GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastSkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::Guard, Hero->GetActorLocation(), false);
			}
		}
	}
	FinishAfter(0.6f);
	return true;
}

UKWAbility_Recall::UKWAbility_Recall()
{
	Slot = EKWSkillSlot::Recall;
	FGameplayTagContainer Tags;
	Tags.AddTag(KWTags::Ability_Universal);
	SetAssetTags(Tags);
}

bool UKWAbility_Recall::BeginAction(AKWHeroCharacter* Hero)
{
	Hero->BeginRecall(4.0f);
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(Hero))
	{
		Audio->PlaySkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::Recall, Hero->GetActorLocation(), false);
	}
	if (UWorld* W = Hero->GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastSkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::Recall, Hero->GetActorLocation(), false);
			}
		}
	}
	FinishAfter(0.05f);
	return true;
}

UKWAbility_LimitBurst::UKWAbility_LimitBurst()
{
	Slot = EKWSkillSlot::LimitBurst;
	FGameplayTagContainer Tags;
	Tags.AddTag(KWTags::Ability_Universal);
	SetAssetTags(Tags);
	ActivationBlockedTags.RemoveTag(KWTags::State_Stunned); // Limit Burst cleanses
}

bool UKWAbility_LimitBurst::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const AKWHeroCharacter* Hero = HeroFromInfo(ActorInfo);
	return Hero && Hero->GetLimitBreak() >= 100.f && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UKWAbility_LimitBurst::BeginAction(AKWHeroCharacter* Hero)
{
	Hero->AddLimitBreak(-100.f);
	Hero->StartLimitBreak(10.f);
	Hero->Awaken(FMath::Max(14.f, Hero->GetAwakeningRemaining()), 0.25f * 1.25f);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Hero->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("00E5FF")), 1.6f, Hero->GetUnitRadius() * 3.f);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(Hero))
	{
		Audio->PlaySkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::LimitBurst, Hero->GetActorLocation(), true);
	}
	if (UWorld* W = Hero->GetWorld())
	{
		if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastSkillAudio(Hero->GetClassDef().Id, EKWSkillSlot::LimitBurst, Hero->GetActorLocation(), true);
			}
		}
	}
	FinishAfter(0.02f);
	const FVector Loc = Hero->PendingTargetLocation;
	AKWUnitBase* Unit = Hero->PendingTargetUnit.Get();
	if (Hero->GetSkillRank(EKWSkillSlot::F) > 0 && Hero->GetCooldownRemaining(EKWSkillSlot::F) <= 0.f)
	{
		TWeakObjectPtr<AKWHeroCharacter> WeakHero = Hero;
		TWeakObjectPtr<AKWUnitBase> WeakUnit = Unit;
		FTimerHandle H;
		Hero->GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([WeakHero, WeakUnit, Loc]()
		{
			if (AKWHeroCharacter* HH = WeakHero.Get())
			{
				HH->CastSlot(EKWSkillSlot::F, Loc, WeakUnit.Get());
			}
		}), 0.05f, false);
	}
	return true;
}
