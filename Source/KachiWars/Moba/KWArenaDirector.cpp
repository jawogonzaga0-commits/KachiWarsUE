#include "KWArenaDirector.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWAudioSubsystem.h"
#include "KWBossDropItem.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWGoalZone.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWItemComponent.h"
#include "KWNeutralUnit.h"
#include "KWTeleportPad.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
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
	return RuneId == TEXT("haste") ? NSLOCTEXT("KW", "RuneHaste", "Haste Rune")
		: RuneId == TEXT("regen") ? NSLOCTEXT("KW", "RuneRegen", "Regeneration Rune")
		: RuneId == TEXT("invisible") ? NSLOCTEXT("KW", "RuneInvisible", "Invisibility Rune")
		: NSLOCTEXT("KW", "RuneDD", "Double Damage Rune");
}

FLinearColor AKWPowerRune::GetRuneColor() const
{
	return KWColors::Hex(RuneId == TEXT("haste") ? TEXT("EF4444") : RuneId == TEXT("regen") ? TEXT("34D399") : RuneId == TEXT("invisible") ? TEXT("C084FC") : TEXT("3B82F6"));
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
	// The 3-lane map has the sculpted runes (Tools/Scripts/godot_port/g21_props.py); the other maps have a pedestal of their own.
	const FString Path = FString::Printf(TEXT("/Game/KachiWars/Arena3LaneG/Props/SM_KWG_Rune_%s_"), *RuneId.ToString());
	UStaticMesh* Base = nullptr;
	UStaticMesh* Core = nullptr;
	if (UGameplayStatics::GetCurrentLevelName(this, true).Contains(TEXT("3Lane")) && FPackageName::DoesPackageExist(Path + TEXT("Base")))
	{
		Base = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT("Base")));
		Core = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT("Core")));
	}
	bSculpted = Base && Core;
	if (bSculpted)
	{
		Halo->SetStaticMesh(Base);
		Crystal->SetStaticMesh(Core);
		for (UStaticMeshComponent* Part : { Halo.Get(), Crystal.Get() })
		{
			Part->SetRelativeLocation(FVector(0, 0, -6.f));		// GroundAt() stays 5 cm above the ground
			Part->SetRelativeScale3D(FVector::OneVector);
			Part->SetCastShadow(true);
		}
	}
	else if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial")))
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
	if (IsRunningDedicatedServer() || !FApp::CanEverRender())
	{
		return;
	}
	Phase += DeltaSeconds;
	if (bSculpted)
	{
		Crystal->SetRelativeLocationAndRotation(FVector(0, 0, -6.f + 9.f * FMath::Sin(Phase * 1.7f)), FRotator(0.f, Phase * 40.f, 0.f));
		return;
	}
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
		float Gold, float Xp, const TCHAR* Hex, float Height, const TCHAR* MonsterKind = nullptr)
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
		C.MonsterKind = MonsterKind ? FName(MonsterKind) : NAME_None;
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
		BaseJumpPads[T] = FVector::ZeroVector;
		for (int32 L = 0; L < 3; ++L)
		{
			JumpTargetOuter[T][L] = FVector::ZeroVector;
		}
	}
}

void AKWArenaDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWArenaDirector, bTropicalUniteMode);
	DOREPLIFETIME(AKWArenaDirector, GoalZones);
	DOREPLIFETIME(AKWArenaDirector, BaseJumpPads);
	DOREPLIFETIME(AKWArenaDirector, RedJumpTargets);
	DOREPLIFETIME(AKWArenaDirector, BlueJumpTargets);
	DOREPLIFETIME(AKWArenaDirector, UniteTopObjective);
	DOREPLIFETIME(AKWArenaDirector, UniteBotObjective);
	DOREPLIFETIME(AKWArenaDirector, UniteCenterLegendary);
}

FVector AKWArenaDirector::GroundAt(const FVector& P, float HalfHeight) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWDirectorGround), false);
	const float RefZ = bTropicalUniteMode ? P.Z : GroundZ;
	const float Span = bTropicalUniteMode ? 1200.f : 3000.f;
	const FVector Top(P.X, P.Y, RefZ + Span);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Top, FVector(P.X, P.Y, RefZ - Span), ECC_WorldStatic, Q))
	{
		return Hit.ImpactPoint + FVector(0, 0, HalfHeight + 5.f);
	}
	return FVector(P.X, P.Y, RefZ + HalfHeight + 5.f);
}

void AKWArenaDirector::InitTeleportPads(const FKWArenaMarkers& Markers, float InGroundZ)
{
	if (bPadsInitialized)
	{
		return;
	}
	GroundZ = InGroundZ;

	UWorld* World = GetWorld();
	FVector ThreeLaneMarker, SkybridgeMarker, TropicalMarker;
	const FString LvlName = World ? UGameplayStatics::GetCurrentLevelName(World, true) : FString();
	const bool bIsTropical = bTropicalUniteMode || Markers.Get(TEXT("KW.Map.Tropical"), TropicalMarker)
		|| Markers.Points.Contains(TEXT("KW.Goal.Red.Top1")) || LvlName.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase);
	if (bIsTropical)
	{
		// Tropical Unite uses Base Jump Pads initialized via InitTropicalUnite instead of classic Base<->Mid warp pairs
		bTropicalUniteMode = true;
		bPadsInitialized = true;
		return;
	}
	bPadsInitialized = true;
	bThreeLaneMode = Markers.Get(TEXT("KW.Map.ThreeLane"), ThreeLaneMarker) || LvlName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase);
	bSkybridgeMode = !bThreeLaneMode && (Markers.Get(TEXT("KW.Map.Skybridge"), SkybridgeMarker) || LvlName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase));
	if (bThreeLaneMode)
	{
		// No teleport pads on the 3-Lane map (removed 2026-12-23): heroes walk the lanes or recall.
		UE_LOG(LogKachiWars, Display, TEXT("KWTeleport: no pads on the 3-Lane map"));
		return;
	}

	for (uint8 T = 0; T < 2; ++T)
	{
		const FString Team = KWTeam::Name(T);
		bPad[T][0] = Markers.Get(FString::Printf(TEXT("KW.Teleport.%s.Base"), *Team), Pads[T][0]);
		bPad[T][1] = Markers.Get(FString::Printf(TEXT("KW.Teleport.%s.Mid"), *Team), Pads[T][1]);

		// Map-aware fallback pairs when a level does not have baked KW.Teleport.* TargetPoints yet
		if ((!bPad[T][0] || !bPad[T][1]) && bSkybridgeMode)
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
				const FString OutpostLabel = !bSkybridgeMode ? TEXT("CORNER") : TEXT("MID");
				const FString DestLabel = (k == 0) ? OutpostLabel : TEXT("BASE");
				if (AKWTeleportPad* Pad = World->SpawnActor<AKWTeleportPad>(AKWTeleportPad::StaticClass(), FloorLoc, FRotator::ZeroRotator, SP))
				{
					Pad->InitPad(T, k == 0, LinkedLoc, DestLabel);
					PadActors[Idx] = Pad;
					++SpawnedCount;
				}
			}
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWTeleport: initialized %d holographic pads (skybridge=%d red=%d/%d blue=%d/%d)"),
		SpawnedCount, bSkybridgeMode ? 1 : 0, bPad[0][0], bPad[0][1], bPad[1][0], bPad[1][1]);
}

void AKWArenaDirector::StartDirector(const FKWArenaMarkers& Markers, float InGroundZ)
{
	GroundZ = InGroundZ;
	StartTime = GetWorld()->GetTimeSeconds();
	LastThink = StartTime;

	FVector ThreeLaneMarker, SkybridgeMarker, TropicalMarker;
	const FString LvlName = GetWorld() ? UGameplayStatics::GetCurrentLevelName(GetWorld(), true) : FString();
	bTropicalUniteMode = bTropicalUniteMode || Markers.Get(TEXT("KW.Map.Tropical"), TropicalMarker)
		|| Markers.Points.Contains(TEXT("KW.Goal.Red.Top1")) || LvlName.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase);
	if (bTropicalUniteMode)
	{
		bThreeLaneMode = false;
		bSkybridgeMode = false;
		bHasBoss = false;
		RuneShrines.Reset();
		NextRuneTime = BIG_NUMBER;

		InitTropicalUnite(Markers, InGroundZ);
		SpawnTropicalWildCamps(Markers);

		UniteTopNextSpawnMatchTime = 180.f;
		UniteBotNextSpawnMatchTime = 180.f;
		bUniteTopPendingRespawn = true;
		bUniteBotPendingRespawn = true;
		bUniteLegendarySpawned = false;

		if (AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr)
		{
			GS->TopObjectiveSpawnRemaining = UniteTopNextSpawnMatchTime;
			GS->BotObjectiveSpawnRemaining = UniteBotNextSpawnMatchTime;
			GS->LegendaryBossSpawnRemaining = FMath::Max(0.f, GS->UniteMatchDuration - 120.f);
		}

		FTimerManager& TM = GetWorldTimerManager();
		TM.SetTimer(ThinkTimer, this, &AKWArenaDirector::Think, 0.2f, true);
		TM.SetTimer(StatusTimer, this, &AKWArenaDirector::LogStatus, 10.f, true, 5.f);
		bRunning = true;
		UE_LOG(LogKachiWars, Display, TEXT("KWUnite: Tropical Unite director started — %d goals, %d Blu monster camps (%d wilds), top/bot bosses at 180s, center titan at 480s"),
			GoalZones.Num(), Camps.Num(), GetCreepCount());
		return;
	}

	bThreeLaneMode = Markers.Get(TEXT("KW.Map.ThreeLane"), ThreeLaneMarker) || LvlName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase);
	bSkybridgeMode = !bThreeLaneMode && (Markers.Get(TEXT("KW.Map.Skybridge"), SkybridgeMarker) || LvlName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase));

	// Tier-1 classic camps (skipped on 3-Lane Cyber Rift, which uses 8 stackable AKWNeutralCampSpawner actors, and on Skybridge ARAM).
	Camps.Reset();
	if (!bThreeLaneMode && !bSkybridgeMode)
	{
		// Camp ids stay the same (bots and tags use them); the creeps are the PC-hardware monsters.
		Camps.Add(MakeCamp(TEXT("NWScouts"), TEXT("NW RAM Chompers"), TEXT("RAM Chomper"), -33.2f, -25.6f, 600, 36, 6, 3.8f, 2.3f, 280, 160, TEXT("A78BFA"), 150.f, TEXT("RamChomper")));
		Camps.Add(MakeCamp(TEXT("SWSpiders"), TEXT("SW CPU Spiders"), TEXT("CPU Spider"), -29.5f, 22.2f, 650, 38, 5, 4.1f, 2.2f, 300, 175, TEXT("22C55E"), 140.f, TEXT("CpuSpider")));
		Camps.Add(MakeCamp(TEXT("NEBandits"), TEXT("NE GPU Titans"), TEXT("GPU Titan"), 29.5f, -22.2f, 760, 44, 8, 4.2f, 2.3f, 380, 210, TEXT("F59E0B"), 165.f, TEXT("GpuTitan")));
		Camps.Add(MakeCamp(TEXT("SESpiders"), TEXT("SE SSD Scorpions"), TEXT("SSD Scorpion"), 33.2f, 25.6f, 650, 38, 5, 4.1f, 2.2f, 300, 175, TEXT("22C55E"), 140.f, TEXT("SsdScorpion")));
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
		RuneShrines.Add(TEXT("North"), Markers.GetOr(TEXT("KW.Rune.North"), FVector(1280.f, -3350.f, GroundZ)));
		RuneShrines.Add(TEXT("South"), Markers.GetOr(TEXT("KW.Rune.South"), FVector(-1280.f, 3350.f, GroundZ)));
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
	for (AKWNeutralUnit* Obj : { UniteTopObjective.Get(), UniteBotObjective.Get(), UniteCenterLegendary.Get() })
	{
		if (Obj)
		{
			if (AController* Ctl = Obj->GetController()) Ctl->StopMovement();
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
		const FVector RawPos = C.Center + FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, 0.f);
		const FVector P = GroundAt(RawPos, HalfHeight);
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
			const float PoolHH = N->GetCapsuleComponent() ? N->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : HalfHeight;
			const FVector GroundedPoolPos = GroundAt(RawPos, PoolHH);
			N->ReactivateAt(GroundedPoolPos, Rot);
			N->HomeLocation = GroundedPoolPos;
			++Reused;
		}
		else
		{
			N = World->SpawnActor<AKWNeutralUnit>(AKWNeutralUnit::StaticClass(), P, Rot, SP);
			if (!N)
			{
				continue;
			}
			if (C.bBluMonster)
			{
				N->CampId = C.Id;
				N->CampLane = C.CampLane;
				N->ConfigureBluMonster(C.DisplayName, C.BluMeshAssetPath, C.BluMeshScale, C.HP, C.ATK, C.Armor,
					C.Gold, C.Xp, C.EnergyDropCount, C.UniteObjKind, false);
				N->RespawnTime = C.RespawnSeconds;
				const float ActualHH = N->GetCapsuleComponent() ? N->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : HalfHeight;
				const FVector GroundedBlu = GroundAt(RawPos, ActualHH);
				N->SetActorLocation(GroundedBlu);
				N->HomeLocation = GroundedBlu;
			}
			else
			{
				N->InitNeutral(C.Id, C.Tier, C.HP, C.ATK, C.Armor, C.MoveSpeed, C.Range, C.Gold, C.Xp, C.RespawnSeconds);
				N->SetDisplayName(FText::FromName(C.CreepName));
				N->SetMonsterKind(C.MonsterKind);
				N->SetupNeutralVisual(C.CreepHeight, C.Tint, 45.f, HalfHeight);
				N->HomeLocation = N->GetActorLocation();
			}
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

#if !UE_BUILD_SHIPPING
// "kw.ShowProps X Y": all power runes and boss drops in two rows, to look at; "kw.ShowProps" alone also gives the player the two newest runes
static FAutoConsoleCommandWithWorldAndArgs GKWShowProps(TEXT("kw.ShowProps"), TEXT("Puts every power rune and boss drop at X Y"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const FVector At(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.f, Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f, 0.f);
		const TCHAR* Ids[] = { TEXT("double_damage"), TEXT("haste"), TEXT("regen"), TEXT("invisible") };
		for (int32 I = 0; I < 4; ++I)
		{
			FHitResult Hit;
			FVector P = At + FVector(0.f, (I - 1.5f) * 420.f, 0.f);
			if (World->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 1500.f), P - FVector(0, 0, 1500.f), ECC_WorldStatic)) { P = Hit.ImpactPoint + FVector(0, 0, 5.f); }
			if (AKWPowerRune* R = World->SpawnActor<AKWPowerRune>(P, FRotator::ZeroRotator)) { R->InitRune(Ids[I], TEXT("Show")); }
		}
		for (int32 I = 0; I < 3; ++I)
		{
			AKWBossDropItem::SpawnDrop(World, static_cast<EKWBossDropType>(I), At + FVector(-480.f, (I - 1.f) * 420.f, 0.f));
		}
	}));
#endif

void AKWArenaDirector::SpawnRunes()
{
	for (AKWPowerRune* R : Runes)
	{
		if (IsValid(R)) R->Destroy();
	}
	Runes.Reset();
	FString Names;
	// Two different powers per spawn
	static const FName Kinds[] = { TEXT("double_damage"), TEXT("haste"), TEXT("regen"), TEXT("invisible") };
	constexpr int32 NumKinds = UE_ARRAY_COUNT(Kinds);
	int32 Kind = FMath::RandRange(0, NumKinds - 1);
	for (const TPair<FName, FVector>& Shrine : RuneShrines)
	{
		const FName RuneId = Kinds[Kind];
		Kind = (Kind + FMath::RandRange(1, NumKinds - 1)) % NumKinds;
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

	// ---- Tropical Unite major objectives (Top / Bot / Center Legendary) ----
	if (bTropicalUniteMode)
	{
		ThinkTropicalObjectives(Now, Dt);
		return;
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

// =====================================================================================================================
// Pokémon UNITE Tropical Arena — 10 Goal Zones, Base Jump Pads, 12+ Blu Monster Camps & Major Objectives
// =====================================================================================================================

void AKWArenaDirector::InitTropicalUnite(const FKWArenaMarkers& Markers, float InGroundZ)
{
	if (bTropicalUniteInitialized)
	{
		return;
	}
	bTropicalUniteInitialized = true;
	bTropicalUniteMode = true;
	bPadsInitialized = true;
	GroundZ = InGroundZ;

	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return;
	}

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 1. Spawn all 10 Goal Zones (exact UE Y-flipped coords matching arena_common.GOAL_PADS & build_tropical_map.py: -Y = Top, +Y = Bot)
	struct FGoalSpawnSpec
	{
		const TCHAR* Tag;
		uint8 Team;
		int32 Tier;
		const TCHAR* Lane;
		int32 MaxPts;
		float RadiusCm;
		FVector FallbackLoc;
	};
	static const FGoalSpawnSpec GoalSpecs[] = {
		{ TEXT("KW.Goal.Red.Top1"),  KWTeam::Red,  1, TEXT("Top"),   80, 420.f, FVector(-2282.1f, -2764.2f, 605.f) },
		{ TEXT("KW.Goal.Red.Top2"),  KWTeam::Red,  2, TEXT("Top"),  100, 440.f, FVector(-4368.7f, -1792.7f, 605.f) },
		{ TEXT("KW.Goal.Red.Bot1"),  KWTeam::Red,  1, TEXT("Bot"),   80, 420.f, FVector(-2282.1f,  2764.2f, 605.f) },
		{ TEXT("KW.Goal.Red.Bot2"),  KWTeam::Red,  2, TEXT("Bot"),  100, 440.f, FVector(-4368.7f,  1792.7f, 605.f) },
		{ TEXT("KW.Goal.Red.Base"),  KWTeam::Red,  3, TEXT("Base"),   0, 480.f, FVector(-4550.0f,     0.0f, 650.f) },
		{ TEXT("KW.Goal.Blue.Top1"), KWTeam::Blue, 1, TEXT("Top"),   80, 420.f, FVector( 2282.1f, -2764.2f, 605.f) },
		{ TEXT("KW.Goal.Blue.Top2"), KWTeam::Blue, 2, TEXT("Top"),  100, 440.f, FVector( 4368.7f, -1792.7f, 605.f) },
		{ TEXT("KW.Goal.Blue.Bot1"), KWTeam::Blue, 1, TEXT("Bot"),   80, 420.f, FVector( 2282.1f,  2764.2f, 605.f) },
		{ TEXT("KW.Goal.Blue.Bot2"), KWTeam::Blue, 2, TEXT("Bot"),  100, 440.f, FVector( 4368.7f,  1792.7f, 605.f) },
		{ TEXT("KW.Goal.Blue.Base"), KWTeam::Blue, 3, TEXT("Base"),   0, 480.f, FVector( 4550.0f,     0.0f, 650.f) },
	};

	GoalZones.Reset();
	for (const FGoalSpawnSpec& G : GoalSpecs)
	{
		const FVector Raw = Markers.GetOr(G.Tag, G.FallbackLoc);
		const FVector Grounded = GroundAt(Raw, 0.f) - FVector(0.f, 0.f, 5.f);
		if (AKWGoalZone* Zone = World->SpawnActor<AKWGoalZone>(AKWGoalZone::StaticClass(), Grounded, FRotator::ZeroRotator, SP))
		{
			Zone->InitGoal(G.Team, G.Tier, FName(G.Lane), G.MaxPts, G.RadiusCm);
			Zone->Tags.AddUnique(FName(G.Tag));
			GoalZones.Add(Zone);
		}
	}

	// 2. Register Base Jump Pads (Red West / Blue East) + 3 Landing Targets per team (Top / Mid / Bot)
	PadActors.SetNum(4);
	for (uint8 T = 0; T < 2; ++T)
	{
		const FString TeamStr = KWTeam::Name(T);
		const float SideSign = (T == KWTeam::Red) ? -1.f : 1.f;
		const FVector RawPad = Markers.GetOr(FString::Printf(TEXT("KW.JumpPad.%s"), *TeamStr), FVector(SideSign * 5150.f, 0.f, 650.f));
		BaseJumpPads[T] = GroundAt(RawPad, 0.f);

		const FVector RawTop = Markers.GetOr(FString::Printf(TEXT("KW.JumpTarget.%s.Top"), *TeamStr), FVector(SideSign * 3471.f, -2336.f, 605.f));
		const FVector RawMid = Markers.GetOr(FString::Printf(TEXT("KW.JumpTarget.%s.Mid"), *TeamStr), FVector(SideSign * 2600.f, 0.f, 425.f));
		const FVector RawBot = Markers.GetOr(FString::Printf(TEXT("KW.JumpTarget.%s.Bot"), *TeamStr), FVector(SideSign * 3471.f, 2336.f, 605.f));
		JumpTargetOuter[T][0] = GroundAt(RawTop, 0.f);
		JumpTargetOuter[T][1] = GroundAt(RawMid, 0.f);
		JumpTargetOuter[T][2] = GroundAt(RawBot, 0.f);

		// Spawn sleek holographic visual emitter plinth flush on the Base Jump Pad
		const FVector PadFloor(BaseJumpPads[T].X, BaseJumpPads[T].Y, BaseJumpPads[T].Z - 5.f);
		if (AKWTeleportPad* PadVis = World->SpawnActor<AKWTeleportPad>(AKWTeleportPad::StaticClass(), PadFloor, FRotator::ZeroRotator, SP))
		{
			PadVis->InitPad(T, true, JumpTargetOuter[T][1], TEXT("JUMP PAD"));
			PadActors[T * 2] = PadVis;
		}
	}

	RefreshJumpPadTargets();

	// 3. Cache Tropical Boss Objective spawn locations
	UniteTopObjHome = Markers.GetOr(TEXT("KW.Boss.Top"), FVector(0.f, -2750.f, 605.f));
	UniteBotObjHome = Markers.GetOr(TEXT("KW.Boss.Bot"), FVector(0.f, 2750.f, 605.f));
	UniteCenterBossHome = Markers.GetOr(TEXT("KW.Boss.Center"), FVector(0.f, 0.f, 360.f));

	ForceNetUpdate();
	UE_LOG(LogKachiWars, Display, TEXT("KWUnite: initialized %d Goal Zones, 2 Base Jump Pads (Red=(%.0f,%.0f) Blue=(%.0f,%.0f)), 6 Jump Targets"),
		GoalZones.Num(), BaseJumpPads[0].X, BaseJumpPads[0].Y, BaseJumpPads[1].X, BaseJumpPads[1].Y);
}

void AKWArenaDirector::RefreshJumpPadTargets()
{
	if (!bTropicalUniteMode)
	{
		return;
	}
	auto IsOwnT1Broken = [this](uint8 Team, FName Lane) -> bool
	{
		for (AKWGoalZone* G : GoalZones)
		{
			if (G && IsValid(G) && G->GetTeam() == Team && G->GetGoalTier() == 1 && G->GetLaneId() == Lane)
			{
				return G->IsBroken();
			}
		}
		return false;
	};
	auto FindOwnT2Loc = [this](uint8 Team, FName Lane, const FVector& Fallback) -> FVector
	{
		for (AKWGoalZone* G : GoalZones)
		{
			if (G && IsValid(G) && G->GetTeam() == Team && G->GetGoalTier() == 2 && G->GetLaneId() == Lane)
			{
				return G->GetActorLocation();
			}
		}
		return Fallback;
	};

	for (uint8 T = 0; T < 2; ++T)
	{
		const float SideSign = (T == KWTeam::Red) ? -1.f : 1.f;
		TArray<FKWJumpPadTarget> Built;
		Built.Reserve(3);

		// Top Lane Target (adapts to inner T2 defensive zone if outer T1 goal broke)
		FKWJumpPadTarget TopT;
		TopT.Label = TEXT("TOP");
		TopT.Location = IsOwnT1Broken(T, TEXT("Top"))
			? FindOwnT2Loc(T, TEXT("Top"), GroundAt(FVector(SideSign * 4368.7f, -1792.7f, 605.f), 0.f))
			: JumpTargetOuter[T][0];
		Built.Add(TopT);

		// Center Jungle Target
		FKWJumpPadTarget MidT;
		MidT.Label = TEXT("MID");
		MidT.Location = JumpTargetOuter[T][1];
		Built.Add(MidT);

		// Bottom Lane Target (adapts to inner T2 defensive zone if outer T1 goal broke)
		FKWJumpPadTarget BotT;
		BotT.Label = TEXT("BOT");
		BotT.Location = IsOwnT1Broken(T, TEXT("Bot"))
			? FindOwnT2Loc(T, TEXT("Bot"), GroundAt(FVector(SideSign * 4368.7f, 1792.7f, 605.f), 0.f))
			: JumpTargetOuter[T][2];
		Built.Add(BotT);

		JumpTargets[T] = Built;
		if (T == KWTeam::Red) { RedJumpTargets = Built; }
		else { BlueJumpTargets = Built; }
	}
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
}

bool AKWArenaDirector::GetJumpPadTargetsForTeam(uint8 Team, TArray<FKWJumpPadTarget>& OutTargets) const
{
	OutTargets.Reset();
	if (!bTropicalUniteMode || Team > KWTeam::Blue)
	{
		return false;
	}
	const TArray<FKWJumpPadTarget>& Src = (Team == KWTeam::Red) ? RedJumpTargets : BlueJumpTargets;
	OutTargets = Src;
	return OutTargets.Num() > 0;
}

FVector AKWArenaDirector::GetJumpPadLocationForTeam(uint8 Team) const
{
	if (!bTropicalUniteMode || Team > KWTeam::Blue)
	{
		return FVector::ZeroVector;
	}
	return BaseJumpPads[Team];
}

AKWNeutralUnit* AKWArenaDirector::GetUniteTopObjective() const
{
	return (UniteTopObjective && IsValid(UniteTopObjective) && !UniteTopObjective->IsDead()) ? UniteTopObjective.Get() : nullptr;
}

AKWNeutralUnit* AKWArenaDirector::GetUniteBotObjective() const
{
	return (UniteBotObjective && IsValid(UniteBotObjective) && !UniteBotObjective->IsDead()) ? UniteBotObjective.Get() : nullptr;
}

AKWNeutralUnit* AKWArenaDirector::GetUniteCenterLegendary() const
{
	return (UniteCenterLegendary && IsValid(UniteCenterLegendary) && !UniteCenterLegendary->IsDead()) ? UniteCenterLegendary.Get() : nullptr;
}

AKWGoalZone* AKWArenaDirector::FindFrontmostEnemyGoalInLane(uint8 AttackingTeam, FName Lane) const
{
	AKWGoalZone* Best = nullptr;
	int32 BestTier = 99;
	for (AKWGoalZone* G : GoalZones)
	{
		if (!G || !IsValid(G) || G->IsBroken() || G->GetTeam() == AttackingTeam)
		{
			continue;
		}
		if (G->GetLaneId() == Lane && G->GetGoalTier() < BestTier)
		{
			BestTier = G->GetGoalTier();
			Best = G;
		}
	}
	if (!Best)
	{
		// Lane cleared -> fall back to Enemy Home Base Goal
		for (AKWGoalZone* G : GoalZones)
		{
			if (G && IsValid(G) && !G->IsBroken() && G->GetTeam() != AttackingTeam && G->GetGoalTier() >= 3)
			{
				return G;
			}
		}
	}
	return Best;
}

void AKWArenaDirector::WeakenAllEnemyGoals(uint8 AttackingTeam, float DurationSec)
{
	if (!HasAuthority() || DurationSec <= 0.f)
	{
		return;
	}
	for (AKWGoalZone* G : GoalZones)
	{
		if (G && IsValid(G) && !G->IsBroken() && G->GetTeam() != AttackingTeam)
		{
			G->SetWeakenedFor(DurationSec);
		}
	}
}

void AKWArenaDirector::SpawnTropicalWildCamps(const FKWArenaMarkers& Markers)
{
	Camps.Reset();

	auto AddBluCamp = [&](const TCHAR* Id, const TCHAR* MarkerTag, const TCHAR* DisplayStr, const TCHAR* MeshPath,
		float Scale, int32 Count, float HP, float ATK, float Armor, float Gold, float Xp, float RespawnSec,
		int32 EnergyDrop, EKWUniteObjKind ObjKind, const TCHAR* LaneStr, const FVector& FallbackLoc)
	{
		FKWCampState C;
		C.Id = FName(Id);
		C.DisplayName = FText::FromString(DisplayStr);
		C.CreepName = FName(DisplayStr);
		C.Tier = (ObjKind == EKWUniteObjKind::BuffAttack || ObjKind == EKWUniteObjKind::BuffSpeed) ? 2 : 1;
		C.Center = Markers.GetOr(MarkerTag, FallbackLoc);
		C.Count = Count;
		C.MaxCount = Count;
		C.HP = HP;
		C.ATK = ATK;
		C.Armor = Armor;
		C.MoveSpeed = 3.7f;
		C.Range = 2.4f;
		C.Gold = Gold;
		C.Xp = Xp;
		C.RespawnSeconds = RespawnSec;
		C.CreepHeight = 160.f * Scale;
		C.bBluMonster = true;
		C.BluMeshAssetPath = MeshPath;
		C.BluMeshScale = Scale;
		C.EnergyDropCount = EnergyDrop;
		C.UniteObjKind = ObjKind;
		C.CampLane = FName(LaneStr);
		const int32 Idx = Camps.Add(C);
		SpawnCampCreeps(Idx, C.Count);
	};

	const FString M_GlitchBug     = TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_GlitchBug.SM_Blu_GlitchBug");
	const FString M_PopupSwarm    = TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_PopupSwarm.SM_Blu_PopupSwarm");
	const FString M_MalwareMite   = TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_MalwareMite.SM_Blu_MalwareMite");
	const FString M_TrojanKnight  = TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_TrojanKnight.SM_Blu_TrojanKnight");
	const FString M_OverheatGolem = TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_OverheatGolem.SM_Blu_OverheatGolem");
	const FString M_KernelElem    = TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_KernelPanicElemental.SM_Blu_KernelPanicElemental");
	const FString M_Sentinel      = TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_FirewallSentinel.SM_Blu_FirewallSentinel");

	// 12 Symmetric Wild Monster Camps (6 Red-side West + 6 Blue-side East) matching KW.Camp.{Red,Blue}.*
	for (int32 SideIdx = 0; SideIdx < 2; ++SideIdx)
	{
		const TCHAR* TeamStr = (SideIdx == 0) ? TEXT("Red") : TEXT("Blue");
		const float Sg = (SideIdx == 0) ? -1.f : 1.f;

		// Lane Early Camps (Glitch Bug 3 Energy & Popup Swarm 4 Energy, 35s respawn)
		AddBluCamp(*FString::Printf(TEXT("%s_LaneTop"), TeamStr),
			*FString::Printf(TEXT("KW.Camp.%s.LaneTop"), TeamStr),
			TEXT("Glitch Bug"), *M_GlitchBug, 0.95f, 2, 520.f, 28.f, 4.f, 220.f, 145.f, 35.f,
			3, EKWUniteObjKind::Wild, TEXT("Top"), FVector(Sg * 1200.f, -3150.f, 605.f));

		AddBluCamp(*FString::Printf(TEXT("%s_LaneBot"), TeamStr),
			*FString::Printf(TEXT("KW.Camp.%s.LaneBot"), TeamStr),
			TEXT("Popup Swarm"), *M_PopupSwarm, 0.95f, 2, 540.f, 30.f, 4.f, 230.f, 150.f, 35.f,
			4, EKWUniteObjKind::Wild, TEXT("Bot"), FVector(Sg * 1200.f, 3150.f, 605.f));

		// Jungle Camps (Malware Mite 5 Energy & Trojan Knight 6 Energy, 45s respawn)
		AddBluCamp(*FString::Printf(TEXT("%s_JungTop"), TeamStr),
			*FString::Printf(TEXT("KW.Camp.%s.JungTop"), TeamStr),
			TEXT("Malware Mite"), *M_MalwareMite, 1.05f, 2, 720.f, 38.f, 6.f, 310.f, 195.f, 45.f,
			5, EKWUniteObjKind::Wild, TEXT("Top"), FVector(Sg * 1300.f, -1650.f, 425.f));

		AddBluCamp(*FString::Printf(TEXT("%s_JungBot"), TeamStr),
			*FString::Printf(TEXT("KW.Camp.%s.JungBot"), TeamStr),
			TEXT("Trojan Knight"), *M_TrojanKnight, 1.15f, 1, 980.f, 48.f, 10.f, 390.f, 240.f, 45.f,
			6, EKWUniteObjKind::Wild, TEXT("Bot"), FVector(Sg * 1300.f, 1650.f, 425.f));

		// Jungle Buff Camps (Overheat Golem -> BuffAttack + 8 Energy; Kernel Panic Elemental -> BuffSpeed + 7 Energy)
		AddBluCamp(*FString::Printf(TEXT("%s_BuffTop"), TeamStr),
			*FString::Printf(TEXT("KW.Camp.%s.BuffTop"), TeamStr),
			TEXT("Overheat Golem"), *M_OverheatGolem, 1.15f, 1, 1450.f, 56.f, 12.f, 520.f, 300.f, 55.f,
			8, EKWUniteObjKind::BuffAttack, TEXT("Top"), FVector(Sg * 1950.f, -420.f, 425.f));

		AddBluCamp(*FString::Printf(TEXT("%s_BuffBot"), TeamStr),
			*FString::Printf(TEXT("KW.Camp.%s.BuffBot"), TeamStr),
			TEXT("Kernel Panic Elemental"), *M_KernelElem, 1.10f, 1, 1350.f, 52.f, 10.f, 500.f, 290.f, 55.f,
			7, EKWUniteObjKind::BuffSpeed, TEXT("Bot"), FVector(Sg * 1950.f, 420.f, 425.f));

		// High-Value Contested Mid-Jungle Sentinel (Firewall Sentinel -> 10 Energy)
		AddBluCamp(*FString::Printf(TEXT("%s_Sentinel"), TeamStr),
			*FString::Printf(TEXT("KW.Camp.%s.Sentinel"), TeamStr),
			TEXT("Firewall Sentinel"), *M_Sentinel, 1.20f, 1, 1650.f, 60.f, 14.f, 580.f, 330.f, 50.f,
			10, EKWUniteObjKind::Wild, TEXT("Mid"), FVector(Sg * 1450.f, 0.f, 425.f));
	}
}

AKWNeutralUnit* AKWArenaDirector::SpawnBluObjectiveUnit(const FText& InName, const FString& MeshPath, float Scale, float HP, float ATK,
	float Armor, float Gold, float Xp, int32 EnergyDrop, EKWUniteObjKind ObjKind, FName Lane, const FVector& HomeLoc)
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return nullptr;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FVector InitPos = GroundAt(HomeLoc, 160.f);
	const FVector ToCenter = (-HomeLoc).GetSafeNormal2D();
	const FRotator Rot(0.f, ToCenter.IsNearlyZero() ? 90.f : ToCenter.Rotation().Yaw, 0.f);
	AKWNeutralUnit* Unit = World->SpawnActor<AKWNeutralUnit>(AKWNeutralUnit::StaticClass(), InitPos, Rot, SP);
	if (!Unit)
	{
		return nullptr;
	}
	Unit->CampId = FName(*InName.ToString());
	Unit->CampLane = Lane;
	Unit->ConfigureBluMonster(InName, MeshPath, Scale, HP, ATK, Armor, Gold, Xp, EnergyDrop, ObjKind, true);
	const float ActualHH = Unit->GetCapsuleComponent() ? Unit->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 160.f;
	const FVector GroundedPos = GroundAt(HomeLoc, ActualHH);
	Unit->SetActorLocation(GroundedPos);
	Unit->HomeLocation = GroundedPos;
	Unit->Tags.AddUnique(TEXT("KW.UniteObjective"));

	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), Unit->GetFeetLocation(), FRotator::ZeroRotator, Unit->CreepTint, 2.0f, 420.f);
		Events->SpawnVfx(TEXT("NS_LevelUp"), Unit->GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("FACC15")), 1.8f, 340.f);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayWorldSfx(TEXT("boss_roar"), GroundedPos, 1.f, 0.95f, true);
	}
	if (World->GetNetMode() != NM_Standalone)
	{
		if (AKWGameState* GS = World->GetGameState<AKWGameState>())
		{
			GS->MulticastWorldSfx(TEXT("boss_roar"), GroundedPos, 1.f);
		}
	}
	return Unit;
}

void AKWArenaDirector::SpawnUniteTopObjective()
{
	if (!HasAuthority() || (UniteTopObjective && IsValid(UniteTopObjective) && !UniteTopObjective->IsDead()))
	{
		return;
	}
	bUniteTopPendingRespawn = false;
	UniteTopObjective = SpawnBluObjectiveUnit(
		NSLOCTEXT("KW", "FirewallColossus", "Firewall Colossus"),
		TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_FirewallColossus.SM_Blu_FirewallColossus"),
		1.15f, 5200.f, 92.f, 16.f, 1200.f, 500.f, 15, EKWUniteObjKind::TopObjective, TEXT("Top"), UniteTopObjHome);
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->AnnounceObjective(TEXT("boss_spawn"),
			NSLOCTEXT("KW", "TopObjSpawnTitle", "FIREWALL COLOSSUS AWAKENED!"),
			NSLOCTEXT("KW", "TopObjSpawnSub", "Top Lane Objective — defeat to weaken Enemy Top Goal (25s) & gain +10 Team Energy!"),
			KWColors::Hex(TEXT("FF5A1F")), KWTeam::Neutral, 8);
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWUnite: spawned Top Objective Firewall Colossus at (%.0f, %.0f, %.0f)"),
		UniteTopObjHome.X, UniteTopObjHome.Y, UniteTopObjHome.Z);
}

void AKWArenaDirector::SpawnUniteBotObjective()
{
	if (!HasAuthority() || (UniteBotObjective && IsValid(UniteBotObjective) && !UniteBotObjective->IsDead()))
	{
		return;
	}
	bUniteBotPendingRespawn = false;
	UniteBotObjective = SpawnBluObjectiveUnit(
		NSLOCTEXT("KW", "OverclockDragon", "Overclock Dragon"),
		TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_OverclockDragon.SM_Blu_OverclockDragon"),
		1.15f, 5400.f, 96.f, 16.f, 1200.f, 500.f, 15, EKWUniteObjKind::BotObjective, TEXT("Bot"), UniteBotObjHome);
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->AnnounceObjective(TEXT("boss_spawn"),
			NSLOCTEXT("KW", "BotObjSpawnTitle", "OVERCLOCK DRAGON AWAKENED!"),
			NSLOCTEXT("KW", "BotObjSpawnSub", "Bottom Lane Objective — defeat for Team Shield (25%), +400 XP & +8 Energy!"),
			KWColors::Hex(TEXT("F59E0B")), KWTeam::Neutral, 8);
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWUnite: spawned Bottom Objective Overclock Dragon at (%.0f, %.0f, %.0f)"),
		UniteBotObjHome.X, UniteBotObjHome.Y, UniteBotObjHome.Z);
}

void AKWArenaDirector::SpawnUniteLegendaryBoss()
{
	if (!HasAuthority() || bUniteLegendarySpawned)
	{
		return;
	}
	bUniteLegendarySpawned = true;
	UniteCenterLegendary = SpawnBluObjectiveUnit(
		NSLOCTEXT("KW", "BlueScreenTitan", "Blue Screen Titan"),
		TEXT("/Game/KachiWars/ArenaTropical/Monsters/SM_Blu_BlueScreenTitan.SM_Blu_BlueScreenTitan"),
		1.25f, 9500.f, 135.f, 22.f, 2000.f, 800.f, 25, EKWUniteObjKind::CenterLegendary, TEXT("Mid"), UniteCenterBossHome);
	if (AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr)
	{
		GS->LegendaryBossSpawnRemaining = 0.f;
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWUnite: spawned Final 2-Min Center Legendary Blue Screen Titan at (%.0f, %.0f, %.0f)"),
		UniteCenterBossHome.X, UniteCenterBossHome.Y, UniteCenterBossHome.Z);
}

void AKWArenaDirector::ThinkTropicalObjectives(double Now, float Dt)
{
	UWorld* World = GetWorld();
	AKWGameState* GS = World ? World->GetGameState<AKWGameState>() : nullptr;
	if (!GS || GS->GetPhase() != EKWMatchPhase::Active)
	{
		return;
	}

	const float MatchTime = GS->GetMatchTime();
	const bool bFinalTwo = GS->IsFinalTwoMinutes() || (GS->GetUniteTimeRemaining() <= 120.f);

	// 1. Top Objective (Firewall Colossus: spawns at 180s, respawns every 120s until Final 2 Min)
	if (UniteTopObjective && IsValid(UniteTopObjective) && !UniteTopObjective->IsDead())
	{
		UniteTopObjective->ThinkNeutral(Now, Dt);
		GS->TopObjectiveSpawnRemaining = 0.f;
	}
	else
	{
		if (UniteTopObjective && IsValid(UniteTopObjective) && UniteTopObjective->IsDead())
		{
			if (!bUniteTopPendingRespawn)
			{
				bUniteTopPendingRespawn = true;
				UniteTopNextSpawnMatchTime = MatchTime + 120.f;
			}
			if (Now - UniteTopObjective->DiedAt > 5.0)
			{
				UniteTopObjective->Destroy();
				UniteTopObjective = nullptr;
			}
		}
		if (bFinalTwo)
		{
			GS->TopObjectiveSpawnRemaining = 0.f;
		}
		else if (!UniteTopObjective && bUniteTopPendingRespawn)
		{
			const float Rem = FMath::Max(0.f, UniteTopNextSpawnMatchTime - MatchTime);
			const float QuantRem = FMath::CeilToFloat(Rem);
			if (!FMath::IsNearlyEqual(GS->TopObjectiveSpawnRemaining, QuantRem))
			{
				GS->TopObjectiveSpawnRemaining = QuantRem;
			}
			if (Rem <= 0.f)
			{
				SpawnUniteTopObjective();
			}
		}
	}

	// 2. Bottom Objective (Overclock Dragon: spawns at 180s, respawns every 120s until Final 2 Min)
	if (UniteBotObjective && IsValid(UniteBotObjective) && !UniteBotObjective->IsDead())
	{
		UniteBotObjective->ThinkNeutral(Now, Dt);
		GS->BotObjectiveSpawnRemaining = 0.f;
	}
	else
	{
		if (UniteBotObjective && IsValid(UniteBotObjective) && UniteBotObjective->IsDead())
		{
			if (!bUniteBotPendingRespawn)
			{
				bUniteBotPendingRespawn = true;
				UniteBotNextSpawnMatchTime = MatchTime + 120.f;
			}
			if (Now - UniteBotObjective->DiedAt > 5.0)
			{
				UniteBotObjective->Destroy();
				UniteBotObjective = nullptr;
			}
		}
		if (bFinalTwo)
		{
			GS->BotObjectiveSpawnRemaining = 0.f;
		}
		else if (!UniteBotObjective && bUniteBotPendingRespawn)
		{
			const float Rem = FMath::Max(0.f, UniteBotNextSpawnMatchTime - MatchTime);
			const float QuantRem = FMath::CeilToFloat(Rem);
			if (!FMath::IsNearlyEqual(GS->BotObjectiveSpawnRemaining, QuantRem))
			{
				GS->BotObjectiveSpawnRemaining = QuantRem;
			}
			if (Rem <= 0.f)
			{
				SpawnUniteBotObjective();
			}
		}
	}

	// 3. Final 2-Minute Central Legendary Boss (Blue Screen Titan at 480s / 2:00 remaining)
	if (UniteCenterLegendary && IsValid(UniteCenterLegendary) && !UniteCenterLegendary->IsDead())
	{
		UniteCenterLegendary->ThinkNeutral(Now, Dt);
		GS->LegendaryBossSpawnRemaining = 0.f;
	}
	else if (UniteCenterLegendary && IsValid(UniteCenterLegendary) && UniteCenterLegendary->IsDead())
	{
		GS->LegendaryBossSpawnRemaining = 0.f;
		if (Now - UniteCenterLegendary->DiedAt > 6.0)
		{
			UniteCenterLegendary->Destroy();
			UniteCenterLegendary = nullptr;
		}
	}
	else if (!bUniteLegendarySpawned)
	{
		const float LegendaryAt = FMath::Max(0.f, GS->UniteMatchDuration - 120.f);
		const float Rem = FMath::Max(0.f, LegendaryAt - MatchTime);
		const float QuantRem = FMath::CeilToFloat(Rem);
		if (!FMath::IsNearlyEqual(GS->LegendaryBossSpawnRemaining, QuantRem))
		{
			GS->LegendaryBossSpawnRemaining = QuantRem;
		}
		if (Rem <= 0.f)
		{
			SpawnUniteLegendaryBoss();
		}
	}
	else
	{
		GS->LegendaryBossSpawnRemaining = 0.f;
	}
}
