#include "KWNeutralCampSpawner.h"
#include "KachiWars.h"
#include "KWTypes.h"
#include "KWEventsSubsystem.h"
#include "KWGameState.h"
#include "KWNeutralUnit.h"
#include "KWUnitBase.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"

TArray<TWeakObjectPtr<AKWNeutralCampSpawner>> AKWNeutralCampSpawner::ActiveSpawners;
TMap<TWeakObjectPtr<UWorld>, int32> AKWNeutralCampSpawner::WorldLoggedUpgradeTier;

AKWNeutralCampSpawner::AKWNeutralCampSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false; // Server-side spawner; spawned AKWNeutralUnit actors replicate cleanly to clients.

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SpawnBox = CreateDefaultSubobject<UBoxComponent>(TEXT("SpawnBox"));
	SpawnBox->SetupAttachment(Root);
	SpawnBox->SetBoxExtent(FVector(380.f, 380.f, 200.f));
	SpawnBox->SetRelativeLocation(FVector(0.f, 0.f, 100.f));
	SpawnBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SpawnBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	SpawnBox->SetGenerateOverlapEvents(false);
	SpawnBox->SetCanEverAffectNavigation(false);
	SpawnBox->ShapeColor = FColor(48, 224, 168);
}

FKWCampArchetype AKWNeutralCampSpawner::GetArchetypeForDifficulty(int32 InDifficulty)
{
	FKWCampArchetype A;
	switch (FMath::Clamp(InDifficulty, 1, 4))
	{
	case 1: // Small
		A.CampName = NSLOCTEXT("KW", "Camp3LSmall", "Small Cyber Camp");
		A.CreepName = NSLOCTEXT("KW", "Creep3LSmall", "RAM Chomper");
		A.MonsterKind = TEXT("RamChomper");
		A.BaseHP = 520.f;
		A.BaseATK = 30.f;
		A.BaseArmor = 5.f;
		A.MoveSpeedMps = 4.1f;
		A.RangeM = 2.2f;
		A.BaseGold = 240.f;
		A.BaseXp = 140.f;
		A.CreepHeightCm = 135.f;
		A.CapsuleRadiusCm = 42.f;
		A.Tint = KWColors::Hex(TEXT("34D399"));
		break;
	case 2: // Medium
		A.CampName = NSLOCTEXT("KW", "Camp3LMed", "Medium Cyber Camp");
		A.CreepName = NSLOCTEXT("KW", "Creep3LMed", "CPU Spider");
		A.MonsterKind = TEXT("CpuSpider");
		A.BaseHP = 860.f;
		A.BaseATK = 46.f;
		A.BaseArmor = 8.f;
		A.MoveSpeedMps = 3.9f;
		A.RangeM = 2.4f;
		A.BaseGold = 360.f;
		A.BaseXp = 210.f;
		A.CreepHeightCm = 158.f;
		A.CapsuleRadiusCm = 48.f;
		A.Tint = KWColors::Hex(TEXT("38BDF8"));
		break;
	case 3: // Large
		A.CampName = NSLOCTEXT("KW", "Camp3LLarge", "Large Cyber Camp");
		A.CreepName = NSLOCTEXT("KW", "Creep3LLarge", "SSD Scorpion");
		A.MonsterKind = TEXT("SsdScorpion");
		A.BaseHP = 1350.f;
		A.BaseATK = 66.f;
		A.BaseArmor = 12.f;
		A.MoveSpeedMps = 3.7f;
		A.RangeM = 2.6f;
		A.BaseGold = 520.f;
		A.BaseXp = 310.f;
		A.CreepHeightCm = 186.f;
		A.CapsuleRadiusCm = 54.f;
		A.Tint = KWColors::Hex(TEXT("F59E0B"));
		break;
	default: // 4 = Ancient
		A.CampName = NSLOCTEXT("KW", "Camp3LAncient", "Ancient Alien Silicon Camp");
		A.CreepName = NSLOCTEXT("KW", "Creep3LAncient", "GPU Titan");
		A.MonsterKind = TEXT("GpuTitan");
		A.BaseHP = 2250.f;
		A.BaseATK = 98.f;
		A.BaseArmor = 16.f;
		A.MoveSpeedMps = 3.5f;
		A.RangeM = 2.8f;
		A.BaseGold = 820.f;
		A.BaseXp = 480.f;
		A.CreepHeightCm = 228.f;
		A.CapsuleRadiusCm = 62.f;
		A.Tint = KWColors::Hex(TEXT("A855F7"));
		break;
	}
	return A;
}

void AKWNeutralCampSpawner::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	const FKWCampArchetype Arch = GetArchetypeForDifficulty(CampDifficulty);
	if (CampDisplayName.IsEmpty())
	{
		CampDisplayName = Arch.CampName;
	}
	if (SpawnBox)
	{
		SpawnBox->ShapeColor = Arch.Tint.ToFColor(true);
	}
}

void AKWNeutralCampSpawner::InitCamp(FName InCampId, int32 InDifficulty, int32 InCreepsPerSpawn, int32 InMaxStackedCreeps)
{
	CampId = InCampId;
	CampDifficulty = FMath::Clamp(InDifficulty, 1, 4);
	CreepsPerSpawn = FMath::Clamp(InCreepsPerSpawn, 1, 6);
	MaxStackedCreeps = FMath::Max(CreepsPerSpawn, InMaxStackedCreeps);
	const FKWCampArchetype Arch = GetArchetypeForDifficulty(CampDifficulty);
	CampDisplayName = Arch.CampName;
	if (SpawnBox)
	{
		SpawnBox->ShapeColor = Arch.Tint.ToFColor(true);
	}
}

void AKWNeutralCampSpawner::BeginPlay()
{
	Super::BeginPlay();
	ActiveSpawners.AddUnique(TWeakObjectPtr<AKWNeutralCampSpawner>(this));
	if (CampDisplayName.IsEmpty())
	{
		CampDisplayName = GetArchetypeForDifficulty(CampDifficulty).CampName;
	}
	if (HasAuthority() && bAutoStartOnBeginPlay)
	{
		StartCamp();
	}
}

void AKWNeutralCampSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopCamp();
	for (AKWNeutralUnit* Pooled : CreepPool)
	{
		if (IsValid(Pooled))
		{
			Pooled->Destroy();
		}
	}
	CreepPool.Reset();
	ActiveCreeps.Reset();

	UWorld* MyWorld = GetWorld();
	ActiveSpawners.RemoveAll([this](const TWeakObjectPtr<AKWNeutralCampSpawner>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == this;
	});

	// Clean stale world tier map entries when the last spawner in this world ends.
	bool bAnyLeftInWorld = false;
	for (const TWeakObjectPtr<AKWNeutralCampSpawner>& Entry : ActiveSpawners)
	{
		if (Entry.IsValid() && Entry->GetWorld() == MyWorld)
		{
			bAnyLeftInWorld = true;
			break;
		}
	}
	if (!bAnyLeftInWorld && MyWorld)
	{
		WorldLoggedUpgradeTier.Remove(MyWorld);
	}

	Super::EndPlay(EndPlayReason);
}

void AKWNeutralCampSpawner::StartCamp()
{
	if (!HasAuthority() || bRunning)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	bRunning = true;
	bInitialSpawnDone = false;
	StartWorldTime = World->GetTimeSeconds();
	LastThinkTime = StartWorldTime;
	GlobalUpgradeTier = 0;
	NextSpawnIndex = 1;
	CurrentStackCount = 0;

	World->GetTimerManager().SetTimer(ThinkTimer, this, &AKWNeutralCampSpawner::ThinkCamp, 0.2f, true, 0.2f);
	UE_LOG(LogKachiWars, Display, TEXT("KWCamps3L: spawner %s (diff=%d, perSpawn=%d, maxStack=%d, interval=%.0fs) started at (%.0f, %.0f, %.0f)"),
		*CampId.ToString(), CampDifficulty, CreepsPerSpawn, MaxStackedCreeps, SpawnIntervalSeconds,
		GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
}

void AKWNeutralCampSpawner::StopCamp()
{
	bRunning = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThinkTimer);
	}
	for (const TWeakObjectPtr<AKWNeutralUnit>& Ptr : ActiveCreeps)
	{
		if (AKWNeutralUnit* N = Ptr.Get())
		{
			if (AController* Ctl = N->GetController())
			{
				Ctl->StopMovement();
			}
		}
	}
}

bool AKWNeutralCampSpawner::IsMatchActiveForSpawning() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (const AKWGameState* GS = World->GetGameState<AKWGameState>())
	{
		return GS->GetPhase() == EKWMatchPhase::Active;
	}
	// Standalone test map without AKWGameState: allow spawning immediately.
	return true;
}

float AKWNeutralCampSpawner::GetEffectiveMatchTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	if (const AKWGameState* GS = World->GetGameState<AKWGameState>())
	{
		if (GS->GetPhase() == EKWMatchPhase::Active || GS->GetPhase() == EKWMatchPhase::Ended)
		{
			return GS->GetMatchTime();
		}
		return 0.f;
	}
	return FMath::Max(0.f, (float)(World->GetTimeSeconds() - StartWorldTime));
}

float AKWNeutralCampSpawner::GetSecondsUntilNextSpawn() const
{
	const float Interval = FMath::Max(1.f, SpawnIntervalSeconds);
	const float MatchTime = GetEffectiveMatchTime();
	const float NextTime = (float)NextSpawnIndex * Interval;
	return FMath::Max(0.f, NextTime - MatchTime);
}

bool AKWNeutralCampSpawner::IsPointInsideSpawnBox(const FVector& WorldLocation, float ExtraRadiusCm) const
{
	if (!SpawnBox)
	{
		return false;
	}
	const FVector Local = SpawnBox->GetComponentTransform().InverseTransformPosition(WorldLocation);
	const FVector Extent = SpawnBox->GetUnscaledBoxExtent();
	const float Pad = FMath::Max(0.f, ExtraRadiusCm);
	return FMath::Abs(Local.X) <= Extent.X + Pad
		&& FMath::Abs(Local.Y) <= Extent.Y + Pad
		&& FMath::Abs(Local.Z) <= Extent.Z + 180.f;
}

bool AKWNeutralCampSpawner::IsSpawnBoxEmpty() const
{
	const UWorld* World = GetWorld();
	if (!World || !SpawnBox)
	{
		return true;
	}

	// 1. Check all living heroes, neutral creeps (ours or pulled), and lane minions via the fast unit registry.
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		for (AKWUnitBase* U : Events->GetUnits())
		{
			if (!U || U->IsDead() || !U->IsTargetable())
			{
				continue;
			}
			const EKWUnitKind Kind = U->GetKind();
			if (Kind == EKWUnitKind::Structure || Kind == EKWUnitKind::Pillar)
			{
				continue;
			}
			if (IsPointInsideSpawnBox(U->GetActorLocation(), U->GetUnitRadius()))
			{
				return false;
			}
		}
	}

	// 2. Check for any living Vision Wards placed inside the pull-box (Dota 2 ward camp-blocking!).
	// Matched cleanly by UClass hierarchy name ("KWVisionWard") or tag ("KW.Ward") so we avoid hard header coupling.
	static const FName WardClassName(TEXT("KWVisionWard"));
	static const FName WardTag(TEXT("KW.Ward"));
	static const FName VisionWardTag(TEXT("KW.VisionWard"));

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const AActor* Actor = *It;
		if (!Actor || Actor == this || Actor->IsActorBeingDestroyed())
		{
			continue;
		}
		bool bIsWard = Actor->Tags.Contains(WardTag) || Actor->Tags.Contains(VisionWardTag);
		if (!bIsWard)
		{
			for (const UClass* Cls = Actor->GetClass(); Cls; Cls = Cls->GetSuperClass())
			{
				if (Cls->GetFName() == WardClassName)
				{
					bIsWard = true;
					break;
				}
			}
		}
		if (bIsWard && IsPointInsideSpawnBox(Actor->GetActorLocation(), 35.f))
		{
			return false;
		}
	}

	return true;
}

int32 AKWNeutralCampSpawner::GetLivingCreepCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AKWNeutralUnit>& Ptr : ActiveCreeps)
	{
		if (const AKWNeutralUnit* N = Ptr.Get())
		{
			if (!N->IsDead())
			{
				++Count;
			}
		}
	}
	return Count;
}

AKWNeutralUnit* AKWNeutralCampSpawner::GetBestTarget(const FVector& FromLocation) const
{
	AKWNeutralUnit* Best = nullptr;
	float BestScore = BIG_NUMBER;
	for (const TWeakObjectPtr<AKWNeutralUnit>& Ptr : ActiveCreeps)
	{
		AKWNeutralUnit* N = Ptr.Get();
		if (N && N->IsTargetable())
		{
			const float Score = N->GetHealthPct() * 1500.f + FVector::Dist2D(N->GetActorLocation(), FromLocation);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = N;
			}
		}
	}
	return Best;
}

FVector AKWNeutralCampSpawner::GroundAt(const FVector& P, float HalfHeight) const
{
	const UWorld* World = GetWorld();
	const float RefZ = GetActorLocation().Z;
	if (World)
	{
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(KWCamp3LGround), false, this);
		const FVector Top(P.X, P.Y, RefZ + 800.f);
		const FVector Bot(P.X, P.Y, RefZ - 800.f);
		if (World->LineTraceSingleByChannel(Hit, Top, Bot, ECC_WorldStatic, Q))
		{
			return Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 5.f);
		}
	}
	return FVector(P.X, P.Y, RefZ + HalfHeight + 5.f);
}

void AKWNeutralCampSpawner::ApplyTierStatsToCreep(AKWNeutralUnit* Creep, const FKWCampArchetype& Arch, int32 Tier, bool bPreserveHealthPct) const
{
	if (!Creep)
	{
		return;
	}
	const float HpPct = bPreserveHealthPct ? FMath::Clamp(Creep->GetHealthPct(), 0.05f, 1.f) : 1.f;
	const float HpMult = 1.f + 0.22f * Tier;
	const float AtkMult = 1.f + 0.18f * Tier;
	const float ArmorBonus = 4.f * Tier;
	const float BountyMult = 1.f + 0.20f * Tier;

	const float ScaledHP = Arch.BaseHP * HpMult;
	const float ScaledATK = Arch.BaseATK * AtkMult;
	const float ScaledArmor = Arch.BaseArmor + ArmorBonus;
	const float ScaledGold = Arch.BaseGold * BountyMult;
	const float ScaledXp = Arch.BaseXp * BountyMult;

	Creep->InitNeutral(CampId, CampDifficulty + Tier, ScaledHP, ScaledATK, ScaledArmor, Arch.MoveSpeedMps, Arch.RangeM, ScaledGold, ScaledXp, SpawnIntervalSeconds);
	if (bPreserveHealthPct && HpPct < 0.999f)
	{
		Creep->SetHealth(ScaledHP * HpPct);
	}
	if (Tier > 0)
	{
		Creep->SetDisplayName(FText::FromString(FString::Printf(TEXT("%s T%d"), *Arch.CreepName.ToString(), Tier + 1)));
	}
	else
	{
		Creep->SetDisplayName(Arch.CreepName);
	}
}

void AKWNeutralCampSpawner::UpdateGlobalUpgradeTier(float MatchTime)
{
	const float Interval = FMath::Max(30.f, GlobalUpgradeIntervalSeconds);
	const int32 NewTier = FMath::Max(0, FMath::FloorToInt(MatchTime / Interval));
	if (NewTier <= GlobalUpgradeTier)
	{
		return;
	}

	GlobalUpgradeTier = NewTier;

	// Log once per world when the global 5-minute jungle tier advances.
	if (UWorld* World = GetWorld())
	{
		int32& LoggedTier = WorldLoggedUpgradeTier.FindOrAdd(World);
		if (GlobalUpgradeTier > LoggedTier)
		{
			LoggedTier = GlobalUpgradeTier;
			UE_LOG(LogKachiWars, Display, TEXT("KWCamps3L: Global Jungle Tier %d (+%d%% HP, +%d Armor, +%d%% ATK, +%d%% Gold/XP)"),
				GlobalUpgradeTier, GlobalUpgradeTier * 22, GlobalUpgradeTier * 4, GlobalUpgradeTier * 18, GlobalUpgradeTier * 20);
		}
	}

	// Upgrade any living idle creeps already standing in this camp cleanly.
	const FKWCampArchetype Arch = GetArchetypeForDifficulty(CampDifficulty);
	for (const TWeakObjectPtr<AKWNeutralUnit>& Ptr : ActiveCreeps)
	{
		if (AKWNeutralUnit* N = Ptr.Get())
		{
			if (!N->IsDead())
			{
				ApplyTierStatsToCreep(N, Arch, GlobalUpgradeTier, true);
			}
		}
	}
}

int32 AKWNeutralCampSpawner::SpawnWaveInternal(int32 CountToSpawn)
{
	UWorld* World = GetWorld();
	if (!World || CountToSpawn <= 0)
	{
		return 0;
	}

	const FKWCampArchetype Arch = GetArchetypeForDifficulty(CampDifficulty);
	const float HalfHeight = Arch.CreepHeightCm * 0.5f;
	const FVector Center = GetActorLocation();
	const int32 ExistingAlive = GetLivingCreepCount();

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 Spawned = 0;
	int32 Reused = 0;
	for (int32 i = 0; i < CountToSpawn; ++i)
	{
		const int32 Slot = ActiveCreeps.Num();
		const float Ring = (Slot == 0) ? 0.f : ((Slot <= 5) ? 195.f : 285.f);
		const float Angle = (float)Slot * 2.f * PI / 5.f + 0.35f;
		const FVector Offset(FMath::Cos(Angle) * Ring, FMath::Sin(Angle) * Ring, 0.f);
		const FVector SpawnLoc = GroundAt(Center + Offset, HalfHeight);
		const float YawToCenter = (-SpawnLoc).GetSafeNormal2D().Rotation().Yaw + FMath::FRandRange(-25.f, 25.f);
		const FRotator Rot(0.f, YawToCenter, 0.f);

		AKWNeutralUnit* Creep = nullptr;
		while (CreepPool.Num() > 0 && !Creep)
		{
			Creep = CreepPool.Pop(EAllowShrinking::No);
			if (!IsValid(Creep))
			{
				Creep = nullptr;
			}
		}

		if (Creep)
		{
			Creep->ReactivateAt(SpawnLoc, Rot);
			ApplyTierStatsToCreep(Creep, Arch, GlobalUpgradeTier, false);
			Creep->HomeLocation = Creep->GetActorLocation();
			++Reused;
		}
		else
		{
			Creep = World->SpawnActor<AKWNeutralUnit>(AKWNeutralUnit::StaticClass(), SpawnLoc, Rot, SP);
			if (!Creep)
			{
				continue;
			}
			ApplyTierStatsToCreep(Creep, Arch, GlobalUpgradeTier, false);
			Creep->SetMonsterKind(Arch.MonsterKind);
			Creep->SetupNeutralVisual(Arch.CreepHeightCm, Arch.Tint, Arch.CapsuleRadiusCm, HalfHeight);
			Creep->HomeLocation = Creep->GetActorLocation();
			Creep->Tags.Add(*FString::Printf(TEXT("KW.Creep3L.%s"), *CampId.ToString()));
		}

		ActiveCreeps.Add(Creep);
		++Spawned;

		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_Respawn"), Creep->GetFeetLocation(), FRotator::ZeroRotator, Arch.Tint, 0.55f, 125.f);
		}
	}

	if (Spawned > 0)
	{
		const int32 TotalAlive = GetLivingCreepCount();
		if (ExistingAlive > 0)
		{
			++CurrentStackCount;
			UE_LOG(LogKachiWars, Display, TEXT("KWCamps3L: %s STACKED! +%d creep(s) (%d pooled) -> %d/%d alive (stack x%d, tier=%d)"),
				*CampId.ToString(), Spawned, Reused, TotalAlive, MaxStackedCreeps, CurrentStackCount + 1, GlobalUpgradeTier);
		}
		else
		{
			CurrentStackCount = 0;
			UE_LOG(LogKachiWars, Display, TEXT("KWCamps3L: %s spawned %d creep(s) (%d pooled) -> %d/%d alive (tier=%d)"),
				*CampId.ToString(), Spawned, Reused, TotalAlive, MaxStackedCreeps, GlobalUpgradeTier);
		}
	}
	return Spawned;
}

int32 AKWNeutralCampSpawner::ForceSpawnWave(bool bIgnoreBlock)
{
	if (!HasAuthority())
	{
		return 0;
	}
	if (!bIgnoreBlock && !IsSpawnBoxEmpty())
	{
		return 0;
	}
	const int32 Alive = GetLivingCreepCount();
	const int32 Room = FMath::Max(0, MaxStackedCreeps - Alive);
	const int32 ToSpawn = FMath::Min(CreepsPerSpawn, Room);
	return SpawnWaveInternal(ToSpawn);
}

void AKWNeutralCampSpawner::ThinkCamp()
{
	if (!bRunning || !HasAuthority())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const float Dt = FMath::Clamp((float)(Now - LastThinkTime), 0.f, 1.f);
	LastThinkTime = Now;

	// 1. Drive AI and recycle dead corpses cleanly.
	int32 Alive = 0;
	for (int32 i = ActiveCreeps.Num() - 1; i >= 0; --i)
	{
		AKWNeutralUnit* N = ActiveCreeps[i].Get();
		if (!N)
		{
			ActiveCreeps.RemoveAt(i);
			continue;
		}
		if (N->IsDead())
		{
			if (Now - N->DiedAt > 4.0)
			{
				N->DeactivateToPool();
				CreepPool.Add(N);
				ActiveCreeps.RemoveAt(i);
			}
			continue;
		}
		++Alive;
		N->ThinkNeutral(Now, Dt);
	}
	if (Alive == 0)
	{
		CurrentStackCount = 0;
	}

	if (!IsMatchActiveForSpawning())
	{
		return;
	}

	const float MatchTime = GetEffectiveMatchTime();

	// 2. Check global 5-minute jungle tier upgrade.
	UpdateGlobalUpgradeTier(MatchTime);

	// 3. Initial wave at match start.
	const float Interval = FMath::Max(5.f, SpawnIntervalSeconds);
	if (!bInitialSpawnDone)
	{
		bInitialSpawnDone = true;
		NextSpawnIndex = FMath::Max(1, FMath::FloorToInt(MatchTime / Interval) + 1);
		if (IsSpawnBoxEmpty())
		{
			const int32 ToSpawn = FMath::Min(CreepsPerSpawn, FMath::Max(0, MaxStackedCreeps - Alive));
			SpawnWaveInternal(ToSpawn);
		}
		return;
	}

	// 4. Minute-mark Dota 2 stacking check (every SpawnIntervalSeconds = 60.0s).
	if (MatchTime >= (float)NextSpawnIndex * Interval)
	{
		while (MatchTime >= (float)NextSpawnIndex * Interval)
		{
			++NextSpawnIndex;
		}

		if (Alive >= MaxStackedCreeps)
		{
			UE_LOG(LogKachiWars, Verbose, TEXT("KWCamps3L: %s at max stack cap (%d/%d), skipping minute spawn"),
				*CampId.ToString(), Alive, MaxStackedCreeps);
			return;
		}

		if (IsSpawnBoxEmpty())
		{
			const int32 ToSpawn = FMath::Min(CreepsPerSpawn, MaxStackedCreeps - Alive);
			SpawnWaveInternal(ToSpawn);
		}
		else
		{
			UE_LOG(LogKachiWars, Log, TEXT("KWCamps3L: %s blocked at %.0fs (unit or ward inside SpawnBox)"),
				*CampId.ToString(), MatchTime);
		}
	}
}

void AKWNeutralCampSpawner::GetAllCampSpawners(const UObject* WorldContext, TArray<AKWNeutralCampSpawner*>& OutSpawners)
{
	OutSpawners.Reset();
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (int32 i = ActiveSpawners.Num() - 1; i >= 0; --i)
	{
		AKWNeutralCampSpawner* S = ActiveSpawners[i].Get();
		if (!S)
		{
			ActiveSpawners.RemoveAtSwap(i);
			continue;
		}
		if (S->GetWorld() == World)
		{
			OutSpawners.Add(S);
		}
	}
}

AKWNeutralCampSpawner* AKWNeutralCampSpawner::FindNearestActiveCamp(const UObject* WorldContext, const FVector& Location, float MaxDistCm, int32 MaxDifficulty)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	AKWNeutralCampSpawner* Best = nullptr;
	float BestDistSq = MaxDistCm * MaxDistCm;
	for (int32 i = ActiveSpawners.Num() - 1; i >= 0; --i)
	{
		AKWNeutralCampSpawner* S = ActiveSpawners[i].Get();
		if (!S)
		{
			ActiveSpawners.RemoveAtSwap(i);
			continue;
		}
		if (S->GetWorld() != World || S->CampDifficulty > MaxDifficulty || S->GetLivingCreepCount() <= 0)
		{
			continue;
		}
		const float DSq = FVector::DistSquared2D(S->GetActorLocation(), Location);
		if (DSq < BestDistSq)
		{
			BestDistSq = DSq;
			Best = S;
		}
	}
	return Best;
}
