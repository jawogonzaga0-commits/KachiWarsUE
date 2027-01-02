// Kachi Wars â€” dev-only check for holes in the walkable floor (heroes falling through the map).
// Call `kw.TestFloor` in a running match (e.g. -KWAutoPlay -KWExecAt=30:kw.TestFloor;90:kw.TestFloor); results go to the log as "KWFloorTest:".
//   Grid: traces straight down on the Pawn channel every 2 m across the box spanned by every hero/unit spawn, and reports columns that
//         have no floor at all, or whose floor is more than 6 m below the median spawn height (a pit the hero would drop into).
//   Units: lists every living unit whose feet are more than 3 m below the floor under it or more than 6 m below the median (it fell).
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWUnitBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace KWFloorTest
{
	bool FloorZ(UWorld* World, const FVector2D& P, float Top, float Bottom, float& OutZ, const AActor* Ignore = nullptr)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(KWFloorTest), false, Ignore);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, FVector(P, Top), FVector(P, Bottom), ECC_Pawn, Q)) return false;
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}

	FAutoConsoleCommandWithWorldAndArgs FloorCmd(TEXT("kw.TestFloor"), TEXT("Looks for holes in the walkable floor and units that fell through it; see the log. Optional: X0 X1 Y0 Y1 [Step] (cm) to scan a fixed box and list every hole."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World) return;
		TArray<AKWUnitBase*> Units;
		for (TActorIterator<AKWUnitBase> It(World); It; ++It) if (!It->IsDead() && It->GetKind() != EKWUnitKind::Structure && It->GetActorLocation().Z > -15000.f /* spare pooled units wait at -20000 */) Units.Add(*It);
		if (Units.Num() == 0) { UE_LOG(LogKachiWars, Display, TEXT("KWFloorTest: no units in %s"), *World->GetMapName()); return; }

		FBox2D Area(ForceInit);
		TArray<float> Zs;
		for (AKWUnitBase* U : Units) { const FVector L = U->GetActorLocation(); Area += FVector2D(L); Zs.Add(L.Z); }
		Zs.Sort();
		const float RefZ = Zs[Zs.Num() / 2];
		const float Top = RefZ + 4000.f, Bottom = RefZ - 20000.f;

		float Step = 200.f;
		const bool bBox = Args.Num() >= 4;
		if (bBox)
		{
			Area = FBox2D(FVector2D(FCString::Atof(*Args[0]), FCString::Atof(*Args[2])), FVector2D(FCString::Atof(*Args[1]), FCString::Atof(*Args[3])));
			if (Args.Num() >= 5) Step = FMath::Max(25.f, FCString::Atof(*Args[4]));
		}
		const int32 MaxSamples = bBox ? 100000 : 20;
		int32 Columns = 0, NoFloor = 0, Pits = 0;
		TArray<FString> Samples;
		for (float X = Area.Min.X; X <= Area.Max.X; X += Step)
		{
			for (float Y = Area.Min.Y; Y <= Area.Max.Y; Y += Step)
			{
				++Columns;
				float Z = 0.f;
				if (!FloorZ(World, FVector2D(X, Y), Top, Bottom, Z)) { ++NoFloor; if (Samples.Num() < MaxSamples) Samples.Add(FString::Printf(TEXT("(%.0f,%.0f none)"), X, Y)); }
				else if (Z < RefZ - 600.f) { ++Pits; if (Samples.Num() < MaxSamples) Samples.Add(FString::Printf(TEXT("(%.0f,%.0f z=%.0f)"), X, Y, Z)); }
			}
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWFloorTest: %s area=[%.0f..%.0f]x[%.0f..%.0f] refZ=%.0f columns=%d no_floor=%d pits=%d %s"),
			*World->GetMapName(), Area.Min.X, Area.Max.X, Area.Min.Y, Area.Max.Y, RefZ, Columns, NoFloor, Pits, *FString::Join(Samples, TEXT(" ")));

		int32 Fallen = 0;
		for (AKWUnitBase* U : Units)
		{
			const FVector L = U->GetActorLocation();
			const float Feet = L.Z - U->GetSimpleCollisionHalfHeight();
			float Z = 0.f;
			const bool bFloor = FloorZ(World, FVector2D(L), L.Z + 1500.f, Bottom, Z, U);
			if (Feet < RefZ - 600.f || (bFloor && Feet < Z - 300.f))
			{
				++Fallen;
				UE_LOG(LogKachiWars, Warning, TEXT("KWFloorTest: FALLEN %s at (%.0f,%.0f,%.0f) feet=%.0f floor=%s"),
					*U->GetName(), L.X, L.Y, L.Z, Feet, bFloor ? *FString::Printf(TEXT("%.0f"), Z) : TEXT("none"));
			}
		}
		UE_LOG(LogKachiWars, Display, TEXT("KWFloorTest: %s units=%d fallen=%d"), *World->GetMapName(), Units.Num(), Fallen);
	}));
}

#endif
