#include "UI/KWHUD.h"

#include "UI/KWHudDraw.h"
#include "UI/SKWHudWidget.h"
#include "KWPublicApi.h"
#include "Moba/KWOnlineSubsystem.h"
#include "Moba/KWArenaLauncher.h"
#include "KWGoalZone.h"
#include "KWSecretShopVolume.h"
#include "Moba/Equipment/KWClassEquipmentTypes.h"

#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#if !UE_SERVER
#include "HAL/PlatformApplicationMisc.h"
#endif
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Containers/Ticker.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"
#include "SceneView.h"
#include "UnrealClient.h"
#include "Widgets/SWeakWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogKWHud, Log, All);

using namespace KWUI;

static const TCHAR* GPortraitNames[] = { TEXT("Normal"), TEXT("Angry"), TEXT("Happy"), TEXT("Laughing"), TEXT("PlayfulWink"),
	TEXT("Smiling"), TEXT("SmugGrin"), TEXT("StinkEye"), TEXT("Surprise") };

namespace
{
	int32 KWMapIndexFromLevelName(const FString& CurLvl)
	{
		if (CurLvl.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase)) { return 1; }
		if (CurLvl.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase)) { return 2; }
		if (CurLvl.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase)) { return 3; }
		return 0;
	}

	FName KWMapPathForIndex(int32 MapIndex)
	{
		switch (MapIndex)
		{
		case 1:  return FName(TEXT("/Game/KachiWars/Maps/L_Arena_3Lane"));
		case 2:  return FName(TEXT("/Game/KachiWars/Maps/L_Arena_Skybridge"));
		case 3:  return FName(TEXT("/Game/KachiWars/Maps/L_Arena_Tropical"));
		default: return FName(TEXT("/Game/KachiWars/Maps/L_Arena"));
		}
	}

	const TCHAR* KWMapTagForIndex(int32 MapIndex)
	{
		switch (MapIndex)
		{
		case 1:  return TEXT("3Lane");
		case 2:  return TEXT("Skybridge");
		case 3:  return TEXT("Tropical");
		default: return TEXT("Classic");
		}
	}

	const TCHAR* KWMapFriendlyForIndex(int32 MapIndex)
	{
		switch (MapIndex)
		{
		case 1:  return TEXT("3-Lane");
		case 2:  return TEXT("Skybridge");
		case 3:  return TEXT("Tropical Unite");
		default: return TEXT("Classic");
		}
	}

	const TCHAR* KWOnlineMapShortForIndex(int32 MapIndex)
	{
		switch (MapIndex)
		{
		case 1:  return TEXT("L_Arena_3Lane");
		case 2:  return TEXT("L_Arena_Skybridge");
		case 3:  return TEXT("L_Arena_Tropical");
		default: return TEXT("L_Arena");
		}
	}
}

AKWHUD::AKWHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void AKWHUD::BeginPlay()
{
	Super::BeginPlay();

	// Skip all client HUD texture loads, menu notifications, Slate widget creation, and PreMatch loading ticks on headless dedicated hosts
	if (IsRunningDedicatedServer() || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer")))
	{
		SetActorTickEnabled(false);
		return;
	}

	Popups.SetNum(96);
	Feed.Reserve(20);
	MatchChatLines.Reserve(40);
	BannerQueue.Reserve(8);
	ShopRowRects.Reserve(32);
	ShopRowIds.Reserve(32);
	ShopTabRects.Reserve(11);
	for (int32 I = 0; I < 3; ++I) { JumpPadBtnRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector); }
	BuildGuideRowRects.Reserve(12);
	BuildGuideRowIds.Reserve(12);

	FString Show;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWUIShow="), Show))
	{
		Show = Show.ToLower();
		bMenuForced = Show.Contains(TEXT("menu"));
		if (Show.Contains(TEXT("menu_lan")) || Show.Contains(TEXT("lan")))
		{
			bMenuForced = true;
			MenuModeTab = 1;
		}
		else if (Show.Contains(TEXT("menu_online")))
		{
			bMenuForced = true;
			MenuModeTab = 2;
		}
		else if (Show.Contains(TEXT("map_tropical")))
		{
			bMenuForced = true;
			MenuModeTab = 0;
			bForceMenuMapTropical = true;
			MenuMapIndex = MenuMapTropical;
		}
		else if (Show.Contains(TEXT("map_arena")))
		{
			// Solo tab with the KACHI ARENA map selected (screenshot QA)
			bMenuForced = true;
			MenuModeTab = 0;
			bForceMenuMapArena = true;
			MenuMapIndex = MenuMapKachiArena;
		}
		else if (Show.Contains(TEXT("menu_arena")))
		{
			bMenuForced = true;
			MenuModeTab = 0;
			bForceMenuMapArena = true;
			MenuMapIndex = MenuMapKachiArena;
		}
		bRoomLobbyForced = Show.Contains(TEXT("room_lobby"));
		bHeroSelectForced = Show.Contains(TEXT("hero_select"));
		bPauseForced = Show.Contains(TEXT("pause"));
		bScoreboardForced = Show.Contains(TEXT("scoreboard"));
		bShopOpen = Show.Contains(TEXT("shop"));
		if (Show.Contains(TEXT("shop_all")) || Show.Contains(TEXT("shop_secret"))) { bShopOpen = true; ShopTab = 0; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_foryou"))) { bShopOpen = true; ShopTab = 1; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_core"))) { bShopOpen = true; ShopTab = 2; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_tank"))) { bShopOpen = true; ShopTab = 3; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_fighter")) || Show.Contains(TEXT("shop_str"))) { bShopOpen = true; ShopTab = 4; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_mage")) || Show.Contains(TEXT("shop_int"))) { bShopOpen = true; ShopTab = 5; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_marksman")) || Show.Contains(TEXT("shop_agi"))) { bShopOpen = true; ShopTab = 6; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_assassin"))) { bShopOpen = true; ShopTab = 7; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_sup")) || Show.Contains(TEXT("shop_support"))) { bShopOpen = true; ShopTab = 8; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_t1")) || Show.Contains(TEXT("shop_t2")) || Show.Contains(TEXT("shop_t3"))) { bShopOpen = true; ShopTab = 9; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_t4")) || Show.Contains(TEXT("shop_t5")) || Show.Contains(TEXT("shop_t6")) || Show.Contains(TEXT("shop_fusions"))
			|| Show.Contains(TEXT("shop_upgrades")) || Show.Contains(TEXT("shop_builds"))) { bShopOpen = true; ShopTab = 9; bShopTabAutoPicked = true; }
		else if (Show.Contains(TEXT("shop_use")) || Show.Contains(TEXT("shop_cons"))) { bShopOpen = true; ShopTab = 10; bShopTabAutoPicked = true; }
		if (Show.Contains(TEXT("nobuildguide"))) { bBuildGuideOpen = false; }
		else if (Show.Contains(TEXT("buildguide"))) { bBuildGuideOpen = true; }
		bEndForced = Show.Contains(TEXT("end"));
		bDeathForced = Show.Contains(TEXT("dead"));
		bBossBarForced = Show.Contains(TEXT("boss"));
		bMatchChatForced = Show.Contains(TEXT("chat"));
		if (Show.Contains(TEXT("options_game"))) { bOptionsForced = true; OptionsTab = 4; }
		else if (Show.Contains(TEXT("options_video"))) { bOptionsForced = true; OptionsTab = 1; }
		else if (Show.Contains(TEXT("options_sound"))) { bOptionsForced = true; OptionsTab = 2; }
		else if (Show.Contains(TEXT("options_interface"))) { bOptionsForced = true; OptionsTab = 3; }
		else if (Show.Contains(TEXT("options"))) { bOptionsForced = true; OptionsTab = 0; }
		if (Show.Contains(TEXT("aim_flash"))) ForcedAimSlot = EKWSkillSlot::FlashStep;
		else if (Show.Contains(TEXT("aim_r"))) ForcedAimSlot = EKWSkillSlot::R;
		else if (Show.Contains(TEXT("aim_w"))) ForcedAimSlot = EKWSkillSlot::W;
		else if (Show.Contains(TEXT("aim_e"))) ForcedAimSlot = EKWSkillSlot::E;
		else if (Show.Contains(TEXT("aim_d"))) ForcedAimSlot = EKWSkillSlot::D;
		else if (Show.Contains(TEXT("aim_f"))) ForcedAimSlot = EKWSkillSlot::F;
		else if (Show.Contains(TEXT("aim_a"))) ForcedAimSlot = EKWSkillSlot::Basic;
		else if (Show.Contains(TEXT("aim"))) ForcedAimSlot = EKWSkillSlot::Q;
	}
	bHideAll = FParse::Param(FCommandLine::Get(), TEXT("KWUINoHud"));

	LoadTextures();
	BindEvents();
	OptionsDraft = GetSettingsData();
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
	{
		Lan->NotifyEnteredMainMenu();
		if (!Lan->LastJoinAddress.IsEmpty())
		{
			LanIpInput = Lan->LastJoinAddress;
		}
		MenuLanPreferredTeam = Lan->PendingPreferredTeam;
		if (Lan->bReturnToLanTab)
		{
			MenuModeTab = 1;
			Lan->bReturnToLanTab = false;
		}
	}
	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		OnlineServerInput = Online->GetServerApiUrl();
		if (Online->bReturnToOnlineTab)
		{
			MenuModeTab = 2;
			Online->bReturnToOnlineTab = false;
		}
		if (IsInMainMenu())
		{
			Online->NotifyEnteredMainMenu();
			bOnlineMenuNotified = true;
		}
	}

	if (GEngine && GEngine->GameViewport && GetWorld() && GetWorld()->IsGameWorld())
	{
		HudWidget = SNew(SKWHudWidget, this);
		HudWidgetContainer = SNew(SWeakWidget).PossiblyNullContent(HudWidget);
		GEngine->GameViewport->AddViewportWidgetContent(HudWidgetContainer.ToSharedRef(), 5);
	}
	UE_LOG(LogKWHud, Display, TEXT("KWHUD: ready (portraits=%d, skillIcons=%d, heroSkillIcons=%d, itemIcons=%d, widget=%s, show='%s')"), PortraitBrushes.Num(), SkillIconBrushes.Num(), HeroSkillIconBrushes.Num(), ItemIconBrushes.Num(), HudWidget.IsValid() ? TEXT("yes") : TEXT("no"), *Show);
}

void AKWHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bLanDiscoveryActive)
	{
		if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			Lan->StopDiscovery();
		}
		bLanDiscoveryActive = false;
	}
	if (HudWidgetContainer.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(HudWidgetContainer.ToSharedRef());
	}
	HudWidgetContainer.Reset();
	HudWidget.Reset();
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		Ev->OnDamage.RemoveAll(this);
		Ev->OnHeroKilled.RemoveAll(this);
		Ev->OnAnnouncement.RemoveAll(this);
		Ev->OnToast.RemoveAll(this);
		Ev->OnMatchEnd.RemoveAll(this);
		Ev->OnHeroLevelUp.RemoveAll(this);
		Ev->OnHeroDied.RemoveAll(this);
		Ev->OnMatchChat.RemoveAll(this);
		Ev->OnUniteScore.RemoveAll(this);
		Ev->OnGoalBroken.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AKWHUD::LoadTextures()
{
	for (const TCHAR* Name : GPortraitNames)
	{
		const FString Path = FString::Printf(TEXT("/Game/KachiWars/UI/Portraits/T_Kachi_%s.T_Kachi_%s"), Name, Name);
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Tex)
		{
			UE_LOG(LogKWHud, Warning, TEXT("KWHUD: missing portrait %s"), *Path);
			continue;
		}
		PortraitTextures.Add(Tex);
		FSlateBrush B;
		B.SetResourceObject(Tex);
		B.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
		B.DrawAs = ESlateBrushDrawType::Image;
		PortraitBrushes.Add(FName(Name), B);
	}
	// Load 3D-model bust portraits of all classes (showing real head armor, eye shades/visors, halos, horns, pauldrons)
	for (const FKWHeroClassDef& Class : UKWHeroData::GetClasses())
	{
		const FString AssetName = FString::Printf(TEXT("T_Portrait_%s"), *Class.Id.ToString());
		const FString Path = FString::Printf(TEXT("/Game/KachiWars/UI/Portraits/%s.%s"), *AssetName, *AssetName);
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Tex)
		{
			continue;
		}
		ClassPortraitTextures.Add(Tex);
		FSlateBrush B;
		B.SetResourceObject(Tex);
		B.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
		B.DrawAs = ESlateBrushDrawType::Image;
		ClassPortraitBrushes.Add(Class.Id, B);
	}
	{
		const struct { EKWSkillSlot Slot; const TCHAR* Name; } Icons[] = {
			{ EKWSkillSlot::Basic, TEXT("BasicAttack") }, { EKWSkillSlot::Q, TEXT("Q_FastestFist") }, { EKWSkillSlot::W, TEXT("W_WindCyclone") },
			{ EKWSkillSlot::E, TEXT("E_OneHandSmash") }, { EKWSkillSlot::D, TEXT("D_PowerEnhancement") }, { EKWSkillSlot::R, TEXT("R_MeteorStrike") },
			{ EKWSkillSlot::F, TEXT("F_SupercyanAura") }, { EKWSkillSlot::FlashStep, TEXT("FlashStep") }, { EKWSkillSlot::Guard, TEXT("Parry") },
			{ EKWSkillSlot::Recall, TEXT("Recall") }, { EKWSkillSlot::LimitBurst, TEXT("LimitBurst") } };
		for (const auto& It : Icons)
		{
			const FString Path = FString::Printf(TEXT("/Game/KachiWars/UI/SkillIcons/Kachi/T_Icon_Kachi_%s.T_Icon_Kachi_%s"), It.Name, It.Name);
			UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Tex)
			{
				UE_LOG(LogKWHud, Warning, TEXT("KWHUD: missing skill icon %s (falling back to vector glyph)"), *Path);
				continue;
			}
			SkillIconTextures.Add(Tex);
			FSlateBrush B;
			B.SetResourceObject(Tex);
			B.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
			B.DrawAs = ESlateBrushDrawType::Image;
			SkillIconBrushes.Add((uint8)It.Slot, B);
		}
	}
	// Load the per-hero active skill icons (/Game/KachiWars/UI/SkillIcons/HeroSkills/T_Skill_<classId>_<slot>)
	{
		static const TCHAR* GHeroSkillSlots[6] = { TEXT("q"), TEXT("w"), TEXT("e"), TEXT("d"), TEXT("r"), TEXT("f") };
		for (const FKWHeroClassDef& Class : UKWHeroData::GetClasses())
		{
			for (const TCHAR* SlotLetter : GHeroSkillSlots)
			{
				const FString AssetName = FString::Printf(TEXT("T_Skill_%s_%s"), *Class.Id.ToString(), SlotLetter);
				const FString Path = FString::Printf(TEXT("/Game/KachiWars/UI/SkillIcons/HeroSkills/%s.%s"), *AssetName, *AssetName);
				UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Tex)
				{
					continue;
				}
				HeroSkillIconTextures.Add(Tex);
				FSlateBrush B;
				B.SetResourceObject(Tex);
				B.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
				B.DrawAs = ESlateBrushDrawType::Image;
				HeroSkillIconBrushes.Add(FName(*FString::Printf(TEXT("%s_%s"), *Class.Id.ToString(), SlotLetter)), B);
			}
		}
	}
	// Load generated artistic item icons (/Game/KachiWars/UI/ItemIcons/T_Item_<id>)
	for (const FKWItemDef& Def : UKWItemData::GetItems())
	{
		const FString AssetName = FString::Printf(TEXT("T_Item_%s"), *Def.Id.ToString());
		const FString Path = FString::Printf(TEXT("/Game/KachiWars/UI/ItemIcons/%s.%s"), *AssetName, *AssetName);
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Tex)
		{
			continue;
		}
		ItemIconTextures.Add(Tex);
		FSlateBrush B;
		B.SetResourceObject(Tex);
		B.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
		B.DrawAs = ESlateBrushDrawType::Image;
		ItemIconBrushes.Add(Def.Id, B);
	}
	BrandMark = LoadObject<UTexture2D>(nullptr, TEXT("/Game/KachiWars/UI/Brand/T_UI_PCW_Mark.T_UI_PCW_Mark"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (BrandMark)
	{
		BrandBrush.SetResourceObject(BrandMark);
		BrandBrush.ImageSize = FVector2D(BrandMark->GetSizeX(), BrandMark->GetSizeY());
		BrandBrush.DrawAs = ESlateBrushDrawType::Image;
	}
	BrandLogo = LoadObject<UTexture2D>(nullptr, TEXT("/Game/KachiWars/UI/Brand/T_UI_PCW_Logo.T_UI_PCW_Logo"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (BrandLogo)
	{
		BrandLogoBrush.SetResourceObject(BrandLogo);
		BrandLogoBrush.ImageSize = FVector2D(BrandLogo->GetSizeX(), BrandLogo->GetSizeY());
		BrandLogoBrush.DrawAs = ESlateBrushDrawType::Image;
	}
	GearTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/KachiWars/Characters/Kachi/Gear/DT_KachiClassGear.DT_KachiClassGear"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void AKWHUD::BindEvents()
{
	UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this);
	if (!Ev)
	{
		UE_LOG(LogKWHud, Warning, TEXT("KWHUD: no UKWEventsSubsystem in this world"));
		return;
	}
	Ev->OnDamage.AddUniqueDynamic(this, &AKWHUD::HandleDamage);
	Ev->OnHeroKilled.AddUniqueDynamic(this, &AKWHUD::HandleHeroKilled);
	Ev->OnAnnouncement.AddUniqueDynamic(this, &AKWHUD::HandleAnnouncement);
	Ev->OnToast.AddUniqueDynamic(this, &AKWHUD::HandleToast);
	Ev->OnMatchEnd.AddUniqueDynamic(this, &AKWHUD::HandleMatchEnd);
	Ev->OnHeroLevelUp.AddUniqueDynamic(this, &AKWHUD::HandleLevelUp);
	Ev->OnHeroDied.AddUniqueDynamic(this, &AKWHUD::HandleHeroDied);
	Ev->OnMatchChat.AddUniqueDynamic(this, &AKWHUD::HandleMatchChat);
	Ev->OnUniteScore.AddUniqueDynamic(this, &AKWHUD::HandleUniteScore);
	Ev->OnGoalBroken.AddUniqueDynamic(this, &AKWHUD::HandleGoalBroken);
}

double AKWHUD::Now() const
{
	return FPlatformTime::Seconds();
}

void AKWHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsRunningDedicatedServer() || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("KWDedicatedServer")))
	{
		return;
	}
	if (!bMenuSynced)
	{
		if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
		{
			MenuSelectedClass = GM->GetSelectedPlayerClass();
			FString ForcedMenuCls;
			if (FParse::Value(FCommandLine::Get(), TEXT("KWMenuClass="), ForcedMenuCls) && !ForcedMenuCls.IsEmpty())
			{
				const FName ForcedId = UKWHeroData::GetClassDef(FName(*ForcedMenuCls.TrimStartAndEnd().ToLower())).Id;
				if (!ForcedId.IsNone())
				{
					MenuSelectedClass = ForcedId;
					GM->SetMenuPreviewClass(MenuSelectedClass);
				}
			}
			MenuKillLimit = GM->KillLimit;
			MenuTeamSize = GM->TeamSize;
			MenuAiDifficulty = GM->GetAiDifficulty();
			MenuFillBots = GM->GetFillWithBots();
			const FString CurLvl = UGameplayStatics::GetCurrentLevelName(this, true);
			MenuMapIndex = KWMapIndexFromLevelName(CurLvl);
			if (bForceMenuMapArena)
			{
				MenuMapIndex = MenuMapKachiArena;
			}
			else if (bForceMenuMapTropical)
			{
				MenuMapIndex = MenuMapTropical;
			}
			bMenuSynced = true;
		}
	}
	APlayerController* PC = GetOwningPlayerController();
	const bool bMainMenu = IsInMainMenu();
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
	{
		const bool bWantDiscovery = bMainMenu && MenuModeTab == 1 && !Lan->bIsConnecting;
		if (bWantDiscovery)
		{
			if (!bLanDiscoveryActive)
			{
				Lan->StartDiscovery();
				bLanDiscoveryActive = true;
			}
			Lan->PollDiscovery();
		}
		else if (bLanDiscoveryActive)
		{
			Lan->StopDiscovery();
			bLanDiscoveryActive = false;
			bLanIpFocused = false;
		}
	}
	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		if (bMainMenu)
		{
			if (!bOnlineMenuNotified)
			{
				Online->NotifyEnteredMainMenu();
				if (OnlineServerInput.IsEmpty())
				{
					OnlineServerInput = Online->GetServerApiUrl();
				}
				if (Online->bReturnToOnlineTab)
				{
					MenuModeTab = 2;
					Online->bReturnToOnlineTab = false;
				}
				bOnlineMenuNotified = true;
			}
			// The server just reported a running match this player can rejoin: show the ONLINE tab's RECONNECT banner
			if (Online->ConsumeReconnectFoundNotice() && !bMenuForced)
			{
				MenuModeTab = 2;
				// QA: -KWAutoReconnect rejoins straight away (automated disconnect / reconnect tests)
				if (FParse::Param(FCommandLine::Get(), TEXT("KWAutoReconnect")))
				{
					Online->ReconnectToLastMatch(GetOwningPlayerController());
				}
			}
			if ((MenuModeTab == 2 || Online->IsInMatchmakingQueue()) && !Online->bIsConnecting)
			{
				Online->PollOnlineMenu(DeltaSeconds);
			}
			if (MenuModeTab != 2 || Online->bIsConnecting)
			{
				bOnlineServerFocused = false;
				bOnlineHostPassFocused = false;
			}
			if (MenuModeTab != 2 && bRoomPassPromptOpen)
			{
				CloseRoomPassPrompt();
			}
		}
		else
		{
			bOnlineMenuNotified = false;
			bOnlineServerFocused = false;
			bOnlineHostPassFocused = false;
			if (bRoomPassPromptOpen)
			{
				CloseRoomPassPrompt();
			}
		}
	}
	const AKWGameState* GS = GetKWGameState();
	// Drive smooth local Pre-Match loading animation (0..100%) and notify server once ready!
	if (GS && GS->GetPhase() == EKWMatchPhase::PreMatch)
	{
		if (GS->PreMatchStage == EKWPreMatchStage::Loading || GS->PreMatchStage == EKWPreMatchStage::Waiting)
		{
			// the bar follows the real background load of the match's effects and animations (UKWEventsSubsystem preload),
			// so skills don't stall on first use; after 25 s the match goes ahead anyway and the rest keeps loading.
			const UKWEventsSubsystem* EvPre = UKWEventsSubsystem::Get(this);
			PreMatchLoadSeconds += FMath::Clamp(DeltaSeconds, 0.f, 0.1f);
			const float RealPct = (EvPre && PreMatchLoadSeconds < 25.f) ? EvPre->GetPreloadProgress() * 100.f : 100.f;
			PreMatchLocalLoadPct = FMath::Min(RealPct, PreMatchLocalLoadPct + FMath::Clamp(DeltaSeconds, 0.f, 0.1f) * 86.f);
			if (PreMatchLocalLoadPct >= 100.f && !bSentPreMatchLoaded)
			{
				bSentPreMatchLoaded = true;
				if (AKWPlayerController* KWPC = GetKWController())
				{
					KWPC->RequestPreMatchLoaded();
				}
			}
		}
		else if (GS->PreMatchStage == EKWPreMatchStage::Countdown)
		{
			PreMatchLocalLoadPct = 100.f;
			const int32 SecInt = FMath::Max(1, FMath::CeilToInt(GS->GetPreMatchCountdownRemaining()));
			if (SecInt != PreMatchLastCountInt)
			{
				PreMatchLastCountInt = SecInt;
				PreMatchCountPopStart = Now();
			}
		}
	}
	else if (GS && GS->PreMatchStage == EKWPreMatchStage::Fight)
	{
		if (PreMatchLastCountInt != -1)
		{
			PreMatchLastCountInt = -1;
			PreMatchCountPopStart = Now();
		}
	}
	else
	{
		PreMatchLocalLoadPct = 0.f;
		bSentPreMatchLoaded = false;
		PreMatchLoadSeconds = 0.f;
		PreMatchLastCountInt = 0;
	}
	const bool bEnded = IsEndScreenVisible();
	if (bMainMenu || IsInRoomLobby() || IsInHeroSelect())
	{
		if (bMatchChatOpen)
		{
			CloseMatchChat(true);
		}
		if (MatchChatLines.Num() > 0)
		{
			MatchChatLines.Reset();
		}
		MatchChatScrollOffset = 0;
	}
	else if (bMatchChatOpen && !CanUseMatchChat())
	{
		CloseMatchChat(false);
	}
	const FKWUserSettingsData& Settings = GetSettingsData();
	if (PC)
	{
		const FKey ShopKey = Settings.ShopKey.IsValid() ? Settings.ShopKey : EKeys::N;
		const FKey TabKey = Settings.ScoreboardKey.IsValid() ? Settings.ScoreboardKey : EKeys::Tab;
		const bool bChatBlocksHotkeys = IsMatchChatOpen() || (Now() - LastMatchChatCloseTime <= 0.12);
		if (!bMainMenu && !IsInRoomLobby() && !IsInHeroSelect() && !IsInPreMatch() && !bEnded && !IsPauseMenuOpen() && !IsOptionsOpen() && !bChatBlocksHotkeys && PC->WasInputKeyJustPressed(ShopKey))
		{
			ToggleShop();
		}
		if (!bMainMenu && !IsInRoomLobby() && !IsInHeroSelect() && !IsInPreMatch() && !bEnded && !IsPauseMenuOpen() && !IsOptionsOpen() && !bChatBlocksHotkeys && PC->WasInputKeyJustPressed(TabKey))
		{
			ToggleScoreboard();
		}
		if (!IsMatchChatOpen() && CanUseMatchChat() && (Now() - LastMatchChatCloseTime > 0.15)
			&& (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Virtual_Accept)))
		{
			const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
			OpenMatchChat(bShift);
		}
		const bool bEsc = PC->WasInputKeyJustPressed(EKeys::Escape);
		const bool bF10 = PC->WasInputKeyJustPressed(EKeys::F10);
		if (bEsc || bF10)
		{
			if (IsOptionsOpen())
			{
				if (OptionsRebindIndex != INDEX_NONE)
				{
					OptionsRebindIndex = INDEX_NONE;
					OptionsRebindCancelTime = Now();
				}
				else if (Now() - OptionsRebindCancelTime > 0.15)
				{
					CloseOptions(false);
				}
			}
			else if (bControlsOpen)
			{
				bControlsOpen = false;
			}
			else if (bMainMenu || IsInRoomLobby() || IsInHeroSelect() || IsInPreMatch())
			{
				bLobbyChatFocused = false;
				bHeroSearchFocused = false;
				bLanIpFocused = false;
				bOnlineServerFocused = false;
				bOnlineHostPassFocused = false;
				if (bRoomPassPromptOpen)
				{
					CloseRoomPassPrompt();
				}
			}
			else if (IsMatchChatOpen() && bEsc)
			{
				CloseMatchChat(false);
			}
			else if ((bScoreboardOpen || bScoreboardForced) && bEsc)
			{
				bScoreboardOpen = false;
				bScoreboardForced = false;
			}
			else if (bShopOpen && bEsc)
			{
				bShopOpen = false;
			}
			else if (bEsc && GetKWController() && GetKWController()->IsTargeting())
			{
				GetKWController()->CancelTargeting();
			}
			else if (!bEnded && (Now() - LastMatchChatCloseTime > 0.15))
			{
				TogglePause();
			}
		}
	}
	// banner queue
	const double T = Now();
	if (bBannerActive && T - CurrentBanner.Start > CurrentBanner.A.Duration)
	{
		bBannerActive = false;
	}
	if (!bBannerActive && BannerQueue.Num() > 0)
	{
		CurrentBanner = BannerQueue[0];
		CurrentBanner.Start = T;
		BannerQueue.RemoveAt(0, EAllowShrinking::No);
		bBannerActive = true;
	}
}

const FKWUserSettingsData& AKWHUD::GetSettingsData() const
{
	static const FKWUserSettingsData Fallback;
	if (const UKWSettingsSubsystem* Sub = UKWSettingsSubsystem::Get(this))
	{
		return Sub->GetData();
	}
	return Fallback;
}

bool AKWHUD::IsEndScreenVisible() const
{
	const AKWGameState* GS = GetKWGameState();
	return bEndForced || bMatchEnded || (GS && GS->GetPhase() == EKWMatchPhase::Ended);
}

bool AKWHUD::IsInMainMenu() const
{
	if (IsInRoomLobby() || IsInHeroSelect())
	{
		return false;
	}
	if (bMenuForced)
	{
		return true;
	}
	if (const AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		return GM->IsInMainMenu();
	}
	if (const AKWGameState* GS = GetKWGameState())
	{
		return GS->GetPhase() == EKWMatchPhase::Lobby;
	}
	return false;
}

bool AKWHUD::IsInRoomLobby() const
{
	if (bRoomLobbyForced)
	{
		return true;
	}
	if (const AKWGameState* GS = GetKWGameState())
	{
		return GS->GetPhase() == EKWMatchPhase::RoomLobby;
	}
	return false;
}

bool AKWHUD::IsInHeroSelect() const
{
	if (bHeroSelectForced)
	{
		return true;
	}
	if (const AKWGameState* GS = GetKWGameState())
	{
		return GS->GetPhase() == EKWMatchPhase::HeroSelect;
	}
	return false;
}

bool AKWHUD::IsInPreMatch() const
{
	if (const AKWGameState* GS = GetKWGameState())
	{
		return GS->GetPhase() == EKWMatchPhase::PreMatch;
	}
	return false;
}

void AKWHUD::TogglePause()
{
	if (IsInMainMenu() || IsInRoomLobby() || IsInHeroSelect() || IsInPreMatch())
	{
		return;
	}
	bPauseForced = false;
	bPauseOpen = !bPauseOpen;
	bControlsOpen = false;
	PauseSurrenderConfirmUntil = -100.0;
	if (bPauseOpen)
	{
		bShopOpen = false;
		bScoreboardOpen = false;
		if (bMatchChatOpen)
		{
			CloseMatchChat(false);
		}
	}
	// Multiplayer MOBA rule: opening the in-game menu or Settings/Options NEVER pauses the live match.
}

void AKWHUD::QuitApplication()
{
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	// Browser builds cannot exit the tab process cleanly; ignore quit requests on Wasm.
	return;
#else
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
#endif
}

void AKWHUD::ToggleShop()
{
	if (IsInMainMenu() || IsPauseMenuOpen() || IsSpectating())
	{
		return;
	}
	bShopOpen = !bShopOpen;
	if (bShopOpen)
	{
		bScoreboardOpen = false;
		ShopScrollRow = 0;
		const AKWHeroCharacter* H = GetViewHero();
		if (H && AKWSecretShopVolume::IsHeroInAnySecretShop(H))
		{
			ShopTab = 0; // ALL surfaces Secret Shop items at the top when standing inside a Secret Shop
			bShopTabAutoPicked = true;
		}
		else if (!bShopTabAutoPicked)
		{
			bShopTabAutoPicked = true;
			ShopTab = 1; // FOR YOU (the hero's own gear; ALL is one click away)
		}
	}
}

void AKWHUD::ToggleScoreboard()
{
	if (IsInMainMenu() || IsInRoomLobby() || IsInHeroSelect() || IsPauseMenuOpen() || IsOptionsOpen() || IsEndScreenVisible())
	{
		return;
	}
	const double T = Now();
	if (T - LastTabToggleTime < 0.08)
	{
		return;
	}
	LastTabToggleTime = T;
	bScoreboardForced = false;
	bScoreboardOpen = !bScoreboardOpen;
	if (bScoreboardOpen)
	{
		bShopOpen = false;
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayUiSfx(TEXT("ui_click"));
	}
}

// ------------------------------------------------------------------------------------------------------------- events

void AKWHUD::AddPopup(const FVector& World, FString Text, const FLinearColor& Color, float Scale, float Life)
{
	if (Popups.Num() == 0)
	{
		return;
	}
	// stack numbers that land on the same unit within a short window so they never print on top of each other
	const double T = Now();
	int32 Stack = 0;
	for (const FPopup& O : Popups)
	{
		if (O.bActive && T - O.Born < 0.45 && FVector::DistSquared2D(O.World, World) < FMath::Square(90.f))
		{
			++Stack;
		}
	}
	FPopup& P = Popups[NextPopup];
	NextPopup = (NextPopup + 1) % Popups.Num();
	P.World = World;
	P.Stack = Stack % 5;
	P.Text = MoveTemp(Text);
	P.Color = Color;
	P.Born = T;
	P.Life = Life;
	P.Scale = Scale;
	P.DriftX = FMath::FRandRange(-18.f, 18.f);
	P.bActive = true;
}

void AKWHUD::HandleDamage(const FKWDamageEvent& E)
{
	const AKWUnitBase* Tgt = E.Target;
	const AKWUnitBase* Src = E.Instigator;
	const bool bHeroInvolved = (Tgt && Tgt->GetKind() != EKWUnitKind::Minion) || (Src && Src->GetKind() == EKWUnitKind::Hero);
	if (!bHeroInvolved)
	{
		return; // minion-vs-minion chip damage would bury the readable numbers
	}
	const FVector Loc = E.Location.IsNearlyZero() && Tgt ? Tgt->GetPopupLocation() : E.Location;
	if (E.bDodged)
	{
		AddPopup(Loc, E.PopupText.IsEmpty() ? TEXT("DODGE") : E.PopupText.ToString(), Hex(TEXT("94A3B8")), 0.95f, 0.9f);
		return;
	}
	if (E.bParried)
	{
		AddPopup(Loc, E.PopupText.IsEmpty() ? TEXT("PARRY!") : E.PopupText.ToString(), Hex(TEXT("FACC15")), 1.25f, 1.1f);
		return;
	}
	if (E.Type == EKWDamageType::Heal)
	{
		if (E.Amount >= 1.f)
		{
			AddPopup(Loc, FString::Printf(TEXT("+%d"), FMath::RoundToInt(E.Amount)), E.PopupColor, 0.9f, 1.0f);
		}
		return;
	}
	if (E.bWallSlam)
	{
		AddPopup(Loc + FVector(0, 0, 60.f), E.PopupText.IsEmpty() ? TEXT("WALL SLAM!") : E.PopupText.ToString(), Hex(TEXT("F59E0B")), 1.2f, 1.3f);
	}
	if (E.Amount >= 1.f)
	{
		const int32 N = FMath::RoundToInt(E.Amount);
		const bool bBigTarget = Tgt && Tgt->GetKind() == EKWUnitKind::Hero;
		float Scale = E.bDamageOverTime ? 0.68f : E.bCrit ? 1.35f : (bBigTarget ? 1.f : 0.82f);
		AddPopup(Loc, E.bCrit ? FString::Printf(TEXT("%d!"), N) : FString::FromInt(N), E.PopupColor, Scale, E.bCrit ? 1.15f : 0.95f);
	}
	else if (E.ShieldAbsorbed >= 1.f)
	{
		AddPopup(Loc, FString::Printf(TEXT("(%d)"), FMath::RoundToInt(E.ShieldAbsorbed)), Hex(TEXT("94A3B8")), 0.85f, 0.9f);
	}
	else if (E.bGuarded)
	{
		AddPopup(Loc, TEXT("BLOCKED"), Hex(TEXT("94A3B8")), 0.9f, 0.9f);
	}
}

void AKWHUD::HandleHeroKilled(const FKWKillEvent& E)
{
	FFeedEntry F;
	F.Time = Now();
	F.Gold = E.KillerGold;
	F.bFirstBlood = E.bFirstBlood;
	F.Multi = E.MultiKill;
	if (E.Victim)
	{
		F.Victim = E.Victim->GetDisplayName().ToString();
		F.VictimTeam = E.Victim->GetTeam();
		F.VictimHero = Cast<AKWHeroCharacter>(E.Victim);
	}
	if (E.Killer)
	{
		F.Killer = E.Killer->GetDisplayName().ToString();
		F.KillerTeam = E.Killer->GetTeam();
		F.KillerHero = Cast<AKWHeroCharacter>(E.Killer);
	}
	else
	{
		F.Killer = TEXT("The Arena");
		F.KillerTeam = KWTeam::Neutral;
	}
	if (Feed.Num() >= 18)
	{
		Feed.RemoveAt(0, EAllowShrinking::No);
	}
	Feed.Add(MoveTemp(F));
}

void AKWHUD::HandleAnnouncement(const FKWAnnouncement& A)
{
	if (A.Id == TEXT("victory") || A.Id == TEXT("defeat"))
	{
		return; // the end screen shows these
	}
	FBanner B;
	B.A = A;
	B.A.Duration = FMath::Clamp(A.Duration, 2.2f, 5.f);
	B.Killer = A.Killer;
	B.Victim = A.Victim;
	// max 4 queued, highest priority first, FIFO inside a priority
	int32 Insert = BannerQueue.Num();
	for (int32 I = 0; I < BannerQueue.Num(); ++I)
	{
		if (BannerQueue[I].A.Priority < A.Priority)
		{
			Insert = I;
			break;
		}
	}
	BannerQueue.Insert(B, Insert);
	if (BannerQueue.Num() > 4)
	{
		BannerQueue.SetNum(4, EAllowShrinking::No);
	}
}

void AKWHUD::HandleToast(const FText& Message)
{
	ToastText = Message.ToString();
	ToastTime = Now();
}

void AKWHUD::HandleMatchEnd(int32 WinningTeam, const FString& Reason)
{
	bMatchEnded = true;
	EndWinner = WinningTeam;
	EndReason = Reason;
	EndTime = Now();
	bShopOpen = false;
	if (bMatchChatOpen)
	{
		CloseMatchChat(false);
	}
	BannerQueue.Reset();
	bBannerActive = false;
	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		Online->MarkMatchEndedCleanly();
	}
}

void AKWHUD::HandleLevelUp(AKWHeroCharacter* Hero, int32 NewLevel)
{
	if (Hero && Hero == GetViewHero())
	{
		AddPopup(Hero->GetPopupLocation() + FVector(0, 0, 40.f), FString::Printf(TEXT("LEVEL %d!"), NewLevel), Gold, 1.2f, 1.6f);
	}
}

void AKWHUD::HandleHeroDied(AKWHeroCharacter* Hero, float RespawnSeconds)
{
}

void AKWHUD::HandleUniteScore(uint8 Team, int32 Points, bool bDoubled, const FString& ScorerName, FVector GoalLoc)
{
	if (Points <= 0)
	{
		return;
	}
	const FString Txt = bDoubled
		? FString::Printf(TEXT("+%d PTS (2X!)"), Points)
		: FString::Printf(TEXT("+%d PTS!"), Points);
	const FLinearColor Col = bDoubled ? Gold : (Team == KWTeam::Red ? Hex(TEXT("FF6B70")) : Cyan);
	AddPopup(GoalLoc + FVector(0.f, 0.f, 180.f), Txt, Col, bDoubled ? 1.55f : 1.35f, 1.8f);
}

void AKWHUD::HandleGoalBroken(uint8 GoalTeam, int32 Tier, FName Lane, FVector GoalLoc)
{
	AddPopup(GoalLoc + FVector(0.f, 0.f, 240.f), TEXT("GOAL BROKEN!"), Gold, 1.6f, 2.0f);
}

void AKWHUD::HandleMatchChat(const FKWMatchChatMessage& Message)
{
	if (Message.SequenceId > 0)
	{
		for (const FMatchChatLine& Existing : MatchChatLines)
		{
			if (Existing.Msg.SequenceId == Message.SequenceId)
			{
				return;
			}
		}
	}
	FMatchChatLine Line;
	Line.Msg = Message;
	Line.LocalReceivedTime = Now();
	if (MatchChatLines.Num() >= 40)
	{
		MatchChatLines.RemoveAt(0, EAllowShrinking::No);
	}
	MatchChatLines.Add(MoveTemp(Line));
	if (MatchChatScrollOffset > 0)
	{
		MatchChatScrollOffset = FMath::Min(MatchChatScrollOffset + 1, FMath::Max(0, MatchChatLines.Num() - 1));
	}
}

bool AKWHUD::CanUseMatchChat() const
{
	if (bMatchChatForced)
	{
		return true;
	}
	if (IsInMainMenu() || IsInRoomLobby() || IsInHeroSelect() || IsInPreMatch() || IsEndScreenVisible() || IsPauseMenuOpen() || IsOptionsOpen() || bControlsOpen)
	{
		return false;
	}
	const AKWGameState* GS = GetKWGameState();
	return GS && GS->GetPhase() == EKWMatchPhase::Active;
}

void AKWHUD::OpenMatchChat(bool bStartAllChat)
{
	if (!CanUseMatchChat())
	{
		return;
	}
	bMatchChatOpen = true;
	MatchChatScrollOffset = 0;
	if (bStartAllChat || IsSpectating())
	{
		bMatchChatTeamOnly = false;
	}
	LastMatchChatOpenTime = Now();
	if (AKWPlayerController* KWPC = GetKWController())
	{
		if (KWPC->IsTargeting())
		{
			KWPC->CancelTargeting();
		}
	}
	if (HudWidget.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(HudWidget.ToSharedRef(), EFocusCause::SetDirectly);
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayUiSfx(TEXT("ui_click"));
	}
}

void AKWHUD::CloseMatchChat(bool bClearInput)
{
	const bool bWasOpen = bMatchChatOpen || bMatchChatForced;
	bMatchChatOpen = false;
	bMatchChatForced = false;
	if (bClearInput)
	{
		MatchChatInput.Reset();
	}
	if (bWasOpen)
	{
		LastMatchChatCloseTime = Now();
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().SetAllUserFocusToGameViewport();
		}
	}
}

void AKWHUD::SubmitMatchChat()
{
	FString Text = MatchChatInput.TrimStartAndEnd();
	if (!Text.IsEmpty())
	{
		bool bTeamOnly = bMatchChatTeamOnly;
		if (Text.StartsWith(TEXT("/all "), ESearchCase::IgnoreCase))
		{
			Text.RightChopInline(5);
			bTeamOnly = false;
			bMatchChatTeamOnly = false;
		}
		else if (Text.StartsWith(TEXT("/a "), ESearchCase::IgnoreCase))
		{
			Text.RightChopInline(3);
			bTeamOnly = false;
			bMatchChatTeamOnly = false;
		}
		else if (Text.StartsWith(TEXT("/team "), ESearchCase::IgnoreCase))
		{
			Text.RightChopInline(6);
			bTeamOnly = true;
			bMatchChatTeamOnly = true;
		}
		else if (Text.StartsWith(TEXT("/t "), ESearchCase::IgnoreCase))
		{
			Text.RightChopInline(3);
			bTeamOnly = true;
			bMatchChatTeamOnly = true;
		}
		Text = Text.TrimStartAndEnd();
		if (!Text.IsEmpty())
		{
			if (AKWPlayerController* KWPC = GetKWController())
			{
				KWPC->RequestSendMatchChat(Text, bTeamOnly);
			}
		}
	}
	CloseMatchChat(true);
}

// ------------------------------------------------------------------------------------------------------------ helpers

AKWPlayerController* AKWHUD::GetKWController() const
{
	return Cast<AKWPlayerController>(GetOwningPlayerController());
}

bool AKWHUD::IsSpectating() const
{
	const AKWPlayerController* PC = GetKWController();
	return PC && PC->IsSpectator();
}

AKWHeroCharacter* AKWHUD::GetViewHero() const
{
	if (const AKWPlayerController* PC = GetKWController())
	{
		if (PC->IsSpectator())
		{
			return PC->GetSpectatedHero();
		}
		if (AKWHeroCharacter* H = PC->GetHero())
		{
			return H;
		}
	}
	if (const AKWGameState* GS = GetKWGameState())
	{
		return GS->GetPlayerHero();
	}
	return nullptr;
}

AKWGameState* AKWHUD::GetKWGameState() const
{
	return GetWorld() ? GetWorld()->GetGameState<AKWGameState>() : nullptr;
}

uint8 AKWHUD::GetViewerTeam() const
{
	const AKWHeroCharacter* H = GetViewHero();
	return H ? H->GetTeam() : KWTeam::Red;
}

bool AKWHUD::IsFriendly(const AKWUnitBase* Unit) const
{
	return Unit && Unit->GetTeam() == GetViewerTeam();
}

const FSlateBrush* AKWHUD::GetPortraitBrushForClass(FName ClassId, bool bDead) const
{
	// Prefer the authentic 3D-rendered class bust portrait (with actual head armor, eye shades/visors, halos, horns, pauldrons)
	if (const FSlateBrush* ClassB = ClassPortraitBrushes.Find(ClassId))
	{
		return ClassB;
	}
	FName Expr = TEXT("Normal");
	static const TMap<FName, FName> Map = {
		{ TEXT("kachi"), TEXT("Normal") }, { TEXT("ryuji"), TEXT("Angry") }, { TEXT("aegis"), TEXT("StinkEye") },
		{ TEXT("seraphina"), TEXT("Smiling") }, { TEXT("vex"), TEXT("SmugGrin") }, { TEXT("nova"), TEXT("Happy") },
		{ TEXT("kage"), TEXT("PlayfulWink") }, { TEXT("freya"), TEXT("Surprise") }, { TEXT("ignis"), TEXT("Laughing") },
		{ TEXT("volt"), TEXT("Happy") }, { TEXT("titan"), TEXT("StinkEye") }, { TEXT("brutus"), TEXT("Angry") } };
	if (const FName* E = Map.Find(ClassId))
	{
		Expr = *E;
	}
	else if (UKWHeroData::GetClassDef(ClassId).Passive != EKWHeroPassive::None)
	{
		return nullptr; // DrawClassPortrait shows colour and initial: another hero's face would be wrong
	}
	if (bDead)
	{
		Expr = TEXT("Surprise");
	}
	if (const FSlateBrush* B = PortraitBrushes.Find(Expr))
	{
		return B;
	}
	return PortraitBrushes.Num() > 0 ? &PortraitBrushes.CreateConstIterator().Value() : nullptr;
}

FBox2f AKWHUD::GetPortraitUV(FName ClassId) const
{
	if (ClassPortraitBrushes.Contains(ClassId))
	{
		// Pre-framed 1:1 3D studio bust portrait — use full UV so helmets, halos, horns, and visors never clip
		return FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f));
	}
	return FBox2f(FVector2f(0.24f, 0.17f), FVector2f(0.80f, 0.73f));
}

const FSlateBrush* AKWHUD::GetPortraitBrush(const AKWHeroCharacter* Hero) const
{
	return GetPortraitBrushForClass(Hero ? Hero->GetClassDef().Id : FName(TEXT("kachi")), Hero && Hero->IsDead());
}

const FSlateBrush* AKWHUD::GetHeroSkillIcon(FName ClassId, EKWSkillSlot Slot) const
{
	const TCHAR* SlotLetter = nullptr;
	switch (Slot)
	{
	case EKWSkillSlot::Q: SlotLetter = TEXT("q"); break;
	case EKWSkillSlot::W: SlotLetter = TEXT("w"); break;
	case EKWSkillSlot::E: SlotLetter = TEXT("e"); break;
	case EKWSkillSlot::D: SlotLetter = TEXT("d"); break;
	case EKWSkillSlot::R: SlotLetter = TEXT("r"); break;
	case EKWSkillSlot::F: SlotLetter = TEXT("f"); break;
	default: break;
	}
	if (SlotLetter && !ClassId.IsNone())
	{
		const FName Key(*FString::Printf(TEXT("%s_%s"), *ClassId.ToString(), SlotLetter));
		if (const FSlateBrush* Brush = HeroSkillIconBrushes.Find(Key))
		{
			return Brush;
		}
		if (UKWHeroData::GetClassDef(ClassId).Passive != EKWHeroPassive::None)
		{
			return nullptr; // callers draw the glyph in the skill colour instead of Kachi Blaze's icon
		}
	}
	return GetSkillIcon(Slot);
}

void AKWHUD::GetClassGearNames(FName ClassId, FString& OutWeapon, FString& OutArmor) const
{
	if (GearTable)
	{
		if (const FKWClassGearRow* Row = GearTable->FindRow<FKWClassGearRow>(ClassId, TEXT("KWMenuGear"), false))
		{
			if (!Row->WeaponName.IsEmpty()) OutWeapon = Row->WeaponName.ToString();
			if (!Row->ArmorName.IsEmpty()) OutArmor = Row->ArmorName.ToString();
			if (!OutWeapon.IsEmpty() && !OutArmor.IsEmpty())
			{
				return;
			}
		}
	}
	static const TMap<FName, TPair<FString, FString>> Fallback = {
		{ TEXT("kachi"), { TEXT("Cyber-Alloy Strike Gauntlets"), TEXT("PC Worth Striker Vest & Holo-Scarf") } },
		{ TEXT("ryuji"), { TEXT("Dragonbone Cyber-Katana"), TEXT("Ronin Oni Pauldrons & Haori") } },
		{ TEXT("aegis"), { TEXT("Spiked War Hammer & Kite Shield"), TEXT("Titan Aegis Heavy Plate") } },
		{ TEXT("seraphina"), { TEXT("Prism Radiant Staff"), TEXT("Valkyrie Winged Halo Mantle") } },
		{ TEXT("vex"), { TEXT("Chronos Astrolabe Staff"), TEXT("Astral Archmage Mantle & Rings") } },
		{ TEXT("nova"), { TEXT("Orbital Rail Sniper"), TEXT("Recon Tactical Visor & Exo-Rig") } },
		{ TEXT("kage"), { TEXT("Twin Abyssal Void Daggers"), TEXT("Phantom Cyber-Shinobi Shroud") } },
		{ TEXT("freya"), { TEXT("Cryo-Crystal Frost Lance"), TEXT("Glacier Warden Crown & Cape") } },
		{ TEXT("ignis"), { TEXT("Inferno Molten Greatsword"), TEXT("Warlord Horned Plate & Flame Cape") } },
		{ TEXT("volt"), { TEXT("Arc-Pulse Cannon & Orbit Drone"), TEXT("Tactician Circuit Harness") } },
		{ TEXT("titan"), { TEXT("Dual Hydraulic Seismic Power-Fists"), TEXT("Juggernaut Piston Exo-Frame & Reactors") } },
		{ TEXT("brutus"), { TEXT("Double-Bladed Plasma Greataxe & Ripper Claw"), TEXT("Horned Gladiator Warlord Plate & War-Cape") } },
	};
	if (const TPair<FString, FString>* F = Fallback.Find(ClassId))
	{
		if (OutWeapon.IsEmpty()) OutWeapon = F->Key;
		if (OutArmor.IsEmpty()) OutArmor = F->Value;
	}
	else
	{
		const FKWHeroClassDef Def = UKWHeroData::GetClassDef(ClassId);
		if (OutWeapon.IsEmpty()) OutWeapon = Def.WeaponName.ToString();
		if (OutArmor.IsEmpty()) OutArmor = Def.ArmorName.ToString();
	}
}

void AKWHUD::UpdateViewProjection(const FVector2f& InRefSize)
{
	RefSize = InRefSize;
	bViewValid = false;
	const APlayerController* PC = GetOwningPlayerController();
	const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
	if (!LP || !LP->ViewportClient || !LP->ViewportClient->Viewport)
	{
		return;
	}
	FSceneViewProjectionData Proj;
	if (LP->GetProjectionData(LP->ViewportClient->Viewport, Proj))
	{
		ViewProj = Proj.ComputeViewProjectionMatrix();
		bViewValid = true;
	}
}

bool AKWHUD::Project(const FVector& World, FVector2f& Out) const
{
	if (!bViewValid)
	{
		return false;
	}
	const FPlane P = ViewProj.TransformFVector4(FVector4(World, 1.0));
	if (P.W <= 1.0)
	{
		return false;
	}
	const float Nx = P.X / P.W;
	const float Ny = P.Y / P.W;
	Out = FVector2f((Nx * 0.5f + 0.5f) * RefSize.X, (0.5f - Ny * 0.5f) * RefSize.Y);
	return true;
}

FString AKWHUD::FormatClock(float Seconds)
{
	const int32 S = FMath::Max(0, FMath::FloorToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60);
}

FString AKWHUD::FormatNum(float V)
{
	const int64 N = FMath::RoundToInt64(V);
	FString Raw = FString::Printf(TEXT("%lld"), FMath::Abs(N));
	FString Outp;
	const int32 Len = Raw.Len();
	for (int32 I = 0; I < Len; ++I)
	{
		Outp.AppendChar(Raw[I]);
		const int32 Rem = Len - I - 1;
		if (Rem > 0 && Rem % 3 == 0)
		{
			Outp.AppendChar(TEXT(','));
		}
	}
	return N < 0 ? TEXT("-") + Outp : Outp;
}

float AKWHUD::MvpScore(const AKWHeroCharacter* H, int32 WinningTeam) const
{
	if (!H)
	{
		return 0.f;
	}
	return H->Kills * 3.5f + H->Assists * 1.6f - H->Deaths * 1.4f + H->HeroDamageDealt / 2500.f + (H->GetTeam() == WinningTeam ? 4.f : 0.f);
}

// -------------------------------------------------------------------------------------------------------------- input

bool AKWHUD::LaunchKachiArenaFromMenu(bool bHost)
{
	if (bMenuArenaLaunchPending)
	{
		return true; // a deferred Wasm navigation is already on its way
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("hero_lock_in")); }
	UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	const bool bLeftQueue = Online && Online->IsInMatchmakingQueue();
	if (bLeftQueue)
	{
		Online->CancelMatchmakingQueue();
	}
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	if (bLeftQueue)
	{
		// location.assign unloads the page and would abort the /api/matchmaking/leave request just sent,
		// leaving a stale queue entry on the server; give it ~0.35 s to go out before navigating.
		bMenuArenaLaunchPending = true;
		bMenuArenaStatusError = false;
		MenuArenaStatus = TEXT("Leaving matchmaking queue - loading Kachi Arena...");
		MenuArenaStatusTime = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, bHost](float) -> bool
		{
			bMenuArenaLaunchPending = false;
			FString DeferredError;
			const bool bDeferredOpened = FKWArenaLauncher::Open(this, bHost, &DeferredError);
			bMenuArenaStatusError = !bDeferredOpened;
			MenuArenaStatus = bDeferredOpened
				? FString(TEXT("Loading Kachi Arena..."))
				: FString::Printf(TEXT("Could not open Kachi Arena: %s"), DeferredError.IsEmpty() ? TEXT("unknown error") : *DeferredError);
			MenuArenaStatusTime = FPlatformTime::Seconds();
			return false; // one-shot
		}), 0.35f);
		return true;
	}
#endif
	FString ArenaError;
	const bool bOpened = FKWArenaLauncher::Open(this, bHost, &ArenaError);
	bMenuArenaStatusError = !bOpened;
	MenuArenaStatus = bOpened
#if defined(PLATFORM_WASM) && PLATFORM_WASM
		? FString(TEXT("Loading Kachi Arena..."))
#else
		? FString(bHost ? TEXT("Kachi Arena opened in your browser - creating your room...") : TEXT("Kachi Arena opened in your browser."))
#endif
		: FString::Printf(TEXT("Could not open Kachi Arena: %s"), ArenaError.IsEmpty() ? TEXT("unknown error") : *ArenaError);
	MenuArenaStatusTime = FPlatformTime::Seconds();
	return true;
}

bool AKWHUD::HandleMouseDown(FVector2f P, const FKey& Button, bool& bOutCapture)
{
	MouseRef = P;
	bOutCapture = false;
	if (Button != EKeys::LeftMouseButton && Button != EKeys::RightMouseButton)
	{
		return false;
	}
	AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr;
	const AKWGameState* GS = GetKWGameState();
	const bool bEnded = bEndForced || bMatchEnded || (GS && GS->GetPhase() == EKWMatchPhase::Ended);

	// Options / Settings modal takes top priority
	if (IsOptionsOpen())
	{
		return HandleOptionsMouseDown(P, Button, bOutCapture);
	}

	// Controls reference overlay takes top priority
	if (bControlsOpen)
	{
		if (Button == EKeys::LeftMouseButton && (ControlsCloseRect.IsInside(P) || !ControlsPanelRect.IsInside(P)))
		{
			bControlsOpen = false;
		}
		return true;
	}

	// Room Lobby, Hero Selection & Pre-Match Loading/Waiting screens take full viewport input priority
	if (IsInRoomLobby())
	{
		return HandleRoomLobbyMouseDown(P, Button);
	}
	if (IsInHeroSelect())
	{
		return HandleHeroSelectMouseDown(P, Button);
	}
	if (IsInPreMatch())
	{
		return HandlePreMatchMouseDown(P, Button);
	}

	// Main Menu (Three.js-style front end: LOCAL SOLO + LAN MULTIPLAYER + ONLINE MULTIPLAYER)
	if (IsInMainMenu())
	{
		if (Button == EKeys::LeftMouseButton)
		{
			UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this);
			UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
			// Locked-room password prompt is modal over the ONLINE tab
			if (MenuModeTab == 2 && bRoomPassPromptOpen)
			{
				if (RoomPassJoinRect.GetSize().X > 1.f && RoomPassJoinRect.IsInside(P))
				{
					SubmitRoomPassPrompt();
				}
				else if (RoomPassCancelRect.GetSize().X > 1.f && RoomPassCancelRect.IsInside(P))
				{
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					CloseRoomPassPrompt();
				}
				else if (RoomPassShowRect.GetSize().X > 1.f && RoomPassShowRect.IsInside(P))
				{
					bRoomPassPromptVisible = !bRoomPassPromptVisible;
				}
				else if (RoomPassPanelRect.GetSize().X > 1.f && !RoomPassPanelRect.IsInside(P) && !(Online && Online->IsRoomJoinPending()))
				{
					CloseRoomPassPrompt();
				}
				return true;
			}
			if (MenuModeTab == 1 && MenuLanIpRect.IsInside(P))
			{
				bLanIpFocused = true;
				bOnlineServerFocused = false;
				bOnlineHostPassFocused = false;
				return true;
			}
			if (MenuModeTab == 2 && MenuOnlineServerRect.GetSize().X > 1.f && MenuOnlineServerRect.IsInside(P))
			{
				bOnlineServerFocused = true;
				bLanIpFocused = false;
				bOnlineHostPassFocused = false;
				return true;
			}
			if (MenuModeTab == 2 && MenuOnlineHostPassRect.GetSize().X > 1.f && MenuOnlineHostPassRect.IsInside(P))
			{
				bOnlineHostPassFocused = true;
				bOnlineServerFocused = false;
				bLanIpFocused = false;
				OnlineHostPassError.Reset();
				return true;
			}
			if (MenuModeTab == 2 && MenuOnlineHostPassShowRect.GetSize().X > 1.f && MenuOnlineHostPassShowRect.IsInside(P))
			{
				bOnlineHostPassVisible = !bOnlineHostPassVisible;
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
				return true;
			}
			bLanIpFocused = false;
			bOnlineServerFocused = false;
			bOnlineHostPassFocused = false;

#if !(defined(PLATFORM_WASM) && PLATFORM_WASM)
			// Top-Right GitHub OTA Auto-Update HUD card buttons
			if (UKWOtaUpdateSubsystem* Ota = UKWOtaUpdateSubsystem::Get(this))
			{
				if (MenuOtaActionRect.GetSize().X > 1.f && MenuOtaActionRect.IsInside(P))
				{
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					const EKWOtaState OtaSt = Ota->GetState();
					if (OtaSt == EKWOtaState::ReadyToInstall)
					{
						Ota->InstallUpdateAndRestart();
					}
					else if (OtaSt == EKWOtaState::UpdateAvailable)
					{
						Ota->StartDownload();
					}
					else if (OtaSt != EKWOtaState::Checking && OtaSt != EKWOtaState::Downloading && OtaSt != EKWOtaState::Installing)
					{
						Ota->CheckForUpdates(true);
					}
					return true;
				}
				if (MenuOtaSecondaryRect.GetSize().X > 1.f && MenuOtaSecondaryRect.IsInside(P))
				{
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					if (Ota->GetState() == EKWOtaState::Downloading)
					{
						Ota->CancelDownload();
					}
					else
					{
						Ota->DismissBanner();
					}
					return true;
				}
			}
#endif

			for (int32 I = 0; I < 3; ++I)
			{
				if (MenuModeTabRects[I].IsInside(P))
				{
					MenuModeTab = I;
					// KACHI ARENA is a solo-tab map only; LAN / Online hosting need one of the three UE maps
					if ((I == 1 || I == 2) && MenuMapIndex == MenuMapKachiArena)
					{
						MenuMapIndex = 0;
					}
					if (I == 2 && Online)
					{
						if (OnlineServerInput.IsEmpty())
						{
							OnlineServerInput = Online->GetServerApiUrl();
						}
						if (!Online->IsPinging())
						{
							Online->PingServer();
						}
						if (!Online->IsRefreshingRooms())
						{
							Online->RefreshRooms();
						}
					}
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					return true;
				}
			}
			// KACHI ARENA map selected on the solo tab: PLAY = arena quick play, the spectate slot = host an arena room
			if (MenuModeTab == 0 && MenuMapIndex == MenuMapKachiArena
				&& (MenuPlayRect.IsInside(P) || MenuSpectateLocalRect.IsInside(P)))
			{
				return LaunchKachiArenaFromMenu(MenuSpectateLocalRect.IsInside(P));
			}
			if (MenuModeTab == 0 && MenuPlayRect.IsInside(P))
			{
				if (Online && Online->IsInMatchmakingQueue())
				{
					Online->CancelMatchmakingQueue();
				}
				bMenuForced = false;
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("hero_lock_in")); }
				if (GM) { GM->SetAiDifficulty(MenuAiDifficulty); }
				const FString CurLvl = UGameplayStatics::GetCurrentLevelName(this, true);
				const int32 CurMapIdx = KWMapIndexFromLevelName(CurLvl);
				if (MenuMapIndex != CurMapIdx)
				{
					const FName TargetMap = KWMapPathForIndex(MenuMapIndex);
					const TCHAR* MapTag = KWMapTagForIndex(MenuMapIndex);
					const FString Opts = FString::Printf(TEXT("KWNoMenu=1?KWMap=%s?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWAiDiff=%d?KWFillBots=%d"),
						MapTag, *MenuSelectedClass.ToString(), MenuKillLimit, MenuTeamSize, (int32)MenuAiDifficulty, MenuFillBots ? 1 : 0);
					UGameplayStatics::OpenLevel(this, TargetMap, true, Opts);
				}
				else if (GM)
				{
					GM->StartMatchFromMenu(MenuSelectedClass, MenuKillLimit, MenuTeamSize, MenuFillBots);
				}
				return true;
			}
			if (MenuModeTab == 0 && MenuSpectateLocalRect.IsInside(P))
			{
				if (Online && Online->IsInMatchmakingQueue())
				{
					Online->CancelMatchmakingQueue();
				}
				bMenuForced = false;
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("lobby_join")); }
				if (GM) { GM->SetAiDifficulty(MenuAiDifficulty); }
				const FString CurLvl = UGameplayStatics::GetCurrentLevelName(this, true);
				const int32 CurMapIdx = KWMapIndexFromLevelName(CurLvl);
				if (MenuMapIndex != CurMapIdx)
				{
					const FName TargetMap = KWMapPathForIndex(MenuMapIndex);
					const TCHAR* MapTag = KWMapTagForIndex(MenuMapIndex);
					const FString Opts = FString::Printf(TEXT("KWNoMenu=1?KWSpectator=1?KWMap=%s?KWKillLimit=%d?KWTeamSize=%d?KWAiDiff=%d"),
						MapTag, MenuKillLimit, MenuTeamSize, (int32)MenuAiDifficulty);
					UGameplayStatics::OpenLevel(this, TargetMap, true, Opts);
				}
				else if (GM)
				{
					GM->StartSpectateFromMenu(MenuKillLimit, MenuTeamSize);
				}
				return true;
			}
			if (MenuModeTab == 1)
			{
				if (MenuLanHostRect.IsInside(P) && Lan)
				{
					if (Online && Online->IsInMatchmakingQueue())
					{
						Online->CancelMatchmakingQueue();
					}
					bMenuForced = false;
					const FString CurLvl = UGameplayStatics::GetCurrentLevelName(this, true);
					const int32 CurMapIdx = KWMapIndexFromLevelName(CurLvl);
					const int32 PrefTeam = MenuLanPreferredTeam == 2 ? -1 : MenuLanPreferredTeam;
					if (MenuMapIndex != CurMapIdx)
					{
						Lan->StopDiscovery();
						Lan->PendingClassId = MenuSelectedClass;
						Lan->PendingPreferredTeam = PrefTeam;
						Lan->StartHostBeacon(MenuTeamSize, MenuKillLimit, MenuSelectedClass, TEXT("LOBBY"));
						UGameplayStatics::SetGamePaused(this, false);
						const FString TeamStr = PrefTeam == 0 ? TEXT("red") : (PrefTeam == 1 ? TEXT("blue") : TEXT("auto"));
						FString SafeName = (Online && !Online->GetLocalPlayerName().IsEmpty())
							? Online->GetLocalPlayerName()
							: Lan->GetLocalPlayerName();
						SafeName.ReplaceInline(TEXT("?"), TEXT(""));
						SafeName.ReplaceInline(TEXT(" "), TEXT("_"));
						const FName TargetMap = KWMapPathForIndex(MenuMapIndex);
						const TCHAR* MapTag = KWMapTagForIndex(MenuMapIndex);
						const TCHAR* MapFriendly = KWMapFriendlyForIndex(MenuMapIndex);
						const FString Opts = FString::Printf(TEXT("listen?KWNoMenu=1?KWLan=1?KWLobby=1?KWMap=%s?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWAiDiff=%d?KWFillBots=%d?KWTeam=%s?KWName=%s"),
							MapTag, *MenuSelectedClass.ToString(), FMath::Max(1, MenuKillLimit), FMath::Clamp(MenuTeamSize, 1, 5), (int32)MenuAiDifficulty, MenuFillBots ? 1 : 0, *TeamStr, *SafeName);
						Lan->SetStatus(FString::Printf(TEXT("Creating %s LAN Lobby on %s:%d..."), MapFriendly, *Lan->GetLocalIPv4(), UKWLanSubsystem::GamePort));
						UGameplayStatics::OpenLevel(this, TargetMap, true, Opts);
					}
					else
					{
						if (GM) { GM->SetAiDifficulty(MenuAiDifficulty); }
						Lan->HostLanMatch(this, MenuSelectedClass, MenuKillLimit, MenuTeamSize, PrefTeam, true, MenuFillBots);
					}
					return true;
				}
				static const int32 LanTeams[4] = { -1, 0, 1, 2 };
				for (int32 I = 0; I < 4; ++I)
				{
					if (MenuLanTeamRects[I].IsInside(P))
					{
						MenuLanPreferredTeam = LanTeams[I];
						if (Lan) { Lan->PendingPreferredTeam = MenuLanPreferredTeam; }
						return true;
					}
				}
				if (MenuLanRefreshRect.IsInside(P) && Lan)
				{
					Lan->StopDiscovery();
					Lan->StartDiscovery();
					Lan->PollDiscovery();
					Lan->SetStatus(TEXT("Scanning local network for LAN hosts..."));
					return true;
				}
				for (int32 I = 0; I < MenuLanWatchRects.Num(); ++I)
				{
					if (MenuLanWatchRects[I].IsInside(P) && MenuLanRoomEndpoints.IsValidIndex(I) && Lan)
					{
						if (Online && Online->IsInMatchmakingQueue())
						{
							Online->CancelMatchmakingQueue();
						}
						bMenuForced = false;
						Lan->SpectateLanMatch(GetOwningPlayerController(), MenuLanRoomEndpoints[I]);
						return true;
					}
				}
				for (int32 I = 0; I < MenuLanRoomRects.Num(); ++I)
				{
					if (MenuLanRoomRects[I].IsInside(P) && MenuLanRoomEndpoints.IsValidIndex(I) && Lan)
					{
						if (Online && Online->IsInMatchmakingQueue())
						{
							Online->CancelMatchmakingQueue();
						}
						bMenuForced = false;
						Lan->JoinLanMatch(GetOwningPlayerController(), MenuLanRoomEndpoints[I], MenuSelectedClass, MenuLanPreferredTeam);
						return true;
					}
				}
				if (MenuLanWatchIpRect.IsInside(P) && Lan)
				{
					if (Online && Online->IsInMatchmakingQueue())
					{
						Online->CancelMatchmakingQueue();
					}
					bLanIpFocused = false;
					bMenuForced = false;
					Lan->SpectateLanMatch(GetOwningPlayerController(), LanIpInput);
					return true;
				}
				if (MenuLanJoinIpRect.IsInside(P) && Lan)
				{
					if (Online && Online->IsInMatchmakingQueue())
					{
						Online->CancelMatchmakingQueue();
					}
					bLanIpFocused = false;
					bMenuForced = false;
					Lan->JoinLanMatch(GetOwningPlayerController(), LanIpInput, MenuSelectedClass, MenuLanPreferredTeam);
					return true;
				}
			}
			if (MenuModeTab == 2)
			{
				if (MenuOnlineDismissReconnectRect.GetSize().X > 1.f && MenuOnlineDismissReconnectRect.IsInside(P) && Online)
				{
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					// Leaving for good: tell the server too, or it would keep offering (and requiring) the reconnect
					Online->AbandonReconnectSession();
					return true;
				}
				if (MenuOnlineReconnectRect.GetSize().X > 1.f && MenuOnlineReconnectRect.IsInside(P) && Online)
				{
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("hero_lock_in")); }
					if (Online->IsInMatchmakingQueue())
					{
						Online->CancelMatchmakingQueue();
					}
					bMenuForced = false;
					Online->ReconnectToLastMatch(GetOwningPlayerController());
					return true;
				}
				if (MenuOnlineFindMatchRect.GetSize().X > 1.f && MenuOnlineFindMatchRect.IsInside(P) && Online)
				{
					if (Online->IsInMatchmakingQueue())
					{
						if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
						Online->CancelMatchmakingQueue();
					}
					else if (!Online->bIsConnecting)
					{
						if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("hero_lock_in")); }
						const FString FindTrimmedUrl = OnlineServerInput.TrimStartAndEnd();
						if (!FindTrimmedUrl.IsEmpty() && !FindTrimmedUrl.Equals(Online->GetServerApiUrl(), ESearchCase::IgnoreCase))
						{
							Online->SetServerApiUrl(FindTrimmedUrl, true);
							OnlineServerInput = Online->GetServerApiUrl();
						}
						Online->PendingPreferredTeam = (MenuLanPreferredTeam == 2) ? -1 : MenuLanPreferredTeam;
						const FString FindMapShort = KWOnlineMapShortForIndex(MenuMapIndex);
						Online->JoinMatchmakingQueue(GetWorld(), MenuSelectedClass, MenuTeamSize, MenuKillLimit, MenuFillBots, FindMapShort);
					}
					return true;
				}
				if (MenuOnlineHostRect.GetSize().X > 1.f && MenuOnlineHostRect.IsInside(P) && Online)
				{
					// Optional room password: empty = open room, otherwise 4-24 allowed characters (typing already filters them)
					if (!UKWOnlineSubsystem::IsValidRoomPassword(OnlineHostPassInput))
					{
						if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
						OnlineHostPassError = TEXT("Password must be 4-24 characters.");
						OnlineHostPassErrorTime = Now();
						bOnlineHostPassFocused = true;
						Online->SetStatus(OnlineHostPassError, true);
						return true;
					}
					OnlineHostPassError.Reset();
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("hero_lock_in")); }
					if (Online->IsInMatchmakingQueue())
					{
						Online->CancelMatchmakingQueue();
					}
					const FString TrimmedUrl = OnlineServerInput.TrimStartAndEnd();
					if (!TrimmedUrl.IsEmpty() && !TrimmedUrl.Equals(Online->GetServerApiUrl(), ESearchCase::IgnoreCase))
					{
						Online->SetServerApiUrl(TrimmedUrl, true);
						OnlineServerInput = Online->GetServerApiUrl();
					}
					bMenuForced = false;
					const int32 PrefTeam = MenuLanPreferredTeam == 2 ? -1 : MenuLanPreferredTeam;
					const FString MapShort = KWOnlineMapShortForIndex(MenuMapIndex);
					Online->HostOnlineMatch(this, MenuSelectedClass, MenuKillLimit, MenuTeamSize, PrefTeam, MenuFillBots, MapShort, OnlineHostPassInput);
					return true;
				}
				if (MenuOnlinePingRect.GetSize().X > 1.f && MenuOnlinePingRect.IsInside(P) && Online)
				{
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					const FString TrimmedUrl = OnlineServerInput.TrimStartAndEnd();
					if (!TrimmedUrl.IsEmpty() && !TrimmedUrl.Equals(Online->GetServerApiUrl(), ESearchCase::IgnoreCase))
					{
						Online->SetServerApiUrl(TrimmedUrl, true);
						OnlineServerInput = Online->GetServerApiUrl();
					}
					else
					{
						Online->PingServer();
						Online->RefreshRooms();
					}
					return true;
				}
				static const int32 OnlineTeams[4] = { -1, 0, 1, 2 };
				for (int32 I = 0; I < 4; ++I)
				{
					if (MenuLanTeamRects[I].GetSize().X > 1.f && MenuLanTeamRects[I].IsInside(P))
					{
						MenuLanPreferredTeam = OnlineTeams[I];
						if (Lan) { Lan->PendingPreferredTeam = MenuLanPreferredTeam; }
						if (Online) { Online->PendingPreferredTeam = (MenuLanPreferredTeam == 2) ? -1 : MenuLanPreferredTeam; }
						if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
						return true;
					}
				}
				if (MenuOnlineRefreshRect.GetSize().X > 1.f && MenuOnlineRefreshRect.IsInside(P) && Online)
				{
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					Online->PingServer();
					Online->RefreshRooms();
					return true;
				}
				for (int32 I = 0; I < MenuOnlineWatchRects.Num(); ++I)
				{
					if (MenuOnlineWatchRects[I].IsInside(P) && MenuOnlineRoomEndpoints.IsValidIndex(I) && Online)
					{
						if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("lobby_join")); }
						const FString RoomName = MenuOnlineRoomNames.IsValidIndex(I) ? MenuOnlineRoomNames[I] : FString();
						if (MenuOnlineRoomLocked.IsValidIndex(I) && MenuOnlineRoomLocked[I] && MenuOnlineRoomIds.IsValidIndex(I))
						{
							// Locked room: ask for the password first (join-token returns the endpoint)
							OpenRoomPassPrompt(MenuOnlineRoomIds[I], RoomName, true);
							return true;
						}
						if (Online->IsInMatchmakingQueue())
						{
							Online->CancelMatchmakingQueue();
						}
						bMenuForced = false;
						const FString RelayUrl = MenuOnlineRoomRelays.IsValidIndex(I) ? MenuOnlineRoomRelays[I] : FString();
						Online->SpectateOnlineMatch(GetOwningPlayerController(), MenuOnlineRoomEndpoints[I], RoomName, RelayUrl);
						return true;
					}
				}
				for (int32 I = 0; I < MenuOnlineRoomRects.Num(); ++I)
				{
					if (MenuOnlineRoomRects[I].IsInside(P) && MenuOnlineRoomEndpoints.IsValidIndex(I) && Online)
					{
						if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("lobby_join")); }
						const FString RoomName = MenuOnlineRoomNames.IsValidIndex(I) ? MenuOnlineRoomNames[I] : FString();
						if (MenuOnlineRoomLocked.IsValidIndex(I) && MenuOnlineRoomLocked[I] && MenuOnlineRoomIds.IsValidIndex(I))
						{
							// Locked room: ask for the password first (join-token returns the endpoint)
							OpenRoomPassPrompt(MenuOnlineRoomIds[I], RoomName, MenuLanPreferredTeam == 2);
							return true;
						}
						if (Online->IsInMatchmakingQueue())
						{
							Online->CancelMatchmakingQueue();
						}
						bMenuForced = false;
						const FString RelayUrl = MenuOnlineRoomRelays.IsValidIndex(I) ? MenuOnlineRoomRelays[I] : FString();
						if (MenuLanPreferredTeam == 2)
						{
							Online->SpectateOnlineMatch(GetOwningPlayerController(), MenuOnlineRoomEndpoints[I], RoomName, RelayUrl);
						}
						else
						{
							Online->JoinOnlineMatch(GetOwningPlayerController(), MenuOnlineRoomEndpoints[I], MenuSelectedClass, MenuLanPreferredTeam, RoomName, RelayUrl);
						}
						return true;
					}
				}
			}
			if (MenuModeTab == 3)
			{
				// KACHI ARENA: QUICK PLAY lands in the arena lobby, HOST ARENA ROOM auto-creates a room on arrival.
				const bool bArenaPlay = MenuArenaPlayRect.GetSize().X > 1.f && MenuArenaPlayRect.IsInside(P);
				const bool bArenaHost = !bArenaPlay && MenuArenaHostRect.GetSize().X > 1.f && MenuArenaHostRect.IsInside(P);
				if (bArenaPlay || bArenaHost)
				{
					return LaunchKachiArenaFromMenu(bArenaHost);
				}
			}
			if (MenuControlsRect.GetSize().X > 1.f && MenuControlsRect.IsInside(P))
			{
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
				OpenOptions(0);
				return true;
			}
#if !(defined(PLATFORM_WASM) && PLATFORM_WASM)
			if (MenuQuitRect.GetSize().X > 1.f && MenuQuitRect.IsInside(P))
			{
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
				QuitApplication();
				return true;
			}
#endif
			if (MenuFillBotsRect.GetSize().X > 1.f && MenuFillBotsRect.IsInside(P))
			{
				MenuFillBots = !MenuFillBots;
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
				return true;
			}
			static const int32 TeamChoices[5] = { 1, 2, 3, 4, 5 };
			for (int32 I = 0; I < 5; ++I)
			{
				if (MenuTeamRects[I].GetSize().X > 1.f && MenuTeamRects[I].IsInside(P))
				{
					MenuTeamSize = TeamChoices[I];
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					return true;
				}
			}
			static const int32 KillChoices[4] = { 15, 30, 50, 100 };
			for (int32 I = 0; I < 4; ++I)
			{
				if (MenuKillRects[I].GetSize().X > 1.f && MenuKillRects[I].IsInside(P))
				{
					MenuKillLimit = KillChoices[I];
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					return true;
				}
			}
			for (int32 I = 0; I < 4; ++I)
			{
				if (MenuDiffRects[I].GetSize().X > 1.f && MenuDiffRects[I].IsInside(P))
				{
					MenuAiDifficulty = static_cast<EKWAiDifficulty>(I);
					if (GM) { GM->SetAiDifficulty(MenuAiDifficulty); }
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					return true;
				}
			}
			for (int32 I = 0; I < 5; ++I)
			{
				if (MenuMapRects[I].GetSize().X > 1.f && MenuMapRects[I].IsInside(P))
				{
					MenuMapIndex = I;
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					return true;
				}
			}
			for (int32 I = 0; I < 4; ++I)
			{
				if (MenuAttrFilterRects[I].IsInside(P))
				{
					MenuAttrFilter = I;
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					// If current hero doesn't match the newly picked classification filter, jump to the first hero in that classification
					if (MenuAttrFilter > 0)
					{
						const EKWHeroAttr Want = MenuAttrFilter == 1 ? EKWHeroAttr::Strength
							: (MenuAttrFilter == 2 ? EKWHeroAttr::Agility : EKWHeroAttr::Intelligence);
						if (UKWHeroData::GetClassDef(MenuSelectedClass).Classification != Want)
						{
							for (const FKWHeroClassDef& Def : UKWHeroData::GetClasses())
							{
								if (Def.Classification == Want)
								{
									MenuSelectedClass = Def.Id;
									if (GM) { GM->SetMenuPreviewClass(MenuSelectedClass); }
									if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayHeroVoice(MenuSelectedClass, TEXT("select"), true, true); }
									break;
								}
							}
						}
					}
					return true;
				}
			}
			for (int32 I = 0; I < MenuClassRects.Num(); ++I)
			{
				if (MenuClassRects[I].IsInside(P) && MenuClassIds.IsValidIndex(I))
				{
					MenuSelectedClass = MenuClassIds[I];
					if (GM)
					{
						GM->SetMenuPreviewClass(MenuSelectedClass);
					}
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
					{
						Audio->PlayUiSfx(TEXT("ui_click"));
						Audio->PlayHeroVoice(MenuSelectedClass, TEXT("select"), true, true);
					}
					return true;
				}
			}
		}
		return true;
	}

	// Pause Menu
	if (IsPauseMenuOpen() && !bEnded)
	{
		if (Button == EKeys::LeftMouseButton)
		{
			if (PauseResumeRect.IsInside(P) || PauseCloseRect.IsInside(P))
			{
				TogglePause();
				return true;
			}
			if (GM && PauseRestartRect.IsInside(P))
			{
				bPauseOpen = false;
				bPauseForced = false;
				GM->RestartMatch();
				return true;
			}
			if (PauseControlsRect.IsInside(P))
			{
				OpenOptions(0);
				return true;
			}
			if (PauseSurrenderRect.GetSize().X > 1.f && PauseSurrenderRect.IsInside(P))
			{
				if (Now() < PauseSurrenderConfirmUntil)
				{
					PauseSurrenderConfirmUntil = -100.0;
					bPauseOpen = false;
					bPauseForced = false;
					if (AKWPlayerController* KWPC = GetKWController())
					{
						KWPC->RequestSurrender();
					}
				}
				else
				{
					PauseSurrenderConfirmUntil = Now() + 4.0;
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
					{
						Audio->PlayUiSfx(TEXT("ui_click"));
					}
				}
				return true;
			}
			if (PauseMainMenuRect.IsInside(P))
			{
				bPauseOpen = false;
				bPauseForced = false;
				if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
				{
					Online->MarkMatchEndedCleanly();
					if (GS && GS->GetSessionTransport() == EKWSessionTransport::Online)
					{
						Online->bReturnToOnlineTab = true;
					}
				}
				if (GM)
				{
					GM->ReturnToMainMenu();
				}
				else if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
				{
					Lan->ReturnToLocalMainMenu(this, MenuSelectedClass, MenuKillLimit, MenuTeamSize);
				}
				return true;
			}
#if !(defined(PLATFORM_WASM) && PLATFORM_WASM)
			if (PauseQuitRect.GetSize().X > 1.f && PauseQuitRect.IsInside(P))
			{
				QuitApplication();
				return true;
			}
#endif
		}
		return true;
	}

	// Post-match end screen CTAs
	if (bEnded)
	{
		if (Button == EKeys::LeftMouseButton)
		{
			if (EndPlayAgainRect.IsInside(P) && GM)
			{
				GM->RestartMatch();
				return true;
			}
			if (EndMainMenuRect.IsInside(P))
			{
				if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
				{
					Online->MarkMatchEndedCleanly();
					if (GS && GS->GetSessionTransport() == EKWSessionTransport::Online)
					{
						Online->bReturnToOnlineTab = true;
					}
				}
				if (GM)
				{
					GM->ReturnToMainMenu();
				}
				else if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
				{
					Lan->ReturnToLocalMainMenu(this, MenuSelectedClass, MenuKillLimit, MenuTeamSize);
				}
				return true;
			}
		}
		return true;
	}

	// Live In-Game Chat click handling (channel pill, Send button, inside panel keeps focus; click outside closes & falls through)
	if (IsMatchChatOpen())
	{
		if (Button == EKeys::LeftMouseButton)
		{
			if (MatchChatChannelRect.GetSize().X > 1.f && MatchChatChannelRect.IsInside(P))
			{
				bMatchChatTeamOnly = !bMatchChatTeamOnly;
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
				return true;
			}
			if (MatchChatSendRect.GetSize().X > 1.f && MatchChatSendRect.IsInside(P))
			{
				SubmitMatchChat();
				return true;
			}
			if (MatchChatPanelRect.GetSize().X > 1.f && MatchChatPanelRect.IsInside(P))
			{
				return true;
			}
		}
		else if (MatchChatPanelRect.GetSize().X > 1.f && MatchChatPanelRect.IsInside(P))
		{
			return true;
		}
		CloseMatchChat(false);
	}

	// Active team surrender vote YES / NO buttons
	if (Button == EKeys::LeftMouseButton && GS && GS->IsSurrenderVoteActive())
	{
		if (SurrenderYesRect.GetSize().X > 1.f && SurrenderYesRect.IsInside(P))
		{
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
			if (AKWPlayerController* KWPC = GetKWController()) { KWPC->RequestSurrenderVote(true); }
			return true;
		}
		if (SurrenderNoRect.GetSize().X > 1.f && SurrenderNoRect.IsInside(P))
		{
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
			if (AKWPlayerController* KWPC = GetKWController()) { KWPC->RequestSurrenderVote(false); }
			return true;
		}
	}

	// Live match music ("PC Worth Master") ON/OFF toggle pill on Top HUD
	if (Button == EKeys::LeftMouseButton && BattleRockToggleRect.GetSize().X > 1.f && BattleRockToggleRect.IsInside(P))
	{
		if (UKWSettingsSubsystem* Settings = UKWSettingsSubsystem::Get(this))
		{
			FKWUserSettingsData Data = Settings->GetData();
			Data.bBattleRockMusic = !Data.bBattleRockMusic;
			Settings->ApplySettings(Data, true, false);
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayUiSfx(TEXT("ui_click"));
			}
			if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
			{
				Ev->Toast(Data.bBattleRockMusic
					? NSLOCTEXT("KW", "RockOnToast", "PC Worth Music: ON")
					: NSLOCTEXT("KW", "RockOffToast", "PC Worth Music: OFF  (Classic Arena Music)"));
			}
		}
		return true;
	}

	// Clickable TAB: STATUS & BUILDS toggle pill on Top HUD
	if (Button == EKeys::LeftMouseButton && ScoreboardToggleRect.GetSize().X > 1.f && ScoreboardToggleRect.IsInside(P))
	{
		ToggleScoreboard();
		return true;
	}

	// Scoreboard / Game Status modal click handling (click X to close; swallow clicks inside board)
	if ((bScoreboardOpen || bScoreboardForced) && !bEnded && ScoreboardPanelRect.GetSize().X > 1.f)
	{
		if (Button == EKeys::LeftMouseButton && ScoreboardCloseRect.GetSize().X > 1.f && ScoreboardCloseRect.IsInside(P))
		{
			bScoreboardOpen = false;
			bScoreboardForced = false;
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
			return true;
		}
		if (ScoreboardPanelRect.IsInside(P))
		{
			return true;
		}
	}

	// Spectator broadcast controls (top bar hero portraits + top-left camera toolbar)
	const bool bSpec = IsSpectating();
	if (!bSpec && Button == EKeys::LeftMouseButton)
	{
		if (AKWPlayerController* KWPC = GetKWController())
		{
			const uint8 MyTeam = GetViewerTeam();
			for (int32 I = 0; I < TopBarHeroRects.Num(); ++I)
			{
				if (TopBarHeroRects[I].IsInside(P) && TopBarHeroPtrs.IsValidIndex(I) && TopBarHeroPtrs[I].IsValid())
				{
					AKWHeroCharacter* ClickedHero = TopBarHeroPtrs[I].Get();
					if (ClickedHero && ClickedHero->GetTeam() == MyTeam)
					{
						KWPC->CenterCameraOnTeamHero(ClickedHero);
						return true;
					}
				}
			}
		}
	}
	if (bSpec && Button == EKeys::LeftMouseButton)
	{
		if (AKWPlayerController* KWPC = GetKWController())
		{
			for (int32 I = 0; I < TopBarHeroRects.Num(); ++I)
			{
				if (TopBarHeroRects[I].IsInside(P) && TopBarHeroPtrs.IsValidIndex(I) && TopBarHeroPtrs[I].IsValid())
				{
					KWPC->SpectateHero(TopBarHeroPtrs[I].Get(), true);
					return true;
				}
			}
			if (SpecPrevRect.IsInside(P))
			{
				KWPC->SpectateCycleHero(-1);
				return true;
			}
			if (SpecNextRect.IsInside(P))
			{
				KWPC->SpectateCycleHero(1);
				return true;
			}
			if (SpecFollowRect.IsInside(P))
			{
				if (AKWHeroCharacter* Target = KWPC->GetSpectatedHero())
				{
					KWPC->SpectateHero(Target, true);
				}
				return true;
			}
			if (SpecFreeRect.IsInside(P))
			{
				KWPC->SpectateFreeCam();
				return true;
			}
			if (SpecCenterRect.IsInside(P))
			{
				KWPC->SpectateCenterArena();
				return true;
			}
			if (HeroCardRect.IsInside(P))
			{
				return true; // swallow clicks on Spectator Camera Card background
			}
		}
	}

	// modal panels first
	if (!bSpec && bShopOpen && ShopPanelRect.IsInside(P))
	{
		// Check owned-inventory sell strip inside Armory Shop (both LMB and RMB sell cleanly)
		for (int32 I = 0; I < 6; ++I)
		{
			if (ShopInvSlotRects[I].IsInside(P))
			{
				AKWHeroCharacter* H = GetViewHero();
				UKWItemComponent* Items = H ? H->GetItems() : nullptr;
				const FName SlotId = Items ? Items->GetItemInSlot(I) : NAME_None;
				const FKWItemDef* Def = UKWItemData::Find(SlotId);
				if (Items && Def)
				{
					if (!Items->IsInShopRange())
					{
						ShopMessage = TEXT("Not in shop range (return to base or secret shop to sell)");
					}
					else
					{
						const int32 Refund = Items->GetSellValue(I);
						if (AKWPlayerController* KWPC = GetKWController())
						{
							KWPC->RequestSellItem(I);
						}
						else
						{
							Items->SellItem(I);
						}
						ShopMessage = FString::Printf(TEXT("Sold %s for +%s g"), *Def->DisplayName.ToString(), *FormatNum((float)Refund));
					}
					ShopMessageTime = Now();
				}
				return true;
			}
		}
		if (Button == EKeys::LeftMouseButton)
		{
			if (ShopCloseRect.IsInside(P))
			{
				bShopOpen = false;
				return true;
			}
			if (ShopScrollUpRect.GetSize().X > 1.f && ShopScrollUpRect.IsInside(P))
			{
				ShopScrollRow = FMath::Max(0, ShopScrollRow - 2);
				return true;
			}
			if (ShopScrollDownRect.GetSize().X > 1.f && ShopScrollDownRect.IsInside(P))
			{
				ShopScrollRow = FMath::Min(ShopMaxScrollRow, ShopScrollRow + 2);
				return true;
			}
			for (int32 I = 0; I < ShopTabRects.Num(); ++I)
			{
				if (ShopTabRects[I].IsInside(P))
				{
					ShopTab = I;
					ShopScrollRow = 0;
					return true;
				}
			}
			for (int32 I = 0; I < ShopRowRects.Num(); ++I)
			{
				if (ShopRowRects[I].IsInside(P) && ShopRowIds.IsValidIndex(I))
				{
					AKWHeroCharacter* H = GetViewHero();
					UKWItemComponent* Items = H ? H->GetItems() : nullptr;
					const FKWItemDef* Def = UKWItemData::Find(ShopRowIds[I]);
					if (Items && Def)
					{
						const int32 OwnedCoreSlot = Def->bIsCoreUpgradeable ? Items->FindSlot(Def->Id) : INDEX_NONE;
						if (OwnedCoreSlot != INDEX_NONE)
						{
							const int32 CurLvl = Items->GetSlotLevel(OwnedCoreSlot);
							if (CurLvl >= Def->MaxUpgradeLevel)
							{
								ShopMessage = FString::Printf(TEXT("%s is already MAX LV %d!"), *Def->DisplayName.ToString(), Def->MaxUpgradeLevel);
							}
							else
							{
								const FText UpgBlocker = Items->GetUpgradeBlocker(OwnedCoreSlot);
								if (UpgBlocker.IsEmpty())
								{
									const int32 NextLvl = CurLvl + 1;
									if (AKWPlayerController* KWPC = GetKWController())
									{
										KWPC->RequestUpgradeItemSlot(OwnedCoreSlot);
									}
									else
									{
										Items->UpgradeSlot(OwnedCoreSlot);
									}
									ShopMessage = FString::Printf(TEXT("Upgraded %s to LV %d!"), *Def->DisplayName.ToString(), NextLvl);
								}
								else
								{
									ShopMessage = UpgBlocker.ToString();
								}
							}
							ShopMessageTime = Now();
							return true;
						}
						const FText Blocker = Items->GetBuyBlocker(Def->Id);
						if (Blocker.IsEmpty())
						{
							if (AKWPlayerController* KWPC = GetKWController())
							{
								KWPC->RequestBuyItem(Def->Id);
							}
							else
							{
								Items->BuyItem(Def->Id);
							}
							ShopMessage = FString::Printf(TEXT("Purchased %s"), *Def->DisplayName.ToString());
						}
						else
						{
							ShopMessage = Blocker.ToString();
						}
						ShopMessageTime = Now();
					}
					return true;
				}
			}
		}
		return true; // swallow clicks on the panel
	}
	// Start-of-game Recommended PC Build Guide (1-click direct buy, works seamlessly while alive OR dead!)
	if (!bSpec)
	{
		if (bBuildGuideOpen && BuildGuidePanelRect.GetSize().X > 1.f && BuildGuidePanelRect.IsInside(P))
		{
			if (Button == EKeys::LeftMouseButton)
			{
				if (BuildGuideCloseRect.IsInside(P))
				{
					bBuildGuideOpen = false;
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					return true;
				}
				for (int32 I = 0; I < BuildGuideRowRects.Num(); ++I)
				{
					if (BuildGuideRowRects[I].IsInside(P) && BuildGuideRowIds.IsValidIndex(I))
					{
						AKWHeroCharacter* H = GetViewHero();
						UKWItemComponent* Items = H ? H->GetItems() : nullptr;
						const FName ItemId = BuildGuideRowIds[I];
						const FKWItemDef* Def = UKWItemData::Find(ItemId);
						if (Items && Def)
						{
							const int32 OwnedCoreSlot = Def->bIsCoreUpgradeable ? Items->FindSlot(ItemId) : INDEX_NONE;
							if (OwnedCoreSlot != INDEX_NONE && Items->GetSlotLevel(OwnedCoreSlot) < Def->MaxUpgradeLevel)
							{
								const FText UpgBlocker = Items->GetUpgradeBlocker(OwnedCoreSlot);
								if (UpgBlocker.IsEmpty())
								{
									const int32 NextLvl = Items->GetSlotLevel(OwnedCoreSlot) + 1;
									if (AKWPlayerController* KWPC = GetKWController())
									{
										KWPC->RequestUpgradeItemSlot(OwnedCoreSlot);
									}
									else
									{
										Items->UpgradeSlot(OwnedCoreSlot);
									}
									ShopMessage = FString::Printf(TEXT("Upgraded %s to LV %d!"), *Def->DisplayName.ToString(), NextLvl);
								}
								else
								{
									if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
									{
										Ev->Toast(UpgBlocker);
									}
									ShopMessage = UpgBlocker.ToString();
								}
								ShopMessageTime = Now();
								return true;
							}
							if (Items->HasItemOrUpgrade(ItemId))
							{
								if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
								{
									Ev->Toast(FText::Format(NSLOCTEXT("KW", "GuideAlreadyOwned", "{0} already owned!"), Def->DisplayName));
								}
								return true;
							}
							const FText Blocker = Items->GetBuyBlocker(ItemId);
							if (Blocker.IsEmpty())
							{
								if (AKWPlayerController* KWPC = GetKWController())
								{
									KWPC->RequestBuyItem(ItemId);
								}
								else
								{
									Items->BuyItem(ItemId);
								}
								ShopMessage = FString::Printf(TEXT("Purchased %s"), *Def->DisplayName.ToString());
							}
							else
							{
								if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
								{
									Ev->Toast(Blocker);
								}
								ShopMessage = Blocker.ToString();
							}
							ShopMessageTime = Now();
						}
						return true;
					}
				}
			}
			return true; // swallow clicks inside build guide panel
		}
		if (!bBuildGuideOpen && BuildGuideToggleRect.GetSize().X > 1.f && BuildGuideToggleRect.IsInside(P) && Button == EKeys::LeftMouseButton)
		{
			bBuildGuideOpen = true;
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
			return true;
		}
	}
	if (!bSpec && ShopButtonRect.IsInside(P) && Button == EKeys::LeftMouseButton)
	{
		ToggleShop();
		return true;
	}
	// Bottom-right HUD inventory slots: RMB sells item (70% refund in shop range); LMB uses active item.
	if (!bSpec)
	for (int32 I = 0; I < 6; ++I)
	{
		if (InventorySlotRects[I].IsInside(P))
		{
			AKWHeroCharacter* H = GetViewHero();
			UKWItemComponent* Items = H ? H->GetItems() : nullptr;
			const FName SlotId = Items ? Items->GetItemInSlot(I) : NAME_None;
			const FKWItemDef* Def = UKWItemData::Find(SlotId);
			if (Items && Def)
			{
				if (Button == EKeys::RightMouseButton)
				{
					if (!Items->IsInShopRange())
					{
						if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
						{
							Ev->Toast(NSLOCTEXT("KW", "HudSellRange", "Not in shop range (return to base to sell)"));
						}
						ShopMessage = TEXT("Not in shop range (return to base to sell)");
						ShopMessageTime = Now();
					}
					else
					{
						const int32 Refund = Items->GetSellValue(I);
						if (AKWPlayerController* KWPC = GetKWController())
						{
							KWPC->RequestSellItem(I);
						}
						else
						{
							Items->SellItem(I);
						}
						ShopMessage = FString::Printf(TEXT("Sold %s for +%s g"), *Def->DisplayName.ToString(), *FormatNum((float)Refund));
						ShopMessageTime = Now();
					}
					return true;
				}
				if (Button == EKeys::LeftMouseButton && !bShopOpen && !Def->ActiveId.IsNone())
				{
					if (AKWPlayerController* KWPC = GetKWController())
					{
						if (Def->ActiveId == TEXT("blink"))
						{
							KWPC->BeginItemTargeting(I);
						}
						else if (Def->ActiveId == TEXT("place_ward"))
						{
							KWPC->RequestUseItemSlotAt(I, false, FVector::ZeroVector);
						}
						else
						{
							FVector Ground = FVector::ZeroVector;
							const bool bHasG = KWPC->GetCursorGround(Ground);
							KWPC->RequestUseItemSlotAt(I, bHasG, Ground);
						}
					}
					return true;
				}
			}
			if (Button == EKeys::RightMouseButton || bShopOpen)
			{
				return true;
			}
		}
	}
	// Pokémon UNITE interactive buttons: floating [X] SCORE prompt, Base Jump Pad 3-lane launch bar, and Console Energy Gauge
	if (!bSpec && !bShopOpen && Button == EKeys::LeftMouseButton)
	{
		if (AKWPlayerController* KWPC = GetKWController())
		{
			if (UniteScorePromptRect.GetSize().X > 1.f && UniteScorePromptRect.IsInside(P))
			{
				KWPC->RequestStartScoreChannel();
				if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
				return true;
			}
			for (int32 I = 0; I < 3; ++I)
			{
				if (JumpPadBtnRects[I].GetSize().X > 1.f && JumpPadBtnRects[I].IsInside(P))
				{
					KWPC->RequestLaunchJumpPad(I);
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
					return true;
				}
			}
			if (UniteEnergyGaugeRect.GetSize().X > 1.f && UniteEnergyGaugeRect.IsInside(P))
			{
				const AKWHeroCharacter* H = GetViewHero();
				if (H && !H->IsDead() && !H->IsScoring() && H->GetCarriedEnergy() > 0 && H->FindScorableEnemyGoal(nullptr) != nullptr)
				{
					KWPC->RequestStartScoreChannel();
					if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
				}
				return true;
			}
		}
	}
	// Clicking a bottom-console skill [+] badge immediately levels up that skill; clicking the tile casts (or levels up if unlearned/Ctrl-held).
	if (!bSpec && Button == EKeys::LeftMouseButton && !bShopOpen)
	{
		if (AKWPlayerController* KWPC = GetKWController())
		{
			AKWHeroCharacter* H = GetViewHero();
			const bool bCtrl = KWPC->IsInputKeyDown(EKeys::LeftControl) || KWPC->IsInputKeyDown(EKeys::RightControl);
			for (int32 I = 0; I < 6; ++I)
			{
				if (SkillPlusRects[I].IsInside(P))
				{
					const EKWSkillSlot Slot = KWSlotFromIndex(I);
					if (H && H->GetSkillPoints() > 0 && H->CanLevelSkill(Slot))
					{
						KWPC->RequestLevelUpSkill(Slot);
						return true;
					}
				}
			}
			for (int32 I = 0; I < 6; ++I)
			{
				if (SkillSlotRects[I].IsInside(P))
				{
					const EKWSkillSlot Slot = KWSlotFromIndex(I);
					if (H && (bCtrl || (H->GetSkillRank(Slot) <= 0 && H->GetSkillPoints() > 0 && H->CanLevelSkill(Slot))))
					{
						KWPC->RequestLevelUpSkill(Slot);
					}
					else
					{
						KWPC->BeginSkillTargeting(Slot, false);
					}
					return true;
				}
			}
			if (FlashChipRect.IsInside(P))
			{
				KWPC->BeginSkillTargeting(EKWSkillSlot::FlashStep, false);
				return true;
			}
		}
	}
	if (!bSpec && HeroCardRect.IsInside(P) && Button == EKeys::LeftMouseButton)
	{
		// spec §10: clicking the F1 hero card selects & centres/follows the hero
		AKWPlayerController* PC = GetKWController();
		AKWCameraPawn* Cam = PC ? PC->GetCameraPawn() : nullptr;
		if (AKWHeroCharacter* H = GetViewHero())
		{
			if (PC) { PC->SelectUnit(H); }
			if (Cam)
			{
				Cam->SetFollowTarget(H);
				Cam->SetSoftFollow(true);
				Cam->CenterOnActor(H, !GetSettingsData().bEnableSmoothCamera);
			}
		}
		return true;
	}
	if (GetSettingsData().bShowMinimap && MinimapRect.IsInside(P))
	{
		if (Button == EKeys::LeftMouseButton)
		{
			if (AKWPlayerController* PC = GetKWController())
			{
				if (AKWCameraPawn* Cam = PC->GetCameraPawn())
				{
					Cam->SetLocked(false);
					Cam->SetSoftFollow(false);
					Cam->CenterOn(MinimapToWorld(P), false);
				}
			}
			bMinimapDrag = true;
			bOutCapture = true;
			return true;
		}
		return false;
	}
	return false;
}

void AKWHUD::HandleMouseMove(FVector2f P)
{
	MouseRef = P;
	if (IsOptionsOpen() && OptionsDragSlider != INDEX_NONE)
	{
		HandleOptionsMouseMove(P);
		return;
	}
	if (bMinimapDrag)
	{
		FVector2f C(FMath::Clamp(P.X, MinimapRect.Min.X, MinimapRect.Max.X), FMath::Clamp(P.Y, MinimapRect.Min.Y, MinimapRect.Max.Y));
		if (AKWPlayerController* PC = GetKWController())
		{
			if (AKWCameraPawn* Cam = PC->GetCameraPawn())
			{
				Cam->CenterOn(MinimapToWorld(C), true);
			}
		}
	}
}

void AKWHUD::HandleMouseUp()
{
	bMinimapDrag = false;
	HandleOptionsMouseUp();
}

bool AKWHUD::HandleMouseWheel(FVector2f P, float Delta)
{
	if (IsMatchChatOpen() && MatchChatPanelRect.GetSize().X > 1.f && MatchChatPanelRect.IsInside(P))
	{
		const int32 Step = Delta > 0.f ? 2 : (Delta < 0.f ? -2 : 0);
		MatchChatScrollOffset = FMath::Clamp(MatchChatScrollOffset + Step, 0, FMath::Max(0, MatchChatLines.Num() * 2));
		return true;
	}
	if (bShopOpen && ShopPanelRect.IsInside(P))
	{
		if (ShopMaxScrollRow > 0)
		{
			const int32 Step = Delta > 0.f ? -1 : (Delta < 0.f ? 1 : 0);
			ShopScrollRow = FMath::Clamp(ShopScrollRow + Step, 0, ShopMaxScrollRow);
		}
		return true;
	}
	if (IsInMainMenu() || IsInRoomLobby() || IsInHeroSelect() || IsPauseMenuOpen() || IsOptionsOpen() || bControlsOpen
		|| (IsScoreboardOpen() && ScoreboardPanelRect.IsInside(P))
		|| (bShopOpen && ShopPanelRect.IsInside(P))
		|| (!IsSpectating() && bBuildGuideOpen && BuildGuidePanelRect.GetSize().X > 1.f && BuildGuidePanelRect.IsInside(P)))
	{
		return true;
	}
	if (GetSettingsData().bShowMinimap && MinimapRect.GetSize().X > 4.f && MinimapRect.IsInside(P))
	{
		ZoomMinimapAt(P, Delta);
		return true;
	}
	return false;
}

bool AKWHUD::HandleKeyChar(TCHAR Ch)
{
	if (!WantsKeyboardFocus())
	{
		return false;
	}
	if (IsMatchChatOpen())
	{
		// Printable ASCII only (excludes Backspace=8 emitted by UE 5.9 Wasm alongside OnKeyDown).
		if (Ch >= 32 && Ch < 127 && MatchChatInput.Len() < 140)
		{
			MatchChatInput.AppendChar(Ch);
			if (Ch == TEXT(' '))
			{
				if (MatchChatInput.Equals(TEXT("/all "), ESearchCase::IgnoreCase) || MatchChatInput.Equals(TEXT("/a "), ESearchCase::IgnoreCase))
				{
					bMatchChatTeamOnly = false;
					MatchChatInput.Reset();
				}
				else if (MatchChatInput.Equals(TEXT("/team "), ESearchCase::IgnoreCase) || MatchChatInput.Equals(TEXT("/t "), ESearchCase::IgnoreCase))
				{
					bMatchChatTeamOnly = true;
					MatchChatInput.Reset();
				}
			}
		}
		return true;
	}
	if ((IsInRoomLobby() || IsInHeroSelect()) && bLobbyChatFocused)
	{
		if (Ch >= 32 && Ch < 127 && LobbyChatInput.Len() < 110)
		{
			LobbyChatInput.AppendChar(Ch);
			return true;
		}
		return false;
	}
	if (IsInHeroSelect() && bHeroSearchFocused)
	{
		const bool bSearchChar = (Ch >= TEXT('a') && Ch <= TEXT('z')) || (Ch >= TEXT('A') && Ch <= TEXT('Z')) || (Ch >= TEXT('0') && Ch <= TEXT('9')) || Ch == TEXT(' ');
		if (bSearchChar && HeroSearchInput.Len() < 24)
		{
			HeroSearchInput.AppendChar(Ch);
			return true;
		}
		return false;
	}
	if (IsInMainMenu() && MenuModeTab == 2 && bRoomPassPromptOpen)
	{
		// Modal prompt: swallow every typed char; only room-password characters are kept (max 24)
		if (UKWOnlineSubsystem::IsAllowedRoomPasswordChar(Ch) && RoomPassPromptInput.Len() < UKWOnlineSubsystem::RoomPasswordMaxLen)
		{
			RoomPassPromptInput.AppendChar(Ch);
			RoomPassPromptLocalError.Reset();
			if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				if (!Online->IsRoomJoinPending())
				{
					Online->ClearRoomJoinError();
				}
			}
		}
		return true;
	}
	if (IsInMainMenu() && MenuModeTab == 2 && bOnlineHostPassFocused)
	{
		if (UKWOnlineSubsystem::IsAllowedRoomPasswordChar(Ch) && OnlineHostPassInput.Len() < UKWOnlineSubsystem::RoomPasswordMaxLen)
		{
			OnlineHostPassInput.AppendChar(Ch);
			OnlineHostPassError.Reset();
			return true;
		}
		return false;
	}
	if (IsInMainMenu() && MenuModeTab == 2 && bOnlineServerFocused)
	{
		const bool bUrlChar = (Ch >= TEXT('0') && Ch <= TEXT('9'))
			|| (Ch >= TEXT('a') && Ch <= TEXT('z'))
			|| (Ch >= TEXT('A') && Ch <= TEXT('Z'))
			|| Ch == TEXT(':') || Ch == TEXT('/') || Ch == TEXT('.') || Ch == TEXT('-') || Ch == TEXT('_');
		if (bUrlChar && OnlineServerInput.Len() < 96)
		{
			OnlineServerInput.AppendChar(Ch);
			return true;
		}
		return false;
	}
	if (IsInMainMenu() && MenuModeTab == 1 && bLanIpFocused)
	{
		const bool bAllowed = (Ch >= TEXT('0') && Ch <= TEXT('9'))
			|| (Ch >= TEXT('a') && Ch <= TEXT('z'))
			|| (Ch >= TEXT('A') && Ch <= TEXT('Z'))
			|| Ch == TEXT('.') || Ch == TEXT(':') || Ch == TEXT('-');
		if (bAllowed && LanIpInput.Len() < 48)
		{
			LanIpInput.AppendChar(Ch);
			return true;
		}
	}
	return false;
}

bool AKWHUD::HandleKeyDown(const FKey& Key)
{
	if (IsOptionsOpen() && OptionsRebindIndex != INDEX_NONE)
	{
		return HandleOptionsKeyDown(Key);
	}
	if (!WantsKeyboardFocus())
	{
		if ((Key == EKeys::Enter || Key == EKeys::Virtual_Accept) && CanUseMatchChat() && (Now() - LastMatchChatCloseTime > 0.15))
		{
			const APlayerController* PC = GetOwningPlayerController();
			const bool bShift = PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
			OpenMatchChat(bShift);
			return true;
		}
		const FKWUserSettingsData& Settings = GetSettingsData();
		const FKey TabKey = Settings.ScoreboardKey.IsValid() ? Settings.ScoreboardKey : EKeys::Tab;
		if (Key == TabKey && !IsInMainMenu() && !IsInRoomLobby() && !IsInHeroSelect() && !IsEndScreenVisible() && !IsPauseMenuOpen() && !IsOptionsOpen())
		{
			ToggleScoreboard();
			return true;
		}
		return false;
	}
	if (IsMatchChatOpen())
	{
		const APlayerController* PC = GetOwningPlayerController();
		const bool bCtrl = PC && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl));
		if (Key == EKeys::BackSpace)
		{
			if (bCtrl)
			{
				MatchChatInput.Reset();
			}
			else if (MatchChatInput.Len() > 0)
			{
				MatchChatInput.LeftChopInline(1);
			}
			return true;
		}
		if (Key == EKeys::Tab)
		{
			bMatchChatTeamOnly = !bMatchChatTeamOnly;
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayUiSfx(TEXT("ui_click"));
			}
			return true;
		}
#if !UE_SERVER
		if (bCtrl && Key == EKeys::V)
		{
			FString Clip;
			FPlatformApplicationMisc::ClipboardPaste(Clip);
			for (TCHAR C : Clip)
			{
				if (C >= 32 && C < 127 && MatchChatInput.Len() < 140)
				{
					MatchChatInput.AppendChar(C);
				}
			}
			return true;
		}
#endif
		if (Key == EKeys::Enter || Key == EKeys::Virtual_Accept)
		{
			if (Now() - LastMatchChatOpenTime >= 0.08)
			{
				SubmitMatchChat();
			}
			return true;
		}
		if (Key == EKeys::Escape)
		{
			CloseMatchChat(false);
			return true;
		}
		// Consume all other keys while typing so Q/W/E/D/R/F/A/S/B/G/N/Space/1-6 never fire gameplay actions!
		return true;
	}
	if ((IsInRoomLobby() || IsInHeroSelect()) && bLobbyChatFocused)
	{
		if (Key == EKeys::BackSpace)
		{
			if (LobbyChatInput.Len() > 0) { LobbyChatInput.LeftChopInline(1); }
			return true;
		}
		if (Key == EKeys::Enter || Key == EKeys::Virtual_Accept)
		{
			if (!LobbyChatInput.TrimStartAndEnd().IsEmpty())
			{
				if (AKWPlayerController* KWPC = GetKWController())
				{
					KWPC->RequestLobbySendChat(LobbyChatInput);
				}
				LobbyChatInput.Reset();
			}
			return true;
		}
		if (Key == EKeys::Escape)
		{
			bLobbyChatFocused = false;
			return true;
		}
		return false;
	}
	if (IsInHeroSelect() && bHeroSearchFocused)
	{
		if (Key == EKeys::BackSpace)
		{
			if (HeroSearchInput.Len() > 0) { HeroSearchInput.LeftChopInline(1); }
			return true;
		}
		if (Key == EKeys::Escape || Key == EKeys::Enter)
		{
			bHeroSearchFocused = false;
			return true;
		}
		return false;
	}
	if (IsInMainMenu() && MenuModeTab == 2 && (bRoomPassPromptOpen || bOnlineHostPassFocused))
	{
		// Room password typing (locked-room prompt has priority over the HOST CUSTOM LOBBY password box)
		FString& PassInput = bRoomPassPromptOpen ? RoomPassPromptInput : OnlineHostPassInput;
		const APlayerController* PC = GetOwningPlayerController();
		const bool bCtrl = PC && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl));
		if (Key == EKeys::BackSpace)
		{
			if (bCtrl)
			{
				PassInput.Reset();
			}
			else if (PassInput.Len() > 0)
			{
				PassInput.LeftChopInline(1);
			}
			return true;
		}
#if !UE_SERVER
		if (bCtrl && Key == EKeys::V)
		{
			FString Clip;
			FPlatformApplicationMisc::ClipboardPaste(Clip);
			for (TCHAR C : Clip)
			{
				if (UKWOnlineSubsystem::IsAllowedRoomPasswordChar(C) && PassInput.Len() < UKWOnlineSubsystem::RoomPasswordMaxLen)
				{
					PassInput.AppendChar(C);
				}
			}
			return true;
		}
#endif
		if (Key == EKeys::Enter || Key == EKeys::Virtual_Accept)
		{
			if (bRoomPassPromptOpen)
			{
				SubmitRoomPassPrompt();
			}
			else
			{
				bOnlineHostPassFocused = false;
			}
			return true;
		}
		if (Key == EKeys::Escape)
		{
			if (bRoomPassPromptOpen)
			{
				CloseRoomPassPrompt();
			}
			else
			{
				bOnlineHostPassFocused = false;
			}
			return true;
		}
		// The modal prompt consumes every other key; the host box lets them through like the URL box
		return bRoomPassPromptOpen;
	}
	if (IsInMainMenu() && MenuModeTab == 2 && bOnlineServerFocused)
	{
		const APlayerController* PC = GetOwningPlayerController();
		const bool bCtrl = PC && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl));
		if (Key == EKeys::BackSpace)
		{
			if (bCtrl)
			{
				OnlineServerInput.Reset();
			}
			else if (OnlineServerInput.Len() > 0)
			{
				OnlineServerInput.LeftChopInline(1);
			}
			return true;
		}
#if !UE_SERVER
		if (bCtrl && Key == EKeys::V)
		{
			FString Clip;
			FPlatformApplicationMisc::ClipboardPaste(Clip);
			FString Clean;
			Clean.Reserve(FMath::Min(96, Clip.Len()));
			for (TCHAR C : Clip)
			{
				const bool bOk = (C >= TEXT('0') && C <= TEXT('9'))
					|| (C >= TEXT('a') && C <= TEXT('z'))
					|| (C >= TEXT('A') && C <= TEXT('Z'))
					|| C == TEXT(':') || C == TEXT('/') || C == TEXT('.') || C == TEXT('-') || C == TEXT('_');
				if (bOk && Clean.Len() < 96)
				{
					Clean.AppendChar(C);
				}
			}
			if (!Clean.IsEmpty())
			{
				OnlineServerInput = Clean;
			}
			return true;
		}
#endif
		if (Key == EKeys::Enter || Key == EKeys::Virtual_Accept)
		{
			bOnlineServerFocused = false;
			if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				const FString Trimmed = OnlineServerInput.TrimStartAndEnd();
				if (!Trimmed.IsEmpty() && !Trimmed.Equals(Online->GetServerApiUrl(), ESearchCase::IgnoreCase))
				{
					Online->SetServerApiUrl(Trimmed, true);
					OnlineServerInput = Online->GetServerApiUrl();
				}
				else
				{
					Online->PingServer();
					Online->RefreshRooms();
				}
			}
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
			return true;
		}
		if (Key == EKeys::Escape)
		{
			bOnlineServerFocused = false;
			return true;
		}
		return false;
	}
	if (IsInMainMenu() && MenuModeTab == 1 && bLanIpFocused)
	{
		if (Key == EKeys::BackSpace)
		{
			if (LanIpInput.Len() > 0)
			{
				LanIpInput.LeftChopInline(1);
			}
			return true;
		}
		if (Key == EKeys::Enter || Key == EKeys::Virtual_Accept)
		{
			bLanIpFocused = false;
			if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				if (Online->IsInMatchmakingQueue())
				{
					Online->CancelMatchmakingQueue();
				}
			}
			if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
			{
				bMenuForced = false;
				Lan->JoinLanMatch(GetOwningPlayerController(), LanIpInput, MenuSelectedClass, MenuLanPreferredTeam);
			}
			return true;
		}
		if (Key == EKeys::Escape)
		{
			bLanIpFocused = false;
			return true;
		}
	}
	return false;
}

void AKWHUD::OpenRoomPassPrompt(const FString& RoomId, const FString& RoomName, bool bSpectate)
{
	UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	if (!Online || RoomId.IsEmpty())
	{
		return;
	}
	if (Online->bIsConnecting)
	{
		Online->SetStatus(TEXT("Already creating or joining an online match..."));
		return;
	}
	Online->CancelLockedRoomJoin();
	bRoomPassPromptOpen = true;
	bRoomPassPromptSpectate = bSpectate;
	bRoomPassPromptVisible = false;
	RoomPassPromptRoomId = RoomId;
	RoomPassPromptRoomName = RoomName;
	RoomPassPromptInput.Reset();
	RoomPassPromptLocalError.Reset();
	bOnlineServerFocused = false;
	bOnlineHostPassFocused = false;
	bLanIpFocused = false;
}

void AKWHUD::CloseRoomPassPrompt()
{
	if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
	{
		Online->CancelLockedRoomJoin();
	}
	bRoomPassPromptOpen = false;
	bRoomPassPromptVisible = false;
	RoomPassPromptRoomId.Reset();
	RoomPassPromptRoomName.Reset();
	RoomPassPromptInput.Reset();
	RoomPassPromptLocalError.Reset();
	RoomPassPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	RoomPassInputRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	RoomPassShowRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	RoomPassJoinRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	RoomPassCancelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
}

void AKWHUD::SubmitRoomPassPrompt()
{
	UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	if (!bRoomPassPromptOpen || !Online || Online->IsRoomJoinPending())
	{
		return;
	}
	if (RoomPassPromptInput.IsEmpty() || !UKWOnlineSubsystem::IsValidRoomPassword(RoomPassPromptInput))
	{
		RoomPassPromptLocalError = TEXT("Password must be 4-24 characters.");
		return;
	}
	RoomPassPromptLocalError.Reset();
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("lobby_join")); }
	if (Online->IsInMatchmakingQueue())
	{
		Online->CancelMatchmakingQueue();
	}
	bMenuForced = false;
	Online->JoinLockedRoom(GetOwningPlayerController(), RoomPassPromptRoomId, RoomPassPromptRoomName, MenuSelectedClass,
		bRoomPassPromptSpectate ? 2 : MenuLanPreferredTeam, RoomPassPromptInput);
}

// -------------------------------------------------------------------------------------------------------------- paint

float AKWHUD::GetHudScaleFactor() const
{
	if (IsInRoomLobby() || IsInHeroSelect() || IsInPreMatch() || IsInMainMenu())
	{
		return 1.f;
	}
	int32 Pct = GetSettingsData().HudScale;
#if !UE_BUILD_SHIPPING
	static const int32 TestPct = []() { int32 V = 0; FParse::Value(FCommandLine::Get(), TEXT("KWHudScale="), V); return V; }();
	Pct = TestPct > 0 ? TestPct : Pct;
#endif
	// 100 % draws the 1920x1080 design 1.15x larger, so the small labels can be read.
	constexpr float ReadableScale = 1.15f;
	const float Scale = FMath::Min(1.3f, ReadableScale * FMath::Clamp(Pct, 60, 110) / 100.f); // above 1.3 the top-left card meets the team portraits
	const bool bBigPanel = IsEndScreenVisible() || IsPauseMenuOpen() || IsOptionsOpen() || bShopOpen || bScoreboardOpen || bScoreboardForced;
	return bBigPanel ? FMath::Min(Scale, ReadableScale) : Scale;
}

void AKWHUD::PaintHud(FKWDraw& D)
{
	const double PaintStart = FPlatformTime::Seconds();
	ON_SCOPE_EXIT
	{
		const double Ms = (FPlatformTime::Seconds() - PaintStart) * 1000.0;
		PaintMsAccum += Ms;
		PaintMsMax = FMath::Max(PaintMsMax, Ms);
		++PaintCount;
		if (PaintStart - LastPaintLog > 10.0)
		{
			if (LastPaintLog > 0.0 && PaintCount > 0)
			{
				UE_LOG(LogKWHud, Display, TEXT("KWHUD: paint avg=%.3fms max=%.3fms frames=%d popups=%d feed=%d"),
					PaintMsAccum / PaintCount, PaintMsMax, PaintCount, Popups.FilterByPredicate([](const FPopup& P) { return P.bActive; }).Num(), Feed.Num());
			}
			LastPaintLog = PaintStart;
			PaintMsAccum = 0.0;
			PaintMsMax = 0.0;
			PaintCount = 0;
		}
	};
	UpdateViewProjection(D.Size);
	if (!bArenaGathered)
	{
		GatherArena();
	}
	const AKWGameState* GS = GetKWGameState();
	if (IsInRoomLobby())
	{
		D.L = 4;
		PaintRoomLobby(D);
		if (IsOptionsOpen()) { D.L = 14; PaintOptions(D); }
		return;
	}
	if (IsInHeroSelect())
	{
		D.L = 4;
		PaintHeroSelect(D);
		if (IsOptionsOpen()) { D.L = 14; PaintOptions(D); }
		return;
	}
	if (IsInPreMatch() && GS && (GS->PreMatchStage == EKWPreMatchStage::Loading || GS->PreMatchStage == EKWPreMatchStage::Waiting))
	{
		D.L = 4;
		PaintPreMatchOverlay(D);
		return;
	}
	if (IsInMainMenu())
	{
		D.L = 4;
		PaintMainMenu(D);
		if (IsOptionsOpen())
		{
			D.L = 12;
			PaintOptions(D);
		}
		else if (bControlsOpen)
		{
			D.L = 10;
			PaintControlsOverlay(D);
		}
		else if (bRoomPassPromptOpen && MenuModeTab == 2)
		{
			D.L = 10;
			PaintRoomPassPrompt(D);
		}
		return;
	}

	const bool bEnded = IsEndScreenVisible();
	const bool bPaused = IsPauseMenuOpen() && !bEnded;
	const bool bOpt = IsOptionsOpen() && !bEnded;
	const FKWUserSettingsData& Settings = GetSettingsData();

	D.L = 0; if (!bEnded && !bPaused && !bOpt) { PaintSkillTargeting(D); } // LoL ground-plane range & aiming indicators
	D.L = 0; if (Settings.bShowOverheadBars) { PaintWorld(D); }           // overhead bars (layers 0-1)
	D.L = 2; if (Settings.bShowDamagePopups) { PaintPopups(D); }          // combat text (layer 2)
	D.L = 3;                       // screen panels (3-5)
	if (Settings.bShowMinimap)
	{
		PaintMinimap(D);
	}
	else
	{
		MinimapRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	D.L = 3; PaintConsole(D);
	D.L = 3; PaintInventory(D);
	D.L = 3; PaintTopBar(D);
	D.L = 3; PaintKillFeed(D);
	D.L = 3; PaintHeroCard(D);
	D.L = 3; PaintNetStatusBadge(D);
	D.L = 5; PaintPingMarkers(D);     // team pings: world badges + minimap markers
	const bool bTab = !bPaused && !bOpt && (bScoreboardForced || bScoreboardOpen);
	const bool bModal = bPaused || bOpt || bTab || (bShopOpen && !bEnded);
	D.L = 6; if (!bEnded && !bModal) { PaintDeathOverlay(D); }
	D.L = 6; if (!bModal) { PaintBanners(D); }     // banners (6-7); the queue keeps running behind modal panels
	if (!IsSpectating() && !bEnded && !bPaused && !bOpt && !bTab)
	{
		D.L = 7; PaintBuildGuide(D);
	}
	else
	{
		BuildGuidePanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		BuildGuideToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	const bool bChatOpenNow = IsMatchChatOpen() && !bEnded && !bPaused && !bOpt;
	if (!bEnded && !bPaused && !bOpt && !bChatOpenNow)
	{
		D.L = 7; PaintMatchChat(D);
	}
	if (bShopOpen && !bEnded && !bPaused && !bOpt)
	{
		D.L = 8; PaintShop(D);
	}
	else
	{
		ShopPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	if (bTab && !bEnded)
	{
		D.L = 11; PaintScoreboard(D);
	}
	else
	{
		ScoreboardPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		ScoreboardCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	if (!bEnded && !bPaused && !bOpt && GS && GS->IsSurrenderVoteActive())
	{
		D.L = 10; PaintSurrenderVote(D);
	}
	else
	{
		SurrenderYesRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		SurrenderNoRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	if (bPingWheelOpen && !bEnded && !bPaused && !bOpt && !bTab)
	{
		D.L = 11; PaintPingWheel(D);
	}
	if (bChatOpenNow)
	{
		D.L = 12; PaintMatchChat(D);
	}
	else if (bEnded || bPaused || bOpt)
	{
		MatchChatPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatInputRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatChannelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatSendRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	if (bPaused)
	{
		D.L = 12; PaintPauseMenu(D);
		if (bControlsOpen && !bOpt)
		{
			D.L = 15; PaintControlsOverlay(D);
		}
	}
	if (bOpt)
	{
		D.L = 16; PaintOptions(D);
	}
	if (bEnded)
	{
		D.L = 14; PaintEndScreen(D);
	}
	if (GS && (GS->PreMatchStage == EKWPreMatchStage::Countdown || GS->PreMatchStage == EKWPreMatchStage::Fight))
	{
		D.L = 18;
		PaintPreMatchOverlay(D);
	}
}

void AKWHUD::PaintNetStatusBadge(FKWDraw& D)
{
	const AKWGameState* GS = GetKWGameState();
	if (!GS)
	{
		return;
	}
	const bool bIsOnline = GS->GetSessionTransport() == EKWSessionTransport::Online;
	const bool bIsLan = GS->IsLanMatch() && !bIsOnline;
	if (!bIsOnline && !bIsLan)
	{
		return;
	}
	int32 PingMs = 0;
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const APlayerState* PS = PC->PlayerState)
		{
			PingMs = FMath::Max(0, FMath::RoundToInt(PS->GetPingInMilliseconds()));
		}
	}
	if (PingMs <= 0 && bIsOnline)
	{
		if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			PingMs = FMath::Max(0, Online->GetServerPingMs());
		}
	}
	const FString Label = bIsOnline
		? (PingMs > 0 ? FString::Printf(TEXT("ONLINE  \u00B7  %dms"), PingMs) : TEXT("ONLINE  \u00B7  LIVE"))
		: (PingMs > 0 ? FString::Printf(TEXT("LAN  \u00B7  %dms"), PingMs) : TEXT("LAN  \u00B7  HOST"));
	const FLinearColor DotCol = (PingMs <= 0 || PingMs < 90) ? Emerald : (PingMs < 180 ? Gold : Hex(TEXT("FF6B70")));
	const FLinearColor RimCol = bIsOnline ? Hex(TEXT("A855F7")) : Cyan;
	const FSlateFontInfo BF = Font(TEXT("Black"), 7.4f);
	const float BadgeW = FMath::Max(118.f, D.Measure(Label, BF).X + 32.f);
	const float BadgeH = 24.f;
	const float BX = D.Size.X - BadgeW - 14.f;
	const float BY = D.Size.Y - BadgeH - 12.f;
	const int32 BaseL = D.L;
	D.L = BaseL;
	D.Chamfer(BX, BY, BadgeW, BadgeH, 6.f, 2.f, 6.f, 2.f, bIsOnline ? Hex(TEXT("130E26"), 0.88f) : Hex(TEXT("071A29"), 0.88f));
	D.Rect(BX, BY + 4.f, 3.f, BadgeH - 8.f, RimCol);
	D.ChamferStroke(BX, BY, BadgeW, BadgeH, 6.f, 2.f, 6.f, 2.f, WithA(RimCol, 0.72f), 1.1f);
	D.Disc(FVector2f(BX + 13.f, BY + BadgeH * 0.5f), 3.3f, DotCol);
	D.L = BaseL + 2;
	D.TextV(Label, BX + 22.f, BY + BadgeH * 0.5f, BF, bIsOnline ? Hex(TEXT("E9D5FF")) : Cyan);
	D.L = BaseL;
}
