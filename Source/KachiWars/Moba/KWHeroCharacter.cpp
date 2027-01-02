#include "KWHeroCharacter.h"
#include "Moba/Equipment/KWPortedBodies.h"
#include "KachiWars.h"
#include "KWAbilities.h"
#include "KWArenaDirector.h"
#include "KWAttributeSet.h"
#include "KWAudioSubsystem.h"
#include "KWBossDropItem.h"
#include "KWCombat.h"
#include "KWDefenseTower.h"
#include "KWEnergyOrb.h"
#include "KWEventsSubsystem.h"
#include "KWFogOfWar.h"
#include "KWGameplayTags.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWGoalZone.h"
#include "KWHeroAIController.h"
#include "KWHeroData.h"
#include "KWNewHeroes.h"
#include "KWItemComponent.h"
#include "KWPlayerController.h"
#include "Moba/Equipment/KWClassEquipmentComponent.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Moba/Equipment/KWGripMeshComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NavigationSystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const TCHAR* KachiMontageFolder = TEXT("/Game/KachiWars/Characters/Kachi/Montages");

	void ConfigureHeroClassRing(UStaticMeshComponent* Ring, TObjectPtr<UMaterialInstanceDynamic>& RingMid, float Half, float OuterRadiusCm, const FLinearColor& ClassColor, bool bHoloMesh)
	{
		if (!Ring)
		{
			return;
		}
		const float R = OuterRadiusCm * 0.74f;
		Ring->SetRelativeLocation(FVector(0.f, 0.f, -Half + 4.5f));
		if (bHoloMesh)
		{
			Ring->SetRelativeScale3D(FVector(R / 100.f, R / 100.f, 1.f));
		}
		else
		{
			Ring->SetRelativeScale3D(FVector(R / 50.f, R / 50.f, 0.012f));
		}
		if (!RingMid)
		{
			UMaterialInterface* RingMat = nullptr;
			if (bHoloMesh)
			{
				const FString HoloPath(TEXT("/Game/KachiWars/Environment/Materials/M_KW_Holo.M_KW_Holo"));
				if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(HoloPath)))
				{
					RingMat = LoadObject<UMaterialInterface>(nullptr, *HoloPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
				}
			}
			if (!RingMat)
			{
				RingMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
			}
			if (RingMat)
			{
				RingMid = Ring->CreateDynamicMaterialInstance(0, RingMat);
			}
		}
		if (RingMid)
		{
			if (bHoloMesh)
			{
				RingMid->SetVectorParameterValue(TEXT("Color"), ClassColor);
				RingMid->SetScalarParameterValue(TEXT("Opacity"), 0.45f);
				RingMid->SetScalarParameterValue(TEXT("Intensity"), 1.55f);
				RingMid->SetScalarParameterValue(TEXT("ScanAmount"), 0.f);
				RingMid->SetScalarParameterValue(TEXT("FresnelAmount"), 0.f);
				RingMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.08f);
				RingMid->SetScalarParameterValue(TEXT("PulseSpeed"), 2.0f);
			}
			else
			{
				RingMid->SetVectorParameterValue(TEXT("Color"), ClassColor * 1.15f);
			}
		}
	}

	void PreloadKachiMontages(const UObject* WorldContext, bool bGunHero)
	{
		UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(WorldContext);
		if (!Events)
		{
			return;
		}
		static const FName CommonMontages[] = {
			TEXT("AM_Kachi_BasicAttack"),
			TEXT("AM_Kachi_Q"),
			TEXT("AM_Kachi_W"),
			TEXT("AM_Kachi_E"),
			TEXT("AM_Kachi_D"),
			TEXT("AM_Kachi_R"),
			TEXT("AM_Kachi_F"),
			TEXT("AM_Kachi_FlashStep"),
			TEXT("AM_Kachi_Parry"),
			TEXT("AM_Kachi_Recall"),
			TEXT("AM_Kachi_HitReact"),
			TEXT("AM_Kachi_Stun"),
			TEXT("AM_Kachi_Death"),
			TEXT("AM_Kachi_GreatswordBasic"),
			TEXT("AM_Kachi_GreatswordSlam"),
			TEXT("AM_Kachi_GreatswordSpin"),
			TEXT("AM_Kachi_KarambitBasic"),
			TEXT("AM_Kachi_GrimoireBasic"),
			TEXT("AM_Kachi_KatanaBasic"),
			TEXT("AM_Kachi_ClawBasic"),
			TEXT("AM_Kachi_StaffBasic"),
		};
		for (const FName& Name : CommonMontages)
		{
			Events->GetMontage(KachiMontageFolder, Name);
		}
		if (bGunHero)
		{
			Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_GunAttack"));
			Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_GunSkill"));
			Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_GunUlt"));
		}
	}

	/** Montages named in the hero data (KWNewHeroes.cpp), or their fallbacks. */
	void PreloadClassMontages(const UObject* WorldContext, const FKWHeroClassDef& Class, const TArray<FKWSkillDef>& Skills)
	{
		if (const FKWPortedBody* Ported = KWPorted::Find(Class.Id))
		{
			if (UKWEventsSubsystem* Own = UKWEventsSubsystem::Get(WorldContext))
			{
				for (const TCHAR* Name : { TEXT("FlashStep"), TEXT("Parry"), TEXT("Recall"), TEXT("Stun"), TEXT("Death"), TEXT("Victory"), Ported->Basic.Clip })
				{
					Own->GetMontage(KachiMontageFolder, FName(*(FString(TEXT("AM_Kachi_")) + Name)), Class.Id);
				}
				for (const FKWPortedPlay& Play : Ported->Skills)
				{
					Own->GetMontage(KachiMontageFolder, FName(*(FString(TEXT("AM_Kachi_")) + Play.Clip)), Class.Id);
				}
			}
			return;
		}
		UKWEventsSubsystem* Events = Class.BasicMontage.IsNone() ? nullptr : UKWEventsSubsystem::Get(WorldContext);
		if (!Events)
		{
			return;
		}
		if (!Events->GetMontage(KachiMontageFolder, Class.BasicMontage))
		{
			Events->GetMontage(KachiMontageFolder, Class.BasicMontageFallback);
		}
		for (const FKWSkillDef& S : Skills)
		{
			if (!Events->GetMontage(KachiMontageFolder, S.Montage))
			{
				Events->GetMontage(KachiMontageFolder, S.MontageFallback);
			}
		}
	}
}

AKWHeroCharacter::AKWHeroCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UKWGripMeshComponent>(ACharacter::MeshComponentName))
{
	Kind = EKWUnitKind::Hero;
	bRegenEnabled = true;
	RingRadiusCm = 75.f;
	SetNetUpdateFrequency(30.f);
	SetMinNetUpdateFrequency(8.f);
	NetPriority = 4.0f;
	bAlwaysRelevant = true;
	if (AbilitySystem)
	{
		AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	}
	Items = CreateDefaultSubobject<UKWItemComponent>(TEXT("Items"));
	ClassRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ClassRing"));
	ClassRing->SetupAttachment(GetCapsuleComponent());
	ClassRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ClassRing->SetCastShadow(false);
	ClassRing->SetCanEverAffectNavigation(false);
	ClassRing->SetGenerateOverlapEvents(false);
	if (TeamRing && TeamRing->GetStaticMesh())
	{
		ClassRing->SetStaticMesh(TeamRing->GetStaticMesh());
	}
	AIControllerClass = AKWHeroAIController::StaticClass();
	GetCapsuleComponent()->InitCapsuleSize(48.f, 133.f);
	// Old game: units pass through each other (no body blocking). World / wall channels keep the Pawn profile's Block.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCharacterMovement()->bUseRVOAvoidance = false;
	// Crisp League-style steering: full speed and direction changes within a few frames, no sliding through turns or stops.
	GetCharacterMovement()->MaxAcceleration = 16000.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 12000.f;
	GetCharacterMovement()->GroundFriction = 22.f;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 1300.f, 0.f);
#if !PLATFORM_WASM
	GetMesh()->bEnableUpdateRateOptimizations = false; // heroes animate every frame (the browser build keeps the saving)
#endif
	CooldownEnd.Init(0.0, (int32)EKWSkillSlot::MAX);
	CooldownTotal.Init(0.f, (int32)EKWSkillSlot::MAX);
}

void AKWHeroCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWHeroCharacter, RepClassId);
	DOREPLIFETIME(AKWHeroCharacter, ChargedHitEnd);
	DOREPLIFETIME(AKWHeroCharacter, RegulatorStacks);
	DOREPLIFETIME(AKWHeroCharacter, RegulatorEnd);
	DOREPLIFETIME(AKWHeroCharacter, FailsafeDrEnd);
	DOREPLIFETIME(AKWHeroCharacter, PlayerProfileName);
	DOREPLIFETIME(AKWHeroCharacter, bPlayerHero);
	DOREPLIFETIME(AKWHeroCharacter, bBot);
	DOREPLIFETIME(AKWHeroCharacter, Level);
	DOREPLIFETIME(AKWHeroCharacter, Xp);
	DOREPLIFETIME(AKWHeroCharacter, SkillPoints);
	DOREPLIFETIME(AKWHeroCharacter, SkillRanks);
	DOREPLIFETIME(AKWHeroCharacter, CooldownEnd);
	DOREPLIFETIME(AKWHeroCharacter, CooldownTotal);
	DOREPLIFETIME(AKWHeroCharacter, CurStr);
	DOREPLIFETIME(AKWHeroCharacter, CurAgi);
	DOREPLIFETIME(AKWHeroCharacter, CurInt);
	DOREPLIFETIME(AKWHeroCharacter, RepAtk);
	DOREPLIFETIME(AKWHeroCharacter, RepArmor);
	DOREPLIFETIME(AKWHeroCharacter, RepMagicResist);
	DOREPLIFETIME(AKWHeroCharacter, RepMoveSpeed);
	DOREPLIFETIME(AKWHeroCharacter, RepCritChance);
	DOREPLIFETIME(AKWHeroCharacter, RepHealthRegen);
	DOREPLIFETIME(AKWHeroCharacter, RepManaRegen);
	DOREPLIFETIME(AKWHeroCharacter, RepAttackRange);
	DOREPLIFETIME(AKWHeroCharacter, PairingSynergyMask);
	DOREPLIFETIME(AKWHeroCharacter, RepOffSpecItemCount);
	DOREPLIFETIME(AKWHeroCharacter, RepSkillDamageScale);
	DOREPLIFETIME(AKWHeroCharacter, LimitBreak);
	DOREPLIFETIME(AKWHeroCharacter, OverdriveRemaining);
	DOREPLIFETIME(AKWHeroCharacter, AwakeningRemaining);
	DOREPLIFETIME(AKWHeroCharacter, LimitBreakRemaining);
	DOREPLIFETIME(AKWHeroCharacter, bRepRecalling);
	DOREPLIFETIME(AKWHeroCharacter, RecallRemaining);
	DOREPLIFETIME(AKWHeroCharacter, RecallTotal);
	DOREPLIFETIME(AKWHeroCharacter, bInFountain);
	DOREPLIFETIME(AKWHeroCharacter, HasteRemaining);
	DOREPLIFETIME(AKWHeroCharacter, DoubleDamageRemaining);
	DOREPLIFETIME(AKWHeroCharacter, RuneRegenRemaining);
	DOREPLIFETIME(AKWHeroCharacter, InvisibleRemaining);
	DOREPLIFETIME(AKWHeroCharacter, DivineDefenseBonus);
	DOREPLIFETIME(AKWHeroCharacter, DivineDefenseRemaining);
	DOREPLIFETIME(AKWHeroCharacter, SeraphinaDefStacks);
	DOREPLIFETIME(AKWHeroCharacter, SeraphinaDefStackTimer);
	DOREPLIFETIME(AKWHeroCharacter, SeraphinaFatalRegenRemaining);
	DOREPLIFETIME(AKWHeroCharacter, SeraphinaFatalCooldownRemaining);
	DOREPLIFETIME(AKWHeroCharacter, FortressDrRemaining);
	DOREPLIFETIME(AKWHeroCharacter, MagicShield);
	DOREPLIFETIME(AKWHeroCharacter, StunImmuneRemaining);
	DOREPLIFETIME(AKWHeroCharacter, BlazeEmberCooldownRemaining);
	DOREPLIFETIME(AKWHeroCharacter, NearbyAllyAuraArmor);
	DOREPLIFETIME(AKWHeroCharacter, TeamArmorBonus);
	DOREPLIFETIME(AKWHeroCharacter, TeamArmorRemaining);
	DOREPLIFETIME(AKWHeroCharacter, MoveSpeedBuffPct);
	DOREPLIFETIME(AKWHeroCharacter, MoveSpeedBuffRemaining);
	DOREPLIFETIME(AKWHeroCharacter, AttackSpeedBuffRemaining);
	DOREPLIFETIME(AKWHeroCharacter, BurnAmpPct);
	DOREPLIFETIME(AKWHeroCharacter, BurnAmpRemaining);
	DOREPLIFETIME(AKWHeroCharacter, RepBuffAttackSpeed);
	DOREPLIFETIME(AKWHeroCharacter, ForcedCrits);
	DOREPLIFETIME(AKWHeroCharacter, PassiveStacks);
	DOREPLIFETIME(AKWHeroCharacter, PassiveEnd);
	DOREPLIFETIME(AKWHeroCharacter, PassiveReadyTime);
	DOREPLIFETIME(AKWHeroCharacter, Kills);
	DOREPLIFETIME(AKWHeroCharacter, Deaths);
	DOREPLIFETIME(AKWHeroCharacter, Assists);
	DOREPLIFETIME(AKWHeroCharacter, LastHits);
	DOREPLIFETIME(AKWHeroCharacter, Streak);
	DOREPLIFETIME(AKWHeroCharacter, HeroDamageDealt);
	DOREPLIFETIME(AKWHeroCharacter, DamageTaken);
	DOREPLIFETIME(AKWHeroCharacter, RespawnAtTime);
	DOREPLIFETIME(AKWHeroCharacter, TeleportReadyTime);
	DOREPLIFETIME(AKWHeroCharacter, CarriedEnergy);
	DOREPLIFETIME(AKWHeroCharacter, MaxEnergyCapacity);
	DOREPLIFETIME(AKWHeroCharacter, bIsScoring);
	DOREPLIFETIME(AKWHeroCharacter, ScoreChannelProgress);
	DOREPLIFETIME(AKWHeroCharacter, ScoreChannelDuration);
	DOREPLIFETIME(AKWHeroCharacter, ScoringGoal);
	DOREPLIFETIME(AKWHeroCharacter, bOnJumpPad);
	DOREPLIFETIME(AKWHeroCharacter, bIsJumpingFromPad);
	DOREPLIFETIME(AKWHeroCharacter, JumpPadCooldownRemaining);
}

double AKWHeroCharacter::GetSyncedTime() const
{
	const UWorld* W = GetWorld();
	if (!W) return 0.0;
	if (const AKWGameState* GS = W->GetGameState<AKWGameState>())
	{
		return GS->GetServerWorldTimeSeconds();
	}
	return W->GetTimeSeconds();
}

FString AKWHeroCharacter::BuildCharacterDisplayName(const FString& InProfileName, const FText& ClassDisplayName)
{
	FString HeroName = ClassDisplayName.ToString().TrimStartAndEnd();
	if (HeroName.IsEmpty())
	{
		HeroName = TEXT("Kachi");
	}
	FString Profile = InProfileName.TrimStartAndEnd();
	Profile.ReplaceInline(TEXT("_"), TEXT(" "));
	Profile.ReplaceInline(TEXT("|"), TEXT(" "));
	Profile.ReplaceInline(TEXT("?"), TEXT(""));
	Profile.ReplaceInline(TEXT("&"), TEXT(""));
	Profile.ReplaceInline(TEXT("\r"), TEXT(""));
	Profile.ReplaceInline(TEXT("\n"), TEXT(""));
	Profile = Profile.TrimStartAndEnd().Left(20);
	if (Profile.IsEmpty())
	{
		return HeroName;
	}
	// Avoid redundant "KachiBlaze (Kachi Blaze)" when profile already equals the Kachi class name.
	FString ProfileCompact = Profile;
	ProfileCompact.ReplaceInline(TEXT(" "), TEXT(""));
	FString HeroCompact = HeroName;
	HeroCompact.ReplaceInline(TEXT(" "), TEXT(""));
	if (ProfileCompact.Equals(HeroCompact, ESearchCase::IgnoreCase))
	{
		return HeroName;
	}
	return FString::Printf(TEXT("%s (%s)"), *Profile, *HeroName);
}

void AKWHeroCharacter::RefreshHeroDisplayName()
{
	const FText BaseClassName = !ClassDef.DisplayName.IsEmpty()
		? ClassDef.DisplayName
		: (!RepClassId.IsNone() ? UKWHeroData::GetClassDef(RepClassId).DisplayName : DisplayName);
	DisplayName = FText::FromString(BuildCharacterDisplayName(PlayerProfileName, BaseClassName));
}

void AKWHeroCharacter::SetPlayerProfileName(const FString& InProfileName)
{
	FString Clean = InProfileName.TrimStartAndEnd();
	Clean.ReplaceInline(TEXT("_"), TEXT(" "));
	Clean.ReplaceInline(TEXT("|"), TEXT(" "));
	Clean.ReplaceInline(TEXT("?"), TEXT(""));
	Clean.ReplaceInline(TEXT("&"), TEXT(""));
	Clean.ReplaceInline(TEXT("\r"), TEXT(""));
	Clean.ReplaceInline(TEXT("\n"), TEXT(""));
	Clean = Clean.TrimStartAndEnd().Left(20);
	if (PlayerProfileName == Clean && !DisplayName.IsEmpty())
	{
		return;
	}
	PlayerProfileName = Clean;
	RefreshHeroDisplayName();
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::OnRep_PlayerProfileName()
{
	RefreshHeroDisplayName();
}

void AKWHeroCharacter::SetPlayerControlledState(bool bInPlayerHero)
{
	bPlayerHero = bInPlayerHero;
	bBot = !bInPlayerHero;
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() && !RepClassId.IsNone())
	{
		ApplyClientClassVisuals();
		OnClientItemsReplicated();
	}
}

void AKWHeroCharacter::OnRep_ClassId()
{
	ApplyClientClassVisuals();
	OnClientItemsReplicated();
}

void AKWHeroCharacter::OnRep_TeamId()
{
	Super::OnRep_TeamId();
	if (!HasAuthority() && !RepClassId.IsNone())
	{
		ClassEquipment = UKWClassEquipmentComponent::EquipClass(this, RepClassId, KWTeam::Color(TeamId));
	}
}

void AKWHeroCharacter::OnRep_CombatStats()
{
	if (!AbilitySystem) return;
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), RepAtk);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), RepArmor);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), RepMagicResist);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), RepMoveSpeed);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetCritChanceAttribute(), RepCritChance);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetHealthRegenAttribute(), RepHealthRegen);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetManaRegenAttribute(), RepManaRegen);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackRangeAttribute(), RepAttackRange);
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->MaxWalkSpeed = RepMoveSpeed;
	}
}

void AKWHeroCharacter::OnRep_SynergyState()
{
	if (!HasAuthority())
	{
		OnClientItemsReplicated();
	}
}

void AKWHeroCharacter::OnRep_SkillRanks()
{
	if (!HasAuthority() && !RepClassId.IsNone())
	{
		if (AppliedClientClassId != RepClassId)
		{
			ApplyClientClassVisuals();
		}
		else if (Skills.Num() == 0)
		{
			ClassDef = UKWHeroData::GetClassDef(RepClassId);
			Skills = UKWHeroData::GetClassSkills(ClassDef.Id);
		}
	}
}

void AKWHeroCharacter::OnRep_Cooldowns()
{
	if (!HasAuthority() && Skills.Num() == 0 && !RepClassId.IsNone())
	{
		ClassDef = UKWHeroData::GetClassDef(RepClassId);
		Skills = UKWHeroData::GetClassSkills(ClassDef.Id);
	}
}

void AKWHeroCharacter::OnClientItemsReplicated()
{
	if (HasAuthority())
	{
		return;
	}
	if (!RepClassId.IsNone())
	{
		if (AppliedClientClassId != RepClassId)
		{
			ApplyClientClassVisuals();
		}
		else if (Skills.Num() == 0)
		{
			ClassDef = UKWHeroData::GetClassDef(RepClassId);
			Skills = UKWHeroData::GetClassSkills(ClassDef.Id);
		}
	}
	OnRep_CombatStats();
	if (Items)
	{
		Items->RefreshStatsForHero();
	}
	if (AbilitySystem)
	{
		const EKWHeroAttr Arch = ClassDef.Classification;
		const FKWItemStats It = Items ? Items->GetItemStats() : FKWItemStats();
		const float CdrCap = UKWItemData::GetArchetypeMaxCdrCap(Arch);
		const float TenCap = UKWItemData::GetArchetypeMaxTenacityCap(Arch);
		const float AsCap = UKWItemData::GetArchetypeMaxAsBonusCap(Arch);
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetCooldownReductionAttribute(), FMath::Min(CdrCap, It.Cdr));
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetCritMultiplierAttribute(), FMath::Clamp(It.CritMult, 1.75f, UKWItemData::MaxCritMultiplier));
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetSpellAmpAttribute(), UKWItemData::GetEffectiveSpellAmp(Arch, CurInt, It.SpellAmp));
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetTenacityAttribute(), FMath::Min(TenCap, CurStr * 0.0012f));
		if (ClassDef.AttackCD > 0.f)
		{
			float AsBonus = CurAgi * 0.012f + It.AttackSpeed;
			if (OverdriveRemaining > 0.f) AsBonus += 0.35f;
			if (LimitBreakRemaining > 0.f) AsBonus += 0.20f;
			if (bLowHpPassive) AsBonus += 0.25f;
			AsBonus += RepBuffAttackSpeed;
			if (PairingSynergyMask != 0)
			{
				const bool bHasStr = (PairingSynergyMask & 1) != 0;
				const bool bHasAgi = (PairingSynergyMask & 2) != 0;
				const bool bHasInt = (PairingSynergyMask & 4) != 0;
				const int32 OtherCnt = (bHasStr ? 1 : 0) + (bHasAgi ? 1 : 0) + (bHasInt ? 1 : 0);
				if (OtherCnt >= 2) AsBonus += 0.10f;
				else if ((Arch == EKWHeroAttr::Strength && bHasAgi) || (Arch == EKWHeroAttr::Agility && bHasStr)) AsBonus += 0.15f;
			}
			AsBonus = UKWItemData::SoftCap(AsBonus, AsCap);
			const float Interval = FMath::Max(UKWItemData::MinAttackInterval, ClassDef.AttackCD / (1.f + AsBonus)) / FMath::Max(0.5f, 1.f - GetAttackSlowPct());
			AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetAttackIntervalAttribute(), Interval);
		}
	}
}

void AKWHeroCharacter::ApplyClientClassVisuals()
{
	if (HasAuthority() || RepClassId.IsNone() || AppliedClientClassId == RepClassId)
	{
		return;
	}
	AppliedClientClassId = RepClassId;
	ClassDef = UKWHeroData::GetClassDef(RepClassId);
	Skills = UKWHeroData::GetClassSkills(ClassDef.Id);
	RefreshHeroDisplayName();

	const float HeightCm = KW_M(ClassDef.Height);
	const float Half = HeightCm * 0.5f;
	const float Radius = FMath::Clamp(HeightCm * 0.18f, 34.f, 60.f);
	GetCapsuleComponent()->SetCapsuleSize(Radius, Half);
	SetupVisual(*UKWClassEquipmentComponent::GetBodyMeshPath(ClassDef.Id), *GetHeroAnimClassPath(), HeightCm, KWTeam::Color(TeamId));
	UpdateTeamRingTransform(Half);
	ConfigureHeroClassRing(ClassRing, ClassRingMid, Half, RingRadiusCm, ClassDef.Color, bTeamRingUsesHoloMesh);
	ApplyTint(KWTeam::Color(TeamId));
	ClassEquipment = UKWClassEquipmentComponent::EquipClass(this, ClassDef.Id, KWTeam::Color(TeamId));
	PreloadKachiMontages(this, IsGunHero());
	PreloadClassMontages(this, ClassDef, Skills);
	if (Items)
	{
		Items->RefreshStatsForHero();
	}
}

void AKWHeroCharacter::InitHero(FName ClassId, uint8 InTeam, bool bInPlayerHero)
{
	ClassDef = UKWHeroData::GetClassDef(ClassId);
	RepClassId = ClassDef.Id;
	Skills = UKWHeroData::GetClassSkills(ClassDef.Id);
	bPlayerHero = bInPlayerHero;
	bBot = !bInPlayerHero;
	if (!bInPlayerHero)
	{
		PlayerProfileName.Reset();
	}
	RefreshHeroDisplayName();
	TeamId = InTeam;

	const float HeightCm = KW_M(ClassDef.Height);
	const float Half = HeightCm * 0.5f;
	const float Radius = FMath::Clamp(HeightCm * 0.18f, 34.f, 60.f);
	const FVector Loc = GetActorLocation();
	GetCapsuleComponent()->SetCapsuleSize(Radius, Half);
	SetActorLocation(Loc + FVector(0, 0, Half - 133.f));
	SetupVisual(*UKWClassEquipmentComponent::GetBodyMeshPath(ClassDef.Id), *GetHeroAnimClassPath(), HeightCm, KWTeam::Color(TeamId));
	UpdateTeamRingTransform(Half);
	ConfigureHeroClassRing(ClassRing, ClassRingMid, Half, RingRadiusCm, ClassDef.Color, bTeamRingUsesHoloMesh);

	GrantAbilities();
	Level = 1;
	Xp = 0.f;
	SkillPoints = 1;
	for (int32& R : SkillRanks) R = 0;
	CarriedEnergy = 0;
	MaxEnergyCapacity = 30;
	bIsScoring = false;
	ScoreChannelProgress = 0.f;
	ScoreChannelDuration = 0.f;
	ScoringGoal = nullptr;
	bOnJumpPad = false;
	bIsJumpingFromPad = false;
	JumpPadCooldownRemaining = 0.f;
	RecomputeStats();
	SetHealth(GetMaxHealth());
	SetMana(GetMaxMana());
	ApplyTint(KWTeam::Color(TeamId));
	// Equip this class form's Three.js-derived armour, weapons, ornaments & cloth chains (soft-loaded from DT_KachiClassGear).
	ClassEquipment = UKWClassEquipmentComponent::EquipClass(this, ClassDef.Id, KWTeam::Color(TeamId));
}

void AKWHeroCharacter::SwapPreviewClass(FName ClassId)
{
	const float OldHalf = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, OldHalf);

	ClassDef = UKWHeroData::GetClassDef(ClassId);
	RepClassId = ClassDef.Id;
	Skills = UKWHeroData::GetClassSkills(ClassDef.Id);
	ResetPassive();
	RefreshHeroDisplayName();

	const float HeightCm = KW_M(ClassDef.Height);
	const float Half = HeightCm * 0.5f;
	const float Radius = FMath::Clamp(HeightCm * 0.18f, 34.f, 60.f);
	GetCapsuleComponent()->SetCapsuleSize(Radius, Half);
	SetActorLocation(Feet + FVector(0.f, 0.f, Half));

	const FString BodyPath = UKWClassEquipmentComponent::GetBodyMeshPath(ClassDef.Id);
	const USkeletalMesh* CurrentBody = GetMesh() ? GetMesh()->GetSkeletalMeshAsset() : nullptr;
	if (CurrentBody && CurrentBody->GetPathName() != BodyPath)
	{
		// Each class form has its own outfit body: swap the mesh, scale and tint materials together.
		SetupVisual(*BodyPath, *GetHeroAnimClassPath(), HeightCm, KWTeam::Color(TeamId));
		ApplyTint(KWTeam::Color(TeamId));
	}
	else if (USkeletalMeshComponent* Skel = GetMesh())
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			if (UClass* AnimClass = Cast<UClass>(Events->LoadSoft(*GetHeroAnimClassPath(), UClass::StaticClass())))
			{
				if (Skel->GetAnimClass() != AnimClass)
				{
					Skel->SetAnimInstanceClass(AnimClass);
				}
			}
		}
		if (Skel->GetSkeletalMeshAsset())
		{
			float Scale = 1.f, MinZ = 0.f;
			KWPorted::FitHeight(Skel->GetSkeletalMeshAsset(), HeightCm, Scale, MinZ);
			MeshRelScale = FVector(Scale);
			MeshRelLocation = FVector(0.f, 0.f, -Half - MinZ * Scale);
			Skel->SetRelativeScale3D(MeshRelScale);
			SyncMeshBaseOffset();
		}
	}
	UpdateTeamRingTransform(Half);
	ConfigureHeroClassRing(ClassRing, ClassRingMid, Half, RingRadiusCm, ClassDef.Color, bTeamRingUsesHoloMesh);
	ClassEquipment = UKWClassEquipmentComponent::EquipClass(this, ClassDef.Id, KWTeam::Color(TeamId));
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

bool AKWHeroCharacter::IsGunHero() const
{
	return ClassDef.Id == TEXT("volt") || ClassDef.Id == TEXT("nova") || ClassDef.WeaponStyle == EKWWeaponStyle::Gun;
}

FString AKWHeroCharacter::GetHeroAnimClassPath() const
{
	return UKWClassEquipmentComponent::GetAnimClassPath(ClassDef.Id);
}

FVector AKWHeroCharacter::GetWeaponTipLocation() const
{
	if (ClassEquipment && !ClassEquipment->GetEquippedClass().IsNone())
	{
		return ClassEquipment->GetWeaponTipLocation();
	}
	return GetActorLocation() + GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 40.f);
}

void AKWHeroCharacter::GrantAbilities()
{
	if (AbilityHandles.Num() > 0)
	{
		return;
	}
	AbilityHandles.SetNum((int32)EKWSkillSlot::MAX);
	auto Give = [this](EKWSkillSlot Slot, TSubclassOf<UGameplayAbility> Cls)
	{
		AbilityHandles[(int32)Slot] = AbilitySystem->GiveAbility(FGameplayAbilitySpec(Cls, 1, (int32)Slot, this));
	};
	Give(EKWSkillSlot::Basic, UKWAbility_BasicAttack::StaticClass());
	Give(EKWSkillSlot::Q, UKWAbility_FastestFist::StaticClass());
	Give(EKWSkillSlot::W, UKWAbility_WindCyclone::StaticClass());
	Give(EKWSkillSlot::E, UKWAbility_OneHandSmash::StaticClass());
	Give(EKWSkillSlot::D, UKWAbility_PowerEnhancement::StaticClass());
	Give(EKWSkillSlot::R, UKWAbility_MeteorStrike::StaticClass());
	Give(EKWSkillSlot::F, UKWAbility_SupercyanAura::StaticClass());
	Give(EKWSkillSlot::FlashStep, UKWAbility_FlashStep::StaticClass());
	Give(EKWSkillSlot::Guard, UKWAbility_Guard::StaticClass());
	Give(EKWSkillSlot::Recall, UKWAbility_Recall::StaticClass());
	Give(EKWSkillSlot::LimitBurst, UKWAbility_LimitBurst::StaticClass());
}

AKWHeroAIController* AKWHeroCharacter::GetHeroController() const
{
	return Cast<AKWHeroAIController>(GetController());
}

FKWSkillDef AKWHeroCharacter::GetSkillDef(EKWSkillSlot Slot) const
{
	const int32 Idx = KWSkillIndex(Slot);
	return Skills.IsValidIndex(Idx) ? Skills[Idx] : FKWSkillDef();
}

float AKWHeroCharacter::GetXpForNextLevel() const
{
	return Level >= UKWHeroData::MaxLevel ? 0.f : (float)UKWHeroData::XpToNextLevel(Level);
}

int32 AKWHeroCharacter::GetSkillRank(EKWSkillSlot Slot) const
{
	const int32 Idx = KWSkillIndex(Slot);
	return Idx != INDEX_NONE ? SkillRanks[Idx] : 1;
}

int32 AKWHeroCharacter::GetSkillMaxRank(EKWSkillSlot Slot) const
{
	const int32 Idx = KWSkillIndex(Slot);
	return Skills.IsValidIndex(Idx) ? Skills[Idx].MaxRank : 1;
}

bool AKWHeroCharacter::IsSkillUnlocked(EKWSkillSlot Slot) const
{
	const int32 Idx = KWSkillIndex(Slot);
	return Idx == INDEX_NONE || SkillRanks[Idx] > 0;
}

bool AKWHeroCharacter::CanLevelSkill(EKWSkillSlot Slot) const
{
	const int32 Idx = KWSkillIndex(Slot);
	if (Idx == INDEX_NONE || SkillPoints <= 0 || !Skills.IsValidIndex(Idx))
	{
		return false;
	}
	const FKWSkillDef& D = Skills[Idx];
	const int32 Rank = SkillRanks[Idx];
	if (Rank >= D.MaxRank)
	{
		return false;
	}
	// Every level from 1..MaxLevel allows adding skill points to any unlocked, non-maxed skill (6+6+6+5+4+3 = 30 total ranks).
	return Level >= D.UnlockLevel;
}

bool AKWHeroCharacter::LevelUpSkill(EKWSkillSlot Slot)
{
	if (!CanLevelSkill(Slot))
	{
		return false;
	}
	SkillRanks[KWSkillIndex(Slot)]++;
	SkillPoints--;
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
	return true;
}

void AKWHeroCharacter::AutoLevelSkills()
{
	static const EKWSkillSlot Ultis[] = { EKWSkillSlot::R, EKWSkillSlot::F, EKWSkillSlot::D };
	static const EKWSkillSlot Basics[] = { EKWSkillSlot::Q, EKWSkillSlot::W, EKWSkillSlot::E };
	int32 Guard = 0;
	while (SkillPoints > 0 && Guard++ < 32)
	{
		bool bSpent = false;
		for (EKWSkillSlot S : Ultis)
		{
			if (LevelUpSkill(S)) { bSpent = true; break; }
		}
		if (!bSpent)
		{
			EKWSkillSlot Best = EKWSkillSlot::MAX;
			int32 BestRank = 99;
			for (EKWSkillSlot S : Basics)
			{
				if (CanLevelSkill(S) && GetSkillRank(S) < BestRank)
				{
					BestRank = GetSkillRank(S);
					Best = S;
				}
			}
			bSpent = Best != EKWSkillSlot::MAX && LevelUpSkill(Best);
		}
		if (!bSpent)
		{
			break;
		}
	}
}

float AKWHeroCharacter::GetCooldownRemaining(EKWSkillSlot Slot) const
{
	const int32 I = (int32)Slot;
	if (!CooldownEnd.IsValidIndex(I) || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Max(0.f, (float)(CooldownEnd[I] - GetSyncedTime()));
}

float AKWHeroCharacter::GetCooldownDuration(EKWSkillSlot Slot) const
{
	const int32 I = (int32)Slot;
	return CooldownTotal.IsValidIndex(I) ? CooldownTotal[I] : 0.f;
}

float AKWHeroCharacter::GetManaCost(EKWSkillSlot Slot) const
{
	const int32 Idx = KWSkillIndex(Slot);
	return Skills.IsValidIndex(Idx) ? Skills[Idx].Mana : 0.f;
}

float AKWHeroCharacter::ComputeCooldown(EKWSkillSlot Slot) const
{
	switch (Slot)
	{
	case EKWSkillSlot::Basic: return Attributes->GetAttackInterval();
	case EKWSkillSlot::FlashStep: return 10.f;
	case EKWSkillSlot::Guard: return 12.f;
	case EKWSkillSlot::Recall: return 1.f;
	case EKWSkillSlot::LimitBurst: return 0.f;
	default:
	{
		const int32 Idx = KWSkillIndex(Slot);
		const float Base = Skills.IsValidIndex(Idx) ? Skills[Idx].Cooldown : 0.f;
		return Base * FMath::Max(0.25f, 1.f - FMath::Clamp(Attributes->GetCooldownReduction(), 0.f, 0.45f));
	}
	}
}

bool AKWHeroCharacter::IsSlotReady(EKWSkillSlot Slot) const
{
	if (bDead || IsStunned() || !IsSkillUnlocked(Slot) || GetCooldownRemaining(Slot) > 0.f)
	{
		return false;
	}
	if (Slot == EKWSkillSlot::LimitBurst && LimitBreak < 100.f)
	{
		return false;
	}
	return GetMana() + 0.01f >= GetManaCost(Slot);
}

void AKWHeroCharacter::StartCooldown(EKWSkillSlot Slot, float Seconds)
{
	const int32 I = (int32)Slot;
	if (CooldownEnd.IsValidIndex(I) && CooldownTotal.IsValidIndex(I) && GetWorld())
	{
		CooldownEnd[I] = GetSyncedTime() + Seconds;
		CooldownTotal[I] = Seconds;
		if (HasAuthority())
		{
			ForceNetUpdate();
		}
	}
}

void AKWHeroCharacter::ReduceCooldown(EKWSkillSlot Slot, float Fraction)
{
	const int32 I = (int32)Slot;
	const float Rem = GetCooldownRemaining(Slot);
	if (Rem > 0.f && CooldownEnd.IsValidIndex(I))
	{
		CooldownEnd[I] -= Rem * Fraction;
	}
}

float AKWHeroCharacter::GetRecallProgress() const
{
	return RecallRemaining > 0.f ? 1.f - RecallRemaining / FMath::Max(0.01f, RecallTotal) : 0.f;
}

float AKWHeroCharacter::GetRespawnRemaining() const
{
	return bDead && GetWorld() ? FMath::Max(0.f, (float)(RespawnAtTime - GetSyncedTime())) : 0.f;
}

float AKWHeroCharacter::GetAttackRangeCm() const
{
	return Attributes->GetAttackRange();
}

bool AKWHeroCharacter::IsBusy() const
{
	return AbilitySystem->HasMatchingGameplayTag(KWTags::State_Casting) || IsStunned() || IsInForcedMove() || bIsJumpingFromPad;
}

bool AKWHeroCharacter::CastSlot(EKWSkillSlot Slot, FVector TargetLocation, AKWUnitBase* TargetUnit)
{
	if (bDead || bIsJumpingFromPad || AbilityHandles.Num() == 0)
	{
		return false;
	}
	const int32 Idx = KWSkillIndex(Slot);
	if (Idx != INDEX_NONE && SkillRanks[Idx] <= 0 && !LevelUpSkill(Slot))
	{
		return false;
	}
	PendingTargetLocation = TargetLocation;
	PendingTargetUnit = TargetUnit;
	const bool bOk = AbilitySystem->TryActivateAbility(AbilityHandles[(int32)Slot]);
	if (bOk)
	{
		if (AKWHeroAIController* HC = GetHeroController())
		{
			HC->ClearHoldPosition();
		}
		CancelScoreChannel(false);
		if (Slot != EKWSkillSlot::Recall)
		{
			CancelRecall();
			EndInvisibility();
			NotifyBattleReveal(2.1f);
		}
		if (HasAuthority())
		{
			ForceNetUpdate();
		}
	}
	return bOk;
}

bool AKWHeroCharacter::TryBasicAttack(AKWUnitBase* Target)
{
	if (!Target || !Target->IsTargetable() || bDead || AbilityHandles.Num() == 0 || !IsBasicAttackReady() || IsBusy())
	{
		return false;
	}
	if (EdgeDistanceTo(Target) > GetAttackRangeCm() + 40.f)
	{
		return false;
	}
	PendingTargetUnit = Target;
	PendingTargetLocation = Target->GetActorLocation();
	const bool bOk = AbilitySystem->TryActivateAbility(AbilityHandles[(int32)EKWSkillSlot::Basic]);
	if (bOk)
	{
		CancelScoreChannel(false);
		CancelRecall();
		EndInvisibility();
		NotifyBattleReveal(2.4f);
	}
	return bOk;
}

void AKWHeroCharacter::CancelBasicAttack()
{
	if (AbilitySystem)
	{
		FGameplayTagContainer BasicTags;
		BasicTags.AddTag(KWTags::Ability_Basic);
		AbilitySystem->CancelAbilities(&BasicTags);
	}
	ClearFacingTarget();
}

void AKWHeroCharacter::AddGold(float Amount)
{
	Items->AddGold(Amount);
}

float AKWHeroCharacter::GetGold() const
{
	return Items->GetGold();
}

float AKWHeroCharacter::GetGoldBounty() const
{
	return 600.f + 120.f * Level;
}

float AKWHeroCharacter::GetXpBounty() const
{
	return 320.f + 85.f * Level;
}

namespace
{
	uint8 HeroAttrBit(EKWHeroAttr Attr)
	{
		switch (Attr)
		{
		case EKWHeroAttr::Strength:     return 1;
		case EKWHeroAttr::Agility:      return 2;
		case EKWHeroAttr::Intelligence: return 4;
		default:                        return 0;
		}
	}

	void ComputePairingSynergyBonuses(EKWHeroAttr SelfAttr, uint8 OtherMask,
		float& OutAttrMult, float& OutPowerMult, float& OutAsBonus, float& OutMsPct)
	{
		OutAttrMult = 1.f;
		OutPowerMult = 1.f;
		OutAsBonus = 0.f;
		OutMsPct = 0.f;
		const uint8 CleanMask = OtherMask & ~HeroAttrBit(SelfAttr);
		if (CleanMask == 0)
		{
			return;
		}
		const bool bHasStr = (CleanMask & 1) != 0;
		const bool bHasAgi = (CleanMask & 2) != 0;
		const bool bHasInt = (CleanMask & 4) != 0;
		const int32 OtherCount = (bHasStr ? 1 : 0) + (bHasAgi ? 1 : 0) + (bHasInt ? 1 : 0);
		if (OtherCount >= 2)
		{
			// Full Tri-Type Synergy (POW/STR + AGI + INT together!)
			OutAttrMult = 1.18f;
			OutPowerMult = 1.16f;
			OutAsBonus = 0.10f;
			return;
		}
		// Distinct Duo Pairing Synergy (never activates for same-type pairs such as INT+INT!)
		OutAttrMult = 1.12f;
		const uint8 Combined = CleanMask | HeroAttrBit(SelfAttr);
		if ((Combined & (1 | 4)) == (1 | 4))
		{
			// POW/STR + INT pair: surges raw Power (ATK & Spell damage)!
			OutPowerMult = 1.12f;
		}
		else if ((Combined & (1 | 2)) == (1 | 2))
		{
			// POW/STR + AGI pair: boosts Power + Attack Speed!
			OutPowerMult = 1.10f;
			OutAsBonus = 0.15f;
		}
		else if ((Combined & (2 | 4)) == (2 | 4))
		{
			// AGI + INT pair: boosts Power + Move Speed!
			OutPowerMult = 1.10f;
			OutMsPct = 0.06f;
		}
	}
}

FString AKWHeroCharacter::GetPairingSynergyLabel() const
{
	const uint8 CleanMask = PairingSynergyMask & ~HeroAttrBit(ClassDef.Classification);
	if (CleanMask == 0)
	{
		return FString();
	}
	const int32 OtherCount = ((CleanMask & 1) ? 1 : 0) + ((CleanMask & 2) ? 1 : 0) + ((CleanMask & 4) ? 1 : 0);
	if (OtherCount >= 2)
	{
		return TEXT("TRI-TYPE SYNERGY (POW+AGI+INT)");
	}
	const uint8 Combined = CleanMask | HeroAttrBit(ClassDef.Classification);
	if ((Combined & (1 | 4)) == (1 | 4)) return TEXT("POW + INT SYNERGY");
	if ((Combined & (1 | 2)) == (1 | 2)) return TEXT("POW + AGI SYNERGY");
	if ((Combined & (2 | 4)) == (2 | 4)) return TEXT("AGI + INT SYNERGY");
	return TEXT("TYPE SYNERGY");
}

FString AKWHeroCharacter::GetPairingSynergyDetail() const
{
	float AttrM = 1.f, PowM = 1.f, AsB = 0.f, MsP = 0.f;
	ComputePairingSynergyBonuses(ClassDef.Classification, PairingSynergyMask, AttrM, PowM, AsB, MsP);
	if (AttrM <= 1.001f)
	{
		return FString();
	}
	FString Out = FString::Printf(TEXT("+%d%% ATTRS \u00B7 +%d%% POWER"),
		FMath::RoundToInt((AttrM - 1.f) * 100.f),
		FMath::RoundToInt((PowM - 1.f) * 100.f));
	if (AsB > 0.001f)
	{
		Out += FString::Printf(TEXT(" \u00B7 +%d%% AS"), FMath::RoundToInt(AsB * 100.f));
	}
	if (MsP > 0.001f)
	{
		Out += FString::Printf(TEXT(" \u00B7 +%d%% SPD"), FMath::RoundToInt(MsP * 100.f));
	}
	return Out;
}

int32 AKWHeroCharacter::GetOffSpecItemCount() const
{
	return HasAuthority() ? (Items ? Items->GetOffSpecItemCount() : 0) : FMath::Max(RepOffSpecItemCount, Items ? Items->GetOffSpecItemCount() : 0);
}

float AKWHeroCharacter::GetOffSpecDamagePenaltyPct() const
{
	const int32 Cnt = GetOffSpecItemCount();
	if (Cnt <= 0)
	{
		return 0.f;
	}
	const float PerItem = UKWItemData::GetOffSpecDamagePenaltyPerItem(ClassDef.Classification);
	const float MaxPen = UKWItemData::GetOffSpecMaxDamagePenalty(ClassDef.Classification);
	return FMath::Min(MaxPen, PerItem * (float)Cnt);
}

float AKWHeroCharacter::ComputeSkillDamage(EKWSkillSlot Slot, int32 Rank) const
{
	const FKWSkillDef Def = GetSkillDef(Slot);
	const float RawSkill = (Def.BaseDamage + (FMath::Max(1, Rank) - 1) * Def.DamagePerRank) * GetSkillDamageScale();
	const bool bPhysical = Def.DamageType == EKWDamageType::Physical || Def.DamageType == EKWDamageType::Siege;
	const float Base = RawSkill + (bPhysical ? Attributes->GetAttackDamage() * UKWHeroData::SkillAttackShare : 0.f);
	return Base * (1.f + FMath::Max(0.f, Attributes->GetSpellAmp()));
}

float AKWHeroCharacter::GetMaxHpCap() const
{
	return UKWItemData::GetArchetypeMaxHpCap(ClassDef.Classification, Level);
}

bool AKWHeroCharacter::HasTeamAgiAndPowAllies() const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return false;
	}
	bool bHasAgi = (ClassDef.Classification == EKWHeroAttr::Agility);
	bool bHasPow = (ClassDef.Classification == EKWHeroAttr::Strength);
	for (const AKWHeroCharacter* Ally : Events->GetHeroes())
	{
		if (!Ally || Ally == this || Ally->GetTeam() != TeamId)
		{
			continue;
		}
		const EKWHeroAttr AllyAttr = Ally->GetClassDef().Classification;
		if (AllyAttr == EKWHeroAttr::Agility)
		{
			bHasAgi = true;
		}
		else if (AllyAttr == EKWHeroAttr::Strength)
		{
			bHasPow = true;
		}
		if (bHasAgi && bHasPow)
		{
			return true;
		}
	}
	return bHasAgi && bHasPow;
}

void AKWHeroCharacter::GrantDivineDefense(float BonusDefense, float Duration)
{
	if (bDead || BonusDefense <= 0.f || Duration <= 0.f)
	{
		return;
	}
	DivineDefenseBonus = FMath::Max(DivineDefenseBonus, BonusDefense);
	DivineDefenseRemaining = FMath::Max(DivineDefenseRemaining, Duration);
	RecomputeStats();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Shield"), GetFeetLocation(), FRotator::ZeroRotator,
			KWColors::Hex(TEXT("FBBF24")), GetVfxBodyScale() * 1.15f, GetUnitRadius() * 2.0f, nullptr, Duration);
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), GetFeetLocation(), FRotator::ZeroRotator,
			KWColors::Hex(TEXT("FFE27A")), 0.85f, GetUnitRadius() * 2.4f);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

float AKWHeroCharacter::GetSeraphinaRegenPowerBonus() const
{
	if (ClassDef.Id != TEXT("seraphina"))
	{
		return 0.f;
	}
	float Bonus = 0.f;
	if (SeraphinaDefStackTimer > 0.f && SeraphinaDefStacks >= 2)
	{
		Bonus += 0.20f;
	}
	if (SeraphinaFatalRegenRemaining > 0.f)
	{
		Bonus += 0.20f;
	}
	return Bonus;
}

bool AKWHeroCharacter::CanTriggerSeraphinaFatalSurvive() const
{
	return ClassDef.Id == TEXT("seraphina") && !bDead && SeraphinaFatalCooldownRemaining <= 0.f;
}

void AKWHeroCharacter::TriggerSeraphinaFatalSurvive()
{
	if (ClassDef.Id != TEXT("seraphina") || bDead)
	{
		return;
	}
	SeraphinaFatalRegenRemaining = 3.0f;
	SeraphinaFatalGraceRemaining = 0.45f;
	SeraphinaFatalCooldownRemaining = 15.0f;
	RecomputeStats();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), GetFeetLocation(), FRotator::ZeroRotator,
			KWColors::Hex(TEXT("FFE27A")), 1.25f, GetUnitRadius() * 3.0f);
		Events->SpawnVfx(TEXT("NS_Respawn"), GetFeetLocation(), FRotator::ZeroRotator,
			KWColors::Hex(TEXT("34D399")), 0.95f, GetUnitRadius() * 2.5f);
	}
	NotifyOwnerToast(FText::FromString(TEXT("DIVINE GRACE: SURVIVED AT 1 HP  \u00B7  +20% REGEN (3s)!")));
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

bool AKWHeroCharacter::IsBlazeEmberLow() const
{
	return ClassDef.Id == TEXT("kachi") && !bDead && GetHealthPct() < BlazeEmberHpPct;
}

bool AKWHeroCharacter::CanTriggerBlazeEmber() const
{
	return IsBlazeEmberLow() && BlazeEmberCooldownRemaining <= 0.f;
}

void AKWHeroCharacter::TriggerBlazeEmber()
{
	BlazeEmberCooldownRemaining = BlazeEmberCooldownSeconds;
	SetInvulnerable(BlazeEmberInvulnSeconds);
	UE_LOG(LogKachiWars, Log, TEXT("KWBlazeEmber: %s invulnerable at %.0f%% HP, t=%.2f"), *GetName(), GetHealthPct() * 100.f, GetWorld()->GetTimeSeconds());
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), GetFeetLocation(), FRotator::ZeroRotator,
			KWColors::Hex(TEXT("FF5A1F")), 1.25f, GetUnitRadius() * 3.0f);
	}
	NotifyOwnerToast(FText::FromString(TEXT("LAST EMBER: INVULNERABLE (2s)  \u00B7  +5% LIFESTEAL BELOW 50% HP!")));
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::GrantStunImmunity(float Duration)
{
	if (bDead || Duration <= 0.f || !AbilitySystem)
	{
		return;
	}
	StunImmuneRemaining = FMath::Max(StunImmuneRemaining, Duration);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_StunImmune, 1);
}

void AKWHeroCharacter::GrantFortressStance(float Duration)
{
	if (bDead || Duration <= 0.f)
	{
		return;
	}
	FortressDrRemaining = FMath::Max(FortressDrRemaining, Duration);
	UnstoppableRemaining = FMath::Max(UnstoppableRemaining, Duration);
	if (AbilitySystem)
	{
		AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_Unstoppable, 1);
	}
	ClearStun();
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

float AKWHeroCharacter::GetTotalHealPowerBonus() const
{
	const float ItemHeal = Items ? FMath::Clamp(Items->GetItemStats().HealPower, 0.f, 1.50f) : 0.f;
	return ItemHeal + GetSeraphinaRegenPowerBonus();
}

float AKWHeroCharacter::AbsorbMagicDamage(float Amount)
{
	MagicShieldRecharge = MagicShieldRechargeSeconds;
	const float Absorbed = FMath::Min(MagicShield, Amount);
	MagicShield -= Absorbed;
	return Absorbed;
}

float AKWHeroCharacter::GetItemArmorShred() const
{
	return Items ? Items->GetItemStats().ArmorShred : 0.f;
}

float AKWHeroCharacter::GetPhysicalReduction() const
{
	return Items ? Items->GetItemStats().PhysicalReduction : 0.f;
}

float AKWHeroCharacter::GetDamageReflectPct() const
{
	return Items ? FMath::Clamp(Items->GetItemStats().DamageReflect, 0.f, 0.50f) : 0.f;
}

void AKWHeroCharacter::UpdatePairingSynergy(float DeltaSeconds)
{
	if (!HasAuthority() || bDead)
	{
		return;
	}
	SynergyCheckAccum += DeltaSeconds;
	if (SynergyCheckAccum < 0.25f)
	{
		return;
	}
	SynergyCheckAccum = 0.f;

	const uint8 SelfBit = HeroAttrBit(ClassDef.Classification);
	uint8 NewMask = 0;
	float BestAuraArmor = Items ? Items->GetItemStats().AllyAuraArmor : 0.f;
	float NewOathArmor = 0.f;
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FVector MyLoc = GetActorLocation();
		const float RadSq = FMath::Square(SynergyRadiusCm);
		const float AuraRadSq = FMath::Square(KW_M(12.f));
		for (AKWHeroCharacter* Ally : Events->GetHeroes())
		{
			if (!Ally || Ally == this || Ally->IsDead() || Ally->GetTeam() != TeamId)
			{
				continue;
			}
			const float DistSq = FVector::DistSquared2D(MyLoc, Ally->GetActorLocation());
			if (DistSq <= AuraRadSq && Ally->GetItems())
			{
				BestAuraArmor = FMath::Max(BestAuraArmor, Ally->GetItems()->GetItemStats().AllyAuraArmor);
			}
			if (Ally->GetClassDef().Passive == EKWHeroPassive::RoyalOath && DistSq <= FMath::Square(KW_M(KWPassive::RoyalOathRadius)))
			{
				NewOathArmor = KWPassive::RoyalOathArmor;
			}
			const uint8 AllyBit = HeroAttrBit(Ally->GetClassDef().Classification);
			if (AllyBit == 0 || AllyBit == SelfBit)
			{
				// Same archetype (e.g. INT + INT) grants ZERO pairing synergy!
				continue;
			}
			if (DistSq <= RadSq)
			{
				NewMask |= AllyBit;
			}
		}
	}
	const bool bAuraChanged = !FMath::IsNearlyEqual(BestAuraArmor, NearbyAllyAuraArmor, 0.25f);
	if (NewMask != PairingSynergyMask || bAuraChanged || NewOathArmor != RoyalOathArmor)
	{
		RoyalOathArmor = NewOathArmor;
		PairingSynergyMask = NewMask;
		NearbyAllyAuraArmor = BestAuraArmor;
		RecomputeStats();
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::RecomputeStats()
{
	const FKWHeroClassDef& C = ClassDef;
	const EKWHeroAttr Arch = C.Classification;
	if (Items)
	{
		Items->RefreshStatsForHero();
	}
	const FKWItemStats It = Items ? Items->GetItemStats() : FKWItemStats();
	const int32 OffSpecCnt = Items ? Items->GetOffSpecItemCount() : 0;
	const float OffSpecPenalty = OffSpecCnt > 0
		? FMath::Min(UKWItemData::GetOffSpecMaxDamagePenalty(Arch), UKWItemData::GetOffSpecDamagePenaltyPerItem(Arch) * (float)OffSpecCnt)
		: 0.f;

	float SynAttrMult = 1.f, SynPowerMult = 1.f, SynAsBonus = 0.f, SynMsPct = 0.f;
	ComputePairingSynergyBonuses(Arch, PairingSynergyMask, SynAttrMult, SynPowerMult, SynAsBonus, SynMsPct);

	const float ClassDamageMult = UKWHeroData::IsMeleeCarryClass(C.Id) ? UKWHeroData::MeleeCarryDamageMult : 1.f;	// attacks and skills alike
	const float DamageScale = FMath::Max(0.40f, (1.f - OffSpecPenalty) * SynPowerMult) * ClassDamageMult;
	const float L = (float)(Level - 1);
	const float AllStats = (1.f + (AwakeningRemaining > 0.f ? AwakeningStatPct : 0.f)) * SynAttrMult;
	CurStr = (C.Str + L * C.StrGain + It.Str) * AllStats;
	CurAgi = (C.Agi + L * C.AgiGain + It.Agi) * AllStats;
	CurInt = (C.Int + L * C.IntGain + It.Int) * AllStats;
	const float Primary = Arch == EKWHeroAttr::Strength ? CurStr : Arch == EKWHeroAttr::Intelligence ? CurInt : CurAgi;

	// Balanced STR / AGI / INT scaling with strict Archetype Role Caps & 10% Passive HP Regen:
	//   Primary Attr -> +1 ATK per point (support: +0.6)
	//   Off-spec items -> -12% (INT) / -10% (STR/AGI) total damage per off-spec item + dampened off-spec stats
	//   Mixed-type pairing -> +12%/+18% all attributes & +10..16% Power (same-type only = 0% bonus)
	//   Role Caps -> INT/AGI HP, Armor & MR hard-capped so casters/carries can NEVER become tanky; STR capped on Crit/AS/SpellAmp
	const float BaseAtkMult = DoubleDamageRemaining > 0.f ? 0.80f : 0.f;
	const float AtkPerPrimary = UKWHeroData::IsSupportClass(C.Id) ? UKWHeroData::SupportAttackPerPoint : UKWHeroData::PrimaryAttackPerPoint;
	// Items raise attack, health, armor and attack speed toward a ceiling that grows with the level (UKWItemData::SoftCap)
	const float RawAtk = ((C.BaseATK + Primary * AtkPerPrimary) * (1.f + BaseAtkMult) + It.Atk) * DamageScale / ClassDamageMult;
	const float Atk = UKWItemData::SoftCap(RawAtk, UKWItemData::GetArchetypeMaxAttackCap(Arch, Level) * (1.f + BaseAtkMult)) * ClassDamageMult * UKWHeroData::AttackTuning(C.Id);
	NonHeroAttackScale = FMath::Max(1.f, RawAtk * ClassDamageMult / FMath::Max(1.f, Atk));
	const float HpCap = UKWItemData::GetArchetypeMaxHpCap(Arch, Level);
	const float MaxHP = UKWItemData::SoftCap(C.BaseHP + CurStr * 22.f + It.Hp, HpCap);
	const float MaxMP = C.BaseMP + CurInt * 15.f + It.Mp;
	const float ArmCap = UKWItemData::GetArchetypeMaxArmorCap(Arch, Level);
	const float RawArmor = C.BaseArmor + CurAgi * UKWHeroData::ArmorPerAgility + It.Armor + NearbyAllyAuraArmor;
	float Armor = UKWItemData::SoftCap(RawArmor, ArmCap);
	if (ClassDef.Id == TEXT("seraphina") && SeraphinaDefStackTimer > 0.f && SeraphinaDefStacks > 0)
	{
		Armor *= (1.f + 0.03f * (float)SeraphinaDefStacks);
	}
	if (DivineDefenseRemaining > 0.f && DivineDefenseBonus > 0.f)
	{
		Armor += DivineDefenseBonus;
	}
	Armor += RoyalOathArmor + TeamArmorBonus;
	CreepArmorBonus = FMath::Max(0.f, RawArmor - Armor);
	float AsBonus = CurAgi * 0.012f + It.AttackSpeed + SynAsBonus;
	if (OverdriveRemaining > 0.f) AsBonus += 0.35f;
	if (LimitBreakRemaining > 0.f) AsBonus += 0.20f;
	if (bLowHpPassive) AsBonus += 0.25f;
	const float BuffAttackSpeed = GetPassiveAttackSpeed();
	AsBonus += BuffAttackSpeed;
	AsBonus = UKWItemData::SoftCap(AsBonus, UKWItemData::GetArchetypeMaxAsBonusCap(Arch));
	// Sub-Ambient Chiller: attacks take longer while attack-slowed.
	const float Interval = FMath::Max(UKWItemData::MinAttackInterval, C.AttackCD / (1.f + AsBonus)) / FMath::Max(0.5f, 1.f - GetAttackSlowPct());
	// MS (GDD) = (base + flat) x (1 + %), clamped 180..650 (900 awakened). Haste rune: +240 flat, +45 % (reaches the cap).
	float MsGdd = (C.MoveSpeed * 50.f + (OverdriveRemaining > 0.f ? 60.f : 0.f) + It.MoveSpeed) * (1.f + SynMsPct);
	if (HasteRemaining > 0.f)
	{
		MsGdd = (MsGdd + 240.f) * 1.45f;
	}
	MsGdd *= 1.f + MoveSpeedBuffPct;
	MsGdd = FMath::Clamp(MsGdd, 180.f, AwakeningRemaining > 0.f ? 900.f : 650.f);
	MsGdd = FMath::Max(MsGdd * GetSlowMultiplier(), 110.f);
	const float MoveCm = MsGdd * 2.f; // 1 GDD unit = 1/50 m

	const float OldMax = Attributes->GetMaxHealth();
	const float OldHealth = Attributes->GetHealth();
	const float OldMaxMana = Attributes->GetMaxMana();
	const float OldMana = Attributes->GetMana();
	UAbilitySystemComponent* A = AbilitySystem;
	A->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), MaxHP);
	A->SetNumericAttributeBase(UKWAttributeSet::GetMaxManaAttribute(), MaxMP);
	if (MaxHP > OldMax && OldMax > 0.f) SetHealth(OldHealth + (MaxHP - OldMax)); else SetHealth(FMath::Min(OldHealth, MaxHP));
	if (MaxMP > OldMaxMana && OldMaxMana > 0.f) SetMana(OldMana + (MaxMP - OldMaxMana)); else SetMana(FMath::Min(OldMana, MaxMP));
	// Passive HP Regeneration decreased to 10% (UKWItemData::GlobalHpRegenScale = 0.10f)
	// Seraphina's regenerative passive boosts HP regen by +20% when hit multiple times and during her 3s 1-HP surge.
	const float HpRegenVal = (C.HpRegen + CurStr * 0.18f + It.HpRegen) * UKWItemData::GlobalHpRegenScale * (1.f + GetSeraphinaRegenPowerBonus());
	A->SetNumericAttributeBase(UKWAttributeSet::GetHealthRegenAttribute(), HpRegenVal);
	A->SetNumericAttributeBase(UKWAttributeSet::GetManaRegenAttribute(), C.MpRegen + CurInt * 0.14f + It.MpRegen);
	A->SetNumericAttributeBase(UKWAttributeSet::GetAttackDamageAttribute(), Atk);
	A->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), Armor);
	A->SetNumericAttributeBase(UKWAttributeSet::GetAttackIntervalAttribute(), Interval);
	A->SetNumericAttributeBase(UKWAttributeSet::GetAttackRangeAttribute(), KW_M(C.AttackRange));
	A->SetNumericAttributeBase(UKWAttributeSet::GetCritChanceAttribute(), UKWItemData::SoftCap(C.Crit + CurAgi * 0.0008f + It.Crit, UKWItemData::GetArchetypeMaxCritCap(Arch)));
	A->SetNumericAttributeBase(UKWAttributeSet::GetCritMultiplierAttribute(), FMath::Clamp(It.CritMult, 1.75f, UKWItemData::MaxCritMultiplier));
	A->SetNumericAttributeBase(UKWAttributeSet::GetCooldownReductionAttribute(), FMath::Min(UKWItemData::GetArchetypeMaxCdrCap(Arch), It.Cdr));
	A->SetNumericAttributeBase(UKWAttributeSet::GetSpellAmpAttribute(), UKWItemData::GetEffectiveSpellAmp(Arch, CurInt, It.SpellAmp));
	A->SetNumericAttributeBase(UKWAttributeSet::GetLifestealAttribute(), It.Lifesteal);
	A->SetNumericAttributeBase(UKWAttributeSet::GetSpellLifestealAttribute(), It.SpellLifesteal);
	const float IntMr = FMath::Min(0.20f, CurInt * 0.0006f);
	const float AuraMr = FMath::Clamp(NearbyAllyAuraArmor * 0.005f, 0.f, 0.25f);
	const float RawMr = 1.f - (1.f - 0.25f) * (1.f - IntMr) * (1.f - It.MagicResist) * (1.f - AuraMr);
	const float TeamMr = FMath::Min(0.30f, TeamArmorBonus * 0.005f);
	A->SetNumericAttributeBase(UKWAttributeSet::GetMagicResistAttribute(), 1.f - (1.f - FMath::Min(UKWItemData::GetArchetypeMaxMrCap(Arch), RawMr)) * (1.f - TeamMr));
	const float StrTenacity = FMath::Min(UKWItemData::GetArchetypeMaxTenacityCap(Arch), CurStr * 0.0012f + It.Tenacity);
	A->SetNumericAttributeBase(UKWAttributeSet::GetTenacityAttribute(), StrTenacity);
	A->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), MoveCm);
	GetCharacterMovement()->MaxWalkSpeed = MoveCm;
	MaxEnergyCapacity = (Level >= 9) ? 50 : ((Level >= 5) ? 40 : 30);
	CarriedEnergy = FMath::Clamp(CarriedEnergy, 0, MaxEnergyCapacity);
	if (HasAuthority())
	{
		RepOffSpecItemCount = OffSpecCnt;
		RepSkillDamageScale = DamageScale;
		RepBuffAttackSpeed = BuffAttackSpeed;
		// Buying or upgrading the shield item adds its new capacity at once; selling it removes the shield.
		MagicShield = FMath::Clamp(MagicShield + FMath::Max(0.f, It.MagicShield - MagicShieldMax), 0.f, It.MagicShield);
		MagicShieldMax = It.MagicShield;
		RepAtk = Atk;
		RepArmor = Armor;
		RepMagicResist = Attributes->GetMagicResist();
		RepMoveSpeed = MoveCm;
		RepCritChance = Attributes->GetCritChance();
		RepHealthRegen = Attributes->GetHealthRegen();
		RepManaRegen = Attributes->GetManaRegen();
		RepAttackRange = Attributes->GetAttackRange();
		SyncReplicatedVitals();
	}
}

void AKWHeroCharacter::AddXp(float Amount)
{
	if (bDead && Amount <= 0.f)
	{
		return;
	}
	if (Level >= UKWHeroData::MaxLevel || Amount <= 0.f)
	{
		return;
	}
	Xp += Amount;
	while (Level < UKWHeroData::MaxLevel && Xp >= UKWHeroData::XpToNextLevel(Level))
	{
		Xp -= UKWHeroData::XpToNextLevel(Level);
		LevelUp();
	}
	if (Level >= UKWHeroData::MaxLevel)
	{
		Xp = 0.f;
	}
}

void AKWHeroCharacter::LevelUp()
{
	Level++;
	SkillPoints++;
	RecomputeStats();
	if (!bDead)
	{
		Heal(GetMaxHealth() * 0.25f, this, false);
		RestoreMana(GetMaxMana() * 0.30f);
	}
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (!bDead)
		{
			Events->SpawnVfx(TEXT("NS_LevelUp"), GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator::ZeroRotator, KWColors::Hex(TEXT("FFC83D")), 1.f, KW_M(1.5f));
		}
		Events->OnHeroLevelUp.Broadcast(this, Level);
	}
	if (HasAuthority() && GetNetMode() != NM_Standalone)
	{
		if (AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr)
		{
			GS->MulticastHeroLevelUp(this, Level);
		}
	}
	const AKWHeroAIController* C = GetHeroController();
	if (bBot || (C && C->IsBrainEnabled()))
	{
		AutoLevelSkills();
	}
}

void AKWHeroCharacter::GrantOverdrive(float Seconds)
{
	const bool bWas = OverdriveRemaining > 0.f;
	OverdriveRemaining = FMath::Max(OverdriveRemaining, Seconds);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_Overdrive, 1);
	if (!bWas) RecomputeStats();
}

void AKWHeroCharacter::Awaken(float Seconds, float StatPct)
{
	const bool bWas = AwakeningRemaining > 0.f;
	AwakeningRemaining = FMath::Max(AwakeningRemaining, Seconds);
	AwakeningStatPct = FMath::Max(bWas ? AwakeningStatPct : 0.f, StatPct);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_Awakened, 1);
	RecomputeStats();
	// No aura effect here: Godot draws nothing on an awakened hero, and the white fire hid the whole body for 14 s. The buff shows as a status pill.
}

void AKWHeroCharacter::StartLimitBreak(float Seconds)
{
	LimitBreakRemaining = FMath::Max(LimitBreakRemaining, Seconds);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_LimitBreak, 1);
	UnstoppableRemaining = FMath::Max(UnstoppableRemaining, 0.5f);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_Unstoppable, 1);
	ClearStun();
	RecomputeStats();
}

void AKWHeroCharacter::AddLimitBreak(float Amount)
{
	LimitBreak = FMath::Clamp(LimitBreak + Amount, 0.f, 100.f);
}

void AKWHeroCharacter::AddLimitBreakFromDamage(float FinalDamage, bool bDealt)
{
	if (FinalDamage <= 0.f)
	{
		return;
	}
	LastCombatTime = GetWorld()->GetTimeSeconds();
	const float Rate = 1.f + (bLowHpPassive ? 0.20f : 0.f);
	AddLimitBreak((bDealt ? FinalDamage / 120.f : FinalDamage / 160.f) * Rate);
}

void AKWHeroCharacter::BeginGuard()
{
	GuardRemaining = 0.60f;
	PerfectParryRemaining = 0.22f;
	AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Guarding, 1);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::State_PerfectParry, 1);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (GuardVfx) { GuardVfx->DeactivateImmediate(); GuardVfx->ReleaseToPool(); }
		GuardVfx = Events->SpawnVfxAttached(TEXT("NS_Parry"), GetRootComponent(), KWColors::Hex(TEXT("FACC15")), 1.f, GetUnitRadius() * 2.f);
	}
}

void AKWHeroCharacter::OnPerfectParry(AKWUnitBase* Attacker)
{
	ReduceCooldown(EKWSkillSlot::Guard, 0.5f);
	AddLimitBreak(25.f);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Parry"), GetActorLocation(), GetActorRotation(), KWColors::Hex(TEXT("FACC15")), 1.4f, GetUnitRadius() * 2.f);
	}
}

void AKWHeroCharacter::SetIFrames(float Seconds)
{
	IFramesRemaining = FMath::Max(IFramesRemaining, Seconds);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::State_IFrames, 1);
}

void AKWHeroCharacter::SetInvulnerable(float Seconds)
{
	InvulnRemaining = FMath::Max(InvulnRemaining, Seconds);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Invulnerable, 1);
}

void AKWHeroCharacter::BeginRecall(float Seconds, bool bTicket)
{
	if (bDead || bIsJumpingFromPad)
	{
		return;
	}
	CancelScoreChannel(false);
	if (RecallVfx) { RecallVfx->DeactivateImmediate(); RecallVfx->ReleaseToPool(); RecallVfx = nullptr; }
	RecallRemaining = RecallTotal = Seconds;
	bRecallFromTicket = bTicket;
	bRepRecalling = true;
	AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Channeling, 1);
	// Channel: drop the current order so the order loop does not walk us out of it (moving cancels via IssueMove).
	if (AKWHeroAIController* HC = GetHeroController()) { HC->IssueStop(); }
	else if (AController* C = GetController()) { C->StopMovement(); }
	ClearDirectMove();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (UAnimMontage* M = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Recall"), ClassDef.Id))
		{
			// Looping: played locally on server and via reliable OnRep_Recalling on clients so an unreliable
			// multicast can never arrive after CancelRecall and leave Kachi_Recall_Loop stuck while walking.
			PlayUnitMontageLocal(M, 1.f, NAME_None, 0.2f);
		}
		RecallVfx = Events->SpawnVfxAttached(TEXT("NS_Recall_Loop"), GetRootComponent(), KWTeam::Color(TeamId), 1.f, GetUnitRadius() * 2.f);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::OnRep_Recalling()
{
	if (HasAuthority())
	{
		return;
	}
	if (bRepRecalling && !bDead)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			if (UAnimMontage* M = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Recall"), ClassDef.Id))
			{
				PlayUnitMontageLocal(M, 1.f, NAME_None, 0.2f);
			}
			if (!RecallVfx)
			{
				RecallVfx = Events->SpawnVfxAttached(TEXT("NS_Recall_Loop"), GetRootComponent(), KWTeam::Color(TeamId), 1.f, GetUnitRadius() * 2.f);
			}
		}
	}
	else
	{
		RecallRemaining = 0.f;
		if (RecallVfx) { RecallVfx->DeactivateImmediate(); RecallVfx->ReleaseToPool(); RecallVfx = nullptr; }
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			if (UAnimMontage* M = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Recall"), ClassDef.Id))
			{
				StopUnitMontageLocal(M, 0.2f);
			}
		}
	}
}

void AKWHeroCharacter::OnRep_RecallRemaining()
{
	if (!HasAuthority() && RecallRemaining <= 0.f && !bRepRecalling)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			if (UAnimMontage* M = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Recall"), ClassDef.Id))
			{
				StopUnitMontageLocal(M, 0.2f);
			}
		}
	}
}

void AKWHeroCharacter::CancelRecall()
{
	if (!bRepRecalling && RecallRemaining <= 0.f && !RecallVfx)
	{
		return;
	}
	bRepRecalling = false;
	RecallRemaining = 0.f;
	bRecallFromTicket = false;
	if (!bIsScoring)
	{
		AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Channeling, 0);
	}
	if (RecallVfx) { RecallVfx->DeactivateImmediate(); RecallVfx->ReleaseToPool(); RecallVfx = nullptr; }
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (UAnimMontage* M = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Recall"), ClassDef.Id))
		{
			StopUnitMontage(M, 0.2f);
		}
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

FVector AKWHeroCharacter::GetFountainLocation() const
{
	if (const AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
	{
		return GM->GetFountainLocation(TeamId);
	}
	return FVector(TeamId == KWTeam::Red ? -3820.f : 3820.f, 0.f, 0.f);
}

void AKWHeroCharacter::SetInFountain(bool bIn)
{
	if (bIn == bInFountain)
	{
		return;
	}
	bInFountain = bIn;
	if (bIn && !bDead)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			FountainVfx = Events->SpawnVfxAttached(TEXT("NS_Heal_Loop"), GetRootComponent(), KWColors::Hex(TEXT("34D399")), 1.f, GetUnitRadius() * 2.f);
		}
	}
	else if (FountainVfx)
	{
		FountainVfx->Deactivate();
		FountainVfx->ReleaseToPool();
		FountainVfx = nullptr;
	}
}

void AKWHeroCharacter::OnDamaged(const FKWDamageEvent& Event)
{
	Super::OnDamaged(Event);
	LastCombatTime = GetWorld()->GetTimeSeconds();
	if (Event.Instigator && Event.Instigator->IsHero() && Event.Instigator->GetTeam() != TeamId && !Event.bDamageOverTime)
	{
		LastHeroDamageTime = LastCombatTime;
		if (AKWHeroCharacter* AttackerHero = Cast<AKWHeroCharacter>(Event.Instigator))
		{
			AKWDefenseTower::NotifyHeroDamagedByHero(GetWorld(), AttackerHero, this);
		}
	}
	if (Event.Amount > 0.f)
	{
		CancelRecall();
	}
	// Pokémon UNITE scoring vulnerability: taking ANY enemy damage interrupts an active scoring channel!
	if (bIsScoring && Event.Type != EKWDamageType::Heal && Event.Instigator && Event.Instigator->GetTeam() != TeamId
		&& (Event.Amount > 0.f || Event.ShieldAbsorbed > 0.f))
	{
		CancelScoreChannel(true);
	}
	// Kachi Seraphina Passive — Prism Resilience: each enemy hit grants +3% Defense (stacking up to 20x / +60%, 6s)
	// and hitting her multiple times (2+ hits) boosts her Regenerative Power by +20%.
	OnPassiveDamaged(Event);
	if (HasAuthority() && !bDead && ClassDef.Id == TEXT("seraphina") && !Event.bDamageOverTime
		&& Event.Type != EKWDamageType::Heal && Event.Instigator && Event.Instigator->GetTeam() != TeamId
		&& (Event.Amount > 0.f || Event.ShieldAbsorbed > 0.f))
	{
		const int32 PrevStacks = (SeraphinaDefStackTimer > 0.f) ? SeraphinaDefStacks : 0;
		SeraphinaDefStacks = FMath::Clamp(PrevStacks + 1, 1, 20);
		SeraphinaDefStackTimer = 6.0f;
		RecomputeStats();
		if (PrevStacks < 2 && SeraphinaDefStacks >= 2)
		{
			NotifyOwnerToast(FText::FromString(TEXT("PRISM RESILIENCE: +3% DEF/HIT  \u00B7  +20% REGEN POWER!")));
		}
		ForceNetUpdate();
	}
}

float AKWHeroCharacter::GetTeleportCooldownRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, (float)(TeleportReadyTime - GetSyncedTime())) : 0.f;
}

float AKWHeroCharacter::GetSecondsSinceHeroDamage() const
{
	return GetWorld() ? (float)(GetWorld()->GetTimeSeconds() - LastHeroDamageTime) : 999.f;
}

float AKWHeroCharacter::GetNetWorth() const
{
	return Items ? Items->GetGold() + Items->GetItemValue() : 0.f;
}

void AKWHeroCharacter::EndInvisibility()
{
	if (InvisibleRemaining > 0.f && HasAuthority())
	{
		InvisibleRemaining = 0.f;
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::ApplyRune(FName RuneId)
{
	if (bDead)
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (RuneId == TEXT("haste"))
	{
		HasteRemaining = 20.f;
		if (!HasteVfx && Events)
		{
			HasteVfx = Events->SpawnVfxAttached(TEXT("NS_RuneHaste_Loop"), GetRootComponent(), KWColors::Hex(TEXT("EF4444")), GetVfxBodyScale(), GetUnitRadius() * 2.f);
		}
	}
	else if (RuneId == TEXT("double_damage"))
	{
		DoubleDamageRemaining = 25.f;
		if (!DoubleDamageVfx && Events)
		{
			DoubleDamageVfx = Events->SpawnVfxAttached(TEXT("NS_RuneDoubleDamage_Loop"), GetRootComponent(), KWColors::Hex(TEXT("3B82F6")), GetVfxBodyScale(), GetUnitRadius() * 2.f);
		}
	}
	else if (RuneId == TEXT("regen"))
	{
		RuneRegenRemaining = 25.f;
		RuneRegenFrom = GetWorld()->GetTimeSeconds();
	}
	else if (RuneId == TEXT("invisible"))
	{
		InvisibleRemaining = 30.f;
		ForceNetUpdate();
	}
	RecomputeStats();
}

bool AKWHeroCharacter::ResolveGroundedBlinkDest(const FVector& WantedCenter, FVector& OutCenter) const
{
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!Nav)
	{
		return false;
	}
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector FromFeet = GetActorLocation() - FVector(0.f, 0.f, Half);
	// Query at feet height with a small vertical extent: hidden blocker tops (>= 320 cm above the floor) carry their own
	// nav islands, and a tall extent from the capsule centre used to land heroes on top of walls.
	FNavLocation StartNav;
	if (!Nav->ProjectPointToNavigation(FromFeet, StartNav, FVector(60.f, 60.f, 150.f))
		&& !Nav->ProjectPointToNavigation(FromFeet, StartNav, FVector(250.f, 250.f, 150.f))) // pushed off the edge by a knockback or a crowd
	{
		return false;
	}
	// Walk the connected navmesh toward the target and stop at the first edge (blocker footprint) instead of hopping across.
	FVector WantFeet(WantedCenter.X, WantedCenter.Y, StartNav.Location.Z);
	if (UKWCombat::ArenaBounds.bIsValid)
	{
		WantFeet.X = FMath::Clamp(WantFeet.X, UKWCombat::ArenaBounds.Min.X + 80.0, UKWCombat::ArenaBounds.Max.X - 80.0);
		WantFeet.Y = FMath::Clamp(WantFeet.Y, UKWCombat::ArenaBounds.Min.Y + 80.0, UKWCombat::ArenaBounds.Max.Y - 80.0);
	}
	auto WalkToward = [&](const FVector& Want)
	{
		FVector End = Want;
		if (UNavigationSystemV1::NavigationRaycast(World, StartNav.Location, Want, End, nullptr, GetController()))
		{
			// Nav edges sit AgentRadius from the blocker but the capsule is wider; back off so the hero does not overlap it.
			const FVector Back = (StartNav.Location - End).GetSafeNormal2D();
			End += Back * FMath::Min(Radius, static_cast<float>(FVector::Dist2D(StartNav.Location, End)));
		}
		return End;
	};
	FVector EndFeet = WalkToward(WantFeet);
	// Right against a wall or a map edge the straight line ends at once: slide along it, up to 60 degrees off the aim.
	const FVector WantDelta = WantFeet - StartNav.Location;
	const float WantDist = WantDelta.Size2D();
	float Best = FVector::Dist2D(StartNav.Location, EndFeet);
	const float Enough = FMath::Min(200.f, WantDist * 0.5f);
	for (const float Turn : { 20.f, -20.f, 40.f, -40.f, 60.f, -60.f })
	{
		if (Best >= Enough)
		{
			break;
		}
		const FVector Slide = WalkToward(StartNav.Location + WantDelta.RotateAngleAxis(Turn, FVector::UpVector));
		if (const float Len = FVector::Dist2D(StartNav.Location, Slide); Len > Best)
		{
			Best = Len;
			EndFeet = Slide;
		}
	}
	FNavLocation EndNav;
	if (!Nav->ProjectPointToNavigation(EndFeet, EndNav, FVector(60.f, 60.f, 250.f)))
	{
		return false;
	}
	OutCenter = EndNav.Location + FVector(0.f, 0.f, Half);
	return FVector::DistSquared2D(OutCenter, GetActorLocation()) > FMath::Square(30.f);
}

bool AKWHeroCharacter::BlinkTo(const FVector& Target, float MaxDistCm, bool bVfx)
{
	if (bDead || IsStunned() || bIsJumpingFromPad)
	{
		return false;
	}
	CancelScoreChannel(false);
	const FVector From = GetActorLocation();
	FVector Dir = (Target - From) * FVector(1, 1, 0);
	float Dist = Dir.Size();
	Dir = Dist > 10.f ? Dir / Dist : GetActorForwardVector().GetSafeNormal2D();
	Dist = FMath::Clamp(Dist, 100.f, MaxDistCm);
	FVector Dest;
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!ResolveGroundedBlinkDest(From + Dir * Dist, Dest))
	{
		return false;
	}
	CancelRecall();
	ClearForcedMove();
	if (AController* C = GetController()) { C->StopMovement(); }
	// Old game: a blink drops the move order but keeps chasing an attack target.
	if (AKWHeroAIController* HC = GetHeroController()) { HC->ClearMoveOrder(); }
	FaceLocation(Dest);
	TeleportTo(Dest, GetActorRotation(), false, false);
	GroundMovementAfterTeleport();
	if (UKWEventsSubsystem* Events = bVfx ? UKWEventsSubsystem::Get(this) : nullptr)
	{
		const FVector Feet(0, 0, Half);
		const FVector End = GetActorLocation() - Feet;
		Events->SpawnVfx(TEXT("NS_FlashStep"), From - Feet, Dir.Rotation(), KWColors::Hex(TEXT("7EF4FF")), 1.1f, GetUnitRadius() * 2.f, &End);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
	return true;
}

void AKWHeroCharacter::AddHealOverTime(float Total, float Seconds)
{
	if (Seconds <= 0.f || Total <= 0.f)
	{
		return;
	}
	const float Remaining = HotRemaining > 0.f ? HotRate * HotRemaining : 0.f;
	HotRemaining = FMath::Max(HotRemaining, Seconds);
	HotRate = (Remaining + Total) / HotRemaining;
}

void AKWHeroCharacter::TeleportViaPad(const FVector& Destination, float CooldownSeconds)
{
	if (bDead)
	{
		return;
	}
	CancelRecall();
	CancelScoreChannel(false);
	ClearForcedMove();
	const FVector From = GetFeetLocation();
	if (AKWHeroAIController* HC = GetHeroController()) { HC->IssueStop(); }
	ClearDirectMove();
	TeleportTo(Destination + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f), GetActorRotation(), false, false);
	GroundMovementAfterTeleport();
	TeleportReadyTime = GetSyncedTime() + CooldownSeconds;
	if (AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this))
	{
		Fow->ForceRefresh();
	}
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_FlashStep"), From, FRotator::ZeroRotator, KWTeam::Color(TeamId), 1.2f, GetUnitRadius() * 2.f, &Destination);
		Events->SpawnVfx(TEXT("NS_Respawn"), Destination, FRotator::ZeroRotator, KWTeam::Color(TeamId), 0.8f, KW_M(1.5f));
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::OnStunChanged(bool bStunned)
{
	if (bStunned)
	{
		SkillAnimLockUntil = 0.0;
		if (HasAuthority())
		{
			CancelRecall();
			if (bIsScoring)
			{
				CancelScoreChannel(true);
			}
		}
		if (!bDead)
		{
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				if (UAnimMontage* M = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Stun"), ClassDef.Id))
				{
					// Play locally on server and via reliable OnRep_Stunned on clients so an unreliable multicast
					// can never arrive late after stun ends and lock the hero in Kachi_Stun_Loop while walking.
					PlayUnitMontageLocal(M, 1.f, NAME_None, -1.f);
				}
			}
		}
	}
	else
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			if (UAnimMontage* M = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Stun"), ClassDef.Id))
			{
				StopUnitMontage(M, 0.15f);
			}
		}
	}
}

void AKWHeroCharacter::ApplyTint(const FLinearColor& Tint)
{
	Super::ApplyTint(Tint);
	if (ClassEquipment)
	{
		ClassEquipment->SetTeamColor(Tint);
	}
}

void AKWHeroCharacter::Die(AKWUnitBase* Killer)
{
	if (bDead)
	{
		return;
	}
	// Aegis Backup Core revive token (dropped by World Boss): triggers 3s stasis + 100% HP/MP in-place resurrection!
	// Dying while holding Aegis still counts as a death and awards kill points/bounty to the enemy.
	if (AKWBossDropItem::TryTriggerAegisRevive(this, Killer))
	{
		return;
	}
	PairingSynergyMask = 0;
	ResetPassive();
	CancelRecall();
	CancelScoreChannel(false);
	if (bIsJumpingFromPad)
	{
		bIsJumpingFromPad = false;
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->SetMovementMode(MOVE_Walking);
		}
	}
	bOnJumpPad = false;
	SetInFountain(false);
	Super::Die(Killer);
	OverdriveRemaining = AwakeningRemaining = LimitBreakRemaining = 0.f;
	GuardRemaining = PerfectParryRemaining = IFramesRemaining = InvulnRemaining = UnstoppableRemaining = StunImmuneRemaining = 0.f;
	HasteRemaining = DoubleDamageRemaining = HotRemaining = RuneRegenRemaining = InvisibleRemaining = 0.f;
	DivineDefenseBonus = DivineDefenseRemaining = 0.f;
	SeraphinaDefStacks = 0;
	SeraphinaDefStackTimer = SeraphinaFatalRegenRemaining = SeraphinaFatalGraceRemaining = 0.f;
	FortressDrRemaining = 0.f;
	if (ClassRing) ClassRing->SetVisibility(false);
	if (HasteVfx) { HasteVfx->DeactivateImmediate(); HasteVfx->ReleaseToPool(); HasteVfx = nullptr; }
	if (DoubleDamageVfx) { DoubleDamageVfx->DeactivateImmediate(); DoubleDamageVfx->ReleaseToPool(); DoubleDamageVfx = nullptr; }
	const FGameplayTag ClearTags[] = { KWTags::Buff_Overdrive, KWTags::Buff_Awakened, KWTags::Buff_LimitBreak, KWTags::Buff_Unstoppable, KWTags::Buff_StunImmune,
		KWTags::State_Guarding, KWTags::State_PerfectParry, KWTags::State_IFrames, KWTags::State_Invulnerable };
	for (const FGameplayTag& T : ClearTags)
	{
		AbilitySystem->SetLooseGameplayTagCount(T, 0);
	}
	if (AuraVfx) { AuraVfx->DeactivateImmediate(); AuraVfx->ReleaseToPool(); AuraVfx = nullptr; }
	if (GuardVfx) { GuardVfx->DeactivateImmediate(); GuardVfx->ReleaseToPool(); GuardVfx = nullptr; }
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	UAnimMontage* DeathMontage = Events ? Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Death"), ClassDef.Id) : nullptr;
	if (!DeathMontage || !PlayUnitMontage(DeathMontage))
	{
		EnableRagdoll();
	}
	if (Events)
	{
		Events->SpawnVfx(TEXT("NS_Death"), GetFeetLocation(), FRotator::ZeroRotator, KWTeam::Color(TeamId), 1.f, KW_M(1.5f));
	}
	HideCorpseTimer = 3.0f;
}

void AKWHeroCharacter::OnRep_Dead()
{
	Super::OnRep_Dead();
	if (bDead)
	{
		if (ClassRing) ClassRing->SetVisibility(false);
		if (AuraVfx) { AuraVfx->DeactivateImmediate(); AuraVfx->ReleaseToPool(); AuraVfx = nullptr; }
		if (GuardVfx) { GuardVfx->DeactivateImmediate(); GuardVfx->ReleaseToPool(); GuardVfx = nullptr; }
		if (HasteVfx) { HasteVfx->DeactivateImmediate(); HasteVfx->ReleaseToPool(); HasteVfx = nullptr; }
		if (DoubleDamageVfx) { DoubleDamageVfx->DeactivateImmediate(); DoubleDamageVfx->ReleaseToPool(); DoubleDamageVfx = nullptr; }
		if (RecallVfx) { RecallVfx->DeactivateImmediate(); RecallVfx->ReleaseToPool(); RecallVfx = nullptr; }
		if (ScoreVfx) { ScoreVfx->DeactivateImmediate(); ScoreVfx->ReleaseToPool(); ScoreVfx = nullptr; }
	}
	else
	{
		HideCorpseTimer = 0.f;
		SkillAnimLockUntil = 0.0;
		if (ClassRing) ClassRing->SetVisibility(true);
		if (ClassEquipment)
		{
			if (USkeletalMeshComponent* Armor = ClassEquipment->GetArmorComponent())
			{
				Armor->SetLeaderPoseComponent(GetMesh(), true);
				Armor->RefreshBoneTransforms();
			}
		}
	}
}

void AKWHeroCharacter::Respawn(const FVector& Location, const FRotator& Rotation)
{
	HideCorpseTimer = 0.f;
	SkillAnimLockUntil = 0.0;
	SetActorHiddenInGame(false);
	ResetVisualPoseAfterRespawn();
	if (ClassEquipment)
	{
		if (USkeletalMeshComponent* Armor = ClassEquipment->GetArmorComponent())
		{
			Armor->SetLeaderPoseComponent(GetMesh(), true);
		}
	}
	SetDeadState(false);
	ResetPassive();
	bOnJumpPad = false;
	bIsJumpingFromPad = false;
	JumpPadCooldownRemaining = 0.f;
	DivineDefenseBonus = DivineDefenseRemaining = 0.f;
	SeraphinaDefStacks = 0;
	SeraphinaDefStackTimer = SeraphinaFatalRegenRemaining = SeraphinaFatalGraceRemaining = SeraphinaFatalCooldownRemaining = 0.f;
	BlazeEmberCooldownRemaining = 0.f;
	FortressDrRemaining = 0.f;
	if (ClassRing) ClassRing->SetVisibility(true);
	TeleportTo(Location, Rotation, false, true);
	RecomputeStats();
	SetHealth(GetMaxHealth());
	SetMana(GetMaxMana());
	SetInvulnerable(1.0f);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), Location - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator::ZeroRotator, KWTeam::Color(TeamId), 1.f, KW_M(2.f));
		Events->OnHeroRespawn.Broadcast(this);
	}
	if (AKWHeroAIController* C = GetHeroController())
	{
		C->OnHeroRespawned();
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::UpdateBuffs(float Dt)
{
	bool bRecompute = false;
	auto TickTimer = [&](float& T, const FGameplayTag& Tag, bool bStat)
	{
		if (T > 0.f)
		{
			T -= Dt;
			if (T <= 0.f)
			{
				T = 0.f;
				AbilitySystem->SetLooseGameplayTagCount(Tag, 0);
				bRecompute |= bStat;
				return true;
			}
		}
		return false;
	};
	TickTimer(OverdriveRemaining, KWTags::Buff_Overdrive, true);
	if (TickTimer(AwakeningRemaining, KWTags::Buff_Awakened, true))
	{
		if (AuraVfx) { AuraVfx->Deactivate(); AuraVfx->ReleaseToPool(); AuraVfx = nullptr; }
	}
	TickTimer(LimitBreakRemaining, KWTags::Buff_LimitBreak, true);
	if (TickTimer(GuardRemaining, KWTags::State_Guarding, false))
	{
		if (GuardVfx) { GuardVfx->Deactivate(); GuardVfx->ReleaseToPool(); GuardVfx = nullptr; }
	}
	TickTimer(PerfectParryRemaining, KWTags::State_PerfectParry, false);
	TickTimer(IFramesRemaining, KWTags::State_IFrames, false);
	TickTimer(InvulnRemaining, KWTags::State_Invulnerable, false);
	TickTimer(UnstoppableRemaining, KWTags::Buff_Unstoppable, false);
	TickTimer(StunImmuneRemaining, KWTags::Buff_StunImmune, false);
	bRecompute |= UpdatePassive(Dt);

	// Power runes
	if (HasteRemaining > 0.f)
	{
		HasteRemaining -= Dt;
		if (HasteRemaining <= 0.f)
		{
			HasteRemaining = 0.f;
			bRecompute = true;
			if (HasteVfx) { HasteVfx->Deactivate(); HasteVfx->ReleaseToPool(); HasteVfx = nullptr; }
		}
	}
	if (RuneRegenRemaining > 0.f)
	{
		RuneRegenRemaining = FMath::Max(0.f, RuneRegenRemaining - Dt);
		if (HasAuthority())
		{
			const bool bFull = GetHealth() >= GetMaxHealth() && GetMana() >= GetMaxMana();
			if (LastHeroDamageTime > RuneRegenFrom || bFull)
			{
				RuneRegenRemaining = 0.f;
			}
			else
			{
				Heal(GetMaxHealth() * 0.05f * Dt, this, false);
				RestoreMana(GetMaxMana() * 0.05f * Dt);
			}
		}
	}
	InvisibleRemaining = FMath::Max(0.f, InvisibleRemaining - Dt);
	if (DoubleDamageRemaining > 0.f)
	{
		DoubleDamageRemaining -= Dt;
		if (DoubleDamageRemaining <= 0.f)
		{
			DoubleDamageRemaining = 0.f;
			bRecompute = true;
			if (DoubleDamageVfx) { DoubleDamageVfx->Deactivate(); DoubleDamageVfx->ReleaseToPool(); DoubleDamageVfx = nullptr; }
		}
	}
	// Kachi Seraphina Ultimate (+9999 Team Defense for 3s) & Innate Passives (stacking +3% DEF/hit + 1-HP 20% 3s regen surge)
	if (DivineDefenseRemaining > 0.f)
	{
		DivineDefenseRemaining -= Dt;
		if (DivineDefenseRemaining <= 0.f)
		{
			DivineDefenseRemaining = 0.f;
			DivineDefenseBonus = 0.f;
			bRecompute = true;
		}
	}
	if (SeraphinaDefStackTimer > 0.f)
	{
		SeraphinaDefStackTimer -= Dt;
		if (SeraphinaDefStackTimer <= 0.f)
		{
			SeraphinaDefStackTimer = 0.f;
			SeraphinaDefStacks = 0;
			bRecompute = true;
		}
	}
	if (SeraphinaFatalGraceRemaining > 0.f)
	{
		SeraphinaFatalGraceRemaining = FMath::Max(0.f, SeraphinaFatalGraceRemaining - Dt);
	}
	if (SeraphinaFatalCooldownRemaining > 0.f)
	{
		SeraphinaFatalCooldownRemaining = FMath::Max(0.f, SeraphinaFatalCooldownRemaining - Dt);
	}
	if (BlazeEmberCooldownRemaining > 0.f)
	{
		BlazeEmberCooldownRemaining = FMath::Max(0.f, BlazeEmberCooldownRemaining - Dt);
	}
	if (MagicShield < MagicShieldMax)
	{
		MagicShieldRecharge -= Dt;
		if (MagicShieldRecharge <= 0.f)
		{
			MagicShield = MagicShieldMax;
		}
	}
	if (FortressDrRemaining > 0.f)
	{
		FortressDrRemaining = FMath::Max(0.f, FortressDrRemaining - Dt);
	}
	if (SeraphinaFatalRegenRemaining > 0.f)
	{
		const float Step = FMath::Min(Dt, SeraphinaFatalRegenRemaining);
		SeraphinaFatalRegenRemaining -= Step;
		// Active regenerative surge: restores 20% Max HP smoothly over 3 seconds (in addition to +20% regenerative power).
		const float SurgeHeal = GetMaxHealth() * 0.20f * (Step / 3.0f);
		if (SurgeHeal > 0.f)
		{
			Heal(SurgeHeal, this, false);
		}
		if (SeraphinaFatalRegenRemaining <= 0.f)
		{
			SeraphinaFatalRegenRemaining = 0.f;
			bRecompute = true;
		}
	}
	// Heal over time (healing potion)
	if (HotRemaining > 0.f)
	{
		const float Step = FMath::Min(Dt, HotRemaining);
		HotRemaining -= Step;
		Heal(HotRate * Step, this, false);
	}

	if (RecallRemaining > 0.f)
	{
		RecallRemaining -= Dt;
		if (RecallRemaining <= 0.f)
		{
			if (bRecallFromTicket && Items && HasAuthority())
			{
				Items->OnTicketRecallFinished();
			}
			CancelRecall();
			ClearForcedMove();
			const FVector Dest = GetFountainLocation() + FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-150.f, 150.f), GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 10.f);
			TeleportTo(Dest, GetActorRotation(), false, false);
			GroundMovementAfterTeleport();
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				Events->SpawnVfx(TEXT("NS_Respawn"), Dest, FRotator::ZeroRotator, KWTeam::Color(TeamId), 1.f, KW_M(2.f));
			}
		}
	}

	// Limit Break decay: 2 %/s after 12 s out of combat.
	if (LimitBreak > 0.f && GetWorld()->GetTimeSeconds() - LastCombatTime > 12.0)
	{
		LimitBreak = FMath::Max(0.f, LimitBreak - 2.f * Dt);
	}

	// Kachi Blaze innate "Overdrive Chakra": missing HP/s scaled by GlobalHpRegenScale (10%); below 35 % HP +25 % AS and +20 % LB charge.
	if (ClassDef.Id == TEXT("kachi"))
	{
		const float Pct = (Level >= 20 ? 0.025f : Level >= 10 ? 0.02f : 0.015f) * UKWItemData::GlobalHpRegenScale;
		const float Missing = GetMaxHealth() - GetHealth();
		if (Missing > 0.f)
		{
			SetHealth(GetHealth() + Missing * Pct * GetHealMultiplier() * Dt);
		}
		const bool bLow = GetHealthPct() < 0.35f;
		if (bLow != bLowHpPassive)
		{
			bLowHpPassive = bLow;
			bRecompute = true;
		}
	}
	UpdatePairingSynergy(Dt);
	TickItemEffects(Dt);
	if (bRecompute)
	{
		RecomputeStats();
	}
}

void AKWHeroCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Old game: an attack / skill clip owns the body only for a short lock; after it, moving replaces it with run / idle
	// (all montages are full body on DefaultSlot). Runs on every machine: montages are local, the cut time came with the multicast.
	if (MoveCancelMontage.IsValid() && GetWorld()->GetTimeSeconds() >= MoveCancelAt)
	{
		UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
		UAnimMontage* M = MoveCancelMontage.Get();
		if (!Anim || !Anim->Montage_IsPlaying(M))
		{
			MoveCancelMontage = nullptr;
			MoveCancelAt = 0.0;
		}
		else if (GetVelocity().SizeSquared2D() > FMath::Square(120.f))
		{
			Anim->Montage_Stop(0.12f, M);
			MoveCancelMontage = nullptr;
			MoveCancelAt = 0.0;
			SkillAnimLockUntil = 0.0; // the skill clip is gone, so basic attacks may play again
		}
	}
	if (!HasAuthority() && RecallRemaining > 0.f)
	{
		RecallRemaining = FMath::Max(0.f, RecallRemaining - DeltaSeconds);
	}
	// Animation & movement-mode recovery watchdog (runs on both Server and Clients):
	// Prevents looping full-body montages (AM_Kachi_Stun / AM_Kachi_Recall / AM_Kachi_Death) or stale
	// MOVE_Flying / MOVE_Falling modes from overriding locomotion so the hero never slides across the ground.
	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		if (UAnimMontage* ActiveM = Anim->GetCurrentActiveMontage())
		{
			static const FName StunMontageName(TEXT("AM_Kachi_Stun"));
			static const FName RecallMontageName(TEXT("AM_Kachi_Recall"));
			static const FName DeathMontageName(TEXT("AM_Kachi_Death"));
			static const FName HitReactMontageName(TEXT("AM_Kachi_HitReact"));
			const FName ActiveName = ActiveM->GetFName();
			if (ActiveName == StunMontageName && !IsStunned())
			{
				Anim->Montage_Stop(0.15f, ActiveM);
			}
			else if (ActiveName == RecallMontageName && !IsRecalling())
			{
				Anim->Montage_Stop(0.15f, ActiveM);
			}
			else if (ActiveName == DeathMontageName && !bDead)
			{
				Anim->Montage_Stop(0.f, ActiveM);
			}
			else if (ActiveName == HitReactMontageName && !bDead && GetVelocity().SizeSquared2D() > FMath::Square(120.f))
			{
				Anim->Montage_Stop(0.12f, ActiveM);
			}
		}
	}
	if (!bDead && !bIsJumpingFromPad)
	{
		if (UCharacterMovementComponent* HeroMove = GetCharacterMovement())
		{
			if (HeroMove->MovementMode == MOVE_Flying)
			{
				HeroMove->SetMovementMode(MOVE_Walking);
			}
			else if (HasAuthority() && HeroMove->MovementMode == MOVE_Falling && FMath::Abs(HeroMove->Velocity.Z) < 15.f && HeroMove->UpdatedComponent)
			{
				HeroMove->FindFloor(HeroMove->UpdatedComponent->GetComponentLocation(), HeroMove->CurrentFloor, false);
				if (HeroMove->CurrentFloor.IsWalkableFloor() && HeroMove->CurrentFloor.FloorDist <= 45.f)
				{
					HeroMove->SetMovementMode(MOVE_Walking);
				}
			}
		}
	}
	if (!HasAuthority())
	{
		return;
	}
	if (bDead)
	{
		if (HideCorpseTimer > 0.f)
		{
			HideCorpseTimer -= DeltaSeconds;
			if (HideCorpseTimer <= 0.f)
			{
				SetActorHiddenInGame(true);
			}
		}
		return;
	}
	UpdateBuffs(DeltaSeconds);
	UpdateUniteSystems(DeltaSeconds);
	// Safety net: hidden BlockAll nav cutters (engine Cube/Cylinder from a04 blocker()) get walkable nav islands on top.
	// A hero standing on one is dropped back to the floor below.
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const UStaticMeshComponent* FloorSM = (Move && !bIsJumpingFromPad && Move->IsMovingOnGround())
		? Cast<UStaticMeshComponent>(Move->CurrentFloor.HitResult.GetComponent()) : nullptr;
	if (FloorSM && FloorSM->GetOwner() && FloorSM->GetOwner()->IsHidden() && FloorSM->GetStaticMesh()
		&& FloorSM->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine/BasicShapes/")))
	{
		const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, Half);
		// Blockers stand on the floor: query nav at the blocker's base (no trace, so overlapping neighbours are never hit).
		const FBox B = FloorSM->Bounds.GetBox();
		const float Reach = FMath::Max(400.f, static_cast<float>(B.GetExtent().Size2D()) + 100.f);
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		FNavLocation Ground;
		if (Nav && Nav->ProjectPointToNavigation(FVector(Feet.X, Feet.Y, B.Min.Z), Ground, FVector(Reach, Reach, 100.f)))
		{
			if (AKWHeroAIController* HC = GetHeroController()) { HC->IssueStop(); }
			TeleportTo(Ground.Location + FVector(0.f, 0.f, Half), GetActorRotation(), false, false);
			ForceNetUpdate();
		}
	}
}

// =====================================================================================================================
// Pokémon UNITE Scoring, Aeos Energy, Friendly Goal Zone Buffs & Base Jump Pad Parabolic Launch
// =====================================================================================================================

void AKWHeroCharacter::NotifyOwnerToast(const FText& Message) const
{
	if (Message.IsEmpty())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (World)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
			{
				if (PC->GetHero() == this)
				{
					PC->ClientToast(Message);
					return;
				}
			}
		}
	}
	if (bPlayerHero)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->Toast(Message);
		}
	}
}

void AKWHeroCharacter::SetOnJumpPad(bool bInOnPad)
{
	if (bOnJumpPad != bInOnPad)
	{
		bOnJumpPad = bInOnPad;
		if (HasAuthority())
		{
			ForceNetUpdate();
		}
	}
}

AKWGoalZone* AKWHeroCharacter::FindScorableEnemyGoal(FText* OutBlocker) const
{
	if (OutBlocker)
	{
		*OutBlocker = FText::GetEmpty();
	}
	const UWorld* World = GetWorld();
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	if (!GS || !GS->IsUniteMode())
	{
		return nullptr;
	}
	const AKWArenaDirector* Dir = GS->GetArenaDirector();
	if (!Dir)
	{
		return nullptr;
	}

	const FVector Loc = GetActorLocation();
	const TArray<TObjectPtr<AKWGoalZone>>& Goals = Dir->GetGoalZones();
	AKWGoalZone* Candidate = nullptr;
	for (AKWGoalZone* G : Goals)
	{
		if (G && IsValid(G) && !G->IsBroken() && G->GetTeam() != TeamId && G->IsPointInside(Loc))
		{
			Candidate = G;
			break;
		}
	}
	if (!Candidate)
	{
		return nullptr;
	}

	const uint8 GoalTeam = Candidate->GetTeam();
	const int32 Tier = Candidate->GetGoalTier();
	if (Tier <= 1)
	{
		return Candidate;
	}

	if (Tier == 2)
	{
		// Tier 2 Inner Goal unlocks once the same-lane Tier 1 Outer Goal is broken
		for (AKWGoalZone* Other : Goals)
		{
			if (Other && IsValid(Other) && Other->GetTeam() == GoalTeam && Other->GetLaneId() == Candidate->GetLaneId()
				&& Other->GetGoalTier() == 1 && !Other->IsBroken())
			{
				if (OutBlocker)
				{
					*OutBlocker = NSLOCTEXT("KW", "GoalLockedTier1", "Break the Outer (T1) Goal in this lane first!");
				}
				return nullptr;
			}
		}
		return Candidate;
	}

	// Tier 3 Home Base Goal unlocks once at least one enemy Tier 2 Inner Goal is broken
	int32 TotalT2 = 0;
	int32 BrokenT2 = 0;
	for (AKWGoalZone* Other : Goals)
	{
		if (Other && IsValid(Other) && Other->GetTeam() == GoalTeam && Other->GetGoalTier() == 2)
		{
			++TotalT2;
			if (Other->IsBroken())
			{
				++BrokenT2;
			}
		}
	}
	if (TotalT2 > 0 && BrokenT2 == 0)
	{
		if (OutBlocker)
		{
			*OutBlocker = NSLOCTEXT("KW", "GoalLockedBase", "Break an Inner (T2) Goal before scoring in the Enemy Base!");
		}
		return nullptr;
	}
	return Candidate;
}

int32 AKWHeroCharacter::AddCarriedEnergy(int32 Amount)
{
	if (!HasAuthority() || bDead || Amount <= 0)
	{
		return 0;
	}
	const int32 Space = FMath::Max(0, MaxEnergyCapacity - CarriedEnergy);
	const int32 Added = FMath::Min(Amount, Space);
	if (Added > 0)
	{
		CarriedEnergy += Added;
		ForceNetUpdate();
	}
	return Added;
}

int32 AKWHeroCharacter::DropHalfEnergyOnDeath()
{
	if (!HasAuthority())
	{
		return 0;
	}
	UWorld* World = GetWorld();
	const AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	if (!GS || !GS->IsUniteMode() || CarriedEnergy <= 0)
	{
		return 0;
	}
	const int32 RawDrop = FMath::Max(CarriedEnergy > 0 ? 2 : 0, CarriedEnergy / 2);
	const int32 Dropped = FMath::Min(CarriedEnergy, RawDrop);
	CarriedEnergy = FMath::Max(0, CarriedEnergy - Dropped);

	const FVector DropOrigin = GetFeetLocation();
	int32 Remaining = Dropped;
	const int32 MaxChunk = (Dropped >= 12) ? FMath::Max(4, FMath::CeilToInt((float)Dropped / 3.f)) : 6;
	while (Remaining > 0)
	{
		const int32 Chunk = FMath::Min(Remaining, MaxChunk);
		AKWEnergyOrb::SpawnEnergyOrb(World, DropOrigin, Chunk);
		Remaining -= Chunk;
	}
	ForceNetUpdate();
	return Dropped;
}

bool AKWHeroCharacter::StartScoreChannel()
{
	if (!HasAuthority() || bDead || bIsScoring || bIsJumpingFromPad || IsStunned() || IsInForcedMove())
	{
		return false;
	}
	UWorld* World = GetWorld();
	AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	if (!GS || !GS->IsUniteMode() || GS->GetPhase() != EKWMatchPhase::Active)
	{
		return false;
	}
	if (CarriedEnergy <= 0)
	{
		NotifyOwnerToast(NSLOCTEXT("KW", "NoEnergyToScore", "Collect Aeos Energy from wild monsters before scoring!"));
		return false;
	}

	FText Blocker;
	AKWGoalZone* Goal = FindScorableEnemyGoal(&Blocker);
	if (!Goal)
	{
		if (!Blocker.IsEmpty())
		{
			NotifyOwnerToast(Blocker);
		}
		return false;
	}

	// Base channel duration scaled by Aeos Energy carried
	float BaseDur = 3.85f;
	if (CarriedEnergy <= 5)       { BaseDur = 0.65f; }
	else if (CarriedEnergy <= 15) { BaseDur = 1.25f; }
	else if (CarriedEnergy <= 30) { BaseDur = 2.20f; }
	else if (CarriedEnergy <= 40) { BaseDur = 3.00f; }

	// Count nearby allied heroes standing inside the same enemy Goal Zone (+25% scoring speed per ally)
	int32 NearbyAlliesInGoal = 0;
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		for (AKWHeroCharacter* Ally : Events->GetHeroes())
		{
			if (Ally && Ally != this && Ally->GetTeam() == TeamId && !Ally->IsDead() && Goal->IsPointInside(Ally->GetActorLocation()))
			{
				++NearbyAlliesInGoal;
			}
		}
	}

	float Dur = BaseDur;
	if (Goal->IsWeakenedNow())
	{
		Dur *= 0.35f;
	}
	const float ItemBonus = Items ? Items->GetTotalScoreSpeedBonus() : 0.f;
	const float SpeedMult = FMath::Max(0.25f, 1.0f + ItemBonus + 0.25f * (float)NearbyAlliesInGoal);
	Dur = FMath::Max(0.22f, Dur / SpeedMult);

	CancelRecall();
	if (AKWHeroAIController* HC = GetHeroController()) { HC->IssueStop(); }
	else if (AController* C = GetController()) { C->StopMovement(); }
	ClearDirectMove();
	FaceLocation(Goal->GetActorLocation());

	bIsScoring = true;
	ScoreChannelProgress = 0.f;
	ScoreChannelDuration = Dur;
	ScoringGoal = Goal;
	ScoreChannelStartLoc = GetActorLocation();
	AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Channeling, 1);

	if (ScoreVfx) { ScoreVfx->DeactivateImmediate(); ScoreVfx->ReleaseToPool(); ScoreVfx = nullptr; }
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		ScoreVfx = Events->SpawnVfxAttached(TEXT("NS_Recall_Loop"), GetRootComponent(), KWColors::Hex(TEXT("FACC15")), 1.05f, GetUnitRadius() * 2.1f);
	}
	ForceNetUpdate();
	return true;
}

void AKWHeroCharacter::CancelScoreChannel(bool bInterruptedByDamage)
{
	if (!bIsScoring)
	{
		return;
	}
	bIsScoring = false;
	ScoreChannelProgress = 0.f;
	ScoreChannelDuration = 0.f;
	ScoringGoal = nullptr;
	if (RecallRemaining <= 0.f && AbilitySystem)
	{
		AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Channeling, 0);
	}
	if (ScoreVfx)
	{
		ScoreVfx->DeactivateImmediate();
		ScoreVfx->ReleaseToPool();
		ScoreVfx = nullptr;
	}
	if (bInterruptedByDamage)
	{
		NotifyOwnerToast(NSLOCTEXT("KW", "ScoreInterrupted", "Scoring interrupted by enemy attack!"));
	}
	if (!bIsJumpingFromPad)
	{
		if (UCharacterMovementComponent* Move = GetCharacterMovement(); Move && Move->MovementMode == MOVE_Flying)
		{
			Move->SetMovementMode(MOVE_Walking);
		}
	}
	if (!IsStunned())
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			if (UAnimMontage* StunM = Events->GetMontage(KachiMontageFolder, TEXT("AM_Kachi_Stun"), ClassDef.Id))
			{
				StopUnitMontage(StunM, 0.15f);
			}
		}
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::CompleteScoreChannel()
{
	if (!HasAuthority() || !bIsScoring)
	{
		return;
	}
	AKWGoalZone* Goal = ScoringGoal.Get();
	const int32 EnergyUsed = CarriedEnergy;

	bIsScoring = false;
	ScoreChannelProgress = 0.f;
	ScoreChannelDuration = 0.f;
	ScoringGoal = nullptr;
	if (RecallRemaining <= 0.f && AbilitySystem)
	{
		AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Channeling, 0);
	}
	if (ScoreVfx)
	{
		ScoreVfx->DeactivateImmediate();
		ScoreVfx->ReleaseToPool();
		ScoreVfx = nullptr;
	}

	UWorld* World = GetWorld();
	AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	if (!Goal || !IsValid(Goal) || Goal->IsBroken() || EnergyUsed <= 0 || !GS)
	{
		ForceNetUpdate();
		return;
	}

	const bool bDoubled = GS->IsFinalTwoMinutes();
	const int32 Points = EnergyUsed * (bDoubled ? 2 : 1);
	CarriedEnergy = 0;

	bool bBroke = false;
	Goal->ApplyScoredPoints(Points, bBroke);
	GS->AddUniteScore(TeamId, Points);

	// Scorer rewards: 10% MaxHP heal, +150 * (Points/10) XP, +60 * Points Gold, brief dunk i-frames
	Heal(GetMaxHealth() * 0.10f, this, true);
	AddXp(150.f * ((float)Points / 10.f));
	AddGold(60.f * (float)Points);
	SetIFrames(0.35f);

	const FString ScorerName = DisplayName.ToString();
	const FVector GoalLoc = Goal->GetActorLocation();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->OnUniteScore.Broadcast(TeamId, Points, bDoubled, ScorerName, GoalLoc);
		if (bBroke)
		{
			Events->OnGoalBroken.Broadcast(Goal->GetTeam(), Goal->GetGoalTier(), Goal->GetLaneId(), GoalLoc);
		}
	}
	GS->MulticastUniteScore(TeamId, Points, bDoubled, ScorerName, GoalLoc);
	if (bBroke)
	{
		GS->MulticastGoalBroken(Goal->GetTeam(), Goal->GetGoalTier(), Goal->GetLaneId(), GoalLoc);
		if (AKWArenaDirector* Dir = GS->GetArenaDirector())
		{
			Dir->RefreshJumpPadTargets();
		}
		if (AKWGameMode* GM = World->GetAuthGameMode<AKWGameMode>())
		{
			const FText BrokenTitle = FText::Format(NSLOCTEXT("KW", "GoalBrokenTitle", "{0} GOAL SHATTERED!"),
				FText::FromString(KWTeam::Name(Goal->GetTeam()).ToUpper()));
			const FText BrokenSub = FText::Format(NSLOCTEXT("KW", "GoalBrokenSub", "{0} dunked +{1} pts{2} and destroyed {3} T{4} Goal!"),
				DisplayName, FText::AsNumber(Points),
				bDoubled ? NSLOCTEXT("KW", "Final2xTag", " (2× FINAL!)") : FText::GetEmpty(),
				FText::FromName(Goal->GetLaneId()), FText::AsNumber(Goal->GetGoalTier()));
			GM->AnnounceObjective(TEXT("goal_broken"), BrokenTitle, BrokenSub, KWTeam::Color(TeamId), TeamId, 8);
		}
	}

	// Play celebratory dunk SFX on host + replicate to LAN/Online clients
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("rune_pickup"), GoalLoc, bDoubled ? 1.16f : 1.04f, 1.0f, true);
		Audio->PlayWorldSfx(TEXT("gold_coin"), GoalLoc, 1.0f, 0.85f);
	}
	if (World->GetNetMode() != NM_Standalone)
	{
		GS->MulticastWorldSfx(TEXT("rune_pickup"), GoalLoc, bDoubled ? 1.16f : 1.04f);
	}

	NotifyOwnerToast(FText::Format(NSLOCTEXT("KW", "UniteScoredToast", "GOAL! +{0} PTS{1} (+{2}g)"),
		FText::AsNumber(Points),
		bDoubled ? NSLOCTEXT("KW", "Final2xShort", " (2×!)") : FText::GetEmpty(),
		FText::AsNumber(60 * Points)));

	UE_LOG(LogKachiWars, Display, TEXT("KWUnite: %s (%s) scored +%d pts (energy=%d doubled=%d broke=%d) -> R:%d B:%d"),
		*ScorerName, *KWTeam::Name(TeamId), Points, EnergyUsed, bDoubled ? 1 : 0, bBroke ? 1 : 0,
		GS->GetUniteScore(KWTeam::Red), GS->GetUniteScore(KWTeam::Blue));

	ForceNetUpdate();
}

bool AKWHeroCharacter::LaunchFromJumpPad(const FVector& TargetWorldLoc)
{
	if (!HasAuthority() || bDead || bIsJumpingFromPad || JumpPadCooldownRemaining > 0.f)
	{
		return false;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	CancelRecall();
	CancelScoreChannel(false);
	if (AKWHeroAIController* HC = GetHeroController()) { HC->IssueStop(); }
	else if (AController* C = GetController()) { C->StopMovement(); }
	ClearDirectMove();

	const float HalfH = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector LandLoc = TargetWorldLoc + FVector(0.f, 0.f, HalfH + 5.f);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWJumpPadGround), false, this);
	if (World->LineTraceSingleByChannel(Hit, FVector(TargetWorldLoc.X, TargetWorldLoc.Y, TargetWorldLoc.Z + 1800.f),
		FVector(TargetWorldLoc.X, TargetWorldLoc.Y, TargetWorldLoc.Z - 1800.f), ECC_WorldStatic, Q))
	{
		LandLoc = Hit.ImpactPoint + FVector(0.f, 0.f, HalfH + 5.f);
	}

	JumpPadStartLoc = GetActorLocation();
	JumpPadEndLoc = LandLoc;
	JumpPadElapsed = 0.f;
	JumpPadDuration = 0.95f;
	bIsJumpingFromPad = true;
	bOnJumpPad = false;
	JumpPadCooldownRemaining = 5.f;

	// Untargetable / invulnerable / unstoppable during parabolic flight
	SetInvulnerable(JumpPadDuration + 0.12f);
	SetIFrames(JumpPadDuration + 0.12f);
	UnstoppableRemaining = FMath::Max(UnstoppableRemaining, JumpPadDuration + 0.12f);
	AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_Unstoppable, 1);
	ClearStun();

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Flying);
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FaceLocation(JumpPadEndLoc);

	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_FlashStep"), GetFeetLocation(), GetActorRotation(), KWTeam::Color(TeamId), 1.35f, GetUnitRadius() * 2.4f);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("teleport_pad"), JumpPadStartLoc, 1.15f, 0.92f);
	}
	if (World->GetNetMode() != NM_Standalone)
	{
		if (AKWGameState* GS = World->GetGameState<AKWGameState>())
		{
			GS->MulticastWorldSfx(TEXT("teleport_pad"), JumpPadStartLoc, 1.15f);
		}
	}
	ForceNetUpdate();
	return true;
}

void AKWHeroCharacter::UpdateJumpPadArc(float Dt)
{
	if (!bIsJumpingFromPad)
	{
		return;
	}
	JumpPadElapsed += Dt;
	const float T = FMath::Clamp(JumpPadElapsed / FMath::Max(0.1f, JumpPadDuration), 0.f, 1.f);
	const float ApexZ = 4.f * T * (1.f - T) * 1400.f;
	const FVector ArcPos = FMath::Lerp(JumpPadStartLoc, JumpPadEndLoc, T) + FVector(0.f, 0.f, ApexZ);
	SetActorLocation(ArcPos, false, nullptr, ETeleportType::TeleportPhysics);

	if (T >= 1.f)
	{
		bIsJumpingFromPad = false;
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->SetMovementMode(MOVE_Walking);
			Move->StopMovementImmediately();
		}
		TeleportTo(JumpPadEndLoc, GetActorRotation(), false, true);
		GroundMovementAfterTeleport();

		if (AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this))
		{
			Fow->ForceRefresh();
		}
		const FVector FeetLoc = GetFeetLocation();
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_GroundSmash"), FeetLoc, FRotator::ZeroRotator, KWTeam::Color(TeamId), 1.25f, 320.f);
			Events->SpawnVfx(TEXT("NS_Respawn"), FeetLoc, FRotator::ZeroRotator, KWTeam::Color(TeamId), 0.85f, 220.f);

			// Knock back & stun nearby enemy units on landing (R = 320 cm, 0.6 s stun)
			TArray<AKWUnitBase*> NearbyEnemies;
			Events->QueryEnemies(TeamId, JumpPadEndLoc, 320.f, NearbyEnemies, false);
			for (AKWUnitBase* Enemy : NearbyEnemies)
			{
				if (!Enemy || !Enemy->IsTargetable())
				{
					continue;
				}
				Enemy->ApplyStun(0.6f);
				FVector PushDir = (Enemy->GetActorLocation() - JumpPadEndLoc).GetSafeNormal2D();
				if (PushDir.IsNearlyZero())
				{
					PushDir = GetActorForwardVector().GetSafeNormal2D();
				}
				const float PushDist = 220.f * Enemy->GetKnockbackScale();
				if (PushDist > 10.f)
				{
					Enemy->StartForcedMove(PushDir * PushDist, 0.22f, false);
				}
			}
		}
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayWorldSfx(TEXT("thud_impact"), FeetLoc, 0.96f, 0.95f);
		}
		if (UWorld* World = GetWorld(); World && World->GetNetMode() != NM_Standalone)
		{
			if (AKWGameState* GS = World->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(TEXT("thud_impact"), FeetLoc, 0.96f);
			}
		}
		ForceNetUpdate();
	}
}

void AKWHeroCharacter::UpdateUniteSystems(float Dt)
{
	if (JumpPadCooldownRemaining > 0.f)
	{
		JumpPadCooldownRemaining = FMath::Max(0.f, JumpPadCooldownRemaining - Dt);
	}
	if (bIsJumpingFromPad)
	{
		UpdateJumpPadArc(Dt);
		return;
	}

	UWorld* World = GetWorld();
	AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	if (!GS || !GS->IsUniteMode() || GS->GetPhase() != EKWMatchPhase::Active)
	{
		if (bIsScoring)
		{
			CancelScoreChannel(false);
		}
		SetOnJumpPad(false);
		return;
	}

	const FVector Loc = GetActorLocation();

	// 1. Score channel progression & movement/validity guard (> 80 cm cancels)
	if (bIsScoring)
	{
		AKWGoalZone* Goal = ScoringGoal.Get();
		const bool bStillValid = Goal && IsValid(Goal) && !Goal->IsBroken()
			&& CarriedEnergy > 0
			&& Goal->IsPointInside(Loc)
			&& FVector::DistSquared2D(Loc, ScoreChannelStartLoc) <= FMath::Square(80.f)
			&& !IsStunned() && !IsInForcedMove();
		if (!bStillValid)
		{
			CancelScoreChannel(false);
		}
		else
		{
			ScoreChannelProgress = FMath::Clamp(ScoreChannelProgress + Dt / FMath::Max(0.1f, ScoreChannelDuration), 0.f, 1.f);
			if (ScoreChannelProgress >= 1.f)
			{
				CompleteScoreChannel();
			}
		}
	}

	// 2. Base Jump Pad standing detection & Friendly Goal Zone Heal + Shield buff
	if (const AKWArenaDirector* Dir = GS->GetArenaDirector())
	{
		const FVector PadLoc = Dir->GetJumpPadLocationForTeam(TeamId);
		const bool bNowOnPad = !PadLoc.IsZero() && FVector::DistSquared2D(Loc, PadLoc) <= FMath::Square(260.f);
		SetOnJumpPad(bNowOnPad);

		// Friendly Goal Zone Buff (+4.5% MaxHP/s heal + protective shield up to 12% MaxHP)
		UniteGoalBuffAccum += Dt;
		if (UniteGoalBuffAccum >= 0.25f)
		{
			const float StepDt = UniteGoalBuffAccum;
			UniteGoalBuffAccum = 0.f;
			bool bInFriendlyGoal = false;
			for (AKWGoalZone* G : Dir->GetGoalZones())
			{
				if (G && IsValid(G) && !G->IsBroken() && G->GetTeam() == TeamId && G->IsPointInside(Loc))
				{
					bInFriendlyGoal = true;
					break;
				}
			}
			if (bInFriendlyGoal)
			{
				const float MaxHP = GetMaxHealth();
				Heal(MaxHP * 0.045f * StepDt, nullptr, false);
				const float ShieldCap = MaxHP * 0.12f;
				const float CurShield = GetShield();
				if (CurShield < ShieldCap)
				{
					const float AddAmt = FMath::Min(ShieldCap - CurShield, MaxHP * 0.08f * StepDt);
					if (AddAmt > 0.5f)
					{
						AddShield(AddAmt, 2.5f);
					}
				}
			}
		}
	}

	// 3. Auto-collect nearby Aeos Energy Orbs within 230 cm when below MaxEnergyCapacity
	UniteOrbCheckAccum += Dt;
	if (UniteOrbCheckAccum >= 0.10f)
	{
		UniteOrbCheckAccum = 0.f;
		if (CarriedEnergy < MaxEnergyCapacity)
		{
			int32 CollectedTotal = 0;
			for (TActorIterator<AKWEnergyOrb> It(World); It; ++It)
			{
				AKWEnergyOrb* Orb = *It;
				if (!Orb || !IsValid(Orb) || Orb->IsConsumed())
				{
					continue;
				}
				if (FVector::DistSquared2D(Loc, Orb->GetActorLocation()) <= FMath::Square(230.f))
				{
					const int32 Val = Orb->ConsumeOrb();
					if (Val > 0)
					{
						CollectedTotal += AddCarriedEnergy(Val);
						if (CarriedEnergy >= MaxEnergyCapacity)
						{
							break;
						}
					}
				}
			}
			if (CollectedTotal > 0)
			{
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
				{
					Audio->PlayWorldSfx(TEXT("gold_coin"), Loc, 1.24f, 0.58f);
				}
				if (World->GetNetMode() != NM_Standalone)
				{
					GS->MulticastWorldSfx(TEXT("gold_coin"), Loc, 1.24f);
				}
			}
		}
	}
}
