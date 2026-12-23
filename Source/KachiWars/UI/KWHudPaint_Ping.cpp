// Kachi Wars HUD — ping wheel (hold H) and team ping markers (world badge + minimap blip).
// Look: PC Worth cyber glass. Deep-navy disc, thin cyan border lines and spokes, the hovered slice lit in its own colour;
// every icon is an original thin-line vector shape (no textures), so it stays crisp at any HUD scale.
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "UI/KWPing.h"
#include "Engine/World.h"

using namespace KWUI;

namespace
{
	constexpr float WheelOuter = 150.f;
	constexpr float WheelInner = 56.f;
	constexpr float PingLife = 4.0f;

	float SectorAngle(int32 Sector) { return -PI * 0.5f + Sector * (PI / 4.f); }   // screen space, y down: clockwise from the top
	FVector2f Dir(float A) { return FVector2f(FMath::Cos(A), FMath::Sin(A)); }
}

void AKWHUD::OpenPingWheel(bool bOnMap)
{
	// The wheel sits in the middle of the screen; the choice is read from how far the mouse moves after the press,
	// so it works wherever the cursor was (the ping itself goes to the ground point under the cursor at press time).
	PingWheelCenter = RefSize * 0.5f;
	PingPressMouse = MouseRef;
	bPingWheelOnMap = bOnMap;
	if (bOnMap)
	{
		// The map sits in a screen corner with no room to flick outward, so the wheel opens round the cursor, pushed on screen.
		const float R = (WheelOuter + 36.f) * GetHudScaleFactor();
		PingWheelCenter.X = FMath::Clamp(MouseRef.X, R, FMath::Max(R, RefSize.X - R));
		PingWheelCenter.Y = FMath::Clamp(MouseRef.Y, R, FMath::Max(R, RefSize.Y - R));
	}
	PingWheelTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	bPingWheelOpen = true;
}

void AKWHUD::DebugOpenPingWheel(int32 Sector)
{
	MouseRef = RefSize * 0.5f;
	OpenPingWheel();
	PingWheelTime -= 1.0;   // fully open
	if (Sector >= 0)
	{
		MouseRef = PingPressMouse + Dir(SectorAngle(Sector)) * (WheelOuter * GetHudScaleFactor() * 0.7f);
	}
}

int32 AKWHUD::PingHoverSector() const
{
	if (bPingWheelOnMap && (MouseRef - PingPressMouse).Size() < 12.f * GetHudScaleFactor())
	{
		return -1;     // not moved yet: a tap is a plain ping
	}
	const FVector2f D = MouseRef - (bPingWheelOnMap ? PingWheelCenter : PingPressMouse);
	if (D.Size() < WheelInner * GetHudScaleFactor())
	{
		return -1;
	}
	float A = FMath::Atan2(D.Y, D.X) + PI * 0.5f;     // 0 at the top, clockwise
	A = FMath::Fmod(A + 2.f * PI, 2.f * PI);
	return FMath::FloorToInt((A + PI / 8.f) / (PI / 4.f)) % KWPing::NumSectors;
}

int32 AKWHUD::ClosePingWheel()
{
	if (!bPingWheelOpen)
	{
		return -1;
	}
	bPingWheelOpen = false;
	const int32 S = PingHoverSector();
	return S < 0 ? (int32)EKWPing::Ping : (int32)KWPing::FromSector(S);
}

void AKWHUD::AddPing(uint8 Type, const FVector& Location, const FString& Who)
{
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	PingMarkers.RemoveAll([Now](const FPingMarker& M) { return Now - M.Time > PingLife; });
	if (PingMarkers.Num() >= 12)
	{
		PingMarkers.RemoveAt(0);
	}
	FPingMarker M;
	M.Type = Type;
	M.Location = Location;
	M.Who = Who;
	M.Time = Now;
	PingMarkers.Add(M);
}

// ---------------------------------------------------------------------------------------------------------------- icons
void AKWHUD::PaintPingIcon(FKWDraw& D, uint8 Type, FVector2f C, float S, const FLinearColor& Col)
{
	const float W = FMath::Max(1.4f, S * 0.11f);          // thin line weight
	auto P = [&](float X, float Y) { return C + FVector2f(X, Y) * S; };
	switch ((EKWPing)Type)
	{
	case EKWPing::Danger:      // triangle + exclamation
	{
		const FVector2f T[3] = { P(0, -0.62f), P(0.62f, 0.46f), P(-0.62f, 0.46f) };
		D.Stroke(T, 3, true, Col, W);
		D.Line(P(0, -0.22f), P(0, 0.12f), Col, W * 1.15f);
		D.Disc(P(0, 0.28f), W * 0.75f, Col);
		break;
	}
	case EKWPing::Attack:      // two crossed blades with guards
	{
		D.Line(P(-0.55f, 0.55f), P(0.5f, -0.5f), Col, W);
		D.Line(P(0.55f, 0.55f), P(-0.5f, -0.5f), Col, W);
		D.Line(P(-0.62f, 0.28f), P(-0.28f, 0.62f), Col, W);
		D.Line(P(0.62f, 0.28f), P(0.28f, 0.62f), Col, W);
		break;
	}
	case EKWPing::OnMyWay:     // double chevron forward
	{
		const FVector2f A[3] = { P(-0.55f, -0.5f), P(-0.05f, 0), P(-0.55f, 0.5f) };
		const FVector2f B[3] = { P(0.0f, -0.5f), P(0.5f, 0), P(0.0f, 0.5f) };
		D.Stroke(A, 3, false, Col, W);
		D.Stroke(B, 3, false, Col, W);
		break;
	}
	case EKWPing::Assist:      // shield with a plus
	{
		const FVector2f Sh[6] = { P(0, -0.62f), P(0.52f, -0.42f), P(0.46f, 0.12f), P(0, 0.62f), P(-0.46f, 0.12f), P(-0.52f, -0.42f) };
		D.Stroke(Sh, 6, true, Col, W);
		D.Line(P(0, -0.25f), P(0, 0.25f), Col, W);
		D.Line(P(-0.22f, 0), P(0.22f, 0), Col, W);
		break;
	}
	case EKWPing::Objective:   // banner on a pole
	{
		D.Line(P(-0.4f, -0.62f), P(-0.4f, 0.62f), Col, W);
		const FVector2f F[4] = { P(-0.4f, -0.58f), P(0.55f, -0.38f), P(-0.4f, -0.08f), P(-0.4f, -0.58f) };
		D.Stroke(F, 4, false, Col, W);
		D.Line(P(-0.62f, 0.62f), P(-0.18f, 0.62f), Col, W);
		break;
	}
	case EKWPing::Retreat:     // double chevron back
	{
		const FVector2f A[3] = { P(0.55f, -0.5f), P(0.05f, 0), P(0.55f, 0.5f) };
		const FVector2f B[3] = { P(0.0f, -0.5f), P(-0.5f, 0), P(0.0f, 0.5f) };
		D.Stroke(A, 3, false, Col, W);
		D.Stroke(B, 3, false, Col, W);
		break;
	}
	case EKWPing::Missing:     // question mark
	{
		D.TextScaled(TEXT("?"), C.X, C.Y, 1.f, Font(TEXT("Black"), S * 1.05f), Col);
		break;
	}
	case EKWPing::Vision:      // eye
	{
		FVector2f Up[9], Dn[9];
		for (int32 I = 0; I < 9; ++I)
		{
			const float T = -0.66f + 1.32f * I / 8.f;
			const float H = 0.38f * (1.f - (T / 0.66f) * (T / 0.66f));
			Up[I] = P(T, -H);
			Dn[I] = P(T, H);
		}
		D.Stroke(Up, 9, false, Col, W);
		D.Stroke(Dn, 9, false, Col, W);
		D.Ring(C, S * 0.17f - W * 0.5f, S * 0.17f + W * 0.5f, Col);
		D.Disc(C, S * 0.07f, Col);
		break;
	}
	default:                   // plain ping: location diamond with a dot
	{
		const FVector2f Dm[4] = { P(0, -0.6f), P(0.42f, 0), P(0, 0.6f), P(-0.42f, 0) };
		D.Stroke(Dm, 4, true, Col, W);
		D.Disc(C, S * 0.12f, Col);
		break;
	}
	}
}

// ---------------------------------------------------------------------------------------------------------------- wheel
void AKWHUD::PaintPingWheel(FKWDraw& D)
{
	const float K = GetHudScaleFactor();
	const FVector2f C = PingWheelCenter;
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	const float Open = FMath::Clamp(float(Now - PingWheelTime) / 0.12f, 0.f, 1.f);      // quick pop-in
	const float Ease = 1.f - (1.f - Open) * (1.f - Open);
	const float Ro = WheelOuter * K * (0.85f + 0.15f * Ease);
	const float Ri = WheelInner * K * (0.85f + 0.15f * Ease);
	const float A = Ease;
	const int32 Hover = PingHoverSector();
	const FLinearColor Line = WithA(Cyan, 0.85f * A);
	const FLinearColor Faint = WithA(Cyan, 0.28f * A);

	// glass body
	D.Disc(C, Ro, WithA(NavyDeep, 0.80f * A), 96);
	D.Ring(C, Ri, Ro, WithA(Navy, 0.35f * A), 0.f, 2.f * PI, 96);
	// hovered slice in its own colour
	if (Hover >= 0)
	{
		const FLinearColor HC = KWPing::Color(KWPing::FromSector(Hover));
		const float A0 = SectorAngle(Hover) - PI / 8.f, A1 = SectorAngle(Hover) + PI / 8.f;
		D.Ring(C, Ri + 2.f * K, Ro - 2.f * K, WithA(HC, 0.22f * A), A0, A1, 24);
		D.Ring(C, Ro - 4.f * K, Ro - 1.f * K, WithA(HC, 0.95f * A), A0, A1, 24);
	}
	// thin border lines: double outer rim, inner rim, spokes with small diamonds at the rim
	D.Ring(C, Ro - 0.8f * K, Ro + 0.8f * K, Line, 0.f, 2.f * PI, 120);
	D.Ring(C, Ro + 5.f * K, Ro + 5.8f * K, Faint, 0.f, 2.f * PI, 120);
	D.Ring(C, Ri - 0.7f * K, Ri + 0.7f * K, Line, 0.f, 2.f * PI, 72);
	for (int32 S = 0; S < KWPing::NumSectors; ++S)
	{
		const FVector2f U = Dir(SectorAngle(S) + PI / 8.f);
		D.Line(C + U * (Ri + 4.f * K), C + U * (Ro - 4.f * K), Faint, 1.f * K);
		D.Diamond(C + U * (Ro + 5.4f * K), 3.2f * K, WithA(Cyan, 0.7f * A));
	}
	// icons
	for (int32 S = 0; S < KWPing::NumSectors; ++S)
	{
		const EKWPing T = KWPing::FromSector(S);
		const bool bHot = S == Hover;
		const FLinearColor Col = bHot ? KWPing::Color(T) : WithA(Lerp(KWPing::Color(T), White, 0.25f), 0.78f * A);
		const float Size = (bHot ? 30.f : 25.f) * K;
		PaintPingIcon(D, (uint8)T, C + Dir(SectorAngle(S)) * ((Ri + Ro) * 0.5f + 4.f * K), Size, WithA(Col, Col.A * A));
	}
	// centre: chosen label
	const EKWPing Sel = Hover < 0 ? EKWPing::Ping : KWPing::FromSector(Hover);
	const FLinearColor SC = KWPing::Color(Sel);
	D.Disc(C, Ri - 2.f * K, WithA(Ink, 0.55f * A), 64);
	PaintPingIcon(D, (uint8)Sel, C + FVector2f(0, -15.f * K), 18.f * K, WithA(SC, A));
	const FString Lbl = KWPing::Label(Sel);
	const FSlateFontInfo F = D.FitFont(Lbl, Font(TEXT("BoldCondensed"), 13.f * K), (Ri - 8.f * K) * 2.f);
	D.TextV(Lbl, C.X, C.Y + 14.f * K, F, WithA(SC, A), EAlign::Center);
	if (bPingWheelOnMap)
	{
		// the chosen map spot stays marked under the wheel
		D.Ring(PingPressMouse, 5.f * K, 6.6f * K, WithA(White, 0.9f * A));
		D.Disc(PingPressMouse, 2.f * K, WithA(SC, A));
	}
	// tether from the centre toward the cursor
	if (Hover >= 0 && !bPingWheelOnMap)
	{
		const FVector2f Dv = MouseRef - PingPressMouse;
		const float Len = FMath::Min(Dv.Size(), Ro);
		if (Len > Ri)
		{
			D.Line(C + Dv.GetSafeNormal() * Ri, C + Dv.GetSafeNormal() * Len, WithA(SC, 0.5f * A), 1.2f * K);
		}
	}
	D.TextV(TEXT("Release to ping  |  centre = PING"), C.X, C.Y + Ro + 22.f * K, Font(TEXT("Medium"), 10.f * K), WithA(Silver, 0.75f * A), EAlign::Center);
}

// ---------------------------------------------------------------------------------------------------------------- markers
void AKWHUD::PaintPingMarkers(FKWDraw& D)
{
	if (PingMarkers.Num() == 0)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	PingMarkers.RemoveAll([Now](const FPingMarker& M) { return Now - M.Time > PingLife; });
	const float K = GetHudScaleFactor();
	const bool bMinimap = MinimapRect.GetSize().X > 4.f;

	for (const FPingMarker& M : PingMarkers)
	{
		const float Age = float(Now - M.Time);
		const float Fade = FMath::Clamp((PingLife - Age) / 0.6f, 0.f, 1.f) * FMath::Clamp(Age / 0.08f, 0.f, 1.f);
		const FLinearColor Col = KWPing::Color((EKWPing)M.Type);
		const float Pulse = FMath::Fmod(Age, 1.0f);                 // one expanding ring per second

		// world badge, held on screen edges when the spot is off screen
		FVector2f P;
		if (Project(M.Location + FVector(0, 0, 60), P))
		{
			const float Pad = 34.f * K;
			const bool bOff = P.X < Pad || P.X > D.Size.X - Pad || P.Y < Pad || P.Y > D.Size.Y - Pad;
			P.X = FMath::Clamp(P.X, Pad, D.Size.X - Pad);
			P.Y = FMath::Clamp(P.Y, Pad, D.Size.Y - Pad);
			const float Pop = Age < 0.18f ? 1.f + 0.6f * (1.f - Age / 0.18f) : 1.f;
			const float R = 22.f * K * Pop;
			if (!bOff)
			{
				// ground anchor line and pulse ring
				FVector2f G;
				if (Project(M.Location, G))
				{
					D.Line(G, P + FVector2f(0, R), WithA(Col, 0.55f * Fade), 1.2f * K);
					D.Ring(G, 0.f + 30.f * K * Pulse, 1.4f * K + 30.f * K * Pulse, WithA(Col, (1.f - Pulse) * 0.8f * Fade));
				}
			}
			D.Ring(P, R + 8.f * K * Pulse, R + 9.f * K * Pulse + 1.2f * K, WithA(Col, (1.f - Pulse) * 0.7f * Fade));
			D.Disc(P, R, WithA(NavyDeep, 0.82f * Fade), 48);
			D.Ring(P, R - 0.8f * K, R + 0.8f * K, WithA(Col, 0.95f * Fade), 0.f, 2.f * PI, 48);
			PaintPingIcon(D, M.Type, P, 15.f * K, WithA(Col, Fade));
			if (!M.Who.IsEmpty())
			{
				D.TextV(M.Who, P.X, P.Y + R + 11.f * K, Font(TEXT("Bold"), 10.f * K, 1.f), WithA(White, 0.9f * Fade), EAlign::Center);
			}
		}

		// minimap blip
		if (bMinimap)
		{
			const FVector2f Q = WorldToMinimap(M.Location);
			if (MinimapRect.IsInside(Q))
			{
				D.Ring(Q, 4.f * K + 14.f * K * Pulse, 5.2f * K + 14.f * K * Pulse, WithA(Col, (1.f - Pulse) * 0.9f * Fade));
				D.Diamond(Q, 5.f * K, WithA(Col, Fade));
			}
		}
	}
}
