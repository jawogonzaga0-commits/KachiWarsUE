// Kachi Wars HUD — Multiplayer Pre-Match Room Lobby (Dota 2 Custom Lobby inspired: Red vs Blue seats,
// Balanced Shuffle, 4 Broadcast/Spectator Channels, Live Chat, Online-Ready banner) and Character Selection
// Draft UI (League of Legends inspired: Dual Team Circular Rosters, Concentric Compass Ring, 10-Kachi Grid
// with STR/AGI/INT Filter & Search, Countdown Timer, Selected Hero Preview, Lock-In & Draft Chat).
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "Engine/Texture2D.h"

using namespace KWUI;

namespace
{
	FString ShortLobbyHeroName(const FKWHeroClassDef& Def)
	{
		FString Name = Def.DisplayName.ToString();
		Name.RemoveFromStart(TEXT("Kachi "), ESearchCase::IgnoreCase);
		return Name.ToUpper();
	}

	void DrawLobbyChatBox(FKWDraw& D, const TArray<FKWLobbyChatMessage>& Messages, const FString& Input,
		bool bFocused, float X, float Y, float W, float H, int32 BaseL, const FVector2f& MouseRef,
		double NowSec, FBox2f& OutInputRect, FBox2f& OutSendRect, const TCHAR* Title)
	{
		D.L = BaseL + 1;
		D.Chamfer(X, Y, W, H, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("061522"), 0.90f));
		D.ChamferStroke(X, Y, W, H, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("22618A"), 0.72f), 1.1f);
		D.Rect(X + 10.f, Y, 76.f, 2.f, Cyan);
		D.Rect(X + 12.f, Y + 30.f, W - 24.f, 1.f, Hex(TEXT("22618A"), 0.42f));

		D.L = BaseL + 2;
		D.TextV(Title, X + 14.f, Y + 16.f, Font(TEXT("Black"), 8.0f), Cyan);

		// Messages list (tailed so newest always visible)
		const float MsgTop = Y + 38.f;
		const float InputH = 34.f;
		const float InputY = Y + H - InputH - 10.f;
		const float MsgAvailH = FMath::Max(24.f, InputY - MsgTop - 8.f);
		const float LineH = 22.f;
		const int32 MaxLines = FMath::Max(1, FMath::FloorToInt(MsgAvailH / LineH));
		const int32 StartIdx = FMath::Max(0, Messages.Num() - MaxLines);
		const FSlateFontInfo SenderF = Font(TEXT("Black"), 7.6f);
		const FSlateFontInfo BodyF = Font(TEXT("Medium"), 7.6f);
		float Ly = MsgTop;
		for (int32 I = StartIdx; I < Messages.Num(); ++I)
		{
			const FKWLobbyChatMessage& M = Messages[I];
			if (M.Team == 255)
			{
				const int32 MaxSysCh = FMath::Max(28, FMath::FloorToInt((W - 28.f) / 5.7f));
				FString Line = M.Text;
				if (Line.Len() > MaxSysCh) { Line = Line.Left(MaxSysCh - 2) + TEXT(".."); }
				D.Text(Line, X + 14.f, Ly, Font(TEXT("Bold"), 7.2f), Hex(TEXT("7FA6C2")));
			}
			else
			{
				const FLinearColor SC = M.Team == KWTeam::Red ? Hex(TEXT("FF6B70"))
					: (M.Team == KWTeam::Blue ? Hex(TEXT("5AB8FF")) : Hex(TEXT("C084FC")));
				const FString Prefix = M.Sender.Left(14) + TEXT(": ");
				const FVector2f PSz = D.Text(Prefix, X + 14.f, Ly, SenderF, SC);
				const float RemW = FMath::Max(40.f, W - 28.f - PSz.X);
				const int32 MaxCh = FMath::Max(12, FMath::FloorToInt(RemW / 6.2f));
				const FString Body = M.Text.Len() > MaxCh ? (M.Text.Left(MaxCh - 2) + TEXT("..")) : M.Text;
				D.Text(Body, X + 14.f + PSz.X, Ly, BodyF, Light);
			}
			Ly += LineH;
		}
		if (Messages.Num() == 0)
		{
			D.Text(TEXT("Welcome! Type a message below to chat with the lobby."), X + 14.f, MsgTop + 4.f, Font(TEXT("Medium"), 7.4f), Hex(TEXT("5C768A")));
		}

		// Chat input box + Send button
		const float SendW = 66.f;
		const float InW = W - 24.f - SendW - 6.f;
		OutInputRect = FBox2f(FVector2f(X + 12.f, InputY), FVector2f(X + 12.f + InW, InputY + InputH));
		OutSendRect = FBox2f(FVector2f(OutInputRect.Max.X + 6.f, InputY), FVector2f(X + W - 12.f, InputY + InputH));
		const bool bSendHov = OutSendRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(OutInputRect.Min.X, OutInputRect.Min.Y, InW, InputH, 5.f, 2.f, 5.f, 2.f,
			bFocused ? Hex(TEXT("0B2840"), 0.96f) : Hex(TEXT("040F18"), 0.92f));
		D.ChamferStroke(OutInputRect.Min.X, OutInputRect.Min.Y, InW, InputH, 5.f, 2.f, 5.f, 2.f,
			bFocused ? Cyan : Hex(TEXT("22618A"), 0.65f), bFocused ? 1.5f : 1.f);
		D.Chamfer(OutSendRect.Min.X, OutSendRect.Min.Y, SendW, InputH, 5.f, 2.f, 5.f, 2.f,
			bSendHov ? Cyan : Hex(TEXT("1D8FE1"), 0.78f));
		D.L = BaseL + 2;
		const bool bCaret = bFocused && FMath::Fmod((float)NowSec * 2.2f, 2.f) < 1.f;
		const FString Disp = (Input.IsEmpty() && !bFocused) ? TEXT("Type message & press Enter...") : (Input + (bCaret ? TEXT("|") : TEXT("")));
		D.TextV(Disp, OutInputRect.Min.X + 10.f, InputY + InputH * 0.5f, Font(TEXT("Medium"), 8.0f),
			(Input.IsEmpty() && !bFocused) ? Hex(TEXT("5C768A")) : White);
		D.TextV(TEXT("SEND"), OutSendRect.GetCenter().X, OutSendRect.GetCenter().Y, Font(TEXT("Black"), 7.8f), bSendHov ? Ink : White, EAlign::Center);
	}
}

// =====================================================================================================================
// 1. MULTIPLAYER PRE-MATCH ROOM LOBBY (Dota 2 Custom Lobby Inspired — LAN Active, Online-Ready)
// =====================================================================================================================

void AKWHUD::PaintRoomLobby(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const AKWGameState* GS = GetKWGameState();
	const AKWPlayerController* KWPC = GetKWController();
	const bool bIsHost = GetWorld() && GetWorld()->GetAuthGameMode<AKWGameMode>() != nullptr;
	const int32 MyId = KWPC ? KWPC->LobbyPlayerId : 0;
	const FKWLobbyPlayer* MyEntry = GS ? GS->FindLobbyPlayer(MyId) : nullptr;
	const int32 TeamSize = GS ? FMath::Clamp(GS->TeamSize, 2, 5) : MenuTeamSize;
	const int32 KillLimit = GS ? FMath::Max(1, GS->GetKillLimit()) : MenuKillLimit;
	const bool bFillBots = GS ? GS->bFillWithBots : true;
	const FString HostAddr = (GS && !GS->LanHostAddress.IsEmpty()) ? GS->LanHostAddress
		: (UKWLanSubsystem::Get(this) ? FString::Printf(TEXT("%s:%d"), *UKWLanSubsystem::Get(this)->GetLocalIPv4(), UKWLanSubsystem::GamePort) : TEXT("127.0.0.1:7777"));
	const float Pulse = 0.62f + 0.38f * FMath::Sin((float)Now() * 3.8f);

	// Reset hit rects
	for (int32 I = 0; I < 5; ++I)
	{
		LobbyRedSlotRects[I] = LobbyBlueSlotRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbyRedKickRects[I] = LobbyBlueKickRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbyRedKickIds[I] = LobbyBlueKickIds[I] = 0;
	}
	for (int32 I = 0; I < 4; ++I)
	{
		LobbySpecSlotRects[I] = LobbySpecKickRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbySpecKickIds[I] = 0;
		LobbyTeamSizeRects[I] = LobbyKillLimitRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	LobbyFillBotsRect = LobbyShuffleRect = LobbySwapRect = LobbyReadyRect = LobbyStartSelectRect = LobbyLeaveRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

	// Backdrop dim over live 3D Coliseum
	D.L = BaseL;
	D.RectGradV(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.01f, 0.025f, 0.05f, 0.72f), FLinearColor(0.005f, 0.015f, 0.03f, 0.84f));

	// Main Lobby Glass Shell
	const float PX = 96.f, PY = 30.f, PW = D.Size.X - 192.f, PH = D.Size.Y - 60.f;
	D.L = BaseL + 1;
	DrawPanel(D, PX, PY, PW, PH, 18.f, Cyan, true);
	D.Rect(PX, PY + 18.f, 4.f, PH - 36.f, KWUI::Red);
	D.Rect(PX + PW - 4.f, PY + 18.f, 4.f, PH - 36.f, Blue);

	// ---- TOP HEADER BAR ----
	if (BrandMark)
	{
		D.L = BaseL + 2;
		D.Image(BrandBrush, PX + 24.f, PY + 18.f, 42.f, 42.f * 515.f / 576.f);
	}
	D.L = BaseL + 1;
	// Online Future-Ready badge next to LAN title
	const FLinearColor Purp = Hex(TEXT("A855F7"));
	D.Chamfer(PX + 362.f, PY + 20.f, 198.f, 22.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("1C1433"), 0.85f));
	D.ChamferStroke(PX + 362.f, PY + 20.f, 198.f, 22.f, 5.f, 2.f, 5.f, 2.f, WithA(Purp, 0.65f), 1.f);
	// LAN IP badge
	D.Chamfer(PX + 572.f, PY + 20.f, 206.f, 22.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("072035"), 0.9f));
	D.ChamferStroke(PX + 572.f, PY + 20.f, 206.f, 22.f, 5.f, 2.f, 5.f, 2.f, WithA(Cyan, 0.7f), 1.f);
	D.Disc(FVector2f(PX + 584.f, PY + 31.f), 3.5f, WithA(Emerald, Pulse));

	D.L = BaseL + 2;
	D.Text(TEXT("LAN MATCH LOBBY"), PX + 76.f, PY + 15.f, Font(TEXT("Black"), 18.5f), White);
	D.Text(FString::Printf(TEXT("%s   \u00B7   CLASSIC KILL RACE   \u00B7   %s"),
		GS && !GS->LobbyName.IsEmpty() ? *GS->LobbyName.ToUpper() : TEXT("KACHI ARENA"),
		bIsHost ? TEXT("YOU ARE HOST") : TEXT("CONNECTED CLIENT")),
		PX + 76.f, PY + 46.f, Font(TEXT("Bold"), 8.0f), Hex(TEXT("9AD7FF")));
	D.TextV(TEXT("ONLINE LOBBY  \u00B7  COMING SOON"), PX + 461.f, PY + 31.f, Font(TEXT("Black"), 6.6f), Hex(TEXT("D8B4FE")), EAlign::Center);
	D.TextV(FString::Printf(TEXT("LAN IP  %s"), *HostAddr), PX + 594.f, PY + 31.f, Font(TEXT("Black"), 7.6f), Cyan);

	// Match Settings Strip (Host can edit live; Clients see live synced pills)
	static const int32 TeamChoices[4] = { 2, 3, 4, 5 };
	static const int32 KillChoices[4] = { 15, 30, 50, 100 };
	const float SetY = PY + 44.f;
	const float PillH = 26.f;
	const float PillGap = 4.f;
	{
		float Sx = PX + 824.f;
		D.L = BaseL + 2;
		D.Text(TEXT("TEAM SIZE"), Sx, PY + 22.f, Font(TEXT("Black"), 6.8f), Hex(TEXT("8FB3CC")));
		for (int32 I = 0; I < 4; ++I)
		{
			const float W = 46.f;
			LobbyTeamSizeRects[I] = FBox2f(FVector2f(Sx, SetY), FVector2f(Sx + W, SetY + PillH));
			const bool bAct = TeamSize == TeamChoices[I];
			const bool bHov = bIsHost && LobbyTeamSizeRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(Sx, SetY, W, PillH, 4.f, 2.f, 4.f, 2.f,
				bAct ? WithA(Cyan, 0.30f) : (bHov ? Hex(TEXT("22618A"), 0.7f) : Hex(TEXT("081C2C"), 0.9f)));
			D.ChamferStroke(Sx, SetY, W, PillH, 4.f, 2.f, 4.f, 2.f,
				bAct ? Cyan : (bHov ? White : Hex(TEXT("22618A"), 0.6f)), bAct ? 1.4f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("%dv%d"), TeamChoices[I], TeamChoices[I]), Sx + W * 0.5f, SetY + PillH * 0.5f, Font(TEXT("Black"), 7.8f), bAct ? White : Silver, EAlign::Center);
			Sx += W + PillGap;
		}
		Sx += 14.f;
		D.L = BaseL + 2;
		D.Text(TEXT("KILL LIMIT"), Sx, PY + 22.f, Font(TEXT("Black"), 6.8f), Hex(TEXT("8FB3CC")));
		for (int32 I = 0; I < 4; ++I)
		{
			const float W = 44.f;
			LobbyKillLimitRects[I] = FBox2f(FVector2f(Sx, SetY), FVector2f(Sx + W, SetY + PillH));
			const bool bAct = KillLimit == KillChoices[I];
			const bool bHov = bIsHost && LobbyKillLimitRects[I].IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(Sx, SetY, W, PillH, 4.f, 2.f, 4.f, 2.f,
				bAct ? WithA(KWUI::Red, 0.36f) : (bHov ? Hex(TEXT("22618A"), 0.7f) : Hex(TEXT("081C2C"), 0.9f)));
			D.ChamferStroke(Sx, SetY, W, PillH, 4.f, 2.f, 4.f, 2.f,
				bAct ? Hex(TEXT("FF5A5F")) : (bHov ? White : Hex(TEXT("22618A"), 0.6f)), bAct ? 1.4f : 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::FromInt(KillChoices[I]), Sx + W * 0.5f, SetY + PillH * 0.5f, Font(TEXT("Black"), 7.8f), bAct ? White : Silver, EAlign::Center);
			Sx += W + PillGap;
		}
		Sx += 14.f;
		D.L = BaseL + 2;
		D.Text(TEXT("EMPTY SLOTS"), Sx, PY + 22.f, Font(TEXT("Black"), 6.8f), Hex(TEXT("8FB3CC")));
		LobbyFillBotsRect = FBox2f(FVector2f(Sx, SetY), FVector2f(Sx + 114.f, SetY + PillH));
		const bool bFillHov = bIsHost && LobbyFillBotsRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(Sx, SetY, 114.f, PillH, 4.f, 2.f, 4.f, 2.f,
			bFillBots ? WithA(Emerald, 0.24f) : (bFillHov ? Hex(TEXT("22618A"), 0.7f) : Hex(TEXT("081C2C"), 0.9f)));
		D.ChamferStroke(Sx, SetY, 114.f, PillH, 4.f, 2.f, 4.f, 2.f,
			bFillBots ? Emerald : (bFillHov ? White : Hex(TEXT("3B5163"), 0.8f)), 1.2f);
		D.L = BaseL + 2;
		D.TextV(bFillBots ? TEXT("AI BOTS: ON") : TEXT("AI BOTS: OFF"), Sx + 57.f, SetY + PillH * 0.5f, Font(TEXT("Black"), 7.4f), bFillBots ? Emerald : Silver, EAlign::Center);
	}

	// Leave Lobby button top-right
	LobbyLeaveRect = FBox2f(FVector2f(PX + PW - 156.f, PY + 24.f), FVector2f(PX + PW - 24.f, PY + 62.f));
	const bool bLeaveHov = LobbyLeaveRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	D.Chamfer(LobbyLeaveRect.Min.X, LobbyLeaveRect.Min.Y, 132.f, 38.f, 7.f, 3.f, 7.f, 3.f,
		bLeaveHov ? WithA(KWUI::Red, 0.42f) : Hex(TEXT("1A1219"), 0.85f));
	D.ChamferStroke(LobbyLeaveRect.Min.X, LobbyLeaveRect.Min.Y, 132.f, 38.f, 7.f, 3.f, 7.f, 3.f,
		bLeaveHov ? Hex(TEXT("FF5A5F")) : WithA(KWUI::Red, 0.65f), 1.2f);
	D.L = BaseL + 2;
	D.TextV(bIsHost ? TEXT("CLOSE LOBBY") : TEXT("LEAVE LOBBY"), LobbyLeaveRect.GetCenter().X, LobbyLeaveRect.GetCenter().Y, Font(TEXT("Black"), 8.6f), bLeaveHov ? White : Hex(TEXT("FFC9CB")), EAlign::Center);

	D.L = BaseL + 1;
	D.Rect(PX + 24.f, PY + 82.f, PW - 48.f, 1.5f, Hex(TEXT("22618A"), 0.55f));

	// ---- DUAL-TEAM COLUMNS (RED TEAM vs BLUE TEAM — Dota 2 Custom Lobby Layout) ----
	const float ColGap = 32.f;
	const float ColW = (PW - 64.f - ColGap) * 0.5f;
	const float ColY = PY + 98.f;
	const float TeamHdrH = 48.f;
	const float RowH = 58.f, RowGap = 8.f;

	for (int32 Team = 0; Team < 2; ++Team)
	{
		const float CX = PX + 32.f + Team * (ColW + ColGap);
		const FLinearColor TC = Team == 0 ? KWUI::Red : Blue;
		const FLinearColor TDark = Team == 0 ? Hex(TEXT("4A0E12"), 0.88f) : Hex(TEXT("0A2D4F"), 0.88f);

		// Count players on this team
		int32 TeamCount = 0;
		if (GS)
		{
			for (const FKWLobbyPlayer& P : GS->LobbyPlayers) { if (P.Team == Team) ++TeamCount; }
		}

		// Team Header Banner
		D.L = BaseL + 1;
		D.ChamferGradV(CX, ColY, ColW, TeamHdrH, 10.f, 4.f, 4.f, 4.f, TDark, Hex(TEXT("071A29"), 0.92f));
		D.Rect(CX, ColY, 5.f, TeamHdrH, TC);
		D.ChamferStroke(CX, ColY, ColW, TeamHdrH, 10.f, 4.f, 4.f, 4.f, WithA(TC, 0.85f), 1.3f);
		// Emblem badge
		D.Chamfer(CX + 16.f, ColY + 9.f, 30.f, 30.f, 6.f, 6.f, 6.f, 6.f, WithA(TC, 0.30f));
		D.ChamferStroke(CX + 16.f, ColY + 9.f, 30.f, 30.f, 6.f, 6.f, 6.f, 6.f, TC, 1.4f);
		D.L = BaseL + 2;
		D.TextV(Team == 0 ? TEXT("R") : TEXT("B"), CX + 31.f, ColY + 24.f, Font(TEXT("Black"), 12.f), White, EAlign::Center);
		D.TextV(Team == 0 ? TEXT("RED TEAM") : TEXT("BLUE TEAM"), CX + 58.f, ColY + 18.f, Font(TEXT("Black"), 13.f), White);
		D.TextV(Team == 0 ? TEXT("WEST COLISEUM") : TEXT("EAST COLISEUM"), CX + 58.f, ColY + 35.f, Font(TEXT("Bold"), 7.0f), Team == 0 ? Hex(TEXT("FF8A8D")) : Hex(TEXT("8FD0FF")));
		D.TextV(FString::Printf(TEXT("%d / %d PLAYERS"), TeamCount, TeamSize), CX + ColW - 16.f, ColY + 24.f, Font(TEXT("Black"), 9.0f), Team == 0 ? Hex(TEXT("FFC9CB")) : Cyan, EAlign::Right);

		// 5 Seat Rows
		for (int32 Slot = 0; Slot < 5; ++Slot)
		{
			const float RY = ColY + TeamHdrH + 10.f + Slot * (RowH + RowGap);
			const FBox2f RowR(FVector2f(CX, RY), FVector2f(CX + ColW, RY + RowH));
			const bool bActiveSeat = Slot < TeamSize;
			const FKWLobbyPlayer* Occ = (GS && bActiveSeat) ? GS->FindSlotOccupant((uint8)Team, Slot) : nullptr;
			if (bActiveSeat)
			{
				if (Team == 0) LobbyRedSlotRects[Slot] = RowR;
				else LobbyBlueSlotRects[Slot] = RowR;
			}
			const bool bHov = bActiveSeat && !Occ && RowR.IsInside(MouseRef);

			D.L = BaseL + 1;
			if (!bActiveSeat)
			{
				D.Chamfer(CX, RY, ColW, RowH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("05101A"), 0.55f));
				D.ChamferStroke(CX, RY, ColW, RowH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("1C3346"), 0.45f), 1.f);
				D.L = BaseL + 2;
				D.TextV(FString::Printf(TEXT("SLOT %d  \u00B7  DISABLED IN %dv%d"), Slot + 1, TeamSize, TeamSize),
					CX + 20.f, RY + RowH * 0.5f, Font(TEXT("Bold"), 8.0f), Hex(TEXT("446075")));
				continue;
			}

			if (Occ)
			{
				const bool bIsMe = Occ->PlayerId == MyId;
				const FKWHeroClassDef HDef = UKWHeroData::GetClassDef(Occ->SelectedClass);
				D.ChamferGradV(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bIsMe ? WithA(TC, 0.24f) : Hex(TEXT("0A2236"), 0.92f), Hex(TEXT("061522"), 0.94f));
				D.Rect(CX, RY + 6.f, 3.5f, RowH - 12.f, bIsMe ? Gold : TC);
				D.ChamferStroke(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bIsMe ? Gold : WithA(TC, 0.65f), bIsMe ? 1.6f : 1.1f);

				// Mini 3D Kachi Portrait
				const float PortS = 44.f;
				if (const FSlateBrush* PB = GetPortraitBrushForClass(HDef.Id))
				{
					D.L = BaseL + 2;
					D.TexChamfer(*PB, CX + 14.f, RY + 7.f, PortS, PortS, 6.f, GetPortraitUV(HDef.Id), FLinearColor::White);
				}
				D.L = BaseL + 3;
				D.ChamferStroke(CX + 14.f, RY + 7.f, PortS, PortS, 6.f, 6.f, 6.f, 6.f, TC, 1.3f);

				// Ready pill on right
				const float KickSpace = (bIsHost && !Occ->bIsHost) ? 38.f : 0.f;
				const float ReadyW = 92.f;
				const float ReadyX = CX + ColW - 14.f - KickSpace - ReadyW;
				D.Chamfer(ReadyX, RY + 16.f, ReadyW, 26.f, 5.f, 2.f, 5.f, 2.f,
					Occ->bReady ? WithA(Emerald, 0.24f) : Hex(TEXT("0D2234"), 0.9f));
				D.ChamferStroke(ReadyX, RY + 16.f, ReadyW, 26.f, 5.f, 2.f, 5.f, 2.f,
					Occ->bReady ? Emerald : Hex(TEXT("3B5163"), 0.7f), 1.1f);

				// Kick X button for host on remote players
				if (bIsHost && !Occ->bIsHost)
				{
					const FBox2f KickR(FVector2f(CX + ColW - 38.f, RY + 16.f), FVector2f(CX + ColW - 12.f, RY + 42.f));
					if (Team == 0) { LobbyRedKickRects[Slot] = KickR; LobbyRedKickIds[Slot] = Occ->PlayerId; }
					else { LobbyBlueKickRects[Slot] = KickR; LobbyBlueKickIds[Slot] = Occ->PlayerId; }
					const bool bKHov = KickR.IsInside(MouseRef);
					D.Chamfer(KickR.Min.X, KickR.Min.Y, 26.f, 26.f, 4.f, 2.f, 4.f, 2.f, bKHov ? KWUI::Red : Hex(TEXT("1C141A"), 0.9f));
					D.Line(KickR.GetCenter() + FVector2f(-5, -5), KickR.GetCenter() + FVector2f(5, 5), White, 1.8f);
					D.Line(KickR.GetCenter() + FVector2f(5, -5), KickR.GetCenter() + FVector2f(-5, 5), White, 1.8f);
				}

				D.L = BaseL + 4;
				FString TagStr;
				if (Occ->bIsHost) TagStr += TEXT("  [HOST]");
				if (bIsMe) TagStr += TEXT("  [YOU]");
				D.Text(Occ->PlayerName + TagStr, CX + 70.f, RY + 11.f, Font(TEXT("Black"), 10.5f), bIsMe ? Gold : White);
				D.Text(FString::Printf(TEXT("Prefers %s  \u00B7  %s"), *HDef.DisplayName.ToString(), *UKWHeroData::GetAttrShort(HDef.Classification)),
					CX + 70.f, RY + 33.f, Font(TEXT("Medium"), 7.6f), Hex(TEXT("9AD7FF")));
				D.TextV(Occ->bReady ? TEXT("READY \u2713") : TEXT("NOT READY"), ReadyX + ReadyW * 0.5f, RY + 29.f, Font(TEXT("Black"), 7.6f), Occ->bReady ? Emerald : Silver, EAlign::Center);
			}
			else
			{
				D.Chamfer(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bHov ? WithA(TC, 0.22f) : Hex(TEXT("071826"), 0.80f));
				D.ChamferStroke(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bHov ? Cyan : Hex(TEXT("22618A"), 0.58f), bHov ? 1.5f : 1.f);
				D.L = BaseL + 2;
				D.TextV(bHov ? TEXT("+   CLICK TO JOIN SLOT") : TEXT("Join Slot"),
					CX + 22.f, RY + RowH * 0.5f, Font(bHov ? TEXT("Black") : TEXT("Bold"), 9.6f), bHov ? White : Silver);
				D.TextV(bFillBots ? TEXT("AI BOT AUTO-FILL") : TEXT("OPEN SEAT"),
					CX + ColW - 18.f, RY + RowH * 0.5f, Font(TEXT("Bold"), 7.4f), Hex(TEXT("5C768A")), EAlign::Right);
			}
		}
	}

	// ---- CENTER ACTION BAR (Balanced Shuffle / Swap / Ready / Enter Hero Select) ----
	const float BarY = ColY + TeamHdrH + 10.f + 5.f * (RowH + RowGap) + 10.f;
	const float BarH = 46.f;
	const float Cx = D.Size.X * 0.5f;
	if (bIsHost)
	{
		const float ShW = 178.f, SwW = 140.f, RdW = 148.f, StW = 264.f, Gap = 12.f;
		const float TotalW = ShW + SwW + RdW + StW + Gap * 3.f;
		float Bx = Cx - TotalW * 0.5f;

		auto DrawActionBtn = [&](FBox2f& OutR, float W, const TCHAR* Label, const FLinearColor& Fill, const FLinearColor& HovFill, const FLinearColor& Border, bool bPrimary = false)
		{
			OutR = FBox2f(FVector2f(Bx, BarY), FVector2f(Bx + W, BarY + BarH));
			const bool bH = OutR.IsInside(MouseRef);
			D.L = BaseL + 1;
			if (bPrimary)
			{
				D.ChamferGradV(Bx, BarY, W, BarH, 9.f, 3.f, 9.f, 3.f, bH ? HovFill : Fill, bH ? Fill : DeepRed);
			}
			else
			{
				D.Chamfer(Bx, BarY, W, BarH, 7.f, 3.f, 7.f, 3.f, bH ? HovFill : Fill);
			}
			D.ChamferStroke(Bx, BarY, W, BarH, bPrimary ? 9.f : 7.f, 3.f, bPrimary ? 9.f : 7.f, 3.f, bH ? White : Border, bPrimary ? 1.6f : 1.2f);
			D.L = BaseL + 2;
			D.TextV(Label, Bx + W * 0.5f, BarY + BarH * 0.5f, Font(TEXT("Black"), bPrimary ? 10.5f : 8.6f), White, EAlign::Center);
			Bx += W + Gap;
		};

		DrawActionBtn(LobbyShuffleRect, ShW, TEXT("BALANCED SHUFFLE"), Hex(TEXT("0D263A"), 0.92f), Hex(TEXT("1D5A82"), 0.95f), Cyan);
		DrawActionBtn(LobbySwapRect, SwW, TEXT("SWAP SIDES"), Hex(TEXT("0D263A"), 0.92f), Hex(TEXT("1D5A82"), 0.95f), Hex(TEXT("5C768A")));
		const bool bMeReady = MyEntry && MyEntry->bReady;
		DrawActionBtn(LobbyReadyRect, RdW, bMeReady ? TEXT("READY \u2713") : TEXT("READY UP"),
			bMeReady ? Hex(TEXT("14532D"), 0.95f) : Hex(TEXT("0D263A"), 0.92f),
			bMeReady ? Emerald : Hex(TEXT("15803D"), 0.95f), bMeReady ? Emerald : Hex(TEXT("22C55E"), 0.7f));
		DrawActionBtn(LobbyStartSelectRect, StW, TEXT("\u25B6   ENTER HERO SELECT"), KWUI::Red, Hex(TEXT("E71E24")), WithA(White, 0.5f), true);
	}
	else
	{
		const bool bMeReady = MyEntry && MyEntry->bReady;
		const float RdW = 190.f;
		LobbyReadyRect = FBox2f(FVector2f(Cx - 260.f, BarY), FVector2f(Cx - 260.f + RdW, BarY + BarH));
		const bool bRHov = LobbyReadyRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(LobbyReadyRect.Min.X, BarY, RdW, BarH, 8.f, 3.f, 8.f, 3.f,
			bMeReady ? Hex(TEXT("14532D"), 0.95f) : (bRHov ? Hex(TEXT("15803D"), 0.92f) : Hex(TEXT("0D263A"), 0.92f)));
		D.ChamferStroke(LobbyReadyRect.Min.X, BarY, RdW, BarH, 8.f, 3.f, 8.f, 3.f, bMeReady ? Emerald : Cyan, 1.4f);
		D.Chamfer(Cx - 54.f, BarY, 314.f, BarH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("071826"), 0.86f));
		D.ChamferStroke(Cx - 54.f, BarY, 314.f, BarH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("22618A"), 0.65f), 1.f);
		D.L = BaseL + 2;
		D.TextV(bMeReady ? TEXT("READY  \u2713") : TEXT("READY UP"), LobbyReadyRect.GetCenter().X, BarY + BarH * 0.5f, Font(TEXT("Black"), 10.f), White, EAlign::Center);
		D.TextV(TEXT("Waiting for Host to start Hero Select..."), Cx + 103.f, BarY + BarH * 0.5f, Font(TEXT("Bold"), 8.4f), Hex(TEXT("9AD7FF")), EAlign::Center);
	}

	// ---- BOTTOM SECTION: 4 BROADCAST / SPECTATOR CHANNELS (Left) + LOBBY CHAT (Right) ----
	const float BotY = BarY + BarH + 18.f;
	const float BotH = (PY + PH - 20.f) - BotY;
	const float SpecAreaW = 1044.f;
	const float SpecX = PX + 32.f;

	// Broadcast Channels 2x2 Grid (exact Dota 2 Lobby order: CH 1/2 left col, CH 3/4 right col)
	const float ChGapX = 16.f, ChGapY = 12.f;
	const float ChW = (SpecAreaW - ChGapX) * 0.5f;
	const float ChH = (BotH - 28.f - ChGapY) * 0.5f;
	int32 SpecCount = 0;
	if (GS)
	{
		for (const FKWLobbyPlayer& P : GS->LobbyPlayers) { if (P.Team == 2) ++SpecCount; }
	}
	D.L = BaseL + 2;
	D.Text(TEXT("BROADCAST / SPECTATOR CHANNELS"), SpecX, BotY, Font(TEXT("Black"), 9.2f), Hex(TEXT("D8B4FE")));
	D.Text(FString::Printf(TEXT("%d / 4 WATCHING"), SpecCount), SpecX + SpecAreaW, BotY + 1.f, Font(TEXT("Bold"), 8.0f), Hex(TEXT("C084FC")), EAlign::Right);

	for (int32 Ch = 0; Ch < 4; ++Ch)
	{
		const int32 Col = Ch / 2;
		const int32 Row = Ch % 2;
		const float X = SpecX + Col * (ChW + ChGapX);
		const float Y = BotY + 24.f + Row * (ChH + ChGapY);
		const FBox2f CardR(FVector2f(X, Y), FVector2f(X + ChW, Y + ChH));
		LobbySpecSlotRects[Ch] = CardR;
		const FKWLobbyPlayer* Spec = GS ? GS->FindSlotOccupant(2, Ch) : nullptr;
		const bool bIsMe = Spec && Spec->PlayerId == MyId;
		const bool bHov = !Spec && CardR.IsInside(MouseRef);

		D.L = BaseL + 1;
		D.Chamfer(X, Y, ChW, ChH, 9.f, 3.f, 9.f, 3.f,
			Spec ? Hex(TEXT("18102C"), 0.92f) : (bHov ? Hex(TEXT("22143D"), 0.90f) : Hex(TEXT("071522"), 0.86f)));
		D.ChamferStroke(X, Y, ChW, ChH, 9.f, 3.f, 9.f, 3.f,
			bIsMe ? Cyan : (Spec ? Purp : (bHov ? Hex(TEXT("C084FC")) : Hex(TEXT("22618A"), 0.55f))), (bIsMe || bHov) ? 1.5f : 1.f);
		D.Rect(X + 10.f, Y + 32.f, ChW - 20.f, 1.f, Hex(TEXT("A855F7"), 0.30f));

		D.L = BaseL + 2;
		D.TextV(FString::Printf(TEXT("BROADCAST CHANNEL %d"), Ch + 1), X + 14.f, Y + 16.f, Font(TEXT("Black"), 8.4f), Light);
		if (Spec)
		{
			D.TextV(bIsMe ? TEXT("YOUR CHANNEL \u2713") : TEXT("OCCUPIED"), X + ChW - 14.f, Y + 16.f, Font(TEXT("Black"), 7.4f), bIsMe ? Cyan : Hex(TEXT("C084FC")), EAlign::Right);
			D.L = BaseL + 1;
			D.Disc(FVector2f(X + 24.f, Y + 58.f), 5.f, WithA(Purp, 0.35f * Pulse));
			D.Disc(FVector2f(X + 24.f, Y + 58.f), 3.4f, Hex(TEXT("E879F9")));
			if (bIsHost && !Spec->bIsHost)
			{
				const FBox2f KickR(FVector2f(X + ChW - 36.f, Y + 46.f), FVector2f(X + ChW - 12.f, Y + 70.f));
				LobbySpecKickRects[Ch] = KickR;
				LobbySpecKickIds[Ch] = Spec->PlayerId;
				const bool bKHov = KickR.IsInside(MouseRef);
				D.Chamfer(KickR.Min.X, KickR.Min.Y, 24.f, 24.f, 4.f, 2.f, 4.f, 2.f, bKHov ? KWUI::Red : Hex(TEXT("1C141A"), 0.9f));
				D.Line(KickR.GetCenter() + FVector2f(-4, -4), KickR.GetCenter() + FVector2f(4, 4), White, 1.6f);
				D.Line(KickR.GetCenter() + FVector2f(4, -4), KickR.GetCenter() + FVector2f(-4, 4), White, 1.6f);
			}
			D.L = BaseL + 2;
			D.TextV(Spec->PlayerName + (Spec->bIsHost ? TEXT("  [HOST]") : TEXT("")) + (bIsMe ? TEXT("  [YOU]") : TEXT("")),
				X + 38.f, Y + 58.f, Font(TEXT("Black"), 10.5f), bIsMe ? Gold : White);
			D.Text(TEXT("Live Spectator  \u00B7  Free Cam, 1-9 Hero Jump & Broadcast HUD"),
				X + 38.f, Y + 78.f, Font(TEXT("Medium"), 7.4f), Hex(TEXT("C4B5FD")));
		}
		else
		{
			D.TextV(TEXT("Join Channel"), X + ChW - 14.f, Y + 16.f, Font(TEXT("Black"), 8.0f), bHov ? White : Cyan, EAlign::Right);
			D.TextV(bHov ? TEXT("Click to join Broadcast Channel as Live Spectator") : TEXT("Open Broadcast Seat  \u00B7  Watch live without taking a hero slot"),
				X + ChW * 0.5f, Y + ChH * 0.62f, Font(TEXT("Medium"), 7.8f), bHov ? Hex(TEXT("E9D5FF")) : Hex(TEXT("5C768A")), EAlign::Center);
		}
	}

	// Lobby Chat Box on bottom-right
	const float ChatX = SpecX + SpecAreaW + 20.f;
	const float ChatW = (PX + PW - 32.f) - ChatX;
	static const TArray<FKWLobbyChatMessage> EmptyChat;
	DrawLobbyChatBox(D, GS ? GS->LobbyChat : EmptyChat, LobbyChatInput, bLobbyChatFocused,
		ChatX, BotY, ChatW, BotH, BaseL, MouseRef, Now(), LobbyChatInputRect, LobbyChatSendRect, TEXT("LOBBY CHAT & ACTIVITY"));

	D.L = BaseL;
}

bool AKWHUD::HandleRoomLobbyMouseDown(FVector2f P, const FKey& Button)
{
	if (Button != EKeys::LeftMouseButton)
	{
		return true;
	}
	AKWPlayerController* KWPC = GetKWController();
	AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr;
	const AKWGameState* GS = GetKWGameState();
	const bool bIsHost = GM != nullptr;

	if (LobbyChatInputRect.IsInside(P))
	{
		bLobbyChatFocused = true;
		return true;
	}
	bLobbyChatFocused = false;

	if (LobbyChatSendRect.IsInside(P))
	{
		if (KWPC && !LobbyChatInput.TrimStartAndEnd().IsEmpty())
		{
			KWPC->RequestLobbySendChat(LobbyChatInput);
			LobbyChatInput.Reset();
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("lobby_chat")); }
		}
		return true;
	}

	if (LobbyLeaveRect.IsInside(P))
	{
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
		bRoomLobbyForced = false;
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

	// Kick buttons (checked before slot rows!)
	if (bIsHost && KWPC)
	{
		for (int32 I = 0; I < 5; ++I)
		{
			if (LobbyRedKickIds[I] > 0 && LobbyRedKickRects[I].IsInside(P)) { KWPC->RequestLobbyKickPlayer(LobbyRedKickIds[I]); return true; }
			if (LobbyBlueKickIds[I] > 0 && LobbyBlueKickRects[I].IsInside(P)) { KWPC->RequestLobbyKickPlayer(LobbyBlueKickIds[I]); return true; }
		}
		for (int32 I = 0; I < 4; ++I)
		{
			if (LobbySpecKickIds[I] > 0 && LobbySpecKickRects[I].IsInside(P)) { KWPC->RequestLobbyKickPlayer(LobbySpecKickIds[I]); return true; }
		}
	}

	// Team Slots + Broadcast Channels
	if (KWPC)
	{
		UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this);
		for (int32 I = 0; I < 5; ++I)
		{
			if (LobbyRedSlotRects[I].IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("lobby_join")); KWPC->RequestLobbyJoinSlot(KWTeam::Red, I); return true; }
			if (LobbyBlueSlotRects[I].IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("lobby_join")); KWPC->RequestLobbyJoinSlot(KWTeam::Blue, I); return true; }
		}
		for (int32 I = 0; I < 4; ++I)
		{
			if (LobbySpecSlotRects[I].IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("lobby_join")); KWPC->RequestLobbyJoinSlot(2, I); return true; }
		}
		if (LobbyReadyRect.IsInside(P))
		{
			if (Audio) Audio->PlayUiSfx(TEXT("lobby_join"));
			KWPC->RequestLobbyToggleReady();
			return true;
		}
		if (bIsHost && GS)
		{
			static const int32 TeamChoices[4] = { 2, 3, 4, 5 };
			static const int32 KillChoices[4] = { 15, 30, 50, 100 };
			for (int32 I = 0; I < 4; ++I)
			{
				if (LobbyTeamSizeRects[I].IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("ui_click")); KWPC->RequestLobbySetSettings(TeamChoices[I], GS->GetKillLimit(), GS->bFillWithBots); return true; }
				if (LobbyKillLimitRects[I].IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("ui_click")); KWPC->RequestLobbySetSettings(GS->TeamSize, KillChoices[I], GS->bFillWithBots); return true; }
			}
			if (LobbyFillBotsRect.IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("ui_click")); KWPC->RequestLobbySetSettings(GS->TeamSize, GS->GetKillLimit(), !GS->bFillWithBots); return true; }
			if (LobbyShuffleRect.IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("ui_click")); KWPC->RequestLobbyBalancedShuffle(); return true; }
			if (LobbySwapRect.IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("ui_click")); KWPC->RequestLobbySwapTeams(); return true; }
			if (LobbyStartSelectRect.IsInside(P))
			{
				if (Audio) Audio->PlayUiSfx(TEXT("hero_lock_in"));
				bRoomLobbyForced = false;
				KWPC->RequestLobbyStartHeroSelect();
				return true;
			}
		}
	}
	return true;
}

// =====================================================================================================================
// 2. CHARACTER SELECTION DRAFT UI (League of Legends Draft Inspired — LAN Active, Online-Ready)
// =====================================================================================================================

void AKWHUD::PaintHeroSelect(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const AKWGameState* GS = GetKWGameState();
	const AKWPlayerController* KWPC = GetKWController();
	const bool bIsHost = GetWorld() && GetWorld()->GetAuthGameMode<AKWGameMode>() != nullptr;
	const int32 MyId = KWPC ? KWPC->LobbyPlayerId : 0;
	const FKWLobbyPlayer* MyEntry = GS ? GS->FindLobbyPlayer(MyId) : nullptr;
	const bool bIsSpec = MyEntry && MyEntry->Team == 2;
	const bool bMeLocked = MyEntry && MyEntry->bLockedIn;
	const int32 TeamSize = GS ? FMath::Clamp(GS->TeamSize, 2, 5) : MenuTeamSize;
	const int32 KillLimit = GS ? FMath::Max(1, GS->GetKillLimit()) : MenuKillLimit;
	const float TimeLeft = GS ? GS->GetHeroSelectRemaining() : 45.f;
	const float TotalTime = GS ? FMath::Max(1.f, GS->HeroSelectDuration) : 45.f;
	const float TimeFrac = FMath::Clamp(TimeLeft / TotalTime, 0.f, 1.f);
	const bool bLowTime = TimeLeft <= 10.f;
	const float Pulse = 0.62f + 0.38f * FMath::Sin((float)Now() * 5.0f);

	// Keep HeroSelectPreviewClass synced with our lobby entry when first entering
	if (MyEntry && !MyEntry->SelectedClass.IsNone() && HeroSelectPreviewClass.IsNone())
	{
		HeroSelectPreviewClass = MyEntry->SelectedClass;
	}
	const FName ActiveClassId = (MyEntry && bMeLocked) ? MyEntry->SelectedClass
		: (!HeroSelectPreviewClass.IsNone() ? HeroSelectPreviewClass : (MyEntry ? MyEntry->SelectedClass : MenuSelectedClass));
	const FKWHeroClassDef Sel = UKWHeroData::GetClassDef(ActiveClassId);
	const TArray<FKWSkillDef>& SelSkills = UKWHeroData::GetClassSkills(Sel.Id);
	const bool bRanged = UKWHeroData::IsRangedClass(Sel.Id);
	FString WeaponName, ArmorName;
	GetClassGearNames(Sel.Id, WeaponName, ArmorName);

	// Reset hit rects
	HeroBackLobbyRect = HeroForceStartRect = HeroLeaveRect = HeroLockInRect = HeroSearchRect = HeroSearchClearRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	for (int32 I = 0; I < 4; ++I) { HeroFilterRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector); }
	HeroGridRects.Reset();
	HeroGridIds.Reset();

	// Dark atmospheric esports draft backdrop over live 3D Coliseum
	D.L = BaseL;
	D.RectGradV(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.008f, 0.02f, 0.042f, 0.84f), FLinearColor(0.004f, 0.012f, 0.028f, 0.92f));
	// Team side-edge washes (Red left, Blue right)
	D.RectGradH(0.f, 0.f, 420.f, D.Size.Y, WithA(KWUI::Red, 0.12f), WithA(KWUI::Red, 0.f));
	D.RectGradH(D.Size.X - 420.f, 0.f, 420.f, D.Size.Y, WithA(Blue, 0.f), WithA(Blue, 0.12f));

	// =========================================================================
	// TOP HEADER & COUNTDOWN TIMER (League Draft Center Clock)
	// =========================================================================
	const float Cx = D.Size.X * 0.5f;
	D.L = BaseL + 1;
	D.RectGradV(0.f, 0.f, D.Size.X, 102.f, Hex(TEXT("071726"), 0.92f), Hex(TEXT("05101A"), 0.72f));
	D.Rect(0.f, 102.f, D.Size.X, 1.5f, Hex(TEXT("22618A"), 0.55f));

	// Golden/Cyan geometric header wings framing countdown
	D.Line(FVector2f(Cx - 320.f, 90.f), FVector2f(Cx - 240.f, 102.f), WithA(Gold, 0.65f), 1.5f);
	D.Line(FVector2f(Cx + 320.f, 90.f), FVector2f(Cx + 240.f, 102.f), WithA(Gold, 0.65f), 1.5f);
	// Depleting Countdown Bar
	const float BarW = 460.f, BarX = Cx - BarW * 0.5f, BarY = 88.f;
	D.Rect(BarX, BarY, BarW, 5.f, Hex(TEXT("0B1E2E"), 0.95f));
	D.RectGradH(Cx - (BarW * 0.5f) * TimeFrac, BarY, BarW * TimeFrac, 5.f,
		bLowTime ? KWUI::Red : Cyan, bLowTime ? Hex(TEXT("FF6B70")) : Gold);

	if (BrandMark)
	{
		D.L = BaseL + 2;
		D.Image(BrandBrush, 24.f, 14.f, 34.f, 34.f * 515.f / 576.f);
	}
	D.L = BaseL + 2;
	D.Text(TEXT("HERO SELECTION"), 68.f, 14.f, Font(TEXT("Black"), 13.5f), White);
	D.Text(FString::Printf(TEXT("LAN ALL PICK  \u00B7  %dv%d  \u00B7  FIRST TO %d"), TeamSize, TeamSize, KillLimit),
		68.f, 36.f, Font(TEXT("Bold"), 7.6f), Cyan);

	const TCHAR* PhaseBanner = bIsSpec ? TEXT("SPECTATING CHARACTER SELECTION")
		: (bMeLocked ? TEXT("LOCKED IN  \u2014  WAITING FOR TEAMS") : TEXT("CHOOSE YOUR KACHI"));
	D.TextV(PhaseBanner, Cx, 22.f, Font(TEXT("Black"), 10.5f), bIsSpec ? Hex(TEXT("E9D5FF")) : (bMeLocked ? Emerald : Gold), EAlign::Center);
	D.TextV(FString::FromInt(FMath::CeilToInt(TimeLeft)), Cx, 58.f, Font(TEXT("Black"), 34.f, 2.f),
		bLowTime ? WithA(Hex(TEXT("FF4D52")), 0.65f + 0.35f * Pulse) : White, EAlign::Center);

	// Top-Left Host Back to Lobby button
	if (bIsHost)
	{
		HeroBackLobbyRect = FBox2f(FVector2f(24.f, 60.f), FVector2f(188.f, 90.f));
		const bool bBHov = HeroBackLobbyRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(HeroBackLobbyRect.Min.X, HeroBackLobbyRect.Min.Y, 164.f, 30.f, 5.f, 2.f, 5.f, 2.f, bBHov ? Hex(TEXT("22618A"), 0.85f) : Hex(TEXT("0A2235"), 0.9f));
		D.ChamferStroke(HeroBackLobbyRect.Min.X, HeroBackLobbyRect.Min.Y, 164.f, 30.f, 5.f, 2.f, 5.f, 2.f, bBHov ? Cyan : Hex(TEXT("22618A"), 0.7f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(TEXT("\u25C0  BACK TO LOBBY"), HeroBackLobbyRect.GetCenter().X, HeroBackLobbyRect.GetCenter().Y, Font(TEXT("Black"), 7.6f), bBHov ? White : Light, EAlign::Center);
	}

	// Top-Right Spectator pill + Host Launch Now + Leave
	int32 SpecCount = 0;
	if (GS) { for (const FKWLobbyPlayer& P : GS->LobbyPlayers) { if (P.Team == 2) ++SpecCount; } }
	D.L = BaseL + 1;
	D.Chamfer(D.Size.X - 314.f, 16.f, 164.f, 24.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("1C1030"), 0.9f));
	D.ChamferStroke(D.Size.X - 314.f, 16.f, 164.f, 24.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("A855F7"), 0.75f), 1.f);
	D.L = BaseL + 2;
	D.TextV(FString::Printf(TEXT("%d BROADCAST SPEC"), SpecCount), D.Size.X - 232.f, 28.f, Font(TEXT("Black"), 7.2f), Hex(TEXT("E9D5FF")), EAlign::Center);

	HeroLeaveRect = FBox2f(FVector2f(D.Size.X - 138.f, 16.f), FVector2f(D.Size.X - 24.f, 46.f));
	const bool bLHov = HeroLeaveRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	D.Chamfer(HeroLeaveRect.Min.X, HeroLeaveRect.Min.Y, 114.f, 30.f, 5.f, 2.f, 5.f, 2.f, bLHov ? WithA(KWUI::Red, 0.45f) : Hex(TEXT("1A1219"), 0.85f));
	D.ChamferStroke(HeroLeaveRect.Min.X, HeroLeaveRect.Min.Y, 114.f, 30.f, 5.f, 2.f, 5.f, 2.f, bLHov ? Hex(TEXT("FF5A5F")) : WithA(KWUI::Red, 0.6f), 1.1f);
	D.L = BaseL + 2;
	D.TextV(TEXT("LEAVE"), HeroLeaveRect.GetCenter().X, HeroLeaveRect.GetCenter().Y, Font(TEXT("Black"), 7.8f), White, EAlign::Center);

	if (bIsHost)
	{
		HeroForceStartRect = FBox2f(FVector2f(D.Size.X - 200.f, 58.f), FVector2f(D.Size.X - 24.f, 90.f));
		const bool bFHov = HeroForceStartRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.ChamferGradV(HeroForceStartRect.Min.X, HeroForceStartRect.Min.Y, 176.f, 32.f, 6.f, 2.f, 6.f, 2.f, bFHov ? Hex(TEXT("E71E24")) : KWUI::Red, DeepRed);
		D.ChamferStroke(HeroForceStartRect.Min.X, HeroForceStartRect.Min.Y, 176.f, 32.f, 6.f, 2.f, 6.f, 2.f, bFHov ? White : WithA(White, 0.4f), 1.2f);
		D.L = BaseL + 2;
		D.TextV(TEXT("LAUNCH NOW  \u25B6"), HeroForceStartRect.GetCenter().X, HeroForceStartRect.GetCenter().Y, Font(TEXT("Black"), 8.2f), White, EAlign::Center);
	}

	// =========================================================================
	// LEFT & RIGHT TEAM ROSTERS (Circular 3D Portraits — League Draft Layout)
	// =========================================================================
	const float SideW = 336.f;
	const float SideTop = 114.f;
	const float CardH = 88.f, CardGap = 8.f;
	for (int32 Team = 0; Team < 2; ++Team)
	{
		const float SX = Team == 0 ? 22.f : (D.Size.X - 22.f - SideW);
		const FLinearColor TC = Team == 0 ? KWUI::Red : Blue;
		D.L = BaseL + 1;
		D.RectGradH(SX, SideTop, SideW, 26.f, Team == 0 ? WithA(TC, 0.45f) : WithA(TC, 0.08f), Team == 0 ? WithA(TC, 0.08f) : WithA(TC, 0.45f));
		D.Rect(Team == 0 ? SX : (SX + SideW - 3.f), SideTop, 3.f, 26.f, TC);
		D.L = BaseL + 2;
		D.TextV(Team == 0 ? TEXT("RED TEAM") : TEXT("BLUE TEAM"), Team == 0 ? (SX + 12.f) : (SX + SideW - 12.f), SideTop + 13.f,
			Font(TEXT("Black"), 9.2f), White, Team == 0 ? EAlign::Left : EAlign::Right);

		for (int32 Slot = 0; Slot < 5; ++Slot)
		{
			const float RY = SideTop + 34.f + Slot * (CardH + CardGap);
			const bool bActiveSeat = Slot < TeamSize;
			const FKWLobbyPlayer* Occ = (GS && bActiveSeat) ? GS->FindSlotOccupant((uint8)Team, Slot) : nullptr;
			const bool bIsMe = Occ && Occ->PlayerId == MyId;
			const bool bPicking = Occ && !Occ->bLockedIn;

			D.L = BaseL + 1;
			D.ChamferGradV(SX, RY, SideW, CardH, 8.f, 3.f, 8.f, 3.f,
				bIsMe ? WithA(TC, 0.28f) : (Occ ? Hex(TEXT("0A2236"), 0.90f) : Hex(TEXT("061420"), bActiveSeat ? 0.72f : 0.42f)),
				Hex(TEXT("05111B"), 0.90f));
			const FLinearColor RimC = bIsMe ? (bPicking ? WithA(Gold, 0.65f + 0.35f * Pulse) : Emerald)
				: (Occ ? (Occ->bLockedIn ? WithA(TC, 0.9f) : WithA(Gold, 0.5f + 0.3f * Pulse)) : Hex(TEXT("1C3346"), 0.55f));
			D.ChamferStroke(SX, RY, SideW, CardH, 8.f, 3.f, 8.f, 3.f, RimC, bIsMe ? 1.8f : 1.1f);
			if (bIsMe)
			{
				D.Rect(Team == 0 ? SX : (SX + SideW - 4.f), RY + 8.f, 4.f, CardH - 16.f, bPicking ? Gold : Emerald);
			}

			// Circular Portrait position (left for Red team, right for Blue team — matching Image 1!)
			const FVector2f PCent(Team == 0 ? (SX + 46.f) : (SX + SideW - 46.f), RY + CardH * 0.5f);
			const float PR = 32.f;
			D.Disc(PCent, PR + 3.f, bActiveSeat ? (Occ ? (Occ->bLockedIn ? Emerald : (bPicking ? WithA(Gold, 0.7f + 0.3f * Pulse) : TC)) : Hex(TEXT("22618A"), 0.6f)) : Hex(TEXT("1A2A36"), 0.5f));
			D.Disc(PCent, PR, Hex(TEXT("061420")));

			if (Occ)
			{
				const FKWHeroClassDef HDef = UKWHeroData::GetClassDef(Occ->SelectedClass);
				const FLinearColor AC = UKWHeroData::GetAttrColor(HDef.Classification);
				if (const FSlateBrush* PB = GetPortraitBrushForClass(HDef.Id))
				{
					D.L = BaseL + 2;
					const FLinearColor Tint = Occ->bLockedIn ? FLinearColor::White : FLinearColor(0.86f, 0.90f, 1.f, 0.92f);
					D.TexCircle(*PB, PCent, PR - 1.f, GetPortraitUV(HDef.Id), Tint);
				}
				const float TextX = Team == 0 ? (SX + 90.f) : (SX + SideW - 90.f);
				const EAlign Al = Team == 0 ? EAlign::Left : EAlign::Right;
				D.L = BaseL + 3;
				D.Text(Occ->bLockedIn ? TEXT("LOCKED IN  \u2713") : TEXT("PICKING..."),
					TextX, RY + 10.f, Font(TEXT("Black"), 7.6f), Occ->bLockedIn ? Emerald : Gold, Al);
				D.Text(FString::Printf(TEXT("%s  \u00B7  %s"), *HDef.DisplayName.ToString().ToUpper(), *UKWHeroData::GetAttrShort(HDef.Classification)),
					TextX, RY + 28.f, Font(TEXT("Black"), 9.8f), White, Al);
				D.Text(Occ->PlayerName + (bIsMe ? TEXT("  [YOU]") : TEXT("")),
					TextX, RY + 52.f, Font(TEXT("Bold"), 8.0f), bIsMe ? Cyan : AC, Al);
			}
			else
			{
				const float TextX = Team == 0 ? (SX + 90.f) : (SX + SideW - 90.f);
				const EAlign Al = Team == 0 ? EAlign::Left : EAlign::Right;
				D.L = BaseL + 2;
				D.TextV(bActiveSeat ? TEXT("AI") : TEXT("-"), PCent.X, PCent.Y, Font(TEXT("Black"), 11.f), Hex(TEXT("5C768A")), EAlign::Center);
				D.Text(bActiveSeat ? ((GS && GS->bFillWithBots) ? TEXT("AI BOT AUTO-DRAFT") : TEXT("EMPTY SEAT")) : TEXT("INACTIVE SLOT"),
					TextX, RY + 24.f, Font(TEXT("Bold"), 8.6f), Hex(TEXT("5C768A")), Al);
				if (bActiveSeat && GS && GS->bFillWithBots)
				{
					D.Text(TEXT("Balanced Role Assigned on Start"), TextX, RY + 44.f, Font(TEXT("Medium"), 7.2f), Hex(TEXT("446075")), Al);
				}
			}
		}
	}

	// Bottom-Left: Live Draft Chat (exact League draft chat placement!)
	static const TArray<FKWLobbyChatMessage> EmptyChat;
	DrawLobbyChatBox(D, GS ? GS->LobbyChat : EmptyChat, LobbyChatInput, bLobbyChatFocused,
		22.f, 646.f, SideW, D.Size.Y - 668.f, BaseL, MouseRef, Now(), LobbyChatInputRect, LobbyChatSendRect, TEXT("LOBBY CHAT"));

	// Bottom-Right: Match Info & Broadcast Spectators Panel
	{
		const float RX = D.Size.X - 22.f - SideW, RY = 646.f, RH = D.Size.Y - 668.f;
		D.L = BaseL + 1;
		D.Chamfer(RX, RY, SideW, RH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("061522"), 0.90f));
		D.ChamferStroke(RX, RY, SideW, RH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("22618A"), 0.72f), 1.1f);
		D.Rect(RX + 10.f, RY, 92.f, 2.f, Hex(TEXT("A855F7")));
		D.L = BaseL + 2;
		D.Text(TEXT("MATCH & BROADCAST"), RX + 14.f, RY + 12.f, Font(TEXT("Black"), 8.4f), Hex(TEXT("D8B4FE")));
		D.Text(FString::Printf(TEXT("%dv%d  \u00B7  CLASSIC KILL RACE"), TeamSize, TeamSize), RX + 14.f, RY + 36.f, Font(TEXT("Black"), 10.5f), White);
		D.Text(FString::Printf(TEXT("First to %d Kills  \u00B7  %s"), KillLimit, (GS && GS->bFillWithBots) ? TEXT("AI Bot Fill ON") : TEXT("Humans Only")),
			RX + 14.f, RY + 58.f, Font(TEXT("Medium"), 7.8f), Hex(TEXT("9AD7FF")));
		D.L = BaseL + 1;
		D.Rect(RX + 14.f, RY + 84.f, SideW - 28.f, 1.f, Hex(TEXT("22618A"), 0.45f));
		D.L = BaseL + 2;
		D.Text(FString::Printf(TEXT("BROADCAST SPECTATORS (%d)"), SpecCount), RX + 14.f, RY + 96.f, Font(TEXT("Black"), 8.0f), Hex(TEXT("C084FC")));
		float Sy = RY + 122.f;
		int32 ShownSpec = 0;
		if (GS)
		{
			for (const FKWLobbyPlayer& P : GS->LobbyPlayers)
			{
				if (P.Team != 2) continue;
				D.L = BaseL + 1;
				D.Chamfer(RX + 14.f, Sy, SideW - 28.f, 34.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("18102C"), 0.88f));
				D.ChamferStroke(RX + 14.f, Sy, SideW - 28.f, 34.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("A855F7"), 0.6f), 1.f);
				D.L = BaseL + 2;
				D.TextV(FString::Printf(TEXT("CH %d   %s"), P.SlotIndex + 1, *P.PlayerName), RX + 24.f, Sy + 17.f, Font(TEXT("Bold"), 8.4f), White);
				D.TextV(TEXT("LIVE"), RX + SideW - 24.f, Sy + 17.f, Font(TEXT("Black"), 7.0f), Hex(TEXT("E879F9")), EAlign::Right);
				Sy += 40.f;
				++ShownSpec;
			}
		}
		if (ShownSpec == 0)
		{
			D.Text(TEXT("No broadcast spectators seated."), RX + 14.f, Sy + 6.f, Font(TEXT("Medium"), 7.8f), Hex(TEXT("5C768A")));
			D.Text(TEXT("Spectators can also join live mid-match!"), RX + 14.f, Sy + 26.f, Font(TEXT("Medium"), 7.4f), Hex(TEXT("446075")));
		}
		D.Text(TEXT("LAN ACTIVE  \u00B7  ONLINE READY ARCHITECTURE"), RX + 14.f, RY + RH - 24.f, Font(TEXT("Bold"), 7.0f), Hex(TEXT("5C768A")));
	}

	// =========================================================================
	// CENTER STAGE: COMPASS RING + FILTER/SEARCH + 2x5 KACHI GRID + PREVIEW + LOCK IN
	// =========================================================================
	const float CenterX = 414.f, CenterW = D.Size.X - 828.f; // 1092 px centered

	// Subtle decorative League-inspired esports concentric compass ring behind the hero grid!
	{
		const FVector2f RingC(Cx, 404.f);
		D.L = BaseL;
		D.Ring(RingC, 316.f, 318.f, WithA(Gold, 0.16f));
		D.Ring(RingC, 286.f, 287.5f, WithA(Cyan, 0.14f));
		for (int32 T = 0; T < 72; ++T)
		{
			const float A = T * (2.f * PI / 72.f);
			const float R0 = (T % 6 == 0) ? 286.f : 298.f;
			const float R1 = 316.f;
			D.Line(RingC + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R0,
				RingC + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R1,
				WithA((T % 6 == 0) ? Gold : Cyan, (T % 6 == 0) ? 0.22f : 0.10f), (T % 6 == 0) ? 1.4f : 0.9f);
		}
	}

	// Filter Pills (ALL | STRENGTH | AGILITY | INTELLIGENCE) + Search Box
	const TArray<FKWHeroClassDef>& AllClasses = UKWHeroData::GetClasses();
	int32 CountStr = 0, CountAgi = 0, CountInt = 0;
	for (const FKWHeroClassDef& C : AllClasses)
	{
		if (C.Classification == EKWHeroAttr::Strength) ++CountStr;
		else if (C.Classification == EKWHeroAttr::Agility) ++CountAgi;
		else if (C.Classification == EKWHeroAttr::Intelligence) ++CountInt;
	}
	const FString FilterLbls[4] = {
		FString::Printf(TEXT("ALL (%d)"), AllClasses.Num()),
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
	const float BarTop = 120.f, FilterH = 34.f;
	float Fx = CenterX;
	const FSlateFontInfo FilterF = Font(TEXT("Black"), 8.2f);
	for (int32 I = 0; I < 4; ++I)
	{
		const float FW = D.Measure(FilterLbls[I], FilterF).X + 26.f;
		HeroFilterRects[I] = FBox2f(FVector2f(Fx, BarTop), FVector2f(Fx + FW, BarTop + FilterH));
		const bool bAct = HeroSelectFilter == I;
		const bool bHov = HeroFilterRects[I].IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(Fx, BarTop, FW, FilterH, 6.f, 2.f, 6.f, 2.f,
			bAct ? WithA(FilterCols[I], 0.28f) : (bHov ? Hex(TEXT("1C4666"), 0.8f) : Hex(TEXT("081B2B"), 0.9f)));
		D.ChamferStroke(Fx, BarTop, FW, FilterH, 6.f, 2.f, 6.f, 2.f,
			bAct ? FilterCols[I] : (bHov ? Light : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.6f : 1.f);
		D.L = BaseL + 2;
		D.TextV(FilterLbls[I], Fx + FW * 0.5f, BarTop + FilterH * 0.5f, FilterF, bAct ? White : (bHov ? Light : FilterCols[I]), EAlign::Center);
		Fx += FW + 8.f;
	}

	// Search Hero input box on right
	const float SearchW = 244.f;
	HeroSearchRect = FBox2f(FVector2f(CenterX + CenterW - SearchW, BarTop), FVector2f(CenterX + CenterW, BarTop + FilterH));
	D.L = BaseL + 1;
	D.Chamfer(HeroSearchRect.Min.X, HeroSearchRect.Min.Y, SearchW, FilterH, 6.f, 2.f, 6.f, 2.f,
		bHeroSearchFocused ? Hex(TEXT("0B2840"), 0.96f) : Hex(TEXT("05121D"), 0.92f));
	D.ChamferStroke(HeroSearchRect.Min.X, HeroSearchRect.Min.Y, SearchW, FilterH, 6.f, 2.f, 6.f, 2.f,
		bHeroSearchFocused ? Cyan : Hex(TEXT("22618A"), 0.72f), bHeroSearchFocused ? 1.5f : 1.f);
	if (!HeroSearchInput.IsEmpty())
	{
		HeroSearchClearRect = FBox2f(FVector2f(HeroSearchRect.Max.X - 28.f, BarTop + 4.f), FVector2f(HeroSearchRect.Max.X - 4.f, BarTop + FilterH - 4.f));
		D.Chamfer(HeroSearchClearRect.Min.X, HeroSearchClearRect.Min.Y, 24.f, 26.f, 4.f, 2.f, 4.f, 2.f, Hex(TEXT("1C3346"), 0.9f));
	}
	D.L = BaseL + 2;
	const bool bSCaret = bHeroSearchFocused && FMath::Fmod((float)Now() * 2.2f, 2.f) < 1.f;
	const FString SDisp = (HeroSearchInput.IsEmpty() && !bHeroSearchFocused) ? TEXT("Search Kachi...") : (HeroSearchInput + (bSCaret ? TEXT("|") : TEXT("")));
	D.TextV(SDisp, HeroSearchRect.Min.X + 12.f, BarTop + FilterH * 0.5f, Font(TEXT("Bold"), 8.4f),
		(HeroSearchInput.IsEmpty() && !bHeroSearchFocused) ? Hex(TEXT("5C768A")) : White);
	if (!HeroSearchInput.IsEmpty())
	{
		D.TextV(TEXT("\u00D7"), HeroSearchClearRect.GetCenter().X, HeroSearchClearRect.GetCenter().Y, Font(TEXT("Black"), 10.f), Light, EAlign::Center);
	}

	// ---- 2x5 KACHI HERO PORTRAIT GRID ----
	const float GridTop = 172.f;
	const float TileGapX = 18.f, TileGapY = 18.f;
	const float TileW = (CenterW - TileGapX * 4.f) / 5.f;
	const float TileH = 216.f;
	const FString SearchLow = HeroSearchInput.TrimStartAndEnd().ToLower();
	const int32 GridCount = FMath::Min(10, AllClasses.Num());
	for (int32 I = 0; I < GridCount; ++I)
	{
		const FKWHeroClassDef& C = AllClasses[I];
		const int32 Col = I % 5;
		const int32 Row = I / 5;
		const float TX = CenterX + Col * (TileW + TileGapX);
		const float TY = GridTop + Row * (TileH + TileGapY);
		const FBox2f TileR(FVector2f(TX, TY), FVector2f(TX + TileW, TY + TileH));
		HeroGridRects.Add(TileR);
		HeroGridIds.Add(C.Id);

		const bool bFilterMatch = (HeroSelectFilter == 0)
			|| (HeroSelectFilter == 1 && C.Classification == EKWHeroAttr::Strength)
			|| (HeroSelectFilter == 2 && C.Classification == EKWHeroAttr::Agility)
			|| (HeroSelectFilter == 3 && C.Classification == EKWHeroAttr::Intelligence);
		const bool bSearchMatch = SearchLow.IsEmpty()
			|| C.DisplayName.ToString().ToLower().Contains(SearchLow)
			|| C.Role.ToString().ToLower().Contains(SearchLow)
			|| UKWHeroData::GetAttrFullName(C.Classification).ToLower().Contains(SearchLow);
		const bool bMatch = bFilterMatch && bSearchMatch;
		const bool bTakenByAlly = GS && MyEntry && MyEntry->Team <= KWTeam::Blue && GS->IsClassLockedOnTeam(MyEntry->Team, C.Id, MyId);
		const bool bSel = C.Id == Sel.Id;
		const bool bHov = TileR.IsInside(MouseRef) && !bTakenByAlly;
		const float Dim = (bMatch && !bTakenByAlly) ? 1.f : 0.28f;
		const FLinearColor AttrCol = UKWHeroData::GetAttrColor(C.Classification);

		D.L = BaseL + 1;
		D.ChamferGradV(TX, TY, TileW, TileH, 10.f, 4.f, 10.f, 4.f,
			bSel ? Lerp(C.Color, Navy, 0.32f) : (bHov ? Hex(TEXT("1C4A6B"), 0.92f) : Hex(TEXT("0A2033"), 0.92f * Dim)),
			Hex(TEXT("05121D"), 0.96f));

		if (const FSlateBrush* PB = GetPortraitBrushForClass(C.Id))
		{
			D.L = BaseL + 2;
			const float TintV = bTakenByAlly ? 0.28f : ((bSel || bHov) ? 1.f : (0.88f * Dim));
			D.TexChamfer(*PB, TX + 6.f, TY + 6.f, TileW - 12.f, TileH - 56.f, 7.f, GetPortraitUV(C.Id),
				FLinearColor(TintV, TintV, TintV, 1.f));
		}

		// Top-left STR/AGI/INT micro-badge + outer border (layered cleanly above portrait)
		D.L = BaseL + 3;
		D.Chamfer(TX + 6.f, TY + 6.f, 38.f, 17.f, 4.f, 0.f, 4.f, 0.f, WithA(AttrCol, (bMatch && !bTakenByAlly) ? 0.96f : 0.42f));
		D.Rect(TX + 6.f, TY + TileH - 48.f, TileW - 12.f, 2.5f, WithA(bSel ? Gold : AttrCol, Dim));
		D.ChamferStroke(TX, TY, TileW, TileH, 10.f, 4.f, 10.f, 4.f,
			bSel ? Gold : (bHov ? Cyan : (bMatch ? WithA(AttrCol, 0.72f) : Hex(TEXT("1E3A52"), 0.4f))),
			bSel ? 2.4f : (bHov ? 1.8f : 1.1f));
		if (bTakenByAlly)
		{
			D.Chamfer(TX + 20.f, TY + 72.f, TileW - 40.f, 26.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("4A0E12"), 0.92f));
			D.ChamferStroke(TX + 20.f, TY + 72.f, TileW - 40.f, 26.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("FF5A5F")), 1.2f);
		}

		D.L = BaseL + 4;
		D.TextV(UKWHeroData::GetAttrShort(C.Classification), TX + 25.f, TY + 14.5f, Font(TEXT("Black"), 7.0f), Ink, EAlign::Center);
		D.TextV(ShortLobbyHeroName(C), TX + TileW * 0.5f, TY + TileH - 33.f, Font(TEXT("Black"), 10.0f),
			bSel ? Gold : (bHov ? White : WithA(Light, Dim)), EAlign::Center);
		D.TextV(C.Role.ToString(), TX + TileW * 0.5f, TY + TileH - 14.f, Font(TEXT("Medium"), 7.2f),
			WithA(Hex(TEXT("8FB3CC")), Dim), EAlign::Center);
		if (bTakenByAlly)
		{
			D.TextV(TEXT("LOCKED BY ALLY"), TX + TileW * 0.5f, TY + 85.f, Font(TEXT("Black"), 7.2f), Hex(TEXT("FFC9CB")), EAlign::Center);
		}
	}

	// ---- SELECTED HERO LOADOUT & COMBAT PREVIEW STRIP ----
	const float PrevY = 644.f, PrevH = 196.f;
	const FLinearColor SelAttrCol = UKWHeroData::GetAttrColor(Sel.Classification);
	D.L = BaseL + 1;
	DrawPanel(D, CenterX, PrevY, CenterW, PrevH, 14.f, Sel.Color, true);
	D.Rect(CenterX, PrevY + 14.f, 4.f, PrevH - 28.f, Sel.Color);

	const float PortS = 152.f, PortX = CenterX + 20.f, PortY = PrevY + 22.f;
	D.ChamferGradV(PortX, PortY, PortS, PortS, 10.f, 10.f, 10.f, 10.f, Lerp(Sel.Color, Navy, 0.35f), Hex(TEXT("061420")));
	if (const FSlateBrush* PB = GetPortraitBrushForClass(Sel.Id))
	{
		D.L = BaseL + 2;
		D.TexChamfer(*PB, PortX, PortY, PortS, PortS, 10.f, GetPortraitUV(Sel.Id), FLinearColor::White);
	}
	D.L = BaseL + 3;
	D.ChamferStroke(PortX, PortY, PortS, PortS, 10.f, 10.f, 10.f, 10.f, Sel.Color, 2.2f);
	D.Chamfer(PortX + 6.f, PortY + PortS - 26.f, 54.f, 20.f, 4.f, 4.f, 4.f, 4.f, SelAttrCol);
	D.L = BaseL + 4;
	D.TextV(UKWHeroData::GetAttrShort(Sel.Classification), PortX + 33.f, PortY + PortS - 16.f, Font(TEXT("Black"), 8.2f), Ink, EAlign::Center);

	const float InfoX = PortX + PortS + 20.f;
	const FString AttrFull = UKWHeroData::GetAttrFullName(Sel.Classification);
	const float AttrW = D.Measure(AttrFull, Font(TEXT("Black"), 7.6f)).X + 18.f;
	D.L = BaseL + 1;
	D.Chamfer(InfoX, PrevY + 16.f, AttrW, 20.f, 4.f, 2.f, 4.f, 2.f, WithA(SelAttrCol, 0.25f));
	D.ChamferStroke(InfoX, PrevY + 16.f, AttrW, 20.f, 4.f, 2.f, 4.f, 2.f, SelAttrCol, 1.2f);
	D.L = BaseL + 2;
	D.TextV(AttrFull, InfoX + AttrW * 0.5f, PrevY + 26.f, Font(TEXT("Black"), 7.6f), SelAttrCol, EAlign::Center);
	D.TextV(FString::Printf(TEXT("%s   \u00B7   %s"), *Sel.Role.ToString().ToUpper(), bRanged ? TEXT("RANGED") : TEXT("MELEE")),
		InfoX + AttrW + 12.f, PrevY + 26.f, Font(TEXT("Bold"), 8.0f), Cyan);
	D.Text(Sel.DisplayName.ToString().ToUpper(), InfoX, PrevY + 40.f, Font(TEXT("Black"), 18.5f), White);
	D.Text(FString::Printf(TEXT("WEAPON: %s   \u00B7   ARMOR: %s"), *WeaponName, *ArmorName),
		InfoX, PrevY + 74.f, Font(TEXT("Medium"), 7.8f), Hex(TEXT("B7D9F0")));

	// Skills Q W E D R F
	static const TCHAR* KeyLabels[6] = { TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("D"), TEXT("R"), TEXT("F") };
	FString HoveredSkill;
	const float SkW = 72.f, SkH = 26.f, SkGap = 7.f;
	for (int32 I = 0; I < 6; ++I)
	{
		const float SX = InfoX + I * (SkW + SkGap);
		const float SY = PrevY + 98.f;
		const FBox2f SR(FVector2f(SX, SY), FVector2f(SX + SkW, SY + SkH));
		const bool bSH = SR.IsInside(MouseRef);
		const FLinearColor SC = SelSkills.IsValidIndex(I) ? SelSkills[I].VfxColor : Cyan;
		if (bSH && SelSkills.IsValidIndex(I))
		{
			HoveredSkill = FString::Printf(TEXT("[%s] %s"), KeyLabels[I], *SelSkills[I].DisplayName.ToString());
		}
		D.L = BaseL + 1;
		D.Chamfer(SX, SY, SkW, SkH, 5.f, 2.f, 5.f, 2.f, bSH ? WithA(SC, 0.35f) : Hex(TEXT("0A2438"), 0.9f));
		D.ChamferStroke(SX, SY, SkW, SkH, 5.f, 2.f, 5.f, 2.f, bSH ? White : WithA(SC, 0.78f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(KeyLabels[I], SX + SkW * 0.5f, SY + SkH * 0.5f, Font(TEXT("Black"), 8.6f), White, EAlign::Center);
	}
	D.L = BaseL + 2;
	D.Text(FString::Printf(TEXT("STR %.0f (+%.1f)     AGI %.0f (+%.1f)     INT %.0f (+%.1f)"),
		Sel.Str, Sel.StrGain, Sel.Agi, Sel.AgiGain, Sel.Int, Sel.IntGain),
		InfoX, PrevY + 136.f, Font(TEXT("Bold"), 8.4f), Light);
	D.Text(!HoveredSkill.IsEmpty() ? HoveredSkill : UKWHeroData::GetAttrBonusSummary(Sel.Classification),
		InfoX, PrevY + 158.f, Font(TEXT("Bold"), 7.8f), !HoveredSkill.IsEmpty() ? Gold : WithA(SelAttrCol, 0.95f));

	// Right column of preview strip: Combat Profile Bars
	const float StatX = CenterX + CenterW - 310.f, StatW = 286.f;
	D.L = BaseL + 2;
	D.Text(TEXT("COMBAT PROFILE"), StatX, PrevY + 18.f, Font(TEXT("Black"), 7.8f), Hex(TEXT("8FB3CC")));
	struct FStatRow { const TCHAR* Label; float Val; float MaxVal; FString Text; FLinearColor Col; };
	const FStatRow Stats[4] = {
		{ TEXT("HP"), Sel.BaseHP, 2000.f, FString::Printf(TEXT("%.0f"), Sel.BaseHP), HpGreen },
		{ TEXT("ATK"), Sel.BaseATK, 110.f, FString::Printf(TEXT("%.0f"), Sel.BaseATK), Hex(TEXT("FF6B70")) },
		{ TEXT("ARM"), Sel.BaseArmor, 20.f, FString::Printf(TEXT("%.0f"), Sel.BaseArmor), Gold },
		{ TEXT("SPD"), Sel.MoveSpeed, 7.5f, FString::Printf(TEXT("%.1f"), Sel.MoveSpeed), Cyan }
	};
	for (int32 I = 0; I < 4; ++I)
	{
		const float SY = PrevY + 42.f + I * 35.f;
		D.L = BaseL + 2;
		D.Text(Stats[I].Label, StatX, SY, Font(TEXT("Bold"), 7.8f), Silver);
		D.Text(Stats[I].Text, StatX + StatW, SY, Font(TEXT("Black"), 8.4f), White, EAlign::Right);
		D.L = BaseL + 1;
		D.Bar(StatX, SY + 16.f, StatW, 8.f, FMath::Clamp(Stats[I].Val / Stats[I].MaxVal, 0.05f, 1.f),
			Stats[I].Col, WithA(Stats[I].Col, 0.7f), Hex(TEXT("071826"), 0.92f), 2.f);
	}

	// ---- PRIMARY CENTER BOTTOM CTA: LOCK IN ----
	const float LockW = 376.f, LockH = 60.f, LockY = 868.f;
	HeroLockInRect = FBox2f(FVector2f(Cx - LockW * 0.5f, LockY), FVector2f(Cx + LockW * 0.5f, LockY + LockH));
	const bool bSelTaken = GS && MyEntry && MyEntry->Team <= KWTeam::Blue && GS->IsClassLockedOnTeam(MyEntry->Team, Sel.Id, MyId);
	const bool bCanLock = !bIsSpec && !bMeLocked && !bSelTaken;
	const bool bLockHov = bCanLock && HeroLockInRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	if (bIsSpec)
	{
		D.ChamferGradV(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f, Hex(TEXT("3B0764"), 0.92f), Hex(TEXT("1C1030"), 0.95f));
		D.ChamferStroke(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f, Hex(TEXT("C084FC")), 1.6f);
	}
	else if (bMeLocked)
	{
		D.ChamferGradV(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f, Hex(TEXT("15803D"), 0.95f), Hex(TEXT("0A3620"), 0.95f));
		D.ChamferStroke(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f, Emerald, 2.0f);
	}
	else if (bSelTaken)
	{
		D.Chamfer(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f, Hex(TEXT("1C2833"), 0.9f));
		D.ChamferStroke(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f, Hex(TEXT("5C768A")), 1.2f);
	}
	else
	{
		D.Chamfer(HeroLockInRect.Min.X + 2.f, LockY + 4.f, LockW, LockH, 12.f, 4.f, 12.f, 4.f, WithA(Cyan, bLockHov ? 0.45f : 0.25f));
		D.ChamferGradV(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f,
			bLockHov ? Cyan : Hex(TEXT("1D8FE1")), bLockHov ? Hex(TEXT("1D8FE1")) : Hex(TEXT("0D4E82")));
		D.ChamferStroke(HeroLockInRect.Min.X, LockY, LockW, LockH, 12.f, 4.f, 12.f, 4.f, bLockHov ? White : Gold, 2.0f);
	}
	D.L = BaseL + 2;
	const FString LockTxt = bIsSpec ? TEXT("SPECTATING HERO SELECT")
		: (bMeLocked ? FString::Printf(TEXT("LOCKED IN  \u2713   %s"), *Sel.DisplayName.ToString().ToUpper())
			: (bSelTaken ? TEXT("HERO ALREADY TAKEN BY ALLY")
				: FString::Printf(TEXT("LOCK IN   \u2014   %s"), *Sel.DisplayName.ToString().ToUpper())));
	D.TextV(LockTxt, Cx, LockY + LockH * 0.5f, Font(TEXT("Black"), 12.2f), bSelTaken ? Silver : White, EAlign::Center);
	D.TextV(bIsSpec ? TEXT("Match launches automatically when all players lock in")
		: TEXT("Click any Kachi to preview  \u00B7  Double-click or press LOCK IN to confirm"),
		Cx, LockY + LockH + 18.f, Font(TEXT("Medium"), 7.8f), Hex(TEXT("8FB3CC")), EAlign::Center);

	D.L = BaseL;
}

bool AKWHUD::HandleHeroSelectMouseDown(FVector2f P, const FKey& Button)
{
	if (Button != EKeys::LeftMouseButton)
	{
		return true;
	}
	AKWPlayerController* KWPC = GetKWController();
	AKWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKWGameMode>() : nullptr;
	const AKWGameState* GS = GetKWGameState();
	const bool bIsHost = GM != nullptr;

	// Focus management for Chat vs Search
	if (LobbyChatInputRect.IsInside(P))
	{
		bLobbyChatFocused = true;
		bHeroSearchFocused = false;
		return true;
	}
	if (!HeroSearchInput.IsEmpty() && HeroSearchClearRect.IsInside(P))
	{
		HeroSearchInput.Reset();
		bHeroSearchFocused = false;
		return true;
	}
	if (HeroSearchRect.IsInside(P))
	{
		bHeroSearchFocused = true;
		bLobbyChatFocused = false;
		return true;
	}
	bLobbyChatFocused = false;
	bHeroSearchFocused = false;

	if (LobbyChatSendRect.IsInside(P))
	{
		if (KWPC && !LobbyChatInput.TrimStartAndEnd().IsEmpty())
		{
			KWPC->RequestLobbySendChat(LobbyChatInput);
			LobbyChatInput.Reset();
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("lobby_chat")); }
		}
		return true;
	}
	if (HeroLeaveRect.IsInside(P))
	{
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
		bHeroSelectForced = false;
		if (GM) { GM->ReturnToMainMenu(); }
		else if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(this)) { Lan->ReturnToLocalMainMenu(this, MenuSelectedClass, MenuKillLimit, MenuTeamSize); }
		return true;
	}
	if (bIsHost && KWPC && HeroBackLobbyRect.IsInside(P))
	{
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
		bHeroSelectForced = false;
		KWPC->RequestHeroSelectBackToLobby();
		return true;
	}
	if (bIsHost && KWPC && HeroForceStartRect.IsInside(P))
	{
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("hero_lock_in")); }
		bHeroSelectForced = false;
		KWPC->RequestHeroSelectForceStart();
		return true;
	}
	for (int32 I = 0; I < 4; ++I)
	{
		if (HeroFilterRects[I].IsInside(P))
		{
			HeroSelectFilter = I;
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
			return true;
		}
	}
	for (int32 I = 0; I < HeroGridRects.Num(); ++I)
	{
		if (HeroGridRects[I].IsInside(P) && HeroGridIds.IsValidIndex(I))
		{
			const FName ClickedId = HeroGridIds[I];
			HeroSelectPreviewClass = ClickedId;
			UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this);
			if (KWPC)
			{
				const double T = Now();
				const bool bDouble = (ClickedId == LastHeroClickId) && (T - LastHeroClickTime < 0.40);
				LastHeroClickId = ClickedId;
				LastHeroClickTime = T;
				KWPC->RequestHeroSelectHover(ClickedId);
				if (bDouble)
				{
					KWPC->RequestHeroSelectLockIn(ClickedId);
					if (Audio)
					{
						Audio->PlayUiSfx(TEXT("hero_lock_in"));
						Audio->PlayHeroVoice(ClickedId, TEXT("ult"), true, true);
					}
				}
				else if (Audio)
				{
					Audio->PlayUiSfx(TEXT("ui_click"));
					Audio->PlayHeroVoice(ClickedId, TEXT("select"), true, true);
				}
			}
			else if (Audio)
			{
				Audio->PlayUiSfx(TEXT("ui_click"));
				Audio->PlayHeroVoice(ClickedId, TEXT("select"), true, true);
			}
			return true;
		}
	}
	if (HeroLockInRect.IsInside(P) && KWPC)
	{
		const FKWLobbyPlayer* MyEntry = GS ? GS->FindLobbyPlayer(KWPC->LobbyPlayerId) : nullptr;
		const FName LockId = !HeroSelectPreviewClass.IsNone() ? HeroSelectPreviewClass : (MyEntry ? MyEntry->SelectedClass : MenuSelectedClass);
		KWPC->RequestHeroSelectLockIn(LockId);
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this))
		{
			Audio->PlayUiSfx(TEXT("hero_lock_in"));
			Audio->PlayHeroVoice(LockId, TEXT("ult"), true, true);
		}
		return true;
	}
	return true;
}
