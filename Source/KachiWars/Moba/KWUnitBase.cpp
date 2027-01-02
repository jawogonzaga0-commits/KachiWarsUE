#include "KWUnitBase.h"
#include "Moba/Equipment/KWPortedBodies.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWGameplayTags.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWHeroCharacter.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/Skeleton.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "UObject/ConstructorHelpers.h"

AKWUnitBase::AKWUnitBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	bReplicates = true;
	SetReplicateMovement(true);
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(20.f);
	SetMinNetUpdateFrequency(4.f);

	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(false);
	Attributes = CreateDefaultSubobject<UKWAttributeSet>(TEXT("Attributes"));

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->bUseControllerDesiredRotation = false;
	Move->RotationRate = FRotator(0.f, 1080.f, 0.f);
	Move->MaxAcceleration = 4096.f;
	Move->BrakingDecelerationWalking = 4096.f;
	Move->GroundFriction = 8.f;
	Move->bRunPhysicsWithNoController = true;
	Move->NetworkSmoothingMode = ENetworkSmoothingMode::Exponential;
	Move->NetworkSimulatedSmoothLocationTime = 0.12f;
	Move->NetworkSimulatedSmoothRotationTime = 0.08f;
	Move->NetworkMaxSmoothUpdateDistance = 600.f;
	Move->NetworkNoSmoothUpdateDistance = 1200.f;
	if (FNavMovementProperties* NavProps = Move->GetNavMovementProperties())
	{
		NavProps->bUseAccelerationForPaths = true;
	}

	USkeletalMeshComponent* SkMesh = GetMesh();
	SkMesh->SetCollisionProfileName(TEXT("NoCollision"));
	SkMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	SkMesh->bEnableUpdateRateOptimizations = true; // URO for crowds
	SkMesh->SetGenerateOverlapEvents(false);

	GetCapsuleComponent()->SetGenerateOverlapEvents(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> HoloRingMesh(TEXT("/Game/KachiWars/Environment/Meshes/SM_KW_HoloRing.SM_KW_HoloRing"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	TeamRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TeamRing"));
	TeamRing->SetupAttachment(GetCapsuleComponent());
	TeamRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TeamRing->SetCastShadow(false);
	TeamRing->SetCanEverAffectNavigation(false);
	TeamRing->SetGenerateOverlapEvents(false);
	if (HoloRingMesh.Succeeded())
	{
		bTeamRingUsesHoloMesh = true;
		TeamRing->SetStaticMesh(HoloRingMesh.Object);
	}
	else if (CylinderMesh.Succeeded())
	{
		bTeamRingUsesHoloMesh = false;
		TeamRing->SetStaticMesh(CylinderMesh.Object);
	}
}

UAbilitySystemComponent* AKWUnitBase::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void AKWUnitBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWUnitBase, TeamId);
	DOREPLIFETIME(AKWUnitBase, Kind);
	DOREPLIFETIME(AKWUnitBase, DisplayName);
	DOREPLIFETIME(AKWUnitBase, bDead);
	DOREPLIFETIME(AKWUnitBase, bPooled);
	DOREPLIFETIME(AKWUnitBase, RepHealth);
	DOREPLIFETIME(AKWUnitBase, RepMaxHealth);
	DOREPLIFETIME(AKWUnitBase, RepMana);
	DOREPLIFETIME(AKWUnitBase, RepMaxMana);
	DOREPLIFETIME(AKWUnitBase, RepShield);
	DOREPLIFETIME(AKWUnitBase, bRepStunned);
	DOREPLIFETIME(AKWUnitBase, StunRemaining);
	DOREPLIFETIME(AKWUnitBase, DefenseBreakStacks);
	DOREPLIFETIME(AKWUnitBase, DefenseBreakRemaining);
	DOREPLIFETIME(AKWUnitBase, BattleRevealRemaining);
	DOREPLIFETIME(AKWUnitBase, Status);
}

void AKWUnitBase::SyncReplicatedVitals()
{
	if (!HasAuthority() || !Attributes)
	{
		return;
	}
	constexpr float Deadband = 2.0f;
	auto ShouldSync = [Deadband](float Current, float Replicated, float MaxVal) -> bool
	{
		if (FMath::Abs(Current - Replicated) >= Deadband)
		{
			return true;
		}
		const bool bAtMin = Current <= 0.01f && Replicated > 0.01f;
		const bool bAtMax = MaxVal > 0.01f && Current >= MaxVal - 0.01f && Replicated < MaxVal - 0.01f;
		return bAtMin || bAtMax;
	};

	const float CurMaxH = Attributes->GetMaxHealth();
	const float CurH = Attributes->GetHealth();
	const float CurMaxM = Attributes->GetMaxMana();
	const float CurM = Attributes->GetMana();
	const float CurS = Attributes->GetShield();

	if (FMath::Abs(CurMaxH - RepMaxHealth) >= 0.01f)
	{
		RepMaxHealth = CurMaxH;
	}
	if (ShouldSync(CurH, RepHealth, CurMaxH))
	{
		RepHealth = CurH;
	}
	if (FMath::Abs(CurMaxM - RepMaxMana) >= 0.01f)
	{
		RepMaxMana = CurMaxM;
	}
	if (ShouldSync(CurM, RepMana, CurMaxM))
	{
		RepMana = CurM;
	}
	if (ShouldSync(CurS, RepShield, 0.f))
	{
		RepShield = CurS;
	}
}

void AKWUnitBase::OnRep_TeamId()
{
	ApplyTint(KWTeam::Color(TeamId));
}

void AKWUnitBase::OnRep_Dead()
{
	SetDeadState(bDead);
	if (!bDead)
	{
		SetActorHiddenInGame(false);
		ResetVisualPoseAfterRespawn();
	}
}

void AKWUnitBase::OnRep_Pooled()
{
	SetActorHiddenInGame(bPooled);
	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		SkMesh->SetComponentTickEnabled(!bPooled);
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetComponentTickEnabled(!bPooled);
	}
	if (!bPooled)
	{
		// Recycled minions/neutrals/bosses use bEnableAutoBlendOut=False death montages; clear any lingering pose on clients too.
		ResetVisualPoseAfterRespawn();
	}
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (bPooled)
		{
			Events->UnregisterUnit(this);
		}
		else
		{
			Events->RegisterUnit(this);
		}
	}
}

void AKWUnitBase::OnRep_Vitals()
{
	if (!AbilitySystem)
	{
		return;
	}
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), FMath::Max(1.f, RepMaxHealth));
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), FMath::Clamp(RepHealth, 0.f, FMath::Max(1.f, RepMaxHealth)));
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxManaAttribute(), FMath::Max(0.f, RepMaxMana));
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetManaAttribute(), FMath::Clamp(RepMana, 0.f, FMath::Max(0.f, RepMaxMana)));
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), FMath::Max(0.f, RepShield));
}

void AKWUnitBase::OnRep_Stunned()
{
	if (HasAuthority())
	{
		return;
	}
	const bool bActiveStun = bRepStunned && !bDead;
	if (!bActiveStun)
	{
		StunRemaining = 0.f;
		if (StunVfx)
		{
			StunVfx->DeactivateImmediate();
			StunVfx->ReleaseToPool();
			StunVfx = nullptr;
		}
	}
	else if (!StunVfx)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			StunVfx = Events->SpawnVfxAttached(TEXT("NS_Stun_Loop"), GetRootComponent(), KWColors::Hex(TEXT("FFC83D")), GetVfxBodyScale(), 55.f * GetVfxBodyScale());
		}
	}
	OnStunChanged(bActiveStun);
}

void AKWUnitBase::OnRep_StunRemaining()
{
	if (!HasAuthority() && StunRemaining <= 0.f && !bRepStunned)
	{
		OnStunChanged(false);
	}
}

void AKWUnitBase::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystem->InitAbilityActorInfo(this, this);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		if (!bPooled)
		{
			Events->RegisterUnit(this);
		}
	}
	if (!HasAuthority())
	{
		OnRep_Vitals();
	}
	// On headless dedicated servers (-nullrhi), keep lightweight pose tick active so AnimMontage Hit/Fire notifies fire on exact frame.
	if (HasAuthority() && (IsRunningDedicatedServer() || !FApp::CanEverRender()))
	{
		if (USkeletalMeshComponent* SkMesh = GetMesh())
		{
			SkMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		}
	}
	// Hollow cyber ring under the feet (SM_KW_HoloRing + M_KW_Holo), cleanly readable without blinding solid floor discs.
	if (TeamRing && TeamRing->GetStaticMesh())
	{
		const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		UpdateTeamRingTransform(HalfHeight);
		UMaterialInterface* RingMat = nullptr;
		if (bTeamRingUsesHoloMesh)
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
			RingMid = TeamRing->CreateDynamicMaterialInstance(0, RingMat);
			if (RingMid && bTeamRingUsesHoloMesh)
			{
				RingMid->SetScalarParameterValue(TEXT("Opacity"), 0.62f);
				RingMid->SetScalarParameterValue(TEXT("Intensity"), 1.85f);
				RingMid->SetScalarParameterValue(TEXT("ScanAmount"), 0.f);
				RingMid->SetScalarParameterValue(TEXT("FresnelAmount"), 0.f);
				RingMid->SetScalarParameterValue(TEXT("PulseAmp"), 0.08f);
				RingMid->SetScalarParameterValue(TEXT("PulseSpeed"), 2.0f);
			}
		}
	}
	ApplyTint(KWTeam::Color(TeamId));
}

void AKWUnitBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (StunVfx) { StunVfx->DeactivateImmediate(); StunVfx->ReleaseToPool(); StunVfx = nullptr; }
	if (ShieldVfx) { ShieldVfx->DeactivateImmediate(); ShieldVfx->ReleaseToPool(); ShieldVfx = nullptr; }
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->UnregisterUnit(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AKWUnitBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	AbilitySystem->InitAbilityActorInfo(this, this);
}

void AKWUnitBase::SetTeam(uint8 NewTeam)
{
	TeamId = NewTeam;
	ApplyTint(KWTeam::Color(TeamId));
}

float AKWUnitBase::GetHealth() const { return Attributes->GetHealth(); }
float AKWUnitBase::GetMaxHealth() const { return Attributes->GetMaxHealth(); }
float AKWUnitBase::GetHealthPct() const { return Attributes->GetMaxHealth() > 0.f ? Attributes->GetHealth() / Attributes->GetMaxHealth() : 0.f; }
float AKWUnitBase::GetMana() const { return Attributes->GetMana(); }
float AKWUnitBase::GetMaxMana() const { return Attributes->GetMaxMana(); }
float AKWUnitBase::GetShield() const { return Attributes->GetShield(); }

bool AKWUnitBase::IsTargetable() const
{
	return !bDead && !bPooled && !IsActorBeingDestroyed();
}

float AKWUnitBase::GetUnitRadius() const
{
	return GetCapsuleComponent()->GetScaledCapsuleRadius();
}

float AKWUnitBase::DistanceTo2D(const AKWUnitBase* Other) const
{
	return Other ? FVector::Dist2D(GetActorLocation(), Other->GetActorLocation()) : BIG_NUMBER;
}

float AKWUnitBase::EdgeDistanceTo(const AKWUnitBase* Other) const
{
	return Other ? FMath::Max(0.f, DistanceTo2D(Other) - GetUnitRadius() - Other->GetUnitRadius()) : BIG_NUMBER;
}

FVector AKWUnitBase::GetPopupLocation() const
{
	return GetNetSmoothOffset() + GetActorLocation() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 30.f);
}

FVector AKWUnitBase::GetNetSmoothOffset() const
{
	const USkeletalMeshComponent* SkMesh = GetMesh();
	if (GetLocalRole() != ROLE_SimulatedProxy || !SkMesh)
	{
		return FVector::ZeroVector;
	}
	const FVector Offset = GetActorRotation().RotateVector(SkMesh->GetRelativeLocation() - GetBaseTranslationOffset());
	return Offset.SizeSquared2D() < FMath::Square(600.f) ? FVector(Offset.X, Offset.Y, 0.f) : FVector::ZeroVector;
}

FVector AKWUnitBase::GetFeetLocation() const
{
	return GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

float AKWUnitBase::GetVfxBodyScale() const
{
	return FMath::Clamp(GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.f / 250.f, 0.4f, 1.6f);
}

void AKWUnitBase::SetHealth(float NewHealth)
{
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), FMath::Clamp(NewHealth, 0.f, Attributes->GetMaxHealth()));
	SyncReplicatedVitals();
}

void AKWUnitBase::SetMana(float NewMana)
{
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetManaAttribute(), FMath::Clamp(NewMana, 0.f, Attributes->GetMaxMana()));
	SyncReplicatedVitals();
}

void AKWUnitBase::AddShield(float Amount, float Duration)
{
	if (Amount <= 0.f || bDead)
	{
		return;
	}
	Amount *= GetHealMultiplier(); // THROTTLED cuts new shields too
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), Attributes->GetShield() + Amount);
	ShieldRemaining = FMath::Max(ShieldRemaining, Duration);
	SyncReplicatedVitals();
	if (!AbilitySystem->HasMatchingGameplayTag(KWTags::Buff_Shield))
	{
		AbilitySystem->AddLooseGameplayTag(KWTags::Buff_Shield);
	}
	if (!ShieldVfx)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			const AKWHeroCharacter* SelfHero = Cast<AKWHeroCharacter>(this);
			const bool bGoldenShield = SelfHero && (SelfHero->GetClassDef().Id == TEXT("seraphina") || SelfHero->HasDivineDefense());
			// heroes get the hexagon shield in their own theme colour; other units keep the plain cyan bubble
			const FLinearColor ShieldCol = bGoldenShield ? KWColors::Hex(TEXT("FBBF24")) : (SelfHero ? SelfHero->GetClassDef().Color : KWColors::Hex(TEXT("00E5FF")));
			ShieldVfx = Events->SpawnVfxAttached(SelfHero ? TEXT("NS_AuraShield_Loop") : TEXT("NS_Shield"), GetRootComponent(), ShieldCol, GetVfxBodyScale(), GetUnitRadius() * 1.6f, ShieldRemaining);
		}
	}
}

void AKWUnitBase::ApplyDefenseBreak(int32 AddStacks, float Duration)
{
	if (bDead || bPooled || AddStacks <= 0 || Duration <= 0.f)
	{
		return;
	}
	if (DefenseBreakRemaining <= 0.f)
	{
		DefenseBreakStacks = 0;
	}
	DefenseBreakStacks = FMath::Clamp(DefenseBreakStacks + AddStacks, 1, 15);
	DefenseBreakRemaining = FMath::Max(DefenseBreakRemaining, Duration);
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWUnitBase::Heal(float Amount, AKWUnitBase* Source, bool bShowPopup)
{
	if (bDead || Amount <= 0.f)
	{
		return;
	}
	if (Source)
	{
		Amount *= GetHealMultiplier(); // THROTTLED; source-less heals (fountain, goal zone) are not cut
	}
	const float Old = Attributes->GetHealth();
	SetHealth(Old + Amount);
	const float Healed = Attributes->GetHealth() - Old;
	if (bShowPopup && Healed >= 1.f)
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			FKWDamageEvent Ev;
			Ev.Instigator = Source;
			Ev.Target = this;
			Ev.Amount = Healed;
			Ev.Type = EKWDamageType::Heal;
			Ev.Location = GetPopupLocation();
			Ev.PopupColor = KWColors::Hex(TEXT("34D399"));
			Events->BroadcastDamage(Ev);
		}
	}
}

void AKWUnitBase::RestoreMana(float Amount)
{
	if (!bDead && Amount > 0.f)
	{
		SetMana(Attributes->GetMana() + Amount);
	}
}

void AKWUnitBase::OnDamaged(const FKWDamageEvent& Event)
{
}

void AKWUnitBase::Die(AKWUnitBase* Killer)
{
	if (bDead)
	{
		return;
	}
	SetHealth(0.f);
	SetDeadState(true);
	if (AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
	{
		GM->HandleUnitKilled(this, Killer);
	}
}

void AKWUnitBase::SetDeadState(bool bNewDead)
{
	bDead = bNewDead;
	ClearStatusEffects();
	if (bDead)
	{
		AbilitySystem->AddLooseGameplayTag(KWTags::State_Dead);
		AbilitySystem->CancelAllAbilities();
		ClearStun();
		ClearFacingTarget();
		ForcedMoveRemaining = 0.f;
		ShieldRemaining = 0.f;
		DefenseBreakStacks = 0;
		DefenseBreakRemaining = 0.f;
		AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), 0.f);
		SyncReplicatedVitals();
		if (ShieldVfx) { ShieldVfx->ReleaseToPool(); ShieldVfx = nullptr; }
		if (AController* C = GetController()) { C->StopMovement(); }
		GetCharacterMovement()->StopMovementImmediately();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (TeamRing) TeamRing->SetVisibility(false);
	}
	else
	{
		AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Dead, 0);
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (TeamRing) TeamRing->SetVisibility(bShowRing);
	}
}

void AKWUnitBase::ApplyStun(float Seconds, bool bIgnoreTenacity, bool bIgnoreImmunity)
{
	if (bDead || Seconds <= 0.f || (!bIgnoreImmunity && AbilitySystem->HasMatchingGameplayTag(KWTags::Buff_Unstoppable)))
	{
		return;
	}
	if (!bIgnoreImmunity && AbilitySystem->HasMatchingGameplayTag(KWTags::Buff_StunImmune))
	{
		UE_LOG(LogKachiWars, Log, TEXT("KWStunImmune: %s blocked a %.1fs stun"), *GetName(), Seconds);
		return;
	}
	const float Dur = bIgnoreTenacity ? Seconds : FMath::Max(FMath::Min(Seconds, 0.2f), Seconds * (1.f - FMath::Clamp(Attributes->GetTenacity(), 0.f, 0.65f)));
	const bool bWasStunned = StunRemaining > 0.f || bRepStunned;
	StunRemaining = FMath::Max(StunRemaining, Dur);
	bRepStunned = true;
	if (!bWasStunned)
	{
		AbilitySystem->AddLooseGameplayTag(KWTags::State_Stunned);
		FGameplayTagContainer Cancel;
		Cancel.AddTag(KWTags::Ability_Skill);
		Cancel.AddTag(KWTags::Ability_Basic);
		Cancel.AddTag(KWTags::Ability_Universal);
		AbilitySystem->CancelAbilities(&Cancel);
		if (AController* C = GetController()) { C->StopMovement(); }
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			// NS_Stun_Loop puts its stars at 245 cm * Scale above the origin (feet) — scale to this unit's height.
			StunVfx = Events->SpawnVfxAttached(TEXT("NS_Stun_Loop"), GetRootComponent(), KWColors::Hex(TEXT("FFC83D")), GetVfxBodyScale(), 55.f * GetVfxBodyScale());
		}
		OnStunChanged(true);
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWUnitBase::ClearStun()
{
	if (bRepStunned || StunRemaining > 0.f || AbilitySystem->HasMatchingGameplayTag(KWTags::State_Stunned))
	{
		StunRemaining = 0.f;
		bRepStunned = false;
		AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Stunned, 0);
		if (StunVfx) { StunVfx->DeactivateImmediate(); StunVfx->ReleaseToPool(); StunVfx = nullptr; }
		OnStunChanged(false);
		if (HasAuthority())
		{
			ForceNetUpdate();
		}
	}
}

void AKWUnitBase::NotifyBattleReveal(float DurationSec)
{
	if (bDead || bPooled || DurationSec <= 0.f)
	{
		return;
	}
	const bool bWasHidden = BattleRevealRemaining <= 0.f;
	BattleRevealRemaining = FMath::Max(BattleRevealRemaining, DurationSec);
	if (bWasHidden && HasAuthority())
	{
		ForceNetUpdate();
	}
}

void AKWUnitBase::SetStealthGrassRingActive(bool bConcealed)
{
	if (bStealthGrassRing == bConcealed)
	{
		return;
	}
	bStealthGrassRing = bConcealed;
	if (RingMid)
	{
		const FLinearColor C = bStealthGrassRing ? KWColors::Hex(TEXT("10B981")) : KWTeam::Color(TeamId);
		if (bTeamRingUsesHoloMesh)
		{
			RingMid->SetVectorParameterValue(TEXT("Color"), C);
			RingMid->SetVectorParameterValue(TEXT("EmissiveColor"), C);
			RingMid->SetScalarParameterValue(TEXT("Opacity"), bStealthGrassRing ? 0.78f : 0.62f);
			RingMid->SetScalarParameterValue(TEXT("Intensity"), bStealthGrassRing ? 2.6f : 1.85f);
		}
		else
		{
			RingMid->SetVectorParameterValue(TEXT("Color"), C * (bStealthGrassRing ? 1.8f : 1.15f));
			RingMid->SetVectorParameterValue(TEXT("EmissiveColor"), C * (bStealthGrassRing ? 1.8f : 1.15f));
		}
	}
}

void AKWUnitBase::StartForcedMove(const FVector& Delta, float Duration, bool bIsDash, bool bKeepFacing)
{
	if (bDead || Duration <= 0.f)
	{
		return;
	}
	ForcedMoveVelocity = FVector(Delta.X, Delta.Y, 0.f) / Duration;
	ForcedMoveRemaining = Duration;
	bForcedMoveIsDash = bIsDash;
	if (AController* C = GetController()) { C->StopMovement(); }
	GetCharacterMovement()->StopMovementImmediately();
	if (bIsDash)
	{
		AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Dashing, 1);
		if (!bKeepFacing && Delta.SizeSquared2D() > 1.f)
		{
			FaceLocation(GetActorLocation() + Delta);
		}
	}
}

void AKWUnitBase::ClearForcedMove()
{
	if (ForcedMoveRemaining > 0.f || bForcedMoveIsDash)
	{
		ForcedMoveRemaining = 0.f;
		ForcedMoveVelocity = FVector::ZeroVector;
		if (bForcedMoveIsDash && AbilitySystem)
		{
			AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Dashing, 0);
		}
		bForcedMoveIsDash = false;
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}
}

void AKWUnitBase::GroundMovementAfterTeleport()
{
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		if (Move->UpdatedComponent && (Move->MovementMode == MOVE_Walking || Move->MovementMode == MOVE_Falling || Move->MovementMode == MOVE_Flying))
		{
			Move->FindFloor(Move->UpdatedComponent->GetComponentLocation(), Move->CurrentFloor, false);
			if (Move->CurrentFloor.IsWalkableFloor() && Move->CurrentFloor.FloorDist <= 65.f)
			{
				Move->SetMovementMode(MOVE_Walking);
			}
			else if (Move->MovementMode == MOVE_Flying)
			{
				Move->SetMovementMode(MOVE_Walking);
			}
		}
	}
}

void AKWUnitBase::SetDirectMoveTarget(const FVector& Dest, float Acceptance)
{
	bDirectMove = true;
	DirectMoveDest = Dest;
	DirectMoveAcceptance = FMath::Max(20.f, Acceptance);
}

void AKWUnitBase::RecordDamager(AKWHeroCharacter* Hero)
{
	if (!Hero)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	int32 Oldest = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Damagers); ++i)
	{
		if (Damagers[i].Hero.Get() == Hero)
		{
			Damagers[i].Time = Now;
			return;
		}
		if (Damagers[i].Time < Damagers[Oldest].Time)
		{
			Oldest = i;
		}
	}
	Damagers[Oldest].Hero = Hero;
	Damagers[Oldest].Time = Now;
}

void AKWUnitBase::RecordAttacker(AKWUnitBase* Attacker)
{
	if (!Attacker || Attacker == this || !GetWorld())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	int32 Oldest = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Attackers); ++i)
	{
		if (Attackers[i].Unit.Get() == Attacker)
		{
			Attackers[i].Time = Now;
			return;
		}
		if (Attackers[i].Time < Attackers[Oldest].Time)
		{
			Oldest = i;
		}
	}
	Attackers[Oldest].Unit = Attacker;
	Attackers[Oldest].Time = Now;
}

void AKWUnitBase::GetRecentAttackers(float WindowSeconds, TArray<AKWUnitBase*>& Out) const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	TArray<const FAttackerRecord*, TInlineAllocator<4>> Recs;
	for (const FAttackerRecord& R : Attackers)
	{
		if (R.Unit.IsValid() && Now - R.Time <= WindowSeconds)
		{
			Recs.Add(&R);
		}
	}
	Recs.Sort([](const FAttackerRecord& A, const FAttackerRecord& B) { return A.Time > B.Time; });
	for (const FAttackerRecord* R : Recs)
	{
		Out.AddUnique(R->Unit.Get());
	}
}

void AKWUnitBase::GetRecentHeroDamagers(float WindowSeconds, TArray<AKWHeroCharacter*>& Out) const
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FDamagerRecord& R : Damagers)
	{
		if (AKWHeroCharacter* H = R.Hero.Get())
		{
			if (Now - R.Time <= WindowSeconds)
			{
				Out.AddUnique(H);
			}
		}
	}
}

void AKWUnitBase::FaceLocation(const FVector& Location)
{
	const FVector Dir = (Location - GetActorLocation()).GetSafeNormal2D();
	if (!Dir.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	}
}

void AKWUnitBase::TrackFacing(AKWUnitBase* Target, float Duration)
{
	FacingTarget = Target;
	FacingTrackRemaining = Target ? FMath::Max(FacingTrackRemaining, Duration) : 0.f;
	if (Target && Target->IsTargetable())
	{
		FaceLocation(Target->GetActorLocation());
	}
}

void AKWUnitBase::ClearFacingTarget()
{
	FacingTarget = nullptr;
	FacingTrackRemaining = 0.f;
}

UAnimMontage* AKWUnitBase::PlayUnitMontageLocal(UAnimMontage* Montage, float Rate, FName Section, float MoveCancelAfter)
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !Montage || bRagdoll)
	{
		return nullptr;
	}
	if (Anim->Montage_Play(Montage, Rate) <= 0.f)
	{
		return nullptr;
	}
	if (!Section.IsNone() && Montage->IsValidSectionName(Section))
	{
		Anim->Montage_JumpToSection(Section, Montage);
	}
	// Every new montage replaces the pending cut (a stun / death montage played afterwards is never cut).
	MoveCancelMontage = MoveCancelAfter >= 0.f ? Montage : nullptr;
	MoveCancelAt = MoveCancelAfter >= 0.f ? GetWorld()->GetTimeSeconds() + MoveCancelAfter : 0.0;
	return Montage;
}

UAnimMontage* AKWUnitBase::PlayUnitMontage(UAnimMontage* Montage, float Rate, FName Section, float MoveCancelAfter)
{
	UAnimMontage* Res = PlayUnitMontageLocal(Montage, Rate, Section, MoveCancelAfter);
	if (HasAuthority() && GetNetMode() != NM_Standalone && Montage)
	{
		MulticastPlayMontage(Montage->GetPathName(), Rate, Section, MoveCancelAfter);
	}
	// On headless dedicated servers (-nullrhi), still report Montage so ability logic doesn't fall back to duplicate mannequin clips.
	if (!Res && Montage && HasAuthority() && (IsRunningDedicatedServer() || !FApp::CanEverRender()))
	{
		return Montage;
	}
	return Res;
}

void AKWUnitBase::StopUnitMontageLocal(UAnimMontage* Montage, float BlendOut)
{
	if (!Montage)
	{
		return;
	}
	if (MoveCancelMontage.Get() == Montage)
	{
		MoveCancelMontage = nullptr;
		MoveCancelAt = 0.0;
	}
	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		if (Anim->Montage_IsPlaying(Montage))
		{
			Anim->Montage_Stop(BlendOut, Montage);
		}
	}
}

void AKWUnitBase::StopUnitMontage(UAnimMontage* Montage, float BlendOut)
{
	StopUnitMontageLocal(Montage, BlendOut);
	if (HasAuthority() && GetNetMode() != NM_Standalone && Montage)
	{
		MulticastStopMontage(Montage->GetPathName(), BlendOut);
	}
}

void AKWUnitBase::MulticastPlayMontage_Implementation(const FString& MontagePath, float Rate, FName Section, float MoveCancelAfter)
{
	if (!HasAuthority() && !MontagePath.IsEmpty())
	{
		// Guard against late-arriving unreliable montages freezing a unit in a looping/death pose after the state ended.
		if (!bDead && MontagePath.Contains(TEXT("Death"), ESearchCase::IgnoreCase))
		{
			return;
		}
		if (!IsStunned() && MontagePath.Contains(TEXT("Stun"), ESearchCase::IgnoreCase))
		{
			return;
		}
		if (const AKWHeroCharacter* HeroSelf = Cast<AKWHeroCharacter>(this))
		{
			if (!HeroSelf->IsRecalling() && MontagePath.Contains(TEXT("Recall"), ESearchCase::IgnoreCase))
			{
				return;
			}
		}
		UAnimMontage* Montage = nullptr;
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Montage = Cast<UAnimMontage>(Events->LoadSoft(MontagePath, UAnimMontage::StaticClass()));
		}
		if (!Montage)
		{
			Montage = LoadObject<UAnimMontage>(nullptr, *MontagePath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (Montage)
		{
			PlayUnitMontageLocal(Montage, Rate, Section, MoveCancelAfter);
		}
	}
}

void AKWUnitBase::MulticastStopMontage_Implementation(const FString& MontagePath, float BlendOut)
{
	if (!HasAuthority() && !MontagePath.IsEmpty())
	{
		UAnimMontage* Montage = FindObject<UAnimMontage>(nullptr, *MontagePath);
		if (!Montage)
		{
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				Montage = Cast<UAnimMontage>(Events->LoadSoft(MontagePath, UAnimMontage::StaticClass()));
			}
		}
		if (Montage)
		{
			StopUnitMontageLocal(Montage, BlendOut);
		}
	}
}

UAnimMontage* AKWUnitBase::PlayFallbackAnimLocal(const TCHAR* SequencePath, float Rate, float BlendOut)
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Anim || !Events || bRagdoll)
	{
		return nullptr;
	}
	UAnimSequenceBase* Seq = ResolveFallbackSequence(SequencePath);
	if (!Seq)
	{
		return nullptr;
	}
	return Anim->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), 0.08f, BlendOut, Rate, 1, -1.f, 0.f);
}

UAnimMontage* AKWUnitBase::PlayFallbackAnim(const TCHAR* SequencePath, float Rate, float BlendOut)
{
	UAnimMontage* Res = PlayFallbackAnimLocal(SequencePath, Rate, BlendOut);
	if (HasAuthority() && GetNetMode() != NM_Standalone && SequencePath)
	{
		MulticastPlayFallbackAnim(FString(SequencePath), Rate, BlendOut);
	}
	return Res;
}

void AKWUnitBase::MulticastPlayFallbackAnim_Implementation(const FString& SequencePath, float Rate, float BlendOut)
{
	if (!HasAuthority())
	{
		PlayFallbackAnimLocal(*SequencePath, Rate, BlendOut);
	}
}

UAnimSequenceBase* AKWUnitBase::ResolveFallbackSequence(const TCHAR* SequencePath)
{
	const FName Key(SequencePath);
	if (TObjectPtr<UAnimSequenceBase>* Found = FallbackSeqCache.Find(Key))
	{
		return *Found;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	USkeletalMesh* SkelMesh = GetMesh() ? GetMesh()->GetSkeletalMeshAsset() : nullptr;
	const USkeleton* MeshSkeleton = SkelMesh ? SkelMesh->GetSkeleton() : nullptr;
	UAnimSequenceBase* Seq = nullptr;
	if (Events && MeshSkeleton)
	{
		// Mannequin fallback sequences only play on the mannequin skeleton. For a custom skeleton (SK_Kachi) prefer
		// the characters area's retargeted copy with the same asset name: <mesh folder>/Anims/Retargeted/<Name>.
		const FString AssetName = FPackageName::ObjectPathToObjectName(FString(SequencePath));
		const FString MeshFolder = FPackageName::GetLongPackagePath(SkelMesh->GetOutermost()->GetName());
		FString Retargeted = FString::Printf(TEXT("%s/Anims/Retargeted/%s.%s"), *MeshFolder, *AssetName, *AssetName);
		if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Retargeted)))
		{
			// Class outfit bodies live in a subfolder and share the skeleton's clips.
			const FString SkeletonFolder = FPackageName::GetLongPackagePath(MeshSkeleton->GetOutermost()->GetName());
			Retargeted = FString::Printf(TEXT("%s/Anims/Retargeted/%s.%s"), *SkeletonFolder, *AssetName, *AssetName);
		}
		const FString RetargetedPkg = FPackageName::ObjectPathToPackageName(Retargeted);
		if (!bUsingFallbackMesh && FPackageName::DoesPackageExist(RetargetedPkg))
		{
			UAnimSequenceBase* Alt = Cast<UAnimSequenceBase>(Events->LoadSoft(Retargeted, UAnimSequenceBase::StaticClass()));
			if (Alt && Alt->GetSkeleton() == MeshSkeleton)
			{
				Seq = Alt;
			}
		}
		if (!Seq)
		{
			UAnimSequenceBase* Orig = Cast<UAnimSequenceBase>(Events->LoadSoft(SequencePath, UAnimSequenceBase::StaticClass()));
			if (Orig && Orig->GetSkeleton() == MeshSkeleton)
			{
				Seq = Orig;
			}
			else if (Orig)
			{
				UE_LOG(LogKachiWars, Log, TEXT("KW: %s skipping fallback anim %s (skeleton %s != %s)"), *GetName(), *AssetName,
					Orig->GetSkeleton() ? *Orig->GetSkeleton()->GetName() : TEXT("none"), *MeshSkeleton->GetName());
			}
		}
	}
	FallbackSeqCache.Add(Key, Seq);
	return Seq;
}

void AKWUnitBase::SetupVisual(const TCHAR* MeshPath, const TCHAR* AnimClassPath, float TargetHeightCm, const FLinearColor& Tint, const TCHAR* FallbackMeshPath, float AssetYawOffset)
{
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}
	USkeletalMesh* SkelAsset = MeshPath ? Cast<USkeletalMesh>(Events->LoadSoft(MeshPath, USkeletalMesh::StaticClass())) : nullptr;
	UClass* AnimClass = (SkelAsset && AnimClassPath) ? Cast<UClass>(Events->LoadSoft(AnimClassPath, UClass::StaticClass())) : nullptr;
	bUsingFallbackMesh = false;
	if (!SkelAsset)
	{
		bUsingFallbackMesh = true;
		SkelAsset = Cast<USkeletalMesh>(Events->LoadSoft(FallbackMeshPath ? FString(FallbackMeshPath) : FString(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")), USkeletalMesh::StaticClass()));
		AnimClass = Cast<UClass>(Events->LoadSoft(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"), UClass::StaticClass()));
	}
	if (!SkelAsset)
	{
		return;
	}
	USkeletalMeshComponent* SkMesh = GetMesh();
	SkMesh->SetSkeletalMesh(SkelAsset);
	SkMesh->EmptyOverrideMaterials(); // tint materials of the previous body would paint its textures on this one
	FallbackSeqCache.Reset();
	if (AnimClass)
	{
		SkMesh->SetAnimInstanceClass(AnimClass);
	}
	const float MeshHeight = SkelAsset->GetBounds().BoxExtent.Z * 2.f;
	float Scale = 1.f, MinZ = 0.f;
	KWPorted::FitHeight(SkelAsset, TargetHeightCm, Scale, MinZ);
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	MeshRelScale = FVector(Scale);
	MeshRelLocation = FVector(0.f, 0.f, -HalfHeight - MinZ * Scale);
	MeshRelRotation = FRotator(0.f, bUsingFallbackMesh ? -90.f : AssetYawOffset, 0.f);
	SkMesh->SetRelativeScale3D(MeshRelScale);
	SyncMeshBaseOffset();
	if (HasAuthority() && (IsRunningDedicatedServer() || !FApp::CanEverRender()))
	{
		SkMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	}
	UE_LOG(LogKachiWars, Log, TEXT("KW: %s visual %s (anim %s) height %.0f cm -> scale %.3f%s"), *GetName(), *SkelAsset->GetName(),
		AnimClass ? *AnimClass->GetName() : TEXT("none"), MeshHeight, Scale, bUsingFallbackMesh ? TEXT(" [fallback]") : TEXT(""));

	// Ponytail secondary motion (Contracts §5) when the mesh has physics bodies under ponytail_01.
	// Skip Chaos cloth/hair physics on headless dedicated servers and browser WASM to save CPU frame time.
	const bool bRunSecondaryHairPhysics = !IsRunningDedicatedServer() && FApp::CanEverRender();
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	const bool bAllowPonytailSim = false;
#else
	const bool bAllowPonytailSim = bRunSecondaryHairPhysics;
#endif
	static const FName Ponytail(TEXT("ponytail_01"));
	if (bAllowPonytailSim && !KWPorted::FindByMesh(SkelAsset) && SkMesh->GetBoneIndex(Ponytail) != INDEX_NONE && SkMesh->GetPhysicsAsset() && SkMesh->GetBodyInstance(Ponytail))
	{
		// Bodies need physics collision to simulate; ignore every channel so the hair never blocks anything.
		SkMesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		SkMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		SkMesh->SetAllBodiesBelowSimulatePhysics(Ponytail, true, true);
		SkMesh->SetAllBodiesBelowPhysicsBlendWeight(Ponytail, 0.8f, false, true);
	}

	TintMids.Reset();
	for (int32 i = 0; i < SkMesh->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* Mid = SkMesh->CreateDynamicMaterialInstance(i))
		{
			TintMids.Add(Mid);
		}
	}
	ApplyTint(Tint);
}

void AKWUnitBase::SyncMeshBaseOffset()
{
	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		SkMesh->SetRelativeLocationAndRotation(MeshRelLocation, MeshRelRotation);
	}
	// Critical for Online/LAN ROLE_SimulatedProxy clients: UCharacterMovementComponent::SmoothClientPosition_UpdateVisuals
	// computes mesh placement from BaseTranslationOffset / BaseRotationOffset. Without updating these after SetupVisual(),
	// remote clients snap the mesh back to (0,0,0) / Yaw=0 (floating +HalfHeight above the ring and rotated +90 deg sideways!).
	CacheInitialMeshOffset(MeshRelLocation, MeshRelRotation);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		if (FNetworkPredictionData_Client_Character* ClientData = Move->GetPredictionData_Client_Character())
		{
			ClientData->MeshTranslationOffset = FVector::ZeroVector;
			ClientData->MeshRotationOffset = FQuat::Identity;
		}
	}
}

void AKWUnitBase::UpdateTeamRingTransform(float CapsuleHalfHeight)
{
	if (!TeamRing || !TeamRing->GetStaticMesh())
	{
		return;
	}
	TeamRing->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight + 3.f));
	if (bTeamRingUsesHoloMesh)
	{
		// SM_KW_HoloRing has exact outer radius 100 cm.
		TeamRing->SetRelativeScale3D(FVector(RingRadiusCm / 100.f, RingRadiusCm / 100.f, 1.f));
	}
	else
	{
		// Fallback BasicShapes Cylinder has radius 50 cm.
		TeamRing->SetRelativeScale3D(FVector(RingRadiusCm / 50.f, RingRadiusCm / 50.f, 0.015f));
	}
}

void AKWUnitBase::ApplyTint(const FLinearColor& Tint)
{
	for (UMaterialInstanceDynamic* Mid : TintMids)
	{
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Paint Tint"), Tint);   // template mannequin
			Mid->SetVectorParameterValue(TEXT("TeamColor"), Tint);    // Kachi / robot materials (characters area)
		}
	}
	if (RingMid)
	{
		const FLinearColor RingCol = bStealthGrassRing ? KWColors::Hex(TEXT("10B981")) : KWTeam::Color(TeamId);
		if (bTeamRingUsesHoloMesh)
		{
			RingMid->SetVectorParameterValue(TEXT("Color"), RingCol);
			RingMid->SetScalarParameterValue(TEXT("Opacity"), bStealthGrassRing ? 0.78f : 0.62f);
			RingMid->SetScalarParameterValue(TEXT("Intensity"), bStealthGrassRing ? 2.6f : 1.85f);
		}
		else
		{
			RingMid->SetVectorParameterValue(TEXT("Color"), RingCol * 1.15f);
		}
	}
}

void AKWUnitBase::EnableRagdoll()
{
	USkeletalMeshComponent* SkMesh = GetMesh();
	if (!SkMesh || !SkMesh->GetPhysicsAsset() || bRagdoll)
	{
		return;
	}
	bRagdoll = true;
	SkMesh->SetCollisionProfileName(TEXT("Ragdoll"));
	SkMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	SkMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	SkMesh->SetAllBodiesSimulatePhysics(true);
	SkMesh->SetSimulatePhysics(true);
	SkMesh->WakeAllRigidBodies();
	SkMesh->bBlendPhysics = true;
}

void AKWUnitBase::ResetMeshAfterRagdoll()
{
	USkeletalMeshComponent* SkMesh = GetMesh();
	if (!SkMesh || !bRagdoll)
	{
		return;
	}
	bRagdoll = false;
	SkMesh->bBlendPhysics = false;
	SkMesh->SetAllBodiesPhysicsBlendWeight(0.f);
	SkMesh->SetSimulatePhysics(false);
	SkMesh->SetAllBodiesSimulatePhysics(false);
	SkMesh->PutAllRigidBodiesToSleep();
	SkMesh->SetCollisionProfileName(TEXT("NoCollision"));
	SkMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SkMesh->SetRelativeScale3D(MeshRelScale);
	SyncMeshBaseOffset();
	// Re-enable ponytail bodies if present
	static const FName Ponytail(TEXT("ponytail_01"));
	if (SkMesh->GetBoneIndex(Ponytail) != INDEX_NONE && SkMesh->GetBodyInstance(Ponytail))
	{
		SkMesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		SkMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		SkMesh->SetAllBodiesBelowSimulatePhysics(Ponytail, true, true);
		SkMesh->SetAllBodiesBelowPhysicsBlendWeight(Ponytail, 0.8f, false, true);
	}
}

void AKWUnitBase::ResetVisualPoseAfterRespawn()
{
	ResetMeshAfterRagdoll();
	MoveCancelMontage = nullptr;
	MoveCancelAt = 0.0;
	if (USkeletalMeshComponent* SkMesh = GetMesh())
	{
		if (SkMesh->GetAttachParent() != GetCapsuleComponent())
		{
			SkMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		}
		SkMesh->SetRelativeScale3D(MeshRelScale);
		SyncMeshBaseOffset();
		if (UAnimInstance* Anim = SkMesh->GetAnimInstance())
		{
			Anim->StopAllMontages(0.f);
		}
		// Force an immediate upright pose refresh so no residual bent death-montage frame or root offset persists.
		SkMesh->TickPose(0.f, false);
		SkMesh->RefreshBoneTransforms();
		SkMesh->UpdateComponentToWorld();
	}
	else
	{
		SyncMeshBaseOffset();
	}
}

void AKWUnitBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (BattleRevealRemaining > 0.f)
	{
		BattleRevealRemaining = FMath::Max(0.f, BattleRevealRemaining - DeltaSeconds);
	}
	if (DefenseBreakRemaining > 0.f)
	{
		DefenseBreakRemaining = FMath::Max(0.f, DefenseBreakRemaining - DeltaSeconds);
		if (DefenseBreakRemaining <= 0.f)
		{
			DefenseBreakStacks = 0;
		}
	}
	if (!HasAuthority())
	{
		if (StunRemaining > 0.f)
		{
			StunRemaining = FMath::Max(0.f, StunRemaining - DeltaSeconds);
			if (StunRemaining <= 0.f && !bRepStunned)
			{
				OnStunChanged(false);
			}
		}
		return;
	}
	SyncReplicatedVitals();
	if (bDead || bPooled)
	{
		return;
	}
	TickStatusEffects();
	if (bDead || bPooled)
	{
		return; // killed by a burn, bleed or poison tick
	}
	if (StunRemaining > 0.f)
	{
		StunRemaining = FMath::Max(0.f, StunRemaining - DeltaSeconds);
		if (StunRemaining <= 0.f)
		{
			ClearStun();
		}
	}
	if (ShieldRemaining > 0.f)
	{
		ShieldRemaining -= DeltaSeconds;
		if (ShieldRemaining <= 0.f)
		{
			AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetShieldAttribute(), 0.f);
			AbilitySystem->SetLooseGameplayTagCount(KWTags::Buff_Shield, 0);
			if (ShieldVfx) { ShieldVfx->Deactivate(); ShieldVfx->ReleaseToPool(); ShieldVfx = nullptr; }
		}
	}
	else if (ShieldVfx && Attributes->GetShield() <= 0.f)
	{
		ShieldVfx->Deactivate();
		ShieldVfx->ReleaseToPool();
		ShieldVfx = nullptr;
	}
	if (ForcedMoveRemaining > 0.f)
	{
		const float Step = FMath::Min(DeltaSeconds, ForcedMoveRemaining);
		ForcedMoveRemaining -= Step;
		FHitResult Hit;
		UCharacterMovementComponent* Move = GetCharacterMovement();
		Move->Velocity = ForcedMoveVelocity;
		const FVector Delta = ForcedMoveVelocity * Step;
		Move->SafeMoveUpdatedComponent(Delta, GetActorQuat(), true, Hit);
		if (Hit.IsValidBlockingHit())
		{
			static_cast<UMovementComponent*>(Move)->SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
		}
		if (ForcedMoveRemaining <= 0.f)
		{
			Move->Velocity = FVector::ZeroVector;
			if (bForcedMoveIsDash)
			{
				AbilitySystem->SetLooseGameplayTagCount(KWTags::State_Dashing, 0);
			}
			// Re-evaluate floor contact after horizontal knockback/pull/dash displacement so uneven terrain
			// (e.g. Tropical goal pads / ramps) never leaves a grounded unit stuck in MOVE_Falling (Fall Loop).
			if (Move->UpdatedComponent && (Move->MovementMode == MOVE_Walking || Move->MovementMode == MOVE_Falling))
			{
				Move->FindFloor(Move->UpdatedComponent->GetComponentLocation(), Move->CurrentFloor, false);
				if (Move->MovementMode == MOVE_Falling && Move->CurrentFloor.IsWalkableFloor() && Move->CurrentFloor.FloorDist <= 45.f)
				{
					Move->SetMovementMode(MOVE_Walking);
				}
			}
		}
	}
	if (bDirectMove)
	{
		const FVector To = (DirectMoveDest - GetActorLocation()) * FVector(1, 1, 0);
		if (To.SizeSquared() <= FMath::Square(DirectMoveAcceptance) || IsStunned() || ForcedMoveRemaining > 0.f)
		{
			bDirectMove = To.SizeSquared() > FMath::Square(DirectMoveAcceptance) && !IsStunned() ? bDirectMove : false;
		}
		else
		{
			AddMovementInput(To.GetSafeNormal());
		}
	}
	if (FacingTrackRemaining > 0.f)
	{
		FacingTrackRemaining -= DeltaSeconds;
		AKWUnitBase* TrackT = FacingTarget.Get();
		const FVector Vel = GetVelocity();
		if (TrackT && TrackT->IsTargetable() && !IsStunned() && ForcedMoveRemaining <= 0.f && Vel.SizeSquared2D() < 2500.f)
		{
			const FVector Dir = (TrackT->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!Dir.IsNearlyZero())
			{
				const FRotator Desired(0.f, Dir.Rotation().Yaw, 0.f);
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), Desired, DeltaSeconds, 16.f));
			}
		}
		if (FacingTrackRemaining <= 0.f || !TrackT || !TrackT->IsTargetable())
		{
			FacingTarget = nullptr;
			FacingTrackRemaining = 0.f;
		}
	}
	if (bRegenEnabled)
	{
		const float HR = Attributes->GetHealthRegen();
		if (HR > 0.f && Attributes->GetHealth() < Attributes->GetMaxHealth())
		{
			SetHealth(Attributes->GetHealth() + HR * GetHealMultiplier() * DeltaSeconds);
		}
		const float MR = Attributes->GetManaRegen();
		if (MR > 0.f && Attributes->GetMana() < Attributes->GetMaxMana())
		{
			SetMana(Attributes->GetMana() + MR * DeltaSeconds);
		}
	}
}
