#include "KWPlayerController.h"
#include "NavigationSystem.h"
#include "KachiWars.h"
#include "KWAudioSubsystem.h"
#include "KWCameraPawn.h"
#include "KWEventsSubsystem.h"
#include "KWGameMode.h"
#include "KWGameState.h"
#include "KWHeroAIController.h"
#include "KWHeroCharacter.h"
#include "KWItemComponent.h"
#include "KWItems.h"
#include "KWArenaDirector.h"
#include "KWNeutralUnit.h"
#include "KWOnlineSubsystem.h"
#include "KWFogOfWar.h"
#include "KWRiverSplash.h"
#include "KWSettingsSubsystem.h"
#include "UI/KWHUD.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateApplication.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "SceneView.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

#if !defined(PLATFORM_WASM)
#define PLATFORM_WASM 0
#endif

#if PLATFORM_WASM
#include <atomic>
#include <emscripten.h>
#include <emscripten/em_js.h>
#include <emscripten/proxying.h>
#include <emscripten/threading.h>

namespace KWBrowserViewportPrivate
{
	static std::atomic<int32> GPointerInsideCanvas{ 1 };
	static std::atomic<bool> GWatcherInstalled{ false };

	// Main-thread DOM pointer-bounds tracker: on macOS / desktop browsers, EMouseLockMode::LockAlways cannot trap
	// the visible OS cursor inside a windowed tab, and leaving the canvas would otherwise keep the last edge pixel
	// stuck and runaway-pan the camera. Updated lock-free into shared Wasm memory.
	EM_JS(void, WasmKW_WatchCanvasPointer, (double FlagAddr), {
		try {
			var Root = (typeof window !== "undefined") ? window : globalThis;
			if (Root.__kwPointerWatchBound) { return; }
			Root.__kwPointerWatchBound = true;
			var Idx = Math.floor(Number(FlagAddr) / 4);
			var SetInside = function(V) {
				try {
					Root.__kwPointerInsideCanvas = !!V;
					if (typeof Atomics !== "undefined" && typeof HEAP32 !== "undefined") {
						Atomics.store(HEAP32, Idx, V ? 1 : 0);
					}
				} catch (e) {}
			};
			SetInside(true);
			var Canvas = (typeof Module !== "undefined" && Module["canvas"]) || (typeof document !== "undefined" && document.getElementById("canvas"));
			if (Canvas) {
				Canvas.addEventListener("pointerenter", function() { SetInside(true); }, { passive: true });
				Canvas.addEventListener("mouseenter", function() { SetInside(true); }, { passive: true });
				Canvas.addEventListener("mousemove", function() { SetInside(true); }, { passive: true });
				Canvas.addEventListener("mousedown", function() { SetInside(true); }, { passive: true });
				Canvas.addEventListener("pointerleave", function() {
					if (typeof document !== "undefined" && document.pointerLockElement === Canvas) { SetInside(true); return; }
					SetInside(false);
				}, { passive: true });
				Canvas.addEventListener("mouseleave", function() {
					if (typeof document !== "undefined" && document.pointerLockElement === Canvas) { SetInside(true); return; }
					SetInside(false);
				}, { passive: true });
			}
			if (typeof document !== "undefined") {
				document.addEventListener("pointerlockchange", function() {
					if (Canvas && document.pointerLockElement === Canvas) { SetInside(true); }
				}, { passive: true });
				document.addEventListener("mouseleave", function() {
					if (Canvas && document.pointerLockElement === Canvas) { SetInside(true); return; }
					SetInside(false);
				}, { passive: true });
				document.addEventListener("visibilitychange", function() {
					if (document.visibilityState === "hidden") { SetInside(false); }
				}, { passive: true });
			}
			if (typeof window !== "undefined") {
				window.addEventListener("blur", function() { SetInside(false); }, { passive: true });
			}
		} catch (e) {}
	});

	EM_JS(void, WasmKW_SyncMouseLockAllowed, (int bAllowed), {
		try {
			var Root = (typeof window !== "undefined") ? window : globalThis;
			Root.__kwMouseLockEnabled = !!bAllowed;
			if (typeof Root.__kwSetMouseLockAllowed === "function") {
				Root.__kwSetMouseLockAllowed(!!bAllowed);
			} else if (!bAllowed && typeof document !== "undefined" && document.pointerLockElement && document.exitPointerLock) {
				document.exitPointerLock();
			}
		} catch (e) {}
	});

	EM_JS(void, WasmKW_SyncCursorSpeed, (int Percent), {
		try {
			var Root = (typeof window !== "undefined") ? window : globalThis;
			Root.__kwCursorSpeed = Math.max(0.5, Math.min(1.5, Percent / 100));
		} catch (e) {}
	});

	static std::atomic<int32> GLastCursorSpeed{ -1 };

	static void SyncCursorSpeed(int32 Percent)
	{
		if (GLastCursorSpeed.exchange(Percent, std::memory_order_acq_rel) == Percent)
		{
			return;
		}
		if (emscripten_is_main_runtime_thread())
		{
			WasmKW_SyncCursorSpeed(static_cast<int>(Percent));
		}
		else
		{
			emscripten_proxy_async(emscripten_proxy_get_system_queue(), emscripten_main_runtime_thread_id(),
				[](void* Arg) { WasmKW_SyncCursorSpeed(static_cast<int>(reinterpret_cast<intptr_t>(Arg))); },
				reinterpret_cast<void*>(static_cast<intptr_t>(Percent)));
		}
	}

	// The website's account pill (#kw-acct, "Playing as ..." / "Sign in") and the PC download link (#kw-pc) cover the HUD: hide them during a match.
	EM_JS(void, WasmKW_SetAccountPillHidden, (int bHidden), {
		try {
			var Style = document.getElementById("kw-hide-acct");
			if (!Style) {
				Style = document.createElement("style");
				Style.id = "kw-hide-acct";
				document.head.appendChild(Style);
			}
			Style.textContent = bHidden ? "#kw-acct,#kw-pc{visibility:hidden!important;pointer-events:none!important}" : "";
		} catch (e) {}
	});

	static std::atomic<int32> GLastPillHidden{ -1 };

	static void SyncAccountPillHidden(bool bHidden)
	{
		const int32 Flag = bHidden ? 1 : 0;
		if (GLastPillHidden.exchange(Flag, std::memory_order_acq_rel) == Flag)
		{
			return;
		}
		if (emscripten_is_main_runtime_thread())
		{
			WasmKW_SetAccountPillHidden(static_cast<int>(Flag));
		}
		else
		{
			emscripten_proxy_async(emscripten_proxy_get_system_queue(), emscripten_main_runtime_thread_id(),
				[](void* Arg) { WasmKW_SetAccountPillHidden(static_cast<int>(reinterpret_cast<intptr_t>(Arg))); },
				reinterpret_cast<void*>(static_cast<intptr_t>(Flag)));
		}
	}

	static std::atomic<int32> GLastSyncedLockAllowed{ -1 };

	static void SyncBrowserMouseLockAllowed(bool bAllowed)
	{
		const int32 Flag = bAllowed ? 1 : 0;
		if (GLastSyncedLockAllowed.exchange(Flag, std::memory_order_acq_rel) == Flag)
		{
			return;
		}
		if (emscripten_is_main_runtime_thread())
		{
			WasmKW_SyncMouseLockAllowed(static_cast<int>(Flag));
		}
		else
		{
			emscripten_proxy_async(emscripten_proxy_get_system_queue(), emscripten_main_runtime_thread_id(),
				[](void* Arg) { WasmKW_SyncMouseLockAllowed(static_cast<int>(reinterpret_cast<intptr_t>(Arg))); },
				reinterpret_cast<void*>(static_cast<intptr_t>(Flag)));
		}
	}

	static bool IsBrowserPointerInside()
	{
		if (!GWatcherInstalled.exchange(true, std::memory_order_acq_rel))
		{
			const double Addr = static_cast<double>(reinterpret_cast<uintptr_t>(&GPointerInsideCanvas));
			if (emscripten_is_main_runtime_thread())
			{
				WasmKW_WatchCanvasPointer(Addr);
			}
			else
			{
				emscripten_proxy_async(emscripten_proxy_get_system_queue(), emscripten_main_runtime_thread_id(),
					[](void* Arg) { WasmKW_WatchCanvasPointer(static_cast<double>(reinterpret_cast<uintptr_t>(Arg))); },
					static_cast<void*>(&GPointerInsideCanvas));
			}
		}
		return GPointerInsideCanvas.load(std::memory_order_relaxed) != 0;
	}
}
#endif

AKWPlayerController::AKWPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
	bEnableClickEvents = false;
	bAutoManageActiveCameraTarget = true;
}

void AKWPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKWPlayerController, ReplicatedHero);
	DOREPLIFETIME(AKWPlayerController, bIsSpectator);
	DOREPLIFETIME(AKWPlayerController, LobbyPlayerId);
}

int32 AKWPlayerController::GetPingMs() const
{
	return PlayerState ? FMath::Max(0, FMath::RoundToInt(PlayerState->GetPingInMilliseconds())) : 0;
}

void AKWPlayerController::OnRep_Pawn()
{
	Super::OnRep_Pawn();
	if (!HasAuthority())
	{
		if (bIsSpectator)
		{
			ApplySpectatorCameraSetup();
		}
		else if (AKWHeroCharacter* H = GetHero())
		{
			if (AKWCameraPawn* Cam = GetCameraPawn())
			{
				if (const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr)
				{
					Cam->SetBounds(GS->GetCameraBounds());
				}
				Cam->ClearMenuShowcaseView();
				Cam->SetMaxZoomLimit(AKWCameraPawn::MaxZoom);
				Cam->SetFollowTarget(H);
				Cam->SetTeamSign(H->GetTeam() == KWTeam::Red ? 1.f : -1.f);
				Cam->CenterOnActor(H, true);
			}
		}
	}
}

void AKWPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		if (UKWSettingsSubsystem* SettingsSub = UKWSettingsSubsystem::Get(this))
		{
			SettingsChangedHandle = SettingsSub->OnSettingsChanged.AddUObject(this, &AKWPlayerController::ApplyUserSettings);
			ApplyUserSettings(SettingsSub->GetData());
		}
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->OnHeroRespawn.AddUniqueDynamic(this, &AKWPlayerController::HandleHeroRespawn);
		}
		if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			Online->RefreshProfileNameFromBrowser();
			if (Online->HasExplicitProfileName())
			{
				RequestSyncPlayerProfileName(Online->GetExplicitProfileName());
			}
		}
		UpdateMouseLockMode(true);
		AKWRiverSplashManager::EnsureForWorld(GetWorld());
	}
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		if (const AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
		{
			Cam->SetBounds(GM->GetCameraBounds());
		}
		else if (const AKWGameState* GS = GetWorld()->GetGameState<AKWGameState>())
		{
			Cam->SetBounds(GS->GetCameraBounds());
		}
	}
	if (!HasAuthority() && bIsSpectator)
	{
		OnRep_SpectatorMode();
	}
	else if (!HasAuthority() && ReplicatedHero)
	{
		OnRep_ControlledHero();
	}
}

void AKWPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SettingsChangedHandle.IsValid())
	{
		if (UKWSettingsSubsystem* SettingsSub = UKWSettingsSubsystem::Get(this))
		{
			SettingsSub->OnSettingsChanged.Remove(SettingsChangedHandle);
		}
		SettingsChangedHandle.Reset();
	}
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->OnHeroRespawn.RemoveDynamic(this, &AKWPlayerController::HandleHeroRespawn);
	}
	Super::EndPlay(EndPlayReason);
}

const FKWUserSettingsData& AKWPlayerController::GetSettings() const
{
	static const FKWUserSettingsData Fallback;
	if (const UKWSettingsSubsystem* Sub = UKWSettingsSubsystem::Get(this))
	{
		return Sub->GetData();
	}
	return Fallback;
}

void AKWPlayerController::ApplyUserSettings(const FKWUserSettingsData& Settings)
{
	bEdgePanEnabled = !bAutoPlayView && Settings.bEdgePanEnabled;
	EdgePanSetting = Settings.MouseCameraSpeed <= 0 ? 0.f : (0.20f + (Settings.MouseCameraSpeed / 100.f) * 1.10f);
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		Cam->SetSmoothCamera(Settings.bEnableSmoothCamera);
		Cam->SetCameraLockMode(bIsSpectator ? EKWCameraLockMode::FixedOffset : Settings.CameraLockMode);
		Cam->SetMaxZoomLimit(bIsSpectator ? 46.f : AKWCameraPawn::MaxZoom);
	}
	if (!Settings.bTargetHeroesOnlyToggle)
	{
		bTargetHeroesOnlyToggled = false;
	}
	if (!bIsSpectator && GetHero())
	{
		RequestSetAutoAttack(Settings.bAutoAttack);
	}
	RebuildInputMappings();
	UpdateMouseLockMode(true);
}

bool AKWPlayerController::IsTargetHeroesOnlyActive() const
{
	return GetSettings().bTargetHeroesOnlyToggle ? bTargetHeroesOnlyToggled : bTargetHeroesOnlyHeld;
}

void AKWPlayerController::HandleHeroRespawn(AKWHeroCharacter* RespawnedHero)
{
	if (!IsLocalController() || bAutoPlayView || !RespawnedHero || RespawnedHero != GetHero())
	{
		return;
	}
	if (GetSettings().bMoveCameraOnRevive)
	{
		bAllyKeyDown[0] = false;
		bAllyKeyDown[1] = false;
		HeldAllyCameraIndex = INDEX_NONE;
		HeldAllyTarget.Reset();
		SelectUnit(RespawnedHero);
		if (AKWCameraPawn* Cam = GetCameraPawn())
		{
			Cam->SetFollowTarget(RespawnedHero);
			Cam->CenterOnActor(RespawnedHero, !GetSettings().bEnableSmoothCamera);
		}
	}
}

void AKWPlayerController::OnRep_ControlledHero()
{
	if (!HasAuthority() && !bIsSpectator && ReplicatedHero)
	{
		SetControlledHero(ReplicatedHero, false);
		if (IsLocalController())
		{
			if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				Online->RefreshProfileNameFromBrowser();
				if (Online->HasExplicitProfileName())
				{
					RequestSyncPlayerProfileName(Online->GetExplicitProfileName());
				}
			}
		}
	}
}

void AKWPlayerController::OnRep_SpectatorMode()
{
	if (!HasAuthority())
	{
		SetSpectatorMode(bIsSpectator);
	}
}

void AKWPlayerController::SetSpectatorMode(bool bEnable)
{
	if (HasAuthority())
	{
		bIsSpectator = bEnable;
		if (bEnable)
		{
			ReplicatedHero = nullptr;
		}
	}
	if (bEnable)
	{
		Hero = nullptr;
		bAutoPlayView = false;
		bSpectatorCamInitialized = false;
		bF1Down = false;
		bAllyKeyDown[0] = false;
		bAllyKeyDown[1] = false;
		HeldAllyCameraIndex = INDEX_NONE;
		HeldAllyTarget.Reset();
		CancelTargeting();
		ApplySpectatorCameraSetup();
	}
	else
	{
		bSpectatorCamInitialized = false;
		SpectatedHero = nullptr;
		if (AKWCameraPawn* Cam = GetCameraPawn())
		{
			Cam->SetMaxZoomLimit(AKWCameraPawn::MaxZoom);
		}
	}
}

void AKWPlayerController::ApplySpectatorCameraSetup()
{
	AKWCameraPawn* Cam = GetCameraPawn();
	if (!Cam)
	{
		return;
	}
	if (const AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
	{
		Cam->SetBounds(GM->GetCameraBounds());
	}
	else if (const AKWGameState* GS = GetWorld()->GetGameState<AKWGameState>())
	{
		Cam->SetBounds(GS->GetCameraBounds());
	}
	Cam->ClearMenuShowcaseView();
	Cam->SetMaxZoomLimit(46.f);
	Cam->SetCameraLockMode(EKWCameraLockMode::FixedOffset);
	Cam->SetLocked(false);
	Cam->SetSoftFollow(false);
	Cam->SetHoldFollow(false);
	Cam->SetFollowTarget(nullptr);
	Cam->CenterOn(FVector::ZeroVector, true);
	Cam->SetZoom(28.f);
	float ZoomM = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWCamZoom="), ZoomM) && ZoomM > 0.f)
	{
		Cam->SetZoom(ZoomM);
	}
	if (const UKWSettingsSubsystem* Sub = UKWSettingsSubsystem::Get(this))
	{
		Cam->SetSmoothCamera(Sub->GetData().bEnableSmoothCamera);
		bEdgePanEnabled = Sub->GetData().bEdgePanEnabled;
	}
	bSpectatorCamInitialized = true;
	if (IsLocalController())
	{
		UpdateMouseLockMode(true);
	}
	if (!SpectatedHero.IsValid())
	{
		if (AKWHeroCharacter* Initial = GetSpectatedHero())
		{
			SpectatedHero = Initial;
			SelectUnit(Initial);
		}
	}
}

TArray<AKWHeroCharacter*> AKWPlayerController::GetAllSpectatableHeroes() const
{
	TArray<AKWHeroCharacter*> All;
	if (const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr)
	{
		All.Append(GS->GetTeamHeroes(KWTeam::Red));
		All.Append(GS->GetTeamHeroes(KWTeam::Blue));
	}
	return All;
}

TArray<AKWHeroCharacter*> AKWPlayerController::GetOrderedAllies() const
{
	TArray<AKWHeroCharacter*> Allies;
	AKWHeroCharacter* Me = GetHero();
	const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr;
	if (!Me || !GS)
	{
		return Allies;
	}
	for (AKWHeroCharacter* Candidate : GS->GetTeamHeroes(Me->GetTeam()))
	{
		if (IsValid(Candidate) && Candidate != Me)
		{
			Allies.Add(Candidate);
		}
	}
	return Allies;
}

AKWHeroCharacter* AKWPlayerController::GetAllyByIndex(int32 AllyIndex) const
{
	if (AllyIndex < 0)
	{
		return nullptr;
	}
	const TArray<AKWHeroCharacter*> Allies = GetOrderedAllies();
	return Allies.IsValidIndex(AllyIndex) ? Allies[AllyIndex] : nullptr;
}

void AKWPlayerController::CenterCameraOnTeamHero(AKWHeroCharacter* TargetHero)
{
	if (IsGameplayInputBlocked() || bIsSpectator || !IsValid(TargetHero))
	{
		return;
	}
	AKWHeroCharacter* Me = GetHero();
	if (!Me || TargetHero->GetTeam() != Me->GetTeam())
	{
		return;
	}
	SelectUnit(TargetHero);
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		if (TargetHero == Me)
		{
			Cam->SetFollowTarget(Me);
			Cam->SetSoftFollow(true);
			Cam->CenterOnActor(Me, !GetSettings().bEnableSmoothCamera);
		}
		else
		{
			Cam->SetLocked(false);
			Cam->SetSoftFollow(false);
			Cam->SetFollowTarget(Me);
			Cam->CenterOnActor(TargetHero, !GetSettings().bEnableSmoothCamera);
		}
	}
}

AKWHeroCharacter* AKWPlayerController::GetSpectatedHero() const
{
	if (SpectatedHero.IsValid())
	{
		return SpectatedHero.Get();
	}
	const TArray<AKWHeroCharacter*> All = GetAllSpectatableHeroes();
	for (AKWHeroCharacter* H : All)
	{
		if (H && !H->IsDead())
		{
			return H;
		}
	}
	return All.Num() > 0 ? All[0] : nullptr;
}

void AKWPlayerController::SpectateHero(AKWHeroCharacter* TargetHero, bool bLockCamera)
{
	if (!bIsSpectator || !TargetHero)
	{
		return;
	}
	SpectatedHero = TargetHero;
	SelectUnit(TargetHero);
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		Cam->ClearMenuShowcaseView();
		Cam->SetFollowTarget(TargetHero);
		Cam->SetTeamSign(TargetHero->GetTeam() == KWTeam::Red ? 1.f : -1.f);
		Cam->CenterOnActor(TargetHero, !GetSettings().bEnableSmoothCamera);
		Cam->SetLocked(bLockCamera);
		Cam->SetSoftFollow(false);
		Cam->SetHoldFollow(false);
	}
}

void AKWPlayerController::SpectateHeroByIndex(int32 HeroIndex, bool bLockCamera)
{
	const TArray<AKWHeroCharacter*> All = GetAllSpectatableHeroes();
	if (All.IsValidIndex(HeroIndex))
	{
		SpectateHero(All[HeroIndex], bLockCamera);
	}
}

void AKWPlayerController::SpectateCycleHero(int32 Direction)
{
	const TArray<AKWHeroCharacter*> All = GetAllSpectatableHeroes();
	if (All.Num() == 0)
	{
		return;
	}
	const int32 Cur = SpectatedHero.IsValid() ? All.IndexOfByKey(SpectatedHero.Get()) : INDEX_NONE;
	const int32 Step = Direction >= 0 ? 1 : -1;
	int32 Next = 0;
	if (Cur == INDEX_NONE)
	{
		Next = Step > 0 ? 0 : (All.Num() - 1);
	}
	else
	{
		Next = (Cur + Step + All.Num()) % All.Num();
	}
	SpectateHero(All[Next], true);
}

void AKWPlayerController::SpectateFreeCam()
{
	if (!bIsSpectator)
	{
		return;
	}
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		Cam->SetLocked(false);
		Cam->SetSoftFollow(false);
		Cam->SetHoldFollow(false);
	}
}

void AKWPlayerController::SpectateCenterArena()
{
	if (!bIsSpectator)
	{
		return;
	}
	SpectateFreeCam();
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		Cam->CenterOn(FVector::ZeroVector, false);
		Cam->SetZoom(30.f);
	}
}

bool AKWPlayerController::IsSpectatorFollowing() const
{
	const AKWCameraPawn* Cam = GetCameraPawn();
	return bIsSpectator && Cam && (Cam->IsLocked() || Cam->IsSoftFollowing()) && Cam->GetFollowTarget() != nullptr;
}

AKWCameraPawn* AKWPlayerController::GetCameraPawn() const
{
	return Cast<AKWCameraPawn>(GetPawn());
}

void AKWPlayerController::SetControlledHero(AKWHeroCharacter* InHero, bool bAutoPlay)
{
	if (HasAuthority())
	{
		bIsSpectator = false;
		ReplicatedHero = InHero;
	}
	bSpectatorCamInitialized = false;
	SpectatedHero = nullptr;
	Hero = InHero;
	bAutoPlayView = bAutoPlay;
	SelectUnit(InHero);
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		if (const AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>())
		{
			Cam->SetBounds(GM->GetCameraBounds());
		}
		else if (const AKWGameState* GS = GetWorld()->GetGameState<AKWGameState>())
		{
			Cam->SetBounds(GS->GetCameraBounds());
		}
		Cam->ClearMenuShowcaseView();
		Cam->SetMaxZoomLimit(AKWCameraPawn::MaxZoom);
		Cam->SetFollowTarget(InHero);
		if (InHero)
		{
			Cam->SetTeamSign(InHero->GetTeam() == KWTeam::Red ? 1.f : -1.f);
			Cam->CenterOnActor(InHero, true);
		}
		// Free camera by default (spec); unattended autoplay runs follow the hero.
		Cam->SetLocked(bAutoPlay);
		Cam->SetSoftFollow(false);
		Cam->SetHoldFollow(false);
		if (const UKWSettingsSubsystem* Sub = UKWSettingsSubsystem::Get(this))
		{
			Cam->SetSmoothCamera(Sub->GetData().bEnableSmoothCamera);
			Cam->SetCameraLockMode(Sub->GetData().CameraLockMode);
		}
		// Test hook: -KWCamZoom=N (metres, 12..36) for close-up verification shots.
		float ZoomM = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("KWCamZoom="), ZoomM) && ZoomM > 0.f)
		{
			Cam->SetZoom(ZoomM);
		}
		// Test hook: -KWCamFollow=boss|camp|rune — the locked autoplay camera tracks that objective while it is active.
		FParse::Value(FCommandLine::Get(), TEXT("KWCamFollow="), CamFollowMode);
	}
	if (bAutoPlay)
	{
		bEdgePanEnabled = false;
	}
	else if (IsLocalController())
	{
		const FKWUserSettingsData& S = GetSettings();
		bEdgePanEnabled = S.bEdgePanEnabled;
		RequestSetAutoAttack(S.bAutoAttack);
		UpdateMouseLockMode(true);
	}
}

// ----------------------------------------------------------------------------------------------- Local / LAN RPCs

void AKWPlayerController::RequestMoveTo(const FVector& Destination)
{
	if (bIsSpectator) return;
	bLastOrderWasMove = true;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (!H->IsDead())
		{
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayHeroVoice(H->GetClassDef().Id, TEXT("move"));
			}
		}
	}
	if (HasAuthority()) { ServerMoveTo_Implementation(Destination); }
	else { ServerMoveTo(Destination); }
}

void AKWPlayerController::RequestMoveToHeld(const FVector& Destination)
{
	if (bIsSpectator) return;
	bLastOrderWasMove = true;
	if (HasAuthority()) { ServerMoveToHeld_Implementation(Destination); }
	else { ServerMoveToHeld(Destination); }
}

void AKWPlayerController::RequestAttackTarget(AKWUnitBase* Target, bool bRetarget)
{
	if (bIsSpectator) return;
	bLastOrderWasMove = false;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (!H->IsDead() && Target)
		{
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayHeroVoice(H->GetClassDef().Id, TEXT("attack"));
			}
		}
	}
	const bool bHeroesOnly = IsTargetHeroesOnlyActive();
	if (HasAuthority()) { ServerAttackTarget_Implementation(Target, bRetarget, bHeroesOnly); }
	else { ServerAttackTarget(Target, bRetarget, bHeroesOnly); }
}

void AKWPlayerController::RequestAttackMoveTo(const FVector& Destination, bool bHeroesOnly)
{
	if (bIsSpectator) return;
	bLastOrderWasMove = false;
	LastSentHeldMoveDest = FVector(BIG_NUMBER);
	if (AKWHeroCharacter* H = GetHero())
	{
		if (!H->IsDead())
		{
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayHeroVoice(H->GetClassDef().Id, TEXT("attack"));
			}
		}
	}
	if (HasAuthority()) { ServerAttackMoveTo_Implementation(Destination, bHeroesOnly); }
	else { ServerAttackMoveTo(Destination, bHeroesOnly); }
}

void AKWPlayerController::RequestStop()
{
	if (bIsSpectator) return;
	bLastOrderWasMove = false;
	LastSentHeldMoveDest = FVector(BIG_NUMBER);
	if (HasAuthority()) { ServerStop_Implementation(); }
	else { ServerStop(); }
}

void AKWPlayerController::RequestFaceLocation(const FVector& Location, bool bHeroesOnly)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerFaceLocation_Implementation(Location, bHeroesOnly); }
	else { ServerFaceLocation(Location, bHeroesOnly); }
}

void AKWPlayerController::RequestCastSlot(EKWSkillSlot Slot, const FVector& TargetLocation, AKWUnitBase* TargetUnit)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerCastSlot_Implementation(Slot, TargetLocation, TargetUnit); }
	else { ServerCastSlot(Slot, TargetLocation, TargetUnit); }
}

void AKWPlayerController::RequestLevelUpSkill(EKWSkillSlot Slot)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerLevelUpSkill_Implementation(Slot); }
	else { ServerLevelUpSkill(Slot); }
}

void AKWPlayerController::RequestBuyItem(FName ItemId)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerBuyItem_Implementation(ItemId); }
	else { ServerBuyItem(ItemId); }
}

void AKWPlayerController::RequestSellItem(int32 SlotIndex)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerSellItem_Implementation(SlotIndex); }
	else { ServerSellItem(SlotIndex); }
}

void AKWPlayerController::RequestUpgradeItemSlot(int32 SlotIndex)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerUpgradeItemSlot_Implementation(SlotIndex); }
	else { ServerUpgradeItemSlot(SlotIndex); }
}

void AKWPlayerController::RequestUseItemSlotAt(int32 SlotIndex, bool bHasTarget, const FVector& TargetLocation)
{
	if (bIsSpectator) return;
	const AKWHeroCharacter* H = GetHero();
	const FKWItemDef* Def = H && H->GetItems() ? UKWItemData::Find(H->GetItems()->GetItemInSlot(SlotIndex)) : nullptr;
	if (Def && Def->ActiveId == TEXT("town_portal"))
	{
		bLastOrderWasMove = false; // a move button that is still held would break the channel at once
	}
	if (HasAuthority()) { ServerUseItemSlotAt_Implementation(SlotIndex, bHasTarget, TargetLocation); }
	else { ServerUseItemSlotAt(SlotIndex, bHasTarget, TargetLocation); }
}

void AKWPlayerController::RequestSetAutoAttack(bool bEnabled)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerSetAutoAttack_Implementation(bEnabled); }
	else { ServerSetAutoAttack(bEnabled); }
}

void AKWPlayerController::RequestStartScoreChannel()
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerStartScoreChannel_Implementation(); }
	else { ServerStartScoreChannel(); }
}

void AKWPlayerController::RequestLaunchJumpPad(int32 LaneIndex)
{
	if (bIsSpectator) return;
	if (HasAuthority()) { ServerLaunchJumpPad_Implementation(LaneIndex); }
	else { ServerLaunchJumpPad(LaneIndex); }
}

void AKWPlayerController::ServerMoveTo_Implementation(FVector Destination)
{
	if (bIsSpectator) return;
	AKWHeroCharacter* H = GetHero();
	if (H && H->IsScoring())
	{
		H->CancelScoreChannel(false);
	}
	if (AKWHeroAIController* C = H ? H->GetHeroController() : nullptr)
	{
		C->IssueMove(Destination);
	}
}

void AKWPlayerController::ServerMoveToHeld_Implementation(FVector Destination)
{
	ServerMoveTo_Implementation(Destination);
}

void AKWPlayerController::ServerAttackTarget_Implementation(AKWUnitBase* Target, bool bRetarget, bool bHeroesOnly)
{
	if (bIsSpectator) return;
	AKWHeroCharacter* H = GetHero();
	if (H && H->IsScoring())
	{
		H->CancelScoreChannel(false);
	}
	if (AKWHeroAIController* C = H ? H->GetHeroController() : nullptr)
	{
		if (Target && Target->IsTargetable() && Target->GetTeam() != H->GetTeam())
		{
			if (bRetarget) { C->IssueAttackAndRetarget(Target, bHeroesOnly); }
			else { C->IssueAttack(Target); }
		}
	}
}

void AKWPlayerController::ServerAttackMoveTo_Implementation(FVector Destination, bool bHeroesOnly)
{
	if (bIsSpectator) return;
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead())
	{
		return;
	}
	if (H->IsScoring())
	{
		H->CancelScoreChannel(false);
	}
	if (AKWHeroAIController* C = H->GetHeroController())
	{
		C->IssueAttackMove(Destination, bHeroesOnly);
	}
}

void AKWPlayerController::ServerStop_Implementation()
{
	if (bIsSpectator) return;
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead())
	{
		return;
	}
	H->CancelRecall();
	if (H->IsScoring())
	{
		H->CancelScoreChannel(false);
	}
	// S stops the feet only: a swing that already started, and the target being attacked in range, carry on.
	if (AKWHeroAIController* C = H->GetHeroController())
	{
		C->IssueStopKeepAttack();
	}
}

void AKWPlayerController::ServerFaceLocation_Implementation(FVector Location, bool bHeroesOnly)
{
	(void)bHeroesOnly;
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		// Match v1.3.8: LMB on empty ground cleanly faces the cursor when standing still without triggering mid-stride swings.
		if (!H->IsDead() && !H->IsBusy() && H->GetVelocity().SizeSquared2D() < FMath::Square(50.f))
		{
			H->FaceLocation(Location);
		}
	}
}

void AKWPlayerController::ServerCastSlot_Implementation(EKWSkillSlot Slot, FVector TargetLocation, AKWUnitBase* TargetUnit)
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (H->IsScoring())
		{
			H->CancelScoreChannel(false);
		}
		H->CastSlot(Slot, TargetLocation, TargetUnit);
	}
}

void AKWPlayerController::ServerLevelUpSkill_Implementation(EKWSkillSlot Slot)
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		H->LevelUpSkill(Slot);
	}
}

void AKWPlayerController::ServerBuyItem_Implementation(FName ItemId)
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (UKWItemComponent* Items = H->GetItems())
		{
			const bool bOk = Items->BuyItem(ItemId);
			if (!IsLocalController())
			{
				const FKWItemDef* Def = UKWItemData::Find(ItemId);
				if (bOk && Def)
				{
					ClientPlayUiSfx(Def->IsFusion() ? TEXT("shop_forge") : TEXT("shop_buy"));
				}
				const FText Msg = bOk && Def
					? FText::Format(NSLOCTEXT("KW", "LanBought", "Purchased {0}"), Def->DisplayName)
					: Items->GetBuyBlocker(ItemId);
				if (!Msg.IsEmpty())
				{
					ClientToast(Msg);
				}
			}
		}
	}
}

void AKWPlayerController::ServerSellItem_Implementation(int32 SlotIndex)
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (UKWItemComponent* Items = H->GetItems())
		{
			const FName ItemId = Items->GetItemInSlot(SlotIndex);
			const FKWItemDef* Def = UKWItemData::Find(ItemId);
			const int32 Refund = Items->GetSellValue(SlotIndex);
			const bool bOk = Items->SellItem(SlotIndex);
			if (!IsLocalController())
			{
				if (bOk)
				{
					ClientPlayUiSfx(TEXT("shop_sell"));
				}
				const FText Msg = bOk && Def
					? FText::Format(NSLOCTEXT("KW", "LanSold", "Sold {0} for +{1} g"), Def->DisplayName, FText::AsNumber(Refund))
					: NSLOCTEXT("KW", "LanSellRange", "Not in shop range (return to base to sell)");
				ClientToast(Msg);
			}
		}
	}
}

void AKWPlayerController::ServerSetAutoAttack_Implementation(bool bEnabled)
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		H->bAutoAttackEnabled = bEnabled;
	}
}

void AKWPlayerController::ServerUpgradeItemSlot_Implementation(int32 SlotIndex)
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (UKWItemComponent* Items = H->GetItems())
		{
			const FName ItemId = Items->GetItemInSlot(SlotIndex);
			const FKWItemDef* Def = UKWItemData::Find(ItemId);
			const bool bOk = Items->UpgradeSlot(SlotIndex);
			if (!IsLocalController())
			{
				if (bOk)
				{
					ClientPlayUiSfx(TEXT("shop_forge"));
				}
				const FText Msg = (bOk && Def)
					? FText::Format(NSLOCTEXT("KW", "LanUpgradedCore", "Upgraded {0} to Lv.{1}"), Def->DisplayName, FText::AsNumber(Items->GetSlotLevel(SlotIndex)))
					: Items->GetUpgradeBlocker(SlotIndex);
				if (!Msg.IsEmpty())
				{
					ClientToast(Msg);
				}
			}
		}
	}
}

void AKWPlayerController::ServerStartScoreChannel_Implementation()
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (!H->IsDead())
		{
			H->StartScoreChannel();
		}
	}
}

void AKWPlayerController::ServerLaunchJumpPad_Implementation(int32 LaneIndex)
{
	if (bIsSpectator) return;
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead() || !H->IsOnJumpPad() || H->IsJumpingFromPad())
	{
		return;
	}
	const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr;
	const AKWArenaDirector* Dir = GS ? GS->GetArenaDirector() : nullptr;
	if (!Dir)
	{
		return;
	}
	TArray<FKWJumpPadTarget> Targets;
	if (!Dir->GetJumpPadTargetsForTeam(H->GetTeam(), Targets) || !Targets.IsValidIndex(LaneIndex))
	{
		return;
	}
	H->LaunchFromJumpPad(Targets[LaneIndex].Location);
}

void AKWPlayerController::ServerUseItemSlotAt_Implementation(int32 SlotIndex, bool bHasTarget, FVector TargetLocation)
{
	if (bIsSpectator) return;
	if (AKWHeroCharacter* H = GetHero())
	{
		if (UKWItemComponent* Items = H->GetItems())
		{
			FText Message;
			Items->TryUseItemSlotAt(SlotIndex, bHasTarget ? TargetLocation : Items->GetFacingAim(SlotIndex), Message);
			if (!Message.IsEmpty())
			{
				ClientToast(Message); // online the player only sees what is sent to their own screen
			}
		}
	}
}

void AKWPlayerController::ClientToast_Implementation(const FText& Message)
{
	UE_LOG(LogKachiWars, Verbose, TEXT("KWToast: %s"), *Message.ToString());
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->Toast(Message);
	}
}

void AKWPlayerController::ClientPlayUiSfx_Implementation(FName CueId)
{
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayUiSfx(CueId);
	}
}

void AKWPlayerController::RequestSendMatchChat(const FString& Text, bool bTeamOnly)
{
	const FString Trimmed = Text.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return;
	}
	if (HasAuthority())
	{
		ServerSendMatchChat_Implementation(Trimmed, bTeamOnly);
	}
	else
	{
		ServerSendMatchChat(Trimmed, bTeamOnly);
	}
}

void AKWPlayerController::ServerSendMatchChat_Implementation(const FString& Text, bool bTeamOnly)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HandleMatchChat(this, Text, bTeamOnly);
	}
}

void AKWPlayerController::ClientReceiveMatchChat_Implementation(const FKWMatchChatMessage& Message)
{
	if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
	{
		Events->OnMatchChat.Broadcast(Message);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayUiSfx(TEXT("lobby_chat"));
	}
}

void AKWPlayerController::RequestSurrender()
{
	if (HasAuthority()) { ServerRequestSurrender_Implementation(); }
	else { ServerRequestSurrender(); }
}

void AKWPlayerController::RequestSurrenderVote(bool bAccept)
{
	if (HasAuthority()) { ServerSurrenderVote_Implementation(bAccept); }
	else { ServerSurrenderVote(bAccept); }
}

void AKWPlayerController::ServerRequestSurrender_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HandleSurrenderRequest(this);
	}
}

void AKWPlayerController::ServerSurrenderVote_Implementation(bool bAccept)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HandleSurrenderVote(this, bAccept);
	}
}

void AKWPlayerController::RequestSyncPlayerProfileName(const FString& InProfileName)
{
	const FString Clean = InProfileName.TrimStartAndEnd().Left(20);
	if (Clean.IsEmpty())
	{
		return;
	}
	PreferredPlayerName = Clean;
	if (HasAuthority())
	{
		ServerSetPlayerProfileName_Implementation(Clean);
	}
	else if (IsLocalController())
	{
		ServerSetPlayerProfileName(Clean);
	}
}

void AKWPlayerController::ServerSetPlayerProfileName_Implementation(const FString& InProfileName)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HandlePlayerProfileNameUpdate(this, InProfileName);
	}
}

// ------------------------------------------------------------------------------- Lobby & Hero Select Unified RPCs

void AKWPlayerController::RequestLobbyJoinSlot(uint8 Team, int32 SlotIndex)
{
	if (HasAuthority()) { ServerLobbyJoinSlot_Implementation(Team, SlotIndex); }
	else { ServerLobbyJoinSlot(Team, SlotIndex); }
}

void AKWPlayerController::RequestLobbyToggleReady()
{
	if (HasAuthority()) { ServerLobbyToggleReady_Implementation(); }
	else { ServerLobbyToggleReady(); }
}

void AKWPlayerController::RequestLobbySendChat(const FString& Message)
{
	if (Message.TrimStartAndEnd().IsEmpty()) return;
	if (HasAuthority()) { ServerLobbySendChat_Implementation(Message); }
	else { ServerLobbySendChat(Message); }
}

void AKWPlayerController::RequestLobbySetSettings(int32 NewTeamSize, int32 NewKillLimit, bool bFillBots)
{
	if (HasAuthority()) { ServerLobbySetSettings_Implementation(NewTeamSize, NewKillLimit, bFillBots); }
	else { ServerLobbySetSettings(NewTeamSize, NewKillLimit, bFillBots); }
}

void AKWPlayerController::RequestLobbySetMap(const FString& NewMapShort)
{
	if (NewMapShort.TrimStartAndEnd().IsEmpty()) return;
	if (HasAuthority()) { ServerLobbySetMap_Implementation(NewMapShort); }
	else { ServerLobbySetMap(NewMapShort); }
}

void AKWPlayerController::RequestLobbyToggleSlotBot(uint8 Team, int32 SlotIndex)
{
	if (HasAuthority()) { ServerLobbyToggleSlotBot_Implementation(Team, SlotIndex); }
	else { ServerLobbyToggleSlotBot(Team, SlotIndex); }
}

void AKWPlayerController::RequestLobbyCycleHero()
{
	if (HasAuthority()) { ServerLobbyCycleHero_Implementation(); }
	else { ServerLobbyCycleHero(); }
}

void AKWPlayerController::RequestLobbyStartMatchDirect()
{
	if (HasAuthority()) { ServerLobbyStartMatchDirect_Implementation(); }
	else { ServerLobbyStartMatchDirect(); }
}

void AKWPlayerController::RequestPreMatchLoaded()
{
	if (HasAuthority()) { ServerPreMatchLoaded_Implementation(); }
	else { ServerPreMatchLoaded(); }
}

void AKWPlayerController::RequestPreMatchForceStart()
{
	if (HasAuthority()) { ServerPreMatchForceStart_Implementation(); }
	else { ServerPreMatchForceStart(); }
}

void AKWPlayerController::RequestLobbyBalancedShuffle()
{
	if (HasAuthority()) { ServerLobbyBalancedShuffle_Implementation(); }
	else { ServerLobbyBalancedShuffle(); }
}

void AKWPlayerController::RequestLobbySwapTeams()
{
	if (HasAuthority()) { ServerLobbySwapTeams_Implementation(); }
	else { ServerLobbySwapTeams(); }
}

void AKWPlayerController::RequestLobbyKickPlayer(int32 TargetPlayerId)
{
	if (HasAuthority()) { ServerLobbyKickPlayer_Implementation(TargetPlayerId); }
	else { ServerLobbyKickPlayer(TargetPlayerId); }
}

void AKWPlayerController::RequestLobbyStartHeroSelect()
{
	if (HasAuthority()) { ServerLobbyStartHeroSelect_Implementation(); }
	else { ServerLobbyStartHeroSelect(); }
}

void AKWPlayerController::RequestHeroSelectHover(FName ClassId)
{
	if (HasAuthority()) { ServerHeroSelectHover_Implementation(ClassId); }
	else { ServerHeroSelectHover(ClassId); }
}

void AKWPlayerController::RequestHeroSelectLockIn(FName ClassId)
{
	if (HasAuthority()) { ServerHeroSelectLockIn_Implementation(ClassId); }
	else { ServerHeroSelectLockIn(ClassId); }
}

void AKWPlayerController::RequestHeroSelectBackToLobby()
{
	if (HasAuthority()) { ServerHeroSelectBackToLobby_Implementation(); }
	else { ServerHeroSelectBackToLobby(); }
}

void AKWPlayerController::RequestHeroSelectForceStart()
{
	if (HasAuthority()) { ServerHeroSelectForceStart_Implementation(); }
	else { ServerHeroSelectForceStart(); }
}

void AKWPlayerController::ServerLobbyJoinSlot_Implementation(uint8 Team, int32 SlotIndex)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyJoinSlot(this, Team, SlotIndex);
	}
}

void AKWPlayerController::ServerLobbyToggleReady_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyToggleReady(this);
	}
}

void AKWPlayerController::ServerLobbySendChat_Implementation(const FString& Message)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbySendChat(this, Message);
	}
}

void AKWPlayerController::ServerLobbySetSettings_Implementation(int32 NewTeamSize, int32 NewKillLimit, bool bFillBots)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbySetSettings(this, NewTeamSize, NewKillLimit, bFillBots);
	}
}

void AKWPlayerController::ServerLobbySetMap_Implementation(const FString& NewMapShort)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbySetMap(this, NewMapShort);
	}
}

void AKWPlayerController::ServerLobbyToggleSlotBot_Implementation(uint8 Team, int32 SlotIndex)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyToggleSlotBot(this, Team, SlotIndex);
	}
}

void AKWPlayerController::ServerLobbyCycleHero_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyCycleHero(this);
	}
}

void AKWPlayerController::ServerLobbyStartMatchDirect_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyStartMatchDirect(this);
	}
}

void AKWPlayerController::ServerPreMatchLoaded_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HandlePlayerArenaLoaded(this);
	}
}

void AKWPlayerController::ServerPreMatchForceStart_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->PreMatchForceStart(this);
	}
}

void AKWPlayerController::ServerLobbyBalancedShuffle_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyBalancedShuffle(this);
	}
}

void AKWPlayerController::ServerLobbySwapTeams_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbySwapTeams(this);
	}
}

void AKWPlayerController::ServerLobbyKickPlayer_Implementation(int32 TargetPlayerId)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyKickPlayer(this, TargetPlayerId);
	}
}

void AKWPlayerController::ServerLobbyStartHeroSelect_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->LobbyStartHeroSelect(this);
	}
}

void AKWPlayerController::ServerHeroSelectHover_Implementation(FName ClassId)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HeroSelectHover(this, ClassId);
	}
}

void AKWPlayerController::ServerHeroSelectLockIn_Implementation(FName ClassId)
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HeroSelectLockIn(this, ClassId);
	}
}

void AKWPlayerController::ServerHeroSelectBackToLobby_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HeroSelectBackToLobby(this);
	}
}

void AKWPlayerController::ServerHeroSelectForceStart_Implementation()
{
	if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		GM->HeroSelectForceStart(this);
	}
}

void AKWPlayerController::SelectUnit(AKWUnitBase* Unit)
{
	if (Selected.Get() != Unit)
	{
		Selected = Unit;
		OnSelectionChanged.Broadcast(Unit);
	}
}

UInputAction* AKWPlayerController::MakeAction(FName Name, int32 ValueType)
{
	UInputAction* A = NewObject<UInputAction>(this, Name);
	A->ValueType = (EInputActionValueType)ValueType;
	Actions.Add(A);
	return A;
}

void AKWPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EIC)
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KW: Enhanced Input component missing — check DefaultInput.ini"));
		return;
	}
	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_KachiWars"));
	const int32 Bool = (int32)EInputActionValueType::Boolean;

	IA_Command = MakeAction(TEXT("IA_Command"), Bool);
	EIC->BindAction(IA_Command, ETriggerEvent::Started, this, &AKWPlayerController::OnCommand);
	EIC->BindAction(IA_Command, ETriggerEvent::Triggered, this, &AKWPlayerController::OnCommandHeld);

	IA_Select = MakeAction(TEXT("IA_Select"), Bool);
	EIC->BindAction(IA_Select, ETriggerEvent::Started, this, &AKWPlayerController::OnSelect);

	IA_Zoom = MakeAction(TEXT("IA_Zoom"), (int32)EInputActionValueType::Axis1D);
	EIC->BindAction(IA_Zoom, ETriggerEvent::Triggered, this, &AKWPlayerController::OnZoom);

	IA_DragPan = MakeAction(TEXT("IA_DragPan"), Bool);
	EIC->BindActionValueLambda(IA_DragPan, ETriggerEvent::Started, [this](const FInputActionValue&) { bMmbDown = true; });
	EIC->BindActionValueLambda(IA_DragPan, ETriggerEvent::Completed, [this](const FInputActionValue&) { bMmbDown = false; });

	IA_PanKeys = MakeAction(TEXT("IA_PanKeys"), (int32)EInputActionValueType::Axis2D);
	EIC->BindAction(IA_PanKeys, ETriggerEvent::Triggered, this, &AKWPlayerController::OnPanKeys);
	EIC->BindActionValueLambda(IA_PanKeys, ETriggerEvent::Completed, [this](const FInputActionValue&) { PanKeys = FVector2D::ZeroVector; });

	struct FSkillBind { const TCHAR* Name; void (AKWPlayerController::*OnPress)(); void (AKWPlayerController::*OnRelease)(); };
	const FSkillBind SkillBinds[6] = {
		{ TEXT("IA_SkillQ"), &AKWPlayerController::OnSkillQPressed, &AKWPlayerController::OnSkillQReleased },
		{ TEXT("IA_SkillW"), &AKWPlayerController::OnSkillWPressed, &AKWPlayerController::OnSkillWReleased },
		{ TEXT("IA_SkillE"), &AKWPlayerController::OnSkillEPressed, &AKWPlayerController::OnSkillEReleased },
		{ TEXT("IA_SkillD"), &AKWPlayerController::OnSkillDPressed, &AKWPlayerController::OnSkillDReleased },
		{ TEXT("IA_SkillR"), &AKWPlayerController::OnSkillRPressed, &AKWPlayerController::OnSkillRReleased },
		{ TEXT("IA_SkillF"), &AKWPlayerController::OnSkillFPressed, &AKWPlayerController::OnSkillFReleased },
	};
	for (int32 I = 0; I < 6; ++I)
	{
		IA_Skill[I] = MakeAction(SkillBinds[I].Name, Bool);
		EIC->BindAction(IA_Skill[I], ETriggerEvent::Started, this, SkillBinds[I].OnPress);
		EIC->BindAction(IA_Skill[I], ETriggerEvent::Completed, this, SkillBinds[I].OnRelease);
	}

	// Flash Step (V by default): tap triggers Flicker/Blink; holding centers & follows hero like F1.
	IA_FlashStep = MakeAction(TEXT("IA_FlashStep"), Bool);
	EIC->BindAction(IA_FlashStep, ETriggerEvent::Started, this, &AKWPlayerController::OnFlashPressed);
	EIC->BindAction(IA_FlashStep, ETriggerEvent::Completed, this, &AKWPlayerController::OnFlashReleased);

	// F1 (Select Self): centers & tracks your own champion; holding keeps camera locked on self.
	IA_CenterHero = MakeAction(TEXT("IA_CenterHero"), Bool);
	EIC->BindAction(IA_CenterHero, ETriggerEvent::Started, this, &AKWPlayerController::OnCenterHeroPressed);
	EIC->BindAction(IA_CenterHero, ETriggerEvent::Completed, this, &AKWPlayerController::OnCenterHeroReleased);

	// F2 / F3 (Select Ally 1 / Ally 2): centers camera on the 1st / 2nd teammate in scoreboard/HUD order; holding tracks them.
	IA_SelectAlly[0] = MakeAction(TEXT("IA_SelectAlly1"), Bool);
	EIC->BindAction(IA_SelectAlly[0], ETriggerEvent::Started, this, &AKWPlayerController::OnSelectAlly1Pressed);
	EIC->BindAction(IA_SelectAlly[0], ETriggerEvent::Completed, this, &AKWPlayerController::OnSelectAlly1Released);

	IA_SelectAlly[1] = MakeAction(TEXT("IA_SelectAlly2"), Bool);
	EIC->BindAction(IA_SelectAlly[1], ETriggerEvent::Started, this, &AKWPlayerController::OnSelectAlly2Pressed);
	EIC->BindAction(IA_SelectAlly[1], ETriggerEvent::Completed, this, &AKWPlayerController::OnSelectAlly2Released);

	IA_TargetHeroesOnly = MakeAction(TEXT("IA_TargetHeroesOnly"), Bool);
	EIC->BindAction(IA_TargetHeroesOnly, ETriggerEvent::Started, this, &AKWPlayerController::OnTargetHeroesOnlyPressed);
	EIC->BindAction(IA_TargetHeroesOnly, ETriggerEvent::Completed, this, &AKWPlayerController::OnTargetHeroesOnlyReleased);

	IA_AttackMove = MakeAction(TEXT("IA_AttackMove"), Bool);
	EIC->BindAction(IA_AttackMove, ETriggerEvent::Started, this, &AKWPlayerController::OnAttackMovePressed);
	EIC->BindAction(IA_AttackMove, ETriggerEvent::Completed, this, &AKWPlayerController::OnAttackMoveReleased);

	IA_Stop = MakeAction(TEXT("IA_Stop"), Bool);
	EIC->BindAction(IA_Stop, ETriggerEvent::Started, this, &AKWPlayerController::OnStopMovement);

	IA_Guard = MakeAction(TEXT("IA_Guard"), Bool);
	EIC->BindAction(IA_Guard, ETriggerEvent::Started, this, &AKWPlayerController::OnGuard);

	IA_Recall = MakeAction(TEXT("IA_Recall"), Bool);
	EIC->BindAction(IA_Recall, ETriggerEvent::Started, this, &AKWPlayerController::OnRecall);

	IA_Ping = MakeAction(TEXT("IA_Ping"), Bool);
	EIC->BindAction(IA_Ping, ETriggerEvent::Started, this, &AKWPlayerController::OnPingPressed);
	EIC->BindAction(IA_Ping, ETriggerEvent::Completed, this, &AKWPlayerController::OnPingReleased);

	IA_ScoreGoal = MakeAction(TEXT("IA_ScoreGoal"), Bool);
	EIC->BindAction(IA_ScoreGoal, ETriggerEvent::Started, this, &AKWPlayerController::OnScoreGoal);

	IA_CameraLock = MakeAction(TEXT("IA_CameraLock"), Bool);
	EIC->BindAction(IA_CameraLock, ETriggerEvent::Started, this, &AKWPlayerController::OnToggleLock);

	void (AKWPlayerController::*ItemFns[6])() = {
		&AKWPlayerController::OnItem1, &AKWPlayerController::OnItem2, &AKWPlayerController::OnItem3,
		&AKWPlayerController::OnItem4, &AKWPlayerController::OnItem5, &AKWPlayerController::OnItem6
	};
	for (int32 I = 0; I < 6; ++I)
	{
		IA_Item[I] = MakeAction(*FString::Printf(TEXT("IA_Item%d"), I + 1), Bool);
		EIC->BindAction(IA_Item[I], ETriggerEvent::Started, this, ItemFns[I]);
	}

	RebuildInputMappings();
}

void AKWPlayerController::RebuildInputMappings()
{
	if (!MappingContext)
	{
		return;
	}
	UInputMappingContext* IMC = MappingContext;
	IMC->UnmapAll();

	const FKWUserSettingsData& S = GetSettings();
	auto SafeMap = [&](UInputAction* Act, const FKey& Key)
	{
		if (Act && Key.IsValid())
		{
			IMC->MapKey(Act, Key);
		}
	};

	SafeMap(IA_Command, EKeys::RightMouseButton);
	SafeMap(IA_Select, EKeys::LeftMouseButton);
	SafeMap(IA_Zoom, EKeys::MouseWheelAxis);
	SafeMap(IA_DragPan, EKeys::MiddleMouseButton);

	if (IA_PanKeys)
	{
		IMC->MapKey(IA_PanKeys, EKeys::Right);
		IMC->MapKey(IA_PanKeys, EKeys::Left).Modifiers.Add(NewObject<UInputModifierNegate>(this));
		IMC->MapKey(IA_PanKeys, EKeys::Up).Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		FEnhancedActionKeyMapping& Down = IMC->MapKey(IA_PanKeys, EKeys::Down);
		Down.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		Down.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}

	for (int32 I = 0; I < 6; ++I)
	{
		SafeMap(IA_Skill[I], S.SkillKeys[I]);
		SafeMap(IA_Item[I], S.ItemKeys[I]);
	}
	SafeMap(IA_FlashStep, S.FlashKey);
	SafeMap(IA_Guard, S.GuardKey);
	SafeMap(IA_Recall, S.RecallKey);
	SafeMap(IA_ScoreGoal, EKeys::X);
	SafeMap(IA_Ping, S.PingKey);
	SafeMap(IA_AttackMove, S.AttackMoveKey);
	SafeMap(IA_Stop, S.StopKey);
	SafeMap(IA_CameraLock, S.CameraLockKey);
	SafeMap(IA_CenterHero, S.CenterHeroKey);
	// Space also centres the camera on your hero (hold to keep following), selects it and shows its attack range,
	// unless the player has put another action on Space.
	{
		bool bSpaceTaken = S.FlashKey == EKeys::SpaceBar || S.GuardKey == EKeys::SpaceBar || S.RecallKey == EKeys::SpaceBar
			|| S.CenterHeroKey == EKeys::SpaceBar || S.AttackMoveKey == EKeys::SpaceBar || S.StopKey == EKeys::SpaceBar
			|| S.CameraLockKey == EKeys::SpaceBar;
		for (int32 I = 0; I < 6; ++I)
		{
			bSpaceTaken |= S.SkillKeys[I] == EKeys::SpaceBar || S.ItemKeys[I] == EKeys::SpaceBar;
		}
		if (!bSpaceTaken)
		{
			SafeMap(IA_CenterHero, EKeys::SpaceBar);
		}
	}
	SafeMap(IA_SelectAlly[0], S.SelectAlly1Key);
	SafeMap(IA_SelectAlly[1], S.SelectAlly2Key);
	SafeMap(IA_TargetHeroesOnly, S.TargetHeroesOnlyKey);

	if (ULocalPlayer* LP = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (!Sub->HasMappingContext(IMC))
			{
				Sub->AddMappingContext(IMC, 0);
			}
			else
			{
				Sub->RequestRebuildControlMappings();
			}
		}
	}
}

bool AKWPlayerController::IsKeyHeld(const FKey& A, const FKey& B) const
{
	return IsInputKeyDown(A) || IsInputKeyDown(B);
}

bool AKWPlayerController::IsHudBlockingGameplay() const
{
	if (const AKWHUD* Hud = Cast<AKWHUD>(GetHUD()))
	{
		return Hud->IsInMainMenu() || Hud->IsInRoomLobby() || Hud->IsInHeroSelect() || Hud->IsPauseMenuOpen() || Hud->IsOptionsOpen() || Hud->IsEndScreenVisible() || Hud->IsMatchChatOpen();
	}
	return false;
}

bool AKWPlayerController::IsGameplayInputBlocked() const
{
	if (IsPaused() || IsHudBlockingGameplay())
	{
		return true;
	}
	const UWorld* W = GetWorld();
	const AKWGameMode* GM = W ? W->GetAuthGameMode<AKWGameMode>() : nullptr;
	if (GM && GM->IsPassive())
	{
		return false;
	}
	const AKWGameState* GS = W ? W->GetGameState<AKWGameState>() : nullptr;
	return GS && GS->GetPhase() != EKWMatchPhase::Active;
}

void AKWPlayerController::UpdateMouseLockMode(bool bForce)
{
	if (!IsLocalController())
	{
		return;
	}
#if PLATFORM_WASM
	// In browsers the cursor is kept inside the canvas with pointer lock (menus and match) while the Lock Mouse setting is on.
	// Escape gives the mouse back to the browser, a click in the game confines it again. The page scales movementX/Y to the
	// speed of the real cursor (wasm-play.js, moveScale), so the drawn arrow does not drift from the hand.
	KWBrowserViewportPrivate::SyncBrowserMouseLockAllowed(!bAutoPlayView && GetSettings().bLockMouseToViewport);
	KWBrowserViewportPrivate::SyncCursorSpeed(GetSettings().WebCursorSpeed);
	if (const AKWHUD* MatchHud = Cast<AKWHUD>(GetHUD()))
	{
		KWBrowserViewportPrivate::SyncAccountPillHidden(!MatchHud->IsInMainMenu());
	}
#endif
	const bool bWantLock = !bAutoPlayView && GetSettings().bLockMouseToViewport && !IsGameplayInputBlocked();
	if (!bForce && bMouseLockInitialized && bWantLock == bMouseLockedApplied)
	{
		return;
	}
	bMouseLockInitialized = true;
	bMouseLockedApplied = bWantLock;
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(bWantLock ? EMouseLockMode::LockAlways : EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	if (bWantLock && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

bool AKWPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	// A release only aims when it confirms a hold-to-aim skill; otherwise a quick click would aim where the button came up.
	const bool bPress = Params.Event == IE_Pressed || Params.Event == IE_DoubleClick;
	float X, Y;
	if ((bPress || (Params.Event == IE_Released && bTargetingActive && bTargetingHoldRelease)) && !Params.Key.IsGamepadKey() && GetMousePosition(X, Y))
	{
		PressPoint = FVector2D(X, Y);
		bHasPressPoint = true;
	}
	return Super::InputKey(Params);
}

bool AKWPlayerController::GetAimScreen(float& X, float& Y) const
{
	if (bHasPressPoint)
	{
		X = (float)PressPoint.X;
		Y = (float)PressPoint.Y;
		return true;
	}
	return GetMousePosition(X, Y);
}

bool AKWPlayerController::GetCursorGround(FVector& Out) const
{
	FVector Origin, Dir;
	float AimX, AimY;
	if (!GetAimScreen(AimX, AimY) || !DeprojectScreenPositionToWorld(AimX, AimY, Origin, Dir))
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KWCursor), false);
	if (Hero.IsValid()) Q.AddIgnoredActor(Hero.Get());
	FCollisionObjectQueryParams Obj(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Origin + Dir * 20000.f, Obj, Q))
	{
		Out = Hit.ImpactPoint;
		// The ray hit a wall or the top of a building: use the floor under the cursor, or the hero walks to a point beside it.
		if (const AKWHeroCharacter* H = Hero.Get(); H && Dir.Z < -0.1f)
		{
			const float FloorZ = H->GetFeetLocation().Z;
			const bool bWall = Hit.ImpactNormal.Z < 0.6f;
			bool bRaised = !bWall && Out.Z > FloorZ + 120.f;
			if (bRaised && Out.Z < FloorZ + 300.f)	// higher is a roof: it can have navigation, but no way up
			{
				FNavLocation OnNav;
				const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
				bRaised = Nav && Nav->GetDefaultNavDataInstance() && !Nav->ProjectPointToNavigation(Out, OnNav, FVector(60.f, 60.f, 80.f));
			}
			if (bWall || bRaised)
			{
				Out = Origin + Dir * ((FloorZ - Origin.Z) / Dir.Z);
			}
		}
		return true;
	}
	// Fallback: ground plane z = 0
	if (FMath::Abs(Dir.Z) > KINDA_SMALL_NUMBER)
	{
		const float T = -Origin.Z / Dir.Z;
		Out = Origin + Dir * T;
		return T > 0.f;
	}
	return false;
}

AKWUnitBase* AKWPlayerController::PickUnitAtCursor(float PadPx, bool bEnemiesOnly) const
{
	float MX, MY;
	if (!GetAimScreen(MX, MY))
	{
		return nullptr;
	}
	int32 VX = 0, VY = 0;
	GetViewportSize(VX, VY);
	return PickAttackTargetAtScreen(FVector2D(MX, MY), PadPx * FMath::Max(0.5f, VY / 1080.f), bEnemiesOnly);
}

AKWUnitBase* AKWPlayerController::GetHoveredEnemy() const
{
	return IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator ? nullptr : PickUnitAtCursor(ClickPadPx, true);
}

AKWUnitBase* AKWPlayerController::PickAttackTargetAtScreen(const FVector2D& Screen, float PadPx, bool bEnemiesOnly) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return nullptr;
	}
	const uint8 MyTeam = GetHero() ? GetHero()->GetTeam() : KWTeam::Red;
	const bool bHeroesOnly = bEnemiesOnly && IsTargetHeroesOnlyActive();
	const AKWFogOfWarManager* Fow = bEnemiesOnly ? AKWFogOfWarManager::Get(this) : nullptr;
	// One camera matrix for all units: ProjectWorldLocationToScreen builds the whole view again for every point (this runs every frame).
	const ULocalPlayer* LP = GetLocalPlayer();
	FSceneViewProjectionData View;
	if (!LP || !LP->ViewportClient || !LP->GetProjectionData(LP->ViewportClient->Viewport, View))
	{
		return nullptr;
	}
	const FMatrix ViewProj = View.ComputeViewProjectionMatrix();
	const FIntRect ViewRect = View.GetConstrainedViewRect();
	auto ToScreen = [&ViewProj, &ViewRect](const FVector& World, FVector2D& Out)
	{
		if (!FSceneView::ProjectWorldToScreen(World, ViewRect, ViewProj, Out))
		{
			return false;
		}
		Out -= FVector2D(ViewRect.Min);
		return true;
	};
	const FVector Right = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector) : FVector::RightVector;
	AKWUnitBase* Best = nullptr;
	float BestScore = 1.f;
	for (AKWUnitBase* U : Events->GetUnits())
	{
		if (!U || !U->IsTargetable() || U->IsHidden() || (bEnemiesOnly && U->GetTeam() == MyTeam) || (bHeroesOnly && !U->IsHero())
			|| (Fow && !Fow->IsUnitVisibleToTeam(U, MyTeam)))
		{
			continue;
		}
		const FVector Mid = U->GetActorLocation();
		const FVector Half(0.f, 0.f, U->GetSimpleCollisionHalfHeight());
		FVector2D Feet, Top, Center, Side;
		if (!ToScreen(Mid - Half, Feet) || !ToScreen(Mid + Half, Top) || !ToScreen(Mid, Center))
		{
			continue;
		}
		const float RadiusPx = ToScreen(Mid + Right * U->GetUnitRadius(), Side) ? (float)FVector2D::Distance(Side, Center) : 0.f;
		const FVector2D Near = FMath::ClosestPointOnSegment2D(Screen, Feet, Top);
		// 0 = on the unit's axis, 1 = at the padded silhouette edge: a small minion in front of a big tower still wins when pointed at.
		const float Score = (float)FVector2D::Distance(Screen, Near) / (RadiusPx + PadPx);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = U;
		}
	}
	return Best;
}

AKWUnitBase* AKWPlayerController::FindAttackTargetNear(const FVector& Point, float RadiusCm) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return nullptr;
	}
	const uint8 MyTeam = GetHero() ? GetHero()->GetTeam() : KWTeam::Red;
	const bool bHeroesOnly = IsTargetHeroesOnlyActive();
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(this);
	AKWUnitBase* Best = nullptr;
	float BestEdge = RadiusCm;
	for (AKWUnitBase* U : Events->GetUnits())
	{
		if (!U || !U->IsTargetable() || U->GetTeam() == MyTeam || U->GetKind() == EKWUnitKind::Pillar || (bHeroesOnly && !U->IsHero())
			|| (Fow && !Fow->IsUnitVisibleToTeam(U, MyTeam)))
		{
			continue;
		}
		const float Edge = (float)FVector::Dist2D(U->GetActorLocation(), Point) - U->GetUnitRadius();
		if (Edge < BestEdge)
		{
			BestEdge = Edge;
			Best = U;
		}
	}
	return Best;
}

AKWUnitBase* AKWPlayerController::FindEnemyNear(const FVector& Point, float RadiusCm) const
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (!Events)
	{
		return nullptr;
	}
	const uint8 MyTeam = GetHero() ? GetHero()->GetTeam() : KWTeam::Red;
	const bool bHeroesOnly = IsTargetHeroesOnlyActive();
	AKWUnitBase* Found = Events->FindNearestEnemy(MyTeam, Point, RadiusCm, EKWUnitKind::Hero, !bHeroesOnly);
	if (!Found && !bHeroesOnly)
	{
		Found = Events->FindNearestEnemy(MyTeam, Point, RadiusCm, EKWUnitKind::Structure, false);
	}
	return Found;
}

void AKWPlayerController::OnCommand(const FInputActionValue& V)
{
	if (IsGameplayInputBlocked())
	{
		return;
	}
	if (bIsSpectator)
	{
		SpectateFreeCam();
		return;
	}
	// League of Legends rule: Right-Click cancels an active skill / attack-move targeting indicator cleanly.
	if (bTargetingActive)
	{
		CancelTargeting();
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead() || bAutoPlayView)
	{
		return;
	}
	FVector Ground;
	const bool bGround = GetCursorGround(Ground);
	// Only a click on the enemy's body attacks (the hovered ring shows it); a click beside it walks exactly there.
	AKWUnitBase* Target = PickUnitAtCursor(ClickPadPx, true);
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (Target)
	{
		RequestAttackTarget(Target);
		LastSentHeldMoveDest = FVector(BIG_NUMBER);
		SelectUnit(Target);
		if (Events)
		{
			Events->SpawnVfxLocal(TEXT("NS_AttackClick"), Target->GetActorLocation() - FVector(0, 0, Target->GetSimpleCollisionHalfHeight() - 5.f), FRotator::ZeroRotator, KWColors::Hex(TEXT("CF151A")), 1.f, Target->GetUnitRadius() * 1.6f);
		}
	}
	else if (bGround)
	{
		RequestMoveTo(Ground);
		LastSentHeldMoveDest = Ground;
		if (Events)
		{
			Events->SpawnVfxLocal(TEXT("NS_MoveClick"), Ground + FVector(0, 0, 3.f), FRotator::ZeroRotator, KWColors::Hex(TEXT("00E5FF")), 1.f, 80.f);
		}
	}
	LastHeldCommand = GetWorld()->GetRealTimeSeconds();
}

void AKWPlayerController::OnCommandHeld(const FInputActionValue& V)
{
	if (IsGameplayInputBlocked() || bIsSpectator || bAutoPlayView)
	{
		return;
	}
	// Holding RMB keeps steering toward the cursor (throttled + Unreliable RPC to prevent reliable buffer overflow).
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now - LastHeldCommand < 0.05)
	{
		return;
	}
	AKWHeroCharacter* H = GetHero();
	FVector Ground;
	if (H && !H->IsDead() && bLastOrderWasMove && GetCursorGround(Ground))
	{
		if (FVector::DistSquared2D(Ground, LastSentHeldMoveDest) < FMath::Square(15.f))
		{
			return;
		}
		LastHeldCommand = Now;
		LastSentHeldMoveDest = Ground;
		RequestMoveToHeld(Ground);
	}
}

void AKWPlayerController::OnSelect(const FInputActionValue& V)
{
	if (IsGameplayInputBlocked())
	{
		return;
	}
	if (bIsSpectator)
	{
		if (AKWUnitBase* U = PickUnitAtCursor(16.f, false))
		{
			if (AKWHeroCharacter* ClickedHero = Cast<AKWHeroCharacter>(U))
			{
				// Click hero once to inspect (or keep following); click the watched hero again to lock camera follow.
				const bool bLock = (SpectatedHero.Get() == ClickedHero) || IsSpectatorFollowing();
				SpectateHero(ClickedHero, bLock);
			}
			else
			{
				SelectUnit(U);
			}
		}
		return;
	}
	if (bTargetingActive)
	{
		ConfirmTargetingAtCursor();
		return;
	}
	if (AKWUnitBase* U = PickUnitAtCursor(ClickPadPx, false))
	{
		SelectUnit(U);
		return;
	}
	// Match v1.3.8: LMB on ground attacks an enemy within 2.8 m (clean stop + full attack animations), otherwise faces the point.
	AKWHeroCharacter* H = GetHero();
	FVector Ground;
	if (!H || H->IsDead() || bAutoPlayView || !GetCursorGround(Ground))
	{
		return;
	}
	if (AKWUnitBase* T = FindEnemyNear(Ground, KW_M(2.8f)))
	{
		RequestAttackTarget(T);
	}
	else if (!H->IsBusy())
	{
		RequestFaceLocation(Ground, IsTargetHeroesOnlyActive());
	}
}

void AKWPlayerController::OnZoom(const FInputActionValue& V)
{
	if (IsGameplayInputBlocked())
	{
		return;
	}
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		Cam->AddZoomSteps(-V.Get<float>());
	}
}

void AKWPlayerController::OnPanKeys(const FInputActionValue& V)
{
	if (IsGameplayInputBlocked())
	{
		PanKeys = FVector2D::ZeroVector;
		return;
	}
	PanKeys = V.Get<FVector2D>();
}

void AKWPlayerController::CastAtCursor(EKWSkillSlot Slot)
{
	if (IsGameplayInputBlocked() || bIsSpectator)
	{
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (!H || bAutoPlayView)
	{
		return;
	}
	// Ctrl + skill key = spend a skill point on it.
	if (KWSkillIndex(Slot) != INDEX_NONE && IsKeyHeld(EKeys::LeftControl, EKeys::RightControl))
	{
		RequestLevelUpSkill(Slot);
		return;
	}
	FVector Ground = H->GetActorLocation() + H->GetActorForwardVector() * 300.f;
	GetCursorGround(Ground);
	AKWUnitBase* Target = PickUnitAtCursor(ClickPadPx, true);
	if (!Target)
	{
		Target = FindEnemyNear(Ground, KW_M(1.2f)); // aim where the cursor is; only a near miss still locks on
	}
	RequestCastSlot(Slot, Target ? Target->GetActorLocation() : Ground, Target);
}

void AKWPlayerController::BeginSkillTargeting(EKWSkillSlot Slot, bool bHoldToRelease)
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead())
	{
		return;
	}
	// Allow entering indicator for learned skills or skills that can auto-learn on cast, plus FlashStep.
	if (KWSkillIndex(Slot) != INDEX_NONE)
	{
		const bool bHasRank = H->GetSkillRank(Slot) > 0;
		const bool bCanAutoLearn = !bHasRank && H->GetSkillPoints() > 0 && H->CanLevelSkill(Slot);
		if (!bHasRank && !bCanAutoLearn)
		{
			return;
		}
	}
	bTargetingActive = true;
	bTargetingAttackMove = false;
	bTargetingHoldRelease = bHoldToRelease;
	TargetingSlot = Slot;
	TargetingItemSlot = INDEX_NONE;
}

void AKWPlayerController::BeginItemTargeting(int32 SlotIndex)
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead())
	{
		return;
	}
	bTargetingActive = true;
	bTargetingAttackMove = false;
	bTargetingHoldRelease = false;
	TargetingSlot = EKWSkillSlot::FlashStep;
	TargetingItemSlot = SlotIndex;
}

void AKWPlayerController::BeginAttackMoveTargeting(bool bHoldToRelease)
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead())
	{
		return;
	}
	if (bTargetingActive && bTargetingAttackMove && !bHoldToRelease)
	{
		CancelTargeting();
		return;
	}
	bTargetingActive = true;
	bTargetingAttackMove = true;
	bTargetingHoldRelease = bHoldToRelease;
	TargetingSlot = EKWSkillSlot::Basic;
	TargetingItemSlot = INDEX_NONE;
}

void AKWPlayerController::OnAttackMovePressed()
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead())
	{
		return;
	}
	// Quick-click A: with indicator on, holding A previews the range ring & target highlight and releasing A (or clicking LMB)
	// immediately targets + slight-stops to attack; with indicator off, pressing A targets & attack-moves instantly.
	if (GetSettings().bQuickCastWithIndicator)
	{
		BeginAttackMoveTargeting(true);
	}
	else
	{
		CancelTargeting();
		ExecuteAttackMoveAtCursor();
	}
}

void AKWPlayerController::OnAttackMoveReleased()
{
	if (IsGameplayInputBlocked())
	{
		CancelTargeting();
		return;
	}
	if (bTargetingActive && bTargetingAttackMove && bTargetingHoldRelease)
	{
		ConfirmTargetingAtCursor();
	}
}

void AKWPlayerController::OnStopMovement()
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	CancelTargeting();
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead())
	{
		return;
	}
	RequestStop();
}

void AKWPlayerController::ExecuteAttackMoveAtCursor()
{
	AKWHeroCharacter* H = GetHero();
	if (!H || H->IsDead() || bAutoPlayView)
	{
		return;
	}
	FVector Ground = FVector::ZeroVector;
	const bool bGround = GetCursorGround(Ground);
	float MX = 0.f, MY = 0.f;
	AKWUnitBase* Target = GetAimScreen(MX, MY) ? PickAttackTargetAtScreen(FVector2D(MX, MY)) : nullptr;
	if (!Target && bGround)
	{
		const FVector SearchOrigin = GetSettings().bAttackMoveOnCursor ? Ground : H->GetActorLocation();
		const float SearchRadius = GetSettings().bAttackMoveOnCursor ? KW_M(4.5f) : FMath::Max(H->GetAttackRangeCm() + H->GetUnitRadius() + KW_M(3.f), KW_M(7.f));
		Target = FindAttackTargetNear(SearchOrigin, SearchRadius);
	}
	// Fallback: if an enemy is already within the hero's attack range, lock onto it so tapping A always slight-stops and attacks cleanly.
	if (!Target)
	{
		Target = FindAttackTargetNear(H->GetActorLocation(), H->GetAttackRangeCm() + H->GetUnitRadius() + 140.f);
	}
	UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	if (Target)
	{
		RequestAttackTarget(Target, true);
		LastSentHeldMoveDest = FVector(BIG_NUMBER);
		SelectUnit(Target);
		if (Events)
		{
			Events->SpawnVfxLocal(TEXT("NS_AttackClick"), Target->GetActorLocation() - FVector(0, 0, Target->GetSimpleCollisionHalfHeight() - 5.f), FRotator::ZeroRotator, KWColors::Hex(TEXT("CF151A")), 1.f, Target->GetUnitRadius() * 1.6f);
		}
	}
	else if (bGround)
	{
		RequestAttackMoveTo(Ground, IsTargetHeroesOnlyActive());
		if (Events)
		{
			Events->SpawnVfxLocal(TEXT("NS_AttackClick"), Ground + FVector(0, 0, 3.f), FRotator::ZeroRotator, KWColors::Hex(TEXT("CF151A")), 1.f, 80.f);
		}
	}
}

void AKWPlayerController::CancelTargeting()
{
	bTargetingActive = false;
	bTargetingAttackMove = false;
	bTargetingHoldRelease = false;
	TargetingSlot = EKWSkillSlot::MAX;
	TargetingItemSlot = INDEX_NONE;
}

void AKWPlayerController::ConfirmTargetingAtCursor()
{
	if (!bTargetingActive)
	{
		return;
	}
	const bool bAtkMove = bTargetingAttackMove;
	const EKWSkillSlot Slot = TargetingSlot;
	const int32 ItemSlot = TargetingItemSlot;
	CancelTargeting();

	if (ItemSlot != INDEX_NONE)
	{
		FVector Ground = FVector::ZeroVector;
		const bool bHasGround = !bAutoPlayView && GetCursorGround(Ground);
		RequestUseItemSlotAt(ItemSlot, bHasGround, Ground);
		return;
	}

	if (bAtkMove)
	{
		ExecuteAttackMoveAtCursor();
		return;
	}

	if (Slot != EKWSkillSlot::MAX)
	{
		CastAtCursor(Slot);
	}
}

void AKWPlayerController::OnSkillKeyPressed(EKWSkillSlot Slot)
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (!H)
	{
		return;
	}
	// Ctrl + skill key = spend a skill point immediately without entering aim mode.
	if (KWSkillIndex(Slot) != INDEX_NONE && IsKeyHeld(EKeys::LeftControl, EKeys::RightControl))
	{
		CancelTargeting();
		RequestLevelUpSkill(Slot);
		return;
	}
	const FKWUserSettingsData& S = GetSettings();
	if (S.IsQuickCastForSlot(Slot))
	{
		if (S.bQuickCastWithIndicator)
		{
			BeginSkillTargeting(Slot, true);
		}
		else
		{
			CancelTargeting();
			CastAtCursor(Slot);
		}
	}
	else
	{
		BeginSkillTargeting(Slot, false);
	}
}

void AKWPlayerController::OnSkillKeyReleased(EKWSkillSlot Slot)
{
	if (IsGameplayInputBlocked())
	{
		CancelTargeting();
		return;
	}
	if (bTargetingActive && bTargetingHoldRelease && !bTargetingAttackMove && TargetingSlot == Slot)
	{
		ConfirmTargetingAtCursor();
	}
}

void AKWPlayerController::OnFlashPressed()
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	bSpaceDown = true;
	bSpaceHoldFollow = false;
	SpacePressTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
}

void AKWPlayerController::OnFlashReleased()
{
	if (bIsSpectator)
	{
		bSpaceDown = false;
		bSpaceHoldFollow = false;
		return;
	}
	const bool bWasDown = bSpaceDown;
	const bool bWasHolding = bSpaceHoldFollow;
	bSpaceDown = false;
	bSpaceHoldFollow = false;
	if (bWasHolding)
	{
		if (AKWCameraPawn* Cam = GetCameraPawn())
		{
			if (!bF1Down && HeldAllyCameraIndex == INDEX_NONE)
			{
				Cam->SetHoldFollow(false);
			}
		}
		return;
	}
	if (bWasDown && !IsGameplayInputBlocked() && !bAutoPlayView)
	{
		// Quick click/tap of Space triggers Flicker/Blink (Flash Step) immediately toward the cursor!
		CancelTargeting();
		CastAtCursor(EKWSkillSlot::FlashStep);
	}
}

void AKWPlayerController::OnSkillFPressed()
{
	if (IsGameplayInputBlocked() || bAutoPlayView || bIsSpectator)
	{
		return;
	}
	if (IsKeyHeld(EKeys::LeftAlt, EKeys::RightAlt))
	{
		CancelTargeting();
		CastAtCursor(EKWSkillSlot::LimitBurst);
	}
	else
	{
		OnSkillKeyPressed(EKWSkillSlot::F);
	}
}

void AKWPlayerController::OnItem(int32 Index)
{
	if (IsGameplayInputBlocked() || bIsSpectator)
	{
		return;
	}
	if (AKWHeroCharacter* H = GetHero())
	{
		if (UKWItemComponent* Items = H->GetItems())
		{
			const FKWItemDef* Def = UKWItemData::Find(Items->GetItemInSlot(Index));
			if (Def && Def->ActiveId == TEXT("blink") && Index >= 0 && Index < 6 && !GetSettings().bItemQuickCast[Index])
			{
				BeginItemTargeting(Index);
				return;
			}
			FVector Ground = FVector::ZeroVector;
			const bool bHasGround = !bAutoPlayView && GetCursorGround(Ground);
			RequestUseItemSlotAt(Index, bHasGround, Ground);
		}
	}
}

void AKWPlayerController::OnScoreGoal()
{
	if (IsGameplayInputBlocked() || bIsSpectator || bAutoPlayView)
	{
		return;
	}
	CancelTargeting();
	RequestStartScoreChannel();
}

void AKWPlayerController::OnToggleLock()
{
	if (IsGameplayInputBlocked())
	{
		return;
	}
	if (bIsSpectator)
	{
		if (IsSpectatorFollowing())
		{
			SpectateFreeCam();
		}
		else if (AKWHeroCharacter* Target = GetSpectatedHero())
		{
			SpectateHero(Target, true);
		}
		return;
	}
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		Cam->SetLocked(!Cam->IsLocked());
		// locking the camera on your hero also selects it (the HUD then shows its attack range)
		if (Cam->IsLocked())
		{
			if (AKWHeroCharacter* H = GetHero())
			{
				SelectUnit(H);
			}
		}
	}
}

void AKWPlayerController::OnCenterHeroPressed()
{
	if (IsGameplayInputBlocked())
	{
		return;
	}
	if (bIsSpectator)
	{
		// spectators: Space toggles follow / free cam in PlayerTick; only F1 centres the arena
		if (!IsInputKeyDown(EKeys::SpaceBar))
		{
			SpectateCenterArena();
		}
		return;
	}
	bF1Down = true;
	HeldAllyCameraIndex = INDEX_NONE;
	HeldAllyTarget.Reset();
	if (AKWHeroCharacter* H = GetHero())
	{
		SelectUnit(H);
		if (AKWCameraPawn* Cam = GetCameraPawn())
		{
			Cam->SetFollowTarget(H);
			Cam->SetHoldFollow(true);
			Cam->SetSoftFollow(true);
			Cam->CenterOnActor(H, !GetSettings().bEnableSmoothCamera);
		}
	}
}

void AKWPlayerController::OnCenterHeroReleased()
{
	bF1Down = false;
	if (!bIsSpectator)
	{
		for (int32 Idx = 0; Idx < 2; ++Idx)
		{
			if (bAllyKeyDown[Idx])
			{
				if (AKWHeroCharacter* Ally = GetAllyByIndex(Idx))
				{
					HeldAllyCameraIndex = Idx;
					HeldAllyTarget = Ally;
					SelectUnit(Ally);
					if (AKWCameraPawn* Cam = GetCameraPawn())
					{
						Cam->SetFollowTarget(Ally);
						Cam->SetHoldFollow(true);
						Cam->SetSoftFollow(false);
						Cam->CenterOnActor(Ally, !GetSettings().bEnableSmoothCamera);
					}
					return;
				}
			}
		}
	}
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		if (!bSpaceHoldFollow && HeldAllyCameraIndex == INDEX_NONE)
		{
			Cam->SetHoldFollow(false);
		}
	}
}

void AKWPlayerController::OnSelectAllyPressed(int32 AllyIndex)
{
	if (IsGameplayInputBlocked() || bIsSpectator || AllyIndex < 0 || AllyIndex >= 2)
	{
		return;
	}
	bAllyKeyDown[AllyIndex] = true;
	AKWHeroCharacter* Ally = GetAllyByIndex(AllyIndex);
	if (!IsValid(Ally))
	{
		return;
	}
	HeldAllyCameraIndex = AllyIndex;
	HeldAllyTarget = Ally;
	SelectUnit(Ally);
	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		Cam->SetFollowTarget(Ally);
		Cam->SetHoldFollow(true);
		Cam->SetSoftFollow(false);
		Cam->CenterOnActor(Ally, !GetSettings().bEnableSmoothCamera);
	}
}

void AKWPlayerController::OnSelectAllyReleased(int32 AllyIndex)
{
	if (AllyIndex < 0 || AllyIndex >= 2)
	{
		return;
	}
	bAllyKeyDown[AllyIndex] = false;
	if (HeldAllyCameraIndex != AllyIndex)
	{
		return;
	}
	HeldAllyCameraIndex = INDEX_NONE;
	HeldAllyTarget.Reset();

	if (!bIsSpectator)
	{
		const int32 OtherIdx = 1 - AllyIndex;
		if (bAllyKeyDown[OtherIdx])
		{
			if (AKWHeroCharacter* OtherAlly = GetAllyByIndex(OtherIdx))
			{
				HeldAllyCameraIndex = OtherIdx;
				HeldAllyTarget = OtherAlly;
				SelectUnit(OtherAlly);
				if (AKWCameraPawn* Cam = GetCameraPawn())
				{
					Cam->SetFollowTarget(OtherAlly);
					Cam->SetHoldFollow(true);
					Cam->SetSoftFollow(false);
					Cam->CenterOnActor(OtherAlly, !GetSettings().bEnableSmoothCamera);
				}
				return;
			}
		}
	}

	if (AKWCameraPawn* Cam = GetCameraPawn())
	{
		AKWHeroCharacter* H = GetHero();
		if (H)
		{
			Cam->SetFollowTarget(H);
		}
		if (bF1Down || bSpaceHoldFollow)
		{
			if (H)
			{
				SelectUnit(H);
				Cam->SetHoldFollow(true);
				Cam->CenterOnActor(H, !GetSettings().bEnableSmoothCamera);
			}
		}
		else
		{
			Cam->SetHoldFollow(false);
		}
	}
}

void AKWPlayerController::OnTargetHeroesOnlyPressed()
{
	if (IsGameplayInputBlocked())
	{
		return;
	}
	if (GetSettings().bTargetHeroesOnlyToggle)
	{
		bTargetHeroesOnlyToggled = !bTargetHeroesOnlyToggled;
		if (UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			Events->Toast(bTargetHeroesOnlyToggled
				? NSLOCTEXT("KW", "TargetHeroesOn", "Target Heroes Only: ON")
				: NSLOCTEXT("KW", "TargetHeroesOff", "Target Heroes Only: OFF"));
		}
	}
	else
	{
		bTargetHeroesOnlyHeld = true;
	}
}

void AKWPlayerController::OnTargetHeroesOnlyReleased()
{
	bTargetHeroesOnlyHeld = false;
}

void AKWPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	bHasPressPoint = false;	// the presses of this frame are handled
	UpdateMouseLockMode(false);
	AKWCameraPawn* Cam = GetCameraPawn();
	if (bIsSpectator && !bSpectatorCamInitialized && Cam)
	{
		ApplySpectatorCameraSetup();
	}
	if (!Cam || IsGameplayInputBlocked())
	{
		PanKeys = FVector2D::ZeroVector;
		if (bTargetingActive)
		{
			CancelTargeting();
		}
		if (bF1Down || bSpaceDown || bSpaceHoldFollow || bAllyKeyDown[0] || bAllyKeyDown[1] || HeldAllyCameraIndex != INDEX_NONE)
		{
			bF1Down = false;
			bSpaceDown = false;
			bSpaceHoldFollow = false;
			bAllyKeyDown[0] = false;
			bAllyKeyDown[1] = false;
			HeldAllyCameraIndex = INDEX_NONE;
			HeldAllyTarget.Reset();
			if (Cam)
			{
				if (AKWHeroCharacter* Me = GetHero())
				{
					Cam->SetFollowTarget(Me);
				}
				Cam->SetHoldFollow(false);
			}
		}
		return;
	}
	AKWHeroCharacter* H = GetHero();
	if (bTargetingActive && (!H || H->IsDead()))
	{
		CancelTargeting();
	}
	const float RealDt = FMath::Min(0.1f, DeltaTime / FMath::Max(0.01f, (float)GetActorTimeDilation()));
	if (!CamFollowMode.IsEmpty())
	{
		UpdateTestCameraFollow(RealDt);
	}

	const FKWUserSettingsData& S = GetSettings();

	// Spectator broadcast hotkeys: 1-9/0 jump & follow hero, Space toggles Follow/Free Cam, [ / ] cycle heroes, C centers arena.
	if (bIsSpectator)
	{
		static const FKey NumKeys[10] = {
			EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
			EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero
		};
		for (int32 I = 0; I < 10; ++I)
		{
			if (WasInputKeyJustPressed(NumKeys[I]))
			{
				SpectateHeroByIndex(I, true);
				break;
			}
		}
		if (WasInputKeyJustPressed(EKeys::SpaceBar))
		{
			if (IsSpectatorFollowing())
			{
				SpectateFreeCam();
			}
			else if (AKWHeroCharacter* Target = GetSpectatedHero())
			{
				SpectateHero(Target, true);
			}
		}
		if (WasInputKeyJustPressed(EKeys::LeftBracket))
		{
			SpectateCycleHero(-1);
		}
		if (WasInputKeyJustPressed(EKeys::RightBracket))
		{
			SpectateCycleHero(1);
		}
		if (WasInputKeyJustPressed(EKeys::C))
		{
			SpectateCenterArena();
		}
	}

	// Holding Space (> SpaceHoldThreshold) selects & follows the hero continuously without triggering Flicker/Blink.
	if (!bIsSpectator && !bAutoPlayView && H && !H->IsDead() && H->IsOnJumpPad() && !H->IsJumpingFromPad())
	{
		if (WasInputKeyJustPressed(EKeys::J))
		{
			int32 LaneIdx = 1; // Default to Center Jungle
			const AKWGameState* GS = GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr;
			const AKWArenaDirector* Dir = GS ? GS->GetArenaDirector() : nullptr;
			FVector CursorPos;
			if (Dir && GetCursorGround(CursorPos))
			{
				TArray<FKWJumpPadTarget> Targets;
				if (Dir->GetJumpPadTargetsForTeam(H->GetTeam(), Targets) && Targets.Num() > 0)
				{
					float BestDistSq = BIG_NUMBER;
					for (int32 i = 0; i < Targets.Num(); ++i)
					{
						const float DistSq = FVector::DistSquared2D(CursorPos, Targets[i].Location);
						if (DistSq < BestDistSq)
						{
							BestDistSq = DistSq;
							LaneIdx = i;
						}
					}
				}
			}
			RequestLaunchJumpPad(LaneIdx);
		}
	}
	if (!bIsSpectator && bSpaceDown && !bSpaceHoldFollow && GetWorld())
	{
		if (GetWorld()->GetRealTimeSeconds() - SpacePressTime >= SpaceHoldThreshold)
		{
			bSpaceHoldFollow = true;
			HeldAllyCameraIndex = INDEX_NONE;
			HeldAllyTarget.Reset();
			CancelTargeting();
			if (H)
			{
				SelectUnit(H);
				Cam->SetFollowTarget(H);
				Cam->SetHoldFollow(true);
				Cam->CenterOnActor(H, !S.bEnableSmoothCamera);
			}
		}
	}
	if (!bIsSpectator && HeldAllyCameraIndex != INDEX_NONE)
	{
		AKWHeroCharacter* Ally = HeldAllyTarget.IsValid() ? HeldAllyTarget.Get() : GetAllyByIndex(HeldAllyCameraIndex);
		if (IsValid(Ally))
		{
			HeldAllyTarget = Ally;
			SelectUnit(Ally);
			Cam->SetFollowTarget(Ally);
			Cam->SetHoldFollow(true);
		}
		else
		{
			HeldAllyCameraIndex = INDEX_NONE;
			HeldAllyTarget.Reset();
			if (H)
			{
				Cam->SetFollowTarget(H);
			}
			if (!bF1Down && !bSpaceHoldFollow)
			{
				Cam->SetHoldFollow(false);
			}
		}
	}
	else if ((bF1Down || bSpaceHoldFollow) && H)
	{
		SelectUnit(H);
		Cam->SetFollowTarget(H);
		Cam->SetHoldFollow(true);
	}
	const bool bCamHoldFollow = bF1Down || bSpaceHoldFollow || (!bIsSpectator && HeldAllyCameraIndex != INDEX_NONE);

	const float Zoom = Cam->GetZoom();
	const float BaseCm = (24.f + Zoom * 0.96f) * 100.f;
	const float MouseScale = S.MouseCameraSpeed <= 0 ? 0.f : (0.20f + (S.MouseCameraSpeed / 100.f) * 1.10f);
	const float KeyScale = S.KeyboardCameraSpeed <= 0 ? 0.f : (0.20f + (S.KeyboardCameraSpeed / 100.f) * 1.10f);
	const float MouseSpeedCm = BaseCm * MouseScale;
	const float KeySpeedCm = BaseCm * KeyScale;

	// Arrow keys (plus WASD free-cam pan for Spectators)
	FVector2D EffectivePan = PanKeys;
	if (bIsSpectator)
	{
		if (IsInputKeyDown(EKeys::D)) EffectivePan.X += 1.f;
		if (IsInputKeyDown(EKeys::A)) EffectivePan.X -= 1.f;
		if (IsInputKeyDown(EKeys::W)) EffectivePan.Y += 1.f;
		if (IsInputKeyDown(EKeys::S)) EffectivePan.Y -= 1.f;
		if (EffectivePan.SizeSquared() > 1.f) EffectivePan.Normalize();
	}
	if (!EffectivePan.IsNearlyZero() && KeySpeedCm > 0.f && !bCamHoldFollow)
	{
		Cam->AddPan(FVector2D(EffectivePan.X, -EffectivePan.Y) * KeySpeedCm * RealDt);
	}
	// MMB drag (Options -> Game -> Mouse button drag scroll)
	if (bMmbDown && S.bMouseDragScroll && !bCamHoldFollow)
	{
		float DX = 0.f, DY = 0.f;
		GetInputMouseDelta(DX, DY);
		const float DragScale = Zoom * 0.0024f * 100.f * 10.f * FMath::Max(0.35f, MouseScale);
		Cam->AddPan(FVector2D(-DX, DY) * DragScale);
	}
	// Dota 2 viewport-border edge pan (works smoothly in both windowed and fullscreen when foreground)
	const AKWHUD* Hud = Cast<AKWHUD>(GetHUD());
	const bool bHudBusy = Hud && (Hud->IsMinimapDragging() || Hud->IsOptionsOpen() || Hud->IsPauseMenuOpen() || Hud->IsInMainMenu() || Hud->IsEndScreenVisible() || Hud->IsMatchChatOpen());
#if PLATFORM_WASM
	const bool bPointerInViewport = KWBrowserViewportPrivate::IsBrowserPointerInside();
#else
	const bool bPointerInViewport = true;
#endif
	if (bEdgePanEnabled && S.bEdgePanEnabled && MouseSpeedCm > 0.f && !bMmbDown && !bCamHoldFollow && !bHudBusy && bPointerInViewport)
	{
		ULocalPlayer* LP = GetLocalPlayer();
		UGameViewportClient* GVC = LP ? LP->ViewportClient : nullptr;
		FViewport* VP = GVC ? GVC->Viewport : nullptr;
		const bool bAppActive = FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive();
		if (VP && bAppActive && (VP->HasFocus() || VP->IsForegroundWindow()))
		{
			const FIntPoint Size = VP->GetSizeXY();
			float MX = -1.f, MY = -1.f;
			bool bHasMouse = GetMousePosition(MX, MY);
			if (!bHasMouse && GVC)
			{
				if (TSharedPtr<SViewport> VWidget = GVC->GetGameViewportWidget())
				{
					const FGeometry& Geo = VWidget->GetCachedGeometry();
					const FVector2D LocalSz = Geo.GetLocalSize();
					if (LocalSz.X > 1.0 && LocalSz.Y > 1.0)
					{
						const FVector2D LocalPos = Geo.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
						MX = (float)(LocalPos.X / LocalSz.X * Size.X);
						MY = (float)(LocalPos.Y / LocalSz.Y * Size.Y);
						bHasMouse = true;
					}
				}
			}
			if (bHasMouse && Size.X > 64 && Size.Y > 64 && MX >= -2.f && MY >= -2.f && MX <= Size.X + 2.f && MY <= Size.Y + 2.f)
			{
				const float Edge = FMath::Clamp(FMath::Min((float)Size.X, (float)Size.Y) * 0.028f, 18.f, 36.f);
				FVector2D Dir = FVector2D::ZeroVector;
				if (MX <= Edge) Dir.X -= 1.f;
				if (MX >= Size.X - Edge) Dir.X += 1.f;
				if (MY <= Edge) Dir.Y -= 1.f;
				if (MY >= Size.Y - Edge) Dir.Y += 1.f;
				if (!Dir.IsNearlyZero())
				{
					Cam->AddPan(Dir.GetSafeNormal() * MouseSpeedCm * RealDt);
				}
			}
		}
	}
}

#if !UE_BUILD_SHIPPING
void AKWPlayerController::TestCursor()
{
	const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this);
	const ULocalPlayer* LP = GetLocalPlayer();
	FSceneViewProjectionData View;
	int32 VX = 0, VY = 0;
	GetViewportSize(VX, VY);
	if (!Events || !LP || !LP->ViewportClient || !LP->GetProjectionData(LP->ViewportClient->Viewport, View) || !FSlateApplication::IsInitialized())
	{
		return;
	}
	const FMatrix ViewProj = View.ComputeViewProjectionMatrix();
	const FIntRect Rect = View.GetConstrainedViewRect();
	double MaxError = 0.0, OldMs = 0.0;
	int32 Units = 0, Differ = 0, Hits = 0;
	for (const AKWUnitBase* U : Events->GetUnits())
	{
		FVector2D A, B;
		if (!U) continue;
		++Units;
		const bool bA = ProjectWorldLocationToScreen(U->GetActorLocation(), A, true);
		const bool bB = FSceneView::ProjectWorldToScreen(U->GetActorLocation(), Rect, ViewProj, B);
		Differ += bA != bB;
		if (bA && bB) MaxError = FMath::Max(MaxError, FVector2D::Distance(A, B - FVector2D(Rect.Min)));
	}
	double T0 = FPlatformTime::Seconds();
	for (int32 N = 0; N < 100; ++N)
	{
		for (const AKWUnitBase* U : Events->GetUnits())
		{
			FVector2D A;
			if (U && U->IsTargetable()) for (int32 P = 0; P < 4; ++P) ProjectWorldLocationToScreen(U->GetActorLocation(), A, true);
		}
	}
	OldMs = (FPlatformTime::Seconds() - T0) * 10.0;
	T0 = FPlatformTime::Seconds();
	for (int32 N = 0; N < 100; ++N) Hits += PickAttackTargetAtScreen(FVector2D(VX * (N % 10) / 10.0, VY * (N / 10) / 10.0), ClickPadPx, false) != nullptr;
	UE_LOG(LogKachiWars, Display, TEXT("KWCursorTest: %d units, projection error %.4f px, %d differ; hover pick %.3f ms (projections alone took %.3f ms before), %d hits"),
		Units, MaxError, Differ, (FPlatformTime::Seconds() - T0) * 10.0, OldMs, Hits);

	// press the right button at A, flick to B before the next frame, release there: the hero must be sent to A
	TSharedPtr<SViewport> Widget = LP->ViewportClient->GetGameViewportWidget();
	AKWHeroCharacter* H = GetHero();
	if (!Widget || !H) return;
	const FGeometry Geo = Widget->GetCachedGeometry();
	const FVector2D A = Geo.LocalToAbsolute(Geo.GetLocalSize() * FVector2D(0.62, 0.42)), B = Geo.LocalToAbsolute(Geo.GetLocalSize() * FVector2D(0.38, 0.6));
	auto Ground = [this, VX, VY](double X, double Y)
	{
		TGuardValue<bool> Has(bHasPressPoint, true);
		TGuardValue<FVector2D> At(PressPoint, FVector2D(VX * X, VY * Y));
		FVector Out = FVector::ZeroVector;
		GetCursorGround(Out);
		return Out;
	};
	const FVector WantA = Ground(0.62, 0.42), WantB = Ground(0.38, 0.6);
	FSlateApplication& Slate = FSlateApplication::Get();
	auto Event = [&Slate](const FVector2D& At, const FVector2D& Last, const FKey& Key, const TSet<FKey>& Down)
	{
		return FPointerEvent(Slate.GetUserIndexForMouse(), FSlateApplication::CursorPointerIndex, At, Last, Down, Key, 0.f, FModifierKeysState());
	};
	const TSet<FKey> Down = { EKeys::RightMouseButton }, Up;
	LastSentHeldMoveDest = FVector(BIG_NUMBER);
	Widget->OnMouseMove(Geo, Event(A, A, EKeys::Invalid, Up));
	Widget->OnMouseButtonDown(Geo, Event(A, A, EKeys::RightMouseButton, Down));
	Widget->OnMouseMove(Geo, Event(B, A, EKeys::Invalid, Down));
	Widget->OnMouseButtonUp(Geo, Event(B, B, EKeys::RightMouseButton, Up));
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WantA, WantB]()
	{
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WantA, WantB]()
		{
			const double Off = FVector::Dist2D(LastSentHeldMoveDest, WantA);
			UE_LOG(LogKachiWars, Display, TEXT("KWCursorTest: click then flick: sent %.0f cm from the click, %.0f cm from where the mouse went: %s"),
				Off, FVector::Dist2D(LastSentHeldMoveDest, WantB), Off < 15.0 ? TEXT("ok") : TEXT("WRONG"));
		}));
	}));
}

static FAutoConsoleCommandWithWorld GKWTestCursor(TEXT("kw.TestCursor"), TEXT("Checks cursor picking, its cost and click aiming; see the log."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (AKWPlayerController* PC = World ? Cast<AKWPlayerController>(World->GetFirstPlayerController()) : nullptr)
		{
			PC->TestCursor();
		}
	}));
#endif

void AKWPlayerController::UpdateTestCameraFollow(float RealDt)
{
	CamFollowTimer -= RealDt;
	AKWCameraPawn* Cam = GetCameraPawn();
	const AKWGameMode* GM = GetWorld()->GetAuthGameMode<AKWGameMode>();
	AKWArenaDirector* Dir = GM ? GM->GetArenaDirector() : nullptr;
	if (CamFollowTimer > 0.f || !Cam || !Dir)
	{
		return;
	}
	CamFollowTimer = 0.5f;
	AActor* Follow = nullptr;
	if (CamFollowMode.Equals(TEXT("boss"), ESearchCase::IgnoreCase))
	{
		Follow = Dir->GetBoss(); // the boss (fighting or idle in its pit)
	}
	else if (CamFollowMode.Equals(TEXT("camp"), ESearchCase::IgnoreCase))
	{
		// A creep that is fighting a hero right now (keep the current one while it lives).
		AKWNeutralUnit* Cur = Cast<AKWNeutralUnit>(Cam->GetFollowTarget());
		if (Cur && !Cur->IsDead() && !Cur->IsBoss() && Cur->GetAggroTarget())
		{
			Follow = Cur;
		}
		else
		{
			for (const FKWCampState& C : Dir->GetCamps())
			{
				for (const TWeakObjectPtr<AKWNeutralUnit>& U : C.Units)
				{
					if (U.IsValid() && !U->IsDead() && U->GetAggroTarget())
					{
						Follow = U.Get();
						break;
					}
				}
				if (Follow) break;
			}
		}
	}
	else if (CamFollowMode.Equals(TEXT("rune"), ESearchCase::IgnoreCase))
	{
		const TArray<AKWPowerRune*> Runes = Dir->GetActiveRunes();
		if (Runes.Num() > 0)
		{
			Follow = Runes[0];
		}
		else if (const UKWEventsSubsystem* Events = UKWEventsSubsystem::Get(this))
		{
			for (AKWUnitBase* U : Events->GetUnits())
			{
				const AKWHeroCharacter* H = Cast<AKWHeroCharacter>(U);
				if (H && !H->IsDead() && (H->GetHasteRemaining() > 0.f || H->GetDoubleDamageRemaining() > 0.f))
				{
					Follow = U;
					break;
				}
			}
		}
	}
	Cam->SetFollowTarget(Follow ? Follow : static_cast<AActor*>(Hero.Get()));
	Cam->SetLocked(true);
}
