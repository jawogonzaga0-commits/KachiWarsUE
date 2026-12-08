#include "KWArenaDirector.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWAudioSubsystem.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWItemComponent.h"
#include "KWNeutralUnit.h"
#include "KWTeleportPad.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

// =====================================================================================================================
// Power rune actor
// =====================================================================================================================

AKWPowerRune::AKWPowerRune()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	bReplicates = true;
	bAlwaysRelevant = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Crystal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crystal"));
	Crystal->SetupAttachment(Root);
	Crystal->SetRelativeLocation(FVector(0, 0, 130.f));
	Crystal->SetRelativeScale3D(FVector(0.42f, 0.42f, 0.85f));
	Halo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Halo"));
	Halo->SetupAttachment(Root);
	Halo->SetRelativeLocation(FVector(0, 0, 4.f));
	Halo->SetRelativeScale3D(FVector(2.4f, 2.4f, 0.02f));
	for (UStaticMeshComponent* C : { Crystal.Get(), Halo.Get() })
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetGenerateOverlapEvents(false);
		C->SetCastShadow(false);
	}
	if (SphereMesh.Succeeded()) Crystal->SetStaticMesh(SphereMesh.Object);
	if (CylMesh.Succeeded()) Halo->SetStaticMesh(CylMesh.Object);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(0, 0, 160.f));
	Light->SetIntensity(9000.f);
	Light->SetAttenuationRadius(650.f);
	Light->SetCastShadows(false);
}

FText AKWPowerRune::GetRuneName() const
{
	return RuneId == TEXT("haste") ? NSLOCTEXT("KW", "RuneHaste", "Haste Rune") : NSLOCTEXT("KW", "RuneDD", "Double Damage Rune");
}

FLinearColor AKWPowerRune::GetRuneColor() const
{
	return RuneId == TEXT("haste") ? KWColors::Hex(TEXT("EF4444")) : KWColors::Hex(TEXT("3B82F6"));
}

void AKWPowerRune::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWPowerRune, RuneId);
	DOREPLIFETIME(AKWPowerRune, ShrineId);
}

void AKWPowerRune::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() && !RuneId.IsNone())
	{
		ApplyRuneVisual();
	}
}

void AKWPowerRune::OnRep_RuneInit()
{
	ApplyRuneVisual();
}

void AKWPowerRune::ApplyRuneVisual()
{
	if (bRuneVisualApplied || RuneId.IsNone())
	{
		return;
	}
	bRuneVisualApplied = true;
	const FLinearColor C = GetRuneColor();
	if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial")))
	{
		if (UMaterialInstanceDynamic* M = Crystal->CreateDynamicMaterialInstance(0, Emissive)) { M->SetVectorParameterValue(TEXT("Color"), C * 8.f); Mids.Add(M); }
		if (UMaterialInstanceDynamic* M = Halo->CreateDynamicMaterialInstance(0, Emissive)) { M->SetVectorParameterValue(TEXT("Color"), C * 1.5f); Mids.Add(M); }
	}
	Light->SetLightColor(C);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Loop = Events->SpawnVfxAttached(RuneId == TEXT("haste") ? TEXT("NS_RuneHaste_Loop") : TEXT("NS_RuneDoubleDamage_Loop"), Root, C, 1.2f, 160.f);
	}
}

void AKWPowerRune::InitRune(FName InRuneId, FName InShrineId)
{
	RuneId = InRuneId;
	ShrineId = InShrineId;
	ApplyRuneVisual();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), GetActorLocation(), FRotator::ZeroRotator, GetRuneColor(), 0.9f, 200.f);
	}
}

void AKWPowerRune::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Phase += DeltaSeconds;
	Crystal->SetRelativeLocation(FVector(0, 0, 130.f + 18.f * FMath::Sin(Phase * 2.2f)));
	Crystal->SetRelativeRotation(FRotator(0.f, Phase * 90.f, 0.f));
}

void AKWPowerRune::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Loop)
	{
		Loop->DeactivateImmediate();
		Loop->ReleaseToPool();
		Loop = nullptr;
	}
	Super::EndPlay(Reason);
}

// =====================================================================================================================
// Director
// =====================================================================================================================

namespace
{
	FKWCampState MakeCamp(const TCHAR* Id, const TCHAR* Name, const TCHAR* Creep, float X, float Z, float HP, float ATK, float Armor, float MS, float Range,
		float Gold, float Xp, const TCHAR* Hex, float Height)
	{
		FKWCampState C;
		C.Id = Id;
		C.DisplayName = FText::FromString(Name);
		C.CreepName = Creep;
		C.Tier = 1;
		C.Center = FVector(KW_M(X), KW_M(Z), 0.f);
		C.Count = 3;
		C.MaxCount = 5;
		C.HP = HP; C.ATK = ATK; C.Armor = Armor; C.MoveSpeed = MS; C.Range = Range; C.Gold = Gold; C.Xp = Xp;
		C.RespawnSeconds = 30.f;
		C.Tint = KWColors::Hex(Hex);
		C.CreepHeight = Height;
		return C;
	}
}

AKWArenaDirector::AKWArenaDirector()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	for (int32 T = 0; T < 2; ++T)
	{
		Pads[T][0] = Pads[T][1] = FVector::ZeroVector;
	}
}

FVector AKWArenaDirector::GroundAt(const FVector& P, float HalfHeight) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWDirectorGround), false);
	const FVector Top(P.X, P.Y, GroundZ + 3000.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Top, FVector(P.X, P.Y, GroundZ - 3000.f), ECC_WorldStatic, Q))
	{
		return Hit.ImpactPoint + FVector(0, 0, HalfHeight + 5.f);
	}
	return FVector(P.X, P.Y, GroundZ + HalfHeight + 5.f);
}

void AKWArenaDirector::InitTeleportPads(const FKWArenaMarkers& Markers, float InGroundZ)
{
	if (bPadsInitialized)
	{
		return;
	}
	bPadsInitialized = true;
	GroundZ = InGroundZ;

	UWorld* World = GetWorld();
	FVector ThreeLaneMarker, SkybridgeMarker;
	const FString LvlName = World ? UGameplayStatics::GetCurrentLevelName(World, true) : FString();
	bThreeLaneMode = Markers.Get(TEXT("KW.Map.ThreeLane"), ThreeLaneMarker) || LvlName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase);
	bSkybridgeMode = !bThreeLaneMode && (Markers.Get(TEXT("KW.Map.Skybridge"), SkybridgeMarker) || LvlName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase));

	for (uint8 T = 0; T < 2; ++T)
	{
		const FString Team = KWTeam::Name(T);
		bPad[T][0] = Markers.Get(FString::Printf(TEXT("KW.Teleport.%s.Base"), *Team), Pads[T][0]);
		bPad[T][1] = Markers.Get(FString::Printf(TEXT("KW.Teleport.%s.Mid"), *Team), Pads[T][1]);

		// Map-aware fallback pairs when a level does not have baked KW.Teleport.* TargetPoints yet
		if ((!bPad[T][0] || !bPad[T][1]) && bThreeLaneMode)
		{
			const float Sign = (T == KWTeam::Red) ? 1.f : -1.f;
			Pads[T][0] = FVector(-6050.f * Sign, 6550.f * Sign, 120.f);
			Pads[T][1] = FVector(-2350.f * Sign, 2350.f * Sign, 0.f);
			bPad[T][0] = true;
			bPad[T][1] = true;
		}
		else if ((!bPad[T][0] || !bPad[T][1]) && bSkybridgeMode)
		{
			const float Sign = (T == KWTeam::Red) ? 1.f : -1.f;
			Pads[T][0] = FVector(-5150.f * Sign, -720.f * Sign, 0.f);
			Pads[T][1] = FVector(-2750.f * Sign, -650.f * Sign, 0.f);
			bPad[T][0] = true;
			bPad[T][1] = true;
		}

		for (int32 k = 0; k < 2; ++k)
		{
			if (bPad[T][k])
			{
				Pads[T][k] = GroundAt(Pads[T][k], 0.f);
			}
		}
	}

	PadActors.SetNum(4);
	int32 SpawnedCount = 0;
	if (World && HasAuthority())
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (uint8 T = 0; T < 2; ++T)
		{
			if (!bPad[T][0] || !bPad[T][1])
			{
				continue;
			}
			for (int32 k = 0; k < 2; ++k)
			{
				const int32 Idx = T * 2 + k;
				// Seat the armored plinth flush on the static floor surface (GroundAt adds +5 cm safety offset)
				const FVector FloorLoc(Pads[T][k].X, Pads[T][k].Y, Pads[T][k].Z - 5.f);
				const FVector LinkedLoc = Pads[T][1 - k];
				const FString DestLabel = (k == 0) ? TEXT("MID") : TEXT("BASE");
				if (AKWTeleportPad* Pad = World->SpawnActor<AKWTeleportPad>(AKWTeleportPad::StaticClass(), FloorLoc, FRotator::ZeroRotator, SP))
				{
					Pad->InitPad(T, k == 0, LinkedLoc, DestLabel);
					PadActors[Idx] = Pad;
					++SpawnedCount;
				}
			}
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWTeleport: initialized %d holographic pads (3lane=%d skybridge=%d red=%d/%d blue=%d/%d)"),
		SpawnedCount, bThreeLaneMode ? 1 : 0, bSkybridgeMode ? 1 : 0, bPad[0][0], bPad[0][1], bPad[1][0], bPad[1][1]);
}

void AKWArenaDirector::StartDirector(const FKWArenaMarkers& Markers, float InGroundZ)
{
	GroundZ = InGroundZ;
	StartTime = GetWorld()->GetTimeSeconds();
	LastThink = StartTime;

	FVector ThreeLaneMarker, SkybridgeMarker;
	const FString LvlName = GetWorld() ? UGameplayStatics::GetCurrentLevelName(GetWorld(), true) : FString();
	bThreeLaneMode = Markers.Get(TEXT("KW.Map.ThreeLane"), ThreeLaneMarker) || LvlName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase);
	bSkybridgeMode = !bThreeLaneMode && (Markers.Get(TEXT("KW.Map.Skybridge"), SkybridgeMarker) || LvlName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase));

	// Tier-1 classic camps (skipped on 3-Lane Cyber Rift, which uses 8 stackable AKWNeutralCampSpawner actors, and on Skybridge ARAM).
	Camps.Reset();
	if (!bThreeLaneMode && !bSkybridgeMode)
	{
		Camps.Add(MakeCamp(TEXT("NWScouts"), TEXT("NW Husk Scouts"), TEXT("Husk Scout"), -24.8f, -19.2f, 600, 36, 6, 3.8f, 2.3f, 280, 160, TEXT("A78BFA"), 150.f));
		Camps.Add(MakeCamp(TEXT("SWSpiders"), TEXT("SW Forest Spiders"), TEXT("Forest Spider"), -22.0f, 16.5f, 650, 38, 5, 4.1f, 2.2f, 300, 175, TEXT("22C55E"), 140.f));
		Camps.Add(MakeCamp(TEXT("NEBandits"), TEXT("NE Rogue Bandits"), TEXT("Rogue Bandit"), 22.0f, -16.5f, 760, 44, 8, 4.2f, 2.3f, 380, 210, TEXT("F59E0B"), 165.f));
		Camps.Add(MakeCamp(TEXT("SESpiders"), TEXT("SE Forest Spiders"), TEXT("Forest Spider"), 24.8f, 19.2f, 650, 38, 5, 4.1f, 2.2f, 300, 175, TEXT("22C55E"), 140.f));
		for (int32 i = 0; i < Camps.Num(); ++i)
		{
			FVector P;
			if (Markers.Get(FString::Printf(TEXT("KW.Camp.%s"), *Camps[i].Id.ToString()), P))
			{
				Camps[i].Center = FVector(P.X, P.Y, GroundZ);
			}
			SpawnCampCreeps(i, Camps[i].Count);
		}
	}

	// Separated North & South Final Bosses: Boss Lisa in North Pit, Boss Jensen in South Pit (skipped on Skybridge ARAM).
	BossSouthTier = 0;
	BossNorthTier = 0;
	if (bSkybridgeMode)
	{
		bHasBoss = false;
	}
	else
	{
		FVector BossP;
		bHasBoss = true;
		if (Markers.Get(TEXT("KW.Boss.SouthWarlord"), BossP))
		{
			BossSouthHome = BossP;
		}
		if (Markers.Get(TEXT("KW.Boss.NorthTitan"), BossP))
		{
			BossNorthHome = BossP;
		}
		SpawnBoss(false);
		SpawnBossSecondary(false);
		if (AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
		{
			GM->AnnounceObjective(TEXT("boss_spawn"), NSLOCTEXT("KW", "NorthSouthBossSpawn", "NORTH & SOUTH BOSSES AWAKENED!"),
				NSLOCTEXT("KW", "NorthSouthBossSpawnSub", "Boss Lisa guards the North Pit  \u00B7  Boss Jensen guards the South Pit"), KWColors::Hex(TEXT("22C55E")), KWTeam::Neutral, 8);
		}
	}

	// Rune shrines + pads.
	RuneShrines.Reset();
	if (bSkybridgeMode)
	{
		// Single contested Center Relic Rune at KW.Rune.North (0, 0) on Skybridge ARAM
		RuneShrines.Add(TEXT("Center"), Markers.GetOr(TEXT("KW.Rune.North"), FVector(0.f, 0.f, GroundZ)));
		NextRuneTime = StartTime + 45.f;
	}
	else
	{
		RuneShrines.Add(TEXT("North"), Markers.GetOr(TEXT("KW.Rune.North"), FVector(950.f, -2500.f, GroundZ)));
		RuneShrines.Add(TEXT("South"), Markers.GetOr(TEXT("KW.Rune.South"), FVector(-950.f, 2500.f, GroundZ)));
		NextRuneTime = StartTime + RuneInterval;
	}
	InitTeleportPads(Markers, InGroundZ);

	FTimerManager& TM = GetWorldTimerManager();
	TM.SetTimer(ThinkTimer, this, &AKWArenaDirector::Think, 0.2f, true);
	if (Camps.Num() > 0)
	{
		TM.SetTimer(EscalationTimer, this, &AKWArenaDirector::EscalateCamps, 60.f, true);
	}
	TM.SetTimer(StatusTimer, this, &AKWArenaDirector::LogStatus, 10.f, true, 5.f);
	bRunning = true;
	UE_LOG(LogKachiWars, Display, TEXT("KWCamp: director started (skybridge=%d 3lane=%d) — %d camps (%d creeps), bosses=%d, runes=%d every %.0f s, pads red=%d/%d blue=%d/%d"),
		bSkybridgeMode ? 1 : 0, bThreeLaneMode ? 1 : 0, Camps.Num(), GetCreepCount(), bHasBoss ? 2 : 0, RuneShrines.Num(), RuneInterval, bPad[0][0], bPad[0][1], bPad[1][0], bPad[1][1]);
}

void AKWArenaDirector::StopDirector()
{
	bRunning = false;
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	GetWorldTimerManager().ClearTimer(EscalationTimer);
	for (FKWCampState& C : Camps)
	{
		for (const TWeakObjectPtr<AKWNeutralUnit>& U : C.Units)
		{
			if (AKWNeutralUnit* N = U.Get())
			{
				if (AController* Ctl = N->GetController()) Ctl->StopMovement();
			}
		}
	}
}

void AKWArenaDirector::SpawnCampCreeps(int32 CampIndex, int32 Num)
{
	if (!Camps.IsValidIndex(CampIndex))
	{
		return;
	}
	FKWCampState& C = Camps[CampIndex];
	UWorld* World = GetWorld();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	int32 Spawned = 0;
	int32 Reused = 0;
	for (int32 i = 0; i < Num; ++i)
	{
		if (GetCreepCount() >= GlobalCreepCap)
		{
			break;
		}
		const int32 Slot = C.Units.Num();
		const float Ang = Slot * 2.f * PI / 5.f + 0.3f;
		const float R = Slot == 0 ? 0.f : 260.f;
		const float HalfHeight = C.CreepHeight * 0.5f;
		const FVector P = GroundAt(C.Center + FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, 0.f), HalfHeight);
		// Face inward toward the arena centre with natural spread so neutral monsters look alert, not at outer walls.
		const float ToCenterYaw = (-P).GetSafeNormal2D().Rotation().Yaw + FMath::FRandRange(-25.f, 25.f);
		const FRotator Rot(0.f, ToCenterYaw, 0.f);
		AKWNeutralUnit* N = nullptr;
		while (C.Pool.Num() > 0 && !N)
		{
			N = C.Pool.Pop(EAllowShrinking::No);
			if (!IsValid(N)) N = nullptr;
		}
		if (N)
		{
			N->ReactivateAt(P, Rot);
			++Reused;
		}
		else
		{
			N = World->SpawnActor<AKWNeutralUnit>(AKWNeutralUnit::StaticClass(), P, Rot, SP);
			if (!N)
			{
				continue;
			}
			N->InitNeutral(C.Id, C.Tier, C.HP, C.ATK, C.Armor, C.MoveSpeed, C.Range, C.Gold, C.Xp, C.RespawnSeconds);
			N->SetDisplayName(FText::FromName(C.CreepName));
			N->SetupNeutralVisual(C.CreepHeight, C.Tint, 45.f, HalfHeight);
			N->HomeLocation = N->GetActorLocation();
			N->Tags.Add(*FString::Printf(TEXT("KW.Creep.%s"), *C.Id.ToString()));
		}
		C.Units.Add(N);
		++Spawned;
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->SpawnVfx(TEXT("NS_Respawn"), N->GetFeetLocation(), FRotator::ZeroRotator, C.Tint, 0.5f, 120.f);
		}
	}
	if (Spawned > 0)
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWCamp: %s spawned %d creep(s) (%d from pool; now %d alive, target %d, esc %d, global %d/%d)"), *C.DisplayName.ToString(), Spawned, Reused,
			GetAliveCount(C), C.Count, Escalation, GetCreepCount(), GlobalCreepCap);
	}
}

void AKWArenaDirector::SpawnBoss(bool bAnnounce)
{
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const float TierScale = 1.f + 0.07f * FMath::Min(BossSouthTier, 4);
	// South Boss Pit / SW Alcove: Boss Jensen faces straight out toward arena center (0,0) (-45 deg on Tactical Coliseum v2, -90 deg on N/S pits).
	const FVector P = GroundAt(BossSouthHome, 205.f * TierScale);
	const FVector ToCenter(-BossSouthHome.X, -BossSouthHome.Y, 0.f);
	const float FaceYaw = ToCenter.IsNearlyZero() ? -90.f : ToCenter.Rotation().Yaw;
	Boss = GetWorld()->SpawnActor<AKWWorldBoss>(AKWWorldBoss::StaticClass(), P, FRotator(0.f, FaceYaw, 0.f), SP);
	BossRespawnAt = -1.0;
	if (!Boss)
	{
		return;
	}
	Boss->InitBoss(BossId, BossSouthTier);
	Boss->SetUseRandomizedRespawn(bThreeLaneMode);
	Boss->HomeLocation = Boss->GetActorLocation();
	Boss->Tags.Add(*FString::Printf(TEXT("KW.BossUnit.%s"), *BossId.ToString()));
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), Boss->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("22C55E")), 2.f + 0.3f * BossSouthTier, 450.f);
		if (BossSouthTier >= 1)
		{
			Events->SpawnVfx(TEXT("NS_LevelUp"), Boss->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("22C55E")), 2.2f, 380.f);
		}
	}
	if (bAnnounce)
	{
		if (AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
		{
			const FString Title = BossSouthTier >= 1
				? FString::Printf(TEXT("BOSS JENSEN RESURRECTED — %s!"), *AKWWorldBoss::GetTierRoman(BossSouthTier))
				: TEXT("SOUTH BOSS AWAKENED!");
			const FString Sub = BossSouthTier >= 1
				? FString::Printf(TEXT("Upgraded RTX Overclock in the South Pit (+%d%% HP, +%d%% ATK, %d g bounty)"), BossSouthTier * 35, BossSouthTier * 25, FMath::RoundToInt(Boss->TeamGold))
				: TEXT("Boss Jensen returns to the South Pit");
			GM->AnnounceObjective(TEXT("boss_spawn"), FText::FromString(Title), FText::FromString(Sub), KWColors::Hex(TEXT("22C55E")), KWTeam::Neutral, 9);
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: South %s (tier=%d) spawned at (%.1f, %.1f) m, HP %.0f, ATK %.0f"),
		*Boss->GetDisplayName().ToString(), BossSouthTier, P.X / 100.f, P.Y / 100.f, Boss->GetMaxHealth(), Boss->GetAttributes()->GetAttackDamage());
}

void AKWArenaDirector::SpawnBossSecondary(bool bAnnounce)
{
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const float TierScale = 1.f + 0.07f * FMath::Min(BossNorthTier, 4);
	// North Boss Pit / NE Alcove: Boss Lisa faces straight out toward arena center (0,0) (+135 deg on Tactical Coliseum v2, +90 deg on N/S pits).
	const FVector P = GroundAt(BossNorthHome, 205.f * TierScale);
	const FVector ToCenter(-BossNorthHome.X, -BossNorthHome.Y, 0.f);
	const float FaceYaw = ToCenter.IsNearlyZero() ? 90.f : ToCenter.Rotation().Yaw;
	BossSecondary = GetWorld()->SpawnActor<AKWWorldBoss>(AKWWorldBoss::StaticClass(), P, FRotator(0.f, FaceYaw, 0.f), SP);
	BossSecondaryRespawnAt = -1.0;
	if (!BossSecondary)
	{
		return;
	}
	BossSecondary->InitBoss(BossSecondaryId, BossNorthTier);
	BossSecondary->SetUseRandomizedRespawn(bThreeLaneMode);
	BossSecondary->HomeLocation = BossSecondary->GetActorLocation();
	BossSecondary->Tags.Add(*FString::Printf(TEXT("KW.BossUnit.%s"), *BossSecondaryId.ToString()));
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), BossSecondary->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("EF4444")), 2.f + 0.3f * BossNorthTier, 450.f);
		if (BossNorthTier >= 1)
		{
			Events->SpawnVfx(TEXT("NS_LevelUp"), BossSecondary->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("EF4444")), 2.2f, 380.f);
		}
	}
	if (bAnnounce)
	{
		if (AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
		{
			const FString Title = BossNorthTier >= 1
				? FString::Printf(TEXT("BOSS LISA RESURRECTED — %s!"), *AKWWorldBoss::GetTierRoman(BossNorthTier))
				: TEXT("NORTH BOSS AWAKENED!");
			const FString Sub = BossNorthTier >= 1
				? FString::Printf(TEXT("Upgraded Ryzen Overclock in the North Pit (+%d%% HP, +%d%% ATK, %d g bounty)"), BossNorthTier * 35, BossNorthTier * 25, FMath::RoundToInt(BossSecondary->TeamGold))
				: TEXT("Boss Lisa returns to the North Pit");
			GM->AnnounceObjective(TEXT("boss_spawn"), FText::FromString(Title), FText::FromString(Sub), KWColors::Hex(TEXT("EF4444")), KWTeam::Neutral, 9);
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWBoss: North %s (tier=%d) spawned at (%.1f, %.1f) m, HP %.0f, ATK %.0f"),
		*BossSecondary->GetDisplayName().ToString(), BossNorthTier, P.X / 100.f, P.Y / 100.f, BossSecondary->GetMaxHealth(), BossSecondary->GetAttributes()->GetAttackDamage());
}

int32 AKWArenaDirector::GetAliveCount(const FKWCampState& Camp) const
{
	int32 N = 0;
	for (const TWeakObjectPtr<AKWNeutralUnit>& U : Camp.Units)
	{
		if (U.IsValid() && !U->IsDead())
		{
			++N;
		}
	}
	return N;
}

int32 AKWArenaDirector::GetCreepCount() const
{
	int32 N = 0;
	for (const FKWCampState& C : Camps)
	{
		N += GetAliveCount(C);
	}
	return N;
}

int32 AKWArenaDirector::FindCamp(const FVector& Location, float MaxDistCm, int32 MaxTier) const
{
	int32 Best = INDEX_NONE;
	float BestD = MaxDistCm * MaxDistCm;
	for (int32 i = 0; i < Camps.Num(); ++i)
	{
		const FKWCampState& C = Camps[i];
		if (C.Tier > MaxTier || GetAliveCount(C) == 0)
		{
			continue;
		}
		const float D = FVector::DistSquared2D(C.Center, Location);
		if (D < BestD)
		{
			BestD = D;
			Best = i;
		}
	}
	return Best;
}

AKWNeutralUnit* AKWArenaDirector::GetCampTarget(int32 Index, const FVector& Location) const
{
	if (!Camps.IsValidIndex(Index))
	{
		return nullptr;
	}
	AKWNeutralUnit* Best = nullptr;
	float BestScore = BIG_NUMBER;
	for (const TWeakObjectPtr<AKWNeutralUnit>& U : Camps[Index].Units)
	{
		AKWNeutralUnit* N = U.Get();
		if (N && N->IsTargetable())
		{
			// Prefer the lowest-HP creep, then the closest (last-hit friendly).
			const float Score = N->GetHealthPct() * 1500.f + FVector::Dist2D(N->GetActorLocation(), Location);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = N;
			}
		}
	}
	return Best;
}

AKWWorldBoss* AKWArenaDirector::GetBoss() const
{
	const bool bA = Boss && !Boss->IsDead();
	const bool bB = BossSecondary && !BossSecondary->IsDead();
	if (bA && bB)
	{
		// Prefer whichever twin boss is currently fighting / lower HP
		if (BossSecondary->GetAggroTarget() && !Boss->GetAggroTarget()) return BossSecondary.Get();
		if (Boss->GetAggroTarget() && !BossSecondary->GetAggroTarget()) return Boss.Get();
		if (BossSecondary->GetHealthPct() < Boss->GetHealthPct() - 0.01f) return BossSecondary.Get();
		return Boss.Get();
	}
	if (bA) return Boss.Get();
	if (bB) return BossSecondary.Get();
	return nullptr;
}

AKWWorldBoss* AKWArenaDirector::GetBossSecondary() const
{
	return (BossSecondary && !BossSecondary->IsDead()) ? BossSecondary.Get() : nullptr;
}

AKWWorldBoss* AKWArenaDirector::GetNearestBoss(const FVector& Location) const
{
	const bool bA = Boss && !Boss->IsDead();
	const bool bB = BossSecondary && !BossSecondary->IsDead();
	if (bA && bB)
	{
		const float DA = FVector::DistSquared2D(Boss->GetActorLocation(), Location);
		const float DB = FVector::DistSquared2D(BossSecondary->GetActorLocation(), Location);
		return DB < DA ? BossSecondary.Get() : Boss.Get();
	}
	if (bA) return Boss.Get();
	if (bB) return BossSecondary.Get();
	return nullptr;
}

float AKWArenaDirector::GetBossSouthRespawnIn() const
{
	if (Boss && !Boss->IsDead()) return 0.f;
	return BossRespawnAt > 0.0 ? FMath::Max(0.f, (float)(BossRespawnAt - GetWorld()->GetTimeSeconds())) : 0.f;
}

float AKWArenaDirector::GetBossNorthRespawnIn() const
{
	if (BossSecondary && !BossSecondary->IsDead()) return 0.f;
	return BossSecondaryRespawnAt > 0.0 ? FMath::Max(0.f, (float)(BossSecondaryRespawnAt - GetWorld()->GetTimeSeconds())) : 0.f;
}

float AKWArenaDirector::GetBossRespawnIn() const
{
	const double Now = GetWorld()->GetTimeSeconds();
	float Best = 0.f;
	if (!GetBoss())
	{
		if (BossRespawnAt > 0.0) Best = FMath::Max(0.f, (float)(BossRespawnAt - Now));
		if (BossSecondaryRespawnAt > 0.0)
		{
			const float B2 = FMath::Max(0.f, (float)(BossSecondaryRespawnAt - Now));
			Best = (Best > 0.f) ? FMath::Min(Best, B2) : B2;
		}
	}
	return Best;
}

TArray<AKWPowerRune*> AKWArenaDirector::GetActiveRunes() const
{
	TArray<AKWPowerRune*> Out;
	for (AKWPowerRune* R : Runes)
	{
		if (IsValid(R)) Out.Add(R);
	}
	return Out;
}

float AKWArenaDirector::GetNextRuneIn() const
{
	return FMath::Max(0.f, (float)(NextRuneTime - GetWorld()->GetTimeSeconds()));
}

bool AKWArenaDirector::GetPad(uint8 Team, bool bBase, FVector& Out) const
{
	if (Team > KWTeam::Blue || !bPad[Team][bBase ? 0 : 1])
	{
		return false;
	}
	Out = Pads[Team][bBase ? 0 : 1];
	return true;
}

void AKWArenaDirector::EscalateCamps()
{
	if (!bRunning)
	{
		return;
	}
	++Escalation;
	for (int32 i = 0; i < Camps.Num(); ++i)
	{
		FKWCampState& C = Camps[i];
		C.Count = FMath::Min(C.MaxCount, 3 + Escalation);
		const int32 Alive = GetAliveCount(C);
		if (Alive > 0 && Alive < C.Count)
		{
			SpawnCampCreeps(i, 1);
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWCamp: escalation %d — camps now spawn %d creeps (global %d/%d)"), Escalation, FMath::Min(5, 3 + Escalation), GetCreepCount(), GlobalCreepCap);
}

void AKWArenaDirector::SpawnRunes()
{
	for (AKWPowerRune* R : Runes)
	{
		if (IsValid(R)) R->Destroy();
	}
	Runes.Reset();
	FString Names;
	// One Haste and one Double Damage per spawn, sides chosen at random (per-shrine RandBool produced the same type at
	// both shrines in 7 of 7 autoplay spawns).
	bool bHasteFirst = FMath::FRand() < 0.5f;
	for (const TPair<FName, FVector>& Shrine : RuneShrines)
	{
		const FName RuneId = bHasteFirst ? FName(TEXT("haste")) : FName(TEXT("double_damage"));
		bHasteFirst = !bHasteFirst;
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector P = GroundAt(Shrine.Value, 0.f);
		if (AKWPowerRune* R = GetWorld()->SpawnActor<AKWPowerRune>(AKWPowerRune::StaticClass(), P, FRotator::ZeroRotator, SP))
		{
			R->InitRune(RuneId, Shrine.Key);
			Runes.Add(R);
			Names += FString::Printf(TEXT("%s%s=%s"), Names.IsEmpty() ? TEXT("") : TEXT(", "), *Shrine.Key.ToString(), *RuneId.ToString());
		}
	}
	if (AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
	{
		if (bSkybridgeMode)
		{
			GM->AnnounceObjective(TEXT("runes"), NSLOCTEXT("KW", "SkyRelicSpawned", "CENTER RELIC SPAWNED!"),
				NSLOCTEXT("KW", "SkyRelicSub", "Contest the glowing Skybridge Center Relic"), KWColors::Hex(TEXT("00E5FF")), KWTeam::Neutral, 6);
		}
		else
		{
			GM->AnnounceObjective(TEXT("runes"), NSLOCTEXT("KW", "RunesSpawned", "POWER RUNES SPAWNED!"),
				NSLOCTEXT("KW", "RunesSub", "Contest the North & South shrines"), KWColors::Hex(TEXT("FACC15")), KWTeam::Neutral, 6);
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWRune: spawned %s"), *Names);
}

void AKWArenaDirector::Think()
{
	if (!bRunning)
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const float Dt = FMath::Clamp((float)(Now - LastThink), 0.f, 1.f);
	LastThink = Now;
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);

	// ---- camps ----
	for (int32 i = 0; i < Camps.Num(); ++i)
	{
		FKWCampState& C = Camps[i];
		int32 Alive = 0;
		for (int32 k = C.Units.Num() - 1; k >= 0; --k)
		{
			AKWNeutralUnit* N = C.Units[k].Get();
			if (!N)
			{
				C.Units.RemoveAt(k);
				continue;
			}
			if (N->IsDead())
			{
				if (Now - N->DiedAt > 4.0)
				{
					N->DeactivateToPool();
					C.Pool.Add(N);
					C.Units.RemoveAt(k);
				}
				continue;
			}
			++Alive;
			N->ThinkNeutral(Now, Dt);
		}
		if (Alive == 0)
		{
			if (C.RespawnAt <= 0.0)
			{
				C.RespawnAt = Now + C.RespawnSeconds;
				C.TimesCleared++;
				UE_LOG(LogKachiWars, Display, TEXT("KWCamp: %s cleared (x%d) — respawn in %.0f s"), *C.DisplayName.ToString(), C.TimesCleared, C.RespawnSeconds);
			}
			C.RespawnIn = FMath::Max(0.f, (float)(C.RespawnAt - Now));
			if (Now >= C.RespawnAt && C.Units.Num() == 0)
			{
				C.RespawnAt = 0.0;
				C.RespawnIn = 0.f;
				SpawnCampCreeps(i, C.Count);
			}
		}
		else
		{
			C.RespawnAt = 0.0;
			C.RespawnIn = 0.f;
		}
	}

	// ---- twin final bosses (Boss Jensen & Boss Lisa) ----
	if (bHasBoss)
	{
		if (Boss && !Boss->IsDead())
		{
			Boss->ThinkNeutral(Now, Dt);
		}
		else if (Boss && Boss->IsDead() && BossRespawnAt < 0.0)
		{
			BossRespawnAt = Now + Boss->ComputeNextRespawnTime();
		}
		if (Boss && Boss->IsDead() && Now - Boss->DiedAt > 6.0)
		{
			Boss->Destroy();
			Boss = nullptr;
		}
		if (!Boss && BossRespawnAt > 0.0 && Now >= BossRespawnAt)
		{
			++BossSouthTier;
			SpawnBoss(true);
		}

		if (BossSecondary && !BossSecondary->IsDead())
		{
			BossSecondary->ThinkNeutral(Now, Dt);
		}
		else if (BossSecondary && BossSecondary->IsDead() && BossSecondaryRespawnAt < 0.0)
		{
			BossSecondaryRespawnAt = Now + BossSecondary->ComputeNextRespawnTime();
		}
		if (BossSecondary && BossSecondary->IsDead() && Now - BossSecondary->DiedAt > 6.0)
		{
			BossSecondary->Destroy();
			BossSecondary = nullptr;
		}
		if (!BossSecondary && BossSecondaryRespawnAt > 0.0 && Now >= BossSecondaryRespawnAt)
		{
			++BossNorthTier;
			SpawnBossSecondary(true);
		}
	}

	// ---- runes ----
	if (Now >= NextRuneTime)
	{
		NextRuneTime = Now + RuneInterval;
		SpawnRunes();
	}
	if (!Events)
	{
		return;
	}
	for (int32 r = Runes.Num() - 1; r >= 0; --r)
	{
		AKWPowerRune* R = Runes[r];
		if (!IsValid(R))
		{
			Runes.RemoveAt(r);
			continue;
		}
		for (AKWUnitBase* U : Events->GetUnits())
		{
			AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
			if (H && H->IsTargetable() && FVector::Dist2D(H->GetActorLocation(), R->GetActorLocation()) <= RunePickupRadius + H->GetUnitRadius())
			{
				H->ApplyRune(R->GetRuneId());
				UE_LOG(LogKachiWars, Display, TEXT("KWRune: %s (%s) picked %s at %s shrine"), *H->GetDisplayName().ToString(), *KWTeam::Name(H->GetTeam()),
					*R->GetRuneName().ToString(), *R->GetShrineId().ToString());
				Events->SpawnVfx(TEXT("NS_LevelUp"), H->GetFeetLocation(), FRotator::ZeroRotator, R->GetRuneColor(), 1.f, 150.f);
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
				{
					Audio->PlayWorldSfx(TEXT("rune_pickup"), H->GetActorLocation(), 1.f, 0.92f);
				}
				if (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer)
				{
					if (AKWGameState* GS = World->GetGameState<AKWGameState>())
					{
						GS->MulticastWorldSfx(TEXT("rune_pickup"), H->GetActorLocation(), 1.f);
					}
				}
				if (H->IsPlayerHero())
				{
					Events->Toast(FText::Format(NSLOCTEXT("KW", "RunePicked", "{0} acquired!"), R->GetRuneName()));
				}
				R->Destroy();
				Runes.RemoveAt(r);
				break;
			}
		}
	}

	// ---- teleport pads ----
	for (AKWUnitBase* U : Events->GetUnits())
	{
		AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
		if (!H || !H->IsTargetable() || H->GetTeam() > KWTeam::Blue || H->GetTeleportCooldownRemaining() > 0.f || H->IsInForcedMove())
		{
			continue;
		}
		const uint8 T = H->GetTeam();
		for (int32 k = 0; k < 2; ++k)
		{
			if (bPad[T][k] && bPad[T][1 - k] && FVector::Dist2D(H->GetActorLocation(), Pads[T][k]) <= PadTriggerRadius)
			{
				// AI-driven heroes only take the mid -> base jump when they are heading home (the mid pad sits on the lane).
				const AKWHeroAIController* HC = H->GetHeroController();
				if (k == 1 && HC && HC->IsBrainEnabled() && HC->GetGoal() != EKWBotGoal::Retreat && HC->GetGoal() != EKWBotGoal::Teleport)
				{
					continue;
				}
				H->TeleportViaPad(Pads[T][1 - k], PadCooldown);
				const int32 SrcIdx = T * 2 + k;
				const int32 DstIdx = T * 2 + (1 - k);
				if (PadActors.IsValidIndex(SrcIdx) && IsValid(PadActors[SrcIdx]))
				{
					PadActors[SrcIdx]->MulticastTriggerWarp(false);
				}
				if (PadActors.IsValidIndex(DstIdx) && IsValid(PadActors[DstIdx]))
				{
					PadActors[DstIdx]->MulticastTriggerWarp(true);
				}
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
				{
					Audio->PlayWorldSfx(TEXT("flash_step"), Pads[T][k], 0.96f, 0.78f);
					Audio->PlayWorldSfx(TEXT("teleport_pad"), Pads[T][1 - k], 1.f, 0.92f);
				}
				if (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer)
				{
					if (AKWGameState* GS = World->GetGameState<AKWGameState>())
					{
						GS->MulticastWorldSfx(TEXT("flash_step"), Pads[T][k], 0.96f);
						GS->MulticastWorldSfx(TEXT("teleport_pad"), Pads[T][1 - k], 1.f);
					}
				}
				UE_LOG(LogKachiWars, Display, TEXT("KWTeleport: %s (%s) %s pad -> %s pad"), *H->GetDisplayName().ToString(), *KWTeam::Name(T),
					k == 0 ? TEXT("base") : TEXT("mid"), k == 0 ? TEXT("mid") : TEXT("base"));
				break;
			}
		}
	}
}

void AKWArenaDirector::LogStatus()
{
	const AKWGameState* GS = GetWorld()->GetGameState<AKWGameState>();
	FString CampStr;
	for (const FKWCampState& C : Camps)
	{
		CampStr += FString::Printf(TEXT("%s:%d/%d%s "), *C.Id.ToString(), GetAliveCount(C), C.Count, C.RespawnIn > 0.f ? *FString::Printf(TEXT("(r%.0f)"), C.RespawnIn) : TEXT(""));
	}
	FString BossStr = TEXT("none");
	if (AKWWorldBoss* B = GetBoss())
	{
		BossStr = FString::Printf(TEXT("%.0f%%%s kills=%d"), B->GetHealthPct() * 100.f, B->GetAggroTarget() ? *FString::Printf(TEXT(" fighting %s"), *B->GetAggroTarget()->GetDisplayName().ToString()) : TEXT(""), B->KillCount);
	}
	else if (bHasBoss)
	{
		BossStr = FString::Printf(TEXT("respawn %.0fs"), GetBossRespawnIn());
	}
	FString RuneStr;
	for (const AKWPowerRune* R : Runes)
	{
		if (IsValid(R)) RuneStr += FString::Printf(TEXT("%s=%s "), *R->GetShrineId().ToString(), *R->GetRuneId().ToString());
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWObjectives: t=%.0f esc=%d creeps=%d camps=[%s] boss=[%s] runes=[%s] nextRune=%.0fs"),
		GS ? GS->GetMatchTime() : 0.f, Escalation, GetCreepCount(), *CampStr.TrimEnd(), *BossStr, *RuneStr.TrimEnd(), GetNextRuneIn());

	// Heroes: level, gold, items (shop verification).
	if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		FString HeroStr;
		for (AKWUnitBase* U : Events->GetUnits())
		{
			if (const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U))
			{
				FString ItemsStr;
				if (const UKWItemComponent* I = H->GetItems())
				{
					for (int32 s = 0; s < UKWItemComponent::NumSlots; ++s)
					{
						const FKWItemDef* D = UKWItemData::Find(I->GetItemInSlot(s));
						ItemsStr += D ? D->Symbol : FString(TEXT("-"));
						if (s < UKWItemComponent::NumSlots - 1) ItemsStr += TEXT(",");
					}
				}
				const AKWHeroAIController* HC = H->GetHeroController();
				HeroStr += FString::Printf(TEXT("%s%s L%d %.0fg [%s] kda=%d/%d/%d dmg=%.0f/%.0f goal=%d%s%s%s; "), H->GetTeam() == KWTeam::Red ? TEXT("R:") : TEXT("B:"), *H->GetClassDef().Id.ToString(), H->GetHeroLevel(),
					H->GetGold(), *ItemsStr, H->Kills, H->Deaths, H->Assists, H->HeroDamageDealt, H->DamageTaken, HC ? (int32)HC->GetGoal() : -1,
					H->IsDead() ? TEXT(" dead") : TEXT(""), H->GetHasteRemaining() > 0.f ? TEXT(" HASTE") : TEXT(""), H->GetDoubleDamageRemaining() > 0.f ? TEXT(" DD") : TEXT(""));
			}
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWHeroes: %s"), *HeroStr);
	}
}
