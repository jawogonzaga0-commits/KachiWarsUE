#include "KWStructures.h"
#include "KWAttributeSet.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

AKWStructureBase::AKWStructureBase()
{
	Kind = EKWUnitKind::Structure;
	bShowRing = false;
	AIControllerClass = nullptr;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetMesh()->SetVisibility(false);
	GetMesh()->SetComponentTickEnabled(false);
	GetCharacterMovement()->GravityScale = 0.f;
	GetCharacterMovement()->DefaultLandMovementMode = MOVE_None;
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	// Heroes ignore the Pawn channel (units pass through each other); as WorldDynamic the core still blocks them.
	GetCapsuleComponent()->SetCollisionObjectType(ECC_WorldDynamic);
	if (TeamRing)
	{
		TeamRing->SetVisibility(false);
	}
}

UStaticMeshComponent* AKWStructureBase::MakeShape(FName Name, const TCHAR* ShapePath, const FVector& RelLoc, const FVector& Scale, bool bCollide)
{
	ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(ShapePath);
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetupAttachment(GetCapsuleComponent());
	C->SetRelativeLocation(RelLoc);
	C->SetRelativeScale3D(Scale);
	if (Shape.Succeeded())
	{
		C->SetStaticMesh(Shape.Object);
	}
	if (bCollide)
	{
		C->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
	}
	return C;
}

void AKWStructureBase::BeginPlay()
{
	Super::BeginPlay();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->SetMovementMode(MOVE_None);
	Move->SetComponentTickEnabled(false);
	if (TeamRing)
	{
		TeamRing->SetVisibility(false);
	}
}

void AKWStructureBase::InitStructure(float MaxHP, float InArmor)
{
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMaxHealthAttribute(), MaxHP);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetHealthAttribute(), MaxHP);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetArmorAttribute(), InArmor);
	AbilitySystem->SetNumericAttributeBase(UKWAttributeSet::GetMoveSpeedAttribute(), 0.f);
}

// ---------------------------------------------------------------------------------------------------------------------

AKWCore::AKWCore()
{
	DisplayName = NSLOCTEXT("KW", "Core", "Ancient Core");
	GetCapsuleComponent()->InitCapsuleSize(250.f, 300.f);
	Base = MakeShape(TEXT("CoreBase"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0, 0, -240.f), FVector(5.f, 5.f, 1.2f), false);
	Orb = MakeShape(TEXT("CoreOrb"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 80.f), FVector(2.2f), false);
	PrimaryActorTick.TickInterval = 0.f;
}

void AKWCore::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWCore, bFallbackHidden);
}

void AKWCore::BeginPlay()
{
	Super::BeginPlay();
	InitStructure(25000.f, 0.f);
	if (UMaterialInterface* Lit = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		ShapeMids.Add(Base->CreateDynamicMaterialInstance(0, Lit));
	}
	if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial")))
	{
		ShapeMids.Add(Orb->CreateDynamicMaterialInstance(0, Emissive));
	}
	ApplyTint(KWTeam::Color(TeamId));
	if (bFallbackHidden)
	{
		ApplyFallbackHiddenState();
	}
}

void AKWCore::HideFallbackMeshes()
{
	bFallbackHidden = true;
	ApplyFallbackHiddenState();
}

void AKWCore::OnRep_FallbackHidden()
{
	if (bFallbackHidden)
	{
		ApplyFallbackHiddenState();
	}
}

void AKWCore::ApplyFallbackHiddenState()
{
	if (Base) { Base->SetVisibility(false, true); Base->SetHiddenInGame(true, true); }
	if (Orb) { Orb->SetVisibility(false, true); Orb->SetHiddenInGame(true, true); }
	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
}

void AKWCore::ApplyTint(const FLinearColor& Tint)
{
	Super::ApplyTint(Tint);
	if (ShapeMids.Num() >= 2)
	{
		if (ShapeMids[0]) ShapeMids[0]->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.09f, 0.13f));
		if (ShapeMids[1]) ShapeMids[1]->SetVectorParameterValue(TEXT("Color"), Tint * 6.f);
	}
}

void AKWCore::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bDead && Orb)
	{
		Phase += DeltaSeconds;
		Orb->SetRelativeLocation(FVector(0, 0, 80.f + 25.f * FMath::Sin(Phase * 1.6f)));
	}
}

void AKWCore::Die(AKWUnitBase* Killer)
{
	if (bDead)
	{
		return;
	}
	Super::Die(Killer);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_CoreExplosion"), GetFeetLocation(), FRotator::ZeroRotator, KWTeam::Color(TeamId), 2.f, KW_M(6.f));
	}
	if (Orb) Orb->SetVisibility(false);
}

// ---------------------------------------------------------------------------------------------------------------------

AKWPillar::AKWPillar()
{
	Kind = EKWUnitKind::Pillar;
	TeamId = KWTeam::Neutral;
	DisplayName = NSLOCTEXT("KW", "Pillar", "Coliseum Pillar");
	GetCapsuleComponent()->InitCapsuleSize(115.f, 260.f);
	Column = MakeShape(TEXT("Column"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector::ZeroVector, FVector(2.3f, 2.3f, 5.2f), true);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PillarMatFinder(
		TEXT("/Game/KachiWars/Environment/Materials/Instances/MI_KW_TacPillar.MI_KW_TacPillar"));
	if (PillarMatFinder.Succeeded())
	{
		PillarBodyMaterial = PillarMatFinder.Object;
		if (Column)
		{
			Column->SetMaterial(0, PillarBodyMaterial);
		}
	}
	// Emissive energy bands (cyan when healthy -> red when nearly broken) so the pillars read as gameplay objects.
	BandLow = MakeShape(TEXT("BandLow"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0, 0, -150.f), FVector(2.38f, 2.38f, 0.10f), false);
	BandHigh = MakeShape(TEXT("BandHigh"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0, 0, 195.f), FVector(2.38f, 2.38f, 0.10f), false);
	for (UStaticMeshComponent* B : { BandLow.Get(), BandHigh.Get() })
	{
		B->SetCastShadow(false);
	}
	PrimaryActorTick.TickInterval = 0.25f;
}

void AKWPillar::BeginPlay()
{
	Super::BeginPlay();
	InitStructure(2500.f, 0.f);
	UMaterialInterface* BodyMat = PillarBodyMaterial.Get();
	if (!BodyMat)
	{
		BodyMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (BodyMat)
	{
		ShapeMids.Add(Column->CreateDynamicMaterialInstance(0, BodyMat));
	}
	if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial")))
	{
		ShapeMids.Add(BandLow->CreateDynamicMaterialInstance(0, Emissive));
		ShapeMids.Add(BandHigh->CreateDynamicMaterialInstance(0, Emissive));
	}
	ApplyTint(KWTeam::Color(TeamId));
}

void AKWPillar::ApplyTint(const FLinearColor& Tint)
{
	Super::ApplyTint(Tint);
	if (ShapeMids.Num() > 0 && ShapeMids[0])
	{
		if (PillarBodyMaterial)
		{
			ShapeMids[0]->SetVectorParameterValue(TEXT("Tint"), FLinearColor::White);
		}
		else
		{
			ShapeMids[0]->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.035f, 0.05f, 0.07f)); // fallback dark titanium
		}
	}
	UpdateBandColor();
}

void AKWPillar::UpdateBandColor()
{
	const FLinearColor Healthy = KWColors::Hex(TEXT("00E5FF"));
	const FLinearColor Broken = KWColors::Hex(TEXT("FF3B30"));
	const FLinearColor C = FMath::Lerp(Broken, Healthy, FMath::Clamp(GetHealthPct(), 0.f, 1.f)) * 5.f;
	for (int32 i = 1; i < ShapeMids.Num(); ++i)
	{
		if (ShapeMids[i]) ShapeMids[i]->SetVectorParameterValue(TEXT("Color"), C);
	}
}

void AKWPillar::OnDamaged(const FKWDamageEvent& Event)
{
	Super::OnDamaged(Event);
	UpdateBandColor();
}

float AKWPillar::GetRespawnRemaining() const
{
	return bDead ? FMath::Max(0.f, (float)(RespawnAt - GetWorld()->GetTimeSeconds())) : 0.f;
}

void AKWPillar::Die(AKWUnitBase* Killer)
{
	if (bDead)
	{
		return;
	}
	Super::Die(Killer);
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_PillarBreak"), GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("FF8A3D")), 1.f, 115.f);
	}
	for (UStaticMeshComponent* C : { Column.Get(), BandLow.Get(), BandHigh.Get() })
	{
		C->SetVisibility(false);
	}
	Column->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RespawnAt = GetWorld()->GetTimeSeconds() + RespawnSeconds;
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &AKWPillar::Rebuild, RespawnSeconds, false);
}

void AKWPillar::Rebuild()
{
	for (UStaticMeshComponent* C : { Column.Get(), BandLow.Get(), BandHigh.Get() })
	{
		C->SetVisibility(true);
	}
	Column->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	SetDeadState(false);
	SetHealth(GetMaxHealth());
	UpdateBandColor();
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->SpawnVfx(TEXT("NS_Respawn"), GetFeetLocation(), FRotator::ZeroRotator, KWColors::Hex(TEXT("00E5FF")), 1.f, 150.f);
	}
}