// Kachi Wars - small effects, Reaper's blood and Maverick's guns (see header).
#include "KWSmallFx.h"
#include "KachiWars.h"
#include "KWEventsSubsystem.h"
#include "KWHeroCharacter.h"
#include "KWUnitBase.h"
#include "Moba/Equipment/KWPortedBodies.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "ProceduralMeshComponent.h"

namespace
{
	enum EShape { Glow, Star, Ring, Shock, Sparks, Rune, Pillar, Bubble, Rise, Arrows, Plus, Smoke, Bolt, Cuts, Stun, BeamShape, Cross, Dashes, Blaze, FlameShape, Embers };
	enum EMode { Facing, Ground, Upright, Along, Across };

	struct FLayer { int32 Shape, Mode; float Size, Height, Delay, Seconds, First, Last, White, Strength, Tall; };
	const TMap<FName, TArray<FLayer>>& Recipes()
	{
		static const TMap<FName, TArray<FLayer>> LayerTable = {
#include "KWSmallFx.inl"
		};
		return LayerTable;
	}

	constexpr int32 MaxSprites = 256;
	constexpr int32 MaxStrands = 128;
	constexpr int32 Pieces = 27;			// of a strand
	constexpr int32 MaxVictims = 8;
	constexpr float Back = 0.4f;			// seconds in which the blood runs back

	FLinearColor Hex(const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); }
	const FLinearColor Blood = Hex(TEXT("D3121F")), Gold = Hex(TEXT("FFC93D")), Fire = Hex(TEXT("FF8A1E")), Violet = Hex(TEXT("9A4DFF")), Pink = Hex(TEXT("FF5FD8")), Ice = Hex(TEXT("7CC4FF"));
	constexpr float Chest = 140.f;
	// High Noon, seconds before the great shot
	constexpr float Lock = 0.95f, Volley = 0.81f, VolleyEnd = 0.31f, Charge = 0.24f;
	constexpr int32 Shots = 9;

	/** Size of the pool as a share of the radius, spikes, their height, seconds from the hit until the blood runs back. */
	struct FBloodKit { float Pool; int32 Spikes; float Height, Hold; };
	FBloodKit KitOf(EKWSkillSlot Slot)
	{
		switch (Slot)
		{
		case EKWSkillSlot::Q: return { 0.f, 8, 1.f, 0.3f };
		case EKWSkillSlot::W: return { 1.f, 14, 1.f, 0.8f };
		case EKWSkillSlot::E: return { 0.8f, 12, 1.f, 0.6f };
		case EKWSkillSlot::D: return { 0.85f, 0, 0.f, 1.3f };
		case EKWSkillSlot::R: return { 1.f, 30, 1.5f, 0.9f };
		default: return { 0.f, 16, 1.5f, 0.6f };
		}
	}

	FVector Hand(const AKWHeroCharacter& Hero)
	{
		static const FName Bone(TEXT("hand_r"));
		const USkeletalMeshComponent* Body = Hero.GetMesh();
		return Body && Body->GetBoneIndex(Bone) != INDEX_NONE ? Body->GetBoneLocation(Bone) : Hero.GetActorLocation() + Hero.GetActorForwardVector() * 80.f;
	}

	/** Mouth of the gun in the other hand: the mannequin's left bones are the right ones turned round. */
	FVector OtherTip(const AKWHeroCharacter& Hero)
	{
		static const FName Bone(TEXT("hand_l"));
		const USkeletalMeshComponent* Body = Hero.GetMesh();
		const FKWPortedBody* Ported = Body ? KWPorted::FindByMesh(Body->GetSkeletalMeshAsset()) : nullptr;
		return Ported && Body->GetBoneIndex(Bone) != INDEX_NONE ? Body->GetSocketTransform(Bone).TransformPosition(-Ported->Tip) : Hero.GetWeaponTipLocation();
	}

	FVector Flat(const FVector& Way, const AKWHeroCharacter& Hero)
	{
		const FVector D = Way.GetSafeNormal2D();
		return D.IsNearlyZero() ? Hero.GetActorForwardVector().GetSafeNormal2D() : D;
	}

	FVector Around(float Angle, float Wide, float Z = 0.f) { return FVector(FMath::Cos(Angle) * Wide, FMath::Sin(Angle) * Wide, Z); }
}

UKWSmallFxSubsystem* UKWSmallFxSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UKWSmallFxSubsystem>() : nullptr;
}

bool UKWSmallFxSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && !IsRunningDedicatedServer() && FApp::CanEverRender();
}

TStatId UKWSmallFxSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UKWSmallFxSubsystem, STATGROUP_Tickables);
}

void UKWSmallFxSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	UMaterialInterface* Mats[3] = {};
	const TCHAR* Names[3] = { TEXT("M_KWG_SmallFx"), TEXT("M_KWG_BloodStrand"), TEXT("M_KWG_BloodPool") };
	for (int32 i = 0; i < 3; ++i)
	{
		Mats[i] = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/KachiWars/VFX/GodotFx/%s.%s"), Names[i], Names[i]), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Mats[i])
		{
			UE_LOG(LogKachiWars, Warning, TEXT("KW: %s is missing, no small effects"), Names[i]);
			return;
		}
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Holder = InWorld.SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Holder)
	{
		return;
	}
	Mesh = NewObject<UProceduralMeshComponent>(Holder);
	Holder->SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	Mesh->bUseAsyncCooking = true;
	Mesh->RegisterComponent();
	for (int32 i = 0; i < 3; ++i)
	{
		Mesh->SetMaterial(i, Mats[i]);
	}
	Mesh->SetTranslucentSortPriority(20);
}

UKWSmallFxSubsystem::FSprite& UKWSmallFxSubsystem::Add(int32 Shape, int32 Mode, const FVector& At, const FVector& Dir, const FLinearColor& Color, float SizeCm, float Delay, float Seconds)
{
	if (Sprites.Num() >= MaxSprites)
	{
		Sprites.RemoveAt(0, 1, EAllowShrinking::No);
	}
	FSprite& S = Sprites.AddDefaulted_GetRef();
	S.Shape = Shape; S.Mode = Mode; S.At = At; S.Dir = Dir; S.Color = Color; S.Size = SizeCm;
	S.Birth = Now + Delay; S.Life = FMath::Max(0.001f, Seconds); S.Seed = FMath::FRand();
	return S;
}

void UKWSmallFxSubsystem::Play(FName What, const FVector& At, const FLinearColor& Color, float Size, float WidthCm)
{
	if (const TArray<FLayer>* Layers = Mesh ? Recipes().Find(What) : nullptr)
	{
		for (const FLayer& L : *Layers)
		{
			FSprite& S = Add(L.Shape, L.Mode, At + FVector(0, 0, L.Height * 100.f * Size), FVector(0, 0, L.Tall * 100.f * Size), Color, L.Size > 0.f ? L.Size * 100.f * Size : WidthCm, L.Delay, L.Seconds);
			S.First = L.First; S.Last = L.Last; S.White = L.White; S.Strength = L.Strength;
		}
	}
}

void UKWSmallFxSubsystem::Streak(const FVector& A, const FVector& B, const FLinearColor& Color, float WidthCm, float Seconds)
{
	if (Mesh)
	{
		FSprite& S = Add(BeamShape, Along, A, B - A, Color, WidthCm, 0.f, Seconds);
		S.Last = 0.4f; S.White = 0.3f;
	}
}

void UKWSmallFxSubsystem::Disc(int32 Shape, const FVector& At, const FVector& Dir, const FLinearColor& Color, float SizeCm, float Seconds, float First, float Last, float Delay)
{
	FSprite& S = Add(Shape, Across, At, Dir, Color, SizeCm, Delay, Seconds);
	S.First = First; S.Last = Last; S.Strength = 1.2f; S.White = 0.3f;
}

void UKWSmallFxSubsystem::Flame(const FVector& At, const FVector& Dir, const FLinearColor& Color, float WidthCm, float Seconds)
{
	FSprite& S = Add(FlameShape, Along, At, Dir, Color, WidthCm, 0.f, Seconds);
	S.First = 0.8f; S.Last = 1.2f; S.Strength = 1.2f; S.White = 0.35f;
}

void UKWSmallFxSubsystem::Strand(const FVector& A, const FVector& B, const FVector& Bend, float First, float Last, float Width, float Alpha, float Seed, float Pointed)
{
	if (Strands.Num() < MaxStrands && Last - First >= 0.01f && Alpha > 0.01f)
	{
		Strands.Add({ A, B, Bend, First, Last, Width, Alpha, FMath::Frac(Seed), Pointed });
	}
}

float UKWSmallFxSubsystem::Floor(const FVector& At) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KWSmallFx), false);
	return GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 250.f), At - FVector(0, 0, 500.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params) ? static_cast<float>(Hit.ImpactPoint.Z) : static_cast<float>(At.Z);
}

void UKWSmallFxSubsystem::Lay(FPool& Pool, const FVector& At, float Wide) const
{
	const float R = Wide * 0.7f;
	FVector P[4] = { At + FVector(R, 0, 0), At - FVector(R, 0, 0), At + FVector(0, R, 0), At - FVector(0, R, 0) };
	double Sum = 0.0;
	for (FVector& X : P)
	{
		X.Z = Floor(X);
		Sum += X.Z;
	}
	Pool.X = (P[0] - P[1]).GetSafeNormal() * Wide * 1.12f;
	Pool.Y = (P[2] - P[3]).GetSafeNormal() * Wide * 1.12f;
	Pool.At = FVector(At.X, At.Y, FMath::Max<double>(Floor(At), Sum * 0.25) + 7.0);
}

// ---------------------------------------------------------------- Reaper

void UKWSmallFxSubsystem::CastBlood(AKWHeroCharacter* Hero, EKWSkillSlot Slot, const FVector& To, float RadiusCm, float HitDelay)
{
	if (!Mesh || !Hero)
	{
		return;
	}
	FBlood& C = Bloods.AddDefaulted_GetRef();
	C.Hero = Hero; C.Slot = Slot; C.From = Hero->GetFeetLocation(); C.At = To; C.At.Z = Floor(To);
	C.Wide = FMath::Max(300.f, RadiusCm); C.Windup = FMath::Max(0.05f, HitDelay); C.Time = -C.Windup; C.Seed = FMath::FRand();
	C.Pool.Seed = C.Seed;
	if (KitOf(Slot).Pool > 0.f)
	{
		Lay(C.Pool, C.At, C.Wide * KitOf(Slot).Pool);
	}
}

bool UKWSmallFxSubsystem::TickBlood(FBlood& C, float DeltaTime)
{
	C.Time += DeltaTime;
	AKWHeroCharacter* Hero = C.Hero.Get();
	if (!Hero || Hero->IsHidden())		// strands would lead to where Reaper hides
	{
		return false;
	}
	const FBloodKit Kit = KitOf(C.Slot);
	const FVector Body = Hero->GetFeetLocation();
	const bool bAlive = !Hero->IsDead();
	if (!C.bHit)
	{
		if (C.Time >= 0.f)
		{
			C.bHit = true;
			if (C.Slot != EKWSkillSlot::D)
			{
				Play(TEXT("smash"), C.At, Blood, 0.8f, 2.f * C.Wide);
			}
		}
		else if (!bAlive)
		{
			return false;
		}
	}
	if (C.Time > Kit.Hold + Back + 0.1f || (C.Slot == EKWSkillSlot::D && !bAlive))
	{
		return false;
	}
	if (C.bHit && !C.bSeized && C.Time >= 0.03f && (C.Slot == EKWSkillSlot::W || C.Slot == EKWSkillSlot::R))
	{
		C.bSeized = true;
		TArray<AKWUnitBase*> Enemies;
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->QueryEnemies(Hero->GetTeam(), C.At, C.Wide, Enemies);
		}
		Enemies.StableSort([](const AKWUnitBase& A, const AKWUnitBase& B) { return A.GetKind() == EKWUnitKind::Hero && B.GetKind() != EKWUnitKind::Hero; });
		for (AKWUnitBase* U : Enemies)
		{
			if (U && !U->IsHidden() && C.Victims.Num() < MaxVictims)
			{
				C.Victims.Add({ U, FMath::FRand() });
				Play(TEXT("landed"), U->GetActorLocation(), Blood, 1.2f);
			}
		}
	}
	const FVector Fist = Hand(*Hero);
	float Grown = C.Time < 0.f ? FMath::SmoothStep(0.f, 1.f, 1.f + C.Time / C.Windup) : 1.f;
	const float Gone = FMath::SmoothStep(Kit.Hold - 0.1f, Kit.Hold + Back, C.Time);
	if (Kit.Pool > 0.f)
	{
		if (C.Slot == EKWSkillSlot::E)
		{
			Grown = FMath::SmoothStep(-0.05f, 0.12f, C.Time);
		}
		else if (C.Slot == EKWSkillSlot::D)
		{
			Lay(C.Pool, Body, C.Wide * Kit.Pool);
		}
		C.Pool.Spread = Grown * (1.f - 0.8f * Gone);
		C.Pool.Strength = 1.f - Gone * Gone;
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Hero->GetActorForwardVector());
	if ((C.Slot == EKWSkillSlot::W || C.Slot == EKWSkillSlot::F) && C.Time < 0.12f)
	{
		// Reaper sends their own blood ahead
		const float Out = FMath::Clamp(1.6f * (1.f + C.Time / C.Windup), 0.f, 1.f);
		for (int32 k = 0; k < 3; ++k)
		{
			const FVector Bend = (Fist + C.At) * 0.5 + FVector(0, 0, 280.f - 100.f * k) + Side * (160.f * (k - 1));
			Strand(Fist, C.At, Bend, FMath::Max(0.f, Out - 0.75f), Out, 20.f, 1.f - FMath::SmoothStep(0.f, 0.12f, C.Time), C.Seed + k * 0.37f, 0.f);
		}
	}
	else if (C.Slot == EKWSkillSlot::E && FVector::Dist2D(Body, C.From) > 30.0)
	{
		// ribbons along the way Reaper went
		const FVector Across2 = FVector::CrossProduct(FVector::UpVector, (Body - C.From).GetSafeNormal2D());
		const float First = FMath::SmoothStep(0.3f, Kit.Hold + Back, C.Time);
		const float Ups[5] = { 15.f, 110.f, 190.f, 130.f, 20.f };
		for (int32 k = 0; k < 5; ++k)
		{
			const FVector Off = Across2 * (55.f * (k - 2)), Up(0, 0, Ups[k]);
			Strand(C.From + Off + Up * 0.5, Body + Off * 0.5 + Up, (C.From + Body) * 0.5 + Off + Up + Across2 * (k % 2 ? 80.f : -80.f) + FVector(0, 0, 50.f), First, 1.f, k % 4 ? 24.f : 30.f, 1.f, C.Seed + k * 0.23f, 0.f);
		}
	}
	else if (C.Slot == EKWSkillSlot::D)
	{
		// their own blood climbs around Reaper and closes over the head; two pieces make a third of a turn each
		const float Out = FMath::SmoothStep(-C.Windup, 0.15f, C.Time), First = FMath::SmoothStep(Kit.Hold, Kit.Hold + Back, C.Time);
		for (int32 k = 0; k < 5; ++k)
		{
			for (int32 Part = 0; Part < 2; ++Part)
			{
				const float A = UE_TWO_PI * k / 5.f + C.Time * 3.2f + Part * 1.6f, B = A + 1.6f;
				const float Low = 5.f + Part * 135.f, Wide = 175.f - 35.f * Part, End = Wide - 35.f - 45.f * Part;
				Strand(Body + Around(A, Wide, Low), Body + Around(B, End, Low + 135.f), Body + Around(A + 0.8f, Wide * 1.4f, Low + 60.f),
					FMath::Clamp(First * 2.f - Part, 0.f, 1.f), FMath::Clamp(Out * 2.f - Part, 0.f, 1.f), 24.f - 5.f * Part, 1.f, C.Seed + k * 0.19f, static_cast<float>(Part));
			}
		}
	}
	else if (C.Slot == EKWSkillSlot::R)
	{
		// two rings of waves that run around with the scythe
		for (int32 RingNo = 0; RingNo < 2; ++RingNo)
		{
			const int32 N = 6 + 4 * RingNo;
			const float Wide = C.Wide * (0.5f + 0.42f * RingNo) * Grown;
			for (int32 k = 0; k < N; ++k)
			{
				const float A = UE_TWO_PI * k / N + (C.Time + C.Windup) * (5.f - 1.6f * RingNo), B = A + UE_TWO_PI / N * 1.05f;
				const float Up = 35.f + 35.f * FMath::Sin(C.Time * 9.f + k * 2.1f);
				Strand(C.At + Around(A, Wide, Up), C.At + Around(B, Wide, Up + 30.f), C.At + Around((A + B) * 0.5f, Wide * 1.12f, Up + 100.f), 0.f, 1.f, 36.f, 1.f - Gone, C.Seed + k * 0.17f, 0.35f);
			}
		}
	}
	if (C.Time >= 0.12f && C.Time < Kit.Hold + Back && bAlive)
	{
		const float Out = FMath::Min(FMath::SmoothStep(0.1f, 0.24f, C.Time), 1.f - FMath::SmoothStep(Kit.Hold, Kit.Hold + Back, C.Time));
		for (const FVictim& V : C.Victims)
		{
			const AKWUnitBase* U = V.Unit.Get();
			if (!U || U->IsHidden())
			{
				continue;
			}
			const bool bHero = U->GetKind() == EKWUnitKind::Hero;
			const FVector Middle = U->GetActorLocation();
			Strand(Fist, Middle, (Fist + Middle) * 0.5 + FVector(FMath::Sin(V.Seed * 40.f) * 90.f, FMath::Cos(V.Seed * 40.f) * 90.f, 110.f + V.Seed * 90.f), 0.f, Out, bHero ? 26.f : 15.f, 1.f, V.Seed, 0.f);
			for (int32 k = 0; k < 2 && C.Slot == EKWSkillSlot::W && bHero && !U->IsDead(); ++k)
			{
				const float Turn = V.Seed * UE_TWO_PI + UE_PI * k + C.Time * 2.f;
				FVector Foot = Middle + Around(Turn, 110.f);
				Foot.Z = C.At.Z;
				const FVector Off = Around(Turn + 1.7f, 150.f);
				Strand(Foot, Middle + FVector(0, 0, 25.f - 55.f * k) - Off * 0.12, (Foot + Middle) * 0.5 + Off, 0.f, Out, 17.f, 1.f, V.Seed + k * 0.21f, 0.4f);
			}
		}
	}
	if (C.Time > -0.1f)
	{
		// pointed waves that shoot up all over the pool and bow to its middle
		for (int32 k = 0; k < Kit.Spikes; ++k)
		{
			const float R = FMath::Frac(C.Seed * 7.f + k * 0.618f), T = (C.Time + 0.1f - 0.12f * R) / (0.55f + 0.25f * R);
			if (T > 0.f && T < 1.f)
			{
				const FVector Way = Around(UE_TWO_PI * k / Kit.Spikes + C.Seed * UE_TWO_PI, 1.f);
				const FVector Foot = C.At + Way * C.Wide * (0.3f + 0.6f * R);
				const float Up = (190.f + 160.f * R) * Kit.Height * FMath::Sin(T * UE_PI);
				Strand(Foot, Foot - Way * 100.f * T + FVector(0, 0, Up), Foot + Way * 35.f + FVector(0, 0, Up * 0.75f), 0.f, 1.f, 42.f * (1.f - 0.5f * T), 1.f, R, 1.f);
			}
		}
	}
	if (!C.bFed && C.Time > Kit.Hold + Back * 0.75f)
	{
		C.bFed = true;
		if (bAlive && C.Victims.Num() > 0)
		{
			Play(TEXT("landed"), Hero->GetActorLocation(), Blood, 1.5f);
			Play(TEXT("depart"), Body, Blood, 0.9f);
		}
	}
	return true;
}

// ---------------------------------------------------------------- Maverick

FVector UKWSmallFxSubsystem::Open(const FVector& Dir, float Share) const
{
	// turned a little to the camera, or a circle seen from its edge is only a line
	return (Dir + (FVector::DotProduct(Dir, EyeBack) >= 0.0 ? EyeBack : -EyeBack) * Share).GetSafeNormal();
}

void UKWSmallFxSubsystem::Heavy(const FVector& From, const FVector& To, float Size)
{
	Play(TEXT("muzzle"), From, Gold, 1.6f * Size);
	Flame(From, (To - From).GetSafeNormal() * 320.f * Size, Fire, 240.f * Size, 0.24f);
	Streak(From, To, Gold, 70.f * Size, 0.18f);
}

void UKWSmallFxSubsystem::Beam(const FVector& From, const FVector& To, float BeyondCm)
{
	const FVector Dir = (To - From).GetSafeNormal();
	Play(TEXT("muzzle"), From, Gold, 1.5f);
	Flame(From, Dir * 200.f, Fire, 150.f, 0.2f);
	Streak(From, To + Dir * BeyondCm, Fire, 95.f, 0.38f);
	Streak(From, To + Dir * BeyondCm, Hex(TEXT("FFF2C4")), 42.f, 0.3f);
}

void UKWSmallFxSubsystem::CastGuns(AKWHeroCharacter* Hero, EKWSkillSlot Slot, const FVector& To, float RadiusCm, float HitDelay, AActor* Aim)
{
	if (!Mesh || !Hero)
	{
		return;
	}
	if (Slot == EKWSkillSlot::Basic)
	{
		static bool bOther = false;
		bOther = !bOther;
		const FVector From = bOther ? OtherTip(*Hero) : Hero->GetWeaponTipLocation();
		Play(TEXT("muzzle"), From, Gold, 0.7f);
		Bolts.Add({ From, Aim, To, 0.f, FMath::Max(0.05f, HitDelay) });
		return;
	}
	FGuns& C = Guns.AddDefaulted_GetRef();
	C.Hero = Hero; C.Slot = Slot; C.To = To; C.Left = HitDelay; C.Radius = RadiusCm; C.Aim = Aim;
	if (Slot == EKWSkillSlot::F)
	{
		const FVector Dir = Flat(To - Hero->GetActorLocation(), *Hero), Face = Open(Dir, 0.75f), At = Hero->GetFeetLocation() + Dir * 230.f + FVector(0, 0, 170.f);
		Disc(Dashes, At, Face, Gold, 460.f, 0.5f, 1.1f, 0.7f);
		Disc(Rune, At, Face, Pink, 260.f, 0.45f, 0.3f, 1.f, 0.04f);
		Disc(Ring, At, Face, Violet, 300.f, 0.4f, 0.2f, 1.f, 0.04f);
	}
}

bool UKWSmallFxSubsystem::TickGuns(FGuns& C, float DeltaTime)
{
	AKWHeroCharacter* Hero = C.Hero.Get();
	C.Left -= DeltaTime;
	if (!Hero || Hero->IsDead() || Hero->IsHidden())
	{
		return false;
	}
	const FVector Up(0, 0, Chest);
	switch (C.Slot)
	{
	case EKWSkillSlot::Q:		// two heavy shots with a fire burst
		if (C.Fired == 0)
		{
			C.Fired = 1;
			Heavy(Hero->GetWeaponTipLocation(), C.To + Up, 0.6f);
		}
		if (C.Left <= 0.f)
		{
			Heavy(OtherTip(*Hero), C.To + Up, 1.f);
			Play(TEXT("boom"), C.To + Up, Fire, 1.f, 2.f * C.Radius);
		}
		break;
	case EKWSkillSlot::W:		// a golden beam through the enemy
		if (C.Left <= 0.f)
		{
			Play(TEXT("dust"), Hero->GetFeetLocation(), Gold);
			Beam(Hero->GetWeaponTipLocation(), Hero->GetFeetLocation() + Flat(C.To - Hero->GetActorLocation(), *Hero) * 600.f + Up, 250.f);
		}
		break;
	case EKWSkillSlot::E:		// a white-blue burst that ties them down
		if (C.Fired == 0)
		{
			C.Fired = 1;
			Play(TEXT("muzzle"), Hero->GetWeaponTipLocation(), Fire);
			Streak(Hero->GetWeaponTipLocation(), C.To + Up, Ice, 60.f, 0.25f);
		}
		if (C.Left <= 0.f)
		{
			Play(TEXT("trap"), C.To + Up, Ice, 1.f, 2.f * C.Radius);
			Play(TEXT("roots"), C.To, Fire, 1.f, 2.f * C.Radius);
		}
		break;
	default:
		HighNoon(C, *Hero);
		break;
	}
	return C.Left > 0.f;
}

/** A circle before the guns, a crosshair over the enemy, a volley, a breath, and the great shot that does the damage. */
void UKWSmallFxSubsystem::HighNoon(FGuns& C, AKWHeroCharacter& Hero)
{
	const FVector Body = C.To + FVector(0, 0, Chest), Above = C.To + FVector(0, 0, 410.f);
	if (C.Left > 0.f && C.Left <= Lock)
	{
		// drawn anew every frame while the lock holds: each lives for one frame
		FSprite& S = Add(Cross, Facing, Above, FVector::ZeroVector, Pink, 170.f, -FMath::Fmod(Now, 2.4f), 2.4f);
		S.White = 0.45f; S.Strength = 1.1f; S.Length = -1.f;
	}
	while (C.Fired < Shots && C.Left <= Volley - (Volley - VolleyEnd) * C.Fired / (Shots - 1))
	{
		const FVector From = C.Fired % 2 == 0 ? Hero.GetWeaponTipLocation() : OtherTip(Hero);
		const FVector At = Body + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-60.f, 60.f));
		Play(TEXT("muzzle"), From, Violet, 1.7f);
		Flame(From, (At - From).GetSafeNormal() * 180.f, Pink, 90.f, 0.12f);
		Streak(From, At, C.Fired % 3 ? Gold : Pink, 40.f, 0.13f);
		Play(TEXT("casing"), At, C.Fired % 2 ? Gold : Pink);
		++C.Fired;
	}
	if (!C.bCharged && C.Left <= Charge)
	{
		C.bCharged = true;
		Play(TEXT("charge"), Hero.GetWeaponTipLocation(), Pink, 1.5f);
		Play(TEXT("casing"), Above, Gold, 1.3f);
	}
	if (C.Left > 0.f)
	{
		return;
	}
	const FVector From = (Hero.GetWeaponTipLocation() + OtherTip(Hero)) * 0.5, Dir = (Body - From).GetSafeNormal();
	Play(TEXT("noon"), From, Gold);
	Play(TEXT("wings"), Hero.GetFeetLocation() + FVector(0, 0, Chest), Violet);
	Play(TEXT("dust"), Hero.GetFeetLocation() - Dir * 120.f, Violet);
	for (int32 k = 0; k < 3; ++k)
	{
		Disc(Ring, From + Dir * (70.f + 90.f * k), Open(Dir, 0.4f), Hex(TEXT("E9DDFF")), 360.f - 60.f * k, 0.5f, 0.3f, 1.f, 0.03f * k);
	}
	FVector End = Body + Dir * 600.f;
	End.Z = FMath::Max(End.Z, C.To.Z + 50.0);
	Streak(From, End, Violet, 260.f, 0.45f);
	Streak(From, End, Pink, 130.f, 0.35f);
	Streak(From, Body, Gold, 90.f, 0.25f);
	Play(TEXT("verdict"), Body, Gold);
	Play(TEXT("bruise"), Body, Violet, 1.f, 2.f * C.Radius + 200.f);
}

// ---------------------------------------------------------------- picture

void UKWSmallFxSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Mesh)
	{
		return;
	}
	Now += DeltaTime;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
	{
		const FRotationMatrix M(PC->PlayerCameraManager->GetCameraRotation());
		Eye = PC->PlayerCameraManager->GetCameraLocation();
		EyeBack = -M.GetUnitAxis(EAxis::X);
		EyeRight = M.GetUnitAxis(EAxis::Y);
		EyeUp = M.GetUnitAxis(EAxis::Z);
	}
	Strands.Reset();
	for (int32 i = Guns.Num() - 1; i >= 0; --i)
	{
		if (!TickGuns(Guns[i], DeltaTime))
		{
			Guns.RemoveAt(i);
		}
	}
	for (int32 i = Bloods.Num() - 1; i >= 0; --i)
	{
		if (!TickBlood(Bloods[i], DeltaTime))
		{
			Bloods.RemoveAt(i);
		}
	}
	for (int32 i = Bolts.Num() - 1; i >= 0; --i)
	{
		FBolt& B = Bolts[i];
		B.Age += DeltaTime;
		const AActor* Aim = B.Aim.Get();
		if (Aim && !Aim->IsHidden())
		{
			B.To = Aim->GetActorLocation();
		}
		const FVector Way = B.To - B.From, Dir = Way.GetSafeNormal();
		const float Share = B.Age / B.Seconds;
		if (Share >= 1.f || (Aim && Aim->IsHidden()))
		{
			if (Share >= 1.f)
			{
				Play(TEXT("landed"), B.To, Gold, 0.9f);
			}
			Bolts.RemoveAtSwap(i);
			continue;
		}
		const float Width = 80.f, Tail = FMath::Min(static_cast<float>(Way.Size()) * Share, 570.f) + Width;
		FSprite& S = Add(Bolt, Along, B.From + Way * Share + Dir * (Width * 0.5f - Tail), Dir * Tail, Gold, Width, 0.f, 9.f);
		S.White = 0.35f; S.Length = -Tail / Width;		// negative: for this frame only
	}
	Draw();
}

void UKWSmallFxSubsystem::Draw()
{
	const TArray<FProcMeshTangent> NoTangents;
	TArray<FVector> V, N;
	TArray<FVector2D> U0, U1, U2, U3;
	TArray<FLinearColor> Col;
	TArray<int32> Tri;
	auto Near = [this](const FVector& P, float By) { return P + (Eye - P).GetSafeNormal() * By; };	// in front of the body it belongs to
	auto Flush = [&](int32 Section)
	{
		if (V.Num() > 0)
		{
			N.Init(FVector::UpVector, V.Num());
			Mesh->CreateMeshSection_LinearColor(Section, V, Tri, N, U0, U1, U2, U3, Col, NoTangents, false, false);
		}
		else if (bDrawn[Section])
		{
			Mesh->ClearMeshSection(Section);
		}
		bDrawn[Section] = V.Num() > 0;
		V.Reset(); N.Reset(); U0.Reset(); U1.Reset(); U2.Reset(); U3.Reset(); Col.Reset(); Tri.Reset();
	};
	auto Quad = [&Tri](int32 First) { Tri.Append({ First, First + 1, First + 2, First + 2, First + 1, First + 3 }); };

	for (int32 i = Sprites.Num() - 1; i >= 0; --i)
	{
		const FSprite& S = Sprites[i];
		const float Age = (Now - S.Birth) / S.Life;
		if (Age < 0.f)
		{
			continue;
		}
		if (Age > 1.f)
		{
			Sprites.RemoveAt(i, 1, EAllowShrinking::No);
			continue;
		}
		const float Half = 0.5f * S.Size * FMath::Lerp(S.First, S.Last, 1.f - FMath::Pow(1.f - Age, 3.f));
		FVector At = S.At, X, Y;
		switch (S.Mode)
		{
		case Facing: X = EyeRight * Half; Y = EyeUp * Half; break;
		case Ground: X = FVector(Half, 0, 0); Y = FVector(0, Half, 0); break;
		case Upright: X = EyeRight * Half; Y = S.Dir * 0.5; At += Y; break;
		case Across:
			X = FVector::CrossProduct(S.Dir, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			Y = FVector::CrossProduct(X, S.Dir).GetSafeNormal() * Half;
			X *= Half;
			break;
		default:
			X = S.Dir * 0.5; At += X;
			Y = FVector::CrossProduct(S.Dir, EyeBack).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector) * Half;
			break;
		}
		const int32 First = V.Num();
		for (const FVector2D& C : { FVector2D(-1, -1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(1, 1) })
		{
			const FVector P = At + X * C.X + Y * C.Y;
			V.Add(S.Mode == Ground ? P : Near(P, 60.f));
			U0.Add(C);
			U1.Add(FVector2D(Age, S.White));
			U2.Add(FVector2D(S.Shape == Bolt ? 0.f : S.Seed, FMath::Abs(S.Length)));
			U3.Add(FVector2D(S.Shape, S.Strength));
			Col.Add(S.Color);
		}
		Quad(First);
		if (S.Length < 0.f)
		{
			Sprites.RemoveAt(i, 1, EAllowShrinking::No);
		}
	}
	Flush(0);

	for (const FStrand& S : Strands)
	{
		const int32 First = V.Num();
		for (int32 k = 0; k <= Pieces; ++k)
		{
			const float X = static_cast<float>(k) / Pieces, T = FMath::Lerp(S.First, S.Last, X), Loose = T * (1.f - T) * 4.f * 16.f, Turn = S.Seed;
			FVector P = FMath::Lerp(FMath::Lerp(S.A, S.Bend, T), FMath::Lerp(S.Bend, S.B, T), T);
			const FVector Way = FMath::Lerp(S.Bend - S.A, S.B - S.Bend, T).GetSafeNormal();
			P += Loose * FVector(FMath::Sin(T * 9.f - Now * 7.f + Turn * 40.f), FMath::Cos(T * 8.f - Now * 6.5f + Turn * 29.f), 0.8f * FMath::Sin(T * 7.f - Now * 6.f + Turn * 17.f));
			const FVector Side = FVector::CrossProduct(Way, EyeBack).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			const float Lumps = 0.72f + 0.5f * FMath::Cube(0.5f + 0.5f * FMath::Sin(T * 15.f + Now * 13.f + Turn * 30.f));
			const float Ends = FMath::SmoothStep(0.f, 0.08f, X) * FMath::SmoothStep(0.f, 0.1f, 1.f - X);
			const float Wide = S.Width * Lumps * FMath::Lerp(0.35f, 1.f, Ends) * FMath::Lerp(1.f, 1.f - 0.85f * T, S.Pointed);
			for (const float E : { -1.f, 1.f })
			{
				V.Add(Near(P + Side * E * Wide, 35.f));
				U0.Add(FVector2D(T, E));
				U1.Add(FVector2D(S.Seed, S.Alpha));
				U2.Add(FVector2D::ZeroVector);
				U3.Add(FVector2D::ZeroVector);
				Col.Add(FLinearColor::White);
			}
			if (k > 0)
			{
				Quad(First + 2 * (k - 1));
			}
		}
	}
	Flush(1);

	for (const FBlood& C : Bloods)
	{
		if (C.Pool.Spread <= 0.f || KitOf(C.Slot).Pool <= 0.f)
		{
			continue;
		}
		const int32 First = V.Num();
		for (const FVector2D& P : { FVector2D(-1, -1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(1, 1) })
		{
			V.Add(C.Pool.At + C.Pool.X * P.X + C.Pool.Y * P.Y);
			U0.Add(P);
			U1.Add(FVector2D(C.Pool.Spread, C.Pool.Strength));
			U2.Add(FVector2D(C.Pool.Seed, 0));
			U3.Add(FVector2D::ZeroVector);
			Col.Add(FLinearColor::White);
		}
		Quad(First);
	}
	Flush(2);
}
