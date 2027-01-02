#include "KWBossDropItem.h"
#include "KachiWars.h"
#include "KWAudioSubsystem.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWGameplayTags.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWPlayerController.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Controller.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

TMap<TWeakObjectPtr<AKWHeroCharacter>, double> AKWBossDropItem::AegisExpiryMap;
TMap<TWeakObjectPtr<AKWHeroCharacter>, double> AKWBossDropItem::AegisStasisMap;
TMap<TWeakObjectPtr<AKWHeroCharacter>, TWeakObjectPtr<AKWBossDropItem>> AKWBossDropItem::AegisReplicationProxies;

AKWBossDropItem::AKWBossDropItem()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto SetupVis = [](UStaticMeshComponent* Comp, UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale)
	{
		if (Mesh)
		{
			Comp->SetStaticMesh(Mesh);
		}
		Comp->SetRelativeLocationAndRotation(Loc, Rot);
		Comp->SetRelativeScale3D(Scale);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(false);
	};

	ArtifactCore = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArtifactCore"));
	ArtifactCore->SetupAttachment(Root);
	SetupVis(ArtifactCore, CubeMesh.Object, FVector(0.f, 0.f, 115.f), FRotator(45.f, 0.f, 45.f), FVector(0.56f, 0.56f, 0.56f));

	ArtifactRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArtifactRing"));
	ArtifactRing->SetupAttachment(Root);
	SetupVis(ArtifactRing, SphereMesh.Object, FVector(0.f, 0.f, 115.f), FRotator(25.f, 0.f, 0.f), FVector(1.05f, 1.05f, 0.08f));

	// Tall vertical holographic beacon shaft so players can spot boss loot across the pit
	BeaconBeam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconBeam"));
	BeaconBeam->SetupAttachment(Root);
	SetupVis(BeaconBeam, CylMesh.Object, FVector(0.f, 0.f, 340.f), FRotator::ZeroRotator, FVector(0.14f, 0.14f, 6.8f));

	// Ground glow ring around pickup footprint
	GroundRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GroundRing"));
	GroundRing->SetupAttachment(Root);
	SetupVis(GroundRing, CylMesh.Object, FVector(0.f, 0.f, 4.f), FRotator::ZeroRotator, FVector(2.35f, 2.35f, 0.018f));

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(Root);
	BeaconLight->SetRelativeLocation(FVector(0.f, 0.f, 165.f));
	BeaconLight->SetIntensity(14000.f);
	BeaconLight->SetAttenuationRadius(750.f);
	BeaconLight->SetCastShadows(false);
}

void AKWBossDropItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWBossDropItem, DropType);
	DOREPLIFETIME(AKWBossDropItem, bPickedUp);
	DOREPLIFETIME(AKWBossDropItem, RepAegisHolder);
	DOREPLIFETIME(AKWBossDropItem, RepAegisExpireTime);
}

FText AKWBossDropItem::GetDropDisplayName() const
{
	switch (DropType)
	{
	case EKWBossDropType::AegisRevive:
		return NSLOCTEXT("KW", "DropAegisName", "Aegis Backup Core");
	case EKWBossDropType::OverclockCheese:
		return NSLOCTEXT("KW", "DropCheeseName", "Liquid Nitrogen Cheese");
	case EKWBossDropType::RefresherCore:
		return NSLOCTEXT("KW", "DropRefresherName", "Overclock Refresher");
	default:
		return NSLOCTEXT("KW", "DropUnknown", "Boss Artifact");
	}
}

FLinearColor AKWBossDropItem::GetDropColor() const
{
	switch (DropType)
	{
	case EKWBossDropType::AegisRevive:
		return KWColors::Hex(TEXT("FACC15")); // Radiant Gold
	case EKWBossDropType::OverclockCheese:
		return KWColors::Hex(TEXT("34D399")); // Liquid Emerald
	case EKWBossDropType::RefresherCore:
		return KWColors::Hex(TEXT("00E5FF")); // Overclock Cyan
	default:
		return FLinearColor::White;
	}
}

void AKWBossDropItem::InitDrop(EKWBossDropType InDropType)
{
	DropType = InDropType;
	bVisualApplied = false;
	ApplyDropVisual();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), GetActorLocation(), FRotator::ZeroRotator, GetDropColor(), 1.15f, 220.f);
	}
}

AKWBossDropItem* AKWBossDropItem::SpawnDrop(UWorld* World, EKWBossDropType InDropType, const FVector& Location)
{
	if (!World)
	{
		return nullptr;
	}
	FVector SpawnLoc = Location;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWBossDropGround), false);
	if (World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 600.f), Location - FVector(0.f, 0.f, 600.f), ECC_WorldStatic, Q))
	{
		SpawnLoc = Hit.ImpactPoint;
	}

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKWBossDropItem* Drop = World->SpawnActor<AKWBossDropItem>(AKWBossDropItem::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SP);
	if (Drop)
	{
		Drop->InitDrop(InDropType);
		UE_LOG(LogKachiWars, Display, TEXT("KWBossDrop: spawned %s at (%.0f, %.0f, %.0f)"),
			*Drop->GetDropDisplayName().ToString(), SpawnLoc.X, SpawnLoc.Y, SpawnLoc.Z);
	}
	return Drop;
}

AKWBossDropItem* AKWBossDropItem::SpawnDropInWorld(const UObject* WorldContext, EKWBossDropType InDropType, const FVector& Location)
{
	return SpawnDrop(WorldContext ? WorldContext->GetWorld() : nullptr, InDropType, Location);
}

void AKWBossDropItem::ReleaseLoopVfx()
{
	if (LoopVfx)
	{
		LoopVfx->DeactivateImmediate();
		LoopVfx->ReleaseToPool();
		LoopVfx = nullptr;
	}
}

void AKWBossDropItem::SetDropVisualsVisible(bool bVisible)
{
	for (UStaticMeshComponent* C : { ArtifactCore.Get(), ArtifactRing.Get(), BeaconBeam.Get(), GroundRing.Get() })
	{
		if (C)
		{
			C->SetVisibility(bVisible);
		}
	}
	if (BeaconLight)
	{
		BeaconLight->SetVisibility(bVisible);
	}
	if (!bVisible)
	{
		ReleaseLoopVfx();
	}
}

void AKWBossDropItem::ApplyDropVisual()
{
	if (bVisualApplied || bPickedUp)
	{
		return;
	}
	bVisualApplied = true;

	const FLinearColor Color = GetDropColor();

	// The sculpted artifacts (Tools/Scripts/godot_port/g21_props.py)
	const FString Path = FString::Printf(TEXT("/Game/KachiWars/Arena3LaneG/Props/SM_KWG_Drop_%s_"),
		DropType == EKWBossDropType::OverclockCheese ? TEXT("cheese") : DropType == EKWBossDropType::RefresherCore ? TEXT("refresher") : TEXT("aegis"));
	UStaticMesh* Base = FPackageName::DoesPackageExist(Path + TEXT("Base")) ? LoadObject<UStaticMesh>(nullptr, *(Path + TEXT("Base"))) : nullptr;
	UStaticMesh* Core = Base ? LoadObject<UStaticMesh>(nullptr, *(Path + TEXT("Core"))) : nullptr;
	bSculpted = Base && Core && ArtifactCore && GroundRing;
	if (bSculpted)
	{
		GroundRing->SetStaticMesh(Base);
		ArtifactCore->SetStaticMesh(Core);
		for (UStaticMeshComponent* Part : { GroundRing.Get(), ArtifactCore.Get() })
		{
			Part->EmptyOverrideMaterials();
			Part->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			Part->SetRelativeScale3D(FVector::OneVector);
			Part->SetCastShadow(true);
		}
		if (ArtifactRing) ArtifactRing->SetStaticMesh(nullptr);
		if (BeaconBeam) BeaconBeam->SetStaticMesh(nullptr);
		if (BeaconLight) BeaconLight->SetLightColor(Color);
		return;		// it shines by itself
	}

	// Give each artifact type a recognizable cyberpunk silhouette.
	if (ArtifactCore)
	{
		if (DropType == EKWBossDropType::OverclockCheese)
		{
			if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
			{
				ArtifactCore->SetStaticMesh(Cyl);
			}
			ArtifactCore->SetRelativeScale3D(FVector(0.58f, 0.58f, 0.72f));
		}
		else if (DropType == EKWBossDropType::RefresherCore)
		{
			if (UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
			{
				ArtifactCore->SetStaticMesh(Sph);
			}
			ArtifactCore->SetRelativeScale3D(FVector(0.68f, 0.68f, 0.68f));
		}
		else // AegisRevive: golden diamond relic
		{
			if (UStaticMesh* Cub = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				ArtifactCore->SetStaticMesh(Cub);
			}
			ArtifactCore->SetRelativeScale3D(FVector(0.58f, 0.58f, 0.76f));
		}
	}

	if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial")))
	{
		if (ArtifactCore)
		{
			CoreMid = ArtifactCore->CreateDynamicMaterialInstance(0, Emissive);
			if (CoreMid) CoreMid->SetVectorParameterValue(TEXT("Color"), Color * 7.5f);
		}
		if (ArtifactRing)
		{
			RingMid = ArtifactRing->CreateDynamicMaterialInstance(0, Emissive);
			if (RingMid) RingMid->SetVectorParameterValue(TEXT("Color"), Color * 5.0f);
		}
		if (BeaconBeam)
		{
			BeamMid = BeaconBeam->CreateDynamicMaterialInstance(0, Emissive);
			if (BeamMid) BeamMid->SetVectorParameterValue(TEXT("Color"), Color * 2.2f);
		}
		if (GroundRing)
		{
			GroundMid = GroundRing->CreateDynamicMaterialInstance(0, Emissive);
			if (GroundMid) GroundMid->SetVectorParameterValue(TEXT("Color"), Color * 1.8f);
		}
	}

	if (BeaconLight)
	{
		BeaconLight->SetLightColor(Color);
	}

	ReleaseLoopVfx();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FName LoopName = (DropType == EKWBossDropType::OverclockCheese) ? FName(TEXT("NS_Heal_Loop"))
			: ((DropType == EKWBossDropType::RefresherCore) ? FName(TEXT("NS_RuneDoubleDamage_Loop"))
				: FName(TEXT("NS_SupercyanAura_Loop")));
		LoopVfx = Events->SpawnVfxAttached(LoopName, Root, Color, 1.15f, 160.f);
	}
}

void AKWBossDropItem::BeginPlay()
{
	Super::BeginPlay();
	SpawnWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	VisualPhase = FMath::FRandRange(0.f, 6.28f);
	if (bPickedUp)
	{
		SetDropVisualsVisible(false);
		SetActorTickEnabled(false);
	}
	else
	{
		ApplyDropVisual();
	}
	if (!HasAuthority())
	{
		OnRep_AegisState();
	}
}

void AKWBossDropItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseLoopVfx();
	if (LastReplicatedAegisHolder.IsValid())
	{
		if (TWeakObjectPtr<AKWBossDropItem>* Proxy = AegisReplicationProxies.Find(LastReplicatedAegisHolder))
		{
			if (Proxy->Get() == this)
			{
				AegisReplicationProxies.Remove(LastReplicatedAegisHolder);
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AKWBossDropItem::OnRep_DropType()
{
	bVisualApplied = false;
	ApplyDropVisual();
}

void AKWBossDropItem::OnRep_PickedUp()
{
	if (bPickedUp)
	{
		SetDropVisualsVisible(false);
		SetActorTickEnabled(false);
	}
}

void AKWBossDropItem::OnRep_AegisState()
{
	if (HasAuthority())
	{
		return;
	}
	if (RepAegisHolder && RepAegisExpireTime > 0.0)
	{
		AegisExpiryMap.Add(RepAegisHolder, RepAegisExpireTime);
		LastReplicatedAegisHolder = RepAegisHolder;
	}
	else if (LastReplicatedAegisHolder.IsValid())
	{
		AegisExpiryMap.Remove(LastReplicatedAegisHolder);
		LastReplicatedAegisHolder = nullptr;
	}
}

void AKWBossDropItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bPickedUp)
	{
		return;
	}

	VisualPhase += DeltaSeconds;
	if (bSculpted)
	{
		ArtifactCore->SetRelativeLocationAndRotation(FVector(0.f, 0.f, 9.f * FMath::Sin(VisualPhase * 1.7f)), FRotator(0.f, VisualPhase * 40.f, 0.f));
	}
	const float BobZ = 115.f + 18.f * FMath::Sin(VisualPhase * 2.6f);
	if (ArtifactCore && !bSculpted)
	{
		ArtifactCore->SetRelativeLocation(FVector(0.f, 0.f, BobZ));
		ArtifactCore->SetRelativeRotation(FRotator(35.f * FMath::Sin(VisualPhase * 1.4f), VisualPhase * 105.f, 45.f));
	}
	if (ArtifactRing)
	{
		ArtifactRing->SetRelativeLocation(FVector(0.f, 0.f, BobZ));
		ArtifactRing->SetRelativeRotation(FRotator(28.f, -VisualPhase * 140.f, 18.f * FMath::Cos(VisualPhase * 2.0f)));
	}
	if (BeaconLight)
	{
		BeaconLight->SetIntensity(14000.f * (0.85f + 0.15f * FMath::Sin(VisualPhase * 4.2f)));
	}

	if (!HasAuthority())
	{
		return;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now - SpawnWorldTime >= DropLifetimeSeconds)
	{
		UE_LOG(LogKachiWars, Log, TEXT("KWBossDrop: %s expired uncollected"), *GetDropDisplayName().ToString());
		Destroy();
		return;
	}
	if (Now >= SpawnWorldTime + PickupDelaySeconds && Now >= NextPickupCheckTime)
	{
		NextPickupCheckTime = Now + 0.08;
		CheckHeroPickup();
	}
}

void AKWBossDropItem::CheckHeroPickup()
{
	if (bPickedUp || !HasAuthority())
	{
		return;
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return;
	}

	const FVector MyLoc = GetActorLocation();
	AKWHeroCharacter* ClosestHero = nullptr;
	float BestDistSq = BIG_NUMBER;

	for (AKWHeroCharacter* H : Events->GetHeroes())
	{
		if (!H || H->IsDead() || !H->IsTargetable() || IsAegisStasisActive(H))
		{
			continue;
		}
		// Prevent a hero who already holds an active Aegis Backup Core from wasting a second Aegis drop.
		if (DropType == EKWBossDropType::AegisRevive && HasAegisRevive(H))
		{
			continue;
		}
		const float MaxR = PickupRadiusCm + H->GetUnitRadius();
		const float DSq = FVector::DistSquared2D(H->GetActorLocation(), MyLoc);
		if (DSq <= MaxR * MaxR && DSq < BestDistSq)
		{
			BestDistSq = DSq;
			ClosestHero = H;
		}
	}

	if (ClosestHero)
	{
		CollectByHero(ClosestHero);
	}
}

void AKWBossDropItem::SendHeroToast(AKWHeroCharacter* Hero, const FText& Message)
{
	if (!Hero)
	{
		return;
	}
	UWorld* World = Hero->GetWorld();
	bool bSentToController = false;
	if (World)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (AKWPlayerController* PC = Cast<AKWPlayerController>(It->Get()))
			{
				if (!PC->IsSpectator() && PC->GetHero() == Hero)
				{
					PC->ClientToast(Message);
					bSentToController = true;
				}
			}
		}
	}
	if (!bSentToController && Hero->IsPlayerHero())
	{
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
		{
			Events->Toast(Message);
		}
	}
}

void AKWBossDropItem::PlayDropWorldSfx(const UObject* WorldContext, FName CueId, const FVector& Location, float Pitch, float Volume)
{
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(WorldContext))
	{
		Audio->PlayWorldSfx(CueId, Location, Pitch, Volume);
	}
	if (const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr)
	{
		if (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer)
		{
			if (AKWGameState* GS = World->GetGameState<AKWGameState>())
			{
				GS->MulticastWorldSfx(CueId, Location, Pitch);
			}
		}
	}
}

void AKWBossDropItem::CollectByHero(AKWHeroCharacter* Hero)
{
	if (!Hero || bPickedUp || !HasAuthority())
	{
		return;
	}

	bPickedUp = true;
	SetDropVisualsVisible(false);
	SetActorTickEnabled(false);

	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	const FVector Feet = Hero->GetFeetLocation();
	const FLinearColor Color = GetDropColor();

	switch (DropType)
	{
	case EKWBossDropType::AegisRevive:
	{
		const double ExpireAt = GetHeroSyncedTime(Hero) + (double)AegisDurationSeconds;
		SetAegisRevive(Hero, AegisDurationSeconds);

		// Keep this hidden actor briefly as a lightweight replicated proxy so LAN clients see the HUD Aegis timer.
		RepAegisHolder = Hero;
		RepAegisExpireTime = ExpireAt;
		LastReplicatedAegisHolder = Hero;
		AegisReplicationProxies.Add(Hero, this);
		SetLifeSpan(AegisDurationSeconds + 4.f);

		if (Events)
		{
			Events->SpawnVfx(TEXT("NS_LevelUp"), Feet, FRotator::ZeroRotator, Color, 1.45f, 240.f);
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Feet, FRotator::ZeroRotator, Color, 1.25f, 200.f);
		}
		PlayDropWorldSfx(this, TEXT("level_up"), Hero->GetActorLocation(), 1.05f, 0.96f);
		SendHeroToast(Hero, NSLOCTEXT("KW", "AegisPickedToast", "AEGIS BACKUP CORE \u2014 Revives in 3s with 100% HP/MP (death & enemy kill point still count)!"));

		if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
		{
			GM->AnnounceObjective(TEXT("aegis_claimed"),
				NSLOCTEXT("KW", "AegisClaimedTitle", "AEGIS BACKUP CORE CLAIMED!"),
				FText::Format(NSLOCTEXT("KW", "AegisClaimedSub", "{0} ({1}) holds immortality for 5 minutes"),
					Hero->GetDisplayName(), FText::FromString(KWTeam::Name(Hero->GetTeam()))),
				Color, Hero->GetTeam(), 7);
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWBossDrop: %s (%s) picked up Aegis Backup Core (%.0fs)"),
			*Hero->GetDisplayName().ToString(), *KWTeam::Name(Hero->GetTeam()), AegisDurationSeconds);
		break;
	}
	case EKWBossDropType::OverclockCheese:
	{
		const float MissingHp = FMath::Max(0.f, Hero->GetMaxHealth() - Hero->GetHealth());
		if (MissingHp >= 1.f)
		{
			Hero->Heal(MissingHp, Hero, true);
		}
		else
		{
			Hero->SetHealth(Hero->GetMaxHealth());
		}
		Hero->SetMana(Hero->GetMaxMana());

		if (Events)
		{
			Events->SpawnVfx(TEXT("NS_LevelUp"), Feet, FRotator::ZeroRotator, Color, 1.5f, 260.f);
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Feet, FRotator::ZeroRotator, Color, 1.3f, 220.f);
			Events->SpawnVfx(TEXT("NS_Respawn"), Feet, FRotator::ZeroRotator, Color, 1.0f, 200.f);
		}
		PlayDropWorldSfx(this, TEXT("rune_pickup"), Hero->GetActorLocation(), 1.12f, 0.96f);
		SendHeroToast(Hero, NSLOCTEXT("KW", "CheesePickedToast", "LIQUID NITROGEN CHEESE \u2014 Full HP & MP Restored!"));
		UE_LOG(LogKachiWars, Display, TEXT("KWBossDrop: %s (%s) consumed Liquid Nitrogen Cheese (100%% HP & MP)"),
			*Hero->GetDisplayName().ToString(), *KWTeam::Name(Hero->GetTeam()));
		Destroy();
		break;
	}
	case EKWBossDropType::RefresherCore:
	{
		static const EKWSkillSlot SkillSlots[] = {
			EKWSkillSlot::Q, EKWSkillSlot::W, EKWSkillSlot::E,
			EKWSkillSlot::D, EKWSkillSlot::R, EKWSkillSlot::F
		};
		for (EKWSkillSlot Slot : SkillSlots)
		{
			Hero->ReduceCooldown(Slot, 1.0f);
		}

		if (Events)
		{
			Events->SpawnVfx(TEXT("NS_FlashStep"), Feet, FRotator::ZeroRotator, Color, 1.5f, 240.f);
			Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Feet, FRotator::ZeroRotator, Color, 1.45f, 260.f);
			Events->SpawnVfx(TEXT("NS_CritImpact"), Hero->GetActorLocation() + FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator, Color, 1.35f, 180.f);
		}
		PlayDropWorldSfx(this, TEXT("energy_beam"), Hero->GetActorLocation(), 1.25f, 0.90f);
		SendHeroToast(Hero, NSLOCTEXT("KW", "RefresherPickedToast", "OVERCLOCK REFRESHER \u2014 All Skill Cooldowns Reset!"));
		UE_LOG(LogKachiWars, Display, TEXT("KWBossDrop: %s (%s) consumed Overclock Refresher (Q/W/E/D/R/F reset)"),
			*Hero->GetDisplayName().ToString(), *KWTeam::Name(Hero->GetTeam()));
		Destroy();
		break;
	}
	default:
		Destroy();
		break;
	}
}

// =====================================================================================================================
// Aegis Backup Core static API
// =====================================================================================================================

double AKWBossDropItem::GetHeroSyncedTime(const AKWHeroCharacter* Hero)
{
	if (!Hero)
	{
		return 0.0;
	}
	return Hero->GetSyncedTime();
}

void AKWBossDropItem::SetAegisRevive(AKWHeroCharacter* Hero, float DurationSeconds)
{
	if (!Hero)
	{
		return;
	}
	if (DurationSeconds <= 0.f)
	{
		ClearAegisRevive(Hero);
		return;
	}
	const double ExpireAt = GetHeroSyncedTime(Hero) + (double)DurationSeconds;
	AegisExpiryMap.Add(Hero, ExpireAt);

	// Clean out any stale weak keys opportunistically.
	for (auto It = AegisExpiryMap.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void AKWBossDropItem::ClearAegisRevive(AKWHeroCharacter* Hero)
{
	if (!Hero)
	{
		return;
	}
	AegisExpiryMap.Remove(Hero);
	AegisStasisMap.Remove(Hero);
	if (TWeakObjectPtr<AKWBossDropItem>* ProxyPtr = AegisReplicationProxies.Find(Hero))
	{
		if (AKWBossDropItem* Proxy = ProxyPtr->Get())
		{
			Proxy->RepAegisExpireTime = 0.0;
			Proxy->RepAegisHolder = nullptr;
			Proxy->SetLifeSpan(1.5f);
		}
		AegisReplicationProxies.Remove(Hero);
	}
}

float AKWBossDropItem::GetAegisReviveRemaining(const AKWHeroCharacter* Hero)
{
	if (!Hero)
	{
		return 0.f;
	}
	const TWeakObjectPtr<AKWHeroCharacter> Key(const_cast<AKWHeroCharacter*>(Hero));
	const double* ExpireAt = AegisExpiryMap.Find(Key);
	if (!ExpireAt)
	{
		return 0.f;
	}
	const double Now = GetHeroSyncedTime(Hero);
	const float Rem = (float)(*ExpireAt - Now);
	if (Rem <= 0.f)
	{
		AegisExpiryMap.Remove(Key);
		return 0.f;
	}
	return Rem;
}

bool AKWBossDropItem::HasAegisRevive(const AKWHeroCharacter* Hero)
{
	return GetAegisReviveRemaining(Hero) > 0.f;
}

bool AKWBossDropItem::IsAegisStasisActive(const AKWHeroCharacter* Hero)
{
	if (!Hero)
	{
		return false;
	}
	const TWeakObjectPtr<AKWHeroCharacter> Key(const_cast<AKWHeroCharacter*>(Hero));
	const double* EndAt = AegisStasisMap.Find(Key);
	if (!EndAt)
	{
		return false;
	}
	const double Now = GetHeroSyncedTime(Hero);
	if (Now >= *EndAt)
	{
		AegisStasisMap.Remove(Key);
		return false;
	}
	return true;
}

bool AKWBossDropItem::TryTriggerAegisRevive(AKWHeroCharacter* Hero, AKWUnitBase* Killer)
{
	if (!Hero || Hero->IsDead() || !Hero->HasAuthority())
	{
		return false;
	}
	// If already in stasis, prevent duplicate death credit cleanly.
	if (IsAegisStasisActive(Hero))
	{
		Hero->SetHealth(1.f);
		return true;
	}
	if (!HasAegisRevive(Hero))
	{
		return false;
	}
	UWorld* World = Hero->GetWorld();
	if (!World)
	{
		return false;
	}

	// Consume Aegis and update replication proxy so LAN clients drop the HUD shield badge.
	ClearAegisRevive(Hero);

	// Dying while holding Aegis now counts as a death and awards enemy kill credit, team kill points, assists & bounty!
	if (AKWGameMode* GM = World->GetAuthGameMode<AKWGameMode>())
	{
		GM->RecordAegisHeroDeath(Hero, Killer);
	}

	const double Now = GetHeroSyncedTime(Hero);
	AegisStasisMap.Add(Hero, Now + (double)AegisStasisSeconds);

	// Enter 3.0s invulnerable golden stasis in-place before resurrecting with 100% HP/MP.
	Hero->CancelRecall();
	Hero->CancelScoreChannel(false);
	Hero->ClearStatusEffects();
	Hero->ClearForcedMove();
	Hero->SetHealth(1.f);
	if (UAbilitySystemComponent* ASC = Hero->GetAbilitySystemComponent())
	{
		ASC->SetLooseGameplayTagCount(KWTags::Buff_Unstoppable, 0);
		ASC->SetLooseGameplayTagCount(KWTags::Buff_StunImmune, 0);
	}
	Hero->SetInvulnerable(AegisStasisSeconds + 0.25f);
	Hero->ApplyStun(AegisStasisSeconds, true);
	if (AKWHeroAIController* HC = Hero->GetHeroController())
	{
		HC->IssueStop();
	}
	else if (AController* C = Hero->GetController())
	{
		C->StopMovement();
	}
	Hero->ClearDirectMove();

	const FLinearColor Gold = KWColors::Hex(TEXT("FACC15"));
	const FVector Feet = Hero->GetFeetLocation();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		Events->SpawnVfx(TEXT("NS_Shield"), Feet, FRotator::ZeroRotator, Gold, Hero->GetVfxBodyScale() * 1.45f, Hero->GetUnitRadius() * 2.5f, nullptr, AegisStasisSeconds);
		Events->SpawnVfx(TEXT("NS_Parry"), Hero->GetActorLocation(), FRotator::ZeroRotator, Gold, 1.8f, 260.f);
		Events->SpawnVfx(TEXT("NS_PowerEnhancement"), Feet, FRotator::ZeroRotator, Gold, 1.5f, 240.f);
	}
	PlayDropWorldSfx(Hero, TEXT("recall_cast"), Hero->GetActorLocation(), 0.92f, 0.96f);
	SendHeroToast(Hero, NSLOCTEXT("KW", "AegisTriggeredToast", "AEGIS TRIGGERED \u2014 Death & Enemy Kill Point Counted! Reviving in 3.0s!"));

	UE_LOG(LogKachiWars, Display, TEXT("KWBossDrop: %s (%s) died with Aegis Backup Core (death & enemy kill point recorded; reviving in %.1fs)"),
		*Hero->GetDisplayName().ToString(), *KWTeam::Name(Hero->GetTeam()), AegisStasisSeconds);

	FTimerHandle StasisTimer;
	World->GetTimerManager().SetTimer(
		StasisTimer,
		FTimerDelegate::CreateStatic(&AKWBossDropItem::CompleteAegisRevive, TWeakObjectPtr<AKWHeroCharacter>(Hero)),
		AegisStasisSeconds,
		false);

	return true;
}

void AKWBossDropItem::CompleteAegisRevive(TWeakObjectPtr<AKWHeroCharacter> HeroPtr)
{
	AKWHeroCharacter* Hero = HeroPtr.Get();
	if (!Hero)
	{
		AegisStasisMap.Remove(HeroPtr);
		return;
	}
	AegisStasisMap.Remove(Hero);
	if (Hero->IsDead())
	{
		return;
	}

	Hero->ClearStun();
	Hero->SetHealth(Hero->GetMaxHealth());
	Hero->SetMana(Hero->GetMaxMana());
	Hero->SetInvulnerable(0.75f);

	const FLinearColor Gold = KWColors::Hex(TEXT("FACC15"));
	const FVector Feet = Hero->GetFeetLocation();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(Hero))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), Feet, FRotator::ZeroRotator, Gold, 1.85f, 340.f);
		Events->SpawnVfx(TEXT("NS_LevelUp"), Feet, FRotator::ZeroRotator, Gold, 1.8f, 300.f);
		Events->SpawnVfx(TEXT("NS_GroundSmash"), Feet, FRotator::ZeroRotator, Gold, 1.35f, 420.f);
	}
	PlayDropWorldSfx(Hero, TEXT("respawn"), Hero->GetActorLocation(), 1.05f, 0.98f);
	SendHeroToast(Hero, NSLOCTEXT("KW", "AegisRevivedToast", "AEGIS BACKUP CORE \u2014 Resurrected with 100% HP & MP!"));

	UE_LOG(LogKachiWars, Display, TEXT("KWBossDrop: %s (%s) resurrected in-place via Aegis Backup Core (100%% HP & MP)"),
		*Hero->GetDisplayName().ToString(), *KWTeam::Name(Hero->GetTeam()));
}
