#include "Moba/Equipment/KWWeaponTrailComponent.h"
#include "Moba/Equipment/KWClassEquipmentComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* TrailMaterialPath = TEXT("/Game/KachiWars/VFX/Materials/swordtrail/M_KW_SwordTrail.M_KW_SwordTrail");
	constexpr int32 SubSteps = 4;		// smoothed points between two samples
	constexpr float TeleportCm = 450.f;	// blinks / respawns: a jump this long in one frame drops the trail

	FVector CatmullRom(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, float T)
	{
		const float T2 = T * T;
		const float T3 = T2 * T;
		return 0.5f * ((2.f * P1) + (-P0 + P2) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (-P0 + 3.f * P1 - 3.f * P2 + P3) * T3);
	}
}

UKWWeaponTrailComponent::UKWWeaponTrailComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;	// after the animation has posed the weapon this frame
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	CastShadow = false;
	bReceivesDecals = false;
	bUseAsyncCooking = false;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
}

void UKWWeaponTrailComponent::InitTrail(UKWClassEquipmentComponent* InEquip, USkeletalMeshComponent* InBody, const FLinearColor& Color)
{
	Equip = InEquip;
	Body = InBody;
	SetWorldTransform(FTransform::Identity);	// vertices are written in world space
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TrailMaterialPath))
	{
		Mid = UMaterialInstanceDynamic::Create(Base, this);
		SetMaterial(0, Mid);
	}
	SetTrailColor(Color);
	ClearTrail();
}

void UKWWeaponTrailComponent::SetTrailColor(const FLinearColor& Color)
{
	if (Mid)
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void UKWWeaponTrailComponent::ClearTrail()
{
	Samples.Reset();
	bHasPrev = false;
	Strength = 0.f;
	if (bHasMesh)
	{
		ClearAllMeshSections();
		bHasMesh = false;
	}
}

void UKWWeaponTrailComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UKWClassEquipmentComponent* E = Equip.Get();
	USkeletalMeshComponent* B = Body.Get();
	AActor* Owner = GetOwner();
	if (!E || !B || !Owner || DeltaTime <= 0.f)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (!B->IsVisible() || Owner->IsHidden())
	{
		ClearTrail();
		return;
	}

	const FVector Tip = E->GetWeaponTipLocation();
	const FVector Grip = E->GetWeaponGripLocation();
	const FVector Base = FMath::Lerp(Grip, Tip, BaseFraction);

	// tip speed in the hero's own frame: running does not count, swinging does
	const FVector LocalTip = Owner->GetActorTransform().InverseTransformPosition(Tip);
	const float Speed = bHasPrev ? FVector::Dist(LocalTip, PrevLocalTip) / DeltaTime : 0.f;
	PrevLocalTip = LocalTip;
	bHasPrev = true;

	if (Samples.Num() > 0 && FVector::Dist(Samples.Last().Tip, Tip) > TeleportCm)
	{
		ClearTrail();
		PrevLocalTip = LocalTip;
		bHasPrev = true;
	}

	const UAnimInstance* Anim = B->GetAnimInstance();
	const bool bAttacking = Anim && Anim->IsAnyMontagePlaying();
	const float Wanted = bAttacking ? FMath::Clamp((Speed - MinSpeed) / FMath::Max(1.f, FullSpeed - MinSpeed), 0.f, 1.f) : 0.f;
	// rise at once with the swing, fall off a little slower so the end of the arc does not cut
	Strength = Wanted > Strength ? FMath::Lerp(Strength, Wanted, 0.7f) : FMath::FInterpTo(Strength, Wanted, DeltaTime, 12.f);

	while (Samples.Num() > 0 && Now - Samples[0].Time > Life)
	{
		Samples.RemoveAt(0, EAllowShrinking::No);
	}

	const bool bLastLit = Samples.Num() > 0 && Samples.Last().Intensity > 0.02f;
	if (Strength > 0.02f || bLastLit)
	{
		if (Samples.Num() > 0)
		{
			TipDistAcc += FVector::Dist(Samples.Last().Tip, Tip) / 100.f;
		}
		FSample& S = Samples.AddDefaulted_GetRef();
		S.Base = Base;
		S.Tip = Tip;
		S.Time = Now;
		S.Intensity = Strength;
		S.TipDist = TipDistAcc;
	}

	if (Samples.Num() < 2)
	{
		if (bHasMesh)
		{
			ClearAllMeshSections();
			bHasMesh = false;
		}
		return;
	}
	RebuildMesh(Now);
}

void UKWWeaponTrailComponent::RebuildMesh(double Now)
{
	const int32 N = Samples.Num();
	const int32 Points = (N - 1) * SubSteps + 1;
	TArray<FVector> Verts;
	TArray<FVector2D> UV0, UV1;
	TArray<FLinearColor> Colors;
	TArray<int32> Tris;
	Verts.Reserve(Points * 2);
	UV0.Reserve(Points * 2);
	UV1.Reserve(Points * 2);
	Colors.Reserve(Points * 2);
	Tris.Reserve((Points - 1) * 6);

	auto At = [this, N](int32 i) -> const FSample& { return Samples[FMath::Clamp(i, 0, N - 1)]; };
	for (int32 Seg = 0; Seg < N - 1; ++Seg)
	{
		const FSample& S0 = At(Seg - 1);
		const FSample& S1 = At(Seg);
		const FSample& S2 = At(Seg + 1);
		const FSample& S3 = At(Seg + 2);
		const int32 Steps = (Seg == N - 2) ? SubSteps + 1 : SubSteps;
		for (int32 k = 0; k < Steps; ++k)
		{
			const float T = float(k) / SubSteps;
			const FVector PB = CatmullRom(S0.Base, S1.Base, S2.Base, S3.Base, T);
			const FVector PT = CatmullRom(S0.Tip, S1.Tip, S2.Tip, S3.Tip, T);
			const double Time = FMath::Lerp(S1.Time, S2.Time, (double)T);
			const float Age = FMath::Clamp(float((Now - Time) / Life), 0.f, 1.f);
			const float Intensity = FMath::Lerp(S1.Intensity, S2.Intensity, T);
			const float Dist = FMath::Lerp(S1.TipDist, S2.TipDist, T);
			Verts.Add(PB);
			Verts.Add(PT);
			UV0.Add(FVector2D(Age, 0.0));
			UV0.Add(FVector2D(Age, 1.0));
			UV1.Add(FVector2D(Dist, 0.0));
			UV1.Add(FVector2D(Dist, 0.0));
			Colors.Add(FLinearColor(Intensity, 0.f, 0.f, 1.f));
			Colors.Add(FLinearColor(Intensity, 0.f, 0.f, 1.f));
		}
	}
	const int32 Rows = Verts.Num() / 2;
	for (int32 r = 0; r < Rows - 1; ++r)
	{
		const int32 a = r * 2;
		Tris.Append({ a, a + 1, a + 2, a + 1, a + 3, a + 2 });
	}
	static const TArray<FVector> NoNormals;
	static const TArray<FVector2D> NoUV;
	static const TArray<FProcMeshTangent> NoTangents;
	CreateMeshSection_LinearColor(0, Verts, Tris, NoNormals, UV0, UV1, NoUV, NoUV, Colors, NoTangents, false);
	bHasMesh = true;
}
