// Kachi Wars HUD — Three.js-derived Main Menu (left navigation rail + bottom-right 10-class Kachi quick selector dock
// over the live 3D arena dais), streamlined Pause Menu (Esc/F10), and Controls overlay.
// Only real, playable game features are surfaced — no showcase/VFX debug/web-only bloat.
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "Moba/KWOnlineSubsystem.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerState.h"

using namespace KWUI;

namespace
{
	FString ShortClassTag(const FKWHeroClassDef& Def)
	{
		FString Name = Def.DisplayName.ToString();
		Name.RemoveFromStart(TEXT("Kachi "), ESearchCase::IgnoreCase);
		if (Name.Equals(TEXT("Seraphina"), ESearchCase::IgnoreCase))
		{
			return TEXT("SERAPH");
		}
		return Name.ToUpper();
	}

	void DrawSpeedSlashes(FKWDraw& D, float X, float Y, float H)
	{
		const FLinearColor Cols[3] = { KWUI::Red, DeepRed, Cyan };
		const float Skew = H * 0.34f;
		const float W = 7.f;
		for (int32 I = 0; I < 3; ++I)
		{
			const float Bx = X + I * 12.f;
			const FVector2f Pts[4] = {
				FVector2f(Bx + Skew, Y),
				FVector2f(Bx + Skew + W, Y),
				FVector2f(Bx + W, Y + H),
				FVector2f(Bx, Y + H)
			};
			D.Poly(Pts, 4, WithA(Cols[I], I == 0 ? 1.f : 0.88f));
		}
	}

	void DrawPlayTriangle(FKWDraw& D, FVector2f C, float R, const FLinearColor& Col)
	{
		const FVector2f Pts[3] = {
			C + FVector2f(-R * 0.55f, -R * 0.78f),
			C + FVector2f(R * 0.85f, 0.f),
			C + FVector2f(-R * 0.55f, R * 0.78f)
		};
		D.Poly(Pts, 3, Col);
	}
}

// ---------------------------------------------------------------------------------------------------------- main menu

void AKWHUD::PaintMainMenu(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const TArray<FKWHeroClassDef>& Classes = UKWHeroData::GetClasses();
	const FKWHeroClassDef Sel = UKWHeroData::GetClassDef(MenuSelectedClass);
	const TArray<FKWSkillDef>& SelSkills = UKWHeroData::GetClassSkills(Sel.Id);
	const bool bRanged = UKWHeroData::IsRangedClass(Sel.Id);
	FString WeaponName, ArmorName;
	GetClassGearNames(Sel.Id, WeaponName, ArmorName);

	const float Pulse = 0.62f + 0.38f * FMath::Sin((float)Now() * 3.4f);

	// Soft atmospheric vignette along the left rail edge and bottom edge so panels pop against the 3D Coliseum
	D.L = BaseL;
	D.RectGradH(0.f, 0.f, 580.f, D.Size.Y, FLinearColor(0.015f, 0.045f, 0.08f, 0.64f), FLinearColor(0.015f, 0.045f, 0.08f, 0.f));
	D.RectGradV(0.f, D.Size.Y - 360.f, D.Size.X, 360.f, FLinearColor(0.01f, 0.03f, 0.06f, 0.f), FLinearColor(0.01f, 0.03f, 0.06f, 0.55f));

	// =========================================================================
	// 1. LEFT NAVIGATION RAIL (Three.js .menu-rail)
	// =========================================================================
	const float RX = 28.f, RY = 28.f, RW = 436.f, RH = D.Size.Y - 56.f;
	D.L = BaseL + 1;
	DrawPanel(D, RX, RY, RW, RH, 18.f, KWUI::Red, true);
	// Iconic 5 px PC Worth Red left edge bar + cyan top-right accent strip
	D.Rect(RX, RY + 18.f, 5.f, RH - 36.f, KWUI::Red);
	D.RectGradH(RX + RW - 160.f, RY, 146.f, 3.f, WithA(Cyan, 0.f), Cyan);

	// Brand Header: Official dark-background PC Worth horizontal logo (Image 2) in clearspace frame + 3 speed slashes
	const float HeadX = RX + 26.f, HeadY = RY + 20.f;
	const float BoxW = 276.f, BoxH = 60.f;
	D.Chamfer(HeadX, HeadY, BoxW, BoxH, 7.f, 7.f, 7.f, 7.f, Hex(TEXT("061420"), 0.88f));
	D.ChamferStroke(HeadX, HeadY, BoxW, BoxH, 7.f, 7.f, 7.f, 7.f, Hex(TEXT("D8E0E6"), 0.22f), 1.f);
	if (BrandLogo && BrandLogo->GetSizeY() > 0)
	{
		const float Aspect = (float)BrandLogo->GetSizeX() / (float)BrandLogo->GetSizeY();
		const float MaxW = BoxW - 26.f, MaxH = BoxH - 8.f;
		const float W = FMath::Min(MaxW, MaxH * Aspect);
		const float H = W / Aspect;
		D.L = BaseL + 2;
		D.Image(BrandLogoBrush, HeadX + (BoxW - W) * 0.5f, HeadY + (BoxH - H) * 0.5f, W, H);
	}
	else if (BrandMark)
	{
		D.L = BaseL + 2;
		D.Image(BrandBrush, HeadX + 14.f, HeadY + 11.f, 38.f, 38.f);
		D.TextV(TEXT("PC WORTH"), HeadX + 62.f, HeadY + 30.f, Font(TEXT("Black"), 15.5f), White);
	}
	D.L = BaseL + 1;
	DrawSpeedSlashes(D, RX + RW - 68.f, HeadY + 20.f, 20.f);

	// Gradient Divider with cyan PCB circuit node
	const float DivY = RY + 96.f;
	D.RectGradH(HeadX, DivY, (RW - 52.f) * 0.46f, 1.5f, KWUI::Red, WithA(Blue, 0.75f));
	D.RectGradH(HeadX + (RW - 52.f) * 0.46f, DivY, (RW - 52.f) * 0.54f, 1.5f, WithA(Blue, 0.75f), WithA(Blue, 0.f));
	D.Disc(FVector2f(HeadX + (RW - 52.f) * 0.46f, DivY + 0.75f), 4.f, Cyan);

	// Eyebrow + KACHI WARS Title + Tagline
	D.L = BaseL + 1;
	D.Disc(FVector2f(HeadX + 5.f, RY + 123.f), 5.f, WithA(Cyan, 0.25f * Pulse));
	D.Disc(FVector2f(HeadX + 5.f, RY + 123.f), 3.2f, WithA(Cyan, Pulse));
	D.L = BaseL + 2;
	D.TextV(TEXT("PC WORTH MOBA ARENA"), HeadX + 18.f, RY + 123.f, Font(TEXT("Bold"), 9.f), Cyan);

	const FSlateFontInfo TitleF = Font(TEXT("Black"), 40.f, 2.f, FLinearColor(0, 0, 0, 0.65f));
	const FVector2f KachiSz = D.Text(TEXT("KACHI "), HeadX - 2.f, RY + 136.f, TitleF, White);
	D.Text(TEXT("WARS"), HeadX - 2.f + KachiSz.X, RY + 136.f, TitleF, KWUI::Red);
	D.Text(TEXT("SOLO  \u00B7  LAN  \u00B7  ONLINE  \u00B7  UNITE & ARENA"), HeadX, RY + 200.f, Font(TEXT("Bold"), 9.2f), Silver);

	// ---- Mode Switcher Tabs: LOCAL SOLO | LAN LOBBY | ONLINE ----
	const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	const float BtnX = HeadX, BtnW = RW - 52.f;
	float CurY = RY + 224.f;
	const float ModeTabGap = 6.f;
	const float ModeTabW = (BtnW - ModeTabGap * 2.f) / 3.f;
	const float ModeTabH = 40.f;
	static const TCHAR* ModeLabels[3] = { TEXT("LOCAL SOLO"), TEXT("LAN LOBBY"), TEXT("ONLINE") };
	MenuModeTabRects[3] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	for (int32 I = 0; I < 3; ++I)
	{
		const float MX = BtnX + I * (ModeTabW + ModeTabGap);
		MenuModeTabRects[I] = FBox2f(FVector2f(MX, CurY), FVector2f(MX + ModeTabW, CurY + ModeTabH));
		const bool bAct = MenuModeTab == I;
		const bool bHov = MenuModeTabRects[I].IsInside(MouseRef);
		const FLinearColor Accent = I == 0 ? KWUI::Red : (I == 1 ? Cyan : Hex(TEXT("A855F7")));
		const float LabelMaxW = ModeTabW - 10.f;
		const float LabelPt = I == 2 ? 8.8f : 9.0f;
		FSlateFontInfo LabelF = Font(TEXT("Black"), LabelPt);
		if (D.Measure(ModeLabels[I], LabelF).X > LabelMaxW)
		{
			LabelF = Font(TEXT("Black"), LabelPt - 1.2f);
		}
		D.L = BaseL + 1;
		D.Chamfer(MX, CurY, ModeTabW, ModeTabH, 7.f, 3.f, 7.f, 3.f,
			bAct ? WithA(Accent, 0.28f) : (bHov ? Hex(TEXT("1C4666"), 0.72f) : Hex(TEXT("081B2B"), 0.86f)));
		D.ChamferStroke(MX, CurY, ModeTabW, ModeTabH, 7.f, 3.f, 7.f, 3.f,
			bAct ? Accent : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.8f : 1.f);
		if (bAct)
		{
			D.Rect(MX + 10.f, CurY + ModeTabH - 3.f, ModeTabW - 20.f, 3.f, Accent);
		}
		if (I == 2 && Online && (Online->IsInMatchmakingQueue() || Online->HasReconnectSession() || Online->IsServerReachable()))
		{
			const FLinearColor DotC = Online->IsInMatchmakingQueue()
				? Lerp(Cyan, Gold, Pulse)
				: (Online->HasReconnectSession() ? Gold : Emerald);
			D.Disc(FVector2f(MX + 12.f, CurY + 13.f), 3.2f, WithA(DotC, Pulse));
		}
		D.L = BaseL + 2;
		if (I == 2)
		{
			const bool bTabQueued = Online && Online->IsInMatchmakingQueue();
			const bool bHasRec = Online && Online->HasReconnectSession();
			const bool bSrvLive = Online && Online->IsServerReachable();
			const TCHAR* SubLbl = bTabQueued ? TEXT("IN QUEUE") : (bHasRec ? TEXT("RECONNECT") : (bSrvLive ? TEXT("SERVER LIVE") : TEXT("MULTIPLAYER")));
			const FLinearColor SubCol = bTabQueued ? Lerp(Cyan, Gold, Pulse) : (bHasRec ? Gold : (bSrvLive ? Emerald : (bAct ? Cyan : Hex(TEXT("D8B4FE")))));
			D.TextV(ModeLabels[I], MX + ModeTabW * 0.5f, CurY + 14.f, LabelF,
				bAct ? White : Hex(TEXT("D4E3F0")), EAlign::Center);
			D.TextV(SubLbl, MX + ModeTabW * 0.5f, CurY + 29.f, Font(TEXT("Bold"), 5.9f),
				SubCol, EAlign::Center);
		}
		else
		{
			D.TextV(ModeLabels[I], MX + ModeTabW * 0.5f, CurY + ModeTabH * 0.5f, LabelF,
				bAct ? White : Silver, EAlign::Center);
		}
	}
	CurY += ModeTabH + 14.f;

	// Clear mode-specific hit rects before painting active tab
	MenuArenaPlayRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuArenaHostRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuPlayRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuSpectateLocalRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineFindMatchRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineHostRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineServerRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlinePingRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineRefreshRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineReconnectRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineDismissReconnectRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuControlsRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuQuitRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineRoomRects.Reset();
	MenuOnlineWatchRects.Reset();
	MenuOnlineRoomEndpoints.Reset();
	MenuOnlineRoomNames.Reset();
	MenuOnlineRoomRelays.Reset();
	MenuOnlineRoomIds.Reset();
	MenuOnlineRoomLocked.Reset();
	MenuOnlineHostPassRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOnlineHostPassShowRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuLanHostRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuLanRefreshRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuLanIpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuLanJoinIpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuLanWatchIpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuFillBotsRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	for (int32 I = 0; I < 5; ++I) { MenuTeamRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector); }
	for (int32 I = 0; I < 4; ++I) { MenuKillRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector); MenuLanTeamRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector); MenuDiffRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector); }
	for (int32 I = 0; I < 5; ++I) { MenuMapRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector); }
	MenuLanRoomRects.Reset();
	MenuLanWatchRects.Reset();
	MenuLanRoomEndpoints.Reset();

	static const int32 TeamChoices[5] = { 1, 2, 3, 4, 5 };
	static const int32 KillChoices[4] = { 15, 30, 50, 100 };

	if (MenuModeTab == 0)
	{
		// =====================================================================
		// TAB 0: LOCAL SOLO (vs AI) + SPECTATE AI MATCH
		// =====================================================================
		MenuPlayRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + 74.f));
		const bool bPlayHover = MenuPlayRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(BtnX + 2.f, CurY + 4.f, BtnW, 74.f, 12.f, 4.f, 12.f, 4.f, WithA(KWUI::Red, bPlayHover ? 0.45f : 0.28f));
		D.ChamferGradV(BtnX, CurY, BtnW, 74.f, 12.f, 4.f, 12.f, 4.f,
			bPlayHover ? Hex(TEXT("E71E24")) : KWUI::Red, bPlayHover ? KWUI::Red : DeepRed);
		D.Rect(BtnX, CurY + 10.f, 4.f, 54.f, White);
		D.ChamferStroke(BtnX, CurY, BtnW, 74.f, 12.f, 4.f, 12.f, 4.f, bPlayHover ? White : WithA(White, 0.35f), 1.5f);
		D.Chamfer(BtnX + 14.f, CurY + 17.f, 40.f, 40.f, 6.f, 6.f, 6.f, 6.f, FLinearColor(0.f, 0.f, 0.f, 0.24f));
		DrawPlayTriangle(D, FVector2f(BtnX + 34.f, CurY + 37.f), 9.5f, White);
		D.L = BaseL + 2;
		// KACHI ARENA map: PLAY = arena quick play, the spectate slot below = host an arena room (see HandleMouseDown)
		const bool bSoloArenaMap = MenuMapIndex == MenuMapKachiArena;
		const bool bSoloTropicalMap = MenuMapIndex == MenuMapTropical;
		D.Text(bSoloArenaMap ? TEXT("PLAY KACHI ARENA") : (bSoloTropicalMap ? TEXT("PLAY TROPICAL UNITE") : TEXT("PLAY LOCAL ARENA")), BtnX + 66.f, CurY + 14.f, Font(TEXT("Black"), 15.f), White);
		if (bSoloArenaMap)
		{
			D.Text(TEXT("16-Hero Brawl  \u00B7  Quick Play  \u00B7  Browser Mode"),
				BtnX + 66.f, CurY + 42.f, Font(TEXT("Medium"), 7.8f), FLinearColor(1.f, 1.f, 1.f, 0.88f));
		}
		else if (bSoloTropicalMap)
		{
			D.Text(FString::Printf(TEXT("%dv%d  \u00B7  10:00 Point Scoring  \u00B7  %s  \u00B7  Unite"),
				MenuTeamSize, MenuTeamSize, MenuFillBots ? KWAiDifficultyName(MenuAiDifficulty) : TEXT("AI OFF")),
				BtnX + 66.f, CurY + 42.f, Font(TEXT("Medium"), 7.8f), FLinearColor(1.f, 1.f, 1.f, 0.88f));
		}
		else
		{
			D.Text(FString::Printf(TEXT("%dv%d  \u00B7  %dK  \u00B7  %s  \u00B7  %s"),
				MenuTeamSize, MenuTeamSize, MenuKillLimit,
				MenuFillBots ? KWAiDifficultyName(MenuAiDifficulty) : TEXT("AI OFF"),
				MenuMapIndex == 1 ? TEXT("3-Lane Rift") : (MenuMapIndex == 2 ? TEXT("Skybridge ARAM") : TEXT("Classic"))),
				BtnX + 66.f, CurY + 42.f, Font(TEXT("Medium"), 7.8f), FLinearColor(1.f, 1.f, 1.f, 0.88f));
		}
		D.TextV(TEXT("\u25B6"), BtnX + BtnW - 18.f, CurY + 37.f, Font(TEXT("Black"), 12.5f), White, EAlign::Right);

		// ---- Watch AI Match (Spectator Mode) CTA ----
		CurY += 84.f;
		const float SpecH = 46.f;
		const FLinearColor SpecCol = Hex(TEXT("A855F7"));
		MenuSpectateLocalRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + SpecH));
		const bool bSpecHover = MenuSpectateLocalRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.ChamferGradV(BtnX, CurY, BtnW, SpecH, 10.f, 3.f, 10.f, 3.f,
			bSpecHover ? Hex(TEXT("4C1D95"), 0.92f) : Hex(TEXT("1B1235"), 0.90f),
			bSpecHover ? Hex(TEXT("2E1065"), 0.94f) : Hex(TEXT("0D1628"), 0.94f));
		D.Rect(BtnX, CurY + 7.f, 3.5f, SpecH - 14.f, bSpecHover ? Cyan : SpecCol);
		D.ChamferStroke(BtnX, CurY, BtnW, SpecH, 10.f, 3.f, 10.f, 3.f, bSpecHover ? Cyan : WithA(SpecCol, 0.82f), 1.3f);
		// Broadcast eye ring glyph on left
		const FVector2f EyeC(BtnX + 28.f, CurY + SpecH * 0.5f);
		D.Ring(EyeC, 7.5f, 9.5f, bSpecHover ? Cyan : SpecCol);
		D.Disc(EyeC, 4.f, bSpecHover ? White : Cyan);
		D.L = BaseL + 2;
		if (bSoloArenaMap)
		{
			D.Text(TEXT("HOST KACHI ARENA ROOM"), BtnX + 48.f, CurY + 8.f, Font(TEXT("Black"), 10.4f), White);
			D.Text(TEXT("Create your own brawl room  \u00B7  invite friends"),
				BtnX + 48.f, CurY + 26.f, Font(TEXT("Medium"), 7.3f), Hex(TEXT("D8B4FE")));
		}
		else
		{
			D.Text(TEXT("WATCH AI MATCH  (SPECTATE)"), BtnX + 48.f, CurY + 8.f, Font(TEXT("Black"), 10.4f), White);
			D.Text(FString::Printf(TEXT("Full %dv%d AI Battle  \u00B7  %s  \u00B7  Broadcast HUD"),
				MenuTeamSize, MenuTeamSize,
				MenuMapIndex == 1 ? TEXT("3-Lane Cyber Rift") : (MenuMapIndex == 2 ? TEXT("Skybridge ARAM") : (MenuMapIndex == 3 ? TEXT("Tropical Unite") : TEXT("Classic Coliseum")))),
				BtnX + 48.f, CurY + 26.f, Font(TEXT("Medium"), 7.3f), Hex(TEXT("D8B4FE")));
		}
		D.TextV(TEXT("\u25B6"), BtnX + BtnW - 18.f, CurY + SpecH * 0.5f, Font(TEXT("Black"), 10.5f), bSpecHover ? Cyan : SpecCol, EAlign::Right);

		// ---- Inline Match Settings Card (Team Size + Kill Limit + AI Difficulty + Arena Map) ----
		CurY += SpecH + 10.f;
		const float SetH = 330.f;
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, SetH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.80f));
		D.ChamferStroke(BtnX, CurY, BtnW, SetH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("22618A"), 0.72f), 1.1f);
		D.Rect(BtnX + 12.f, CurY, 84.f, 2.f, Cyan);
		D.L = BaseL + 2;
		D.Text(TEXT("MATCH SETTINGS"), BtnX + 16.f, CurY + 10.f, Font(TEXT("Black"), 8.3f), Cyan);

		// AI BOTS ON / OFF Toggle Pill on Match Settings Header
		const float AiBtnW = 128.f, AiBtnH = 22.f;
		MenuFillBotsRect = FBox2f(FVector2f(BtnX + BtnW - 16.f - AiBtnW, CurY + 6.f), FVector2f(BtnX + BtnW - 16.f, CurY + 6.f + AiBtnH));
		const bool bAiHov = MenuFillBotsRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuFillBotsRect.Min.X, MenuFillBotsRect.Min.Y, AiBtnW, AiBtnH, 4.f, 2.f, 4.f, 2.f,
			MenuFillBots ? WithA(Emerald, 0.28f) : WithA(KWUI::Red, 0.30f));
		D.ChamferStroke(MenuFillBotsRect.Min.X, MenuFillBotsRect.Min.Y, AiBtnW, AiBtnH, 4.f, 2.f, 4.f, 2.f,
			bAiHov ? White : (MenuFillBots ? Emerald : Hex(TEXT("FF6B70"))), 1.2f);
		D.L = BaseL + 2;
		D.TextV(MenuFillBots ? TEXT("AI BOTS: ON") : TEXT("AI BOTS: OFF"), MenuFillBotsRect.GetCenter().X, MenuFillBotsRect.GetCenter().Y,
			Font(TEXT("Black"), 7.2f), MenuFillBots ? Emerald : Hex(TEXT("FF9A9E")), EAlign::Center);

		D.Text(TEXT("TEAM SIZE"), BtnX + 16.f, CurY + 32.f, Font(TEXT("Bold"), 7.2f), Hex(TEXT("8FB3CC")));
		const float PillGap = 6.f;
		const float PillW5 = (BtnW - 32.f - PillGap * 4.f) / 5.f;
		const float PillW = (BtnW - 32.f - PillGap * 3.f) / 4.f;
		const float PillH = 31.f;
		for (int32 I = 0; I < 5; ++I)
		{
			const float PX = BtnX + 16.f + I * (PillW5 + PillGap);
			const float PY = CurY + 48.f;
			MenuTeamRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW5, PY + PillH));
			const bool bAct = MenuTeamSize == TeamChoices[I];
			const bool bHov = MenuTeamRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW5, PillH, 6.f, 2.f, 6.f, 2.f,
				bAct ? Hex(TEXT("1D8FE1"), 0.36f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW5, PillH, 6.f, 2.f, 6.f, 2.f,
				bAct ? Cyan : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.6f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("%dv%d"), TeamChoices[I], TeamChoices[I]),
				PX + PillW5 * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), 8.8f), bAct ? White : Silver, EAlign::Center);
		}

		D.L = BaseL + 2;
		D.Text(TEXT("KILL LIMIT"), BtnX + 16.f, CurY + 89.f, Font(TEXT("Bold"), 7.2f), Hex(TEXT("8FB3CC")));
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 16.f + I * (PillW + PillGap);
			const float PY = CurY + 105.f;
			MenuKillRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW, PY + PillH));
			const bool bAct = MenuKillLimit == KillChoices[I];
			const bool bHov = MenuKillRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW, PillH, 6.f, 2.f, 6.f, 2.f,
				bAct ? WithA(KWUI::Red, 0.38f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW, PillH, 6.f, 2.f, 6.f, 2.f,
				bAct ? Hex(TEXT("FF5A5F")) : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.6f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("%d"), KillChoices[I]),
				PX + PillW * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), 9.8f), bAct ? White : Silver, EAlign::Center);
		}

		// ---- AI DIFFICULTY selector: EASY | NORMAL | HARD | EXTREME ----
		D.L = BaseL + 2;
		D.Text(TEXT("AI DIFFICULTY"), BtnX + 16.f, CurY + 146.f, Font(TEXT("Bold"), 7.2f), Hex(TEXT("8FB3CC")));
		static const TCHAR* DiffLabels[4] = { TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD"), TEXT("EXTREME") };
		const FLinearColor DiffCols[4] = { Emerald, Cyan, Hex(TEXT("F59E0B")), Hex(TEXT("EF4444")) };
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 16.f + I * (PillW + PillGap);
			const float PY = CurY + 162.f;
			MenuDiffRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW, PY + PillH));
			const bool bAct = (int32)MenuAiDifficulty == I;
			const bool bHov = MenuDiffRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW, PillH, 6.f, 2.f, 6.f, 2.f,
				bAct ? WithA(DiffCols[I], 0.34f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW, PillH, 6.f, 2.f, 6.f, 2.f,
				bAct ? DiffCols[I] : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.7f : 1.f);
			if (bAct)
			{
				D.Rect(PX + 8.f, PY + PillH - 3.f, PillW - 16.f, 2.5f, DiffCols[I]);
			}
			D.L = BaseL + 2;
			D.TextV(DiffLabels[I], PX + PillW * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), I == 3 ? 7.6f : 8.2f), bAct ? White : Silver, EAlign::Center);
		}

		// ---- ARENA MAP selector (2-row 5-pill grid: Row 1 = CLASSIC | 3-LANE | SKYBRIDGE, Row 2 = TROPICAL | KACHI ARENA) ----
		D.L = BaseL + 2;
		D.Text(TEXT("ARENA MAP"), BtnX + 16.f, CurY + 202.f, Font(TEXT("Bold"), 7.2f), Hex(TEXT("8FB3CC")));
		const float MapRow1W = (BtnW - 32.f - PillGap * 2.f) / 3.f;
		const float MapRow2W = (BtnW - 32.f - PillGap) * 0.5f;
		const float MapPillH = 42.f;
		static const TCHAR* MapTitles[5] = { TEXT("CLASSIC"), TEXT("3-LANE"), TEXT("SKYBRIDGE"), TEXT("TROPICAL"), TEXT("KACHI ARENA") };
		static const TCHAR* MapSubs[5] = { TEXT("Coliseum 5v5"), TEXT("Fog \u00B7 Jungle"), TEXT("1-Lane ARAM"), TEXT("Unite 10-Min"), TEXT("16-Hero Brawl") };
		const FLinearColor TropicalCol = Hex(TEXT("14B8A6"));
		for (int32 I = 0; I < 5; ++I)
		{
			const bool bRow2 = I >= 3;
			const float CurW = bRow2 ? MapRow2W : MapRow1W;
			const float PX = BtnX + 16.f + (bRow2 ? (I - 3) : I) * (CurW + PillGap);
			const float PY = CurY + (bRow2 ? 266.f : 218.f);
			MenuMapRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + CurW, PY + MapPillH));
			const bool bAct = MenuMapIndex == I;
			const bool bHov = MenuMapRects[I].IsInside(MouseRef);
			const FLinearColor MapCol = I == MenuMapKachiArena ? Hex(TEXT("F5B82E"))
				: (I == MenuMapTropical ? TropicalCol : (I == 2 ? Cyan : (I == 1 ? Lerp(Cyan, Hex(TEXT("A855F7")), 0.48f) : Gold)));
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, CurW, MapPillH, 7.f, 2.f, 7.f, 2.f,
				bAct ? WithA(MapCol, 0.28f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, CurW, MapPillH, 7.f, 2.f, 7.f, 2.f,
				bAct ? MapCol : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.7f : 1.f);
			if (bAct)
			{
				D.Rect(PX + 8.f, PY + MapPillH - 3.f, CurW - 16.f, 2.5f, MapCol);
			}
			if (I == MenuMapTropical || I == MenuMapKachiArena)
			{
				const float ChipW = I == MenuMapTropical ? 32.f : 25.f;
				D.Chamfer(PX + CurW - ChipW - 3.f, PY + 3.f, ChipW, 11.f, 3.f, 1.f, 3.f, 1.f, MapCol);
			}
			D.L = BaseL + 2;
			if (I == MenuMapTropical)
			{
				D.TextV(TEXT("UNITE"), PX + CurW - 19.f, PY + 8.5f, Font(TEXT("Black"), 5.2f), Ink, EAlign::Center);
			}
			else if (I == MenuMapKachiArena)
			{
				D.TextV(TEXT("NEW"), PX + CurW - 15.5f, PY + 8.5f, Font(TEXT("Black"), 5.3f), Ink, EAlign::Center);
			}
			D.TextV(MapTitles[I], PX + CurW * 0.5f, PY + 16.f, Font(TEXT("Black"), bRow2 ? 8.2f : 7.8f), bAct ? White : Silver, EAlign::Center);
			D.TextV(MapSubs[I], PX + CurW * 0.5f, PY + 31.f, Font(TEXT("Bold"), 6.1f), bAct ? MapCol : Hex(TEXT("7FA6C2")), EAlign::Center);
		}

		// KACHI ARENA launch status / error (same message the KACHI ARENA tab shows), in the strip under the map pills
		if (bSoloArenaMap && !MenuArenaStatus.IsEmpty()
			&& (FPlatformTime::Seconds() - MenuArenaStatusTime) < (bMenuArenaStatusError ? 20.0 : 8.0))
		{
			D.L = BaseL + 2;
			D.TextV(MenuArenaStatus.Left(64), BtnX + 16.f, CurY + 319.f, Font(TEXT("Bold"), 6.8f),
				bMenuArenaStatusError ? Hex(TEXT("FF9A9E")) : Gold);
		}

		// ---- Secondary Buttons: CONTROLS & QUIT GAME ----
		CurY += SetH + 12.f;
		MenuControlsRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + 56.f));
		const bool bCtrlHov = MenuControlsRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, 56.f, 10.f, 3.f, 10.f, 3.f, bCtrlHov ? Hex(TEXT("22618A"), 0.65f) : Hex(TEXT("17222B"), 0.84f));
		D.Rect(BtnX, CurY + 8.f, 3.f, 40.f, bCtrlHov ? Cyan : Blue);
		D.ChamferStroke(BtnX, CurY, BtnW, 56.f, 10.f, 3.f, 10.f, 3.f, bCtrlHov ? Cyan : Hex(TEXT("1D8FE1"), 0.38f), 1.2f);
		D.L = BaseL + 2;
		D.Text(TEXT("OPTIONS / SETTINGS"), BtnX + 18.f, CurY + 10.f, Font(TEXT("Black"), 11.2f), White);
		D.Text(TEXT("Hotkeys · Quick Cast · Camera · Gameplay · Video · Sound"), BtnX + 18.f, CurY + 32.f, Font(TEXT("Medium"), 7.4f), Silver);
		D.TextV(TEXT("\u2192"), BtnX + BtnW - 18.f, CurY + 28.f, Font(TEXT("Black"), 12.f), Cyan, EAlign::Right);

#if !(defined(PLATFORM_WASM) && PLATFORM_WASM)
		CurY += 68.f;
		MenuQuitRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + 48.f));
		const bool bQuitHov = MenuQuitRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, 48.f, 8.f, 3.f, 8.f, 3.f, bQuitHov ? WithA(KWUI::Red, 0.35f) : Hex(TEXT("0A1B29"), 0.78f));
		D.Rect(BtnX, CurY + 8.f, 3.f, 32.f, bQuitHov ? Hex(TEXT("FF5A5F")) : Hex(TEXT("5C768A")));
		D.ChamferStroke(BtnX, CurY, BtnW, 48.f, 8.f, 3.f, 8.f, 3.f, bQuitHov ? Hex(TEXT("FF5A5F")) : Hex(TEXT("3B5163"), 0.8f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("QUIT GAME"), BtnX + 18.f, CurY + 24.f, Font(TEXT("Black"), 10.5f), bQuitHov ? White : Silver);
#endif
	}
	else if (MenuModeTab == 1)
	{
		// =====================================================================
		// TAB 1: LAN MULTIPLAYER (Room Lobby + Hero Select + UDP Auto-Discovery + Direct IP)
		// =====================================================================
		const UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this);
		const FString LocalIp = Lan ? Lan->GetLocalIPv4() : TEXT("127.0.0.1");

		// 1. Primary Red CTA: CREATE LAN LOBBY
		const float HostH = 74.f;
		MenuLanHostRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + HostH));
		const bool bHostHov = MenuLanHostRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(BtnX + 2.f, CurY + 3.f, BtnW, HostH, 12.f, 4.f, 12.f, 4.f, WithA(KWUI::Red, bHostHov ? 0.45f : 0.28f));
		D.ChamferGradV(BtnX, CurY, BtnW, HostH, 12.f, 4.f, 12.f, 4.f,
			bHostHov ? Hex(TEXT("E71E24")) : KWUI::Red, bHostHov ? KWUI::Red : DeepRed);
		D.Rect(BtnX, CurY + 10.f, 4.f, HostH - 20.f, White);
		D.ChamferStroke(BtnX, CurY, BtnW, HostH, 12.f, 4.f, 12.f, 4.f, bHostHov ? White : WithA(White, 0.35f), 1.5f);
		D.Chamfer(BtnX + 14.f, CurY + 17.f, 40.f, 40.f, 6.f, 6.f, 6.f, 6.f, FLinearColor(0.f, 0.f, 0.f, 0.24f));
		DrawPlayTriangle(D, FVector2f(BtnX + 34.f, CurY + 37.f), 9.5f, White);
		D.L = BaseL + 2;
		D.Text(TEXT("CREATE LAN LOBBY"), BtnX + 66.f, CurY + 15.f, Font(TEXT("Black"), 15.f), White);
		const FString LanHostSub = (MenuMapIndex == MenuMapTropical)
			? FString::Printf(TEXT("%dv%d  \u00B7  10:00 Unite  \u00B7  Tropical Unite"), MenuTeamSize, MenuTeamSize)
			: FString::Printf(TEXT("%dv%d  \u00B7  First to %d  \u00B7  %s"),
				MenuTeamSize, MenuTeamSize, MenuKillLimit,
				MenuMapIndex == 1 ? TEXT("3-Lane Cyber Rift") : (MenuMapIndex == 2 ? TEXT("Skybridge ARAM") : TEXT("Classic Coliseum")));
		D.Text(LanHostSub, BtnX + 66.f, CurY + 42.f, Font(TEXT("Medium"), 8.1f), FLinearColor(1.f, 1.f, 1.f, 0.88f));
		D.TextV(TEXT("\u25B6"), BtnX + BtnW - 18.f, CurY + HostH * 0.5f, Font(TEXT("Black"), 12.5f), White, EAlign::Right);

		// 2. Host Settings + Local LAN IP Card (+ Arena Map selector)
		CurY += HostH + 10.f;
		const float LanSetH = 240.f;
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, LanSetH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.84f));
		D.ChamferStroke(BtnX, CurY, BtnW, LanSetH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("22618A"), 0.72f), 1.1f);
		D.Rect(BtnX + 12.f, CurY, 90.f, 2.f, Cyan);
		D.Rect(BtnX + 14.f, CurY + 33.f, BtnW - 28.f, 1.f, Hex(TEXT("22618A"), 0.45f));
		D.L = BaseL + 2;
		D.TextV(TEXT("YOUR LAN IP"), BtnX + 14.f, CurY + 17.f, Font(TEXT("Black"), 7.6f), Hex(TEXT("8FB3CC")));
		D.TextV(FString::Printf(TEXT("%s:%d"), *LocalIp, UKWLanSubsystem::GamePort),
			BtnX + BtnW - 14.f, CurY + 17.f, Font(TEXT("Black"), 9.2f), Cyan, EAlign::Right);

		const float PillGap = 6.f;
		const float PillW5 = (BtnW - 28.f - PillGap * 4.f) / 5.f;
		const float PillW4 = (BtnW - 28.f - PillGap * 3.f) / 4.f;
		const float PillH = 29.f;
		D.Text(TEXT("TEAM SIZE"), BtnX + 14.f, CurY + 40.f, Font(TEXT("Bold"), 7.f), Hex(TEXT("8FB3CC")));
		for (int32 I = 0; I < 5; ++I)
		{
			const float PX = BtnX + 14.f + I * (PillW5 + PillGap);
			const float PY = CurY + 54.f;
			MenuTeamRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW5, PY + PillH));
			const bool bAct = MenuTeamSize == TeamChoices[I];
			const bool bHov = MenuTeamRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW5, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? Hex(TEXT("1D8FE1"), 0.36f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW5, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? Cyan : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("%dv%d"), TeamChoices[I], TeamChoices[I]),
				PX + PillW5 * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), 8.2f), bAct ? White : Silver, EAlign::Center);
		}

		D.L = BaseL + 2;
		D.Text(TEXT("KILL LIMIT"), BtnX + 14.f, CurY + 90.f, Font(TEXT("Bold"), 7.f), Hex(TEXT("8FB3CC")));
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 14.f + I * (PillW4 + PillGap);
			const float PY = CurY + 104.f;
			MenuKillRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW4, PY + PillH));
			const bool bAct = MenuKillLimit == KillChoices[I];
			const bool bHov = MenuKillRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? WithA(KWUI::Red, 0.38f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? Hex(TEXT("FF5A5F")) : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("%d"), KillChoices[I]),
				PX + PillW4 * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), 9.f), bAct ? White : Silver, EAlign::Center);
		}

		D.L = BaseL + 2;
		D.Text(TEXT("JOIN ROLE / TEAM"), BtnX + 14.f, CurY + 140.f, Font(TEXT("Bold"), 7.f), Hex(TEXT("8FB3CC")));
		static const TCHAR* LanTeamNames[4] = { TEXT("AUTO"), TEXT("RED"), TEXT("BLUE"), TEXT("SPECTATE") };
		static const int32 LanTeamVals[4] = { -1, 0, 1, 2 };
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 14.f + I * (PillW4 + PillGap);
			const float PY = CurY + 154.f;
			MenuLanTeamRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW4, PY + PillH));
			const bool bAct = MenuLanPreferredTeam == LanTeamVals[I];
			const bool bHov = MenuLanTeamRects[I].IsInside(MouseRef);
			const FLinearColor TC = I == 1 ? KWUI::Red : (I == 2 ? Blue : (I == 3 ? Hex(TEXT("A855F7")) : Cyan));
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? WithA(TC, 0.36f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? TC : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(LanTeamNames[I], PX + PillW4 * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), I == 3 ? 7.2f : 8.f), bAct ? White : Silver, EAlign::Center);
		}

		D.L = BaseL + 2;
		D.Text(TEXT("ARENA MAP"), BtnX + 14.f, CurY + 189.f, Font(TEXT("Bold"), 7.f), Hex(TEXT("8FB3CC")));
		const float LanMapGap = 5.f;
		const float LanMapW = (BtnW - 28.f - LanMapGap * 3.f) / 4.f;
		static const TCHAR* LanMapNames[4] = { TEXT("CLASSIC"), TEXT("3-LANE"), TEXT("SKYBRIDGE"), TEXT("TROPICAL") };
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 14.f + I * (LanMapW + LanMapGap);
			const float PY = CurY + 203.f;
			MenuMapRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + LanMapW, PY + PillH));
			const bool bAct = MenuMapIndex == I;
			const bool bHov = MenuMapRects[I].IsInside(MouseRef);
			const FLinearColor MC = I == MenuMapTropical ? Hex(TEXT("14B8A6"))
				: (I == 2 ? Cyan : (I == 1 ? Lerp(Cyan, Hex(TEXT("A855F7")), 0.48f) : Gold));
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, LanMapW, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? WithA(MC, 0.32f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, LanMapW, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? MC : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(LanMapNames[I], PX + LanMapW * 0.5f, PY + PillH * 0.5f, Font(TEXT("BoldCondensed"), 7.3f), bAct ? White : Silver, EAlign::Center);
		}

		// 3. Auto-Discovered LAN Rooms Card
		CurY += LanSetH + 10.f;
		const float RoomsH = 158.f;
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, RoomsH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.84f));
		D.ChamferStroke(BtnX, CurY, BtnW, RoomsH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("22618A"), 0.72f), 1.1f);
		D.Disc(FVector2f(BtnX + 18.f, CurY + 18.f), 3.6f, WithA(Emerald, Pulse));
		D.L = BaseL + 2;
		static const TArray<FKWLanServerInfo> EmptyRooms;
		const TArray<FKWLanServerInfo>& Rooms = Lan ? Lan->GetDiscoveredServers() : EmptyRooms;
		D.TextV(FString::Printf(TEXT("LAN ROOMS (%d)"), Rooms.Num()), BtnX + 28.f, CurY + 18.f, Font(TEXT("Black"), 8.4f), Cyan);

		MenuLanRefreshRect = FBox2f(FVector2f(BtnX + BtnW - 80.f, CurY + 6.f), FVector2f(BtnX + BtnW - 12.f, CurY + 28.f));
		const bool bRefHov = MenuLanRefreshRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuLanRefreshRect.Min.X, MenuLanRefreshRect.Min.Y, 68.f, 22.f, 4.f, 2.f, 4.f, 2.f,
			bRefHov ? Hex(TEXT("22618A"), 0.75f) : Hex(TEXT("0D263A"), 0.9f));
		D.ChamferStroke(MenuLanRefreshRect.Min.X, MenuLanRefreshRect.Min.Y, 68.f, 22.f, 4.f, 2.f, 4.f, 2.f,
			bRefHov ? Cyan : Hex(TEXT("22618A"), 0.7f), 1.f);
		D.L = BaseL + 2;
		D.TextV(TEXT("REFRESH"), MenuLanRefreshRect.GetCenter().X, MenuLanRefreshRect.GetCenter().Y, Font(TEXT("Black"), 6.8f), bRefHov ? White : Silver, EAlign::Center);

		if (Rooms.Num() == 0)
		{
			D.L = BaseL + 2;
			D.TextV(TEXT("Scanning local subnet (UDP 17777)..."), BtnX + BtnW * 0.5f, CurY + 84.f, Font(TEXT("Bold"), 8.6f), Silver, EAlign::Center);
			D.TextV(TEXT("Click HOST LAN MATCH above or join by IP below"), BtnX + BtnW * 0.5f, CurY + 108.f, Font(TEXT("Medium"), 7.4f), Hex(TEXT("7FA6C2")), EAlign::Center);
		}
		else
		{
			const int32 MaxShow = FMath::Min(3, Rooms.Num());
			for (int32 I = 0; I < MaxShow; ++I)
			{
				const FKWLanServerInfo& Rm = Rooms[I];
				const float RowY = CurY + 34.f + I * 40.f;
				const float RowH = 36.f;
				const FBox2f RowR(FVector2f(BtnX + 12.f, RowY), FVector2f(BtnX + BtnW - 12.f, RowY + RowH));
				const float JoinW = 46.f, WatchW = 52.f;
				const float Jx = RowR.Max.X - JoinW - 6.f;
				const float Wx = Jx - WatchW - 5.f;
				const FBox2f WatchR(FVector2f(Wx, RowY + 6.f), FVector2f(Wx + WatchW, RowY + 30.f));
				MenuLanRoomRects.Add(RowR);
				MenuLanWatchRects.Add(WatchR);
				MenuLanRoomEndpoints.Add(Rm.EndpointString());
				const bool bWatchHov = WatchR.IsInside(MouseRef);
				const bool bRowHov = RowR.IsInside(MouseRef) && !bWatchHov;
				D.L = BaseL + 1;
				D.Chamfer(RowR.Min.X, RowR.Min.Y, RowR.GetSize().X, RowH, 6.f, 2.f, 6.f, 2.f,
					(bRowHov || bWatchHov) ? Hex(TEXT("1D8FE1"), 0.24f) : Hex(TEXT("0B2133"), 0.9f));
				D.ChamferStroke(RowR.Min.X, RowR.Min.Y, RowR.GetSize().X, RowH, 6.f, 2.f, 6.f, 2.f,
					bWatchHov ? Hex(TEXT("C084FC")) : (bRowHov ? Cyan : Hex(TEXT("22618A"), 0.65f)), 1.1f);
				// WATCH (Spectate) chip
				D.Chamfer(WatchR.Min.X, WatchR.Min.Y, WatchW, 24.f, 4.f, 2.f, 4.f, 2.f,
					bWatchHov ? Hex(TEXT("A855F7")) : Hex(TEXT("581C87"), 0.92f));
				D.ChamferStroke(WatchR.Min.X, WatchR.Min.Y, WatchW, 24.f, 4.f, 2.f, 4.f, 2.f,
					bWatchHov ? White : Hex(TEXT("C084FC"), 0.85f), 1.f);
				// JOIN chip
				D.Chamfer(Jx, RowY + 7.f, JoinW, 24.f, 4.f, 2.f, 4.f, 2.f, bRowHov ? Emerald : Hex(TEXT("1D8FE1"), 0.88f));
				D.L = BaseL + 2;
				D.Text(FString::Printf(TEXT("%s (%s)"), *Rm.HostName.Left(10), *Rm.Address),
					RowR.Min.X + 8.f, RowY + 4.f, Font(TEXT("Black"), 7.8f), White);
				const FString PhaseBadge = !Rm.IsCompatibleBuild() ? TEXT("OLD BUILD")
					: (Rm.Phase.Equals(TEXT("LOBBY"), ESearchCase::IgnoreCase) ? TEXT("IN LOBBY")
						: (Rm.Phase.Equals(TEXT("PICKING"), ESearchCase::IgnoreCase) ? TEXT("DRAFT") : TEXT("LIVE")));
				D.Text(FString::Printf(TEXT("%s \u00B7 %dv%d \u00B7 %d/%dP \u00B7 %dK"),
					*PhaseBadge, Rm.TeamSize, Rm.TeamSize, Rm.PlayerCount, Rm.MaxPlayers, Rm.KillLimit),
					RowR.Min.X + 8.f, RowY + 20.f, Font(TEXT("Medium"), 6.8f),
					!Rm.IsCompatibleBuild() ? Hex(TEXT("FF6B70")) : (Rm.Phase.Equals(TEXT("LOBBY"), ESearchCase::IgnoreCase) ? Cyan : (Rm.Phase.Equals(TEXT("PICKING"), ESearchCase::IgnoreCase) ? Gold : Hex(TEXT("9AD7FF")))));
				D.TextV(TEXT("WATCH"), WatchR.GetCenter().X, WatchR.GetCenter().Y, Font(TEXT("Black"), 7.0f), White, EAlign::Center);
				D.TextV(TEXT("JOIN"), Jx + JoinW * 0.5f, RowY + 19.f, Font(TEXT("Black"), 7.2f), White, EAlign::Center);
			}
		}

		// 4. Direct IP Join / Watch Card
		CurY += RoomsH + 10.f;
		const float IpCardH = 78.f;
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, IpCardH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.84f));
		D.ChamferStroke(BtnX, CurY, BtnW, IpCardH, 10.f, 4.f, 10.f, 4.f,
			bLanIpFocused ? Cyan : Hex(TEXT("22618A"), 0.72f), bLanIpFocused ? 1.5f : 1.1f);
		D.L = BaseL + 2;
		D.Text(TEXT("DIRECT IP  (CLICK BOX & TYPE IP, THEN JOIN OR WATCH)"), BtnX + 14.f, CurY + 10.f, Font(TEXT("Black"), 6.9f), Hex(TEXT("8FB3CC")));

		const float JoinBtnW = 68.f, WatchBtnW = 72.f;
		const float IpBoxW = BtnW - 28.f - JoinBtnW - WatchBtnW - 12.f;
		const float IpBoxY = CurY + 30.f;
		const float IpBoxH = 36.f;
		MenuLanIpRect = FBox2f(FVector2f(BtnX + 14.f, IpBoxY), FVector2f(BtnX + 14.f + IpBoxW, IpBoxY + IpBoxH));
		MenuLanJoinIpRect = FBox2f(FVector2f(MenuLanIpRect.Max.X + 6.f, IpBoxY), FVector2f(MenuLanIpRect.Max.X + 6.f + JoinBtnW, IpBoxY + IpBoxH));
		MenuLanWatchIpRect = FBox2f(FVector2f(MenuLanJoinIpRect.Max.X + 6.f, IpBoxY), FVector2f(BtnX + BtnW - 14.f, IpBoxY + IpBoxH));
		const bool bJoinIpHov = MenuLanJoinIpRect.IsInside(MouseRef);
		const bool bWatchIpHov = MenuLanWatchIpRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuLanIpRect.Min.X, MenuLanIpRect.Min.Y, IpBoxW, IpBoxH, 5.f, 2.f, 5.f, 2.f,
			bLanIpFocused ? Hex(TEXT("0B2840"), 0.96f) : Hex(TEXT("05121D"), 0.92f));
		D.ChamferStroke(MenuLanIpRect.Min.X, MenuLanIpRect.Min.Y, IpBoxW, IpBoxH, 5.f, 2.f, 5.f, 2.f,
			bLanIpFocused ? Cyan : Hex(TEXT("22618A"), 0.75f), bLanIpFocused ? 1.6f : 1.1f);
		D.ChamferGradV(MenuLanJoinIpRect.Min.X, MenuLanJoinIpRect.Min.Y, MenuLanJoinIpRect.GetSize().X, IpBoxH, 5.f, 2.f, 5.f, 2.f,
			bJoinIpHov ? Cyan : Blue, bJoinIpHov ? Blue : Hex(TEXT("115A94")));
		D.ChamferStroke(MenuLanJoinIpRect.Min.X, MenuLanJoinIpRect.Min.Y, MenuLanJoinIpRect.GetSize().X, IpBoxH, 5.f, 2.f, 5.f, 2.f,
			bJoinIpHov ? White : WithA(Cyan, 0.65f), 1.2f);
		D.ChamferGradV(MenuLanWatchIpRect.Min.X, MenuLanWatchIpRect.Min.Y, MenuLanWatchIpRect.GetSize().X, IpBoxH, 5.f, 2.f, 5.f, 2.f,
			bWatchIpHov ? Hex(TEXT("A855F7")) : Hex(TEXT("6B21A8")), bWatchIpHov ? Hex(TEXT("7E22CE")) : Hex(TEXT("3B0764")));
		D.ChamferStroke(MenuLanWatchIpRect.Min.X, MenuLanWatchIpRect.Min.Y, MenuLanWatchIpRect.GetSize().X, IpBoxH, 5.f, 2.f, 5.f, 2.f,
			bWatchIpHov ? White : Hex(TEXT("C084FC"), 0.8f), 1.2f);
		D.L = BaseL + 2;
		const bool bCaret = bLanIpFocused && FMath::Fmod((float)Now() * 2.2f, 2.f) < 1.f;
		const FString IpDisplay = LanIpInput.IsEmpty() && !bLanIpFocused ? TEXT("192.168.1.42") : (LanIpInput + (bCaret ? TEXT("|") : TEXT("")));
		D.TextV(IpDisplay, MenuLanIpRect.Min.X + 8.f, IpBoxY + IpBoxH * 0.5f, Font(TEXT("Bold"), 9.2f),
			LanIpInput.IsEmpty() && !bLanIpFocused ? Hex(TEXT("5C768A")) : White);
		D.TextV(TEXT("JOIN"), MenuLanJoinIpRect.GetCenter().X, MenuLanJoinIpRect.GetCenter().Y, Font(TEXT("Black"), 8.6f), White, EAlign::Center);
		D.TextV(TEXT("WATCH"), MenuLanWatchIpRect.GetCenter().X, MenuLanWatchIpRect.GetCenter().Y, Font(TEXT("Black"), 8.4f), White, EAlign::Center);

		// Optional live status / error line (errors persist 20s in a red alert box so build/firewall issues are obvious!)
		CurY += IpCardH + 8.f;
		const double StatusDuration = (Lan && Lan->bLastStatusIsError) ? 20.0 : 8.0;
		const bool bShowStatus = Lan && !Lan->LastStatusMessage.IsEmpty() && (FPlatformTime::Seconds() - Lan->LastStatusTime) < StatusDuration;
		if (bShowStatus)
		{
			if (Lan->bLastStatusIsError)
			{
				D.L = BaseL + 1;
				D.Chamfer(BtnX, CurY - 2.f, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("3B0B10"), 0.94f));
				D.ChamferStroke(BtnX, CurY - 2.f, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("FF5A5F"), 0.9f), 1.2f);
				D.L = BaseL + 2;
				D.TextV(Lan->LastStatusMessage.Left(64), BtnX + 8.f, CurY + 13.f, Font(TEXT("Bold"), 7.0f), Hex(TEXT("FFD0D2")));
				CurY += 34.f;
			}
			else
			{
				D.L = BaseL + 2;
				D.Text(Lan->LastStatusMessage, BtnX + 4.f, CurY, Font(TEXT("Bold"), 7.6f), Gold);
				CurY += 22.f;
			}
		}
		else
		{
			CurY += 22.f;
		}

		// 5. Compact Utility Row: OPTIONS | QUIT GAME (full-width OPTIONS on Wasm)
		const float UtilH = 42.f;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
		MenuControlsRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + UtilH));
		const bool bCtrlHov = MenuControlsRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuControlsRect.Min.X, CurY, BtnW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Hex(TEXT("22618A"), 0.65f) : Hex(TEXT("17222B"), 0.84f));
		D.ChamferStroke(MenuControlsRect.Min.X, CurY, BtnW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Cyan : Hex(TEXT("1D8FE1"), 0.38f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("OPTIONS / SETTINGS"), MenuControlsRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.5f), bCtrlHov ? White : Light, EAlign::Center);
#else
		const float UtilW = (BtnW - 8.f) * 0.5f;
		MenuControlsRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + UtilW, CurY + UtilH));
		MenuQuitRect = FBox2f(FVector2f(BtnX + UtilW + 8.f, CurY), FVector2f(BtnX + BtnW, CurY + UtilH));
		const bool bCtrlHov = MenuControlsRect.IsInside(MouseRef);
		const bool bQuitHov = MenuQuitRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuControlsRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Hex(TEXT("22618A"), 0.65f) : Hex(TEXT("17222B"), 0.84f));
		D.ChamferStroke(MenuControlsRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Cyan : Hex(TEXT("1D8FE1"), 0.38f), 1.1f);
		D.Chamfer(MenuQuitRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bQuitHov ? WithA(KWUI::Red, 0.35f) : Hex(TEXT("0A1B29"), 0.78f));
		D.ChamferStroke(MenuQuitRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bQuitHov ? Hex(TEXT("FF5A5F")) : Hex(TEXT("3B5163"), 0.8f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("OPTIONS"), MenuControlsRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.5f), bCtrlHov ? White : Light, EAlign::Center);
		D.TextV(TEXT("QUIT GAME"), MenuQuitRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.5f), bQuitHov ? White : Silver, EAlign::Center);
#endif
	}
	else if (MenuModeTab == 2)
	{
		// =====================================================================
		// TAB 2: ONLINE MULTIPLAYER (LoL-Style FIND MATCH Queue + Host Custom Lobby + Public Server + Live Rooms)
		// =====================================================================
		const FLinearColor Purp = Hex(TEXT("A855F7"));
		const FLinearColor PurpBright = Hex(TEXT("D8B4FE"));
		const bool bShowReconnect = Online && Online->HasReconnectSession();
		const bool bInQueue = Online && Online->IsInMatchmakingQueue();
		const bool bConnecting = Online && Online->bIsConnecting;
		const TCHAR* MapDisplayShort = (MenuMapIndex == 1)
			? TEXT("3-Lane Rift")
			: (MenuMapIndex == 2 ? TEXT("Skybridge ARAM") : (MenuMapIndex == MenuMapTropical ? TEXT("Tropical Unite") : TEXT("Classic")));

		// 0. Optional 1-Click Reconnect Banner (shown when an active online match session can be reclaimed)
		if (bShowReconnect)
		{
			const float RecH = 56.f;
			const float DismissS = 18.f;
			MenuOnlineDismissReconnectRect = FBox2f(
				FVector2f(BtnX + BtnW - DismissS - 8.f, CurY + 5.f),
				FVector2f(BtnX + BtnW - 8.f, CurY + 5.f + DismissS));
			const float RecBtnW = 98.f, RecBtnH = 24.f;
			MenuOnlineReconnectRect = FBox2f(
				FVector2f(BtnX + BtnW - RecBtnW - 10.f, CurY + 27.f),
				FVector2f(BtnX + BtnW - 10.f, CurY + 27.f + RecBtnH));
			const bool bRecHov = MenuOnlineReconnectRect.IsInside(MouseRef);
			const bool bDisHov = MenuOnlineDismissReconnectRect.IsInside(MouseRef);

			D.L = BaseL + 1;
			D.ChamferGradV(BtnX, CurY, BtnW, RecH, 9.f, 3.f, 9.f, 3.f, Hex(TEXT("24200B"), 0.94f), Hex(TEXT("08221A"), 0.96f));
			D.Rect(BtnX, CurY + 6.f, 4.f, RecH - 12.f, WithA(Gold, 0.72f + 0.28f * Pulse));
			D.ChamferStroke(BtnX, CurY, BtnW, RecH, 9.f, 3.f, 9.f, 3.f, WithA(bRecHov ? Emerald : Gold, 0.88f), 1.4f);
			D.Disc(FVector2f(BtnX + 14.f, CurY + 12.f), 3.2f, WithA(Emerald, Pulse));
			// Dismiss [X] button
			D.Chamfer(MenuOnlineDismissReconnectRect.Min.X, MenuOnlineDismissReconnectRect.Min.Y, DismissS, DismissS, 4.f, 2.f, 4.f, 2.f,
				bDisHov ? WithA(KWUI::Red, 0.75f) : Hex(TEXT("0C1D2A"), 0.9f));
			D.Line(MenuOnlineDismissReconnectRect.GetCenter() + FVector2f(-3.5f, -3.5f), MenuOnlineDismissReconnectRect.GetCenter() + FVector2f(3.5f, 3.5f), bDisHov ? White : Silver, 1.5f);
			D.Line(MenuOnlineDismissReconnectRect.GetCenter() + FVector2f(3.5f, -3.5f), MenuOnlineDismissReconnectRect.GetCenter() + FVector2f(-3.5f, 3.5f), bDisHov ? White : Silver, 1.5f);
			// [RECONNECT] CTA button
			D.ChamferGradV(MenuOnlineReconnectRect.Min.X, MenuOnlineReconnectRect.Min.Y, RecBtnW, RecBtnH, 5.f, 2.f, 5.f, 2.f,
				bRecHov ? Hex(TEXT("34D399")) : Hex(TEXT("10B981")), bRecHov ? Hex(TEXT("059669")) : Hex(TEXT("047857")));
			D.ChamferStroke(MenuOnlineReconnectRect.Min.X, MenuOnlineReconnectRect.Min.Y, RecBtnW, RecBtnH, 5.f, 2.f, 5.f, 2.f,
				bRecHov ? White : WithA(Emerald, 0.9f), 1.2f);

			D.L = BaseL + 2;
			D.TextV(TEXT("ACTIVE MATCH  \u00B7  RECONNECT TO HERO"), BtnX + 23.f, CurY + 12.f, Font(TEXT("Black"), 7.1f), Gold);
			FString RecSummary = Online->GetReconnectSummary();
			if (RecSummary.IsEmpty()) { RecSummary = TEXT("Online Arena Match"); }
			if (RecSummary.Len() > 29) { RecSummary = RecSummary.Left(27) + TEXT(".."); }
			D.Text(RecSummary, BtnX + 13.f, CurY + 23.f, Font(TEXT("Bold"), 7.6f), White);
			D.Text(TEXT("Position, skills & build preserved"), BtnX + 13.f, CurY + 39.f, Font(TEXT("Medium"), 6.3f), Hex(TEXT("A7F3D0")));
			D.TextV(TEXT("RECONNECT"), MenuOnlineReconnectRect.GetCenter().X, MenuOnlineReconnectRect.GetCenter().Y,
				Font(TEXT("Black"), 7.4f), White, EAlign::Center);

			CurY += RecH + 6.f;
		}

		// 1. Primary League-of-Legends Hero CTA: FIND MATCH (Quick Play Matchmaking) / IN QUEUE (CANCEL)
		const float FindH = 66.f;
		MenuOnlineFindMatchRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + FindH));
		const bool bFindHov = MenuOnlineFindMatchRect.IsInside(MouseRef);
		if (bInQueue)
		{
			const float QueuePulse = 0.5f + 0.5f * FMath::Sin((float)Now() * 4.2f);
			const int32 QueueSecTotal = FMath::Max(0, FMath::FloorToInt(Online->GetMatchmakingElapsedSec()));
			const FString QueueClockStr = FString::Printf(TEXT("%d:%02d"), QueueSecTotal / 60, QueueSecTotal % 60);
			const int32 QCount = FMath::Max(0, Online->GetMatchmakingQueueCount());
			const int32 QTargetRaw = Online->GetMatchmakingTargetCount();
			const int32 QTarget = QTargetRaw > 0 ? QTargetRaw : FMath::Max(2, MenuTeamSize * 2);
			const FString QCountStr = FString::Printf(TEXT("%d / %d"), QCount, QTarget);
			FString QStatus = Online->GetMatchmakingStatusText();
			if (QStatus.IsEmpty())
			{
				QStatus = FString::Printf(TEXT("Searching %dv%d %s match..."), MenuTeamSize, MenuTeamSize, MapDisplayShort);
			}
			if (QStatus.Len() > 46)
			{
				QStatus = QStatus.Left(44) + TEXT("..");
			}

			const FLinearColor QueueAccent = Lerp(Cyan, Gold, QueuePulse);
			const FLinearColor QueueTopCol = bFindHov
				? Hex(TEXT("5B1520"), 0.96f)
				: Lerp(Hex(TEXT("0A3954"), 0.96f), Hex(TEXT("442A07"), 0.96f), QueuePulse * 0.52f);
			const FLinearColor QueueBotCol = bFindHov
				? Hex(TEXT("260910"), 0.98f)
				: Hex(TEXT("071C2E"), 0.98f);
			const FLinearColor QueueRimCol = bFindHov ? Hex(TEXT("FF6B70")) : QueueAccent;

			D.L = BaseL + 1;
			D.Chamfer(BtnX + 2.f, CurY + 3.f, BtnW, FindH, 12.f, 4.f, 12.f, 4.f, WithA(QueueRimCol, 0.24f + 0.16f * QueuePulse));
			D.ChamferGradV(BtnX, CurY, BtnW, FindH, 12.f, 4.f, 12.f, 4.f, QueueTopCol, QueueBotCol);
			D.Rect(BtnX, CurY + 8.f, 4.f, FindH - 16.f, QueueRimCol);
			D.ChamferStroke(BtnX, CurY, BtnW, FindH, 12.f, 4.f, 12.f, 4.f, QueueRimCol, 1.7f);

			// Left radar / cancel badge
			const FVector2f QueueIconC(BtnX + 32.f, CurY + 31.f);
			D.Chamfer(BtnX + 12.f, CurY + 11.f, 40.f, 40.f, 6.f, 6.f, 6.f, 6.f, FLinearColor(0.f, 0.f, 0.f, 0.30f));
			if (bFindHov)
			{
				D.Line(QueueIconC + FVector2f(-7.f, -7.f), QueueIconC + FVector2f(7.f, 7.f), Hex(TEXT("FCA5A5")), 2.4f);
				D.Line(QueueIconC + FVector2f(7.f, -7.f), QueueIconC + FVector2f(-7.f, 7.f), Hex(TEXT("FCA5A5")), 2.4f);
			}
			else
			{
				D.Ring(QueueIconC, 8.f + QueuePulse * 4.5f, 10.f + QueuePulse * 4.5f, WithA(QueueAccent, 0.72f - QueuePulse * 0.42f));
				D.Ring(QueueIconC, 5.f, 6.8f, WithA(Cyan, 0.9f));
				D.Disc(QueueIconC, 3.2f, QueueAccent);
			}

			// Right-aligned live queue player counter pill (QCount / QTarget)
			const float QBadgeW = 56.f;
			const float QBadgeX = BtnX + BtnW - QBadgeW - 10.f;
			D.Chamfer(QBadgeX, CurY + 10.f, QBadgeW, 20.f, 4.f, 2.f, 4.f, 2.f, WithA(QueueRimCol, 0.18f));
			D.ChamferStroke(QBadgeX, CurY + 10.f, QBadgeW, 20.f, 4.f, 2.f, 4.f, 2.f, WithA(QueueRimCol, 0.82f), 1.f);

			// Animated scanning progress bar along bottom edge
			const float ScanTrackW = BtnW - 24.f;
			const float ScanSegW = 84.f;
			const float ScanPhase = 0.5f + 0.5f * FMath::Sin((float)Now() * 2.8f);
			const float ScanX = BtnX + 12.f + ScanPhase * (ScanTrackW - ScanSegW);
			D.Rect(BtnX + 12.f, CurY + FindH - 6.f, ScanTrackW, 2.5f, Hex(TEXT("05121D"), 0.85f));
			D.RectGradH(ScanX, CurY + FindH - 6.f, ScanSegW, 2.5f, Cyan, Gold);

			D.L = BaseL + 2;
			D.Text(FString::Printf(TEXT("IN QUEUE \u00B7 %s  (CANCEL)"), *QueueClockStr),
				BtnX + 62.f, CurY + 12.f, Font(TEXT("Black"), 10.0f), bFindHov ? Hex(TEXT("FECACA")) : QueueAccent);
			D.TextV(QCountStr, QBadgeX + QBadgeW * 0.5f, CurY + 20.f, Font(TEXT("Black"), 8.0f), White, EAlign::Center);
			D.Text(QStatus, BtnX + 62.f, CurY + 36.f, Font(TEXT("Medium"), 7.3f), bFindHov ? Hex(TEXT("FFD0D2")) : Hex(TEXT("E2F4FF")));
		}
		else
		{
			D.L = BaseL + 1;
			D.Chamfer(BtnX + 2.f, CurY + 3.f, BtnW, FindH, 12.f, 4.f, 12.f, 4.f, WithA(Cyan, bFindHov ? 0.45f : 0.26f));
			D.ChamferGradV(BtnX, CurY, BtnW, FindH, 12.f, 4.f, 12.f, 4.f,
				bFindHov ? Hex(TEXT("06B6D4")) : Hex(TEXT("0891B2")),
				bFindHov ? Hex(TEXT("2563EB")) : Hex(TEXT("1D4ED8")));
			D.Rect(BtnX, CurY + 9.f, 4.f, FindH - 18.f, bFindHov ? White : Gold);
			D.ChamferStroke(BtnX, CurY, BtnW, FindH, 12.f, 4.f, 12.f, 4.f, bFindHov ? White : WithA(Cyan, 0.85f), 1.6f);
			D.Chamfer(BtnX + 12.f, CurY + 13.f, 40.f, 40.f, 6.f, 6.f, 6.f, 6.f, FLinearColor(0.f, 0.f, 0.f, 0.24f));
			DrawPlayTriangle(D, FVector2f(BtnX + 32.f, CurY + 33.f), 9.2f, bFindHov ? Gold : White);

			const FSlateFontInfo FindTitleF = Font(TEXT("Black"), 14.5f);
			const FString FindMainLbl = bConnecting ? TEXT("CONNECTING...") : TEXT("FIND MATCH");
			const float QuickTagX = BtnX + 62.f + D.Measure(FindMainLbl, FindTitleF).X + 8.f;
			const float QuickTagW = 64.f;
			if (!bConnecting && QuickTagX + QuickTagW < BtnX + BtnW - 28.f)
			{
				D.Chamfer(QuickTagX, CurY + 14.f, QuickTagW, 16.f, 4.f, 2.f, 4.f, 2.f, WithA(Gold, 0.24f));
				D.ChamferStroke(QuickTagX, CurY + 14.f, QuickTagW, 16.f, 4.f, 2.f, 4.f, 2.f, WithA(Gold, 0.90f), 1.f);
			}

			D.L = BaseL + 2;
			D.Text(FindMainLbl, BtnX + 62.f, CurY + 11.f, FindTitleF, White);
			if (!bConnecting && QuickTagX + QuickTagW < BtnX + BtnW - 28.f)
			{
				D.TextV(TEXT("QUICK PLAY"), QuickTagX + QuickTagW * 0.5f, CurY + 22.f, Font(TEXT("Black"), 5.9f), Gold, EAlign::Center);
			}
			const FString FindSubText = (MenuMapIndex == MenuMapTropical)
				? FString::Printf(TEXT("%dv%d \u00B7 10:00 Unite \u00B7 %s \u00B7 Auto-Match"),
					MenuTeamSize, MenuTeamSize, MapDisplayShort)
				: FString::Printf(TEXT("%dv%d \u00B7 First to %d \u00B7 %s \u00B7 Auto-Match"),
					MenuTeamSize, MenuTeamSize, MenuKillLimit, MapDisplayShort);
			D.Text(FindSubText,
				BtnX + 62.f, CurY + 38.f, Font(TEXT("Medium"), 7.4f), Hex(TEXT("E0F2FE")));
			D.TextV(TEXT("\u25B6"), BtnX + BtnW - 16.f, CurY + FindH * 0.5f, Font(TEXT("Black"), 12.f), White, EAlign::Right);
		}

		// 2. Secondary Sleek Button: HOST CUSTOM LOBBY
		CurY += FindH + 6.f;
		const float HostH = 42.f;
		MenuOnlineHostRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + HostH));
		const bool bHostHov = MenuOnlineHostRect.IsInside(MouseRef);
		bool bHasOpenDedicatedRoom = false;
		if (Online)
		{
			auto ClassifyOnlineMap = [](const FString& RawMap) -> int32
			{
				if (RawMap.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase) || RawMap.Contains(TEXT("Unite"), ESearchCase::IgnoreCase)) return MenuMapTropical;
				if (RawMap.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase)) return 2;
				if (RawMap.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase)) return 1;
				return 0;
			};
			for (const FKWOnlineRoomInfo& Rm : Online->GetRooms())
			{
				if (Rm.bIsDedicated && !Rm.bHasPassword && Rm.IsCompatibleBuild()
					&& Rm.Phase.Equals(TEXT("LOBBY"), ESearchCase::IgnoreCase)
					&& Rm.PlayerCount < Rm.MaxPlayers
					&& ClassifyOnlineMap(Rm.MapName) == MenuMapIndex)
				{
					bHasOpenDedicatedRoom = true;
					break;
				}
			}
		}
		const bool bWasmNeedsDedicated =
#if defined(PLATFORM_WASM) && PLATFORM_WASM
			(Online && Online->IsServerReachable() && !Online->IsServerDedicatedCapable() && !bHasOpenDedicatedRoom);
#else
			false;
#endif
		D.L = BaseL + 1;
		D.ChamferGradV(BtnX, CurY, BtnW, HostH, 9.f, 3.f, 9.f, 3.f,
			bHostHov ? Hex(TEXT("6D28D9"), 0.94f) : Hex(TEXT("261347"), 0.92f),
			bHostHov ? Hex(TEXT("1D4ED8"), 0.92f) : Hex(TEXT("0F182D"), 0.94f));
		D.Rect(BtnX, CurY + 7.f, 3.5f, HostH - 14.f, bWasmNeedsDedicated ? Gold : (bHostHov ? Cyan : Purp));
		D.ChamferStroke(BtnX, CurY, BtnW, HostH, 9.f, 3.f, 9.f, 3.f, bHostHov ? White : WithA(bWasmNeedsDedicated ? Gold : Purp, 0.80f), 1.3f);
		const FVector2f HostIconC(BtnX + 24.f, CurY + HostH * 0.5f);
		D.Diamond(HostIconC, 7.5f, bWasmNeedsDedicated ? Gold : (bHostHov ? Cyan : Purp));
		D.Diamond(HostIconC, 3.8f, White);
		D.L = BaseL + 2;
		D.Text(bConnecting ? TEXT("CREATING CUSTOM LOBBY...") : TEXT("HOST CUSTOM LOBBY"),
			BtnX + 42.f, CurY + 6.f, Font(TEXT("Black"), 9.8f), White);
		const bool bHostPassSet = !OnlineHostPassInput.IsEmpty();
		const bool bHostPassErr = !OnlineHostPassError.IsEmpty() && (Now() - OnlineHostPassErrorTime) < 6.0;
		const FString HostSubText = bHostPassErr
			? OnlineHostPassError
			: (bWasmNeedsDedicated
				? FString(TEXT("Needs Dedicated Server  \u00B7  Play LOCAL SOLO or Join Room"))
				: (bHasOpenDedicatedRoom && !bHostPassSet && Online && !Online->IsServerDedicatedCapable()
					? FString::Printf(TEXT("Claim Dedicated Room  \u00B7  %dv%d  \u00B7  %s"), MenuTeamSize, MenuTeamSize, MapDisplayShort)
					: (MenuMapIndex == MenuMapTropical
						? FString::Printf(TEXT("Custom %dv%d  \u00B7  10:00 Unite  \u00B7  %s  \u00B7  %s"),
							MenuTeamSize, MenuTeamSize, MapDisplayShort, bHostPassSet ? TEXT("Locked Room") : TEXT("Public Room"))
						: FString::Printf(TEXT("Custom %dv%d  \u00B7  First to %d  \u00B7  %s  \u00B7  %s"),
							MenuTeamSize, MenuTeamSize, MenuKillLimit, MapDisplayShort, bHostPassSet ? TEXT("Locked Room") : TEXT("Public Room")))));
		D.Text(HostSubText,
			BtnX + 42.f, CurY + 24.f, Font(TEXT("Medium"), 6.8f), bHostPassErr ? Hex(TEXT("FF6B70")) : (bWasmNeedsDedicated ? Gold : PurpBright));
		D.TextV(TEXT("\u25B6"), BtnX + BtnW - 16.f, CurY + HostH * 0.5f, Font(TEXT("Black"), 10.f), bHostHov ? Cyan : PurpBright, EAlign::Right);

		// 2b. Optional HOST CUSTOM LOBBY password (masked; SHOW/HIDE chip; letters, digits and - _ . ! @, max 24)
		CurY += HostH + 5.f;
		const float PassRowH = 26.f;
		const float PassShowW = 48.f;
		const float PassLabelW = 112.f;
		const float PassBoxX = BtnX + PassLabelW;
		const float PassBoxW = BtnW - PassLabelW - PassShowW - 6.f;
		MenuOnlineHostPassRect = FBox2f(FVector2f(PassBoxX, CurY), FVector2f(PassBoxX + PassBoxW, CurY + PassRowH));
		MenuOnlineHostPassShowRect = FBox2f(FVector2f(BtnX + BtnW - PassShowW, CurY), FVector2f(BtnX + BtnW, CurY + PassRowH));
		const bool bPassBoxHov = MenuOnlineHostPassRect.IsInside(MouseRef);
		const bool bPassShowHov = MenuOnlineHostPassShowRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(PassBoxX, CurY, PassBoxW, PassRowH, 5.f, 2.f, 5.f, 2.f,
			bOnlineHostPassFocused ? Hex(TEXT("0B2840"), 0.96f) : (bPassBoxHov ? Hex(TEXT("0A1F31"), 0.94f) : Hex(TEXT("05121D"), 0.92f)));
		D.ChamferStroke(PassBoxX, CurY, PassBoxW, PassRowH, 5.f, 2.f, 5.f, 2.f,
			bHostPassErr ? Hex(TEXT("FF5A5F")) : (bOnlineHostPassFocused ? Cyan : (bHostPassSet ? WithA(Gold, 0.85f) : Hex(TEXT("22618A"), 0.75f))),
			bOnlineHostPassFocused ? 1.6f : 1.1f);
		D.Chamfer(MenuOnlineHostPassShowRect.Min.X, CurY, PassShowW, PassRowH, 4.f, 2.f, 4.f, 2.f,
			bPassShowHov ? WithA(Purp, 0.65f) : Hex(TEXT("0D263A"), 0.92f));
		D.ChamferStroke(MenuOnlineHostPassShowRect.Min.X, CurY, PassShowW, PassRowH, 4.f, 2.f, 4.f, 2.f,
			bPassShowHov ? Cyan : WithA(Purp, 0.75f), 1.f);
		D.L = BaseL + 2;
		D.TextV(bHostPassSet ? TEXT("LOCKED LOBBY") : TEXT("PASSWORD"), BtnX + 2.f, CurY + 8.f, Font(TEXT("Black"), 6.6f), bHostPassSet ? Gold : Hex(TEXT("8FB3CC")));
		D.TextV(TEXT("(optional)"), BtnX + 2.f, CurY + 19.f, Font(TEXT("Medium"), 6.1f), Hex(TEXT("5C768A")));
		{
			const bool bPassCaret = bOnlineHostPassFocused && FMath::Fmod((float)Now() * 2.2f, 2.f) < 1.f;
			FString PassShown;
			if (!bHostPassSet && !bOnlineHostPassFocused)
			{
				PassShown = TEXT("Empty = open room");
			}
			else
			{
				PassShown = bOnlineHostPassVisible ? OnlineHostPassInput : FString::ChrN(OnlineHostPassInput.Len(), TEXT('*'));
				if (bPassCaret) { PassShown += TEXT("|"); }
			}
			D.TextV(PassShown, PassBoxX + 8.f, CurY + PassRowH * 0.5f, Font(TEXT("Bold"), 7.6f),
				(!bHostPassSet && !bOnlineHostPassFocused) ? Hex(TEXT("5C768A")) : White);
		}
		D.TextV(bOnlineHostPassVisible ? TEXT("HIDE") : TEXT("SHOW"), MenuOnlineHostPassShowRect.GetCenter().X, MenuOnlineHostPassShowRect.GetCenter().Y,
			Font(TEXT("Black"), 6.6f), bPassShowHov ? White : Silver, EAlign::Center);

		// 3. Game Server Endpoint + Live Ping & Dedicated/Lobby Capability Card
		CurY += PassRowH + 7.f;
		const float SrvCardH = 66.f;
		const bool bPinging = Online && Online->IsPinging();
		const bool bReachable = Online && Online->IsServerReachable();
		const int32 PingMs = Online ? Online->GetServerPingMs() : 0;
		const bool bDedCapable = Online && Online->IsServerDedicatedCapable();
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, SrvCardH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.86f));
		D.ChamferStroke(BtnX, CurY, BtnW, SrvCardH, 10.f, 4.f, 10.f, 4.f,
			bOnlineServerFocused ? Cyan : WithA(Purp, 0.72f), bOnlineServerFocused ? 1.5f : 1.1f);
		D.Rect(BtnX + 12.f, CurY, 88.f, 2.f, Purp);

		// Live status pill (top-right of Game Server card: ONLINE · <ms>ms · DEDICATED or LOBBY)
		FString SrvPillTxt;
		FLinearColor SrvPillCol;
		if (bPinging)
		{
			SrvPillTxt = TEXT("CHECKING...");
			SrvPillCol = Gold;
		}
		else if (bReachable)
		{
			const TCHAR* ModeCapTag = bDedCapable ? TEXT("DEDICATED") : TEXT("LOBBY");
			SrvPillTxt = PingMs > 0
				? FString::Printf(TEXT("ONLINE \u00B7 %dms \u00B7 %s"), PingMs, ModeCapTag)
				: FString::Printf(TEXT("ONLINE \u00B7 %s"), ModeCapTag);
			SrvPillCol = (PingMs <= 0 || PingMs < 100) ? Emerald : (PingMs < 180 ? Gold : Hex(TEXT("FF6B70")));
		}
		else
		{
			SrvPillTxt = TEXT("OFFLINE");
			SrvPillCol = Hex(TEXT("FF6B70"));
		}
		const FSlateFontInfo PillFont = Font(TEXT("Black"), 6.4f);
		const float SrvPillW = D.Measure(SrvPillTxt, PillFont).X + 22.f;
		const float SrvPillX = BtnX + BtnW - 10.f - SrvPillW;
		D.Chamfer(SrvPillX, CurY + 4.f, SrvPillW, 17.f, 4.f, 2.f, 4.f, 2.f, WithA(SrvPillCol, 0.16f));
		D.ChamferStroke(SrvPillX, CurY + 4.f, SrvPillW, 17.f, 4.f, 2.f, 4.f, 2.f, WithA(SrvPillCol, 0.78f), 1.f);
		D.Disc(FVector2f(SrvPillX + 8.f, CurY + 12.5f), 2.9f, WithA(SrvPillCol, (bPinging || bReachable) ? Pulse : 0.9f));

		// Editable URL input box + [PING]/[SAVE] button
		const float PingBtnW = 70.f;
		const float UrlBoxW = BtnW - 24.f - PingBtnW - 6.f;
		const float UrlBoxY = CurY + 27.f;
		const float UrlBoxH = 32.f;
		MenuOnlineServerRect = FBox2f(FVector2f(BtnX + 12.f, UrlBoxY), FVector2f(BtnX + 12.f + UrlBoxW, UrlBoxY + UrlBoxH));
		MenuOnlinePingRect = FBox2f(FVector2f(MenuOnlineServerRect.Max.X + 6.f, UrlBoxY), FVector2f(BtnX + BtnW - 12.f, UrlBoxY + UrlBoxH));
		const bool bPingHov = MenuOnlinePingRect.IsInside(MouseRef);
		const FString SavedUrl = Online ? Online->GetServerApiUrl() : FString();
		const FString CurUrlTrim = OnlineServerInput.TrimStartAndEnd();
		const bool bUrlDirty = !CurUrlTrim.IsEmpty() && !SavedUrl.IsEmpty() && !CurUrlTrim.Equals(SavedUrl, ESearchCase::IgnoreCase);

		D.Chamfer(MenuOnlineServerRect.Min.X, UrlBoxY, UrlBoxW, UrlBoxH, 5.f, 2.f, 5.f, 2.f,
			bOnlineServerFocused ? Hex(TEXT("0B2840"), 0.96f) : Hex(TEXT("05121D"), 0.92f));
		D.ChamferStroke(MenuOnlineServerRect.Min.X, UrlBoxY, UrlBoxW, UrlBoxH, 5.f, 2.f, 5.f, 2.f,
			bOnlineServerFocused ? Cyan : Hex(TEXT("22618A"), 0.75f), bOnlineServerFocused ? 1.6f : 1.1f);
		D.ChamferGradV(MenuOnlinePingRect.Min.X, UrlBoxY, PingBtnW, UrlBoxH, 5.f, 2.f, 5.f, 2.f,
			bUrlDirty ? (bPingHov ? Cyan : Hex(TEXT("1D8FE1"))) : (bPingHov ? Purp : Hex(TEXT("5B21B6"))),
			bUrlDirty ? Hex(TEXT("0F5185")) : Hex(TEXT("2E1065")));
		D.ChamferStroke(MenuOnlinePingRect.Min.X, UrlBoxY, PingBtnW, UrlBoxH, 5.f, 2.f, 5.f, 2.f,
			bPingHov ? White : (bUrlDirty ? Cyan : WithA(PurpBright, 0.78f)), 1.2f);

		D.L = BaseL + 2;
		D.TextV(TEXT("GAME SERVER"), BtnX + 14.f, CurY + 12.5f, Font(TEXT("Black"), 7.2f), Hex(TEXT("8FB3CC")));
		D.TextV(SrvPillTxt, SrvPillX + 15.f, CurY + 12.5f, PillFont, SrvPillCol);

		const bool bUrlCaret = bOnlineServerFocused && FMath::Fmod((float)Now() * 2.2f, 2.f) < 1.f;
		FString UrlShown = OnlineServerInput;
		if (UrlShown.IsEmpty() && !bOnlineServerFocused)
		{
			UrlShown = !SavedUrl.IsEmpty() ? SavedUrl : FString(UKWOnlineSubsystem::DefaultServerApiUrl);
		}
		else
		{
			if (UrlShown.Len() > 38)
			{
				UrlShown = bOnlineServerFocused ? (TEXT("..") + UrlShown.Right(36)) : (UrlShown.Left(36) + TEXT(".."));
			}
			if (bUrlCaret) { UrlShown += TEXT("|"); }
		}
		D.TextV(UrlShown, MenuOnlineServerRect.Min.X + 8.f, UrlBoxY + UrlBoxH * 0.5f, Font(TEXT("Bold"), 7.6f),
			OnlineServerInput.IsEmpty() && !bOnlineServerFocused ? Hex(TEXT("5C768A")) : White);
		D.TextV(bUrlDirty ? TEXT("SAVE") : TEXT("PING"), MenuOnlinePingRect.GetCenter().X, MenuOnlinePingRect.GetCenter().Y,
			Font(TEXT("Black"), 8.0f), White, EAlign::Center);

		// 4. Compact Match Settings Card (Team Size, Kill Limit, Join Team, Arena Map + AI Bots toggle)
		CurY += SrvCardH + 7.f;
		const float OnSetH = 192.f;
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, OnSetH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.84f));
		D.ChamferStroke(BtnX, CurY, BtnW, OnSetH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("22618A"), 0.72f), 1.1f);
		D.Rect(BtnX + 12.f, CurY, 84.f, 2.f, Cyan);

		// Compact AI BOTS toggle pill in header
		const float AiW = 108.f, AiH = 17.f;
		MenuFillBotsRect = FBox2f(FVector2f(BtnX + BtnW - 14.f - AiW, CurY + 4.f), FVector2f(BtnX + BtnW - 14.f, CurY + 4.f + AiH));
		const bool bOnAiHov = MenuFillBotsRect.IsInside(MouseRef);
		D.Chamfer(MenuFillBotsRect.Min.X, MenuFillBotsRect.Min.Y, AiW, AiH, 4.f, 2.f, 4.f, 2.f,
			MenuFillBots ? WithA(Emerald, 0.25f) : WithA(KWUI::Red, 0.28f));
		D.ChamferStroke(MenuFillBotsRect.Min.X, MenuFillBotsRect.Min.Y, AiW, AiH, 4.f, 2.f, 4.f, 2.f,
			bOnAiHov ? White : (MenuFillBots ? Emerald : Hex(TEXT("FF6B70"))), 1.1f);

		D.L = BaseL + 2;
		D.TextV(TEXT("MATCH SETTINGS"), BtnX + 14.f, CurY + 12.5f, Font(TEXT("Black"), 7.2f), Cyan);
		D.TextV(MenuFillBots ? TEXT("AI BOTS: ON") : TEXT("AI BOTS: OFF"), MenuFillBotsRect.GetCenter().X, MenuFillBotsRect.GetCenter().Y,
			Font(TEXT("Black"), 6.5f), MenuFillBots ? Emerald : Hex(TEXT("FF9A9E")), EAlign::Center);

		const float PillGap = 6.f;
		const float PillW5 = (BtnW - 28.f - PillGap * 4.f) / 5.f;
		const float PillW4 = (BtnW - 28.f - PillGap * 3.f) / 4.f;
		const float PillH = 24.f;
		D.Text(TEXT("TEAM SIZE"), BtnX + 14.f, CurY + 25.f, Font(TEXT("Bold"), 6.4f), Hex(TEXT("8FB3CC")));
		for (int32 I = 0; I < 5; ++I)
		{
			const float PX = BtnX + 14.f + I * (PillW5 + PillGap);
			const float PY = CurY + 37.f;
			MenuTeamRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW5, PY + PillH));
			const bool bAct = MenuTeamSize == TeamChoices[I];
			const bool bHov = MenuTeamRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW5, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? Hex(TEXT("1D8FE1"), 0.36f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW5, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? Cyan : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("%dv%d"), TeamChoices[I], TeamChoices[I]),
				PX + PillW5 * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), 7.8f), bAct ? White : Silver, EAlign::Center);
		}

		D.L = BaseL + 2;
		D.Text(TEXT("KILL LIMIT"), BtnX + 14.f, CurY + 66.f, Font(TEXT("Bold"), 6.4f), Hex(TEXT("8FB3CC")));
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 14.f + I * (PillW4 + PillGap);
			const float PY = CurY + 78.f;
			MenuKillRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW4, PY + PillH));
			const bool bAct = MenuKillLimit == KillChoices[I];
			const bool bHov = MenuKillRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? WithA(KWUI::Red, 0.38f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? Hex(TEXT("FF5A5F")) : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("%d"), KillChoices[I]),
				PX + PillW4 * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), 8.4f), bAct ? White : Silver, EAlign::Center);
		}

		D.L = BaseL + 2;
		D.Text(TEXT("JOIN TEAM"), BtnX + 14.f, CurY + 107.f, Font(TEXT("Bold"), 6.4f), Hex(TEXT("8FB3CC")));
		static const TCHAR* OnlineTeamNames[4] = { TEXT("AUTO"), TEXT("RED"), TEXT("BLUE"), TEXT("SPECTATE") };
		static const int32 OnlineTeamVals[4] = { -1, 0, 1, 2 };
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 14.f + I * (PillW4 + PillGap);
			const float PY = CurY + 119.f;
			MenuLanTeamRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + PillW4, PY + PillH));
			const bool bAct = MenuLanPreferredTeam == OnlineTeamVals[I];
			const bool bHov = MenuLanTeamRects[I].IsInside(MouseRef);
			const FLinearColor TC = I == 1 ? KWUI::Red : (I == 2 ? Blue : (I == 3 ? Purp : Cyan));
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? WithA(TC, 0.36f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, PillW4, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? TC : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(OnlineTeamNames[I], PX + PillW4 * 0.5f, PY + PillH * 0.5f, Font(TEXT("Black"), I == 3 ? 6.8f : 7.6f), bAct ? White : Silver, EAlign::Center);
		}

		D.L = BaseL + 2;
		D.Text(TEXT("ARENA MAP"), BtnX + 14.f, CurY + 148.f, Font(TEXT("Bold"), 6.4f), Hex(TEXT("8FB3CC")));
		const float OnMapGap = 5.f;
		const float OnMapW = (BtnW - 28.f - OnMapGap * 3.f) / 4.f;
		static const TCHAR* OnlineMapNames[4] = { TEXT("CLASSIC"), TEXT("3-LANE"), TEXT("SKYBRIDGE"), TEXT("TROPICAL") };
		for (int32 I = 0; I < 4; ++I)
		{
			const float PX = BtnX + 14.f + I * (OnMapW + OnMapGap);
			const float PY = CurY + 160.f;
			MenuMapRects[I] = FBox2f(FVector2f(PX, PY), FVector2f(PX + OnMapW, PY + PillH));
			const bool bAct = MenuMapIndex == I;
			const bool bHov = MenuMapRects[I].IsInside(MouseRef);
			const FLinearColor MC = I == MenuMapTropical ? Hex(TEXT("14B8A6"))
				: (I == 2 ? Cyan : (I == 1 ? Lerp(Cyan, Purp, 0.48f) : Gold));
			D.L = BaseL + 1;
			D.Chamfer(PX, PY, OnMapW, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? WithA(MC, 0.32f) : (bHov ? Hex(TEXT("22618A"), 0.55f) : Hex(TEXT("0C263B"), 0.85f)));
			D.ChamferStroke(PX, PY, OnMapW, PillH, 5.f, 2.f, 5.f, 2.f,
				bAct ? MC : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(OnlineMapNames[I], PX + OnMapW * 0.5f, PY + PillH * 0.5f, Font(TEXT("BoldCondensed"), 7.1f), bAct ? White : Silver, EAlign::Center);
		}

		// 5. Live ONLINE ROOMS (N) List Card (3 rows normal, 2 rows when Reconnect Banner is shown)
		CurY += OnSetH + 7.f;
		const double StatusDuration = (Online && Online->bLastStatusIsError) ? 20.0 : 8.0;
		const bool bShowStatus = Online && !Online->LastStatusMessage.IsEmpty() && (FPlatformTime::Seconds() - Online->LastStatusTime) < StatusDuration;
		const int32 MaxRoomsShown = bShowReconnect ? 2 : 3;
		const float RoomsH = bShowReconnect ? 114.f : 158.f;
		static const TArray<FKWOnlineRoomInfo> EmptyOnlineRooms;
		const TArray<FKWOnlineRoomInfo>& Rooms = Online ? Online->GetRooms() : EmptyOnlineRooms;
		const bool bRefreshing = Online && Online->IsRefreshingRooms();

		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, RoomsH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.86f));
		D.ChamferStroke(BtnX, CurY, BtnW, RoomsH, 10.f, 4.f, 10.f, 4.f, WithA(Purp, 0.72f), 1.1f);
		D.Disc(FVector2f(BtnX + 18.f, CurY + 15.f), 3.4f, WithA(bReachable ? Emerald : Purp, Pulse));

		MenuOnlineRefreshRect = FBox2f(FVector2f(BtnX + BtnW - 80.f, CurY + 5.f), FVector2f(BtnX + BtnW - 12.f, CurY + 25.f));
		const bool bRefHov = MenuOnlineRefreshRect.IsInside(MouseRef);
		D.Chamfer(MenuOnlineRefreshRect.Min.X, MenuOnlineRefreshRect.Min.Y, 68.f, 20.f, 4.f, 2.f, 4.f, 2.f,
			bRefHov ? WithA(Purp, 0.65f) : Hex(TEXT("0D263A"), 0.92f));
		D.ChamferStroke(MenuOnlineRefreshRect.Min.X, MenuOnlineRefreshRect.Min.Y, 68.f, 20.f, 4.f, 2.f, 4.f, 2.f,
			bRefHov ? Cyan : WithA(Purp, 0.75f), 1.f);

		D.L = BaseL + 2;
		D.TextV(FString::Printf(TEXT("ONLINE ROOMS (%d)"), Rooms.Num()), BtnX + 27.f, CurY + 15.f, Font(TEXT("Black"), 8.0f), PurpBright);
		D.TextV(bRefreshing ? TEXT("SYNC...") : TEXT("REFRESH"), MenuOnlineRefreshRect.GetCenter().X, MenuOnlineRefreshRect.GetCenter().Y,
			Font(TEXT("Black"), 6.6f), bRefHov ? White : Silver, EAlign::Center);

		if (Rooms.Num() == 0)
		{
			const float EmptyMidY = CurY + 28.f + (RoomsH - 28.f) * 0.5f;
			D.L = BaseL + 2;
			D.TextV(bRefreshing
				? TEXT("Fetching live online rooms...")
				: (bWasmNeedsDedicated ? TEXT("No dedicated game servers online yet") : TEXT("No active online rooms yet")),
				BtnX + BtnW * 0.5f, EmptyMidY - 10.f, Font(TEXT("Bold"), 8.2f), Silver, EAlign::Center);
			D.TextV((Online && !bReachable && !bPinging)
				? TEXT("Check GAME SERVER URL above & click PING")
				: (bWasmNeedsDedicated
					? TEXT("Switch to LOCAL SOLO to play now, or wait for a server")
					: TEXT("Click FIND MATCH or HOST CUSTOM LOBBY above")),
				BtnX + BtnW * 0.5f, EmptyMidY + 10.f, Font(TEXT("Medium"), 6.9f), Hex(TEXT("7FA6C2")), EAlign::Center);
		}
		else
		{
			const int32 ShowCount = FMath::Min(MaxRoomsShown, Rooms.Num());
			for (int32 I = 0; I < ShowCount; ++I)
			{
				const FKWOnlineRoomInfo& Rm = Rooms[I];
				const bool bWasmPcOnly =
#if defined(PLATFORM_WASM) && PLATFORM_WASM
					!Rm.bIsDedicated;
#else
					false;
#endif
				const float RowY = CurY + 30.f + I * 41.f;
				const float RowH = 38.f;
				const FBox2f RowR(FVector2f(BtnX + 12.f, RowY), FVector2f(BtnX + BtnW - 12.f, RowY + RowH));
				const float JoinW = bWasmPcOnly ? 54.f : 46.f, WatchW = 52.f;
				const float Jx = RowR.Max.X - JoinW - 6.f;
				const float Wx = Jx - WatchW - 5.f;
				const FBox2f WatchR(FVector2f(Wx, RowY + 7.f), FVector2f(Wx + WatchW, RowY + 31.f));
				MenuOnlineRoomRects.Add(RowR);
				MenuOnlineWatchRects.Add(WatchR);
				MenuOnlineRoomEndpoints.Add(!Rm.ConnectEndpoint.IsEmpty() ? Rm.ConnectEndpoint : Rm.RoomId);
				const FString RmTitle = !Rm.RoomName.IsEmpty() ? Rm.RoomName : (!Rm.HostName.IsEmpty() ? Rm.HostName : Rm.RoomId);
				MenuOnlineRoomNames.Add(RmTitle);
				MenuOnlineRoomRelays.Add(Rm.WsRelayUrl);
				MenuOnlineRoomIds.Add(Rm.RoomId);
				MenuOnlineRoomLocked.Add(Rm.bHasPassword);

				const bool bWatchHov = WatchR.IsInside(MouseRef);
				const bool bRowHov = RowR.IsInside(MouseRef) && !bWatchHov;
				const bool bCompat = Rm.IsCompatibleBuild();
				D.L = BaseL + 1;
				D.Chamfer(RowR.Min.X, RowR.Min.Y, RowR.GetSize().X, RowH, 6.f, 2.f, 6.f, 2.f,
					bWasmPcOnly
						? ((bRowHov || bWatchHov) ? Hex(TEXT("142434"), 0.92f) : Hex(TEXT("0B1B29"), 0.88f))
						: ((bRowHov || bWatchHov) ? WithA(Purp, 0.24f) : Hex(TEXT("0B2133"), 0.92f)));
				D.ChamferStroke(RowR.Min.X, RowR.Min.Y, RowR.GetSize().X, RowH, 6.f, 2.f, 6.f, 2.f,
					bWasmPcOnly
						? ((bRowHov || bWatchHov) ? Hex(TEXT("F59E0B"), 0.72f) : Hex(TEXT("475569"), 0.55f))
						: (bWatchHov ? PurpBright : (bRowHov ? Cyan : Hex(TEXT("22618A"), 0.65f))), 1.1f);
				// LOCKED marker (password-locked custom room) in front of the title
				const bool bRmLocked = Rm.bHasPassword;
				const float LockW = 40.f;
				const float TitleX = RowR.Min.X + 8.f + (bRmLocked ? LockW + 5.f : 0.f);
				if (bRmLocked)
				{
					D.Chamfer(RowR.Min.X + 8.f, RowY + 4.f, LockW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(Gold, 0.24f));
					D.ChamferStroke(RowR.Min.X + 8.f, RowY + 4.f, LockW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(Gold, 0.9f), 0.9f);
				}
				// DEDICATED / HOSTED / PC LAN micro-tag pill
				const int32 TitleMaxChars = bRmLocked ? 12 : 16;
				const FString DisplayTitle = RmTitle.Len() > TitleMaxChars ? (RmTitle.Left(TitleMaxChars - 1) + TEXT("..")) : RmTitle;
				const FSlateFontInfo TitleRowF = Font(TEXT("Black"), 7.7f);
				const float TagX = TitleX + D.Measure(DisplayTitle, TitleRowF).X + 6.f;
				const TCHAR* HostTag = Rm.bIsDedicated ? TEXT("DEDICATED") : (bWasmPcOnly ? TEXT("PC LAN") : TEXT("HOSTED"));
				const float TagW = Rm.bIsDedicated ? 54.f : (bWasmPcOnly ? 40.f : 42.f);
				const FLinearColor TagCol = Rm.bIsDedicated ? Cyan : (bWasmPcOnly ? Hex(TEXT("F59E0B")) : Gold);
				if (TagX + TagW < Wx - 6.f)
				{
					D.Chamfer(TagX, RowY + 4.f, TagW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(TagCol, 0.18f));
					D.ChamferStroke(TagX, RowY + 4.f, TagW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(TagCol, 0.72f), 0.9f);
				}
				// WATCH chip
				D.Chamfer(WatchR.Min.X, WatchR.Min.Y, WatchW, 24.f, 4.f, 2.f, 4.f, 2.f,
					bWasmPcOnly ? Hex(TEXT("334155"), 0.72f) : (bWatchHov ? Purp : Hex(TEXT("581C87"), 0.92f)));
				D.ChamferStroke(WatchR.Min.X, WatchR.Min.Y, WatchW, 24.f, 4.f, 2.f, 4.f, 2.f,
					bWasmPcOnly ? Hex(TEXT("475569"), 0.75f) : (bWatchHov ? White : WithA(PurpBright, 0.85f)), 1.f);
				// JOIN / PC ONLY chip
				D.Chamfer(Jx, RowY + 7.f, JoinW, 24.f, 4.f, 2.f, 4.f, 2.f,
					bWasmPcOnly
						? Hex(TEXT("475569"), 0.88f)
						: (!bCompat ? Hex(TEXT("7F1D1D"), 0.9f) : (bRowHov ? Emerald : Hex(TEXT("1D8FE1"), 0.92f))));

				D.L = BaseL + 2;
				if (bRmLocked)
				{
					D.TextV(TEXT("LOCKED"), RowR.Min.X + 8.f + LockW * 0.5f, RowY + 10.5f, Font(TEXT("Black"), 5.5f), Gold, EAlign::Center);
				}
				D.Text(DisplayTitle, TitleX, RowY + 4.f, TitleRowF, bWasmPcOnly ? Silver : White);
				if (TagX + TagW < Wx - 6.f)
				{
					D.TextV(HostTag, TagX + TagW * 0.5f, RowY + 10.5f, Font(TEXT("Black"), 5.5f), TagCol, EAlign::Center);
				}
				const FString PhaseBadge = !bCompat ? TEXT("OLD BUILD")
					: (Rm.Phase.Equals(TEXT("LOBBY"), ESearchCase::IgnoreCase) ? TEXT("IN LOBBY")
						: ((Rm.Phase.Equals(TEXT("PICKING"), ESearchCase::IgnoreCase) || Rm.Phase.Equals(TEXT("DRAFT"), ESearchCase::IgnoreCase)) ? TEXT("DRAFT") : TEXT("LIVE")));
				const FLinearColor PhaseCol = !bCompat ? Hex(TEXT("FF6B70"))
					: (Rm.Phase.Equals(TEXT("LOBBY"), ESearchCase::IgnoreCase) ? Cyan
						: ((Rm.Phase.Equals(TEXT("PICKING"), ESearchCase::IgnoreCase) || Rm.Phase.Equals(TEXT("DRAFT"), ESearchCase::IgnoreCase)) ? Gold : Emerald));
				const TCHAR* MapTag = Rm.MapName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase)
					? TEXT("3-Lane")
					: (Rm.MapName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase)
						? TEXT("Skybridge")
						: (Rm.MapName.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase) ? TEXT("Tropical") : TEXT("Classic")));
				D.Text(FString::Printf(TEXT("%s \u00B7 %dv%d \u00B7 %d/%dP \u00B7 %s"),
					*PhaseBadge, Rm.TeamSize, Rm.TeamSize, Rm.PlayerCount, Rm.MaxPlayers, MapTag),
					RowR.Min.X + 8.f, RowY + 21.f, Font(TEXT("Medium"), 6.7f), PhaseCol);
				D.TextV(TEXT("WATCH"), WatchR.GetCenter().X, WatchR.GetCenter().Y, Font(TEXT("Black"), 6.9f), bWasmPcOnly ? Hex(TEXT("94A3B8")) : White, EAlign::Center);
				D.TextV(bWasmPcOnly ? TEXT("PC ONLY") : TEXT("JOIN"), Jx + JoinW * 0.5f, RowY + 19.f, Font(TEXT("Black"), bWasmPcOnly ? 6.3f : 7.1f), bWasmPcOnly ? Hex(TEXT("CBD5E1")) : White, EAlign::Center);
			}
		}

		// 6. Live Status / Error Banner (20s error alert box with clean word-wrap, 8s info line)
		CurY += RoomsH + 6.f;
		if (bShowStatus)
		{
			auto WrapStatus2Lines = [&](const FString& Msg, const FSlateFontInfo& Fnt, float MaxW) -> TArray<FString>
			{
				TArray<FString> Lines;
				TArray<FString> Words;
				Msg.ParseIntoArrayWS(Words);
				FString Cur;
				for (int32 WIdx = 0; WIdx < Words.Num(); ++WIdx)
				{
					const FString Cand = Cur.IsEmpty() ? Words[WIdx] : (Cur + TEXT(" ") + Words[WIdx]);
					if (D.Measure(Cand, Fnt).X <= MaxW || Cur.IsEmpty())
					{
						Cur = Cand;
					}
					else if (Lines.Num() == 0)
					{
						Lines.Add(Cur);
						Cur = Words[WIdx];
					}
					else
					{
						// Fit ellipsis cleanly on line 2 if message exceeds 2 lines
						while (!Cur.IsEmpty() && D.Measure(Cur + TEXT("..."), Fnt).X > MaxW)
						{
							Cur.LeftChopInline(1);
						}
						Cur += TEXT("...");
						break;
					}
				}
				if (!Cur.IsEmpty())
				{
					Lines.Add(Cur);
				}
				return Lines;
			};

			if (Online->bLastStatusIsError)
			{
				const FSlateFontInfo ErrFont = Font(TEXT("Bold"), 6.8f);
				const TArray<FString> ErrLines = WrapStatus2Lines(Online->LastStatusMessage, ErrFont, BtnW - 18.f);
				const bool bTwoLines = ErrLines.Num() > 1;
				const float ErrBoxH = bTwoLines ? 38.f : 26.f;
				D.L = BaseL + 1;
				D.Chamfer(BtnX, CurY - 2.f, BtnW, ErrBoxH, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("3B0B10"), 0.94f));
				D.ChamferStroke(BtnX, CurY - 2.f, BtnW, ErrBoxH, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("FF5A5F"), 0.9f), 1.2f);
				D.L = BaseL + 2;
				if (bTwoLines)
				{
					D.TextV(ErrLines[0], BtnX + 9.f, CurY + 9.f, ErrFont, Hex(TEXT("FFD0D2")));
					D.TextV(ErrLines[1], BtnX + 9.f, CurY + 23.f, ErrFont, Hex(TEXT("FFD0D2")));
				}
				else if (ErrLines.Num() == 1)
				{
					D.TextV(ErrLines[0], BtnX + 9.f, CurY + ErrBoxH * 0.5f - 2.f, ErrFont, Hex(TEXT("FFD0D2")));
				}
				CurY += ErrBoxH + 4.f;
			}
			else
			{
				const FSlateFontInfo InfoFont = Font(TEXT("Bold"), 7.1f);
				const TArray<FString> InfoLines = WrapStatus2Lines(Online->LastStatusMessage, InfoFont, BtnW - 8.f);
				D.L = BaseL + 2;
				if (InfoLines.Num() > 0)
				{
					D.Text(InfoLines[0], BtnX + 4.f, CurY, InfoFont, Gold);
				}
				if (InfoLines.Num() > 1)
				{
					D.Text(InfoLines[1], BtnX + 4.f, CurY + 13.f, InfoFont, Gold);
					CurY += 30.f;
				}
				else
				{
					CurY += 18.f;
				}
			}
		}
		else
		{
			CurY += 8.f;
		}

		// 7. Compact Utility Row: OPTIONS | QUIT GAME (full-width OPTIONS on Wasm)
		const float UtilH = 38.f;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
		MenuControlsRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + UtilH));
		const bool bCtrlHov = MenuControlsRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuControlsRect.Min.X, CurY, BtnW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Hex(TEXT("22618A"), 0.65f) : Hex(TEXT("17222B"), 0.84f));
		D.ChamferStroke(MenuControlsRect.Min.X, CurY, BtnW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Cyan : Hex(TEXT("1D8FE1"), 0.38f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("OPTIONS / SETTINGS"), MenuControlsRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.3f), bCtrlHov ? White : Light, EAlign::Center);
#else
		const float UtilW = (BtnW - 8.f) * 0.5f;
		MenuControlsRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + UtilW, CurY + UtilH));
		MenuQuitRect = FBox2f(FVector2f(BtnX + UtilW + 8.f, CurY), FVector2f(BtnX + BtnW, CurY + UtilH));
		const bool bCtrlHov = MenuControlsRect.IsInside(MouseRef);
		const bool bQuitHov = MenuQuitRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuControlsRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Hex(TEXT("22618A"), 0.65f) : Hex(TEXT("17222B"), 0.84f));
		D.ChamferStroke(MenuControlsRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Cyan : Hex(TEXT("1D8FE1"), 0.38f), 1.1f);
		D.Chamfer(MenuQuitRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bQuitHov ? WithA(KWUI::Red, 0.35f) : Hex(TEXT("0A1B29"), 0.78f));
		D.ChamferStroke(MenuQuitRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bQuitHov ? Hex(TEXT("FF5A5F")) : Hex(TEXT("3B5163"), 0.8f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("OPTIONS"), MenuControlsRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.3f), bCtrlHov ? White : Light, EAlign::Center);
		D.TextV(TEXT("QUIT GAME"), MenuQuitRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.3f), bQuitHov ? White : Silver, EAlign::Center);
#endif
	}
	else
	{
		// =====================================================================
		// TAB 3: KACHI ARENA (Blu's 16-hero Three.js brawl mode, Tools/KachiArena) - opened via FKWArenaLauncher
		// =====================================================================
		const FLinearColor ArenaGoldDeep = Hex(TEXT("B07A0E"));
		const FLinearColor ArenaGoldLight = Hex(TEXT("F3E3B5"));

		// 1. Primary Gold CTA: QUICK PLAY (lands in the arena lobby)
		const float PlayH = 74.f;
		MenuArenaPlayRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + PlayH));
		const bool bArenaPlayHov = MenuArenaPlayRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(BtnX + 2.f, CurY + 4.f, BtnW, PlayH, 12.f, 4.f, 12.f, 4.f, WithA(Gold, bArenaPlayHov ? 0.42f : 0.24f));
		D.ChamferGradV(BtnX, CurY, BtnW, PlayH, 12.f, 4.f, 12.f, 4.f,
			bArenaPlayHov ? Hex(TEXT("FFDA7A")) : Gold, bArenaPlayHov ? Gold : ArenaGoldDeep);
		D.Rect(BtnX, CurY + 10.f, 4.f, PlayH - 20.f, Ink);
		D.ChamferStroke(BtnX, CurY, BtnW, PlayH, 12.f, 4.f, 12.f, 4.f, bArenaPlayHov ? White : WithA(White, 0.35f), 1.5f);
		D.Chamfer(BtnX + 14.f, CurY + 17.f, 40.f, 40.f, 6.f, 6.f, 6.f, 6.f, WithA(Ink, 0.82f));
		DrawPlayTriangle(D, FVector2f(BtnX + 34.f, CurY + 37.f), 9.5f, Gold);
		D.L = BaseL + 2;
		D.Text(TEXT("QUICK PLAY"), BtnX + 66.f, CurY + 14.f, Font(TEXT("Black"), 15.f), Ink);
		D.Text(TEXT("Kachi Arena  \u00B7  First to 30 kills  \u00B7  1v1 duels on"),
			BtnX + 66.f, CurY + 42.f, Font(TEXT("Medium"), 7.8f), WithA(Ink, 0.86f));
		D.TextV(TEXT("\u25B6"), BtnX + BtnW - 18.f, CurY + PlayH * 0.5f, Font(TEXT("Black"), 12.5f), Ink, EAlign::Right);

		// 2. Secondary CTA: HOST ARENA ROOM (autoCreate=1 creates a room on arrival)
		CurY += PlayH + 10.f;
		const float ArenaHostH = 52.f;
		MenuArenaHostRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + ArenaHostH));
		const bool bArenaHostHov = MenuArenaHostRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.ChamferGradV(BtnX, CurY, BtnW, ArenaHostH, 10.f, 3.f, 10.f, 3.f,
			bArenaHostHov ? Hex(TEXT("4A3508"), 0.94f) : Hex(TEXT("1E1A10"), 0.90f),
			bArenaHostHov ? Hex(TEXT("2B1F05"), 0.94f) : Hex(TEXT("0D1628"), 0.94f));
		D.Rect(BtnX, CurY + 7.f, 3.5f, ArenaHostH - 14.f, bArenaHostHov ? White : Gold);
		D.ChamferStroke(BtnX, CurY, BtnW, ArenaHostH, 10.f, 3.f, 10.f, 3.f, bArenaHostHov ? White : WithA(Gold, 0.82f), 1.3f);
		// "+" in a ring glyph on the left
		const FVector2f HostC(BtnX + 28.f, CurY + ArenaHostH * 0.5f);
		const FLinearColor HostGlyphCol = bArenaHostHov ? White : Gold;
		D.Ring(HostC, 8.5f, 10.5f, HostGlyphCol);
		D.Rect(HostC.X - 5.f, HostC.Y - 1.f, 10.f, 2.f, HostGlyphCol);
		D.Rect(HostC.X - 1.f, HostC.Y - 5.f, 2.f, 10.f, HostGlyphCol);
		D.L = BaseL + 2;
		D.Text(TEXT("HOST ARENA ROOM"), BtnX + 50.f, CurY + 9.f, Font(TEXT("Black"), 10.8f), White);
		D.Text(TEXT("Creates your own arena room on arrival  \u00B7  invite friends"),
			BtnX + 50.f, CurY + 29.f, Font(TEXT("Medium"), 7.3f), ArenaGoldLight);
		D.TextV(TEXT("\u25B6"), BtnX + BtnW - 18.f, CurY + ArenaHostH * 0.5f, Font(TEXT("Black"), 10.5f), HostGlyphCol, EAlign::Right);

		// 3. Info Card: stat tiles + feature bullets
		CurY += ArenaHostH + 10.f;
		const float InfoH = 158.f;
		D.L = BaseL + 1;
		D.Chamfer(BtnX, CurY, BtnW, InfoH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071A29"), 0.84f));
		D.ChamferStroke(BtnX, CurY, BtnW, InfoH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("22618A"), 0.72f), 1.1f);
		D.Rect(BtnX + 12.f, CurY, 96.f, 2.f, Gold);
		D.L = BaseL + 2;
		D.Text(TEXT("ABOUT KACHI ARENA"), BtnX + 16.f, CurY + 10.f, Font(TEXT("Black"), 8.3f), Gold);
		D.TextV(TEXT("BROWSER BRAWL"), BtnX + BtnW - 16.f, CurY + 16.f, Font(TEXT("Bold"), 6.8f), Hex(TEXT("8FB3CC")), EAlign::Right);

		static const TCHAR* ArenaTileValues[4] = { TEXT("16"), TEXT("QWERDF"), TEXT("1v1"), TEXT("30") };
		static const TCHAR* ArenaTileLabels[4] = { TEXT("HEROES"), TEXT("SKILL KIT"), TEXT("DUELS"), TEXT("KILL RACE") };
		const float TileGap = 6.f;
		const float TileW = (BtnW - 32.f - TileGap * 3.f) / 4.f;
		const float TileH = 46.f;
		for (int32 I = 0; I < 4; ++I)
		{
			const float TX = BtnX + 16.f + I * (TileW + TileGap);
			const float TY = CurY + 30.f;
			D.L = BaseL + 1;
			D.Chamfer(TX, TY, TileW, TileH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("0C263B"), 0.85f));
			D.ChamferStroke(TX, TY, TileW, TileH, 6.f, 2.f, 6.f, 2.f, WithA(Gold, 0.45f), 1.f);
			D.L = BaseL + 2;
			FSlateFontInfo ValF = Font(TEXT("Black"), 11.f);
			if (D.Measure(ArenaTileValues[I], ValF).X > TileW - 8.f)
			{
				ValF = Font(TEXT("Black"), 8.4f);
			}
			D.TextV(ArenaTileValues[I], TX + TileW * 0.5f, TY + 17.f, ValF, White, EAlign::Center);
			D.TextV(ArenaTileLabels[I], TX + TileW * 0.5f, TY + 35.f, Font(TEXT("Bold"), 5.9f), Gold, EAlign::Center);
		}

		static const TCHAR* ArenaBullets[4] = {
			TEXT("\u2022  16 heroes, each with a full Q / W / E / R / D / F skill kit"),
			TEXT("\u2022  1v1 duel challenges inside a free-for-all kill race to 30"),
			TEXT("\u2022  QUICK PLAY joins the arena lobby, HOST makes your own room"),
			TEXT("\u2022  Opens in the browser  \u00B7  no extra download")
		};
		const FSlateFontInfo BulletF = Font(TEXT("Medium"), 7.4f);
		for (int32 I = 0; I < 4; ++I)
		{
			D.Text(ArenaBullets[I], BtnX + 16.f, CurY + 86.f + I * 16.f, BulletF, Silver);
		}

		// 4. Hint line (where the arena opens)
		CurY += InfoH + 8.f;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
		const TCHAR* ArenaHint = TEXT("Opens in this tab  \u00B7  use Kachi Wars Hub to come back.");
#else
		const TCHAR* ArenaHint = TEXT("Desktop: opens Kachi Arena in your default web browser.");
#endif
		D.L = BaseL + 2;
		D.Text(ArenaHint, BtnX + 4.f, CurY, Font(TEXT("Bold"), 7.0f), Hex(TEXT("8FB3CC")));
		CurY += 20.f;

		// 5. Optional launch status / error line
		const double ArenaStatusDuration = bMenuArenaStatusError ? 20.0 : 8.0;
		if (!MenuArenaStatus.IsEmpty() && (FPlatformTime::Seconds() - MenuArenaStatusTime) < ArenaStatusDuration)
		{
			if (bMenuArenaStatusError)
			{
				D.L = BaseL + 1;
				D.Chamfer(BtnX, CurY - 2.f, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("3B0B10"), 0.94f));
				D.ChamferStroke(BtnX, CurY - 2.f, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("FF5A5F"), 0.9f), 1.2f);
				D.L = BaseL + 2;
				D.TextV(MenuArenaStatus.Left(64), BtnX + 8.f, CurY + 13.f, Font(TEXT("Bold"), 7.0f), Hex(TEXT("FFD0D2")));
				CurY += 34.f;
			}
			else
			{
				D.L = BaseL + 2;
				D.Text(MenuArenaStatus, BtnX + 4.f, CurY, Font(TEXT("Bold"), 7.6f), Gold);
				CurY += 22.f;
			}
		}
		else
		{
			CurY += 6.f;
		}

		// 6. Compact Utility Row: OPTIONS | QUIT GAME (full-width OPTIONS on Wasm)
		const float UtilH = 42.f;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
		MenuControlsRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + BtnW, CurY + UtilH));
		const bool bCtrlHov = MenuControlsRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuControlsRect.Min.X, CurY, BtnW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Hex(TEXT("22618A"), 0.65f) : Hex(TEXT("17222B"), 0.84f));
		D.ChamferStroke(MenuControlsRect.Min.X, CurY, BtnW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Cyan : Hex(TEXT("1D8FE1"), 0.38f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("OPTIONS / SETTINGS"), MenuControlsRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.5f), bCtrlHov ? White : Light, EAlign::Center);
#else
		const float UtilW = (BtnW - 8.f) * 0.5f;
		MenuControlsRect = FBox2f(FVector2f(BtnX, CurY), FVector2f(BtnX + UtilW, CurY + UtilH));
		MenuQuitRect = FBox2f(FVector2f(BtnX + UtilW + 8.f, CurY), FVector2f(BtnX + BtnW, CurY + UtilH));
		const bool bCtrlHov = MenuControlsRect.IsInside(MouseRef);
		const bool bQuitHov = MenuQuitRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(MenuControlsRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Hex(TEXT("22618A"), 0.65f) : Hex(TEXT("17222B"), 0.84f));
		D.ChamferStroke(MenuControlsRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bCtrlHov ? Cyan : Hex(TEXT("1D8FE1"), 0.38f), 1.1f);
		D.Chamfer(MenuQuitRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bQuitHov ? WithA(KWUI::Red, 0.35f) : Hex(TEXT("0A1B29"), 0.78f));
		D.ChamferStroke(MenuQuitRect.Min.X, CurY, UtilW, UtilH, 7.f, 3.f, 7.f, 3.f, bQuitHov ? Hex(TEXT("FF5A5F")) : Hex(TEXT("3B5163"), 0.8f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("OPTIONS"), MenuControlsRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.5f), bCtrlHov ? White : Light, EAlign::Center);
		D.TextV(TEXT("QUIT GAME"), MenuQuitRect.GetCenter().X, CurY + UtilH * 0.5f, Font(TEXT("Black"), 9.5f), bQuitHov ? White : Silver, EAlign::Center);
#endif
	}

	// Rail Footer
	const float FootY = RY + RH - 42.f;
	D.L = BaseL + 1;
	D.Rect(HeadX, FootY - 10.f, BtnW, 1.f, Hex(TEXT("D8E0E6"), 0.14f));
	D.L = BaseL + 2;
	D.TextV(FString::Printf(TEXT("%d KACHI CLASSES  \u00B7  LIVE 3D COLISEUM"), Classes.Num()), HeadX, FootY + 12.f, Font(TEXT("Medium"), 8.f), Hex(TEXT("8FB3CC")));
	D.TextV(TEXT("PC WORTH"), HeadX + BtnW, FootY + 12.f, Font(TEXT("Bold"), 8.f), Silver, EAlign::Right);

	// =========================================================================
	// 2. BOTTOM-RIGHT KACHI QUICK SELECTOR DOCK (with STR / AGI / INT Classification)
	// =========================================================================
	const float DW = 844.f, DH = 488.f;
	const float DX = D.Size.X - DW - 28.f;
	const float DY = D.Size.Y - DH - 24.f;
	const FLinearColor SelAttrCol = UKWHeroData::GetAttrColor(Sel.Classification);
	const bool bCanShowTooltips = GetSettingsData().bShowTooltips && !IsOptionsOpen() && !bControlsOpen;

	D.L = BaseL + 1;
	DrawPanel(D, DX, DY, DW, DH, 14.f, Sel.Color, true);
	// Right-edge class color bar (exact Three.js .menu-kachi-card signature detail)
	D.Rect(DX + DW - 4.f, DY + 14.f, 4.f, DH - 28.f, Sel.Color);

	// Selected Class Portrait (left of dock top section)
	const float PortS = 122.f, PortX = DX + 18.f, PortY = DY + 22.f;
	const FBox2f PortRect(FVector2f(PortX, PortY), FVector2f(PortX + PortS, PortY + PortS));
	const bool bPortHov = bCanShowTooltips && PortRect.IsInside(MouseRef);
	D.ChamferGradV(PortX, PortY, PortS, PortS, 10.f, 10.f, 10.f, 10.f, Lerp(Sel.Color, Navy, 0.40f), Hex(TEXT("061420")));
	D.L = BaseL + 2;
	DrawClassPortrait(D, Sel.Id, PortX, PortY, PortS, PortS, 10.f);
	// Prominent classification badge bottom-left of portrait (color-coded STR / AGI / INT, layered above portrait texture)
	D.L = BaseL + 3;
	D.ChamferStroke(PortX, PortY, PortS, PortS, 10.f, 10.f, 10.f, 10.f, bPortHov ? Cyan : Sel.Color, bPortHov ? 2.6f : 2.2f);
	D.Chamfer(PortX + 6.f, PortY + PortS - 25.f, 48.f, 19.f, 4.f, 4.f, 4.f, 4.f, SelAttrCol);
	D.L = BaseL + 4;
	D.TextV(UKWHeroData::GetAttrShort(Sel.Classification), PortX + 30.f, PortY + PortS - 15.5f, Font(TEXT("Black"), 8.f), Ink, EAlign::Center);

	// Selected Class Metadata (middle)
	const float InfoX = PortX + PortS + 16.f;
	const FString AttrFull = UKWHeroData::GetAttrFullName(Sel.Classification);
	const FVector2f AttrPillSz = D.Measure(AttrFull, Font(TEXT("Black"), 7.4f));
	const float AttrPillW = AttrPillSz.X + 16.f;
	D.L = BaseL + 1;
	D.Chamfer(InfoX, DY + 14.f, AttrPillW, 18.f, 4.f, 2.f, 4.f, 2.f, WithA(SelAttrCol, 0.24f));
	D.ChamferStroke(InfoX, DY + 14.f, AttrPillW, 18.f, 4.f, 2.f, 4.f, 2.f, SelAttrCol, 1.2f);
	D.L = BaseL + 2;
	D.TextV(AttrFull, InfoX + AttrPillW * 0.5f, DY + 23.f, Font(TEXT("Black"), 7.4f), SelAttrCol, EAlign::Center);
	D.TextV(FString::Printf(TEXT("%s   \u00B7   %s"),
		*Sel.Role.ToString().ToUpper(), bRanged ? TEXT("RANGED") : TEXT("MELEE")),
		InfoX + AttrPillW + 10.f, DY + 23.f, Font(TEXT("Bold"), 7.8f), Cyan);
	{
		FString ProfilePrefix;
		if (const UKWOnlineSubsystem* OnlineSub = UKWOnlineSubsystem::Get(this))
		{
			if (OnlineSub->HasExplicitProfileName())
			{
				ProfilePrefix = OnlineSub->GetExplicitProfileName();
			}
		}
		const FString ShowcaseTitle = AKWHeroCharacter::BuildCharacterDisplayName(ProfilePrefix, Sel.DisplayName).ToUpper();
		const float MaxShowcaseW = 340.f;
		float ShowcaseSz = 17.5f;
		FSlateFontInfo ShowcaseTitleF = Font(TEXT("Black"), ShowcaseSz);
		while (ShowcaseSz > 10.5f && D.Measure(ShowcaseTitle, ShowcaseTitleF).X > MaxShowcaseW)
		{
			ShowcaseSz = FMath::Max(10.5f, ShowcaseSz - 1.2f);
			ShowcaseTitleF = Font(TEXT("Black"), ShowcaseSz);
		}
		D.Text(ShowcaseTitle, InfoX, DY + 35.f, ShowcaseTitleF, White);
	}

	// Weapon & Armor readout
	const float StatX = DX + 554.f, StatW = DW - 572.f;
	const float GearBoxW = FMath::Max(340.f, StatX - InfoX - 16.f);
	D.L = BaseL + 1;
	D.Chamfer(InfoX, DY + 63.f, GearBoxW, 40.f, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("071A29"), 0.72f));
	D.Rect(InfoX, DY + 63.f, 2.5f, 40.f, Sel.Color);
	D.L = BaseL + 2;
	const float MaxGearTextW = GearBoxW - 76.f;
	auto FitGearLine = [&](const FString& RawTxt, const TCHAR* Face, float StartSz, FSlateFontInfo& OutFont) -> FString
	{
		float Sz = StartSz;
		OutFont = Font(Face, Sz);
		while (Sz > 6.4f && D.Measure(RawTxt, OutFont).X > MaxGearTextW)
		{
			Sz = FMath::Max(6.4f, Sz - 0.35f);
			OutFont = Font(Face, Sz);
		}
		FString Fit = RawTxt;
		if (D.Measure(Fit, OutFont).X > MaxGearTextW)
		{
			while (Fit.Len() > 6 && D.Measure(Fit + TEXT("..."), OutFont).X > MaxGearTextW)
			{
				Fit.LeftChopInline(1, EAllowShrinking::No);
			}
			Fit = Fit.TrimEnd() + TEXT("...");
		}
		return Fit;
	};
	FSlateFontInfo WeaponFont, ArmorFont;
	const FString FitWeapon = FitGearLine(WeaponName, TEXT("Bold"), 7.9f, WeaponFont);
	const FString FitArmor = FitGearLine(ArmorName, TEXT("Medium"), 7.7f, ArmorFont);
	D.Text(TEXT("WEAPON"), InfoX + 10.f, DY + 67.f, Font(TEXT("Black"), 6.8f), Gold);
	D.Text(FitWeapon, InfoX + 66.f, DY + 66.f, WeaponFont, White);
	D.Text(TEXT("ARMOR"), InfoX + 10.f, DY + 85.f, Font(TEXT("Black"), 6.8f), Cyan);
	D.Text(FitArmor, InfoX + 66.f, DY + 84.f, ArmorFont, Hex(TEXT("B7D9F0")));

	// 6 Active Skills preview strip (Q W E D R F) with per-hero skill icons & corner keybind badges
	static const TCHAR* KeyLabels[6] = { TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("D"), TEXT("R"), TEXT("F") };
	int32 HoveredSkillIdx = INDEX_NONE;
	FBox2f HoveredSkillRect(FVector2f::ZeroVector, FVector2f::ZeroVector);
	const float SkChipS = 48.f, SkGap = 10.f;
	for (int32 I = 0; I < 6; ++I)
	{
		const EKWSkillSlot Slot = KWSlotFromIndex(I);
		const float SX = InfoX + I * (SkChipS + SkGap);
		const float SY = DY + 109.f;
		const FBox2f SR(FVector2f(SX, SY), FVector2f(SX + SkChipS, SY + SkChipS));
		const bool bSkHov = !IsOptionsOpen() && !bControlsOpen && SR.IsInside(MouseRef);
		const FLinearColor SC = SelSkills.IsValidIndex(I) ? SelSkills[I].VfxColor : Cyan;
		if (bSkHov && SelSkills.IsValidIndex(I))
		{
			HoveredSkillIdx = I;
			HoveredSkillRect = SR;
		}
		D.L = BaseL + 1;
		D.Chamfer(SX, SY, SkChipS, SkChipS, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("061420"), 0.94f));
		if (const FSlateBrush* Icon = GetHeroSkillIcon(Sel.Id, Slot))
		{
			D.L = BaseL + 2;
			D.TexChamfer(*Icon, SX + 1.5f, SY + 1.5f, SkChipS - 3.f, SkChipS - 3.f, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
		}
		else
		{
			D.L = BaseL + 2;
			D.ChamferGradV(SX + 1.5f, SY + 1.5f, SkChipS - 3.f, SkChipS - 3.f, 5.f, 2.f, 5.f, 2.f, Lerp(SC, Navy, 0.48f), Hex(TEXT("061420")));
			DrawSkillGlyph(D, Slot, FVector2f(SX + SkChipS * 0.5f, SY + SkChipS * 0.5f + 2.f), SkChipS * 0.56f, Light);
		}
		D.L = BaseL + 3;
		D.ChamferStroke(SX, SY, SkChipS, SkChipS, 6.f, 2.f, 6.f, 2.f, bSkHov ? White : WithA(SC, 0.88f), bSkHov ? 2.0f : 1.3f);
		const float BadgeW = 16.f, BadgeH = 14.f;
		D.Chamfer(SX + 1.5f, SY + 1.5f, BadgeW, BadgeH, 4.f, 0.f, 4.f, 0.f, bSkHov ? SC : Hex(TEXT("05121D"), 0.88f));
		D.ChamferStroke(SX + 1.5f, SY + 1.5f, BadgeW, BadgeH, 4.f, 0.f, 4.f, 0.f, bSkHov ? White : WithA(SC, 0.78f), 0.9f);
		D.TextV(KeyLabels[I], SX + 1.5f + BadgeW * 0.5f, SY + 1.5f + BadgeH * 0.5f, Font(TEXT("Black"), 7.0f), bSkHov ? Ink : White, EAlign::Center);
	}

	// STR / AGI / INT Base + Per-Level Attribute Readout (primary starred + highlighted)
	const FBox2f AttrRect(FVector2f(InfoX - 4.f, DY + 160.f), FVector2f(StatX - 12.f, DY + 218.f));
	const bool bAttrHov = bCanShowTooltips && HoveredSkillIdx == INDEX_NONE && AttrRect.IsInside(MouseRef);
	if (bAttrHov)
	{
		D.L = BaseL + 1;
		D.Chamfer(AttrRect.Min.X, AttrRect.Min.Y, AttrRect.GetSize().X, AttrRect.GetSize().Y, 5.f, 2.f, 5.f, 2.f, WithA(Cyan, 0.10f));
		D.ChamferStroke(AttrRect.Min.X, AttrRect.Min.Y, AttrRect.GetSize().X, AttrRect.GetSize().Y, 5.f, 2.f, 5.f, 2.f, WithA(Cyan, 0.58f), 1.0f);
	}
	{
		const float AY = DY + 164.f;
		const struct { EKWHeroAttr Attr; const TCHAR* Tag; float Base; float Gain; } AttrRows[3] = {
			{ EKWHeroAttr::Strength, TEXT("STR"), Sel.Str, Sel.StrGain },
			{ EKWHeroAttr::Agility, TEXT("AGI"), Sel.Agi, Sel.AgiGain },
			{ EKWHeroAttr::Intelligence, TEXT("INT"), Sel.Int, Sel.IntGain }
		};
		float Ax = InfoX;
		for (int32 I = 0; I < 3; ++I)
		{
			const bool bPrim = Sel.Classification == AttrRows[I].Attr;
			const FLinearColor AC = UKWHeroData::GetAttrColor(AttrRows[I].Attr);
			const FString Txt = FString::Printf(TEXT("%s%s %.0f (+%.1f)"),
				bPrim ? TEXT("\u2605 ") : TEXT(""), AttrRows[I].Tag, AttrRows[I].Base, AttrRows[I].Gain);
			D.L = BaseL + 2;
			const FVector2f Sz = D.Text(Txt, Ax, AY, Font(bPrim ? TEXT("Black") : TEXT("Bold"), 7.6f), bPrim ? AC : Hex(TEXT("9EB9CC")));
			Ax += Sz.X + 14.f;
		}
	}

	D.L = BaseL + 2;
	{
		// passive of the hero, or what its attributes do
		const bool bPassive = !Sel.PassiveName.IsEmpty();
		const FString Line = bPassive ? FString::Printf(TEXT("%s:  %s"), *Sel.PassiveName.ToString().ToUpper(), *Sel.PassiveText.ToString()) : UKWHeroData::GetClassAttrBonusSummary(Sel);
		const FSlateFontInfo LineF = Font(TEXT("Medium"), 7.f);
		const TArray<FString> Wrapped = KWWrapText(D, Line, LineF, StatX - 16.f - InfoX);
		for (int32 I = 0; I < Wrapped.Num(); ++I)
		{
			D.Text(Wrapped[I], InfoX, DY + 179.f + I * 13.f, LineF, bPassive ? Gold : WithA(SelAttrCol, 0.92f));
		}
	}

	// Base Combat Stat Bars (right column of dock top section)
	const FBox2f ProfileRect(FVector2f(StatX - 8.f, DY + 12.f), FVector2f(DX + DW - 12.f, DY + 198.f));
	const bool bProfileHov = bCanShowTooltips && HoveredSkillIdx == INDEX_NONE && ProfileRect.IsInside(MouseRef);
	if (bProfileHov)
	{
		D.L = BaseL + 1;
		D.Chamfer(ProfileRect.Min.X, ProfileRect.Min.Y, ProfileRect.GetSize().X, ProfileRect.GetSize().Y, 6.f, 2.f, 6.f, 2.f, WithA(Cyan, 0.08f));
		D.ChamferStroke(ProfileRect.Min.X, ProfileRect.Min.Y, ProfileRect.GetSize().X, ProfileRect.GetSize().Y, 6.f, 2.f, 6.f, 2.f, WithA(Cyan, 0.65f), 1.1f);
	}
	D.L = BaseL + 2;
	D.Text(TEXT("COMBAT PROFILE"), StatX, DY + 16.f, Font(TEXT("Black"), 7.5f), bProfileHov ? Cyan : Hex(TEXT("8FB3CC")));
	struct FStatRow { const TCHAR* Label; float Val; float MaxVal; FString Text; FLinearColor Col; };
	const FStatRow Stats[4] = {
		{ TEXT("HP"), Sel.BaseHP, 2000.f, FString::Printf(TEXT("%.0f"), Sel.BaseHP), HpGreen },
		{ TEXT("ATK"), Sel.BaseATK, 110.f, FString::Printf(TEXT("%.0f"), Sel.BaseATK), Hex(TEXT("FF6B70")) },
		{ TEXT("ARM"), Sel.BaseArmor, 20.f, FString::Printf(TEXT("%.0f"), Sel.BaseArmor), Gold },
		{ TEXT("SPD"), Sel.MoveSpeed, 7.5f, FString::Printf(TEXT("%.1f"), Sel.MoveSpeed), Cyan }
	};
	for (int32 I = 0; I < 4; ++I)
	{
		const float SY = DY + 38.f + I * 36.f;
		D.L = BaseL + 2;
		D.Text(Stats[I].Label, StatX, SY, Font(TEXT("Bold"), 7.5f), Silver);
		D.Text(Stats[I].Text, StatX + StatW, SY, Font(TEXT("Black"), 8.f), White, EAlign::Right);
		D.L = BaseL + 1;
		D.Bar(StatX, SY + 15.f, StatW, 8.f, FMath::Clamp(Stats[I].Val / Stats[I].MaxVal, 0.05f, 1.f),
			Stats[I].Col, WithA(Stats[I].Col, 0.7f), Hex(TEXT("071826"), 0.92f), 2.f);
	}

	// ---- Classification Filter Bar (ALL | STRENGTH | AGILITY | INTELLIGENCE) ----
	D.L = BaseL + 1;
	D.Rect(DX + 18.f, DY + 222.f, DW - 36.f, 1.f, Hex(TEXT("22618A"), 0.45f));
	{
		int32 CountStr = 0, CountAgi = 0, CountInt = 0;
		for (const FKWHeroClassDef& C : Classes)
		{
			if (C.Classification == EKWHeroAttr::Strength) ++CountStr;
			else if (C.Classification == EKWHeroAttr::Agility) ++CountAgi;
			else if (C.Classification == EKWHeroAttr::Intelligence) ++CountInt;
		}
		const FString FilterLbls[4] = {
			FString::Printf(TEXT("ALL (%d)"), Classes.Num()),
			FString::Printf(TEXT("STRENGTH (%d)"), CountStr),
			FString::Printf(TEXT("AGILITY (%d)"), CountAgi),
			FString::Printf(TEXT("INTELLIGENCE (%d)"), CountInt)
		};
		const FLinearColor FilterCols[4] = {
			Gold,
			UKWHeroData::GetAttrColor(EKWHeroAttr::Strength),
			UKWHeroData::GetAttrColor(EKWHeroAttr::Agility),
			UKWHeroData::GetAttrColor(EKWHeroAttr::Intelligence)
		};
		const float FY = DY + 229.f, FH = 24.f;
		D.L = BaseL + 2;
		D.TextV(TEXT("CLASSIFICATION"), DX + 18.f, FY + FH * 0.5f, Font(TEXT("Black"), 7.4f), Hex(TEXT("8FB3CC")));
		float Fx = DX + 126.f;
		const FSlateFontInfo FF = Font(TEXT("Black"), 7.4f);
		for (int32 I = 0; I < 4; ++I)
		{
			const float FW = D.Measure(FilterLbls[I], FF).X + 20.f;
			MenuAttrFilterRects[I] = FBox2f(FVector2f(Fx, FY), FVector2f(Fx + FW, FY + FH));
			const bool bAct = MenuAttrFilter == I;
			const bool bHov = MenuAttrFilterRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(Fx, FY, FW, FH, 5.f, 2.f, 5.f, 2.f,
				bAct ? WithA(FilterCols[I], 0.28f) : (bHov ? Hex(TEXT("1C4666"), 0.72f) : Hex(TEXT("081B2B"), 0.85f)));
			D.ChamferStroke(Fx, FY, FW, FH, 5.f, 2.f, 5.f, 2.f,
				bAct ? FilterCols[I] : (bHov ? Light : Hex(TEXT("22618A"), 0.6f)), bAct ? 1.5f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FilterLbls[I], Fx + FW * 0.5f, FY + FH * 0.5f, FF, bAct ? White : (bHov ? Light : FilterCols[I]), EAlign::Center);
			Fx += FW + 6.f;
		}
		D.TextV(TEXT("STR \u00B7 AGI \u00B7 INT"), DX + DW - 18.f, FY + FH * 0.5f, Font(TEXT("Bold"), 7.2f), Hex(TEXT("5C768A")), EAlign::Right);
	}

	// ---- Roster: one row per attribute ----
	MenuClassRects.Reset();
	MenuClassIds.Reset();
	const EKWHeroAttr RowAttrs[3] = { EKWHeroAttr::Strength, EKWHeroAttr::Agility, EKWHeroAttr::Intelligence };
	TArray<int32> RowHeroes[3];
	int32 Cols = 1;
	for (int32 Row = 0; Row < 3; ++Row)
	{
		RowHeroes[Row] = KWRosterOfAttr(RowAttrs[Row]);
		Cols = FMath::Max(Cols, RowHeroes[Row].Num());
	}
	const float TileGap = 5.f, RowLabelW = 34.f, TileH = 68.f;
	const float TileW = (DW - 36.f - RowLabelW - TileGap * Cols) / Cols;
	const float RosterY = DY + 264.f;
	for (int32 Row = 0; Row < 3; ++Row)
	{
		const FLinearColor RowCol = UKWHeroData::GetAttrColor(RowAttrs[Row]);
		const float RowY = RosterY + Row * (TileH + TileGap);
		D.L = BaseL + 1;
		D.ChamferGradV(DX + 18.f, RowY, RowLabelW, TileH, 6.f, 2.f, 6.f, 2.f, WithA(RowCol, 0.34f), WithA(RowCol, 0.12f));
		D.ChamferStroke(DX + 18.f, RowY, RowLabelW, TileH, 6.f, 2.f, 6.f, 2.f, WithA(RowCol, 0.8f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(UKWHeroData::GetAttrShort(RowAttrs[Row]), DX + 18.f + RowLabelW * 0.5f, RowY + TileH * 0.5f, Font(TEXT("Black"), 8.6f), White, EAlign::Center);
	}
	for (int32 Cell = 0; Cell < Cols * 3; ++Cell)
	{
		const int32 Row = Cell / Cols, I = Cell % Cols;
		if (!RowHeroes[Row].IsValidIndex(I))
		{
			continue;
		}
		const FKWHeroClassDef& C = Classes[RowHeroes[Row][I]];
		const float TileBaseY = RosterY + Row * (TileH + TileGap);
		const bool bSel = C.Id == Sel.Id;
		const bool bFilterMatch = (MenuAttrFilter == 0)
			|| (MenuAttrFilter == 1 && C.Classification == EKWHeroAttr::Strength)
			|| (MenuAttrFilter == 2 && C.Classification == EKWHeroAttr::Agility)
			|| (MenuAttrFilter == 3 && C.Classification == EKWHeroAttr::Intelligence);
		const float Dim = bFilterMatch ? 1.f : 0.34f;
		const FLinearColor AttrCol = UKWHeroData::GetAttrColor(C.Classification);
		const float TX = DX + 18.f + RowLabelW + TileGap + I * (TileW + TileGap);
		const FBox2f HitR(FVector2f(TX, TileBaseY), FVector2f(TX + TileW, TileBaseY + TileH));
		MenuClassRects.Add(HitR);
		MenuClassIds.Add(C.Id);
		const bool bHov = HitR.IsInside(MouseRef);
		const float TY = TileBaseY;

		D.L = BaseL + 1;
		D.ChamferGradV(TX, TY, TileW, TileH, 7.f, 3.f, 7.f, 3.f,
			bSel ? Lerp(C.Color, Navy, 0.35f) : (bHov ? Hex(TEXT("1B4A6B"), 0.9f) : Hex(TEXT("0A2235"), 0.9f * Dim)),
			Hex(TEXT("061420"), 0.96f));
		D.L = BaseL + 2;
		const float TintV = (bSel || bHov) ? 1.f : (0.86f * Dim);
		DrawClassPortrait(D, C.Id, TX + 3.f, TY + 3.f, TileW - 6.f, TileH - 22.f, 5.f, FLinearColor(TintV, TintV, TintV, 1.f));
		D.L = BaseL + 3;
		D.Rect(TX + 3.f, TY + TileH - 19.f, TileW - 6.f, 2.f, WithA(C.Color, Dim));
		D.ChamferStroke(TX, TY, TileW, TileH, 7.f, 3.f, 7.f, 3.f,
			bSel ? Cyan : (bHov ? White : (bFilterMatch ? WithA(AttrCol, 0.72f) : Hex(TEXT("22618A"), 0.35f))), bSel ? 2.f : 1.1f);
		D.L = BaseL + 4;
		D.TextV(ShortClassTag(C), TX + TileW * 0.5f, TY + TileH - 8.5f, D.FitFont(ShortClassTag(C), Font(TEXT("Black"), 7.6f), TileW - 4.f),
			bSel ? Gold : (bHov ? White : WithA(Silver, Dim)), EAlign::Center);
	}

	// =========================================================================
	// 3. TOP-RIGHT WEBGPU BADGE (WASM) / GITHUB OTA AUTO-UPDATE CARD (NATIVE)
	// =========================================================================
	MenuOtaActionRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	MenuOtaSecondaryRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	{
		const FSlateFontInfo WebBadgeF = Font(TEXT("Black"), 7.8f);
		const FString WebPartA = TEXT("WEBGPU");
		const FString WebPartB = TEXT("  \u00B7  LIVE WEB BUILD");
		const FVector2f WebSzA = D.Measure(WebPartA, WebBadgeF);
		const FVector2f WebSzB = D.Measure(WebPartB, WebBadgeF);
		const float WebBadgeW = FMath::Max(228.f, 32.f + WebSzA.X + WebSzB.X + 16.f);
		const float WebBadgeH = 38.f;
		const float WebBadgeX = D.Size.X - WebBadgeW - 28.f;
		const float WebBadgeY = 28.f;

		D.L = BaseL + 1;
		D.ChamferGradV(WebBadgeX, WebBadgeY, WebBadgeW, WebBadgeH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("0A2236"), 0.90f), Hex(TEXT("061420"), 0.92f));
		D.Rect(WebBadgeX, WebBadgeY + 7.f, 3.f, WebBadgeH - 14.f, Cyan);
		D.ChamferStroke(WebBadgeX, WebBadgeY, WebBadgeW, WebBadgeH, 8.f, 3.f, 8.f, 3.f, WithA(Cyan, 0.72f), 1.2f);
		D.Disc(FVector2f(WebBadgeX + 16.f, WebBadgeY + WebBadgeH * 0.5f), 5.2f, WithA(Emerald, 0.24f * Pulse));
		D.Disc(FVector2f(WebBadgeX + 16.f, WebBadgeY + WebBadgeH * 0.5f), 3.4f, Emerald);

		D.L = BaseL + 2;
		D.TextV(WebPartA, WebBadgeX + 29.f, WebBadgeY + WebBadgeH * 0.5f, WebBadgeF, Cyan);
		D.TextV(WebPartB, WebBadgeX + 29.f + WebSzA.X, WebBadgeY + WebBadgeH * 0.5f, WebBadgeF, Light);
	}
#else
	if (const UKWOtaUpdateSubsystem* Ota = UKWOtaUpdateSubsystem::Get(this))
	{
		const EKWOtaState OtaSt = Ota->GetState();
		const FKWOtaReleaseInfo& Rel = Ota->GetLatestRelease();
		const bool bShowExpanded =
			(OtaSt == EKWOtaState::Downloading || OtaSt == EKWOtaState::ReadyToInstall || OtaSt == EKWOtaState::UpdateAvailable || OtaSt == EKWOtaState::Installing)
			&& !Ota->IsBannerDismissed();

		if (bShowExpanded)
		{
			const float OW = 408.f, OH = 114.f;
			const float OX = D.Size.X - OW - 28.f;
			const float OY = 28.f;
			const FLinearColor Accent = (OtaSt == EKWOtaState::ReadyToInstall || OtaSt == EKWOtaState::Installing) ? Emerald : Cyan;

			D.L = BaseL + 1;
			DrawPanel(D, OX, OY, OW, OH, 12.f, Accent, true);
			D.Rect(OX, OY + 12.f, 4.f, OH - 24.f, Accent);

			D.L = BaseL + 2;
			FString Title;
			if (OtaSt == EKWOtaState::Downloading)
			{
				Title = FString::Printf(TEXT("AUTO-DOWNLOADING UPDATE  v%s"), *Rel.Version);
			}
			else if (OtaSt == EKWOtaState::ReadyToInstall)
			{
				Title = FString::Printf(TEXT("UPDATE v%s READY TO INSTALL"), *Rel.Version);
			}
			else if (OtaSt == EKWOtaState::Installing)
			{
				Title = FString::Printf(TEXT("INSTALLING UPDATE v%s..."), *Rel.Version);
			}
			else
			{
				Title = FString::Printf(TEXT("NEW GITHUB UPDATE  v%s"), *Rel.Version);
			}
			D.Text(Title, OX + 16.f, OY + 12.f, Font(TEXT("Black"), 9.4f), Accent);
			D.Text(FString::Printf(TEXT("CURRENT v%s"), *Ota->GetCurrentVersion()),
				OX + OW - 14.f, OY + 14.f, Font(TEXT("Bold"), 7.0f), Hex(TEXT("8FB3CC")), EAlign::Right);

			if (OtaSt == EKWOtaState::Downloading)
			{
				const float Pct = Ota->GetDownloadProgress();
				const double RecvMB = static_cast<double>(Ota->GetBytesDownloaded()) / (1024.0 * 1024.0);
				const double TotalMB = static_cast<double>(Ota->GetTotalBytes()) / (1024.0 * 1024.0);
				const FString ProgStr = TotalMB > 0.1
					? FString::Printf(TEXT("%.1f / %.1f MB  (%d%%)"), RecvMB, TotalMB, FMath::RoundToInt(Pct * 100.f))
					: FString::Printf(TEXT("%.1f MB downloaded..."), RecvMB);

				D.Text(ProgStr, OX + 16.f, OY + 38.f, Font(TEXT("Bold"), 8.0f), Light);
				D.L = BaseL + 1;
				D.Bar(OX + 16.f, OY + 58.f, OW - 118.f, 12.f, FMath::Max(0.03f, Pct), Cyan, Blue, Hex(TEXT("061420"), 0.95f), 3.f);

				MenuOtaSecondaryRect = FBox2f(FVector2f(OX + OW - 92.f, OY + 48.f), FVector2f(OX + OW - 14.f, OY + 78.f));
				const bool bCancelHov = MenuOtaSecondaryRect.IsInside(MouseRef);
				D.Chamfer(MenuOtaSecondaryRect.Min.X, MenuOtaSecondaryRect.Min.Y, 78.f, 30.f, 6.f, 2.f, 6.f, 2.f,
					bCancelHov ? WithA(KWUI::Red, 0.35f) : Hex(TEXT("0C2436"), 0.9f));
				D.ChamferStroke(MenuOtaSecondaryRect.Min.X, MenuOtaSecondaryRect.Min.Y, 78.f, 30.f, 6.f, 2.f, 6.f, 2.f,
					bCancelHov ? Hex(TEXT("FF6B70")) : Hex(TEXT("3B5163")), 1.1f);
				D.L = BaseL + 2;
				D.TextV(TEXT("PAUSE"), MenuOtaSecondaryRect.GetCenter().X, MenuOtaSecondaryRect.GetCenter().Y,
					Font(TEXT("Black"), 7.6f), bCancelHov ? White : Silver, EAlign::Center);
				D.Text(TEXT("Downloading from GitHub Releases in background..."), OX + 16.f, OY + 84.f, Font(TEXT("Medium"), 7.0f), Hex(TEXT("8FB3CC")));
			}
			else
			{
				const FString NotesLine = Rel.ReleaseNotes.IsEmpty()
					? TEXT("Latest Kachi Wars build pushed on GitHub.")
					: Rel.ReleaseNotes.Left(54);
				D.Text(NotesLine, OX + 16.f, OY + 36.f, Font(TEXT("Medium"), 7.6f), Silver);

				const float ActW = OW - 112.f, ActH = 36.f, ActY = OY + 64.f;
				MenuOtaActionRect = FBox2f(FVector2f(OX + 16.f, ActY), FVector2f(OX + 16.f + ActW, ActY + ActH));
				MenuOtaSecondaryRect = FBox2f(FVector2f(OX + 24.f + ActW, ActY), FVector2f(OX + OW - 14.f, ActY + ActH));
				const bool bActHov = MenuOtaActionRect.IsInside(MouseRef);
				const bool bSecHov = MenuOtaSecondaryRect.IsInside(MouseRef);

				D.L = BaseL + 1;
				const FLinearColor TopC = (OtaSt == EKWOtaState::ReadyToInstall)
					? (bActHov ? Hex(TEXT("34D399")) : Emerald)
					: (bActHov ? Cyan : Blue);
				const FLinearColor BotC = (OtaSt == EKWOtaState::ReadyToInstall)
					? Hex(TEXT("059669"))
					: Hex(TEXT("115A94"));
				D.ChamferGradV(MenuOtaActionRect.Min.X, ActY, ActW, ActH, 7.f, 3.f, 7.f, 3.f, TopC, BotC);
				D.ChamferStroke(MenuOtaActionRect.Min.X, ActY, ActW, ActH, 7.f, 3.f, 7.f, 3.f, bActHov ? White : WithA(Accent, 0.8f), 1.3f);

				D.Chamfer(MenuOtaSecondaryRect.Min.X, ActY, MenuOtaSecondaryRect.GetSize().X, ActH, 6.f, 2.f, 6.f, 2.f,
					bSecHov ? Hex(TEXT("1D4666"), 0.85f) : Hex(TEXT("0B2032"), 0.9f));
				D.ChamferStroke(MenuOtaSecondaryRect.Min.X, ActY, MenuOtaSecondaryRect.GetSize().X, ActH, 6.f, 2.f, 6.f, 2.f,
					bSecHov ? Light : Hex(TEXT("22618A"), 0.7f), 1.f);

				D.L = BaseL + 2;
				const TCHAR* ActLabel = (OtaSt == EKWOtaState::ReadyToInstall)
					? (Ota->IsPackagedSelfUpdateSupported() ? TEXT("\u25B6  INSTALL & RESTART") : TEXT("OPEN DOWNLOADED UPDATE"))
					: (OtaSt == EKWOtaState::Installing ? TEXT("LAUNCHING UPDATER...") : TEXT("\u2B07  DOWNLOAD UPDATE"));
				D.TextV(ActLabel, MenuOtaActionRect.GetCenter().X, MenuOtaActionRect.GetCenter().Y,
					Font(TEXT("Black"), 8.8f), (OtaSt == EKWOtaState::ReadyToInstall) ? Ink : White, EAlign::Center);
				D.TextV(TEXT("LATER"), MenuOtaSecondaryRect.GetCenter().X, MenuOtaSecondaryRect.GetCenter().Y,
					Font(TEXT("Black"), 7.6f), bSecHov ? White : Silver, EAlign::Center);
			}
		}
		else
		{
			// Compact sleek version + OTA status pill (top-right corner)
			const float OW = 296.f, OH = 40.f;
			const float OX = D.Size.X - OW - 28.f;
			const float OY = 28.f;
			const bool bHasPendingUpdate = (OtaSt == EKWOtaState::ReadyToInstall || OtaSt == EKWOtaState::UpdateAvailable);
			const FLinearColor DotCol = bHasPendingUpdate
				? Gold
				: (OtaSt == EKWOtaState::UpToDate ? Emerald : (OtaSt == EKWOtaState::Error ? Hex(TEXT("FF6B70")) : Cyan));

			D.L = BaseL + 1;
			D.Chamfer(OX, OY, OW, OH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("071826"), 0.86f));
			D.ChamferStroke(OX, OY, OW, OH, 8.f, 3.f, 8.f, 3.f, WithA(DotCol, 0.65f), 1.2f);
			D.Disc(FVector2f(OX + 16.f, OY + OH * 0.5f), 4.f, WithA(DotCol, OtaSt == EKWOtaState::Checking ? Pulse : 1.f));

			FString LabelStr;
			if (OtaSt == EKWOtaState::Checking)
			{
				LabelStr = TEXT("CHECKING GITHUB OTA...");
			}
			else if (OtaSt == EKWOtaState::ReadyToInstall)
			{
				LabelStr = FString::Printf(TEXT("v%s READY TO INSTALL"), *Rel.Version);
			}
			else if (OtaSt == EKWOtaState::UpdateAvailable)
			{
				LabelStr = FString::Printf(TEXT("UPDATE v%s AVAILABLE"), *Rel.Version);
			}
			else if (OtaSt == EKWOtaState::Error)
			{
				LabelStr = FString::Printf(TEXT("v%s  \u00B7  OFFLINE"), *Ota->GetCurrentVersion());
			}
			else if (OtaSt == EKWOtaState::UpToDate)
			{
				LabelStr = FString::Printf(TEXT("v%s  \u00B7  UP TO DATE"), *Ota->GetCurrentVersion());
			}
			else
			{
				LabelStr = FString::Printf(TEXT("v%s  \u00B7  GITHUB OTA"), *Ota->GetCurrentVersion());
			}

			D.L = BaseL + 2;
			D.TextV(LabelStr, OX + 28.f, OY + OH * 0.5f, Font(TEXT("Black"), 7.6f), bHasPendingUpdate ? Gold : Light);

			if (OtaSt != EKWOtaState::Checking)
			{
				const float BtnW2 = 66.f, BtnH2 = 24.f;
				MenuOtaActionRect = FBox2f(FVector2f(OX + OW - BtnW2 - 8.f, OY + 8.f), FVector2f(OX + OW - 8.f, OY + 8.f + BtnH2));
				const bool bChkHov = MenuOtaActionRect.IsInside(MouseRef);
				D.L = BaseL + 1;
				D.Chamfer(MenuOtaActionRect.Min.X, MenuOtaActionRect.Min.Y, BtnW2, BtnH2, 5.f, 2.f, 5.f, 2.f,
					bHasPendingUpdate ? WithA(Emerald, bChkHov ? 0.45f : 0.28f) : (bChkHov ? Hex(TEXT("22618A"), 0.85f) : Hex(TEXT("0E2A40"), 0.9f)));
				D.ChamferStroke(MenuOtaActionRect.Min.X, MenuOtaActionRect.Min.Y, BtnW2, BtnH2, 5.f, 2.f, 5.f, 2.f,
					bChkHov ? White : WithA(DotCol, 0.78f), 1.f);
				D.L = BaseL + 2;
				const TCHAR* BtnLbl = (OtaSt == EKWOtaState::ReadyToInstall)
					? TEXT("INSTALL")
					: (OtaSt == EKWOtaState::UpdateAvailable ? TEXT("GET") : (OtaSt == EKWOtaState::Error ? TEXT("RETRY") : TEXT("CHECK")));
				D.TextV(BtnLbl, MenuOtaActionRect.GetCenter().X, MenuOtaActionRect.GetCenter().Y,
					Font(TEXT("Black"), 6.8f), bChkHov ? White : (bHasPendingUpdate ? Emerald : Cyan), EAlign::Center);
			}
		}
	}
#endif

	// Floating Class Status / Skill Tooltips above Main Menu (suppressed behind Options / Controls modals)
	if (bCanShowTooltips)
	{
		if (HoveredSkillIdx != INDEX_NONE && SelSkills.IsValidIndex(HoveredSkillIdx))
		{
			D.L = BaseL + 5;
			PaintSkillTooltip(D, Sel.Id, SelSkills[HoveredSkillIdx], 1, 0,
				SelSkills[HoveredSkillIdx].Mana, SelSkills[HoveredSkillIdx].Cooldown,
				FString(KeyLabels[HoveredSkillIdx]), HoveredSkillRect, true);
		}
		else if (bPortHov || bProfileHov || bAttrHov)
		{
			const FBox2f HoverClassRect = bPortHov ? PortRect : (bProfileHov ? ProfileRect : AttrRect);
			D.L = BaseL + 5;
			PaintHeroClassStatusTooltip(D, Sel, HoverClassRect, true);
		}
	}
	D.L = BaseL;
}

// ------------------------------------------------------------------------------------------ locked-room password prompt

void AKWHUD::PaintRoomPassPrompt(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	const bool bPending = Online && Online->IsRoomJoinPending();
	// The join-token answer started the travel: the prompt has done its job
	if (!bPending && Online && Online->bIsConnecting)
	{
		CloseRoomPassPrompt();
		return;
	}

	const FLinearColor Purp = Hex(TEXT("A855F7"));
	const FLinearColor PurpBright = Hex(TEXT("D8B4FE"));

	D.L = BaseL;
	D.Rect(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.01f, 0.03f, 0.06f, 0.62f));

	const float W = 400.f, H = 214.f;
	const float X = D.Size.X * 0.5f - W * 0.5f;
	const float Y = D.Size.Y * 0.5f - H * 0.5f;
	RoomPassPanelRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + H));

	D.L = BaseL + 1;
	DrawPanel(D, X, Y, W, H, 14.f, Purp, true);
	D.Rect(X, Y + 14.f, 4.f, H - 28.f, Gold);

	D.L = BaseL + 2;
	D.Text(TEXT("PASSWORD REQUIRED"), X + 24.f, Y + 16.f, Font(TEXT("Black"), 14.f), White);
	FString RoomLbl = RoomPassPromptRoomName.IsEmpty() ? RoomPassPromptRoomId : RoomPassPromptRoomName;
	if (RoomLbl.Len() > 34) { RoomLbl = RoomLbl.Left(32) + TEXT(".."); }
	D.Text(FString::Printf(TEXT("%s  \u00B7  %s"), bRoomPassPromptSpectate ? TEXT("WATCH LOCKED ROOM") : TEXT("JOIN LOCKED ROOM"), *RoomLbl),
		X + 24.f, Y + 42.f, Font(TEXT("Bold"), 7.6f), PurpBright);

	// Password input + SHOW/HIDE chip
	const float ShowW = 52.f;
	const float BoxX = X + 24.f, BoxY = Y + 66.f, BoxH = 34.f;
	const float BoxW = W - 48.f - ShowW - 6.f;
	RoomPassInputRect = FBox2f(FVector2f(BoxX, BoxY), FVector2f(BoxX + BoxW, BoxY + BoxH));
	RoomPassShowRect = FBox2f(FVector2f(BoxX + BoxW + 6.f, BoxY), FVector2f(X + W - 24.f, BoxY + BoxH));
	const bool bShowHov = RoomPassShowRect.IsInside(MouseRef);
	const FString ShownError = !RoomPassPromptLocalError.IsEmpty() ? RoomPassPromptLocalError : (Online ? Online->GetRoomJoinError() : FString());
	D.L = BaseL + 1;
	D.Chamfer(BoxX, BoxY, BoxW, BoxH, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("0B2840"), 0.96f));
	D.ChamferStroke(BoxX, BoxY, BoxW, BoxH, 5.f, 2.f, 5.f, 2.f, !ShownError.IsEmpty() ? Hex(TEXT("FF5A5F")) : Cyan, 1.6f);
	D.Chamfer(RoomPassShowRect.Min.X, BoxY, ShowW, BoxH, 4.f, 2.f, 4.f, 2.f, bShowHov ? WithA(Purp, 0.65f) : Hex(TEXT("0D263A"), 0.92f));
	D.ChamferStroke(RoomPassShowRect.Min.X, BoxY, ShowW, BoxH, 4.f, 2.f, 4.f, 2.f, bShowHov ? Cyan : WithA(Purp, 0.75f), 1.f);
	D.L = BaseL + 2;
	{
		const bool bCaret = !bPending && FMath::Fmod((float)Now() * 2.2f, 2.f) < 1.f;
		const bool bPlaceholder = RoomPassPromptInput.IsEmpty();
		FString Shown;
		if (bPlaceholder)
		{
			Shown = TEXT("Enter room password");
		}
		else
		{
			Shown = bRoomPassPromptVisible ? RoomPassPromptInput : FString::ChrN(RoomPassPromptInput.Len(), TEXT('*'));
			if (bCaret) { Shown += TEXT("|"); }
		}
		D.TextV(Shown, BoxX + 10.f, BoxY + BoxH * 0.5f, Font(TEXT("Bold"), 8.6f), bPlaceholder ? Hex(TEXT("5C768A")) : White);
	}
	D.TextV(bRoomPassPromptVisible ? TEXT("HIDE") : TEXT("SHOW"), RoomPassShowRect.GetCenter().X, RoomPassShowRect.GetCenter().Y,
		Font(TEXT("Black"), 7.f), bShowHov ? White : Silver, EAlign::Center);

	// Status line: error (wrong password / rate limit / server), checking, or the character rule
	if (bPending)
	{
		D.TextV(TEXT("Checking password..."), X + 24.f, Y + 116.f, Font(TEXT("Bold"), 7.4f), Gold);
	}
	else if (!ShownError.IsEmpty())
	{
		FString ErrShown = ShownError;
		if (ErrShown.Len() > 64) { ErrShown = ErrShown.Left(62) + TEXT(".."); }
		D.TextV(ErrShown, X + 24.f, Y + 116.f, Font(TEXT("Bold"), 7.4f), Hex(TEXT("FF6B70")));
	}
	else
	{
		D.TextV(TEXT("4-24 letters, digits or - _ . ! @  \u00B7  Enter to join, Esc to cancel"), X + 24.f, Y + 116.f, Font(TEXT("Medium"), 6.8f), Hex(TEXT("8FB3CC")));
	}

	// JOIN / CANCEL buttons
	const float BtnGap = 10.f;
	const float BtnH = 38.f;
	const float BtnY = Y + H - BtnH - 22.f;
	const float BtnW = (W - 48.f - BtnGap) * 0.5f;
	RoomPassJoinRect = FBox2f(FVector2f(X + 24.f, BtnY), FVector2f(X + 24.f + BtnW, BtnY + BtnH));
	RoomPassCancelRect = FBox2f(FVector2f(X + 24.f + BtnW + BtnGap, BtnY), FVector2f(X + W - 24.f, BtnY + BtnH));
	const bool bJoinHov = !bPending && RoomPassJoinRect.IsInside(MouseRef);
	const bool bCancelHov = RoomPassCancelRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	D.ChamferGradV(RoomPassJoinRect.Min.X, BtnY, BtnW, BtnH, 8.f, 3.f, 8.f, 3.f,
		bPending ? Hex(TEXT("334155"), 0.9f) : (bJoinHov ? Hex(TEXT("34D399")) : Hex(TEXT("10B981"))),
		bPending ? Hex(TEXT("1E293B"), 0.9f) : (bJoinHov ? Hex(TEXT("059669")) : Hex(TEXT("047857"))));
	D.ChamferStroke(RoomPassJoinRect.Min.X, BtnY, BtnW, BtnH, 8.f, 3.f, 8.f, 3.f, bJoinHov ? White : WithA(Emerald, 0.9f), 1.2f);
	D.Chamfer(RoomPassCancelRect.Min.X, BtnY, BtnW, BtnH, 8.f, 3.f, 8.f, 3.f, bCancelHov ? WithA(KWUI::Red, 0.36f) : Hex(TEXT("0D263A"), 0.88f));
	D.ChamferStroke(RoomPassCancelRect.Min.X, BtnY, BtnW, BtnH, 8.f, 3.f, 8.f, 3.f, bCancelHov ? Hex(TEXT("FF5A5F")) : Hex(TEXT("22618A"), 0.62f), 1.2f);
	D.L = BaseL + 2;
	D.TextV(bPending ? TEXT("CHECKING...") : (bRoomPassPromptSpectate ? TEXT("WATCH") : TEXT("JOIN")),
		RoomPassJoinRect.GetCenter().X, RoomPassJoinRect.GetCenter().Y, Font(TEXT("Black"), 10.f), White, EAlign::Center);
	D.TextV(TEXT("CANCEL"), RoomPassCancelRect.GetCenter().X, RoomPassCancelRect.GetCenter().Y,
		Font(TEXT("Black"), 10.f), bCancelHov ? White : Light, EAlign::Center);

	D.L = BaseL;
}

// --------------------------------------------------------------------------------------------------------- pause menu

void AKWHUD::PaintPauseMenu(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const AKWGameState* GS = GetKWGameState();
	const bool bIsOnline = GS && GS->GetSessionTransport() == EKWSessionTransport::Online;
	const bool bIsLan = GS && GS->IsLanMatch() && !bIsOnline;
	const bool bIsNet = bIsOnline || bIsLan;
	const bool bIsHost = GetWorld() && GetWorld()->GetAuthGameMode<AKWGameMode>() != nullptr;
	const bool bSpec = IsSpectating();
	const FLinearColor AccentC = bSpec ? Hex(TEXT("A855F7")) : (bIsOnline ? Lerp(Cyan, Hex(TEXT("A855F7")), 0.45f) : (bIsLan ? Cyan : KWUI::Red));

	D.L = BaseL;
	D.Rect(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.01f, 0.03f, 0.06f, 0.52f));

	const bool bCanSurrender = GS && GS->Phase == EKWMatchPhase::Active && !bSpec;
	const float SurrenderExtraH = bCanSurrender ? 62.f : 0.f;
	const float W = 456.f;
#if defined(PLATFORM_WASM) && PLATFORM_WASM
	const float H = (bIsNet ? (bIsHost ? 408.f : 346.f) : 372.f) + SurrenderExtraH;
#else
	const float H = (bIsNet ? (bIsHost ? 470.f : 408.f) : 434.f) + SurrenderExtraH;
#endif
	const float X = D.Size.X * 0.5f - W * 0.5f;
	const float Y = D.Size.Y * 0.5f - H * 0.5f;

	D.L = BaseL + 1;
	DrawPanel(D, X, Y, W, H, 16.f, AccentC, true);
	D.Rect(X, Y + 16.f, 4.f, H - 32.f, AccentC);

	// Header with PC Worth emblem + title + close X
	if (BrandMark)
	{
		D.L = BaseL + 2;
		D.Image(BrandBrush, X + 22.f, Y + 20.f, 36.f, 36.f);
	}
	D.L = BaseL + 2;
	D.Text(bSpec ? TEXT("SPECTATING LIVE MATCH  (BROADCAST)") : (bIsOnline ? TEXT("ONLINE MULTIPLAYER  (LIVE MATCH)") : (bIsLan ? TEXT("LAN MULTIPLAYER  (LIVE MATCH)") : TEXT("SYSTEM MENU  (LIVE MATCH \u00B7 ESC)"))), X + 68.f, Y + 18.f, Font(TEXT("Bold"), 7.8f), (bSpec || bIsOnline) ? Hex(TEXT("D8B4FE")) : Cyan);
	D.Text(bSpec ? TEXT("SPECTATOR MENU") : (bIsOnline ? TEXT("ONLINE MATCH MENU") : (bIsLan ? TEXT("LAN MATCH MENU") : TEXT("GAME MENU"))), X + 68.f, Y + 34.f, Font(TEXT("Black"), 17.f), White);

	PauseCloseRect = FBox2f(FVector2f(X + W - 46.f, Y + 18.f), FVector2f(X + W - 18.f, Y + 46.f));
	const bool bCloseHov = PauseCloseRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	D.Chamfer(PauseCloseRect.Min.X, PauseCloseRect.Min.Y, 28.f, 28.f, 6.f, 6.f, 6.f, 6.f, bCloseHov ? KWUI::Red : Hex(TEXT("0A2438")));
	D.Line(PauseCloseRect.GetCenter() + FVector2f(-6, -6), PauseCloseRect.GetCenter() + FVector2f(6, 6), White, 2.f);
	D.Line(PauseCloseRect.GetCenter() + FVector2f(6, -6), PauseCloseRect.GetCenter() + FVector2f(-6, 6), White, 2.f);
	D.Rect(X + 20.f, Y + 72.f, W - 40.f, 1.5f, WithA(Steel, 0.7f));

	float BY = Y + 92.f;
	if (bIsNet && GS)
	{
		const FString HostStr = !GS->LanHostAddress.IsEmpty() ? GS->LanHostAddress : (bIsOnline ? TEXT("ONLINE SERVER") : TEXT("LOCAL LAN"));
		int32 LivePingMs = 0;
		if (const APlayerController* PC = GetOwningPlayerController())
		{
			if (const APlayerState* PS = PC->PlayerState)
			{
				LivePingMs = FMath::Max(0, FMath::RoundToInt(PS->GetPingInMilliseconds()));
			}
		}
		if (LivePingMs <= 0 && bIsOnline)
		{
			if (const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
			{
				LivePingMs = FMath::Max(0, Online->GetServerPingMs());
			}
		}
		const FString PingPart = LivePingMs > 0 ? FString::Printf(TEXT("  \u00B7  %dms"), LivePingMs) : FString();
		D.L = BaseL + 1;
		D.Chamfer(X + 24.f, Y + 82.f, W - 48.f, 30.f, 6.f, 2.f, 6.f, 2.f, bIsOnline ? Hex(TEXT("141028"), 0.92f) : Hex(TEXT("071A29"), 0.92f));
		D.ChamferStroke(X + 24.f, Y + 82.f, W - 48.f, 30.f, 6.f, 2.f, 6.f, 2.f, WithA(bIsOnline ? Hex(TEXT("A855F7")) : Cyan, 0.72f), 1.f);
		D.L = BaseL + 2;
		D.TextV(FString::Printf(TEXT("%s  %s%s   \u00B7   %dP%s"),
			bSpec ? TEXT("SPECTATING") : (bIsOnline ? TEXT("ONLINE") : (bIsHost ? TEXT("HOSTING") : TEXT("CONNECTED"))),
			*HostStr, *PingPart, GS->GetActivePlayerCount(),
			GS->GetSpectatorCount() > 0 ? *FString::Printf(TEXT("  \u00B7  %d SPEC"), GS->GetSpectatorCount()) : TEXT("")),
			X + W * 0.5f, Y + 97.f, Font(TEXT("Black"), 7.8f), (bSpec || bIsOnline) ? Hex(TEXT("D8B4FE")) : Cyan, EAlign::Center);
		BY = Y + 124.f;
	}

	auto DrawBtn = [&](FBox2f& OutRect, float BtnY, float BH, const TCHAR* Label, bool bPrimary, bool bDanger)
	{
		const float BX = X + 24.f, BW = W - 48.f;
		OutRect = FBox2f(FVector2f(BX, BtnY), FVector2f(BX + BW, BtnY + BH));
		const bool bHov = OutRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		if (bPrimary)
		{
			D.ChamferGradV(BX, BtnY, BW, BH, 10.f, 4.f, 10.f, 4.f,
				bHov ? Hex(TEXT("E71E24")) : KWUI::Red, bHov ? KWUI::Red : DeepRed);
			D.Rect(BX, BtnY + 8.f, 4.f, BH - 16.f, White);
			D.ChamferStroke(BX, BtnY, BW, BH, 10.f, 4.f, 10.f, 4.f, bHov ? White : WithA(White, 0.32f), 1.4f);
		}
		else
		{
			const FLinearColor Fill = bHov
				? (bDanger ? WithA(KWUI::Red, 0.36f) : Hex(TEXT("22618A"), 0.72f))
				: Hex(TEXT("0D263A"), 0.88f);
			const FLinearColor Stroke = bHov ? (bDanger ? Hex(TEXT("FF5A5F")) : Cyan) : Hex(TEXT("22618A"), 0.62f);
			D.Chamfer(BX, BtnY, BW, BH, 8.f, 3.f, 8.f, 3.f, Fill);
			D.Rect(BX, BtnY + 7.f, 3.f, BH - 14.f, bDanger ? Hex(TEXT("FF5A5F")) : (bHov ? Cyan : Blue));
			D.ChamferStroke(BX, BtnY, BW, BH, 8.f, 3.f, 8.f, 3.f, Stroke, 1.2f);
		}
		D.L = BaseL + 2;
		D.TextV(Label, BX + BW * 0.5f, BtnY + BH * 0.5f, Font(TEXT("Black"), bPrimary ? 12.5f : 11.f),
			(bPrimary || bHov) ? White : Light, EAlign::Center);
	};

	PauseRestartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	PauseSurrenderRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	PauseQuitRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	DrawBtn(PauseResumeRect, BY, 58.f, bSpec ? TEXT("\u25B6   RETURN TO MATCH") : TEXT("\u25B6   RETURN TO GAME"), true, false); BY += 72.f;
	if (bIsHost)
	{
		DrawBtn(PauseRestartRect, BY, 50.f, bSpec ? TEXT("NEW AI MATCH") : TEXT("RESTART MATCH"), false, false); BY += 62.f;
	}
	DrawBtn(PauseControlsRect, BY, 50.f, TEXT("OPTIONS / SETTINGS"), false, false); BY += 62.f;
	if (bCanSurrender)
	{
		const bool bConfirming = Now() < PauseSurrenderConfirmUntil;
		DrawBtn(PauseSurrenderRect, BY, 50.f, bConfirming ? TEXT("CONFIRM SURRENDER?  (CLICK AGAIN)") : TEXT("SURRENDER GAME  (/ff)"), false, true); BY += 62.f;
	}
	DrawBtn(PauseMainMenuRect, BY, 50.f, bIsOnline ? (bIsHost ? TEXT("END ONLINE & MAIN MENU") : TEXT("LEAVE ONLINE MATCH")) : (bIsLan ? (bIsHost ? TEXT("END LAN & MAIN MENU") : TEXT("DISCONNECT TO MENU")) : TEXT("MAIN MENU")), false, false);
#if !(defined(PLATFORM_WASM) && PLATFORM_WASM)
	BY += 62.f;
	DrawBtn(PauseQuitRect, BY, 50.f, TEXT("QUIT GAME"), false, true);
#endif

	D.L = BaseL;
}

void AKWHUD::PaintSurrenderVote(FKWDraw& D)
{
	SurrenderYesRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	SurrenderNoRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

	const AKWGameState* GS = GetKWGameState();
	const AKWPlayerController* KWPC = GetKWController();
	const AKWHeroCharacter* MyHero = KWPC ? KWPC->GetHero() : nullptr;
	if (!GS || !GS->IsSurrenderVoteActive() || IsSpectating() || !MyHero || MyHero->GetTeam() != GS->SurrenderTeam)
	{
		return;
	}

	const int32 BaseL = D.L;
	const float W = 286.f, H = 122.f;
	const float X = D.Size.X - W - 22.f;
	const float Y = 228.f;
	const float Rem = GS->GetSurrenderRemaining();
	const float Frac = FMath::Clamp(Rem / 30.f, 0.f, 1.f);

	D.L = BaseL;
	DrawPanel(D, X, Y, W, H, 10.f, KWUI::Red, true);
	D.Rect(X, Y + 10.f, 3.5f, H - 20.f, Hex(TEXT("FF5A5F")));

	D.L = BaseL + 1;
	D.Text(TEXT("SURRENDER VOTE"), X + 14.f, Y + 10.f, Font(TEXT("Black"), 10.5f), Hex(TEXT("FF7B80")));
	D.Text(FString::Printf(TEXT("%ds"), FMath::CeilToInt(Rem)), X + W - 14.f, Y + 10.f, Font(TEXT("Black"), 10.f), Gold, EAlign::Right);
	D.Text(FString::Printf(TEXT("%s  \u00B7  %d / %d YES  (%d NO)"),
		*GS->SurrenderInitiatorName.Left(14), GS->SurrenderYesCount, FMath::Max(1, GS->SurrenderNeededCount), GS->SurrenderNoCount),
		X + 14.f, Y + 32.f, Font(TEXT("Bold"), 7.8f), Light);

	// Countdown bar
	const float BarX = X + 14.f, BarY = Y + 54.f, BarW = W - 28.f, BarH = 6.f;
	D.Rect(BarX, BarY, BarW, BarH, Hex(TEXT("0A1D2E"), 0.95f));
	D.Rect(BarX, BarY, BarW * Frac, BarH, Hex(TEXT("FF5A5F")));

	// YES / NO buttons
	const float BtnY = Y + 70.f, BtnH = 36.f, Gap = 10.f;
	const float BtnW = (W - 28.f - Gap) * 0.5f;
	SurrenderYesRect = FBox2f(FVector2f(BarX, BtnY), FVector2f(BarX + BtnW, BtnY + BtnH));
	SurrenderNoRect = FBox2f(FVector2f(BarX + BtnW + Gap, BtnY), FVector2f(BarX + BarW, BtnY + BtnH));
	const bool bYesHov = SurrenderYesRect.IsInside(MouseRef);
	const bool bNoHov = SurrenderNoRect.IsInside(MouseRef);

	D.L = BaseL;
	D.Chamfer(SurrenderYesRect.Min.X, BtnY, BtnW, BtnH, 6.f, 2.f, 6.f, 2.f, bYesHov ? Hex(TEXT("DC2626"), 0.95f) : WithA(KWUI::Red, 0.36f));
	D.ChamferStroke(SurrenderYesRect.Min.X, BtnY, BtnW, BtnH, 6.f, 2.f, 6.f, 2.f, bYesHov ? White : Hex(TEXT("FF5A5F")), 1.3f);
	D.Chamfer(SurrenderNoRect.Min.X, BtnY, BtnW, BtnH, 6.f, 2.f, 6.f, 2.f, bNoHov ? Hex(TEXT("1D5A82"), 0.95f) : Hex(TEXT("0D263A"), 0.92f));
	D.ChamferStroke(SurrenderNoRect.Min.X, BtnY, BtnW, BtnH, 6.f, 2.f, 6.f, 2.f, bNoHov ? White : Cyan, 1.2f);

	D.L = BaseL + 1;
	D.TextV(TEXT("YES  (/yes)"), SurrenderYesRect.GetCenter().X, SurrenderYesRect.GetCenter().Y, Font(TEXT("Black"), 8.6f), White, EAlign::Center);
	D.TextV(TEXT("NO  (/no)"), SurrenderNoRect.GetCenter().X, SurrenderNoRect.GetCenter().Y, Font(TEXT("Black"), 8.6f), bNoHov ? White : Silver, EAlign::Center);

	D.L = BaseL;
}

// --------------------------------------------------------------------------------------------------- controls overlay

void AKWHUD::PaintControlsOverlay(FKWDraw& D)
{
	const int32 BaseL = D.L;
	D.L = BaseL;
	D.Rect(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.01f, 0.03f, 0.06f, 0.76f));

	const float W = 740.f, H = 522.f;
	const float X = D.Size.X * 0.5f - W * 0.5f;
	const float Y = D.Size.Y * 0.5f - H * 0.5f;
	ControlsPanelRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + H));

	D.L = BaseL + 1;
	DrawPanel(D, X, Y, W, H, 16.f, Cyan, true);
	D.L = BaseL + 2;
	D.Text(TEXT("GAMEPLAY CONTROLS"), X + 24.f, Y + 18.f, Font(TEXT("Black"), 16.f), White);
	D.Text(TEXT("MOBA COMBAT, SKILLS, ITEMS & CAMERA"), X + 24.f, Y + 45.f, Font(TEXT("Bold"), 8.f), Cyan);

	ControlsCloseRect = FBox2f(FVector2f(X + W - 46.f, Y + 16.f), FVector2f(X + W - 18.f, Y + 44.f));
	D.L = BaseL + 1;
	D.Chamfer(ControlsCloseRect.Min.X, ControlsCloseRect.Min.Y, 28.f, 28.f, 6.f, 6.f, 6.f, 6.f,
		ControlsCloseRect.IsInside(MouseRef) ? KWUI::Red : Hex(TEXT("0A2438")));
	D.Line(ControlsCloseRect.GetCenter() + FVector2f(-6, -6), ControlsCloseRect.GetCenter() + FVector2f(6, 6), White, 2.f);
	D.Line(ControlsCloseRect.GetCenter() + FVector2f(6, -6), ControlsCloseRect.GetCenter() + FVector2f(-6, 6), White, 2.f);
	D.Rect(X + 20.f, Y + 70.f, W - 40.f, 1.5f, WithA(Cyan, 0.65f));

	struct FRow { const TCHAR* Key; const TCHAR* Action; };
	static const FRow LeftCol[] = {
		{ TEXT("RMB"), TEXT("Move / Attack Enemy (or Cancel Aim)") },
		{ TEXT("LMB / A"), TEXT("Inspect / Attack-Move Range") },
		{ TEXT("HOLD Q/W/E"), TEXT("Aim Skill Indicator · Release Cast") },
		{ TEXT("HOLD D/R/F"), TEXT("Aim Signature / Ult · Release Cast") },
		{ TEXT("CTRL + KEY"), TEXT("Level Up Skill") },
		{ TEXT("ALT + F"), TEXT("Limit Burst (at 100% Gauge)") },
		{ TEXT("V"), TEXT("Hold to Aim Flash Step · Release") },
		{ TEXT("ENTER / TAB"), TEXT("In-Game Chat  (Tab switches Team / All)") },
	};
	static const FRow RightCol[] = {
		{ TEXT("G"), TEXT("Guard & Perfect Parry") },
		{ TEXT("B"), TEXT("Recall to Base Fountain") },
		{ TEXT("X"), TEXT("Score Energy in Enemy Goal (Unite)") },
		{ TEXT("1 - 6"), TEXT("Use Active Inventory Items") },
		{ TEXT("N / TAB"), TEXT("PC Worth Store / Hold for Scoreboard") },
		{ TEXT("H"), TEXT("Hold for Ping Wheel (also on the Map; Wheel zooms it)") },
		{ TEXT("SPACE / F1"), TEXT("Center & Select Hero + Attack Range (Y Lock)") },
		{ TEXT("ESC / F10"), TEXT("Game Menu / Options") },
	};

	auto PaintCol = [&](const FRow* Rows, int32 Num, float CX, float CW)
	{
		for (int32 I = 0; I < Num; ++I)
		{
			const float RY = Y + 86.f + I * 48.f;
			D.L = BaseL + 1;
			D.Rect(CX, RY, CW, 42.f, (I % 2) ? Hex(TEXT("0A2438"), 0.52f) : Hex(TEXT("0F3A58"), 0.34f));
			D.Chamfer(CX + 8.f, RY + 7.f, 96.f, 28.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("071826"), 0.95f));
			D.ChamferStroke(CX + 8.f, RY + 7.f, 96.f, 28.f, 5.f, 2.f, 5.f, 2.f, WithA(Cyan, 0.7f), 1.f);
			D.L = BaseL + 2;
			D.TextV(Rows[I].Key, CX + 56.f, RY + 21.f, Font(TEXT("Black"), 8.f), Gold, EAlign::Center);
			D.TextV(Rows[I].Action, CX + 116.f, RY + 21.f, Font(TEXT("Bold"), 8.8f), Light);
		}
	};

	const float ColW = (W - 60.f) * 0.5f;
	PaintCol(LeftCol, UE_ARRAY_COUNT(LeftCol), X + 22.f, ColW);
	PaintCol(RightCol, UE_ARRAY_COUNT(RightCol), X + 38.f + ColW, ColW);

	D.L = BaseL + 2;
	D.Text(TEXT("ESC or click outside to close"), X + W * 0.5f, Y + H - 30.f, Font(TEXT("Medium"), 8.f), Hex(TEXT("8FB3CC")), EAlign::Center);
	D.L = BaseL;
}
