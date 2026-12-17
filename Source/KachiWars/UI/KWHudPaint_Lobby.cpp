// Kachi Wars HUD — Multiplayer Pre-Match Room Lobby (Dota 2 Custom Lobby inspired: Red vs Blue seats,
// Balanced Shuffle, 4 Broadcast/Spectator Channels, Live Chat, Online-Ready banner) and Character Selection
// Draft UI (League of Legends inspired: Dual Team Circular Rosters, Concentric Compass Ring, 10-Kachi Grid
// with STR/AGI/INT Filter & Search, Countdown Timer, Selected Hero Preview, Lock-In & Draft Chat).
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "Moba/KWOnlineSubsystem.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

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
// 1. SIMPLIFIED MATCH ROOM LOBBY (Clean 1-Screen Team Setup, AI BOTS ON/OFF + Per-Slot AI, Collapsed Advanced Options)
// =====================================================================================================================

void AKWHUD::PaintRoomLobby(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const AKWGameState* GS = GetKWGameState();
	const AKWPlayerController* KWPC = GetKWController();
	const int32 MyId = KWPC ? KWPC->LobbyPlayerId : 0;
	const FKWLobbyPlayer* MyEntry = GS ? GS->FindLobbyPlayer(MyId) : nullptr;
	const bool bIsOnline = GS && GS->GetSessionTransport() == EKWSessionTransport::Online;
	const bool bHasLocalAuth = GetWorld() && GetWorld()->GetAuthGameMode<AKWGameMode>() != nullptr;
	const bool bIsHost = bHasLocalAuth || (MyEntry && MyEntry->bIsHost);
	const int32 TeamSize = GS ? FMath::Clamp(GS->TeamSize, 1, 5) : FMath::Clamp(MenuTeamSize, 1, 5);
	const int32 KillLimit = GS ? FMath::Max(1, GS->GetKillLimit()) : MenuKillLimit;
	const bool bFillBots = GS ? GS->bFillWithBots : MenuFillBots;
	const UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this);
	FString HostAddr = (GS && !GS->LanHostAddress.IsEmpty()) ? GS->LanHostAddress : FString();
	if (HostAddr.IsEmpty() && bIsOnline && Online)
	{
		HostAddr = !Online->GetActiveEndpoint().IsEmpty() ? Online->GetActiveEndpoint() : Online->GetServerApiUrl();
	}
	if (HostAddr.IsEmpty())
	{
		HostAddr = UKWLanSubsystem::Get(this)
			? FString::Printf(TEXT("%s:%d"), *UKWLanSubsystem::Get(this)->GetLocalIPv4(), UKWLanSubsystem::GamePort)
			: TEXT("127.0.0.1:7777");
	}
	const FString RoomIdPart = (bIsOnline && Online && !Online->GetActiveRoomId().IsEmpty())
		? FString::Printf(TEXT("  \u00B7  #%s"), *Online->GetActiveRoomId().Left(8))
		: FString();
	int32 LivePingMs = 0;
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const APlayerState* PS = PC->PlayerState)
		{
			LivePingMs = FMath::Max(0, FMath::RoundToInt(PS->GetPingInMilliseconds()));
		}
	}
	if (LivePingMs <= 0 && bIsOnline && Online)
	{
		LivePingMs = FMath::Max(0, Online->GetServerPingMs());
	}
	const float Pulse = 0.62f + 0.38f * FMath::Sin((float)Now() * 3.8f);

	// Reset hit rects
	for (int32 I = 0; I < 5; ++I)
	{
		LobbyRedSlotRects[I] = LobbyBlueSlotRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbyRedBotBtnRects[I] = LobbyBlueBotBtnRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbyRedKickRects[I] = LobbyBlueKickRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbyRedKickIds[I] = LobbyBlueKickIds[I] = 0;
		LobbyTeamSizeRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	for (int32 I = 0; I < 4; ++I)
	{
		LobbySpecSlotRects[I] = LobbySpecKickRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbySpecKickIds[I] = 0;
		LobbyKillLimitRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		LobbyMapRects[I] = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	}
	LobbyFillBotsRect = LobbyAdvancedToggleRect = LobbySpectateBtnRect = LobbyQuickStartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	LobbyShuffleRect = LobbySwapRect = LobbyReadyRect = LobbyStartSelectRect = LobbyLeaveRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

	// Backdrop dim over live 3D Coliseum
	D.L = BaseL;
	D.RectGradV(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.01f, 0.025f, 0.05f, 0.74f), FLinearColor(0.005f, 0.015f, 0.03f, 0.86f));

	// Clean Centered Glass Shell (caps vertical stretch on 16:10 MacBooks / taller browser viewports)
	const float PX = 140.f, PW = D.Size.X - 280.f;
	const float PH = FMath::Min(D.Size.Y - 84.f, 1020.f);
	const float PY = FMath::RoundToFloat((D.Size.Y - PH) * 0.5f);
	D.L = BaseL + 1;
	DrawPanel(D, PX, PY, PW, PH, 16.f, Cyan, true);
	D.Rect(PX, PY + 16.f, 4.f, PH - 32.f, KWUI::Red);
	D.Rect(PX + PW - 4.f, PY + 16.f, 4.f, PH - 32.f, Blue);

	// ---- SIMPLE TOP HEADER BAR ----
	if (BrandMark)
	{
		D.L = BaseL + 2;
		D.Image(BrandBrush, PX + 24.f, PY + 18.f, 40.f, 40.f * 515.f / 576.f);
	}
	FString EffectiveLobbyName = (GS && !GS->LobbyName.IsEmpty()) ? GS->LobbyName : FString();
	if (EffectiveLobbyName.IsEmpty() && Online)
	{
		EffectiveLobbyName = Online->HasExplicitProfileName() ? Online->GetExplicitProfileName() : Online->GetLocalPlayerName();
	}
	const FString LobbyTitleStr = !EffectiveLobbyName.IsEmpty()
		? EffectiveLobbyName.ToUpper()
		: (bIsOnline ? TEXT("ONLINE SERVER LOBBY") : TEXT("MATCH LOBBY"));
	float LobbyTitleSz = 18.5f;
	FSlateFontInfo LobbyTitleF = Font(TEXT("Black"), LobbyTitleSz);
	const float MaxLobbyTitleW = 360.f;
	while (LobbyTitleSz > 11.5f && D.Measure(LobbyTitleStr, LobbyTitleF).X > MaxLobbyTitleW)
	{
		LobbyTitleSz = FMath::Max(11.5f, LobbyTitleSz - 1.2f);
		LobbyTitleF = Font(TEXT("Black"), LobbyTitleSz);
	}
	const float LobbyTitleW = D.Measure(LobbyTitleStr, LobbyTitleF).X;
	const FSlateFontInfo TransportF = Font(TEXT("Black"), 7.8f);
	const FString PingPart = LivePingMs > 0 ? FString::Printf(TEXT("  \u00B7  %dms"), LivePingMs) : FString();
	const FString TransportStr = bIsOnline
		? FString::Printf(TEXT("ONLINE SERVER  \u00B7  %s%s%s"), *HostAddr, *RoomIdPart, *PingPart)
		: FString::Printf(TEXT("LAN  %s%s"), *HostAddr, *PingPart);
	const float PillX = FMath::Max(PX + 318.f, PX + 74.f + LobbyTitleW + 18.f);
	const float MaxPillW = FMath::Max(210.f, (PX + PW - 172.f) - PillX);
	const float PillW = FMath::Clamp(D.Measure(TransportStr, TransportF).X + 38.f, 210.f, MaxPillW);

	D.L = BaseL + 1;
	D.Chamfer(PillX, PY + 20.f, PillW, 24.f, 5.f, 2.f, 5.f, 2.f, bIsOnline ? Hex(TEXT("18102C"), 0.94f) : Hex(TEXT("072035"), 0.92f));
	D.ChamferStroke(PillX, PY + 20.f, PillW, 24.f, 5.f, 2.f, 5.f, 2.f, bIsOnline ? Hex(TEXT("A855F7"), 0.85f) : WithA(Cyan, 0.72f), 1.1f);
	D.Disc(FVector2f(PillX + 14.f, PY + 32.f), 3.6f, WithA(Emerald, Pulse));

	D.L = BaseL + 2;
	D.Text(LobbyTitleStr, PX + 74.f, PY + 14.f, LobbyTitleF, bIsOnline ? Lerp(Cyan, Hex(TEXT("D8B4FE")), 0.45f) : White);
	D.Text(FString::Printf(TEXT("%s   \u00B7   %s"),
		bIsOnline ? TEXT("ONLINE SERVER LOBBY") : TEXT("MATCH LOBBY"),
		bIsHost ? TEXT("HOST") : TEXT("PLAYER")),
		PX + 74.f, PY + 45.f, Font(TEXT("Bold"), 8.0f), bIsOnline ? Hex(TEXT("D8B4FE")) : Hex(TEXT("9AD7FF")));
	D.TextV(TransportStr, PillX + 26.f, PY + 32.f, TransportF, bIsOnline ? Hex(TEXT("E9D5FF")) : Cyan);

	// Leave Lobby button top-right
	LobbyLeaveRect = FBox2f(FVector2f(PX + PW - 156.f, PY + 20.f), FVector2f(PX + PW - 24.f, PY + 56.f));
	const bool bLeaveHov = LobbyLeaveRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	D.Chamfer(LobbyLeaveRect.Min.X, LobbyLeaveRect.Min.Y, 132.f, 36.f, 6.f, 3.f, 6.f, 3.f,
		bLeaveHov ? WithA(KWUI::Red, 0.42f) : Hex(TEXT("1A1219"), 0.85f));
	D.ChamferStroke(LobbyLeaveRect.Min.X, LobbyLeaveRect.Min.Y, 132.f, 36.f, 6.f, 3.f, 6.f, 3.f,
		bLeaveHov ? Hex(TEXT("FF5A5F")) : WithA(KWUI::Red, 0.65f), 1.2f);
	D.L = BaseL + 2;
	D.TextV(bHasLocalAuth ? TEXT("CLOSE LOBBY") : TEXT("LEAVE LOBBY"), LobbyLeaveRect.GetCenter().X, LobbyLeaveRect.GetCenter().Y, Font(TEXT("Black"), 8.4f), bLeaveHov ? White : Hex(TEXT("FFC9CB")), EAlign::Center);

	D.L = BaseL + 1;
	D.Rect(PX + 24.f, PY + 74.f, PW - 48.f, 1.5f, Hex(TEXT("22618A"), 0.55f));

	// ---- 2-ROW MATCH RULES BAR (Row 1: TEAMS | KILL GOAL | AI BOTS, Row 2: ARENA MAP PICKER) ----
	static const int32 TeamChoices[5] = { 1, 2, 3, 4, 5 };
	static const int32 KillChoices[4] = { 15, 30, 50, 100 };
	static const TCHAR* LobbyMapNames[4] = { TEXT("CLASSIC"), TEXT("3-LANE"), TEXT("SKYBRIDGE"), TEXT("TROPICAL") };
	static const TCHAR* LobbyMapShorts[4] = { TEXT("L_Arena"), TEXT("L_Arena_3Lane"), TEXT("L_Arena_Skybridge"), TEXT("L_Arena_Tropical") };
	static const TCHAR* LobbyMapFullNames[4] = { TEXT("Classic Coliseum"), TEXT("3-Lane Cyber Rift"), TEXT("Skybridge ARAM"), TEXT("Tropical Unite") };
	const FString ActiveMapShort = (GS && !GS->LobbyMapName.IsEmpty())
		? GS->LobbyMapName
		: UGameplayStatics::GetCurrentLevelName(this, true);
	int32 ActiveLobbyMapIdx = 0;
	for (int32 I = 0; I < 4; ++I)
	{
		if (ActiveMapShort.Equals(LobbyMapShorts[I], ESearchCase::IgnoreCase))
		{
			ActiveLobbyMapIdx = I;
			break;
		}
	}

	const float RuleBarY = PY + 84.f;
	const float RuleBarH = 92.f;
	D.L = BaseL + 1;
	D.Chamfer(PX + 28.f, RuleBarY, PW - 56.f, RuleBarH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("061624"), 0.88f));
	D.ChamferStroke(PX + 28.f, RuleBarY, PW - 56.f, RuleBarH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("22618A"), 0.55f), 1.f);
	D.Rect(PX + 42.f, RuleBarY + 46.f, PW - 84.f, 1.f, Hex(TEXT("22618A"), 0.36f));

	const float PillH = 28.f;
	const float PillY = RuleBarY + 10.f;
	float Sx = PX + 46.f;
	D.L = BaseL + 2;
	D.TextV(TEXT("TEAMS"), Sx, PillY + PillH * 0.5f, Font(TEXT("Black"), 8.0f), Hex(TEXT("8FB3CC")));
	Sx += 62.f;
	for (int32 I = 0; I < 5; ++I)
	{
		const float W = 50.f;
		LobbyTeamSizeRects[I] = FBox2f(FVector2f(Sx, PillY), FVector2f(Sx + W, PillY + PillH));
		const bool bAct = TeamSize == TeamChoices[I];
		const bool bHov = bIsHost && LobbyTeamSizeRects[I].IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(Sx, PillY, W, PillH, 5.f, 2.f, 5.f, 2.f,
			bAct ? WithA(Cyan, 0.30f) : (bHov ? Hex(TEXT("22618A"), 0.7f) : Hex(TEXT("0A2033"), 0.9f)));
		D.ChamferStroke(Sx, PillY, W, PillH, 5.f, 2.f, 5.f, 2.f,
			bAct ? Cyan : (bHov ? White : Hex(TEXT("22618A"), 0.55f)), bAct ? 1.5f : 1.f);
		D.L = BaseL + 2;
		D.TextV(FString::Printf(TEXT("%dv%d"), TeamChoices[I], TeamChoices[I]), Sx + W * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Black"), 8.2f), bAct ? White : Silver, EAlign::Center);
		Sx += W + 5.f;
	}

	Sx += 26.f;
	D.L = BaseL + 2;
	D.TextV(TEXT("KILL GOAL"), Sx, PillY + PillH * 0.5f, Font(TEXT("Black"), 8.0f), Hex(TEXT("8FB3CC")));
	Sx += 84.f;
	for (int32 I = 0; I < 4; ++I)
	{
		const float W = 48.f;
		LobbyKillLimitRects[I] = FBox2f(FVector2f(Sx, PillY), FVector2f(Sx + W, PillY + PillH));
		const bool bAct = KillLimit == KillChoices[I];
		const bool bHov = bIsHost && LobbyKillLimitRects[I].IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(Sx, PillY, W, PillH, 5.f, 2.f, 5.f, 2.f,
			bAct ? WithA(KWUI::Red, 0.36f) : (bHov ? Hex(TEXT("22618A"), 0.7f) : Hex(TEXT("0A2033"), 0.9f)));
		D.ChamferStroke(Sx, PillY, W, PillH, 5.f, 2.f, 5.f, 2.f,
			bAct ? Hex(TEXT("FF5A5F")) : (bHov ? White : Hex(TEXT("22618A"), 0.55f)), bAct ? 1.5f : 1.f);
		D.L = BaseL + 2;
		D.TextV(FString::FromInt(KillChoices[I]), Sx + W * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Black"), 8.2f), bAct ? White : Silver, EAlign::Center);
		Sx += W + 5.f;
	}

	// Prominent AI BOTS ON / OFF Toggle Pill on right of Row 1
	const float AiW = 248.f;
	const float AiX = PX + PW - 44.f - AiW;
	LobbyFillBotsRect = FBox2f(FVector2f(AiX, PillY), FVector2f(AiX + AiW, PillY + PillH));
	const bool bFillHov = bIsHost && LobbyFillBotsRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	D.Chamfer(AiX, PillY, AiW, PillH, 6.f, 2.f, 6.f, 2.f,
		bFillBots ? WithA(Emerald, 0.25f) : WithA(KWUI::Red, 0.28f));
	D.ChamferStroke(AiX, PillY, AiW, PillH, 6.f, 2.f, 6.f, 2.f,
		bFillHov ? White : (bFillBots ? Emerald : Hex(TEXT("FF6B70"))), 1.5f);
	D.L = BaseL + 2;
	D.TextV(bFillBots ? TEXT("AI BOTS: ON  (AUTO-FILL)") : TEXT("AI BOTS: OFF  (HUMANS ONLY)"),
		AiX + AiW * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Black"), 8.0f), bFillBots ? Emerald : Hex(TEXT("FFC9CB")), EAlign::Center);

	// Row 2: Custom Lobby ARENA MAP Selector (Classic / 3-Lane / Skybridge / Tropical)
	const float MapPillY = RuleBarY + 54.f;
	float Mx = PX + 46.f;
	D.L = BaseL + 2;
	D.TextV(TEXT("ARENA MAP"), Mx, MapPillY + PillH * 0.5f, Font(TEXT("Black"), 8.0f), Hex(TEXT("8FB3CC")));
	Mx += 96.f;
	for (int32 I = 0; I < 4; ++I)
	{
		const float MW = 122.f;
		LobbyMapRects[I] = FBox2f(FVector2f(Mx, MapPillY), FVector2f(Mx + MW, MapPillY + PillH));
		const bool bAct = ActiveLobbyMapIdx == I;
		const bool bHov = bIsHost && LobbyMapRects[I].IsInside(MouseRef);
		const FLinearColor MC = I == 3 ? Hex(TEXT("14B8A6"))
			: (I == 2 ? Cyan : (I == 1 ? Lerp(Cyan, Hex(TEXT("A855F7")), 0.48f) : Gold));
		D.L = BaseL + 1;
		D.Chamfer(Mx, MapPillY, MW, PillH, 5.f, 2.f, 5.f, 2.f,
			bAct ? WithA(MC, 0.30f) : (bHov ? Hex(TEXT("22618A"), 0.7f) : Hex(TEXT("0A2033"), 0.9f)));
		D.ChamferStroke(Mx, MapPillY, MW, PillH, 5.f, 2.f, 5.f, 2.f,
			bAct ? MC : (bHov ? White : Hex(TEXT("22618A"), 0.55f)), bAct ? 1.5f : 1.f);
		D.L = BaseL + 2;
		D.TextV(LobbyMapNames[I], Mx + MW * 0.5f, MapPillY + PillH * 0.5f, Font(TEXT("Black"), 8.0f), bAct ? White : Silver, EAlign::Center);
		Mx += MW + 8.f;
	}
	D.L = BaseL + 2;
	D.TextV(FString::Printf(TEXT("%s%s"), LobbyMapFullNames[ActiveLobbyMapIdx], bIsHost ? TEXT("  \u00B7  Click to change") : TEXT("")),
		PX + PW - 44.f, MapPillY + PillH * 0.5f, Font(TEXT("Bold"), 7.6f), Hex(TEXT("9AD7FF")), EAlign::Right);

	// ---- CLEAN 2-COLUMN TEAM ROSTERS (RED vs BLUE — ONLY ACTIVE SLOTS SHOWN!) ----
	const float ColGap = 28.f;
	const float ColW = (PW - 56.f - ColGap) * 0.5f;
	const float ColY = RuleBarY + RuleBarH + 12.f;
	const float TeamHdrH = 40.f;
	const float RowH = 54.f, RowGap = 6.f;

	for (int32 Team = 0; Team < 2; ++Team)
	{
		const float CX = PX + 28.f + Team * (ColW + ColGap);
		const FLinearColor TC = Team == 0 ? KWUI::Red : Blue;
		const FLinearColor TDark = Team == 0 ? Hex(TEXT("4A0E12"), 0.88f) : Hex(TEXT("0A2D4F"), 0.88f);

		int32 HumanCnt = 0, BotCnt = 0;
		for (int32 S = 0; S < TeamSize; ++S)
		{
			if (GS && GS->FindSlotOccupant((uint8)Team, S)) ++HumanCnt;
			else if (GS ? GS->IsSlotBotEnabled((uint8)Team, S) : bFillBots) ++BotCnt;
		}

		// Team Header
		D.L = BaseL + 1;
		D.ChamferGradV(CX, ColY, ColW, TeamHdrH, 9.f, 4.f, 4.f, 4.f, TDark, Hex(TEXT("071A29"), 0.92f));
		D.Rect(CX, ColY, 5.f, TeamHdrH, TC);
		D.ChamferStroke(CX, ColY, ColW, TeamHdrH, 9.f, 4.f, 4.f, 4.f, WithA(TC, 0.85f), 1.3f);
		D.L = BaseL + 2;
		D.TextV(Team == 0 ? TEXT("RED TEAM") : TEXT("BLUE TEAM"), CX + 18.f, ColY + TeamHdrH * 0.5f, Font(TEXT("Black"), 12.5f), White);
		const FString CountStr = BotCnt > 0
			? FString::Printf(TEXT("%d HUMAN  +  %d AI"), HumanCnt, BotCnt)
			: FString::Printf(TEXT("%d / %d PLAYERS"), HumanCnt, TeamSize);
		D.TextV(CountStr, CX + ColW - 16.f, ColY + TeamHdrH * 0.5f, Font(TEXT("Black"), 8.6f), Team == 0 ? Hex(TEXT("FFC9CB")) : Cyan, EAlign::Right);

		// Active Team Slots (1..TeamSize only — no disabled dead clutter!)
		for (int32 Slot = 0; Slot < TeamSize; ++Slot)
		{
			const float RY = ColY + TeamHdrH + 10.f + Slot * (RowH + RowGap);
			const FBox2f RowR(FVector2f(CX, RY), FVector2f(CX + ColW, RY + RowH));
			const FKWLobbyPlayer* Occ = GS ? GS->FindSlotOccupant((uint8)Team, Slot) : nullptr;
			if (Team == 0) LobbyRedSlotRects[Slot] = RowR;
			else LobbyBlueSlotRects[Slot] = RowR;

			if (Occ)
			{
				const bool bIsMe = Occ->PlayerId == MyId;
				const FKWHeroClassDef HDef = UKWHeroData::GetClassDef(Occ->SelectedClass);
				const bool bSelfHov = bIsMe && RowR.IsInside(MouseRef);
				D.L = BaseL + 1;
				D.ChamferGradV(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bIsMe ? WithA(TC, bSelfHov ? 0.34f : 0.24f) : Hex(TEXT("0A2236"), 0.92f), Hex(TEXT("061522"), 0.94f));
				D.Rect(CX, RY + 6.f, 3.5f, RowH - 12.f, bIsMe ? Gold : TC);
				D.ChamferStroke(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bIsMe ? (bSelfHov ? White : Gold) : WithA(TC, 0.65f), bIsMe ? 1.6f : 1.1f);

				const float PortS = 42.f;
				D.L = BaseL + 2;
				DrawClassPortrait(D, HDef.Id, CX + 14.f, RY + 6.f, PortS, PortS, 6.f);
				D.L = BaseL + 3;
				D.ChamferStroke(CX + 14.f, RY + 6.f, PortS, PortS, 6.f, 6.f, 6.f, 6.f, TC, 1.3f);

				const float KickSpace = (bIsHost && !Occ->bIsHost) ? 38.f : 0.f;
				const float ReadyW = 92.f;
				const float ReadyX = CX + ColW - 14.f - KickSpace - ReadyW;
				D.Chamfer(ReadyX, RY + 14.f, ReadyW, 26.f, 5.f, 2.f, 5.f, 2.f,
					Occ->bReady ? WithA(Emerald, 0.24f) : Hex(TEXT("0D2234"), 0.9f));
				D.ChamferStroke(ReadyX, RY + 14.f, ReadyW, 26.f, 5.f, 2.f, 5.f, 2.f,
					Occ->bReady ? Emerald : Hex(TEXT("3B5163"), 0.7f), 1.1f);

				if (bIsHost && !Occ->bIsHost)
				{
					const FBox2f KickR(FVector2f(CX + ColW - 38.f, RY + 14.f), FVector2f(CX + ColW - 12.f, RY + 40.f));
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
				D.Text(Occ->PlayerName + TagStr, CX + 68.f, RY + 9.f, Font(TEXT("Black"), 10.2f), bIsMe ? Gold : White);
				D.Text(FString::Printf(TEXT("%s  \u00B7  %s%s"),
					*HDef.DisplayName.ToString(), *UKWHeroData::GetAttrShort(HDef.Classification),
					bIsMe ? TEXT("   (Click to switch hero)") : TEXT("")),
					CX + 68.f, RY + 30.f, Font(TEXT("Medium"), 7.6f), Hex(TEXT("9AD7FF")));
				D.TextV(Occ->bReady ? TEXT("READY \u2713") : TEXT("NOT READY"), ReadyX + ReadyW * 0.5f, RY + 27.f, Font(TEXT("Black"), 7.6f), Occ->bReady ? Emerald : Silver, EAlign::Center);
			}
			else
			{
				const bool bSlotHasBot = GS ? GS->IsSlotBotEnabled((uint8)Team, Slot) : bFillBots;
				const float BotBtnW = bIsHost ? (bSlotHasBot ? 98.f : 72.f) : 0.f;
				const FBox2f BotBtnR = bIsHost
					? FBox2f(FVector2f(CX + ColW - 14.f - BotBtnW, RY + 13.f), FVector2f(CX + ColW - 14.f, RY + 41.f))
					: FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
				if (Team == 0) LobbyRedBotBtnRects[Slot] = BotBtnR;
				else LobbyBlueBotBtnRects[Slot] = BotBtnR;
				const bool bBotBtnHov = bIsHost && BotBtnR.IsInside(MouseRef);
				const bool bRowHov = RowR.IsInside(MouseRef) && !bBotBtnHov;

				D.L = BaseL + 1;
				D.Chamfer(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bRowHov ? WithA(TC, 0.22f) : (bSlotHasBot ? Hex(TEXT("081E30"), 0.88f) : Hex(TEXT("06131E"), 0.72f)));
				D.ChamferStroke(CX, RY, ColW, RowH, 7.f, 3.f, 7.f, 3.f,
					bRowHov ? Cyan : (bSlotHasBot ? WithA(Emerald, 0.45f) : Hex(TEXT("22618A"), 0.45f)), bRowHov ? 1.5f : 1.f);

				if (bIsHost)
				{
					D.Chamfer(BotBtnR.Min.X, BotBtnR.Min.Y, BotBtnW, 28.f, 5.f, 2.f, 5.f, 2.f,
						bSlotHasBot
							? (bBotBtnHov ? WithA(KWUI::Red, 0.55f) : WithA(Emerald, 0.18f))
							: (bBotBtnHov ? WithA(Cyan, 0.35f) : Hex(TEXT("0D263A"), 0.92f)));
					D.ChamferStroke(BotBtnR.Min.X, BotBtnR.Min.Y, BotBtnW, 28.f, 5.f, 2.f, 5.f, 2.f,
						bBotBtnHov ? White : (bSlotHasBot ? Emerald : Hex(TEXT("5C768A"), 0.8f)), 1.1f);
				}

				D.L = BaseL + 2;
				D.TextV(bRowHov ? TEXT("+  CLICK TO JOIN SEAT") : (bSlotHasBot ? TEXT("AI BOT SLOT  (Click to take seat)") : TEXT("OPEN SLOT  (Click to join)")),
					CX + 20.f, RY + RowH * 0.5f, Font(bRowHov ? TEXT("Black") : TEXT("Bold"), 9.2f),
					bRowHov ? White : (bSlotHasBot ? Light : Hex(TEXT("7FA6C2"))));

				if (bIsHost)
				{
					D.TextV(bSlotHasBot ? (bBotBtnHov ? TEXT("\u00D7 REMOVE AI") : TEXT("AI BOT  \u00D7")) : TEXT("+ AI"),
						BotBtnR.GetCenter().X, BotBtnR.GetCenter().Y, Font(TEXT("Black"), 7.4f),
						bBotBtnHov ? White : (bSlotHasBot ? Emerald : Cyan), EAlign::Center);
				}
				else
				{
					D.TextV(bSlotHasBot ? TEXT("AI BOT") : TEXT("OPEN"),
						CX + ColW - 18.f, RY + RowH * 0.5f, Font(TEXT("Black"), 7.6f),
						bSlotHasBot ? Emerald : Hex(TEXT("5C768A")), EAlign::Right);
				}
			}
		}
	}

	// ---- OPTIONAL COLLAPSED ADVANCED DRAWER (Shuffle, Swap, Broadcast Channels 1..4) ----
	int32 SpecCount = 0;
	if (GS) { for (const FKWLobbyPlayer& P : GS->LobbyPlayers) { if (P.Team == 2) ++SpecCount; } }

	const float FootH = 56.f;
	const float FootY = PY + PH - FootH - 18.f;
	const float ChatH = bLobbyAdvancedOpen ? 164.f : 196.f;
	const float ChatY = FootY - ChatH - 14.f;
	const float ChatW = bLobbyAdvancedOpen ? 560.f : (PW - 56.f);

	static const TArray<FKWLobbyChatMessage> EmptyChat;
	DrawLobbyChatBox(D, GS ? GS->LobbyChat : EmptyChat, LobbyChatInput, bLobbyChatFocused,
		PX + 28.f, ChatY, ChatW, ChatH, BaseL, MouseRef, Now(), LobbyChatInputRect, LobbyChatSendRect, TEXT("LOBBY CHAT"));

	if (bLobbyAdvancedOpen)
	{
		const float AdvX = PX + 28.f + ChatW + 18.f;
		const float AdvW = (PX + PW - 28.f) - AdvX;
		D.L = BaseL + 1;
		D.Chamfer(AdvX, ChatY, AdvW, ChatH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("071522"), 0.92f));
		D.ChamferStroke(AdvX, ChatY, AdvW, ChatH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("A855F7"), 0.55f), 1.1f);
		D.L = BaseL + 2;
		D.Text(TEXT("ADVANCED: SHUFFLE & SPECTATOR CHANNELS"), AdvX + 14.f, ChatY + 10.f, Font(TEXT("Black"), 8.0f), Hex(TEXT("D8B4FE")));

		if (bIsHost)
		{
			const float BtnW = (AdvW - 36.f) * 0.5f;
			LobbyShuffleRect = FBox2f(FVector2f(AdvX + 14.f, ChatY + 34.f), FVector2f(AdvX + 14.f + BtnW, ChatY + 64.f));
			LobbySwapRect = FBox2f(FVector2f(AdvX + 22.f + BtnW, ChatY + 34.f), FVector2f(AdvX + AdvW - 14.f, ChatY + 64.f));
			const bool bShH = LobbyShuffleRect.IsInside(MouseRef);
			const bool bSwH = LobbySwapRect.IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(LobbyShuffleRect.Min.X, LobbyShuffleRect.Min.Y, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, bShH ? Hex(TEXT("1D5A82"), 0.95f) : Hex(TEXT("0D263A"), 0.92f));
			D.ChamferStroke(LobbyShuffleRect.Min.X, LobbyShuffleRect.Min.Y, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, bShH ? White : Cyan, 1.f);
			D.Chamfer(LobbySwapRect.Min.X, LobbySwapRect.Min.Y, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, bSwH ? Hex(TEXT("1D5A82"), 0.95f) : Hex(TEXT("0D263A"), 0.92f));
			D.ChamferStroke(LobbySwapRect.Min.X, LobbySwapRect.Min.Y, BtnW, 30.f, 5.f, 2.f, 5.f, 2.f, bSwH ? White : Hex(TEXT("5C768A")), 1.f);
			D.L = BaseL + 2;
			D.TextV(TEXT("BALANCED SHUFFLE"), LobbyShuffleRect.GetCenter().X, LobbyShuffleRect.GetCenter().Y, Font(TEXT("Black"), 7.8f), White, EAlign::Center);
			D.TextV(TEXT("SWAP SIDES"), LobbySwapRect.GetCenter().X, LobbySwapRect.GetCenter().Y, Font(TEXT("Black"), 7.8f), White, EAlign::Center);
		}

		const float ChTop = ChatY + (bIsHost ? 74.f : 36.f);
		const float ChH = 36.f, ChGap = 8.f;
		const float ChW = (AdvW - 36.f) * 0.5f;
		for (int32 Ch = 0; Ch < 4; ++Ch)
		{
			const float X = AdvX + 14.f + (Ch % 2) * (ChW + 8.f);
			const float Y = ChTop + (Ch / 2) * (ChH + ChGap);
			const FBox2f CardR(FVector2f(X, Y), FVector2f(X + ChW, Y + ChH));
			LobbySpecSlotRects[Ch] = CardR;
			const FKWLobbyPlayer* Spec = GS ? GS->FindSlotOccupant(2, Ch) : nullptr;
			const bool bIsMe = Spec && Spec->PlayerId == MyId;
			const bool bHov = !Spec && CardR.IsInside(MouseRef);
			D.L = BaseL + 1;
			D.Chamfer(X, Y, ChW, ChH, 5.f, 2.f, 5.f, 2.f, Spec ? Hex(TEXT("18102C"), 0.92f) : (bHov ? Hex(TEXT("22143D"), 0.90f) : Hex(TEXT("091A2A"), 0.86f)));
			D.ChamferStroke(X, Y, ChW, ChH, 5.f, 2.f, 5.f, 2.f, bIsMe ? Cyan : (Spec ? Hex(TEXT("A855F7")) : (bHov ? Hex(TEXT("C084FC")) : Hex(TEXT("22618A"), 0.55f))), 1.f);
			D.L = BaseL + 2;
			D.TextV(Spec ? FString::Printf(TEXT("CH%d: %s"), Ch + 1, *Spec->PlayerName.Left(14)) : FString::Printf(TEXT("SPECTATE CH %d"), Ch + 1),
				X + 10.f, Y + ChH * 0.5f, Font(TEXT("Bold"), 7.6f), Spec ? White : (bHov ? Hex(TEXT("E9D5FF")) : Silver));
		}
	}

	// ---- CLEAN FOOTER BAR (Left: Spectate + More Options | Right: Ready / Pick Hero / START MATCH) ----
	const bool bMeReady = MyEntry && MyEntry->bReady;
	const bool bMeSpec = MyEntry && MyEntry->Team == 2;
	float Lx = PX + 28.f;
	{
		const float SpecW = 152.f;
		LobbySpectateBtnRect = FBox2f(FVector2f(Lx, FootY + 6.f), FVector2f(Lx + SpecW, FootY + FootH - 6.f));
		const bool bSH = LobbySpectateBtnRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(LobbySpectateBtnRect.Min.X, LobbySpectateBtnRect.Min.Y, SpecW, FootH - 12.f, 6.f, 2.f, 6.f, 2.f,
			bMeSpec ? Hex(TEXT("581C87"), 0.92f) : (bSH ? Hex(TEXT("3B0764"), 0.9f) : Hex(TEXT("0A1D2E"), 0.9f)));
		D.ChamferStroke(LobbySpectateBtnRect.Min.X, LobbySpectateBtnRect.Min.Y, SpecW, FootH - 12.f, 6.f, 2.f, 6.f, 2.f,
			bSH ? White : Hex(TEXT("A855F7"), 0.78f), 1.2f);
		D.L = BaseL + 2;
		D.TextV(FString::Printf(TEXT("SPECTATE (%d)"), SpecCount), LobbySpectateBtnRect.GetCenter().X, LobbySpectateBtnRect.GetCenter().Y, Font(TEXT("Black"), 8.2f), Hex(TEXT("E9D5FF")), EAlign::Center);
		Lx += SpecW + 10.f;

		const float AdvBtnW = 166.f;
		LobbyAdvancedToggleRect = FBox2f(FVector2f(Lx, FootY + 6.f), FVector2f(Lx + AdvBtnW, FootY + FootH - 6.f));
		const bool bAH = LobbyAdvancedToggleRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(LobbyAdvancedToggleRect.Min.X, LobbyAdvancedToggleRect.Min.Y, AdvBtnW, FootH - 12.f, 6.f, 2.f, 6.f, 2.f,
			bLobbyAdvancedOpen ? Hex(TEXT("1D4E70"), 0.9f) : (bAH ? Hex(TEXT("13344F"), 0.9f) : Hex(TEXT("0A1D2E"), 0.9f)));
		D.ChamferStroke(LobbyAdvancedToggleRect.Min.X, LobbyAdvancedToggleRect.Min.Y, AdvBtnW, FootH - 12.f, 6.f, 2.f, 6.f, 2.f,
			bAH ? Cyan : Hex(TEXT("22618A"), 0.7f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(bLobbyAdvancedOpen ? TEXT("\u25BE HIDE OPTIONS") : TEXT("\u25B8 MORE OPTIONS"), LobbyAdvancedToggleRect.GetCenter().X, LobbyAdvancedToggleRect.GetCenter().Y, Font(TEXT("Black"), 8.0f), bAH ? White : Silver, EAlign::Center);
	}

	float Rx = PX + PW - 28.f;
	if (bIsHost)
	{
		const float StartW = 248.f;
		Rx -= StartW;
		LobbyQuickStartRect = FBox2f(FVector2f(Rx, FootY + 2.f), FVector2f(Rx + StartW, FootY + FootH - 2.f));
		const bool bQH = LobbyQuickStartRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.ChamferGradV(LobbyQuickStartRect.Min.X, LobbyQuickStartRect.Min.Y, StartW, FootH - 4.f, 9.f, 3.f, 9.f, 3.f,
			bQH ? Hex(TEXT("E71E24")) : KWUI::Red, bQH ? KWUI::Red : DeepRed);
		D.ChamferStroke(LobbyQuickStartRect.Min.X, LobbyQuickStartRect.Min.Y, StartW, FootH - 4.f, 9.f, 3.f, 9.f, 3.f,
			bQH ? White : WithA(White, 0.45f), 1.7f);
		D.L = BaseL + 2;
		D.TextV(TEXT("\u25B6   START MATCH"), LobbyQuickStartRect.GetCenter().X, LobbyQuickStartRect.GetCenter().Y, Font(TEXT("Black"), 11.5f), White, EAlign::Center);

		const float PickW = 166.f;
		Rx -= (PickW + 10.f);
		LobbyStartSelectRect = FBox2f(FVector2f(Rx, FootY + 6.f), FVector2f(Rx + PickW, FootY + FootH - 6.f));
		const bool bPH = LobbyStartSelectRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(LobbyStartSelectRect.Min.X, LobbyStartSelectRect.Min.Y, PickW, FootH - 12.f, 7.f, 3.f, 7.f, 3.f,
			bPH ? Hex(TEXT("1D8FE1"), 0.85f) : Hex(TEXT("0D314F"), 0.92f));
		D.ChamferStroke(LobbyStartSelectRect.Min.X, LobbyStartSelectRect.Min.Y, PickW, FootH - 12.f, 7.f, 3.f, 7.f, 3.f,
			bPH ? White : Cyan, 1.3f);
		D.L = BaseL + 2;
		D.TextV(TEXT("PICK HERO"), LobbyStartSelectRect.GetCenter().X, LobbyStartSelectRect.GetCenter().Y, Font(TEXT("Black"), 9.2f), White, EAlign::Center);

		const float ReadyW = 142.f;
		Rx -= (ReadyW + 10.f);
		LobbyReadyRect = FBox2f(FVector2f(Rx, FootY + 6.f), FVector2f(Rx + ReadyW, FootY + FootH - 6.f));
		const bool bRH = LobbyReadyRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(LobbyReadyRect.Min.X, LobbyReadyRect.Min.Y, ReadyW, FootH - 12.f, 7.f, 3.f, 7.f, 3.f,
			bMeReady ? Hex(TEXT("14532D"), 0.95f) : (bRH ? Hex(TEXT("15803D"), 0.92f) : Hex(TEXT("0D263A"), 0.92f)));
		D.ChamferStroke(LobbyReadyRect.Min.X, LobbyReadyRect.Min.Y, ReadyW, FootH - 12.f, 7.f, 3.f, 7.f, 3.f,
			bMeReady ? Emerald : Hex(TEXT("22C55E"), 0.7f), 1.2f);
		D.L = BaseL + 2;
		D.TextV(bMeReady ? TEXT("READY \u2713") : TEXT("READY UP"), LobbyReadyRect.GetCenter().X, LobbyReadyRect.GetCenter().Y, Font(TEXT("Black"), 8.8f), White, EAlign::Center);
	}
	else
	{
		const float WaitW = 290.f;
		Rx -= WaitW;
		D.L = BaseL + 1;
		D.Chamfer(Rx, FootY + 6.f, WaitW, FootH - 12.f, 7.f, 3.f, 7.f, 3.f, Hex(TEXT("071826"), 0.88f));
		D.ChamferStroke(Rx, FootY + 6.f, WaitW, FootH - 12.f, 7.f, 3.f, 7.f, 3.f, Hex(TEXT("22618A"), 0.65f), 1.f);
		D.L = BaseL + 2;
		D.TextV(TEXT("Waiting for Host to start match..."), Rx + WaitW * 0.5f, FootY + FootH * 0.5f, Font(TEXT("Bold"), 8.4f), Hex(TEXT("9AD7FF")), EAlign::Center);

		const float ReadyW = 178.f;
		Rx -= (ReadyW + 10.f);
		LobbyReadyRect = FBox2f(FVector2f(Rx, FootY + 4.f), FVector2f(Rx + ReadyW, FootY + FootH - 4.f));
		const bool bRH = LobbyReadyRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Chamfer(LobbyReadyRect.Min.X, LobbyReadyRect.Min.Y, ReadyW, FootH - 8.f, 8.f, 3.f, 8.f, 3.f,
			bMeReady ? Hex(TEXT("14532D"), 0.95f) : (bRH ? Hex(TEXT("15803D"), 0.92f) : Hex(TEXT("0D263A"), 0.92f)));
		D.ChamferStroke(LobbyReadyRect.Min.X, LobbyReadyRect.Min.Y, ReadyW, FootH - 8.f, 8.f, 3.f, 8.f, 3.f,
			bMeReady ? Emerald : Cyan, 1.4f);
		D.L = BaseL + 2;
		D.TextV(bMeReady ? TEXT("READY  \u2713") : TEXT("READY UP"), LobbyReadyRect.GetCenter().X, LobbyReadyRect.GetCenter().Y, Font(TEXT("Black"), 9.8f), White, EAlign::Center);
	}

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
	const int32 MyId = KWPC ? KWPC->LobbyPlayerId : 0;
	const FKWLobbyPlayer* MyEntry = GS ? GS->FindLobbyPlayer(MyId) : nullptr;
	const bool bIsHost = (GM != nullptr) || (MyEntry && MyEntry->bIsHost);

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

	if (LobbyAdvancedToggleRect.IsInside(P))
	{
		bLobbyAdvancedOpen = !bLobbyAdvancedOpen;
		if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("ui_click")); }
		return true;
	}

	// Host Kick & Per-Slot +AI / X buttons (checked BEFORE seat rows!)
	if (bIsHost && KWPC)
	{
		UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this);
		for (int32 I = 0; I < 5; ++I)
		{
			if (LobbyRedKickIds[I] > 0 && LobbyRedKickRects[I].IsInside(P)) { KWPC->RequestLobbyKickPlayer(LobbyRedKickIds[I]); return true; }
			if (LobbyBlueKickIds[I] > 0 && LobbyBlueKickRects[I].IsInside(P)) { KWPC->RequestLobbyKickPlayer(LobbyBlueKickIds[I]); return true; }
			if (LobbyRedBotBtnRects[I].GetSize().X > 1.f && LobbyRedBotBtnRects[I].IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("ui_click")); KWPC->RequestLobbyToggleSlotBot(KWTeam::Red, I); return true; }
			if (LobbyBlueBotBtnRects[I].GetSize().X > 1.f && LobbyBlueBotBtnRects[I].IsInside(P)) { if (Audio) Audio->PlayUiSfx(TEXT("ui_click")); KWPC->RequestLobbyToggleSlotBot(KWTeam::Blue, I); return true; }
		}
	}

	if (KWPC)
	{
		UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this);
		if (LobbySpectateBtnRect.IsInside(P))
		{
			if (Audio) Audio->PlayUiSfx(TEXT("lobby_join"));
			int32 FreeCh = 0;
			if (GS) { for (int32 C = 0; C < 4; ++C) { if (!GS->FindSlotOccupant(2, C)) { FreeCh = C; break; } } }
			KWPC->RequestLobbyJoinSlot(2, FreeCh);
			return true;
		}
		for (int32 I = 0; I < 5; ++I)
		{
			if (LobbyRedSlotRects[I].GetSize().X > 1.f && LobbyRedSlotRects[I].IsInside(P))
			{
				const FKWLobbyPlayer* Occ = GS ? GS->FindSlotOccupant(KWTeam::Red, I) : nullptr;
				if (Occ && Occ->PlayerId == MyId)
				{
					if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
					KWPC->RequestLobbyCycleHero();
				}
				else
				{
					if (Audio) Audio->PlayUiSfx(TEXT("lobby_join"));
					KWPC->RequestLobbyJoinSlot(KWTeam::Red, I);
				}
				return true;
			}
			if (LobbyBlueSlotRects[I].GetSize().X > 1.f && LobbyBlueSlotRects[I].IsInside(P))
			{
				const FKWLobbyPlayer* Occ = GS ? GS->FindSlotOccupant(KWTeam::Blue, I) : nullptr;
				if (Occ && Occ->PlayerId == MyId)
				{
					if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
					KWPC->RequestLobbyCycleHero();
				}
				else
				{
					if (Audio) Audio->PlayUiSfx(TEXT("lobby_join"));
					KWPC->RequestLobbyJoinSlot(KWTeam::Blue, I);
				}
				return true;
			}
		}
		for (int32 I = 0; I < 4; ++I)
		{
			if (LobbySpecSlotRects[I].GetSize().X > 1.f && LobbySpecSlotRects[I].IsInside(P))
			{
				if (Audio) Audio->PlayUiSfx(TEXT("lobby_join"));
				KWPC->RequestLobbyJoinSlot(2, I);
				return true;
			}
		}
		if (LobbyReadyRect.IsInside(P))
		{
			if (Audio) Audio->PlayUiSfx(TEXT("lobby_join"));
			KWPC->RequestLobbyToggleReady();
			return true;
		}
		if (bIsHost && GS)
		{
			static const int32 TeamChoices[5] = { 1, 2, 3, 4, 5 };
			static const int32 KillChoices[4] = { 15, 30, 50, 100 };
			for (int32 I = 0; I < 5; ++I)
			{
				if (LobbyTeamSizeRects[I].GetSize().X > 1.f && LobbyTeamSizeRects[I].IsInside(P))
				{
					if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
					KWPC->RequestLobbySetSettings(TeamChoices[I], GS->GetKillLimit(), GS->bFillWithBots);
					return true;
				}
			}
			for (int32 I = 0; I < 4; ++I)
			{
				if (LobbyKillLimitRects[I].GetSize().X > 1.f && LobbyKillLimitRects[I].IsInside(P))
				{
					if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
					KWPC->RequestLobbySetSettings(GS->TeamSize, KillChoices[I], GS->bFillWithBots);
					return true;
				}
			}
			if (LobbyFillBotsRect.IsInside(P))
			{
				if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
				KWPC->RequestLobbySetSettings(GS->TeamSize, GS->GetKillLimit(), !GS->bFillWithBots);
				return true;
			}
			static const TCHAR* LobbyMapShorts[4] = { TEXT("L_Arena"), TEXT("L_Arena_3Lane"), TEXT("L_Arena_Skybridge"), TEXT("L_Arena_Tropical") };
			for (int32 I = 0; I < 4; ++I)
			{
				if (LobbyMapRects[I].GetSize().X > 1.f && LobbyMapRects[I].IsInside(P))
				{
					if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
					KWPC->RequestLobbySetMap(LobbyMapShorts[I]);
					return true;
				}
			}
			if (LobbyShuffleRect.GetSize().X > 1.f && LobbyShuffleRect.IsInside(P))
			{
				if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
				KWPC->RequestLobbyBalancedShuffle();
				return true;
			}
			if (LobbySwapRect.GetSize().X > 1.f && LobbySwapRect.IsInside(P))
			{
				if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
				KWPC->RequestLobbySwapTeams();
				return true;
			}
			if (LobbyStartSelectRect.IsInside(P))
			{
				if (Audio) Audio->PlayUiSfx(TEXT("ui_click"));
				bRoomLobbyForced = false;
				KWPC->RequestLobbyStartHeroSelect();
				return true;
			}
			if (LobbyQuickStartRect.IsInside(P))
			{
				if (Audio) Audio->PlayUiSfx(TEXT("hero_lock_in"));
				bRoomLobbyForced = false;
				KWPC->RequestLobbyStartMatchDirect();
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
	const int32 MyId = KWPC ? KWPC->LobbyPlayerId : 0;
	const FKWLobbyPlayer* MyEntry = GS ? GS->FindLobbyPlayer(MyId) : nullptr;
	const bool bIsOnline = GS && GS->GetSessionTransport() == EKWSessionTransport::Online;
	const bool bIsHost = (GetWorld() && GetWorld()->GetAuthGameMode<AKWGameMode>() != nullptr) || (MyEntry && MyEntry->bIsHost);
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
	D.Text(FString::Printf(TEXT("%s  \u00B7  %dv%d  \u00B7  FIRST TO %d"),
		bIsOnline ? TEXT("ONLINE ALL PICK") : TEXT("LAN ALL PICK"), TeamSize, TeamSize, KillLimit),
		68.f, 36.f, Font(TEXT("Bold"), 7.6f), bIsOnline ? Hex(TEXT("D8B4FE")) : Cyan);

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
				else
				{
					D.L = BaseL + 2;
					DrawClassPortrait(D, HDef.Id, PCent.X - PR * 0.7f, PCent.Y - PR * 0.7f, PR * 1.4f, PR * 1.4f, 10.f);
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
				const bool bSlotBot = bActiveSeat && GS && GS->IsSlotBotEnabled((uint8)Team, Slot);
				D.L = BaseL + 2;
				D.TextV(bSlotBot ? TEXT("AI") : TEXT("-"), PCent.X, PCent.Y, Font(TEXT("Black"), 11.f), Hex(TEXT("5C768A")), EAlign::Center);
				D.Text(bActiveSeat ? (bSlotBot ? TEXT("AI BOT AUTO-DRAFT") : TEXT("EMPTY SEAT")) : TEXT("INACTIVE SLOT"),
					TextX, RY + 24.f, Font(TEXT("Bold"), 8.6f), Hex(TEXT("5C768A")), Al);
				if (bSlotBot)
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
		D.Text(bIsOnline ? TEXT("ONLINE SERVER ACTIVE  \u00B7  RECONNECT PROTECTED") : TEXT("LAN ACTIVE  \u00B7  ONLINE READY ARCHITECTURE"),
			RX + 14.f, RY + RH - 24.f, Font(TEXT("Bold"), 7.0f), bIsOnline ? Hex(TEXT("C084FC")) : Hex(TEXT("5C768A")));
	}

	// =========================================================================
	// CENTER STAGE: COMPASS RING + FILTER/SEARCH + HERO GRID BY ATTRIBUTE + PREVIEW + LOCK IN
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

	// ---- HERO GRID: one row per attribute ----
	const float GridTop = 172.f;
	const EKWHeroAttr RowAttrs[3] = { EKWHeroAttr::Strength, EKWHeroAttr::Agility, EKWHeroAttr::Intelligence };
	TArray<int32> RowHeroes[3];
	int32 GridCols = 1;
	for (int32 Row = 0; Row < 3; ++Row)
	{
		RowHeroes[Row] = KWRosterOfAttr(RowAttrs[Row]);
		GridCols = FMath::Max(GridCols, RowHeroes[Row].Num());
	}
	const float RowLabelW = 40.f, TileGapX = 8.f, TileGapY = 10.f;
	const float TileW = (CenterW - RowLabelW - TileGapX * GridCols) / (float)GridCols;
	const float TileH = 146.f;
	const FString SearchLow = HeroSearchInput.TrimStartAndEnd().ToLower();
	for (int32 Row = 0; Row < 3; ++Row)
	{
		const FLinearColor RowCol = UKWHeroData::GetAttrColor(RowAttrs[Row]);
		const float RowY = GridTop + Row * (TileH + TileGapY);
		D.L = BaseL + 1;
		D.ChamferGradV(CenterX, RowY, RowLabelW, TileH, 8.f, 3.f, 8.f, 3.f, WithA(RowCol, 0.34f), WithA(RowCol, 0.12f));
		D.ChamferStroke(CenterX, RowY, RowLabelW, TileH, 8.f, 3.f, 8.f, 3.f, WithA(RowCol, 0.8f), 1.2f);
		D.L = BaseL + 2;
		D.TextV(UKWHeroData::GetAttrShort(RowAttrs[Row]), CenterX + RowLabelW * 0.5f, RowY + TileH * 0.5f, Font(TEXT("Black"), 10.f), White, EAlign::Center);
	}
	for (int32 Cell = 0; Cell < GridCols * 3; ++Cell)
	{
		const int32 Col = Cell % GridCols;
		const int32 Row = Cell / GridCols;
		if (!RowHeroes[Row].IsValidIndex(Col))
		{
			continue;
		}
		const FKWHeroClassDef& C = AllClasses[RowHeroes[Row][Col]];
		const float TX = CenterX + RowLabelW + TileGapX + Col * (TileW + TileGapX);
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

		const float TintV = bTakenByAlly ? 0.28f : ((bSel || bHov) ? 1.f : (0.88f * Dim));
		D.L = BaseL + 2;
		DrawClassPortrait(D, C.Id, TX + 5.f, TY + 5.f, TileW - 10.f, TileH - 47.f, 6.f, FLinearColor(TintV, TintV, TintV, 1.f));

		// Border (layered cleanly above portrait); the row label names the attribute
		D.L = BaseL + 3;
		D.Rect(TX + 5.f, TY + TileH - 42.f, TileW - 10.f, 2.5f, WithA(bSel ? Gold : C.Color, Dim));
		D.ChamferStroke(TX, TY, TileW, TileH, 10.f, 4.f, 10.f, 4.f,
			bSel ? Gold : (bHov ? Cyan : (bMatch ? WithA(AttrCol, 0.72f) : Hex(TEXT("1E3A52"), 0.4f))),
			bSel ? 2.4f : (bHov ? 1.8f : 1.1f));
		if (bTakenByAlly)
		{
			D.Chamfer(TX + 8.f, TY + 44.f, TileW - 16.f, 24.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("4A0E12"), 0.92f));
			D.ChamferStroke(TX + 8.f, TY + 44.f, TileW - 16.f, 24.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("FF5A5F")), 1.2f);
		}

		D.L = BaseL + 4;
		D.TextV(ShortLobbyHeroName(C), TX + TileW * 0.5f, TY + TileH - 28.f, D.FitFont(ShortLobbyHeroName(C), Font(TEXT("Black"), 10.0f), TileW - 8.f),
			bSel ? Gold : (bHov ? White : WithA(Light, Dim)), EAlign::Center);
		const bool bTileRanged = UKWHeroData::IsRangedClass(C.Id);
		D.TextV(bTileRanged ? TEXT("RANGED") : TEXT("MELEE"), TX + TileW * 0.5f, TY + TileH - 11.f, Font(TEXT("Bold"), 7.6f),
			WithA(bTileRanged ? Cyan : Hex(TEXT("FDBA74")), Dim), EAlign::Center);
		if (bTakenByAlly)
		{
			D.TextV(TEXT("TAKEN"), TX + TileW * 0.5f, TY + 56.f, Font(TEXT("Black"), 8.4f), Hex(TEXT("FFC9CB")), EAlign::Center);
		}
	}

	// ---- SELECTED HERO LOADOUT & COMBAT PREVIEW STRIP ----
	const float PrevY = 644.f, PrevH = 222.f;
	const FLinearColor SelAttrCol = UKWHeroData::GetAttrColor(Sel.Classification);
	const bool bCanShowTooltips = GetSettingsData().bShowTooltips && !IsOptionsOpen() && !bControlsOpen;
	D.L = BaseL + 1;
	DrawPanel(D, CenterX, PrevY, CenterW, PrevH, 14.f, Sel.Color, true);
	D.Rect(CenterX, PrevY + 14.f, 4.f, PrevH - 28.f, Sel.Color);

	const float PortS = 170.f, PortX = CenterX + 20.f, PortY = PrevY + 26.f;
	const FBox2f PortRect(FVector2f(PortX, PortY), FVector2f(PortX + PortS, PortY + PortS));
	const bool bPortHov = bCanShowTooltips && PortRect.IsInside(MouseRef);
	D.ChamferGradV(PortX, PortY, PortS, PortS, 10.f, 10.f, 10.f, 10.f, Lerp(Sel.Color, Navy, 0.35f), Hex(TEXT("061420")));
	D.L = BaseL + 2;
	DrawClassPortrait(D, Sel.Id, PortX, PortY, PortS, PortS, 10.f);
	D.L = BaseL + 3;
	D.ChamferStroke(PortX, PortY, PortS, PortS, 10.f, 10.f, 10.f, 10.f, bPortHov ? Cyan : Sel.Color, bPortHov ? 2.6f : 2.2f);
	D.Chamfer(PortX + 6.f, PortY + PortS - 26.f, 54.f, 20.f, 4.f, 4.f, 4.f, 4.f, SelAttrCol);
	D.L = BaseL + 4;
	D.TextV(UKWHeroData::GetAttrShort(Sel.Classification), PortX + 33.f, PortY + PortS - 16.f, Font(TEXT("Black"), 8.2f), Ink, EAlign::Center);

	const float InfoX = PortX + PortS + 20.f;
	const FString AttrFull = UKWHeroData::GetAttrFullName(Sel.Classification);
	const float AttrW = D.Measure(AttrFull, Font(TEXT("Black"), 7.6f)).X + 18.f;
	D.L = BaseL + 1;
	D.Chamfer(InfoX, PrevY + 14.f, AttrW, 20.f, 4.f, 2.f, 4.f, 2.f, WithA(SelAttrCol, 0.25f));
	D.ChamferStroke(InfoX, PrevY + 14.f, AttrW, 20.f, 4.f, 2.f, 4.f, 2.f, SelAttrCol, 1.2f);
	D.L = BaseL + 2;
	D.TextV(AttrFull, InfoX + AttrW * 0.5f, PrevY + 24.f, Font(TEXT("Black"), 7.6f), SelAttrCol, EAlign::Center);
	D.TextV(FString::Printf(TEXT("%s   \u00B7   %s"), *Sel.Role.ToString().ToUpper(), bRanged ? TEXT("RANGED") : TEXT("MELEE")),
		InfoX + AttrW + 12.f, PrevY + 24.f, Font(TEXT("Bold"), 8.0f), Cyan);
	D.Text(Sel.DisplayName.ToString().ToUpper(), InfoX, PrevY + 36.f, Font(TEXT("Black"), 18.5f), White);
	const float StatX = CenterX + CenterW - 310.f, StatW = 286.f;
	const FString GearLine = FString::Printf(TEXT("WEAPON: %s   \u00B7   ARMOR: %s"), *WeaponName, *ArmorName);
	D.Text(GearLine, InfoX, PrevY + 64.f, D.FitFont(GearLine, Font(TEXT("Medium"), 7.8f), StatX - 22.f - InfoX), Hex(TEXT("B7D9F0")));

	// Skills Q W E D R F with per-hero skill icons & corner keybind badges
	static const TCHAR* KeyLabels[6] = { TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("D"), TEXT("R"), TEXT("F") };
	int32 HoveredSkillIdx = INDEX_NONE;
	FBox2f HoveredSkillRect(FVector2f::ZeroVector, FVector2f::ZeroVector);
	const float SkS = 54.f, SkGap = 11.f;
	for (int32 I = 0; I < 6; ++I)
	{
		const EKWSkillSlot Slot = KWSlotFromIndex(I);
		const float SX = InfoX + I * (SkS + SkGap);
		const float SY = PrevY + 84.f;
		const FBox2f SR(FVector2f(SX, SY), FVector2f(SX + SkS, SY + SkS));
		const bool bSH = !IsOptionsOpen() && !bControlsOpen && SR.IsInside(MouseRef);
		const FLinearColor SC = SelSkills.IsValidIndex(I) ? SelSkills[I].VfxColor : Cyan;
		if (bSH && SelSkills.IsValidIndex(I))
		{
			HoveredSkillIdx = I;
			HoveredSkillRect = SR;
		}
		D.L = BaseL + 1;
		D.Chamfer(SX, SY, SkS, SkS, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("061420"), 0.94f));
		if (const FSlateBrush* Icon = GetHeroSkillIcon(Sel.Id, Slot))
		{
			D.L = BaseL + 2;
			D.TexChamfer(*Icon, SX + 1.5f, SY + 1.5f, SkS - 3.f, SkS - 3.f, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
		}
		else
		{
			D.L = BaseL + 2;
			D.ChamferGradV(SX + 1.5f, SY + 1.5f, SkS - 3.f, SkS - 3.f, 5.f, 2.f, 5.f, 2.f, Lerp(SC, Navy, 0.48f), Hex(TEXT("061420")));
			DrawSkillGlyph(D, Slot, FVector2f(SX + SkS * 0.5f, SY + SkS * 0.5f + 2.f), SkS * 0.56f, Light);
		}
		D.L = BaseL + 3;
		D.ChamferStroke(SX, SY, SkS, SkS, 6.f, 2.f, 6.f, 2.f, bSH ? White : WithA(SC, 0.88f), bSH ? 2.0f : 1.3f);
		const float BadgeW = 18.f, BadgeH = 15.f;
		D.Chamfer(SX + 1.5f, SY + 1.5f, BadgeW, BadgeH, 4.f, 0.f, 4.f, 0.f, bSH ? SC : Hex(TEXT("05121D"), 0.88f));
		D.ChamferStroke(SX + 1.5f, SY + 1.5f, BadgeW, BadgeH, 4.f, 0.f, 4.f, 0.f, bSH ? White : WithA(SC, 0.78f), 0.9f);
		D.TextV(KeyLabels[I], SX + 1.5f + BadgeW * 0.5f, SY + 1.5f + BadgeH * 0.5f, Font(TEXT("Black"), 7.4f), bSH ? Ink : White, EAlign::Center);
	}
	const FBox2f AttrRect(FVector2f(InfoX - 4.f, PrevY + 142.f), FVector2f(StatX - 16.f, PrevY + PrevH - 8.f));
	const bool bAttrHov = bCanShowTooltips && HoveredSkillIdx == INDEX_NONE && AttrRect.IsInside(MouseRef);
	if (bAttrHov)
	{
		D.L = BaseL + 1;
		D.Chamfer(AttrRect.Min.X, AttrRect.Min.Y, AttrRect.GetSize().X, AttrRect.GetSize().Y, 5.f, 2.f, 5.f, 2.f, WithA(Cyan, 0.10f));
		D.ChamferStroke(AttrRect.Min.X, AttrRect.Min.Y, AttrRect.GetSize().X, AttrRect.GetSize().Y, 5.f, 2.f, 5.f, 2.f, WithA(Cyan, 0.58f), 1.0f);
	}
	D.L = BaseL + 2;
	D.Text(FString::Printf(TEXT("STR %.0f (+%.1f)     AGI %.0f (+%.1f)     INT %.0f (+%.1f)"),
		Sel.Str, Sel.StrGain, Sel.Agi, Sel.AgiGain, Sel.Int, Sel.IntGain),
		InfoX, PrevY + 146.f, Font(TEXT("Bold"), 8.4f), Light);
	{
		// passive of the hero, or what its attributes do
		const bool bPassive = !Sel.PassiveName.IsEmpty();
		const FString Line = bPassive ? FString::Printf(TEXT("PASSIVE \u00B7 %s:  %s"), *Sel.PassiveName.ToString().ToUpper(), *Sel.PassiveText.ToString()) : UKWHeroData::GetClassAttrBonusSummary(Sel);
		const FSlateFontInfo LineF = Font(TEXT("Bold"), 7.8f);
		const TArray<FString> Wrapped = KWWrapText(D, Line, LineF, StatX - 22.f - InfoX);
		for (int32 I = 0; I < Wrapped.Num(); ++I)
		{
			D.Text(Wrapped[I], InfoX, PrevY + 167.f + I * 16.f, LineF, bPassive ? Gold : WithA(SelAttrCol, 0.95f));
		}
	}

	// Right column of preview strip: Combat Profile Bars
	const FBox2f StatsRect(FVector2f(StatX - 10.f, PrevY + 12.f), FVector2f(CenterX + CenterW - 14.f, PrevY + PrevH - 12.f));
	const bool bStatsHov = bCanShowTooltips && HoveredSkillIdx == INDEX_NONE && StatsRect.IsInside(MouseRef);
	if (bStatsHov)
	{
		D.L = BaseL + 1;
		D.Chamfer(StatsRect.Min.X, StatsRect.Min.Y, StatsRect.GetSize().X, StatsRect.GetSize().Y, 6.f, 2.f, 6.f, 2.f, WithA(Cyan, 0.08f));
		D.ChamferStroke(StatsRect.Min.X, StatsRect.Min.Y, StatsRect.GetSize().X, StatsRect.GetSize().Y, 6.f, 2.f, 6.f, 2.f, WithA(Cyan, 0.65f), 1.1f);
	}
	D.L = BaseL + 2;
	D.Text(TEXT("COMBAT PROFILE"), StatX, PrevY + 18.f, Font(TEXT("Black"), 7.8f), bStatsHov ? Cyan : Hex(TEXT("8FB3CC")));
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
	const float LockW = 376.f, LockH = 60.f, LockY = 884.f;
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

	// Floating Skill & Class Status Tooltips above Hero Select (suppressed behind Options modal)
	if (bCanShowTooltips)
	{
		if (HoveredSkillIdx != INDEX_NONE && SelSkills.IsValidIndex(HoveredSkillIdx))
		{
			D.L = BaseL + 5;
			PaintSkillTooltip(D, Sel.Id, SelSkills[HoveredSkillIdx], 1, 0,
				SelSkills[HoveredSkillIdx].Mana, SelSkills[HoveredSkillIdx].Cooldown,
				FString(KeyLabels[HoveredSkillIdx]), HoveredSkillRect, true);
		}
		else if (bPortHov || bStatsHov || bAttrHov)
		{
			const FBox2f HoverClassRect = bPortHov ? PortRect : (bStatsHov ? StatsRect : AttrRect);
			D.L = BaseL + 5;
			PaintHeroClassStatusTooltip(D, Sel, HoverClassRect, true);
		}
	}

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
	const int32 MyId = KWPC ? KWPC->LobbyPlayerId : 0;
	const FKWLobbyPlayer* MyEntry = GS ? GS->FindLobbyPlayer(MyId) : nullptr;
	const bool bIsHost = (GM != nullptr) || (MyEntry && MyEntry->bIsHost);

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
		if (UKWOnlineSubsystem* Online = UKWOnlineSubsystem::Get(this))
		{
			Online->MarkMatchEndedCleanly();
			if (GS && GS->GetSessionTransport() == EKWSessionTransport::Online)
			{
				Online->bReturnToOnlineTab = true;
			}
		}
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
		const FKWLobbyPlayer* LockEntry = GS ? GS->FindLobbyPlayer(KWPC->LobbyPlayerId) : nullptr;
		const FName LockId = !HeroSelectPreviewClass.IsNone() ? HeroSelectPreviewClass : (LockEntry ? LockEntry->SelectedClass : MenuSelectedClass);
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

// =====================================================================================================================
// 3. PRE-MATCH LOADING ANIMATION, WAITING FOR OTHER PLAYERS & 3-2-1-FIGHT! COUNTDOWN
// =====================================================================================================================

void AKWHUD::PaintPreMatchOverlay(FKWDraw& D)
{
	const AKWGameState* GS = GetKWGameState();
	if (!GS || GS->PreMatchStage == EKWPreMatchStage::None)
	{
		PreMatchForceStartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		return;
	}

	const int32 BaseL = D.L;
	const float Cx = D.Size.X * 0.5f;
	const float Cy = D.Size.Y * 0.5f;
	const double T = Now();
	const float Pulse = 0.58f + 0.42f * FMath::Sin((float)T * 5.2f);
	const AKWPlayerController* PrePC = GetKWController();
	const FKWLobbyPlayer* PreEntry = PrePC ? GS->FindLobbyPlayer(PrePC->LobbyPlayerId) : nullptr;
	const bool bIsOnline = GS->GetSessionTransport() == EKWSessionTransport::Online;
	const bool bIsHost = (GetWorld() && GetWorld()->GetAuthGameMode<AKWGameMode>() != nullptr) || (PreEntry && PreEntry->bIsHost);
	const EKWPreMatchStage Stage = GS->PreMatchStage;
	const FString MapLabel = GS->ModeName.IsEmpty() ? TEXT("CLASSIC KILL RACE") : GS->ModeName.ToString().ToUpper();

	PreMatchForceStartRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

	// ---- STAGE A: COUNTDOWN (3 -> 2 -> 1) & FIGHT! OVER LIVE 3D ARENA ----
	if (Stage == EKWPreMatchStage::Countdown || Stage == EKWPreMatchStage::Fight)
	{
		const bool bFight = (Stage == EKWPreMatchStage::Fight);
		const float PopElapsed = (float)FMath::Max(0.0, T - PreMatchCountPopStart);
		const float PopT = FMath::Clamp(PopElapsed / 0.28f, 0.f, 1.f);
		const float PopScale = FMath::Lerp(1.65f, 1.0f, 1.f - FMath::Pow(1.f - PopT, 3.f));
		const float AlphaFade = bFight ? FMath::Clamp(1.f - FMath::Max(0.f, PopElapsed - 0.50f) / 0.38f, 0.f, 1.f) : 1.f;

		D.L = BaseL;
		D.RectGradV(0.f, 0.f, D.Size.X, D.Size.Y,
			FLinearColor(0.01f, 0.03f, 0.06f, (bFight ? 0.32f : 0.52f) * AlphaFade),
			FLinearColor(0.005f, 0.015f, 0.035f, (bFight ? 0.44f : 0.68f) * AlphaFade));

		// Animated shockwave ring behind countdown number
		const float RingR = bFight ? (110.f + PopElapsed * 240.f) : (96.f + PopT * 42.f);
		const FLinearColor RingCol = bFight ? WithA(Gold, 0.55f * AlphaFade) : WithA(Cyan, 0.42f * (1.f - PopT * 0.55f));
		D.L = BaseL + 1;
		D.Ring(FVector2f(Cx, Cy), RingR, RingR + 5.f, RingCol);
		D.Ring(FVector2f(Cx, Cy), RingR * 0.78f, RingR * 0.78f + 2.5f, WithA(bFight ? KWUI::Red : Blue, 0.42f * AlphaFade));

		D.L = BaseL + 2;
		const FString Kicker = bFight ? TEXT("ARENA GATES OPEN  \u2014  ENGAGE!") : TEXT("MATCH STARTING IN");
		D.TextV(Kicker, Cx, Cy - 118.f, Font(TEXT("Black"), 15.f), WithA(Cyan, AlphaFade), EAlign::Center);

		const int32 SecVal = FMath::Max(1, FMath::CeilToInt(GS->GetPreMatchCountdownRemaining()));
		const FString BigTxt = bFight ? TEXT("FIGHT!") : FString::FromInt(SecVal);
		const FLinearColor BigCol = bFight ? WithA(Gold, AlphaFade) : WithA(White, AlphaFade);
		D.TextScaled(BigTxt, Cx, Cy + 4.f, PopScale,
			Font(TEXT("Black"), bFight ? 92.f : 112.f, 4.f, FLinearColor(0.f, 0.f, 0.f, 0.90f * AlphaFade)), BigCol);

		// Map + Kill Limit pill strip underneath
		const FString MetaLine = FString::Printf(TEXT("%s   \u00B7   FIRST TO %d KILLS"), *MapLabel, GS->GetKillLimit());
		D.TextV(MetaLine, Cx, Cy + 116.f, Font(TEXT("Black"), 10.5f), WithA(Light, 0.88f * AlphaFade), EAlign::Center);
		D.L = BaseL;
		return;
	}

	// ---- STAGE B: LOADING ANIMATION & WAITING FOR OTHER PLAYERS (X/Y READY) ----
	const bool bWaiting = (Stage == EKWPreMatchStage::Waiting) || (bSentPreMatchLoaded && GS->PreMatchTotalHumans > 1);
	const int32 PctInt = FMath::Clamp(FMath::RoundToInt(PreMatchLocalLoadPct), 0, 100);

	// Fullscreen PC Worth dark tech backdrop
	D.L = BaseL;
	D.RectGradV(0.f, 0.f, D.Size.X, D.Size.Y, Hex(TEXT("081C2E"), 0.97f), Hex(TEXT("040C16"), 0.99f));
	D.RectGradH(0.f, 0.f, 480.f, D.Size.Y, WithA(KWUI::Red, 0.14f), WithA(KWUI::Red, 0.f));
	D.RectGradH(D.Size.X - 480.f, 0.f, 480.f, D.Size.Y, WithA(Blue, 0.f), WithA(Blue, 0.14f));

	// Top PC Worth Logo + Match Pills
	float TopY = 66.f;
	if (BrandLogo)
	{
		const float LogoH = 54.f;
		const float LogoW = LogoH * (BrandLogo->GetSizeX() / FMath::Max(1.f, (float)BrandLogo->GetSizeY()));
		D.L = BaseL + 2;
		D.Image(BrandLogoBrush, Cx - LogoW * 0.5f, TopY, LogoW, LogoH);
		TopY += LogoH + 18.f;
	}
	else if (BrandMark)
	{
		D.L = BaseL + 2;
		D.Image(BrandBrush, Cx - 28.f, TopY, 56.f, 56.f * 515.f / 576.f);
		TopY += 72.f;
	}

	const FString ModeMeta = FString::Printf(TEXT("%s   \u00B7   FIRST TO %d KILLS%s"),
		*MapLabel, GS->GetKillLimit(),
		bIsOnline ? *FString::Printf(TEXT("   \u00B7   ONLINE %s"), GS->LanHostAddress.IsEmpty() ? TEXT("SERVER") : *GS->LanHostAddress)
			: (GS->IsLanMatch() ? *FString::Printf(TEXT("   \u00B7   LAN %s"), *GS->LanHostAddress) : TEXT("")));
	const float MetaW = FMath::Max(320.f, D.Measure(ModeMeta, Font(TEXT("Black"), 9.5f)).X + 44.f);
	D.L = BaseL + 1;
	D.Chamfer(Cx - MetaW * 0.5f, TopY, MetaW, 30.f, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("0B243A"), 0.92f));
	D.ChamferStroke(Cx - MetaW * 0.5f, TopY, MetaW, 30.f, 6.f, 2.f, 6.f, 2.f, WithA(Cyan, 0.65f), 1.2f);
	D.L = BaseL + 2;
	D.TextV(ModeMeta, Cx, TopY + 15.f, Font(TEXT("Black"), 9.5f), Cyan, EAlign::Center);

	// ---- RED TEAM vs BLUE TEAM LINEUP WITH LIVE READY / LOADING BADGES ----
	struct FPreCard
	{
		FString Name;
		FName ClassId;
		bool bHuman = false;
		bool bHost = false;
		bool bReady = true;
	};
	TArray<FPreCard> TeamCards[2];
	const AKWPlayerController* LocalPC = GetKWController();
	const int32 LocalId = LocalPC ? LocalPC->LobbyPlayerId : 0;

	// Add human entries from replicated LobbyPlayers
	for (const FKWLobbyPlayer& LP : GS->LobbyPlayers)
	{
		if (LP.Team > KWTeam::Blue) continue;
		FPreCard C;
		C.Name = LP.PlayerName;
		C.ClassId = LP.SelectedClass;
		C.bHuman = true;
		C.bHost = LP.bIsHost;
		C.bReady = LP.bArenaLoaded || ((LP.PlayerId == LocalId || (bIsHost && LP.bIsHost)) && PctInt >= 100);
		TeamCards[LP.Team].Add(C);
	}
	// Add spawned AI bots (skip already-listed human heroes)
	for (uint8 Team = 0; Team < 2; ++Team)
	{
		TArray<AKWHeroCharacter*> Spawned = GS->GetTeamHeroes(Team);
		for (AKWHeroCharacter* H : Spawned)
		{
			if (!H || H->IsPlayerHero()) continue;
			FPreCard C;
			C.Name = H->GetDisplayName().ToString();
			C.ClassId = H->GetClassDef().Id;
			C.bHuman = false;
			C.bHost = false;
			C.bReady = true;
			TeamCards[Team].Add(C);
		}
	}

	const float ListTop = TopY + 62.f;
	const float ColW = 470.f;
	const float VsGap = 110.f;
	const float RedX = Cx - VsGap * 0.5f - ColW;
	const float BlueX = Cx + VsGap * 0.5f;
	const float CardH = 62.f, CardGap = 10.f;

	for (int32 Team = 0; Team < 2; ++Team)
	{
		const float X = Team == 0 ? RedX : BlueX;
		const FLinearColor TC = Team == 0 ? KWUI::Red : Blue;
		D.L = BaseL + 2;
		D.Text(Team == 0 ? TEXT("RED TEAM") : TEXT("BLUE TEAM"), Team == 0 ? X : (X + ColW), ListTop,
			Font(TEXT("Black"), 11.5f), Team == 0 ? Hex(TEXT("FF6B70")) : Hex(TEXT("60A5FA")),
			Team == 0 ? EAlign::Left : EAlign::Right);
		D.L = BaseL + 1;
		D.Rect(X, ListTop + 26.f, ColW, 2.f, WithA(TC, 0.72f));

		if (TeamCards[Team].Num() == 0)
		{
			D.Chamfer(X, ListTop + 38.f, ColW, CardH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("071826"), 0.65f));
			D.ChamferStroke(X, ListTop + 38.f, ColW, CardH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("22618A"), 0.35f), 1.f);
			D.L = BaseL + 2;
			D.TextV(TEXT("No players on this team"), X + ColW * 0.5f, ListTop + 38.f + CardH * 0.5f, Font(TEXT("Bold"), 8.6f), Hex(TEXT("5C768A")), EAlign::Center);
		}
		else
		{
			for (int32 I = 0; I < FMath::Min(5, TeamCards[Team].Num()); ++I)
			{
				const FPreCard& C = TeamCards[Team][I];
				const float RY = ListTop + 38.f + I * (CardH + CardGap);
				const FKWHeroClassDef HDef = UKWHeroData::GetClassDef(C.ClassId);

				D.L = BaseL + 1;
				D.ChamferGradV(X, RY, ColW, CardH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("0A2236"), 0.92f), Hex(TEXT("061522"), 0.95f));
				D.Rect(Team == 0 ? X : (X + ColW - 4.f), RY + 6.f, 4.f, CardH - 12.f, TC);
				D.ChamferStroke(X, RY, ColW, CardH, 8.f, 3.f, 8.f, 3.f,
					C.bReady ? WithA(Emerald, 0.68f) : WithA(Gold, 0.55f + 0.35f * Pulse), 1.3f);

				const float PortS = 46.f;
				D.L = BaseL + 2;
				DrawClassPortrait(D, HDef.Id, X + 14.f, RY + 8.f, PortS, PortS, 6.f);
				D.L = BaseL + 3;
				D.ChamferStroke(X + 14.f, RY + 8.f, PortS, PortS, 6.f, 6.f, 6.f, 6.f, TC, 1.3f);

				const float BadgeW = 104.f;
				const float BadgeX = X + ColW - 16.f - BadgeW;
				D.Chamfer(BadgeX, RY + 18.f, BadgeW, 26.f, 5.f, 2.f, 5.f, 2.f,
					C.bReady ? WithA(Emerald, 0.22f) : WithA(Gold, 0.16f));
				D.ChamferStroke(BadgeX, RY + 18.f, BadgeW, 26.f, 5.f, 2.f, 5.f, 2.f,
					C.bReady ? Emerald : WithA(Gold, 0.6f + 0.4f * Pulse), 1.1f);

				D.L = BaseL + 4;
				D.Text(C.Name, X + 72.f, RY + 11.f, Font(TEXT("Black"), 10.5f), White);
				D.Text(FString::Printf(TEXT("%s  \u00B7  %s"),
					*HDef.DisplayName.ToString().ToUpper(),
					C.bHuman ? (C.bHost ? TEXT("HOST") : TEXT("PLAYER")) : TEXT("AI BOT")),
					X + 72.f, RY + 35.f, Font(TEXT("Bold"), 7.4f), Hex(TEXT("9AD7FF")));
				D.TextV(C.bReady ? TEXT("READY \u2713") : TEXT("LOADING..."),
					BadgeX + BadgeW * 0.5f, RY + 31.f, Font(TEXT("Black"), 7.6f),
					C.bReady ? Emerald : WithA(Gold, 0.65f + 0.35f * Pulse), EAlign::Center);
			}
		}
	}

	// Center VS Emblem
	D.L = BaseL + 2;
	D.TextV(TEXT("VS"), Cx, ListTop + 148.f, Font(TEXT("Black"), 26.f, 2.f), Gold, EAlign::Center);

	// ---- ANIMATED DUAL COUNTER-ROTATING NEON SPINNER + SHIMMER PROGRESS BAR ----
	const float SpinY = D.Size.Y - 244.f;
	const FVector2f SpinC(Cx, SpinY);
	const float AOuter = FMath::Fmod((float)T * 4.4f, 2.f * PI);
	const float AInner = -FMath::Fmod((float)T * 3.1f, 2.f * PI);

	D.L = BaseL + 1;
	D.Ring(SpinC, 42.f, 47.f, WithA(Cyan, 0.16f));
	D.Ring(SpinC, 42.f, 47.f, Cyan, AOuter, AOuter + PI * 1.15f, 36);
	D.Ring(SpinC, 30.f, 34.5f, WithA(KWUI::Red, 0.18f));
	D.Ring(SpinC, 30.f, 34.5f, Hex(TEXT("FF5A5F")), AInner, AInner + PI * 1.10f, 32);

	D.L = BaseL + 2;
	const FString CenterStat = bWaiting
		? FString::Printf(TEXT("%d/%d"), FMath::Max(1, GS->PreMatchReadyHumans), FMath::Max(1, GS->PreMatchTotalHumans))
		: FString::Printf(TEXT("%d%%"), PctInt);
	D.TextV(CenterStat, Cx, SpinY, Font(TEXT("Black"), 14.5f), White, EAlign::Center);

	// Shimmer Progress Bar
	const float BarW = 580.f, BarH = 12.f;
	const float BarX = Cx - BarW * 0.5f, BarY = SpinY + 66.f;
	const float BarFrac = bWaiting ? 1.f : FMath::Clamp(PreMatchLocalLoadPct / 100.f, 0.06f, 1.f);
	D.L = BaseL + 1;
	D.Bar(BarX, BarY, BarW, BarH, BarFrac, KWUI::Red, Cyan, Hex(TEXT("071826"), 0.94f), 4.f);
	D.ChamferStroke(BarX, BarY, BarW, BarH, 4.f, 4.f, 4.f, 4.f, WithA(Cyan, 0.52f), 1.1f);
	// Sweeping animated shimmer highlight along filled bar
	const float GlintFrac = FMath::Fmod((float)T * 0.72f, 1.f);
	const float FillPx = BarW * BarFrac;
	const float GlintW = FMath::Min(96.f, FillPx * 0.45f);
	const float GlintX = BarX + GlintFrac * FMath::Max(0.f, FillPx - GlintW);
	if (GlintW > 8.f)
	{
		D.RectGradH(GlintX, BarY + 1.f, GlintW, BarH - 2.f, WithA(White, 0.f), WithA(White, 0.42f));
	}

	// Status Headline
	FString StatusHeadline;
	if (bWaiting)
	{
		StatusHeadline = FString::Printf(TEXT("WAITING FOR OTHER PLAYERS...  (%d/%d READY)"),
			FMath::Max(1, GS->PreMatchReadyHumans), FMath::Max(1, GS->PreMatchTotalHumans));
	}
	else if (PctInt < 40)
	{
		StatusHeadline = TEXT("LOADING 3D ARENA & TEXTURES...");
	}
	else if (PctInt < 82)
	{
		StatusHeadline = TEXT("SPAWNING CHAMPIONS & TOWERS...");
	}
	else
	{
		StatusHeadline = TEXT("SYNCHRONIZING MATCH STATE...");
	}
	D.L = BaseL + 2;
	D.TextV(StatusHeadline, Cx, BarY + 34.f, Font(TEXT("Black"), 12.5f), bWaiting ? Gold : White, EAlign::Center);

	// Host Escape Button after 3.5s in Waiting stage
	if (bWaiting && bIsHost && GS->GetPreMatchStageElapsed() >= 3.5f)
	{
		const float ForceW = 300.f, ForceH = 42.f;
		PreMatchForceStartRect = FBox2f(FVector2f(Cx - ForceW * 0.5f, BarY + 62.f), FVector2f(Cx + ForceW * 0.5f, BarY + 62.f + ForceH));
		const bool bFH = PreMatchForceStartRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.ChamferGradV(PreMatchForceStartRect.Min.X, PreMatchForceStartRect.Min.Y, ForceW, ForceH, 7.f, 3.f, 7.f, 3.f,
			bFH ? Gold : Hex(TEXT("D97706")), bFH ? Hex(TEXT("D97706")) : Hex(TEXT("92400E")));
		D.ChamferStroke(PreMatchForceStartRect.Min.X, PreMatchForceStartRect.Min.Y, ForceW, ForceH, 7.f, 3.f, 7.f, 3.f,
			bFH ? White : Gold, 1.5f);
		D.L = BaseL + 2;
		D.TextV(TEXT("FORCE START COUNTDOWN NOW  \u25B6"), PreMatchForceStartRect.GetCenter().X, PreMatchForceStartRect.GetCenter().Y,
			Font(TEXT("Black"), 9.5f), White, EAlign::Center);
	}

	D.L = BaseL;
}

bool AKWHUD::HandlePreMatchMouseDown(FVector2f P, const FKey& Button)
{
	if (Button == EKeys::LeftMouseButton && PreMatchForceStartRect.GetSize().X > 1.f && PreMatchForceStartRect.IsInside(P))
	{
		if (AKWPlayerController* KWPC = GetKWController())
		{
			if (UKWAudioSubsystem* Audio = UKWAudioSubsystem::Get(this)) { Audio->PlayUiSfx(TEXT("hero_lock_in")); }
			KWPC->RequestPreMatchForceStart();
		}
	}
	return true;
}
