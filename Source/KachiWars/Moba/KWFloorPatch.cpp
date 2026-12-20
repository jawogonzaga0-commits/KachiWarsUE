#include "KWFloorPatch.h"
#include "KachiWars.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

AKWFloorPatch::AKWFloorPatch()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(1.f);
	SetActorHiddenInGame(true);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AKWFloorPatch::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AKWFloorPatch, ScanMin, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AKWFloorPatch, ScanMax, COND_InitialOnly);
}

void AKWFloorPatch::BeginPlay()
{
	Super::BeginPlay();
	BuildPatches();
}

void AKWFloorPatch::BuildPatches()
{
	UWorld* World = GetWorld();
	if (!World || Patches.Num() > 0 || ScanMax.X <= ScanMin.X || ScanMax.Y <= ScanMin.Y) return;
	const double T0 = FPlatformTime::Seconds();

	const int32 NX = FMath::Min(2000, FMath::CeilToInt((ScanMax.X - ScanMin.X) / Step) + 1);
	const int32 NY = FMath::Min(2000, FMath::CeilToInt((ScanMax.Y - ScanMin.Y) / Step) + 1);
	TArray<float> FloorZ;
	FloorZ.Init(TNumericLimits<float>::Lowest(), NX * NY);
	auto Has = [&](int32 I, int32 J) { return I >= 0 && J >= 0 && I < NX && J < NY && FloorZ[J * NX + I] > TNumericLimits<float>::Lowest(); };

	// Trace what a walking hero collides with (Pawn channel), but never the characters themselves.
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWFloorPatch), false, this);
	for (TActorIterator<APawn> It(World); It; ++It) Q.AddIgnoredActor(*It);
	for (int32 J = 0; J < NY; ++J)
	{
		for (int32 I = 0; I < NX; ++I)
		{
			const float X = ScanMin.X + I * Step, Y = ScanMin.Y + J * Step;
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, FVector(X, Y, ScanMax.Z), FVector(X, Y, ScanMin.Z), ECC_Pawn, Q))
			{
				FloorZ[J * NX + I] = Hit.ImpactPoint.Z;
			}
		}
	}

	// Group floorless cells into 4-connected components. A component is a seam to fill when it is small, does not touch the
	// scan edge (the ocean and the void around the arena do), and the floor around it is at one height.
	TArray<uint8> Seen;
	Seen.Init(0, NX * NY);
	TArray<int32> Comp, Stack;
	TArray<float> Rim;
	int32 Holes = 0, Seams = 0;
	for (int32 Start = 0; Start < NX * NY; ++Start)
	{
		if (Seen[Start] || FloorZ[Start] > TNumericLimits<float>::Lowest()) continue;
		Comp.Reset(); Stack.Reset(); Rim.Reset();
		Stack.Push(Start); Seen[Start] = 1;
		bool bEdge = false;
		float RimMin = TNumericLimits<float>::Max(), RimMax = TNumericLimits<float>::Lowest();
		while (Stack.Num() > 0)
		{
			const int32 C = Stack.Pop(EAllowShrinking::No);
			Comp.Add(C);
			const int32 I = C % NX, J = C / NX;
			if (I == 0 || J == 0 || I == NX - 1 || J == NY - 1) bEdge = true;
			const int32 N[4][2] = { {I + 1, J}, {I - 1, J}, {I, J + 1}, {I, J - 1} };
			for (const auto& NB : N)
			{
				if (NB[0] < 0 || NB[1] < 0 || NB[0] >= NX || NB[1] >= NY) continue;
				const int32 K = NB[1] * NX + NB[0];
				if (Has(NB[0], NB[1])) { Rim.Add(FloorZ[K]); RimMin = FMath::Min(RimMin, FloorZ[K]); RimMax = FMath::Max(RimMax, FloorZ[K]); }
				else if (!Seen[K]) { Seen[K] = 1; Stack.Push(K); }
			}
		}
		Holes += Comp.Num();
		if (!bEdge && Comp.Num() <= 400)
		{
			const int32 C0 = Comp[0];
			UE_LOG(LogKachiWars, Verbose, TEXT("KWFloorPatch: hole at (%.0f,%.0f) cells=%d rim=%.0f..%.0f median=%.0f"), ScanMin.X + (C0 % NX) * Step, ScanMin.Y + (C0 / NX) * Step, Comp.Num(), RimMin, RimMax, Rim.Num() ? Rim[Rim.Num() / 2] : 0.f);
		}
		if (bEdge || Comp.Num() > MaxSeamCells || Rim.Num() == 0) continue;
		// Props and pillars beside a seam also count as rim, so patch at the typical (median) rim height and require most
		// of the rim to be floor at that height.
		Rim.Sort();
		float FloorAt = Rim[Rim.Num() / 2];
		int32 Level = 0;
		for (const float Z : Rim) if (FMath::Abs(Z - FloorAt) <= MaxStepZ) ++Level;
		if (Level * 2 < Rim.Num())
		{
			// Pinholes (often the hollow inside of a prop): close them at the lowest surrounding surface, the ground.
			if (Comp.Num() > 4) continue;
			FloorAt = RimMin;
		}
		++Seams;
		for (const int32 C : Comp)
		{
			const int32 I = C % NX, J = C / NX;
			UBoxComponent* Box = NewObject<UBoxComponent>(this);
			Box->SetupAttachment(RootComponent);
			// One full cell beyond the sample point on every side, so the strip between samples and the rim is covered too.
			Box->SetBoxExtent(FVector(Step, Step, 30.f));
			Box->SetWorldLocation(FVector(ScanMin.X + I * Step, ScanMin.Y + J * Step, FloorAt - 30.f));
			Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Box->SetHiddenInGame(true);
			Box->SetCanEverAffectNavigation(true);
			Box->RegisterComponent();
			Patches.Add(Box);
		}
	}

	UE_LOG(LogKachiWars, Display, TEXT("KWFloorPatch: %s scanned %dx%d cells (%.0f cm) in %.0f ms, %d without floor, %d seams filled with %d boxes"),
		HasAuthority() ? TEXT("server") : TEXT("client"), NX, NY, Step, (FPlatformTime::Seconds() - T0) * 1000.0, Holes, Seams, Patches.Num());
}
