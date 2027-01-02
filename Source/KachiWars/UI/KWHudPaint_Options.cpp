// Kachi Wars HUD — League-style OPTIONS modal (HOTKEYS, VIDEO, SOUND, INTERFACE, GAME) in PC Worth brand styling.
// Supports per-skill / per-item Quick Cast toggles, live key rebinding, draggable sliders, Camera Lock Mode dropdown,
// Gameplay toggles, and persistent saving via UKWSettingsSubsystem.
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/PlayerController.h"

namespace
{
	FAutoConsoleCommandWithWorld GKWTestBestVideoCmd(TEXT("kw.TestBestVideo"),
		TEXT("Opens Options > Display & Graphics and presses Best for my device (result goes to the log and the screen)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			if (AKWHUD* Hud = PC ? Cast<AKWHUD>(PC->GetHUD()) : nullptr)
			{
				Hud->TestBestVideoButton();
			}
		}));
}

using namespace KWUI;

namespace
{
	void DrawCurvedArrowIcon(FKWDraw& D, FVector2f C, float S, const FLinearColor& Col)
	{
		// Curved Quick Cast arrow (matching LoL quick-cast toggle icon beneath each hotkey)
		const float R = S * 0.44f;
		D.Ring(C + FVector2f(0.f, R * 0.35f), R - 1.3f, R + 1.3f, Col, PI * 1.12f, PI * 1.88f, 16);
		const FVector2f Tip = C + FVector2f(R * 0.92f, -R * 0.05f);
		const FVector2f Tri[3] = {
			Tip,
			Tip + FVector2f(-S * 0.34f, -S * 0.14f),
			Tip + FVector2f(-S * 0.10f, -S * 0.36f)
		};
		D.Poly(Tri, 3, Col);
	}

	void DrawCheckbox(FKWDraw& D, int32 BaseL, FBox2f& OutRect, float X, float Y, float MaxW, const TCHAR* Label, bool bChecked, const FVector2f& MouseRef)
	{
		const float BoxS = 18.f;
		OutRect = FBox2f(FVector2f(X, Y - 3.f), FVector2f(X + MaxW, Y + BoxS + 3.f));
		const bool bHov = OutRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(X, Y, BoxS, BoxS, 3.f, 3.f, 3.f, 3.f, bChecked ? Hex(TEXT("2A2008"), 0.95f) : Hex(TEXT("05121D"), 0.95f));
		D.ChamferStroke(X, Y, BoxS, BoxS, 3.f, 3.f, 3.f, 3.f, bChecked ? Gold : (bHov ? Cyan : Hex(TEXT("4B6578"))), bChecked || bHov ? 1.5f : 1.1f);
		if (bChecked)
		{
			D.Chamfer(X + 3.5f, Y + 3.5f, BoxS - 7.f, BoxS - 7.f, 1.5f, 1.5f, 1.5f, 1.5f, Gold);
		}
		D.L = BaseL + 2;
		D.TextV(Label, X + BoxS + 10.f, Y + BoxS * 0.5f, Font(TEXT("Bold"), 9.f), bHov ? White : Light);
	}

	void DrawSlider(FKWDraw& D, int32 BaseL, FBox2f& OutTrackRect, float X, float Y, float W, const TCHAR* Label, int32 Value, const FVector2f& MouseRef, bool bDragging,
		int32 MinValue = 0, int32 MaxValue = 100, const TCHAR* Suffix = TEXT(""))
	{
		D.L = BaseL + 2;
		D.Text(Label, X, Y, Font(TEXT("Bold"), 9.2f), Light);
		D.Text(FString::FromInt(Value) + Suffix, X + W, Y, Font(TEXT("Black"), 10.f), Gold, EAlign::Right);

		const float TY = Y + 24.f;
		const float TH = 14.f;
		OutTrackRect = FBox2f(FVector2f(X, TY - 6.f), FVector2f(X + W, TY + TH + 6.f));
		const bool bHov = OutTrackRect.IsInside(MouseRef) || bDragging;
		const float Frac = FMath::Clamp((float)(Value - MinValue) / (float)(MaxValue - MinValue), 0.f, 1.f);
		const float FillW = W * Frac;

		D.L = BaseL + 1;
		D.Rect(X, TY, W, TH, Hex(TEXT("05121D"), 0.95f));
		if (FillW > 1.f)
		{
			D.RectGradH(X + 1.f, TY + 2.f, FMath::Max(0.f, FillW - 2.f), TH - 4.f, Hex(TEXT("1565C0")), Cyan);
		}
		D.ChamferStroke(X, TY, W, TH, 2.f, 2.f, 2.f, 2.f, bHov ? Cyan : Hex(TEXT("3B5163")), 1.2f);

		// Square gold thumb knob matching League slider style
		const float ThumbW = 14.f, ThumbH = 20.f;
		const float ThumbX = FMath::Clamp(X + FillW - ThumbW * 0.5f, X, X + W - ThumbW);
		const float ThumbY = TY + (TH - ThumbH) * 0.5f;
		D.ChamferGradV(ThumbX, ThumbY, ThumbW, ThumbH, 2.f, 2.f, 2.f, 2.f, bHov ? Hex(TEXT("FFE27A")) : Gold, Hex(TEXT("9A6B16")));
		D.ChamferStroke(ThumbX, ThumbY, ThumbW, ThumbH, 2.f, 2.f, 2.f, 2.f, White, 1.f);
	}

	FKey* GetRebindKeyPtr(FKWUserSettingsData& S, int32 Idx)
	{
		if (Idx >= 0 && Idx < 6) return &S.SkillKeys[Idx];
		if (Idx == 6) return &S.FlashKey;
		if (Idx == 7) return &S.GuardKey;
		if (Idx == 8) return &S.RecallKey;
		if (Idx >= 9 && Idx < 15) return &S.ItemKeys[Idx - 9];
		if (Idx == 15) return &S.CenterHeroKey;
		if (Idx == 16) return &S.CameraLockKey;
		if (Idx == 17) return &S.AttackMoveKey;
		if (Idx == 18) return &S.ShopKey;
		if (Idx == 19) return &S.ScoreboardKey;
		if (Idx == 20) return &S.TargetHeroesOnlyKey;
		if (Idx == 21) return &S.SelectAlly1Key;
		if (Idx == 22) return &S.SelectAlly2Key;
		if (Idx == 23) return &S.StopKey;
		if (Idx == 24) return &S.PingKey;
		return nullptr;
	}

	bool* GetQcBoolPtr(FKWUserSettingsData& S, int32 Idx)
	{
		if (Idx >= 0 && Idx < 6) return &S.bSkillQuickCast[Idx];
		if (Idx == 6) return &S.bFlashQuickCast;
		if (Idx >= 7 && Idx < 13) return &S.bItemQuickCast[Idx - 7];
		return nullptr;
	}

	int32* GetSliderIntPtr(FKWUserSettingsData& S, int32 Idx)
	{
		switch (Idx)
		{
		case 0: return &S.MouseCameraSpeed;
		case 1: return &S.KeyboardCameraSpeed;
		case 2: return &S.MasterVolume;
		case 3: return &S.SfxVolume;
		case 4: return &S.MusicVolume;
		case 5: return &S.UiVolume;
		case 6: return &S.HudScale;
		case 7: return &S.WebCursorSpeed;
		default: return nullptr;
		}
	}

	bool* GetCheckBoolPtr(FKWUserSettingsData& S, int32 Idx)
	{
		switch (Idx)
		{
		// Game tab
		case 0: return &S.bMoveCameraOnRevive;
		case 1: return &S.bEnableSmoothCamera;
		case 2: return &S.bMouseDragScroll;
		case 3: return &S.bEdgePanEnabled;
		case 4: return &S.bAutoAttack;
		case 5: return &S.bShowTurretRange;
		case 6: return &S.bLockMouseToViewport;
		case 7: return &S.bAttackMoveOnCursor;
		case 8: return &S.bTargetHeroesOnlyToggle;
		// Video tab
		case 9: return &S.bVSync;
		// Sound tab
		case 10: return &S.bMuteAll;
		case 16: return &S.bBattleRockMusic;
		// Interface tab
		case 11: return &S.bShowDamagePopups;
		case 12: return &S.bShowOverheadBars;
		case 13: return &S.bShowTooltips;
		case 14: return &S.bShowMinimap;
		case 15: return &S.bLockMouseToViewport;
		default: return nullptr;
		}
	}

	const TCHAR* LockModeLabel(EKWCameraLockMode Mode)
	{
		switch (Mode)
		{
		case EKWCameraLockMode::PerSideOffset: return TEXT("Per-Side Offset");
		case EKWCameraLockMode::FixedOffset: return TEXT("Fixed Offset");
		case EKWCameraLockMode::SemiLocked: return TEXT("Semi-Locked");
		default: return TEXT("Per-Side Offset");
		}
	}
}

void AKWHUD::OpenOptions(int32 InitialTab)
{
	OptionsDraft = GetSettingsData();
	OptBestNote.Reset();
	OptBestPendingFrames = 0;
	OptionsTab = FMath::Clamp(InitialTab, 0, 4);
	OptionsRebindIndex = INDEX_NONE;
	OptionsDragSlider = INDEX_NONE;
	bOptionsLockDropdownOpen = false;
	bOptionsOpen = true;
	bControlsOpen = false;
	bShopOpen = false;
}

void AKWHUD::CloseOptions(bool bApplyChanges)
{
	if (UKWSettingsSubsystem* Sub = UKWSettingsSubsystem::Get(this))
	{
		if (bApplyChanges)
		{
			Sub->ApplySettings(OptionsDraft, true, true);
		}
		else
		{
			Sub->LoadFromDisk();
			Sub->ApplySettings(Sub->GetData(), false, false);
		}
	}
	if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
	{
		Audio->PlayUiSfx(TEXT("ui_click"));
	}
	bOptionsOpen = false;
	bOptionsForced = false;
	OptionsRebindIndex = INDEX_NONE;
	OptionsDragSlider = INDEX_NONE;
	bOptionsLockDropdownOpen = false;
}

void AKWHUD::PaintOptions(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const FBox2f ZeroBox(FVector2f::ZeroVector, FVector2f::ZeroVector);

	// Reset dynamic hit rects so inactive tabs never capture clicks
	OptQuickCastAllRect = ZeroBox;
	OptNormalCastAllRect = ZeroBox;
	OptQcIndicatorRect = ZeroBox;
	OptAdditionalToggleRect = ZeroBox;
	OptLockDropRect = ZeroBox;
	OptMainMenuRect = ZeroBox;
	for (int32 I = 0; I < NumRebindSlots; ++I) OptKeyRects[I] = ZeroBox;
	for (int32 I = 0; I < NumQcToggleSlots; ++I) OptQcRects[I] = ZeroBox;
	for (int32 I = 0; I < NumOptSliders; ++I) OptSliderRects[I] = ZeroBox;
	for (int32 I = 0; I < NumOptChecks; ++I) OptCheckRects[I] = ZeroBox;
	for (int32 I = 0; I < 3; ++I) { OptLockItemRects[I] = ZeroBox; OptVidModeRects[I] = ZeroBox; }
	for (int32 I = 0; I < 4; ++I) { OptVidResRects[I] = ZeroBox; OptVidQualRects[I] = ZeroBox; OptVidFpsRects[I] = ZeroBox; }

	// Dimmer backdrop (translucent so the live match remains visible behind Settings)
	D.L = BaseL;
	D.Rect(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.01f, 0.025f, 0.045f, 0.56f));

	const float W = 940.f, H = 680.f;
	const float X = FMath::RoundToFloat(D.Size.X * 0.5f - W * 0.5f);
	const float Y = FMath::RoundToFloat(D.Size.Y * 0.5f - H * 0.5f);
	OptPanelRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + H));

	// Main outer frame (dark ornate MOBA options window with gold/cyan rim)
	D.L = BaseL + 1;
	DrawPanel(D, X, Y, W, H, 16.f, Gold, true);
	D.ChamferStroke(X, Y, W, H, 16.f, 8.f, 16.f, 8.f, WithA(Gold, 0.65f), 1.6f);

	// Top header banner
	D.RectGradH(X + 16.f, Y + 2.f, W * 0.5f - 16.f, 52.f, WithA(Cyan, 0.02f), WithA(Cyan, 0.16f));
	D.RectGradH(X + W * 0.5f, Y + 2.f, W * 0.5f - 16.f, 52.f, WithA(Cyan, 0.16f), WithA(Cyan, 0.02f));
	D.Rect(X + 12.f, Y + 54.f, W - 24.f, 1.5f, WithA(Gold, 0.55f));
	D.L = BaseL + 2;
	D.TextV(TEXT("OPTIONS"), X + W * 0.5f, Y + 28.f, Font(TEXT("Black"), 18.f), Hex(TEXT("E8D49E")), EAlign::Center);
	if (!IsInMainMenu())
	{
		const float LivePulse = 0.6f + 0.4f * FMath::Sin((float)Now() * 4.f);
		D.L = BaseL + 1;
		D.Disc(FVector2f(X + 26.f, Y + 28.f), 4.f, WithA(Emerald, LivePulse));
		D.L = BaseL + 2;
		D.TextV(TEXT("LIVE MATCH"), X + 38.f, Y + 28.f, Font(TEXT("Black"), 8.f), Emerald);
	}

	// Top-right close X
	OptCloseRect = FBox2f(FVector2f(X + W - 44.f, Y + 12.f), FVector2f(X + W - 14.f, Y + 42.f));
	D.L = BaseL + 1;
	D.Chamfer(OptCloseRect.Min.X, OptCloseRect.Min.Y, 30.f, 30.f, 6.f, 6.f, 6.f, 6.f, OptCloseRect.IsInside(MouseRef) ? KWUI::Red : Hex(TEXT("0A2438")));
	D.ChamferStroke(OptCloseRect.Min.X, OptCloseRect.Min.Y, 30.f, 30.f, 6.f, 6.f, 6.f, 6.f, WithA(Gold, 0.7f), 1.2f);
	D.Line(OptCloseRect.GetCenter() + FVector2f(-6, -6), OptCloseRect.GetCenter() + FVector2f(6, 6), Hex(TEXT("E8D49E")), 2.f);
	D.Line(OptCloseRect.GetCenter() + FVector2f(6, -6), OptCloseRect.GetCenter() + FVector2f(-6, 6), Hex(TEXT("E8D49E")), 2.f);

	// Left navigation sidebar (HOTKEYS, VIDEO, SOUND, INTERFACE, GAME)
	const float NavW = 190.f;
	const float BodyTop = Y + 56.f;
	const float BodyBot = Y + H - 62.f;
	D.L = BaseL + 1;
	D.Rect(X + 2.f, BodyTop, NavW, BodyBot - BodyTop, Hex(TEXT("05131F"), 0.85f));
	D.Rect(X + NavW + 2.f, BodyTop, 1.5f, BodyBot - BodyTop, Hex(TEXT("22618A"), 0.65f));

	static const TCHAR* TabLabels[5] = { TEXT("HOTKEYS"), TEXT("VIDEO"), TEXT("SOUND"), TEXT("INTERFACE"), TEXT("GAME") };
	for (int32 I = 0; I < 5; ++I)
	{
		const float TY = BodyTop + 12.f + I * 48.f;
		OptTabRects[I] = FBox2f(FVector2f(X + 4.f, TY), FVector2f(X + NavW, TY + 42.f));
		const bool bAct = OptionsTab == I;
		const bool bHov = OptTabRects[I].IsInside(MouseRef);
		D.L = BaseL + 1;
		if (bAct)
		{
			D.RectGradH(X + 4.f, TY, NavW - 4.f, 42.f, WithA(Cyan, 0.24f), WithA(Cyan, 0.03f));
			D.Rect(X + 4.f, TY + 4.f, 3.f, 34.f, Cyan);
		}
		else if (bHov)
		{
			D.Rect(X + 4.f, TY, NavW - 4.f, 42.f, Hex(TEXT("143854"), 0.45f));
		}
		D.L = BaseL + 2;
		if (bAct)
		{
			const FVector2f Tri[3] = { FVector2f(X + 16.f, TY + 16.f), FVector2f(X + 23.f, TY + 21.f), FVector2f(X + 16.f, TY + 26.f) };
			D.L = BaseL + 1;
			D.Poly(Tri, 3, Cyan);
			D.L = BaseL + 2;
		}
		D.TextV(TabLabels[I], X + 32.f, TY + 21.f, Font(bAct ? TEXT("Black") : TEXT("Bold"), 10.f),
			bAct ? White : (bHov ? Light : Hex(TEXT("6FA3BE"))));
	}

	// Content area bounds + Restore Defaults button
	const float CX = X + NavW + 20.f;
	const float CW = W - NavW - 38.f;
	const float CY = BodyTop + 12.f;

	OptRestoreRect = FBox2f(FVector2f(CX + CW - 160.f, CY), FVector2f(CX + CW, CY + 30.f));
	{
		const bool bHov = OptRestoreRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.ChamferGradV(OptRestoreRect.Min.X, OptRestoreRect.Min.Y, 160.f, 30.f, 4.f, 4.f, 4.f, 4.f,
			bHov ? Hex(TEXT("1B4A6B")) : Hex(TEXT("0D263A")), Hex(TEXT("061420")));
		D.ChamferStroke(OptRestoreRect.Min.X, OptRestoreRect.Min.Y, 160.f, 30.f, 4.f, 4.f, 4.f, 4.f,
			bHov ? Gold : Hex(TEXT("8E7438")), 1.2f);
		D.L = BaseL + 2;
		D.TextV(TEXT("Restore Defaults"), OptRestoreRect.GetCenter().X, OptRestoreRect.GetCenter().Y, Font(TEXT("Bold"), 8.5f),
			bHov ? White : Hex(TEXT("E8D49E")), EAlign::Center);
	}

	// =========================================================================
	// TAB 0: HOTKEYS (Primary Hotkeys, Quick/Normal Cast, Items, Additional)
	// =========================================================================
	if (OptionsTab == 0)
	{
		D.L = BaseL + 2;
		D.Text(TEXT("Primary Hotkeys"), CX + 4.f, CY + 6.f, Font(TEXT("Black"), 12.f), Hex(TEXT("4FD1C5")));

		// Quick Cast All | Normal Cast All + Quick Cast w/ Indicator toggle
		const float BtnY = CY + 40.f;
		OptQuickCastAllRect = FBox2f(FVector2f(CX + 120.f, BtnY), FVector2f(CX + 272.f, BtnY + 30.f));
		OptNormalCastAllRect = FBox2f(FVector2f(CX + 282.f, BtnY), FVector2f(CX + 434.f, BtnY + 30.f));
		auto DrawCastAllBtn = [&](const FBox2f& R, const TCHAR* Label)
		{
			const bool bHov = R.IsInside(MouseRef);
			D.L = BaseL + 1;
			D.ChamferGradV(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 4.f, 4.f, 4.f, 4.f,
				bHov ? Hex(TEXT("1C4E6F")) : Hex(TEXT("0E2A3F")), Hex(TEXT("061522")));
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 4.f, 4.f, 4.f, 4.f,
				bHov ? Gold : Hex(TEXT("8E7438")), 1.2f);
			D.L = BaseL + 2;
			D.TextV(Label, R.GetCenter().X, R.GetCenter().Y, Font(TEXT("Bold"), 8.5f), bHov ? White : Hex(TEXT("E8D49E")), EAlign::Center);
		};
		DrawCastAllBtn(OptQuickCastAllRect, TEXT("Quick Cast All"));
		DrawCastAllBtn(OptNormalCastAllRect, TEXT("Normal Cast All"));

		DrawCheckbox(D, BaseL, OptQcIndicatorRect, CX + 454.f, BtnY + 6.f, 240.f, TEXT("Quick Cast w/ Indicator"), OptionsDraft.bQuickCastWithIndicator, MouseRef);

		// Recessed inner box for Abilities + Universal + Items
		const float CardX = CX + 4.f, CardY = CY + 82.f, CardW = CW - 8.f, CardH = 238.f;
		D.L = BaseL + 1;
		D.Chamfer(CardX, CardY, CardW, CardH, 8.f, 4.f, 8.f, 4.f, Hex(TEXT("04101A"), 0.92f));
		D.ChamferStroke(CardX, CardY, CardW, CardH, 8.f, 4.f, 8.f, 4.f, Hex(TEXT("1B4A6B"), 0.7f), 1.f);

		auto DrawKeycap = [&](int32 RebindIdx, int32 QcIdx, float KX, float KY, float KW, const TCHAR* SubTag)
		{
			const float KH = 52.f;
			OptKeyRects[RebindIdx] = FBox2f(FVector2f(KX, KY), FVector2f(KX + KW, KY + KH));
			const bool bRebind = OptionsRebindIndex == RebindIdx;
			const bool bHov = OptKeyRects[RebindIdx].IsInside(MouseRef);
			const FKey* KPtr = GetRebindKeyPtr(OptionsDraft, RebindIdx);
			const FString KeyTxt = bRebind ? TEXT("...") : FKWUserSettingsData::KeyShortLabel(KPtr ? *KPtr : EKeys::Invalid);

			D.L = BaseL + 1;
			D.ChamferGradV(KX, KY, KW, KH, 5.f, 5.f, 2.f, 2.f,
				bRebind ? Hex(TEXT("2A4C1E")) : (bHov ? Hex(TEXT("1B4A6B")) : Hex(TEXT("0C2436"))), Hex(TEXT("05121D")));
			D.ChamferStroke(KX, KY, KW, KH, 5.f, 5.f, 2.f, 2.f,
				bRebind ? Gold : (bHov ? Cyan : Hex(TEXT("3B5163"))), bRebind ? 2.f : 1.2f);
			D.L = BaseL + 2;
			D.TextV(KeyTxt, KX + KW * 0.5f, KY + KH * 0.44f, Font(TEXT("Black"), KeyTxt.Len() > 3 ? 9.5f : 14.f),
				bRebind ? Gold : Hex(TEXT("F0E4C3")), EAlign::Center);
			if (SubTag && SubTag[0] != 0)
			{
				D.Text(SubTag, KX + KW * 0.5f, KY + KH - 16.f, D.FitFont(SubTag, Font(TEXT("Bold"), 6.2f), KW - 6.f), Hex(TEXT("6FA3BE")), EAlign::Center);
			}

			if (QcIdx != INDEX_NONE)
			{
				const float QY = KY + KH + 3.f, QH = 24.f;
				OptQcRects[QcIdx] = FBox2f(FVector2f(KX, QY), FVector2f(KX + KW, QY + QH));
				const bool* QcPtr = GetQcBoolPtr(OptionsDraft, QcIdx);
				const bool bQcOn = QcPtr ? *QcPtr : false;
				const bool bQHov = OptQcRects[QcIdx].IsInside(MouseRef);
				D.L = BaseL + 1;
				D.Chamfer(KX, QY, KW, QH, 2.f, 2.f, 4.f, 4.f,
					bQcOn ? (bQHov ? Hex(TEXT("175B6E")) : Hex(TEXT("0E3E4E"))) : (bQHov ? Hex(TEXT("1A2F40")) : Hex(TEXT("081824"))));
				D.ChamferStroke(KX, QY, KW, QH, 2.f, 2.f, 4.f, 4.f,
					bQcOn ? Cyan : Hex(TEXT("2B4456")), bQcOn ? 1.3f : 1.f);
				DrawCurvedArrowIcon(D, FVector2f(KX + KW * 0.5f, QY + QH * 0.52f), 17.f, bQcOn ? Cyan : Hex(TEXT("4B6578")));
			}
		};

		// Row 1: Abilities (Q W E D R F) + Universal (Flash, Guard, Recall)
		const float Row1Y = CardY + 28.f;
		D.L = BaseL + 2;
		D.Text(TEXT("Abilities"), CardX + 18.f, CardY + 9.f, Font(TEXT("Bold"), 8.5f), Hex(TEXT("7EC8D9")));
		static const TCHAR* SkillTags[6] = { TEXT("SKILL 1"), TEXT("SKILL 2"), TEXT("SKILL 3"), TEXT("SKILL 4"), TEXT("ULT 1"), TEXT("ULT 2") };
		for (int32 I = 0; I < 6; ++I)
		{
			DrawKeycap(I, I, CardX + 18.f + I * 65.f, Row1Y, 57.f, SkillTags[I]);
		}

		const float UnivX = CardX + 432.f;
		D.L = BaseL + 2;
		D.Text(TEXT("Flash / Utility"), UnivX, CardY + 9.f, Font(TEXT("Bold"), 8.5f), Hex(TEXT("7EC8D9")));
		DrawKeycap(6, 6, UnivX, Row1Y, 74.f, TEXT("BLINK/HOLD"));
		DrawKeycap(7, INDEX_NONE, UnivX + 82.f, Row1Y, 57.f, TEXT("PARRY"));
		DrawKeycap(8, INDEX_NONE, UnivX + 147.f, Row1Y, 57.f, TEXT("RECALL"));

		// Row 2: Items (1..6)
		const float Row2Y = CardY + 148.f;
		D.L = BaseL + 2;
		D.Text(TEXT("Items"), CardX + 18.f, CardY + 128.f, Font(TEXT("Bold"), 8.5f), Hex(TEXT("7EC8D9")));
		for (int32 I = 0; I < 6; ++I)
		{
			DrawKeycap(9 + I, 7 + I, CardX + 18.f + I * 65.f, Row2Y, 57.f, *FString::Printf(TEXT("SLOT %d"), I + 1));
		}
		D.L = BaseL + 2;
		D.Text(TEXT("QUICK CAST LEGEND"), UnivX, Row2Y + 4.f, Font(TEXT("Black"), 7.5f), Gold);
		D.Text(TEXT("Lit arrow = Quick Cast ON"), UnivX, Row2Y + 22.f, Font(TEXT("Medium"), 7.8f), Cyan);
		D.Text(TEXT("Dim arrow = Normal Cast (LMB)"), UnivX, Row2Y + 38.f, Font(TEXT("Medium"), 7.8f), Silver);
		D.Text(TEXT("Tap Space = Blink · Hold = Center"), UnivX, Row2Y + 56.f, Font(TEXT("Bold"), 7.5f), Hex(TEXT("FFE27A")));

		// Additional Hotkeys collapsible bar
		const float AddY = CardY + CardH + 10.f;
		OptAdditionalToggleRect = FBox2f(FVector2f(CardX, AddY), FVector2f(CardX + CardW, AddY + 30.f));
		const bool bAddHov = OptAdditionalToggleRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(CardX, AddY, CardW, 30.f, 5.f, 5.f, 5.f, 5.f, bAddHov ? Hex(TEXT("123652"), 0.9f) : Hex(TEXT("081C2C"), 0.92f));
		D.ChamferStroke(CardX, AddY, CardW, 30.f, 5.f, 5.f, 5.f, 5.f, Hex(TEXT("22618A"), 0.8f), 1.f);
		D.Chamfer(CardX + CardW - 28.f, AddY + 4.f, 22.f, 22.f, 3.f, 3.f, 3.f, 3.f, Hex(TEXT("0D2A40")));
		D.ChamferStroke(CardX + CardW - 28.f, AddY + 4.f, 22.f, 22.f, 3.f, 3.f, 3.f, 3.f, Hex(TEXT("8E7438")), 1.f);
		D.L = BaseL + 2;
		D.TextV(TEXT("Additional Hotkeys  (Camera, Shop & Combat)"), CardX + 14.f, AddY + 15.f, Font(TEXT("Bold"), 9.3f), Hex(TEXT("E8D49E")));
		D.TextV(bOptionsAdditionalExpanded ? TEXT("-") : TEXT("+"), CardX + CardW - 17.f, AddY + 15.f, Font(TEXT("Black"), 12.f), Gold, EAlign::Center);

		if (bOptionsAdditionalExpanded)
		{
			struct FAddRow { int32 RebindIdx; const TCHAR* Name; };
			static const FAddRow AddRows[10] = {
				{ 15, TEXT("Select Self (Center Hero)") },
				{ 21, TEXT("Select Ally 1 (Center)") },
				{ 22, TEXT("Select Ally 2 (Center)") },
				{ 16, TEXT("Toggle Camera Lock") },
				{ 17, TEXT("Attack Move (Target & Attack)") },
				{ 23, TEXT("Stop Movement (Hold)") },
				{ 18, TEXT("Open / Close Shop") },
				{ 19, TEXT("Match Scoreboard") },
				{ 20, TEXT("Target Heroes Only") },
				{ 24, TEXT("Ping Wheel (Hold)") },
			};
			const float ColW = (CardW - 14.f) * 0.5f;
			for (int32 I = 0; I < 10; ++I)
			{
				const int32 Col = I / 5;
				const int32 Row = I % 5;
				const float RX = CardX + Col * (ColW + 14.f);
				const float RY = AddY + 34.f + Row * 31.f;
				const int32 RIdx = AddRows[I].RebindIdx;
				const bool bRb = OptionsRebindIndex == RIdx;
				const FBox2f KeyR(FVector2f(RX + ColW - 86.f, RY + 2.f), FVector2f(RX + ColW - 6.f, RY + 26.f));
				OptKeyRects[RIdx] = KeyR;
				const bool bKHov = KeyR.IsInside(MouseRef);
				const FKey* KPtr = GetRebindKeyPtr(OptionsDraft, RIdx);
				const FString KTxt = bRb ? TEXT("...") : FKWUserSettingsData::KeyShortLabel(KPtr ? *KPtr : EKeys::Invalid);

				D.L = BaseL + 1;
				D.Rect(RX, RY, ColW, 28.f, (Row % 2) ? Hex(TEXT("0A2438"), 0.5f) : Hex(TEXT("061724"), 0.72f));
				D.Chamfer(KeyR.Min.X, KeyR.Min.Y, 80.f, 24.f, 4.f, 4.f, 4.f, 4.f, bRb ? Hex(TEXT("2A4C1E")) : (bKHov ? Hex(TEXT("1B4A6B")) : Hex(TEXT("05121D"))));
				D.ChamferStroke(KeyR.Min.X, KeyR.Min.Y, 80.f, 24.f, 4.f, 4.f, 4.f, 4.f, bRb ? Gold : (bKHov ? Cyan : Hex(TEXT("3B5163"))), 1.1f);
				D.L = BaseL + 2;
				D.TextV(AddRows[I].Name, RX + 12.f, RY + 14.f, Font(TEXT("Bold"), 8.2f), Light);
				D.TextV(KTxt, KeyR.GetCenter().X, KeyR.GetCenter().Y, Font(TEXT("Black"), 8.2f), bRb ? Gold : Hex(TEXT("F0E4C3")), EAlign::Center);
			}
		}

		if (OptionsRebindIndex != INDEX_NONE)
		{
			D.L = BaseL + 3;
			D.Chamfer(CX + 120.f, BodyBot - 36.f, CW - 240.f, 28.f, 6.f, 6.f, 6.f, 6.f, Hex(TEXT("261D06"), 0.96f));
			D.ChamferStroke(CX + 120.f, BodyBot - 36.f, CW - 240.f, 28.f, 6.f, 6.f, 6.f, 6.f, Gold, 1.4f);
			D.L = BaseL + 4;
			D.TextV(TEXT("PRESS ANY KEY TO BIND   ·   ESC TO CANCEL"), CX + CW * 0.5f, BodyBot - 22.f, Font(TEXT("Black"), 8.5f), Gold, EAlign::Center);
		}
	}
	// =========================================================================
	// TAB 1: VIDEO
	// =========================================================================
	else if (OptionsTab == 1)
	{
		D.L = BaseL + 2;
		D.Text(TEXT("Display & Graphics"), CX + 4.f, CY + 6.f, Font(TEXT("Black"), 12.f), Hex(TEXT("4FD1C5")));

		auto DrawPillRow = [&](float RowY, const TCHAR* Title, const TCHAR** Labels, int32 Count, int32 SelectedIdx, FBox2f* OutRects)
		{
			D.L = BaseL + 2;
			D.Text(Title, CX + 8.f, RowY, Font(TEXT("Bold"), 9.f), Light);
			const float Gap = 10.f;
			const float PW = (CW - 16.f - Gap * (Count - 1)) / Count;
			for (int32 I = 0; I < Count; ++I)
			{
				const float PX = CX + 8.f + I * (PW + Gap);
				const float PY = RowY + 24.f;
				OutRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PW, PY + 36.f));
				const bool bAct = SelectedIdx == I;
				const bool bHov = OutRects[I].IsInside(MouseRef);
				D.L = BaseL + 1;
				D.Chamfer(PX, PY, PW, 36.f, 5.f, 2.f, 5.f, 2.f, bAct ? Hex(TEXT("1D8FE1"), 0.35f) : (bHov ? Hex(TEXT("1B4A6B"), 0.7f) : Hex(TEXT("081C2C"), 0.9f)));
				D.ChamferStroke(PX, PY, PW, 36.f, 5.f, 2.f, 5.f, 2.f, bAct ? Cyan : (bHov ? Light : Hex(TEXT("22618A"), 0.7f)), bAct ? 1.6f : 1.f);
				D.L = BaseL + 2;
				D.TextV(Labels[I], PX + PW * 0.5f, PY + 18.f, Font(TEXT("Black"), 9.2f), bAct ? White : Silver, EAlign::Center);
			}
		};

		static const TCHAR* Modes[3] = { TEXT("WINDOWED"), TEXT("BORDERLESS"), TEXT("FULLSCREEN") };
		static const TCHAR* Ress[4] = { TEXT("1200 x 900"), TEXT("1600 x 900"), TEXT("1920 x 1080"), TEXT("2560 x 1440") };
		static const TCHAR* Quals[4] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC") };
		static const TCHAR* Fpss[4] = { TEXT("60 FPS"), TEXT("120 FPS"), TEXT("144 FPS"), TEXT("UNLIMITED") };

		DrawPillRow(CY + 48.f, TEXT("Window Mode"), Modes, 3, OptionsDraft.WindowMode, OptVidModeRects);
		DrawPillRow(CY + 128.f, TEXT("Resolution"), Ress, 4, OptionsDraft.ResolutionIndex, OptVidResRects);
		DrawPillRow(CY + 208.f, TEXT("Graphics Quality"), Quals, 4, OptionsDraft.QualityLevel, OptVidQualRects);
		DrawPillRow(CY + 288.f, TEXT("Frame Rate Cap"), Fpss, 4, OptionsDraft.FrameRateIndex, OptVidFpsRects);

		DrawCheckbox(D, BaseL, OptCheckRects[9], CX + 8.f, CY + 378.f, 300.f, TEXT("Wait for Vertical Sync (VSync)"), OptionsDraft.bVSync, MouseRef);

		// One click: test this PC and fill in Quality, FPS cap and VSync (the player still confirms with OK)
		OptBestRect = FBox2f(ForceInit);
		if (UKWSettingsSubsystem::CanRecommendVideo())
		{
			const float BW = 250.f, BH = 36.f, BX = CX + CW - BW - 8.f, BY = CY + 370.f;
			OptBestRect = FBox2f(FVector2f(BX, BY), FVector2f(BX + BW, BY + BH));
			const bool bBusy = OptBestPendingFrames > 0;
			const bool bHov = !bBusy && OptBestRect.IsInside(MouseRef);
			D.L = BaseL + 1;
			D.ChamferGradV(BX, BY, BW, BH, 5.f, 2.f, 5.f, 2.f,
				bHov ? Hex(TEXT("1D8FE1"), 0.55f) : Hex(TEXT("1D8FE1"), 0.30f), Hex(TEXT("061420")));
			D.ChamferStroke(BX, BY, BW, BH, 5.f, 2.f, 5.f, 2.f, bHov ? Gold : Cyan, 1.4f);
			D.L = BaseL + 2;
			D.TextV(bBusy ? TEXT("TESTING YOUR PC...") : TEXT("BEST FOR MY DEVICE"), BX + BW * 0.5f, BY + BH * 0.5f,
				Font(TEXT("Black"), 9.2f), bHov ? White : Silver, EAlign::Center);

			if (!OptBestNote.IsEmpty())
			{
				D.Text(*OptBestNote, CX + 8.f, CY + 424.f, Font(TEXT("Bold"), 8.6f), Hex(TEXT("4FD1C5")));
			}

			// Run the test only after "Testing your PC..." has been on screen for a frame
			if (bBusy && --OptBestPendingFrames == 0)
			{
				if (UKWSettingsSubsystem* Sub = UKWSettingsSubsystem::Get(this))
				{
					OptBestNote = Sub->RecommendVideoSettings(OptionsDraft);
				}
			}
		}
	}
	// =========================================================================
	// TAB 2: SOUND
	// =========================================================================
	else if (OptionsTab == 2)
	{
		D.L = BaseL + 2;
		D.Text(TEXT("Audio & Volume"), CX + 4.f, CY + 6.f, Font(TEXT("Black"), 12.f), Hex(TEXT("4FD1C5")));

		DrawCheckbox(D, BaseL, OptCheckRects[10], CX + 8.f, CY + 48.f, 300.f, TEXT("Disable All Sound (Mute)"), OptionsDraft.bMuteAll, MouseRef);
		DrawSlider(D, BaseL, OptSliderRects[2], CX + 8.f, CY + 96.f, CW - 20.f, TEXT("Master Volume"), OptionsDraft.MasterVolume, MouseRef, OptionsDragSlider == 2);
		DrawSlider(D, BaseL, OptSliderRects[3], CX + 8.f, CY + 170.f, CW - 20.f, TEXT("Sound Effects Volume"), OptionsDraft.SfxVolume, MouseRef, OptionsDragSlider == 3);
		DrawSlider(D, BaseL, OptSliderRects[4], CX + 8.f, CY + 244.f, CW - 20.f, TEXT("Music Volume"), OptionsDraft.MusicVolume, MouseRef, OptionsDragSlider == 4);
		DrawSlider(D, BaseL, OptSliderRects[5], CX + 8.f, CY + 318.f, CW - 20.f, TEXT("Announcer & UI Volume"), OptionsDraft.UiVolume, MouseRef, OptionsDragSlider == 5);
		DrawCheckbox(D, BaseL, OptCheckRects[16], CX + 8.f, CY + 394.f, 520.f, TEXT("PC Worth Match Music"), OptionsDraft.bBattleRockMusic, MouseRef);
	}
	// =========================================================================
	// TAB 3: INTERFACE
	// =========================================================================
	else if (OptionsTab == 3)
	{
		D.L = BaseL + 2;
		D.Text(TEXT("HUD & Interface"), CX + 4.f, CY + 6.f, Font(TEXT("Black"), 12.f), Hex(TEXT("4FD1C5")));

		DrawCheckbox(D, BaseL, OptCheckRects[11], CX + 8.f, CY + 54.f, 420.f, TEXT("Show Floating Combat Damage Numbers"), OptionsDraft.bShowDamagePopups, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[12], CX + 8.f, CY + 100.f, 420.f, TEXT("Show Overhead Unit Health & Mana Bars"), OptionsDraft.bShowOverheadBars, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[13], CX + 8.f, CY + 146.f, 420.f, TEXT("Show Skill & Item Hover Tooltips"), OptionsDraft.bShowTooltips, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[14], CX + 8.f, CY + 192.f, 420.f, TEXT("Show Tactical Minimap"), OptionsDraft.bShowMinimap, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[15], CX + 8.f, CY + 238.f, 460.f, TEXT("Lock Mouse Cursor Inside Viewport During Match (Dota 2 Edge Pan)"), OptionsDraft.bLockMouseToViewport, MouseRef);
		DrawSlider(D, BaseL, OptSliderRects[6], CX + 8.f, CY + 296.f, CW - 20.f, TEXT("Match HUD Size"), OptionsDraft.HudScale, MouseRef, OptionsDragSlider == 6, 60, 110, TEXT("%"));
		D.L = BaseL + 2;
		D.Text(TEXT("60% = smallest, 100% = normal, 110% = largest. Applies after Okay."), CX + 8.f, CY + 348.f, Font(TEXT("Regular"), 8.5f), Silver);
		DrawSlider(D, BaseL, OptSliderRects[7], CX + 8.f, CY + 380.f, CW - 20.f, TEXT("Locked Cursor Speed (Browser)"), OptionsDraft.WebCursorSpeed, MouseRef, OptionsDragSlider == 7, 50, 150, TEXT("%"));
		D.L = BaseL + 2;
		D.Text(TEXT("How fast the arrow follows your mouse while Lock Mouse holds it in the browser game."), CX + 8.f, CY + 432.f, Font(TEXT("Regular"), 8.5f), Silver);
	}
	// =========================================================================
	// TAB 4: GAME (Camera Speed Sliders, Lock Mode, Gameplay checkboxes — Screenshot 2)
	// =========================================================================
	else
	{
		D.L = BaseL + 2;
		D.Text(TEXT("Camera"), CX + 4.f, CY + 6.f, Font(TEXT("Black"), 12.f), Hex(TEXT("4FD1C5")));

		DrawSlider(D, BaseL, OptSliderRects[0], CX + 8.f, CY + 42.f, CW - 20.f, TEXT("Camera Move Speed (Mouse)"), OptionsDraft.MouseCameraSpeed, MouseRef, OptionsDragSlider == 0);
		DrawSlider(D, BaseL, OptSliderRects[1], CX + 8.f, CY + 108.f, CW - 20.f, TEXT("Camera Move Speed (Keyboard)"), OptionsDraft.KeyboardCameraSpeed, MouseRef, OptionsDragSlider == 1);

		const float Col2X = CX + CW * 0.5f + 10.f;
		const float ColW = CW * 0.5f - 18.f;
		DrawCheckbox(D, BaseL, OptCheckRects[0], CX + 8.f, CY + 178.f, ColW, TEXT("Move camera on revive"), OptionsDraft.bMoveCameraOnRevive, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[1], Col2X, CY + 178.f, ColW, TEXT("Enable smooth camera"), OptionsDraft.bEnableSmoothCamera, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[2], CX + 8.f, CY + 214.f, ColW, TEXT("Mouse button drag scroll"), OptionsDraft.bMouseDragScroll, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[3], Col2X, CY + 214.f, ColW, TEXT("Edge pan at viewport border"), OptionsDraft.bEdgePanEnabled, MouseRef);

		// Camera Lock Mode dropdown
		D.L = BaseL + 2;
		D.Text(TEXT("Camera Lock Mode"), CX + 8.f, CY + 252.f, Font(TEXT("Bold"), 9.f), Hex(TEXT("4FD1C5")));
		OptLockDropRect = FBox2f(FVector2f(CX + 8.f, CY + 276.f), FVector2f(CX + 292.f, CY + 310.f));
		const bool bDropHov = OptLockDropRect.IsInside(MouseRef) || bOptionsLockDropdownOpen;
		D.L = BaseL + 1;
		D.ChamferGradV(OptLockDropRect.Min.X, OptLockDropRect.Min.Y, 284.f, 34.f, 4.f, 4.f, 4.f, 4.f,
			bDropHov ? Hex(TEXT("184563")) : Hex(TEXT("0B2436")), Hex(TEXT("05121D")));
		D.ChamferStroke(OptLockDropRect.Min.X, OptLockDropRect.Min.Y, 284.f, 34.f, 4.f, 4.f, 4.f, 4.f,
			bDropHov ? Cyan : Hex(TEXT("4B6578")), 1.2f);
		D.L = BaseL + 2;
		D.TextV(LockModeLabel(OptionsDraft.CameraLockMode), OptLockDropRect.Min.X + 14.f, OptLockDropRect.GetCenter().Y, Font(TEXT("Bold"), 9.2f), Hex(TEXT("F0E4C3")));
		D.TextV(bOptionsLockDropdownOpen ? TEXT("\u25B2") : TEXT("\u25BC"), OptLockDropRect.Max.X - 14.f, OptLockDropRect.GetCenter().Y, Font(TEXT("Black"), 8.f), Silver, EAlign::Right);

		// Gameplay section
		D.L = BaseL + 1;
		D.Rect(CX + 8.f, CY + 332.f, CW - 20.f, 1.f, Hex(TEXT("22618A"), 0.55f));
		D.L = BaseL + 2;
		D.Text(TEXT("Gameplay"), CX + 8.f, CY + 344.f, Font(TEXT("Black"), 11.5f), Hex(TEXT("4FD1C5")));

		DrawCheckbox(D, BaseL, OptCheckRects[4], CX + 8.f, CY + 380.f, ColW, TEXT("Auto attack"), OptionsDraft.bAutoAttack, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[6], Col2X, CY + 380.f, ColW, TEXT("Lock mouse to viewport"), OptionsDraft.bLockMouseToViewport, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[5], CX + 8.f, CY + 418.f, ColW, TEXT("Show Turret range indicators"), OptionsDraft.bShowTurretRange, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[7], Col2X, CY + 418.f, ColW, TEXT("Attack move on cursor"), OptionsDraft.bAttackMoveOnCursor, MouseRef);
		DrawCheckbox(D, BaseL, OptCheckRects[8], Col2X, CY + 456.f, ColW, TEXT("Treat 'Target Heroes Only' as toggle"), OptionsDraft.bTargetHeroesOnlyToggle, MouseRef);

		// Dropdown popup drawn last on top layer
		if (bOptionsLockDropdownOpen)
		{
			const float ListY = OptLockDropRect.Max.Y + 2.f;
			D.L = BaseL + 5;
			D.Chamfer(OptLockDropRect.Min.X, ListY, 284.f, 3.f * 32.f + 4.f, 4.f, 4.f, 4.f, 4.f, Hex(TEXT("051524"), 0.98f));
			D.ChamferStroke(OptLockDropRect.Min.X, ListY, 284.f, 3.f * 32.f + 4.f, 4.f, 4.f, 4.f, 4.f, Cyan, 1.3f);
			for (int32 I = 0; I < 3; ++I)
			{
				const float IY = ListY + 2.f + I * 32.f;
				OptLockItemRects[I] = FBox2f(FVector2f(OptLockDropRect.Min.X + 2.f, IY), FVector2f(OptLockDropRect.Max.X - 2.f, IY + 30.f));
				const bool bAct = (int32)OptionsDraft.CameraLockMode == I;
				const bool bHov = OptLockItemRects[I].IsInside(MouseRef);
				D.L = BaseL + 5;
				if (bHov || bAct)
				{
					D.Rect(OptLockItemRects[I].Min.X, OptLockItemRects[I].Min.Y, 280.f, 30.f, bHov ? Hex(TEXT("1D8FE1"), 0.38f) : Hex(TEXT("143854"), 0.7f));
				}
				D.L = BaseL + 6;
				D.TextV(LockModeLabel((EKWCameraLockMode)I), OptLockItemRects[I].Min.X + 12.f, OptLockItemRects[I].GetCenter().Y,
					Font(bAct ? TEXT("Black") : TEXT("Bold"), 9.f), bAct ? Gold : White);
			}
		}
	}

	// =========================================================================
	// BOTTOM FOOTER BAR: Exit Game | Main Menu (in-match)   ...   Okay | Cancel
	// =========================================================================
	const float FootY = Y + H - 52.f;
	D.L = BaseL + 1;
	D.Rect(X + 12.f, FootY - 10.f, W - 24.f, 1.5f, WithA(Gold, 0.45f));

	auto DrawFooterBtn = [&](FBox2f& OutR, float BX, float BW, const TCHAR* Label, bool bPrimary, bool bDanger)
	{
		OutR = FBox2f(FVector2f(BX, FootY), FVector2f(BX + BW, FootY + 36.f));
		const bool bHov = OutR.IsInside(MouseRef);
		D.L = BaseL + 1;
		if (bPrimary)
		{
			D.ChamferGradV(BX, FootY, BW, 36.f, 6.f, 3.f, 6.f, 3.f, bHov ? Hex(TEXT("1F6A8C")) : Hex(TEXT("0E4560")), Hex(TEXT("072030")));
			D.ChamferStroke(BX, FootY, BW, 36.f, 6.f, 3.f, 6.f, 3.f, bHov ? Gold : Cyan, 1.5f);
		}
		else
		{
			D.ChamferGradV(BX, FootY, BW, 36.f, 6.f, 3.f, 6.f, 3.f,
				bHov ? (bDanger ? WithA(KWUI::Red, 0.55f) : Hex(TEXT("1C4666"))) : Hex(TEXT("0A2033")), Hex(TEXT("05121D")));
			D.ChamferStroke(BX, FootY, BW, 36.f, 6.f, 3.f, 6.f, 3.f,
				bHov ? (bDanger ? Hex(TEXT("FF5A5F")) : Hex(TEXT("E8D49E"))) : Hex(TEXT("5E553A")), 1.2f);
		}
		D.L = BaseL + 2;
		D.TextV(Label, BX + BW * 0.5f, FootY + 18.f, Font(TEXT("Black"), 9.8f),
			bHov || bPrimary ? White : Hex(TEXT("E8D49E")), EAlign::Center);
	};

	DrawFooterBtn(OptExitRect, X + 20.f, 136.f, TEXT("Exit Game"), false, true);
	if (!IsInMainMenu())
	{
		DrawFooterBtn(OptMainMenuRect, X + 168.f, 136.f, TEXT("Main Menu"), false, false);
	}
	DrawFooterBtn(OptOkayRect, X + W - 296.f, 132.f, TEXT("Okay"), true, false);
	DrawFooterBtn(OptCancelRect, X + W - 152.f, 132.f, TEXT("Cancel"), false, false);
	D.L = BaseL;
}

bool AKWHUD::HandleOptionsMouseDown(FVector2f P, const FKey& Button, bool& bOutCapture)
{
	if (Button != EKeys::LeftMouseButton)
	{
		if (Button == EKeys::RightMouseButton && OptionsRebindIndex != INDEX_NONE)
		{
			OptionsRebindIndex = INDEX_NONE;
		}
		return true;
	}

	// If dropdown is open, test dropdown items first
	if (bOptionsLockDropdownOpen)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			if (OptLockItemRects[I].IsInside(P))
			{
				OptionsDraft.CameraLockMode = (EKWCameraLockMode)I;
				bOptionsLockDropdownOpen = false;
				return true;
			}
		}
		bOptionsLockDropdownOpen = false;
		if (OptLockDropRect.IsInside(P))
		{
			return true;
		}
	}

	// Cancel active key rebinding when clicking anywhere else
	if (OptionsRebindIndex != INDEX_NONE)
	{
		bool bClickedSame = OptKeyRects[OptionsRebindIndex].IsInside(P);
		OptionsRebindIndex = INDEX_NONE;
		if (bClickedSame)
		{
			return true;
		}
	}

	if (OptCloseRect.IsInside(P) || OptCancelRect.IsInside(P))
	{
		CloseOptions(false);
		return true;
	}
	if (OptOkayRect.IsInside(P))
	{
		CloseOptions(true);
		return true;
	}
	if (OptRestoreRect.IsInside(P))
	{
		OptionsDraft.ResetToDefaults();
		return true;
	}
	if (OptExitRect.IsInside(P))
	{
		QuitApplication();
		return true;
	}
	if (!IsInMainMenu() && OptMainMenuRect.IsInside(P))
	{
		CloseOptions(false);
		bPauseOpen = false;
		bPauseForced = false;
		if (AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr)
		{
			GM->ReturnToMainMenu();
		}
		else if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this))
		{
			Lan->ReturnToLocalMainMenu(this, MenuSelectedClass, MenuKillLimit, MenuTeamSize);
		}
		return true;
	}

	for (int32 I = 0; I < 5; ++I)
	{
		if (OptTabRects[I].IsInside(P))
		{
			OptionsTab = I;
			bOptionsLockDropdownOpen = false;
			return true;
		}
	}

	// Hotkeys tab interactions
	if (OptionsTab == 0)
	{
		if (OptQuickCastAllRect.IsInside(P))
		{
			OptionsDraft.SetQuickCastAll(true);
			return true;
		}
		if (OptNormalCastAllRect.IsInside(P))
		{
			OptionsDraft.SetQuickCastAll(false);
			return true;
		}
		if (OptQcIndicatorRect.IsInside(P))
		{
			OptionsDraft.bQuickCastWithIndicator = !OptionsDraft.bQuickCastWithIndicator;
			return true;
		}
		if (OptAdditionalToggleRect.IsInside(P))
		{
			bOptionsAdditionalExpanded = !bOptionsAdditionalExpanded;
			return true;
		}
		for (int32 I = 0; I < NumQcToggleSlots; ++I)
		{
			if (OptQcRects[I].IsInside(P))
			{
				if (bool* B = GetQcBoolPtr(OptionsDraft, I))
				{
					*B = !(*B);
				}
				return true;
			}
		}
		for (int32 I = 0; I < NumRebindSlots; ++I)
		{
			if (OptKeyRects[I].IsInside(P))
			{
				OptionsRebindIndex = I;
				return true;
			}
		}
	}

	// Video pill selectors
	if (OptionsTab == 1)
	{
		if (OptBestPendingFrames == 0 && OptBestRect.GetSize().X > 1.f && OptBestRect.IsInside(P))
		{
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
			OptBestNote.Reset();
			OptBestPendingFrames = 2;
			return true;
		}
		for (int32 I = 0; I < 3; ++I) if (OptVidModeRects[I].IsInside(P)) { OptionsDraft.WindowMode = I; return true; }
		for (int32 I = 0; I < 4; ++I) if (OptVidResRects[I].IsInside(P)) { OptionsDraft.ResolutionIndex = I; return true; }
		for (int32 I = 0; I < 4; ++I) if (OptVidQualRects[I].IsInside(P)) { OptionsDraft.QualityLevel = I; return true; }
		for (int32 I = 0; I < 4; ++I) if (OptVidFpsRects[I].IsInside(P)) { OptionsDraft.FrameRateIndex = I; return true; }
	}

	// Game Camera Lock Mode dropdown toggle
	if (OptionsTab == 4 && OptLockDropRect.IsInside(P))
	{
		bOptionsLockDropdownOpen = !bOptionsLockDropdownOpen;
		return true;
	}

	// Sliders (click + drag)
	for (int32 I = 0; I < NumOptSliders; ++I)
	{
		if (OptSliderRects[I].IsInside(P))
		{
			OptionsDragSlider = I;
			bOutCapture = true;
			HandleOptionsMouseMove(P);
			return true;
		}
	}

	// Checkboxes
	for (int32 I = 0; I < NumOptChecks; ++I)
	{
		if (OptCheckRects[I].IsInside(P))
		{
			if (bool* B = GetCheckBoolPtr(OptionsDraft, I))
			{
				*B = !(*B);
			}
			if (OptionsTab == 2)
			{
				if (UKWSettingsSubsystem* Settings = UKWSettingsSubsystem::Get(this))
				{
					Settings->ApplySettings(OptionsDraft, false, false);
				}
			}
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
			{
				Audio->PlayUiSfx(TEXT("ui_click"));
			}
			return true;
		}
	}

	return true; // swallow clicks while Options modal is open
}

void AKWHUD::HandleOptionsMouseMove(FVector2f P)
{
	if (OptionsDragSlider != INDEX_NONE && OptionsDragSlider >= 0 && OptionsDragSlider < NumOptSliders)
	{
		const FBox2f& Track = OptSliderRects[OptionsDragSlider];
		const float W = FMath::Max(1.f, Track.GetSize().X);
		const float Frac = FMath::Clamp((P.X - Track.Min.X) / W, 0.f, 1.f);
		if (int32* ValPtr = GetSliderIntPtr(OptionsDraft, OptionsDragSlider))
		{
			*ValPtr = OptionsDragSlider == 6 ? 60 + 5 * FMath::RoundToInt(Frac * 12.f) // HUD size: 60..120 % in steps of 5
				: OptionsDragSlider == 7 ? 50 + 5 * FMath::RoundToInt(Frac * 20.f) // cursor speed: 50..150 % in steps of 5
				: FMath::RoundToInt(Frac * 100.f);
			// Live-preview sound volume sliders (Master/SFX/Music/UI = indices 2..5)
			if (OptionsDragSlider >= 2 && OptionsDragSlider <= 5)
			{
				if (UKWSettingsSubsystem* Settings = UKWSettingsSubsystem::Get(this))
				{
					Settings->ApplySettings(OptionsDraft, false, false);
				}
			}
		}
	}
}

void AKWHUD::HandleOptionsMouseUp()
{
	const bool bWasAudioSlider = (OptionsDragSlider >= 2 && OptionsDragSlider <= 5);
	OptionsDragSlider = INDEX_NONE;
	if (bWasAudioSlider)
	{
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayUiSfx(TEXT("ui_click"));
		}
	}
}

bool AKWHUD::HandleOptionsKeyDown(const FKey& Key)
{
	if (!IsOptionsOpen() || OptionsRebindIndex == INDEX_NONE)
	{
		return false;
	}
	if (Key == EKeys::Escape)
	{
		OptionsRebindIndex = INDEX_NONE;
		OptionsRebindCancelTime = Now();
		return true;
	}
	if (Key == EKeys::LeftMouseButton || Key == EKeys::RightMouseButton || Key == EKeys::MiddleMouseButton)
	{
		return true;
	}
	if (FKey* TargetKey = GetRebindKeyPtr(OptionsDraft, OptionsRebindIndex))
	{
		// Avoid duplicate binding across slots by clearing the old duplicate cleanly
		for (int32 I = 0; I < NumRebindSlots; ++I)
		{
			if (I != OptionsRebindIndex)
			{
				if (FKey* Other = GetRebindKeyPtr(OptionsDraft, I))
				{
					if (*Other == Key)
					{
						*Other = *TargetKey; // swap cleanly!
					}
				}
			}
		}
		*TargetKey = Key;
	}
	OptionsRebindIndex = INDEX_NONE;
	return true;
}
