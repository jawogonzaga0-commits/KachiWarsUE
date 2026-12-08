// Kachi Wars HUD — Live In-Game Chat (All Chat + Team Chat, PC Worth cyber-glass overlay).
// Adaptive bottom-left placement guarantees ZERO overlap with Minimap, Recommended Build Guide, and Bottom Hero Console
// across 1920x1080, 1600x900, and 1280x720 (all 16:9 -> 1920x1080 ref space) as well as 16:10 viewports.
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"

using namespace KWUI;

namespace
{
	struct FWrappedChatRow
	{
		bool bIsFirstLine = true;
		FString TimeTag;
		FString ChannelTag;
		FLinearColor ChannelColor = Cyan;
		FString SenderTag;
		FLinearColor SenderColor = White;
		FString Body;
		FLinearColor AccentColor = Cyan;
		float Alpha = 1.f;
	};

	void BuildWrappedRows(const FKWDraw& D, const FKWMatchChatMessage& Msg, float MaxContentW, float Alpha,
		const FSlateFontInfo& TimeF, const FSlateFontInfo& TagF, const FSlateFontInfo& SenderF, const FSlateFontInfo& BodyF,
		TArray<FWrappedChatRow>& OutRows)
	{
		const int32 Sec = FMath::Max(0, FMath::FloorToInt(Msg.MatchTimeSeconds));
		const FString TimeTag = FString::Printf(TEXT("[%02d:%02d] "), Sec / 60, Sec % 60);

		FString ChannelTag;
		FLinearColor ChannelCol = Cyan;
		FLinearColor SenderCol = Light;
		FString SenderTag;
		FLinearColor AccentCol = Cyan;

		if (Msg.Team == 255)
		{
			ChannelTag = TEXT("[SYS] ");
			ChannelCol = Hex(TEXT("7FA6C2"));
			SenderCol = Hex(TEXT("9AD7FF"));
			AccentCol = Cyan;
		}
		else if (Msg.Team == 2)
		{
			ChannelTag = Msg.bTeamOnly ? TEXT("[SPEC] ") : TEXT("[ALL] ");
			ChannelCol = Msg.bTeamOnly ? Hex(TEXT("C084FC")) : Hex(TEXT("FACC15"));
			SenderCol = Hex(TEXT("D8B4FE"));
			SenderTag = Msg.SenderName + TEXT(" (Spec): ");
			AccentCol = Hex(TEXT("A855F7"));
		}
		else
		{
			ChannelTag = Msg.bTeamOnly ? TEXT("[TEAM] ") : TEXT("[ALL] ");
			ChannelCol = Msg.bTeamOnly ? Hex(TEXT("4ADE80")) : Hex(TEXT("FACC15"));
			SenderCol = Msg.Team == KWTeam::Red ? Hex(TEXT("FF6B70")) : Hex(TEXT("5AB8FF"));
			SenderTag = Msg.HeroName.IsEmpty()
				? (Msg.SenderName + TEXT(": "))
				: FString::Printf(TEXT("%s (%s): "), *Msg.SenderName, *Msg.HeroName);
			AccentCol = Msg.bTeamOnly ? Hex(TEXT("22C55E")) : (Msg.Team == KWTeam::Red ? Hex(TEXT("EF4444")) : Hex(TEXT("38BDF8")));
		}

		const float PrefixW = D.Measure(TimeTag, TimeF).X + D.Measure(ChannelTag, TagF).X + (SenderTag.IsEmpty() ? 0.f : D.Measure(SenderTag, SenderF).X);
		const float FirstLineRemW = FMath::Max(64.f, MaxContentW - PrefixW);
		const float ContLineW = FMath::Max(120.f, MaxContentW - 14.f);

		TArray<FString> Words;
		Msg.Text.ParseIntoArrayWS(Words);
		FString Line1, Line2;
		for (const FString& Wd : Words)
		{
			if (Line2.IsEmpty())
			{
				const FString Cand = Line1.IsEmpty() ? Wd : (Line1 + TEXT(" ") + Wd);
				if (Line1.IsEmpty() || D.Measure(Cand, BodyF).X <= FirstLineRemW)
				{
					Line1 = Cand;
					continue;
				}
			}
			const FString Cand2 = Line2.IsEmpty() ? Wd : (Line2 + TEXT(" ") + Wd);
			if (Line2.IsEmpty() || D.Measure(Cand2, BodyF).X <= ContLineW)
			{
				Line2 = Cand2;
			}
			else
			{
				while (Line2.Len() > 3 && D.Measure(Line2 + TEXT(".."), BodyF).X > ContLineW)
				{
					Line2.LeftChopInline(1);
				}
				Line2 += TEXT("..");
				break;
			}
		}

		// Handle a single unbroken long token on Line1 gracefully.
		if (D.Measure(Line1, BodyF).X > FirstLineRemW && Line2.IsEmpty())
		{
			FString Head = Line1;
			while (Head.Len() > 4 && D.Measure(Head, BodyF).X > FirstLineRemW)
			{
				Head.LeftChopInline(1);
			}
			const FString Tail = Line1.Mid(Head.Len());
			Line1 = Head;
			Line2 = Tail;
			while (Line2.Len() > 3 && D.Measure(Line2 + TEXT(".."), BodyF).X > ContLineW)
			{
				Line2.LeftChopInline(1);
			}
			if (Line2.Len() < Tail.Len())
			{
				Line2 += TEXT("..");
			}
		}

		FWrappedChatRow R1;
		R1.bIsFirstLine = true;
		R1.TimeTag = TimeTag;
		R1.ChannelTag = ChannelTag;
		R1.ChannelColor = ChannelCol;
		R1.SenderTag = SenderTag;
		R1.SenderColor = SenderCol;
		R1.Body = Line1;
		R1.AccentColor = AccentCol;
		R1.Alpha = Alpha;
		OutRows.Add(MoveTemp(R1));

		if (!Line2.IsEmpty())
		{
			FWrappedChatRow R2;
			R2.bIsFirstLine = false;
			R2.Body = Line2;
			R2.AccentColor = AccentCol;
			R2.Alpha = Alpha;
			OutRows.Add(MoveTemp(R2));
		}
	}
}

void AKWHUD::PaintMatchChat(FKWDraw& D)
{
	const AKWGameState* GS = GetKWGameState();
	const bool bOpen = IsMatchChatOpen();
	if (!bMatchChatForced && (!GS || GS->GetPhase() != EKWMatchPhase::Active))
	{
		MatchChatPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatInputRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatChannelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatSendRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		return;
	}

	// Optional -KWUIShow=chat preview seed so automated visual verification displays live multi-channel formatting.
	if (bMatchChatForced && MatchChatLines.Num() == 0)
	{
		const double T0 = Now();
		auto Seed = [&](int32 Seq, const TCHAR* Name, const TCHAR* Hero, const TCHAR* Body, uint8 Team, bool bTeamOnly, float Clock)
		{
			FMatchChatLine L;
			L.Msg.SequenceId = Seq;
			L.Msg.SenderName = Name;
			L.Msg.HeroName = Hero;
			L.Msg.Text = Body;
			L.Msg.Team = Team;
			L.Msg.bTeamOnly = bTeamOnly;
			L.Msg.MatchTimeSeconds = Clock;
			L.LocalReceivedTime = T0;
			MatchChatLines.Add(MoveTemp(L));
		};
		Seed(-1, TEXT("KachiStriker"), TEXT("Ryuji"), TEXT("Group mid after wave, South Boss Jensen up in 20s!"), KWTeam::Red, true, 162.f);
		Seed(-2, TEXT("BlueAce"), TEXT("Nova"), TEXT("glhf everyone, clean fight mid!"), KWTeam::Blue, false, 170.f);
		Seed(-3, TEXT("YOU"), TEXT("Kachi"), TEXT("On my way via teleport pad!"), KWTeam::Red, true, 178.f);
	}

	// ---- Adaptive Zero-Overlap Bottom-Left Coordinates (1920x1080 / 1600x900 / 1280x720 / 16:10) ----
	const FKWUserSettingsData& Settings = GetSettingsData();
	const float MinimapTop = Settings.bShowMinimap ? (D.Size.Y - 274.f) : (D.Size.Y - 20.f);
	const float ConsoleX = FMath::RoundToFloat(D.Size.X * 0.5f - 830.f * 0.5f);
	const float ConsoleSafeTop = D.Size.Y - 222.f; // 12 px clear above Aegis badge (Y=870) and 40 px above Hero Console (Y=898)

	const bool bGuideExpanded = !IsSpectating() && bBuildGuideOpen && BuildGuidePanelRect.GetSize().X > 1.f;
	const bool bGuidePill = !IsSpectating() && !bBuildGuideOpen && BuildGuideToggleRect.GetSize().X > 1.f;

	float ChatX = 14.f;
	float ChatBottomY = MinimapTop - 10.f;
	if (bGuideExpanded)
	{
		ChatX = BuildGuidePanelRect.Max.X + 12.f;
		ChatBottomY = FMath::Min(MinimapTop - 10.f, ConsoleSafeTop);
	}
	else if (bGuidePill)
	{
		ChatX = 14.f;
		ChatBottomY = BuildGuideToggleRect.Min.Y - 8.f;
	}
	else
	{
		ChatX = 14.f;
		ChatBottomY = MinimapTop - 10.f;
	}
	const float MaxW = bGuideExpanded
		? FMath::Max(320.f, (D.Size.X * 0.5f - 180.f) - ChatX)
		: FMath::Max(320.f, ConsoleX - ChatX - 16.f);
	const float ChatW = FMath::Min(410.f, MaxW);

	const int32 BaseL = D.L;
	const double NowSec = Now();
	const FSlateFontInfo TimeF = Font(TEXT("Medium"), 6.8f, 0.8f);
	const FSlateFontInfo TagF = Font(TEXT("Black"), 7.2f, 0.8f);
	const FSlateFontInfo SenderF = Font(TEXT("Black"), 7.6f, 0.85f);
	const FSlateFontInfo BodyF = Font(TEXT("Medium"), 7.6f, 0.85f);
	const float LineH = 19.f;
	const float ContentW = ChatW - 24.f;

	// =========================================================================
	// CLOSED MODE: Sleek Auto-Fading Floating Feed (10 s visibility, click-through)
	// =========================================================================
	if (!bOpen)
	{
		MatchChatPanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatInputRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatChannelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		MatchChatSendRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

		if (MatchChatLines.Num() == 0)
		{
			return;
		}

		// Collect up to the 5 most recent messages younger than 10.0 s.
		TArray<FWrappedChatRow> Rows;
		Rows.Reserve(10);
		int32 MsgAdded = 0;
		TArray<int32> ActiveIndices;
		for (int32 I = MatchChatLines.Num() - 1; I >= 0 && MsgAdded < 5; --I)
		{
			const float Age = (float)(NowSec - MatchChatLines[I].LocalReceivedTime);
			if (Age >= 10.0f)
			{
				break;
			}
			ActiveIndices.Add(I);
			++MsgAdded;
		}
		if (ActiveIndices.Num() == 0)
		{
			return;
		}
		for (int32 K = ActiveIndices.Num() - 1; K >= 0; --K)
		{
			const FMatchChatLine& L = MatchChatLines[ActiveIndices[K]];
			const float Age = FMath::Max(0.f, (float)(NowSec - L.LocalReceivedTime));
			const float Alpha = FMath::Clamp(Age / 0.14f, 0.f, 1.f) * FMath::Clamp((10.0f - Age) / 2.0f, 0.f, 1.f);
			if (Alpha <= 0.01f)
			{
				continue;
			}
			BuildWrappedRows(D, L.Msg, ContentW, Alpha, TimeF, TagF, SenderF, BodyF, Rows);
		}
		if (Rows.Num() == 0)
		{
			return;
		}

		const int32 MaxClosedRows = 7;
		const int32 StartRow = FMath::Max(0, Rows.Num() - MaxClosedRows);
		const int32 ShownRows = Rows.Num() - StartRow;
		const float FeedH = ShownRows * (LineH + 2.f) - 1.f;
		float CurY = ChatBottomY - FeedH;

		for (int32 R = StartRow; R < Rows.Num(); ++R)
		{
			const FWrappedChatRow& Row = Rows[R];
			const float A = Row.Alpha;
			D.L = BaseL;
			D.Chamfer(ChatX, CurY, ChatW, LineH + 1.f, 4.f, 2.f, 4.f, 2.f, Hex(TEXT("05121D"), 0.66f * A));
			if (Row.bIsFirstLine)
			{
				D.Rect(ChatX, CurY + 2.f, 2.5f, LineH - 3.f, WithA(Row.AccentColor, 0.95f * A));
			}
			D.L = BaseL + 1;
			float Tx = ChatX + 9.f;
			const float MidY = CurY + LineH * 0.5f;
			if (Row.bIsFirstLine)
			{
				Tx += D.TextV(Row.TimeTag, Tx, MidY, TimeF, WithA(Hex(TEXT("7FA6C2")), 0.78f * A)).X;
				Tx += D.TextV(Row.ChannelTag, Tx, MidY, TagF, WithA(Row.ChannelColor, A)).X;
				if (!Row.SenderTag.IsEmpty())
				{
					Tx += D.TextV(Row.SenderTag, Tx, MidY, SenderF, WithA(Row.SenderColor, A)).X;
				}
				D.TextV(Row.Body, Tx, MidY, BodyF, WithA(White, 0.96f * A));
			}
			else
			{
				D.TextV(Row.Body, ChatX + 20.f, MidY, BodyF, WithA(White, 0.94f * A));
			}
			CurY += LineH + 2.f;
		}
		D.L = BaseL;
		return;
	}

	// =========================================================================
	// OPEN MODE: Full Cyber-Glass Chat Panel + History + Channel Toggle + Input
	// =========================================================================
	const float ChatH = 224.f;
	const float ChatY = ChatBottomY - ChatH;
	MatchChatPanelRect = FBox2f(FVector2f(ChatX, ChatY), FVector2f(ChatX + ChatW, ChatY + ChatH));

	const bool bSpec = IsSpectating();
	const bool bTeam = bMatchChatTeamOnly;
	const FLinearColor ActiveAccent = (bSpec && bTeam)
		? Hex(TEXT("A855F7"))
		: (bTeam ? Hex(TEXT("22C55E")) : Hex(TEXT("F59E0B")));
	const FLinearColor ActiveTextCol = (bSpec && bTeam)
		? Hex(TEXT("E9D5FF"))
		: (bTeam ? Hex(TEXT("4ADE80")) : Hex(TEXT("FACC15")));
	const TCHAR* ChannelLabel = (bSpec && bTeam) ? TEXT("SPEC") : (bTeam ? TEXT("TEAM") : TEXT("ALL"));

	// Outer glass frame + channel-coded accent stripe
	D.L = BaseL;
	D.Chamfer(ChatX + 3.f, ChatY + 5.f, ChatW, ChatH, 10.f, 4.f, 10.f, 4.f, FLinearColor(0.f, 0.f, 0.f, 0.42f));
	D.ChamferGradV(ChatX, ChatY, ChatW, ChatH, 10.f, 4.f, 10.f, 4.f, Hex(TEXT("0A2236"), 0.93f), Hex(TEXT("05111C"), 0.96f));
	D.Rect(ChatX, ChatY + 10.f, 3.f, ChatH - 20.f, ActiveAccent);
	D.Rect(ChatX + 12.f, ChatY, 84.f, 2.f, ActiveAccent);
	D.ChamferStroke(ChatX, ChatY, ChatW, ChatH, 10.f, 4.f, 10.f, 4.f, WithA(ActiveAccent, 0.78f), 1.3f);
	D.Rect(ChatX + 10.f, ChatY + 24.f, ChatW - 20.f, 1.f, Hex(TEXT("22618A"), 0.48f));

	// Header strip
	D.L = BaseL + 2;
	D.TextV(TEXT("IN-GAME CHAT"), ChatX + 12.f, ChatY + 12.5f, Font(TEXT("Black"), 7.6f), Cyan);
	const FString HeaderHint = MatchChatScrollOffset > 0
		? FString::Printf(TEXT("SCROLLED +%d  \u00B7  TAB: CHANNEL  \u00B7  ESC"), MatchChatScrollOffset)
		: TEXT("TAB: SWITCH  \u00B7  /all  /t  \u00B7  ESC: CLOSE");
	D.TextV(HeaderHint, ChatX + ChatW - 10.f, ChatY + 12.5f, Font(TEXT("Bold"), 6.4f), Hex(TEXT("8FB3CC")), EAlign::Right);

	// Full recent history viewport (word-wrapped, scrollable via mouse wheel)
	const float HistTop = ChatY + 30.f;
	const float InputH = 32.f;
	const float InputY = ChatY + ChatH - InputH - 9.f;
	const float HistH = FMath::Max(40.f, InputY - HistTop - 6.f);
	const int32 MaxVisibleRows = FMath::Max(1, FMath::FloorToInt(HistH / LineH));

	TArray<FWrappedChatRow> AllRows;
	AllRows.Reserve(MatchChatLines.Num() * 2);
	for (const FMatchChatLine& L : MatchChatLines)
	{
		BuildWrappedRows(D, L.Msg, ContentW, 1.f, TimeF, TagF, SenderF, BodyF, AllRows);
	}

	if (AllRows.Num() == 0)
	{
		D.L = BaseL + 2;
		D.Text(TEXT("Type a message below and press Enter to send."), ChatX + 12.f, HistTop + 8.f, Font(TEXT("Medium"), 7.4f), Hex(TEXT("7FA6C2")));
		D.Text(TEXT("Press Tab or click [TEAM]/[ALL] to switch channel (or prefix /all or /t)."), ChatX + 12.f, HistTop + 28.f, Font(TEXT("Medium"), 6.8f), Hex(TEXT("5C768A")));
	}
	else
	{
		const int32 MaxScroll = FMath::Max(0, AllRows.Num() - MaxVisibleRows);
		MatchChatScrollOffset = FMath::Clamp(MatchChatScrollOffset, 0, MaxScroll);
		const int32 EndRow = AllRows.Num() - MatchChatScrollOffset;
		const int32 StartRow = FMath::Max(0, EndRow - MaxVisibleRows);

		float Ly = HistTop;
		for (int32 R = StartRow; R < EndRow; ++R)
		{
			const FWrappedChatRow& Row = AllRows[R];
			if ((R - StartRow) % 2 == 1)
			{
				D.L = BaseL + 1;
				D.Rect(ChatX + 8.f, Ly, ChatW - 16.f, LineH, Hex(TEXT("0D263A"), 0.28f));
			}
			D.L = BaseL + 2;
			float Tx = ChatX + 12.f;
			const float MidY = Ly + LineH * 0.5f;
			if (Row.bIsFirstLine)
			{
				Tx += D.TextV(Row.TimeTag, Tx, MidY, TimeF, Hex(TEXT("6F93AE"))).X;
				Tx += D.TextV(Row.ChannelTag, Tx, MidY, TagF, Row.ChannelColor).X;
				if (!Row.SenderTag.IsEmpty())
				{
					Tx += D.TextV(Row.SenderTag, Tx, MidY, SenderF, Row.SenderColor).X;
				}
				D.TextV(Row.Body, Tx, MidY, BodyF, White);
			}
			else
			{
				D.TextV(Row.Body, ChatX + 22.f, MidY, BodyF, Light);
			}
			Ly += LineH;
		}
	}

	// ---- Bottom Input Row: [TEAM/ALL] Toggle Pill + Text Input + [SEND] Button ----
	const float ChanW = 58.f;
	const float SendW = 54.f;
	const float Gap = 5.f;
	const float InX = ChatX + 10.f + ChanW + Gap;
	const float InW = ChatW - 20.f - ChanW - SendW - Gap * 2.f;

	MatchChatChannelRect = FBox2f(FVector2f(ChatX + 10.f, InputY), FVector2f(ChatX + 10.f + ChanW, InputY + InputH));
	MatchChatInputRect = FBox2f(FVector2f(InX, InputY), FVector2f(InX + InW, InputY + InputH));
	MatchChatSendRect = FBox2f(FVector2f(InX + InW + Gap, InputY), FVector2f(ChatX + ChatW - 10.f, InputY + InputH));

	const bool bChanHov = MatchChatChannelRect.IsInside(MouseRef);
	const bool bSendHov = MatchChatSendRect.IsInside(MouseRef);

	D.L = BaseL + 1;
	// Channel toggle pill
	D.Chamfer(MatchChatChannelRect.Min.X, MatchChatChannelRect.Min.Y, ChanW, InputH, 5.f, 2.f, 5.f, 2.f,
		bChanHov ? WithA(ActiveAccent, 0.42f) : WithA(ActiveAccent, 0.22f));
	D.ChamferStroke(MatchChatChannelRect.Min.X, MatchChatChannelRect.Min.Y, ChanW, InputH, 5.f, 2.f, 5.f, 2.f,
		bChanHov ? White : ActiveAccent, 1.3f);

	// Recessed input field
	D.Chamfer(MatchChatInputRect.Min.X, MatchChatInputRect.Min.Y, InW, InputH, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("040F1A"), 0.96f));
	D.ChamferStroke(MatchChatInputRect.Min.X, MatchChatInputRect.Min.Y, InW, InputH, 5.f, 2.f, 5.f, 2.f,
		WithA(ActiveAccent, 0.92f), 1.4f);

	// Send button
	D.Chamfer(MatchChatSendRect.Min.X, MatchChatSendRect.Min.Y, SendW, InputH, 5.f, 2.f, 5.f, 2.f,
		bSendHov ? Cyan : Hex(TEXT("1D8FE1"), 0.85f));
	D.ChamferStroke(MatchChatSendRect.Min.X, MatchChatSendRect.Min.Y, SendW, InputH, 5.f, 2.f, 5.f, 2.f,
		bSendHov ? White : WithA(Cyan, 0.8f), 1.1f);

	// Labels & tail-scrolled input text with blinking caret
	D.L = BaseL + 2;
	D.TextV(ChannelLabel, MatchChatChannelRect.GetCenter().X, MatchChatChannelRect.GetCenter().Y, Font(TEXT("Black"), 7.6f),
		bChanHov ? White : ActiveTextCol, EAlign::Center);

	const FSlateFontInfo InputF = Font(TEXT("Medium"), 8.0f);
	const bool bCaret = FMath::Fmod((float)NowSec * 2.2f, 2.f) < 1.f;
	if (MatchChatInput.IsEmpty())
	{
		if (bCaret)
		{
			D.TextV(TEXT("|"), MatchChatInputRect.Min.X + 8.f, InputY + InputH * 0.5f, InputF, ActiveTextCol);
		}
		D.TextV(TEXT("Type message..."), MatchChatInputRect.Min.X + 15.f, InputY + InputH * 0.5f, InputF, Hex(TEXT("5C768A")));
	}
	else
	{
		FString Visible = MatchChatInput;
		const float MaxTextW = InW - 18.f;
		while (Visible.Len() > 1 && D.Measure(Visible + TEXT("|"), InputF).X > MaxTextW)
		{
			Visible.RightChopInline(1);
		}
		if (bCaret)
		{
			Visible.AppendChar(TEXT('|'));
		}
		D.TextV(Visible, MatchChatInputRect.Min.X + 8.f, InputY + InputH * 0.5f, InputF, White);
	}

	D.TextV(TEXT("SEND"), MatchChatSendRect.GetCenter().X, MatchChatSendRect.GetCenter().Y, Font(TEXT("Black"), 7.6f),
		bSendHov ? Ink : White, EAlign::Center);
	D.L = BaseL;
}
