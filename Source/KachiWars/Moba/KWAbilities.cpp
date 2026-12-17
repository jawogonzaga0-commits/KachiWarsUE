#include "KWAbilities.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWAudioSubsystem.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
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
	UAnimMontage* M = Events ? Events->GetMontage(KachiMontages, MontageName) : nullptr;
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
	GetWorld()->GetTimerManager().SetTimer(HitTimer, FTimerDelegate::CreateUObject(this, &UKWGameplayAbility::TriggerHit), FMath::Max(0.01f, Delay), false);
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
	bKick = !bRanged && !bTitan && !bBrutus && HeroId != TEXT("aegis") && (Combo % 2 == 1);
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
	const FName BasicMontage = bGun ? FName(TEXT("AM_Kachi_GunAttack")) : (ClassBasic ? *ClassBasic : FName(TEXT("AM_Kachi_BasicAttack")));
	// v1.3.8 basic attack feel: play the full A1/A2/A3 attack montage cleanly without MoveCancel cutting swings off mid-animation.
	PlayAction(Hero, BasicMontage, Sections[Combo % 3],
		bKick ? AnimAttack2 : AnimAttack1, Rate * (bGun ? 1.15f : 1.25f));
	return true;
}

void UKWAbility_BasicAttack::OnHit(AKWHeroCharacter* Hero)
{
	AKWUnitBase* T = Target.Get();
	if (!T || !T->IsTargetable() || Hero->EdgeDistanceTo(T) > Hero->GetAttackRangeCm() + 160.f)
	{
		return;
	}
	FKWDamageSpec Spec;
	Spec.RawAmount = Hero->GetAttributes()->GetAttackDamage() * FMath::FRandRange(0.95f, 1.05f) * (bKick ? 1.08f : 1.f);
	Spec.Type = T->GetKind() == EKWUnitKind::Structure ? EKWDamageType::Siege : EKWDamageType::Physical;
	Spec.bBasicAttack = true;
	Spec.Slot = EKWSkillSlot::Basic;
	if (Hero->GetAttackRangeCm() >= 600.f)
	{
		UKWProjectilePool::Fire(Hero, T, Spec, Hero->GetClassDef().Color);
		if (Hero->IsGunHero() || Hero->GetClassDef().Id == TEXT("seraphina"))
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
	const float RawSkill = (Def.BaseDamage + (Rank - 1) * Def.DamagePerRank) * Hero->GetSkillDamageScale();
	const float Base = RawSkill + Hero->GetAttributes()->GetAttackDamage() * 0.45f;
	const float Amp = 1.f + FMath::Max(0.f, Hero->GetAttributes()->GetSpellAmp());
	return Base * Amp;
}

bool UKWAbility_Skill::BeginAction(AKWHeroCharacter* Hero)
{
	Def = Hero->GetSkillDef(Slot);
	CastRank = FMath::Max(1, Hero->GetSkillRank(Slot));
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
	if (Hero->IsGunHero())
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
	// Match v1.3.8: play each character's full skill montage (Q/W/E/D/R/F & GunSkill/GunUlt) without MoveLock cutting off follow-through.
	PlayAction(Hero, MontageToPlay, MontageSection, FallbackForArchetype(Def.AnimArchetype), MontageRate);
	Hero->SkillAnimLockUntil = 0.0;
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
	UKWCombat::ApplyDamage(Hero, Target, Spec);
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

void UKWAbility_Skill::ApplySelfEffects(AKWHeroCharacter* Hero, int32 Rank)
{
	const float Amp = 1.f + Hero->GetAttributes()->GetSpellAmp();
	const float HealPowerMult = 1.f + Hero->GetTotalHealPowerBonus();
	auto Scale = [Rank, Amp](float Base) { return (Base + (Rank - 1) * FMath::RoundToFloat(Base * 0.22f)) * Amp; };
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero);
	if (Def.HealAmount > 0.f)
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
	if (Def.TeamDefenseBonus > 0.f && Def.TeamDefenseDuration > 0.f)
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
	if (Def.ShieldAmount > 0.f)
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
	const FVector Ground = Center - FVector(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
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
	const FVector End = Start + Dir * Len;
	const float RadiusCm = KW_M(Def.Radius);
	Hero->StartForcedMove(Dir * Len, 0.16f, true);

	TArray<AKWUnitBase*> Near;
	Events->QueryEnemies(Hero->GetTeam(), Start, Len + KW_M(3.2f) + RadiusCm, Near, true);
	const float Damage = ComputeDamage(Hero, CastRank);
	int32 EnemiesHit = 0;
	for (AKWUnitBase* U : Near)
	{
		const FVector Rel = (U->GetActorLocation() - Start) * FVector(1, 1, 0);
		const float T = FVector::DotProduct(Rel, Dir);
		const float Perp = (Rel - Dir * T).Size();
		const bool bInCorridor = T >= -KW_M(0.8f) && T <= Len + KW_M(3.2f) && Perp <= RadiusCm * 0.78f + U->GetUnitRadius();
		const bool bAtEnd = FVector::Dist2D(U->GetActorLocation(), End) <= RadiusCm + U->GetUnitRadius();
		if (bInCorridor || bAtEnd)
		{
			++EnemiesHit;
			DamageUnit(Hero, U, Damage, Start);
		}
	}
	// NS_FistFlurry: origin = dash start at ground level, User.Target = dash end (ground).
	const FVector Feet(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector EndGround = End - Feet;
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
		TrySeraphinaSynergyReset(Hero, EnemiesHit);
	}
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

void UKWAbility_Skill::OnHit(AKWHeroCharacter* Hero)
{
	switch (Def.Shape)
	{
	case EKWSkillShape::DashCorridor:
		ExecuteCorridor(Hero);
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
			if (Def.Vfx == TEXT("NS_MeteorCrash"))
			{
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
		if (UAnimMontage* M = Events->GetMontage(KachiMontages, TEXT("AM_Kachi_FlashStep")))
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
		if (UAnimMontage* M = Events->GetMontage(KachiMontages, TEXT("AM_Kachi_Parry")))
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
