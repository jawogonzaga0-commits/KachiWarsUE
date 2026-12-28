#include "KWProjectile.h"
#include "KWCombat.h"
#include "KachiWars.h"
#include "KWDefenseTower.h"
#include "KWEventsSubsystem.h"
#include "KWHeroCharacter.h"
#include "KWSkillEffects.h"
#include "KWUnitBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "UObject/ConstructorHelpers.h"

AKWProjectile::AKWProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	RootComponent = Ball;
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetCastShadow(false);
	Ball->SetRelativeScale3D(FVector(0.22f));
	Ball->SetCanEverAffectNavigation(false);
	if (Sphere.Succeeded())
	{
		Ball->SetStaticMesh(Sphere.Object);
	}
}

void AKWProjectile::Launch(AKWUnitBase* InSource, AKWUnitBase* InTarget, const FKWDamageSpec& InSpec, float InSpeed, const FLinearColor& Color)
{
	Source = InSource;
	Target = InTarget;
	Spec = InSpec;
	Speed = InSpeed;
	Life = 0.f;
	bInFlight = true;
	LastTargetLoc = InTarget ? InTarget->GetActorLocation() : GetActorLocation();
	if (!Mid)
	{
		if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial")))
		{
			Mid = Ball->CreateDynamicMaterialInstance(0, Emissive);
		}
	}
	if (Mid)
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color * 8.f);
	}
	SetActorTickEnabled(true);
	// NS_BasicProjectile flies origin -> User.Target in User.Duration by itself (pooled one-shot). When it exists the
	// gameplay bolt stays hidden and only does the homing/damage; otherwise the emissive ball is the visual.
	bool bHasVfx = false;
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		const FVector From = GetActorLocation();
		const FVector Aim = LastTargetLoc;
		const float Flight = FMath::Max(0.05f, FVector::Dist(From, Aim) / FMath::Max(1.f, Speed));
		// heroes with a missile of their own in KWSkillEffects; machines without Effekseer still get the Niagara bolt
		AKWHeroCharacter* Shooter = Cast<AKWHeroCharacter>(InSource);
		const bool bOwnMissile = Shooter && UKWSkillEffectSubsystem::Find(Shooter->GetClassDef().Id, EKWSkillSlot::Basic);
		if (bOwnMissile)
		{
			UKWSkillEffectSubsystem::PlayBasicMissile(Shooter, InTarget, From, Aim, Flight);
			const UKWSkillEffectSubsystem* Fx = UKWSkillEffectSubsystem::Get(this);
			bHasVfx = Fx && Fx->IsReady();
		}
		const TGuardValue<bool> Covered(Events->bCoveredBySkillEffect, bOwnMissile);
		bHasVfx |= Events->SpawnVfx(TEXT("NS_BasicProjectile"), From, (Aim - From).Rotation(), Color, 1.f, 30.f, &Aim, Flight) != nullptr;
	}
	SetActorHiddenInGame(bHasVfx);
}

void AKWProjectile::Deactivate()
{
	bInFlight = false;
	SetActorTickEnabled(false);
	SetActorHiddenInGame(true);

	if (UKWProjectilePool* Pool = GetWorld()->GetSubsystem<UKWProjectilePool>())
	{
		Pool->Release(this);
	}
}

void AKWProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bInFlight)
	{
		return;
	}
	Life += DeltaSeconds;
	AKWUnitBase* T = Target.Get();
	if (T && T->IsTargetable())
	{
		LastTargetLoc = T->GetActorLocation();
	}
	const FVector Loc = GetActorLocation();
	const FVector To = LastTargetLoc - Loc;
	const float Step = Speed * DeltaSeconds;
	if (To.Size() <= FMath::Max(Step, 40.f) || Life > 3.f)
	{
		if (T && T->IsTargetable() && Life <= 3.f)
		{
			const FKWDamageEvent Ev = UKWCombat::ApplyDamage(Source.Get(), T, Spec);
			if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
			{
				Events->SpawnVfx(Ev.bCrit ? TEXT("NS_CritImpact") : TEXT("NS_HitImpact"), LastTargetLoc, To.Rotation(), Mid ? FLinearColor::White : FLinearColor::White, 0.7f, 60.f);
			}
		}
		Deactivate();
		return;
	}
	SetActorLocation(Loc + To.GetSafeNormal() * Step);
}

// ---------------------------------------------------------------------------------------------------------------------

bool UKWProjectilePool::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UKWProjectilePool::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const double Start = FPlatformTime::Seconds();
	Free.Reserve(PrewarmCount);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 N = 0; N < PrewarmCount; ++N)
	{
		if (AKWProjectile* P = InWorld.SpawnActor<AKWProjectile>(AKWProjectile::StaticClass(), FVector(0, 0, -20000.f), FRotator::ZeroRotator, SP))
		{
			P->SetActorHiddenInGame(true);
			Free.Add(P);
		}
	}
	UE_LOG(LogKachiWars, Display, TEXT("KWPool: %d projectiles ready in %.1f ms"), Free.Num(), (FPlatformTime::Seconds() - Start) * 1000.0);
}

AKWProjectile* UKWProjectilePool::Fire(AKWUnitBase* Source, AKWUnitBase* Target, const FKWDamageSpec& Spec, const FLinearColor& Color, float Speed)
{
	if (!Source || !Target)
	{
		return nullptr;
	}
	UWorld* World = Source->GetWorld();
	UKWProjectilePool* Pool = World ? World->GetSubsystem<UKWProjectilePool>() : nullptr;
	if (!Pool)
	{
		return nullptr;
	}
	AKWProjectile* P = nullptr;
	while (Pool->Free.Num() > 0 && !P)
	{
		P = Pool->Free.Pop(EAllowShrinking::No);
	}
	const AKWHeroCharacter* HeroSrc = Cast<AKWHeroCharacter>(Source);
	const AKWDefenseTower* TowerSrc = Cast<AKWDefenseTower>(Source);
	const FVector Start = HeroSrc
		? HeroSrc->GetWeaponTipLocation()
		: (TowerSrc ? TowerSrc->GetMuzzleWorldLocation() : (Source->GetActorLocation() + Source->GetActorForwardVector() * 60.f + FVector(0, 0, 40.f)));
	if (!P)
	{
		// Safety net only: seen in a log = PrewarmCount is too small.
		UE_LOG(LogKachiWars, Warning, TEXT("KWPool: projectile pool empty, spawning one mid-match"));
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		P = World->SpawnActor<AKWProjectile>(AKWProjectile::StaticClass(), Start, FRotator::ZeroRotator, SP);
	}
	else
	{
		P->SetActorLocation(Start);
	}
	if (P)
	{
		P->Launch(Source, Target, Spec, Speed, Color);
	}
	return P;
}

void UKWProjectilePool::Release(AKWProjectile* P)
{
	if (P)
	{
		Free.AddUnique(P);
	}
}
