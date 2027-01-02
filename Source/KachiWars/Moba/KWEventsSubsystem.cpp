#include "KWEventsSubsystem.h"
#include "Moba/Equipment/KWPortedBodies.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AssetRegistry/AssetData.h"
#include "Animation/AnimMontage.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectHash.h"
#include "UObject/Package.h"
#include "KachiWars.h"
#include "KWGameState.h"
#include "KWSkillEffects.h"
#include "KWUnitBase.h"
#include "KWHeroCharacter.h"
#include "KWFogOfWar.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Animation/AnimMontage.h"
#include "Misc/PackageName.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

// Looping auras attached to characters (awakening, shield, runes, recall, heal, guard...) are additive glows: at full
// strength they wash the body out to white. Their colour is scaled by this so the character stays visible inside.
static TAutoConsoleVariable<float> CVarKWCharacterAuraOpacity(
	TEXT("kw.CharacterAuraOpacity"), 0.45f,
	TEXT("Strength (0..1) of looping VFX attached to units, so the character stays visible inside its aura."));

UKWEventsSubsystem* UKWEventsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UKWEventsSubsystem>() : nullptr;
}

bool UKWEventsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UKWEventsSubsystem::Deinitialize()
{
	Units.Reset();
	VfxCache.Reset();
	SoftCache.Reset();
	Preloaded.Reset();
	Super::Deinitialize();
}

void UKWEventsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsGameWorld() && !IsRunningDedicatedServer())
	{
		PreloadMatchAssets();
	}
}

void UKWEventsSubsystem::PreloadMatchAssets()
{
	IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	TArray<FAssetData> Assets;
	// every shared effect (NS_* at the top of the VFX folder) and every hero / monster / boss animation montage
	Registry.GetAssetsByPath(TEXT("/Game/KachiWars/VFX"), Assets, false);
	TArray<FAssetData> Montages;
	Registry.GetAssetsByPath(TEXT("/Game/KachiWars/Characters"), Montages, true);
	for (const FAssetData& A : Montages)
	{
		if (A.AssetClassPath == UAnimMontage::StaticClass()->GetClassPathName())
		{
			Assets.Add(A);
		}
	}
	TSet<FName> Packages;
	for (const FAssetData& A : Assets)
	{
		const bool bVfx = A.AssetClassPath == UNiagaraSystem::StaticClass()->GetClassPathName();
		const bool bMontage = A.AssetClassPath == UAnimMontage::StaticClass()->GetClassPathName();
		if ((bVfx || bMontage) && !A.IsAssetLoaded())
		{
			Packages.Add(A.PackageName);
		}
	}
	PreloadStart = FPlatformTime::Seconds();
	// +1: the shader warm-up after the loads (the loading bar reaches 100 % only after it)
	PreloadPending = Packages.Num() + 1;
	PreloadTotal = PreloadPending;
	UE_LOG(LogKachiWars, Display, TEXT("KW: preloading %d effects / montages in the background"), PreloadPending);
	TWeakObjectPtr<UKWEventsSubsystem> WeakThis(this);
	for (const FName& Pkg : Packages)
	{
		LoadPackageAsync(Pkg.ToString(), FLoadPackageAsyncDelegate::CreateLambda(
			[WeakThis](const FName& PackageName, UPackage* Package, EAsyncLoadingResult::Type Result)
			{
				UKWEventsSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return;
				}
				if (Package && Result == EAsyncLoadingResult::Succeeded)
				{
					ForEachObjectWithPackage(Package, [Self](UObject* Obj)
					{
						if (Obj->IsA<UNiagaraSystem>() || Obj->IsA<UAnimMontage>())
						{
							Self->Preloaded.Add(Obj);
							Self->SoftCache.Add(Obj->GetPathName(), Obj);
						}
						return true;
					}, false);
				}
				if (--Self->PreloadPending == 1)
				{
					UE_LOG(LogKachiWars, Display, TEXT("KW: preload done, %d assets in %.1fs"), Self->Preloaded.Num(), FPlatformTime::Seconds() - Self->PreloadStart);
					Self->StartShaderWarmup();
				}
			}));
	}
	if (Packages.Num() == 0)
	{
		StartShaderWarmup();
	}
}

bool UKWEventsSubsystem::bShadersWarmed = false;

void UKWEventsSubsystem::StartShaderWarmup()
{
	UWorld* World = GetWorld();
	static IConsoleVariable* WarmVar = IConsoleManager::Get().RegisterConsoleVariable(TEXT("kw.ShaderWarmup"), 1,
		TEXT("1: play every effect once behind the loading screen so its shaders compile before the match"));
	if (bShadersWarmed || !World || !WarmVar || WarmVar->GetInt() <= 0 || !World->GetFirstPlayerController())
	{
		FinishShaderWarmup();
		return;
	}
	// only behind the opaque pre-match loading screen: in the menus (same world) wait for it, mid-match skip it
	const AKWGameState* GS = World->GetGameState<AKWGameState>();
	const EKWMatchPhase Phase = GS ? GS->GetPhase() : EKWMatchPhase::Lobby;
	if (Phase == EKWMatchPhase::Lobby || Phase == EKWMatchPhase::RoomLobby || Phase == EKWMatchPhase::HeroSelect)
	{
		TWeakObjectPtr<UKWEventsSubsystem> WeakThis(this);
		World->GetTimerManager().SetTimer(WarmupTimer, FTimerDelegate::CreateLambda([WeakThis]()
		{
			if (UKWEventsSubsystem* Self = WeakThis.Get()) Self->StartShaderWarmup();
		}), 0.25f, false);
		return;
	}
	if (Phase != EKWMatchPhase::PreMatch || (GS->PreMatchStage != EKWPreMatchStage::Loading && GS->PreMatchStage != EKWPreMatchStage::Waiting))
	{
		FinishShaderWarmup();
		return;
	}
	WarmupQueue.Reset();
	for (const TObjectPtr<UObject>& Obj : Preloaded)
	{
		if (UNiagaraSystem* Sys = Cast<UNiagaraSystem>(Obj.Get()))
		{
			WarmupQueue.Add(Sys);
		}
	}
	for (const TPair<FName, TObjectPtr<UNiagaraSystem>>& It : VfxCache)
	{
		if (It.Value) WarmupQueue.AddUnique(It.Value.Get());
	}
	WarmupStart = FPlatformTime::Seconds();
	UE_LOG(LogKachiWars, Display, TEXT("KW: shader warm-up of %d effects"), WarmupQueue.Num());
	WarmupNextBatch();
}

void UKWEventsSubsystem::WarmupNextBatch()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!World || !PC || !PC->PlayerCameraManager)
	{
		FinishShaderWarmup();
		return;
	}
	// in front of the camera (so nothing is culled), small, in a loose grid
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
	const FVector Fwd = CamRot.Vector(), Right = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Y), Up = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);
	constexpr int32 BatchSize = 16;
	for (int32 n = 0; n < BatchSize && WarmupQueue.Num() > 0; ++n)
	{
		UNiagaraSystem* Sys = WarmupQueue.Pop().Get();
		if (!Sys) continue;
		const int32 i = WarmupComps.Num();
		const FVector Loc = CamLoc + Fwd * 900.f + Right * (float((i % 8) - 4) * 60.f) + Up * (float((i / 8) % 4 - 2) * 60.f);
		if (UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Sys, Loc, FRotator::ZeroRotator, FVector(0.25f),
			false, true, ENCPoolMethod::None, false))
		{
			WarmupComps.Add(C);
		}
	}
	TWeakObjectPtr<UKWEventsSubsystem> WeakThis(this);
	// next batch on a later frame; after the last one, let them draw ~1 s, then clean up
	World->GetTimerManager().SetTimer(WarmupTimer, FTimerDelegate::CreateLambda([WeakThis]()
	{
		if (UKWEventsSubsystem* Self = WeakThis.Get())
		{
			if (Self->WarmupQueue.Num() > 0) Self->WarmupNextBatch();
			else Self->FinishShaderWarmup();
		}
	}), WarmupQueue.Num() > 0 ? 0.12f : 1.0f, false);
}

void UKWEventsSubsystem::FinishShaderWarmup()
{
	const int32 Played = WarmupComps.Num();
	for (UNiagaraComponent* C : WarmupComps)
	{
		if (IsValid(C)) C->DestroyComponent();
	}
	WarmupComps.Reset();
	WarmupQueue.Reset();
	if (Played > 0)
	{
		bShadersWarmed = true;
		UE_LOG(LogKachiWars, Display, TEXT("KW: shader warm-up done, %d effects in %.1fs"), Played, FPlatformTime::Seconds() - WarmupStart);
	}
	PreloadPending = FMath::Max(0, PreloadPending - 1);
}

void UKWEventsSubsystem::RegisterUnit(AKWUnitBase* Unit)
{
	if (Unit)
	{
		Units.AddUnique(Unit);
	}
}

void UKWEventsSubsystem::UnregisterUnit(AKWUnitBase* Unit)
{
	Units.RemoveSingleSwap(Unit);
}

TArray<AKWUnitBase*> UKWEventsSubsystem::GetAllUnits() const
{
	TArray<AKWUnitBase*> Out;
	Out.Reserve(Units.Num());
	for (AKWUnitBase* U : Units)
	{
		if (U) Out.Add(U);
	}
	return Out;
}

TArray<AKWHeroCharacter*> UKWEventsSubsystem::GetHeroes() const
{
	TArray<AKWHeroCharacter*> Out;
	for (AKWUnitBase* U : Units)
	{
		if (AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U))
		{
			Out.Add(H);
		}
	}
	return Out;
}

void UKWEventsSubsystem::QueryEnemies(uint8 Team, const FVector& Center, float Radius, TArray<AKWUnitBase*>& Out, bool bIncludeStructures) const
{
	for (AKWUnitBase* U : Units)
	{
		if (!U || U->GetTeam() == Team || !U->IsTargetable())
		{
			continue;
		}
		const EKWUnitKind K = U->GetKind();
		if (!bIncludeStructures && (K == EKWUnitKind::Structure || K == EKWUnitKind::Pillar))
		{
			continue;
		}
		const float R = Radius + U->GetUnitRadius();
		if (FVector::DistSquared2D(U->GetActorLocation(), Center) <= R * R)
		{
			Out.Add(U);
		}
	}
}

void UKWEventsSubsystem::QueryAllies(uint8 Team, const FVector& Center, float Radius, TArray<AKWUnitBase*>& Out) const
{
	for (AKWUnitBase* U : Units)
	{
		if (U && U->GetTeam() == Team && U->IsTargetable() && FVector::DistSquared2D(U->GetActorLocation(), Center) <= Radius * Radius)
		{
			Out.Add(U);
		}
	}
}

AKWUnitBase* UKWEventsSubsystem::FindNearestEnemy(uint8 Team, const FVector& Center, float Radius, EKWUnitKind KindFilter, bool bAnyKind) const
{
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	AKWUnitBase* Best = nullptr;
	float BestD = Radius * Radius;
	for (AKWUnitBase* U : Units)
	{
		if (!U || U->GetTeam() == Team || !U->IsTargetable())
		{
			continue;
		}
		if (bAnyKind ? (U->GetKind() == EKWUnitKind::Structure) : (U->GetKind() != KindFilter))
		{
			continue;
		}
		if (Fow && Team <= KWTeam::Blue && !Fow->IsUnitVisibleToTeam(U, Team))
		{
			continue;
		}
		const float D = FVector::DistSquared2D(U->GetActorLocation(), Center);
		if (D < BestD)
		{
			BestD = D;
			Best = U;
		}
	}
	return Best;
}

UObject* UKWEventsSubsystem::LoadSoft(const FString& ObjectPath, UClass* Class)
{
	if (TObjectPtr<UObject>* Found = SoftCache.Find(ObjectPath))
	{
		return *Found;
	}
	if (MissingAssets.Contains(ObjectPath))
	{
		return nullptr;
	}
	const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
	UObject* Obj = nullptr;
	if (FPackageName::DoesPackageExist(PackageName))
	{
		const double LoadStart = FPlatformTime::Seconds();
		Obj = StaticLoadObject(Class, nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		const double LoadMs = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
		if (LoadMs > 4.0)
		{
			// a load in the middle of a match stalls the frame: these are the assets to preload (see PreloadMatchAssets)
			UE_LOG(LogKachiWars, Display, TEXT("KW: slow load %.1fms %s"), LoadMs, *ObjectPath);
		}
	}
	if (Obj)
	{
		SoftCache.Add(ObjectPath, Obj);
	}
	else
	{
		MissingAssets.Add(ObjectPath);
		UE_LOG(LogKachiWars, Warning, TEXT("KW: optional asset missing, using fallback: %s"), *ObjectPath);
	}
	return Obj;
}

UNiagaraSystem* UKWEventsSubsystem::GetVfx(FName Name)
{
	if (Name.IsNone())
	{
		return nullptr;
	}
	if (TObjectPtr<UNiagaraSystem>* Found = VfxCache.Find(Name))
	{
		return *Found;
	}
	const FString Path = FString::Printf(TEXT("/Game/KachiWars/VFX/%s.%s"), *Name.ToString(), *Name.ToString());
	UNiagaraSystem* Sys = Cast<UNiagaraSystem>(LoadSoft(Path, UNiagaraSystem::StaticClass()));
	VfxCache.Add(Name, Sys);
	return Sys;
}

UAnimMontage* UKWEventsSubsystem::GetMontage(const FString& Folder, FName Name, FName ClassId)
{
	if (Name.IsNone())
	{
		return nullptr;
	}
	if (KWPorted::Find(ClassId))
	{
		const FString Package = FString::Printf(TEXT("%sMontages/%s/%s"), KWPorted::Folder, *ClassId.ToString().ToLower(), *Name.ToString());
		if (FPackageName::DoesPackageExist(Package))
		{
			if (UAnimMontage* Own = Cast<UAnimMontage>(LoadSoft(Package + TEXT(".") + Name.ToString(), UAnimMontage::StaticClass())))
			{
				return Own;
			}
		}
	}
	const FString Path = FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name.ToString(), *Name.ToString());
	return Cast<UAnimMontage>(LoadSoft(Path, UAnimMontage::StaticClass()));
}

static void KWSetVfxParams(UNiagaraComponent* C, const FLinearColor& Color, float Scale, float RadiusCm, const FVector* Target, float Duration)
{
	C->SetVariableLinearColor(TEXT("User.Color"), Color);
	C->SetVariableFloat(TEXT("User.Scale"), Scale);
	if (RadiusCm > 0.f)
	{
		C->SetVariableFloat(TEXT("User.Radius"), RadiusCm);
	}
	if (Target)
	{
		C->SetVariableVec3(TEXT("User.Target"), *Target);
	}
	if (Duration > 0.f)
	{
		C->SetVariableFloat(TEXT("User.Duration"), Duration);
	}
}

void UKWEventsSubsystem::BroadcastDamage(const FKWDamageEvent& Event)
{
	OnDamage.Broadcast(Event);
	UWorld* W = GetWorld();
	if (W && (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer))
	{
		if (AKWGameState* GS = W->GetGameState<AKWGameState>())
		{
			GS->MulticastDamageEvent(Event);
		}
	}
}

UNiagaraComponent* UKWEventsSubsystem::SpawnVfxLocal(FName Name, const FVector& Location, const FRotator& Rotation, const FLinearColor& Color, float Scale, float RadiusCm, const FVector* Target, float Duration)
{
	UNiagaraSystem* Sys = GetVfx(Name);
	if (!Sys)
	{
		return nullptr;
	}
	FFXSystemSpawnParameters P;
	P.WorldContextObject = GetWorld();
	P.SystemTemplate = Sys;
	P.Location = Location;
	P.Rotation = Rotation;
	P.bAutoDestroy = true;
	P.bAutoActivate = false;
	P.PoolingMethod = EPSCPoolMethod::AutoRelease;
	UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocationWithParams(P);
	if (C)
	{
		KWSetVfxParams(C, Color, Scale, RadiusCm, Target, Duration);
		C->Activate(true);
	}
	return C;
}

UNiagaraComponent* UKWEventsSubsystem::SpawnVfx(FName Name, const FVector& Location, const FRotator& Rotation, const FLinearColor& Color, float Scale, float RadiusCm, const FVector* Target, float Duration)
{
	const UKWSkillEffectSubsystem* Fx = bCoveredBySkillEffect ? UKWSkillEffectSubsystem::Get(this) : nullptr;
	UNiagaraComponent* C = Fx && Fx->IsReady() ? nullptr : SpawnVfxLocal(Name, Location, Rotation, Color, Scale, RadiusCm, Target, Duration);
	UWorld* W = GetWorld();
	if (W && (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer))
	{
		// Pure local mouse-click indicators never need to be sent over LAN
		static const FName MoveClick(TEXT("NS_MoveClick"));
		static const FName AttackClick(TEXT("NS_AttackClick"));
		if (Name != MoveClick && Name != AttackClick)
		{
			if (AKWGameState* GS = W->GetGameState<AKWGameState>())
			{
				GS->MulticastSpawnVfx(Name, Location, Rotation, Color, Scale, RadiusCm, Target != nullptr, Target ? *Target : FVector::ZeroVector, Duration, bCoveredBySkillEffect);
			}
		}
	}
	return C;
}

UNiagaraComponent* UKWEventsSubsystem::SpawnVfxAttached(FName Name, USceneComponent* AttachTo, const FLinearColor& Color, float Scale, float RadiusCm, float Duration)
{
	UNiagaraSystem* Sys = GetVfx(Name);
	if (!Sys || !AttachTo)
	{
		return nullptr;
	}
	FFXSystemSpawnParameters P;
	P.WorldContextObject = GetWorld();
	P.SystemTemplate = Sys;
	P.AttachToComponent = AttachTo;
	// Contracts VFX have their origin at ground level: a unit's capsule root is mid-body, so offset down to the feet.
	if (const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(AttachTo))
	{
		P.Location = FVector(0.f, 0.f, -Capsule->GetUnscaledCapsuleHalfHeight());
		P.LocationType = EAttachLocation::KeepRelativeOffset;
	}
	else
	{
		P.LocationType = EAttachLocation::SnapToTarget;
	}
	P.bAutoDestroy = false;
	P.bAutoActivate = false;
	P.PoolingMethod = EPSCPoolMethod::ManualRelease;
	UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAttachedWithParams(P);
	if (C)
	{
		// character auras: fade the glow so the body shows through (the stun stars above the head stay a clear signal)
		FLinearColor Col = Color;
		static const FName StunLoop(TEXT("NS_Stun_Loop"));
		if (Name != StunLoop && Cast<AKWUnitBase>(AttachTo->GetOwner()))
		{
			const float K = FMath::Clamp(CVarKWCharacterAuraOpacity.GetValueOnGameThread(), 0.f, 1.f);
			Col.R *= K;
			Col.G *= K;
			Col.B *= K;
		}
		KWSetVfxParams(C, Col, Scale, RadiusCm, nullptr, Duration);
		C->Activate(true);
	}
	return C;
}
