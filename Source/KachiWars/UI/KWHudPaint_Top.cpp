// Kachi Wars HUD — tactical minimap, top broadcast scoreboard (kills / kill limit / clock / day-night / team strips),
// kill feed, announcer banners and toasts.
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "KWFogOfWar.h"
#include "KWMinion.h"
#include "KWTeleportPad.h"
#include "KWGoalZone.h"
#include "KWEnergyOrb.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

using namespace KWUI;

// ------------------------------------------------------------------------------------------------------------ arena

void AKWHUD::GatherArena()
{
	bArenaGathered = true;
	MapMarkers.Reset();
	FKWArenaMarkers M;
	M.Gather(GetWorld());
	const FString LvlName = UGameplayStatics::GetCurrentLevelName(this, true);
	const AKWGameState* GSGather = GetKWGameState();
	bIsThreeLaneMap = M.Points.Contains(TEXT("KW.Map.ThreeLane")) || LvlName.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase);
	bIsTropicalMap = !bIsThreeLaneMap && (M.Points.Contains(TEXT("KW.Map.Tropical")) || M.Points.Contains(TEXT("KW.Goal.Red.Top1"))
		|| LvlName.Contains(TEXT("Tropical"), ESearchCase::IgnoreCase) || (GSGather && GSGather->IsUniteMode()));
	bIsSkybridgeMap = !bIsThreeLaneMap && !bIsTropicalMap && (M.Points.Contains(TEXT("KW.Map.Skybridge")) || LvlName.Contains(TEXT("Skybridge"), ESearchCase::IgnoreCase));
	FVector Min = FVector::ZeroVector, Max = FVector::ZeroVector;
	if (bIsTropicalMap)
	{
		// Exact ±76 m × ±55.27 m keeps 1:1 isotropic aspect inside the 308×224 minimap so the 140 m × 84 m Tropical Coastal Island Oval sits cleanly framed by turquoise ocean!
		ArenaBounds = FBox2D(FVector2D(-7600.0, -5527.0), FVector2D(7600.0, 5527.0));
	}
	else if (bIsSkybridgeMap)
	{
		// Exact ±70 m × ±50.9 m keeps 1:1 isotropic aspect inside the 308×224 minimap so the 132 m × 24 m floating skybridge runs sleekly across the sky-cloud backdrop!
		ArenaBounds = FBox2D(FVector2D(-7000.0, -5090.0), FVector2D(7000.0, 5090.0));
	}
	else if (M.Get(TEXT("KW.CameraBounds.Min"), Min) && M.Get(TEXT("KW.CameraBounds.Max"), Max))
	{
		// camera bounds are ±54 x ±38 m on L_Arena (minimap ±55 x ±40 m = exact 308:224 isotropic aspect) or ±76 x ±76 m on L_Arena_3Lane
		const double PadX = bIsThreeLaneMap ? 200.0 : 100.0;
		const double PadY = 200.0;
		ArenaBounds = FBox2D(FVector2D(FMath::Min(Min.X, Max.X) - PadX, FMath::Min(Min.Y, Max.Y) - PadY),
			FVector2D(FMath::Max(Min.X, Max.X) + PadX, FMath::Max(Min.Y, Max.Y) + PadY));
	}
	else if (bIsThreeLaneMap)
	{
		ArenaBounds = FBox2D(FVector2D(-7800.0, -7800.0), FVector2D(7800.0, 7800.0));
	}
	M.Get(TEXT("KW.Fountain.Red"), FountainRed);
	M.Get(TEXT("KW.Fountain.Blue"), FountainBlue);
	for (const TPair<FString, FVector>& P : M.Points)
	{
		FMapMarker Mk;
		Mk.P = FVector2D(P.Value.X, P.Value.Y);
		const FString& Tag = P.Key;
		if (Tag.StartsWith(TEXT("KW.Camp.")) || Tag.StartsWith(TEXT("KW.Camp3L.")))
		{
			Mk.Type = 1;
			const FString Id = Tag;
			// T1 small/scouts/spiders, T2 med/large/bandits/bruisers/golems, T3/T4 ancients (spec §6 tier colours)
			Mk.Color = Id.Contains(TEXT("Ancient")) ? Hex(TEXT("F97316"))
				: (Id.Contains(TEXT("Small")) || Id.Contains(TEXT("Scout")) || Id.Contains(TEXT("Spider"))) ? Hex(TEXT("22C55E")) : Hex(TEXT("FACC15"));
		}
		else if (Tag.StartsWith(TEXT("KW.Boss.")))
		{
			if (Tag == TEXT("KW.Boss.Calamity"))
			{
				continue; // legacy center validation marker (no boss pit at origin)
			}
			Mk.Type = 2;
			Mk.Color = P.Value.Y < -100.f ? Violet : (P.Value.Y > 100.f ? Hex(TEXT("FF5A1F")) : Hex(TEXT("E879F9")));
		}
		else if (Tag.StartsWith(TEXT("KW.Rune.")))
		{
			Mk.Type = 3; Mk.Color = Cyan;
		}
		else if (Tag.StartsWith(TEXT("KW.SecretShop.")))
		{
			Mk.Type = 4; Mk.Color = Hex(TEXT("C084FC"));
		}
		else if (Tag.StartsWith(TEXT("KW.Turret.")) || Tag.StartsWith(TEXT("KW.Tower.")))
		{
			Mk.Type = 5; Mk.Color = Tag.Contains(TEXT(".Blue.")) ? Blue : Red;
		}
		else if (Tag.StartsWith(TEXT("KW.Fountain.")))
		{
			Mk.Type = 6; Mk.Color = Emerald;
		}
		else if (Tag.StartsWith(TEXT("KW.Teleport.")))
		{
			Mk.Type = 7; Mk.Color = Tag.Contains(TEXT(".Blue.")) ? Blue : Red;
		}
		else if (Tag.StartsWith(TEXT("KW.Shop.")))
		{
			Mk.Type = 8; Mk.Color = Gold;
		}
		else
		{
			continue;
		}
		MapMarkers.Add(Mk);
	}
}

FVector2f AKWHUD::WorldToMinimap(const FVector& W) const
{
	const FVector2D Sz = ArenaBounds.GetSize();
	const float U = (float)((W.X - ArenaBounds.Min.X) / FMath::Max(1.0, Sz.X));
	const float V = (float)((W.Y - ArenaBounds.Min.Y) / FMath::Max(1.0, Sz.Y));
	return FVector2f(FMath::Lerp(MinimapRect.Min.X, MinimapRect.Max.X, U), FMath::Lerp(MinimapRect.Min.Y, MinimapRect.Max.Y, V));
}

FVector AKWHUD::MinimapToWorld(FVector2f P) const
{
	const FVector2f S = MinimapRect.GetSize();
	const double U = (P.X - MinimapRect.Min.X) / FMath::Max(1.f, S.X);
	const double V = (P.Y - MinimapRect.Min.Y) / FMath::Max(1.f, S.Y);
	return FVector(FMath::Lerp(ArenaBounds.Min.X, ArenaBounds.Max.X, U), FMath::Lerp(ArenaBounds.Min.Y, ArenaBounds.Max.Y, V), 0.0);
}

// ---------------------------------------------------------------------------------------------------------- minimap

void AKWHUD::PaintMinimap(FKWDraw& D)
{
	const AKWGameState* GS = GetKWGameState();
	const bool bTropicalNow = bIsTropicalMap || (GS && GS->IsUniteMode());
	if (bTropicalNow && !bIsTropicalMap)
	{
		bIsTropicalMap = true;
		ArenaBounds = FBox2D(FVector2D(-7600.0, -5527.0), FVector2D(7600.0, 5527.0));
	}
	const int32 BaseL = D.L;
	const float MW = 308.f, MH = 224.f;
	const float PW = MW + 20.f, PH = MH + 40.f;
	const float PX = 12.f, PY = D.Size.Y - PH - 10.f;
	DrawPanel(D, PX, PY, PW, PH, 12.f, bTropicalNow ? Gold : Cyan, false);
	MinimapRect = FBox2f(FVector2f(PX + 10.f, PY + 30.f), FVector2f(PX + 10.f + MW, PY + 30.f + MH));
	auto M = [&](float Xm, float Ym) { return WorldToMinimap(FVector(Xm * 100.f, Ym * 100.f, 0.f)); };

	// ---- deck outline (Tropical Unite Island Oval, 3-Lane Cyber Rift, Skybridge ARAM, OR Classic Coliseum) ----
	if (bTropicalNow)
	{
		const float MinX = MinimapRect.Min.X, MinY = MinimapRect.Min.Y;
		auto MakeOval = [&](float Cx, float Cy, float Rx, float Ry, int32 N, TArray<FVector2f, TInlineAllocator<48>>& Out)
		{
			Out.Reset();
			for (int32 I = 0; I < N; ++I)
			{
				const float Ang = (2.f * PI * I) / (float)N;
				Out.Add(M(Cx + FMath::Cos(Ang) * Rx, Cy + FMath::Sin(Ang) * Ry));
			}
		};
		auto MakeHalfOval = [&](float Rx, float Ry, bool bRightHalf, int32 Steps, TArray<FVector2f, TInlineAllocator<32>>& Out)
		{
			Out.Reset();
			const float A0 = bRightHalf ? (-PI * 0.5f) : (PI * 0.5f);
			const float A1 = bRightHalf ? (PI * 0.5f) : (PI * 1.5f);
			for (int32 I = 0; I <= Steps; ++I)
			{
				const float Ang = FMath::Lerp(A0, A1, (float)I / (float)Steps);
				Out.Add(M(FMath::Cos(Ang) * Rx, FMath::Sin(Ang) * Ry));
			}
		};

		// 1) Deep coastal Pacific navy-teal ocean border + calm reef lagoon + muted beach cove
		D.RectGradV(MinX, MinY, MW, MH * 0.55f, Hex(TEXT("06253A")), Hex(TEXT("0B3C54")));
		D.RectGradV(MinX, MinY + MH * 0.55f, MW, MH * 0.45f, Hex(TEXT("0B3C54")), Hex(TEXT("072B42")));
		// Gentle coastal wave shimmer accents
		for (int32 WIdx = 0; WIdx < 4; ++WIdx)
		{
			const float Wy = (WIdx < 2) ? (-46.5f - WIdx * 4.0f) : (46.0f + (WIdx - 2) * 3.8f);
			D.Line(M(-66.f, Wy), M(-24.f, Wy), Hex(TEXT("38BDF8"), 0.14f), 1.0f);
			D.Line(M(24.f, Wy), M(66.f, Wy), Hex(TEXT("38BDF8"), 0.14f), 1.0f);
		}
		// South beach cove warm sandbar along bottom (+Y)
		{
			TArray<FVector2f, TInlineAllocator<48>> BeachPts;
			for (int32 I = 0; I <= 14; ++I)
			{
				const float Frac = (float)I / 14.f;
				const float Ang = FMath::Lerp(PI * 0.15f, PI * 0.85f, Frac);
				BeachPts.Add(M(FMath::Cos(Ang) * 44.f, 22.f + FMath::Sin(Ang) * 28.f));
			}
			D.Poly(BeachPts.GetData(), BeachPts.Num(), Hex(TEXT("8C724A"), 0.50f), true);
		}
		// Subtle lagoon halo around island
		TArray<FVector2f, TInlineAllocator<48>> OvalPts;
		MakeOval(0.f, 0.f, 73.2f, 45.2f, 40, OvalPts);
		D.Poly(OvalPts.GetData(), OvalPts.Num(), Hex(TEXT("0EA5E9"), 0.18f), true);

		// 2) Sleek PC Worth Navy-Steel stadium outer rim (Rx=70 m, Ry=42 m)
		MakeOval(0.f, 0.f, 70.0f, 42.0f, 40, OvalPts);
		D.Poly(OvalPts.GetData(), OvalPts.Num(), Hex(TEXT("182C46"), 0.98f), true);
		D.Stroke(OvalPts.GetData(), OvalPts.Num(), true, Hex(TEXT("4B6B94"), 0.90f), 1.6f);

		// 3) Split Curved Lanes — PC Worth Crimson Red Left (X<=0) vs PC Worth Navy Blue Right (X>=0)
		TArray<FVector2f, TInlineAllocator<32>> HalfPts;
		MakeHalfOval(64.5f, 38.2f, false, 20, HalfPts);
		D.Poly(HalfPts.GetData(), HalfPts.Num(), Hex(TEXT("8F1922"), 0.96f), false);
		MakeHalfOval(64.5f, 38.2f, true, 20, HalfPts);
		D.Poly(HalfPts.GetData(), HalfPts.Num(), Hex(TEXT("14366B"), 0.96f), false);

		// Subtle inner lane road highlight band (centerline ~54 x 30.5 m)
		MakeHalfOval(58.5f, 33.8f, false, 20, HalfPts);
		D.Stroke(HalfPts.GetData(), HalfPts.Num(), false, Hex(TEXT("F87171"), 0.44f), 2.2f);
		MakeHalfOval(58.5f, 33.8f, true, 20, HalfPts);
		D.Stroke(HalfPts.GetData(), HalfPts.Num(), false, Hex(TEXT("38BDF8"), 0.44f), 2.2f);

		// 4) Recessed Central Jungle Basin (Rx=47.0 m, Ry=24.2 m) — Deep Forest Grass Left / Rich Loam Soil Right
		MakeHalfOval(47.2f, 24.4f, false, 18, HalfPts);
		D.Poly(HalfPts.GetData(), HalfPts.Num(), Hex(TEXT("17452B"), 0.96f), false);
		MakeHalfOval(47.2f, 24.4f, true, 18, HalfPts);
		D.Poly(HalfPts.GetData(), HalfPts.Num(), Hex(TEXT("523D24"), 0.96f), false);
		MakeOval(0.f, 0.f, 47.2f, 24.4f, 36, OvalPts);
		D.Stroke(OvalPts.GetData(), OvalPts.Num(), true, Hex(TEXT("0A192A"), 0.78f), 1.3f);

		// Central dividing meridian & mid jungle cross-trails
		D.Line(M(0.f, -38.2f), M(0.f, 38.2f), Hex(TEXT("E2E8F0"), 0.34f), 1.0f);
		D.Line(M(-46.f, 0.f), M(46.f, 0.f), Hex(TEXT("A7F3D0"), 0.16f), 1.8f);

		// 5) 4 Raised Turquoise Water Platforms at (±20.0, ±11.2) m
		static const FVector2f WaterPlats[4] = {
			{ -20.0f, -11.2f }, { 20.0f, -11.2f }, { -20.0f, 11.2f }, { 20.0f, 11.2f }
		};
		for (const FVector2f& WP : WaterPlats)
		{
			const FVector2f PA = M(WP.X - 4.4f, WP.Y - 2.6f), PB = M(WP.X + 4.4f, WP.Y + 2.6f);
			D.Chamfer(PA.X, PA.Y, PB.X - PA.X, PB.Y - PA.Y, 3.5f, 3.5f, 3.5f, 3.5f, Hex(TEXT("0EA5E9"), 0.76f));
			D.ChamferStroke(PA.X, PA.Y, PB.X - PA.X, PB.Y - PA.Y, 3.5f, 3.5f, 3.5f, 3.5f, Hex(TEXT("7DD3FC"), 0.92f), 1.0f);
		}

		// 6) West (Red) & East (Blue) Team Base Domes (±56.5, 0) + Base Jump Pad rings
		{
			const FVector2f RedBase = M(-56.5f, 0.f);
			const FVector2f BlueBase = M(56.5f, 0.f);
			const float BaseR = FMath::Abs(M(-45.3f, 0.f).X - RedBase.X);
			D.Disc(RedBase, BaseR, Hex(TEXT("7F1D1D"), 0.85f), 20);
			D.Ring(RedBase, BaseR - 1.8f, BaseR, Hex(TEXT("FF5A5F"), 0.92f), 0.f, 2.f * PI, 20);
			D.Disc(BlueBase, BaseR, Hex(TEXT("1E3A8A"), 0.85f), 20);
			D.Ring(BlueBase, BaseR - 1.8f, BaseR, Hex(TEXT("38BDF8"), 0.92f), 0.f, 2.f * PI, 20);
			// Jump Pad launch rings inside each team's base
			const AKWArenaDirector* DirJP = GetArenaDirector();
			const FVector RedPadW = DirJP ? DirJP->GetJumpPadLocationForTeam(KWTeam::Red) : FVector(-5150.f, 0.f, 0.f);
			const FVector BluePadW = DirJP ? DirJP->GetJumpPadLocationForTeam(KWTeam::Blue) : FVector(5150.f, 0.f, 0.f);
			const FVector2f RedPadP = RedPadW.IsNearlyZero() ? M(-51.5f, 0.f) : WorldToMinimap(RedPadW);
			const FVector2f BluePadP = BluePadW.IsNearlyZero() ? M(51.5f, 0.f) : WorldToMinimap(BluePadW);
			D.Ring(RedPadP, 2.4f, 4.0f, Gold, 0.f, 2.f * PI, 14);
			D.Disc(RedPadP, 1.5f, White, 10);
			D.Ring(BluePadP, 2.4f, 4.0f, Cyan, 0.f, 2.f * PI, 14);
			D.Disc(BluePadP, 1.5f, White, 10);
		}

		// 7) 16 Emerald Tall Grass Stealth Zones (live Fow->GetGrassZones() with canonical 16-zone fallback)
		{
			const FLinearColor GrassFill = Hex(TEXT("10B981"), 0.88f);
			const FLinearColor GrassRim = Hex(TEXT("6EE7B7"), 0.92f);
			const AKWFogOfWarManager* FowG = AKWFogOfWarManager::Get(GetWorld());
			if (FowG && FowG->GetGrassZones().Num() > 0)
			{
				for (const FKWStealthGrassZone& Z : FowG->GetGrassZones())
				{
					const float RxM = (Z.IsEllipse() ? Z.RadiusX : Z.RadiusCm) / 100.f;
					const float RyM = (Z.IsEllipse() ? Z.RadiusY : Z.RadiusCm) / 100.f;
					const float CxM = (float)Z.Center.X / 100.f;
					const float CyM = (float)Z.Center.Y / 100.f;
					const float HalfX = FMath::Clamp(RxM, 2.2f, 5.5f);
					const float HalfY = FMath::Clamp(RyM, 1.8f, 4.2f);
					const FVector2f GA = M(CxM - HalfX, CyM - HalfY), GB = M(CxM + HalfX, CyM + HalfY);
					D.Chamfer(GA.X, GA.Y, GB.X - GA.X, GB.Y - GA.Y, 2.5f, 2.5f, 2.5f, 2.5f, GrassFill);
					D.ChamferStroke(GA.X, GA.Y, GB.X - GA.X, GB.Y - GA.Y, 2.5f, 2.5f, 2.5f, 2.5f, GrassRim, 0.75f);
				}
			}
			else
			{
				static const FVector2f GrassQuads[4] = {
					{ 9.6f, 7.3f }, { 12.2f, 21.0f }, { 36.5f, 12.8f }, { 32.5f, 6.1f }
				};
				for (const FVector2f& Q : GrassQuads)
				{
					for (int32 Sx = -1; Sx <= 1; Sx += 2)
					{
						for (int32 Sy = -1; Sy <= 1; Sy += 2)
						{
							const FVector2f GA = M(Sx * Q.X - 3.0f, Sy * Q.Y - 2.0f);
							const FVector2f GB = M(Sx * Q.X + 3.0f, Sy * Q.Y + 2.0f);
							D.Chamfer(GA.X, GA.Y, GB.X - GA.X, GB.Y - GA.Y, 2.5f, 2.5f, 2.5f, 2.5f, GrassFill);
							D.ChamferStroke(GA.X, GA.Y, GB.X - GA.X, GB.Y - GA.Y, 2.5f, 2.5f, 2.5f, 2.5f, GrassRim, 0.75f);
						}
					}
				}
			}
		}

		// 8) PC Worth Center Legendary Pit at (0, 0) (R = 9.2 m)
		{
			const FVector2f CenterP = M(0.f, 0.f);
			const float PitR = FMath::Abs(M(9.2f, 0.f).X - CenterP.X);
			D.Disc(CenterP, PitR, Hex(TEXT("0B1E32"), 0.94f), 24);
			D.Ring(CenterP, PitR - 1.8f, PitR + 0.4f, Gold, 0.f, 2.f * PI, 24);
			D.Ring(CenterP, PitR * 0.62f, PitR * 0.68f, WithA(Cyan, 0.65f), 0.f, 2.f * PI, 18);
			if (BrandMark)
			{
				const float LogoW = 16.f;
				const float LogoH = LogoW * 515.f / 576.f;
				D.Image(BrandBrush, CenterP.X - LogoW * 0.5f, CenterP.Y - LogoH * 0.5f, LogoW, LogoH, FLinearColor(1.f, 1.f, 1.f, 0.88f));
			}
		}

		// Subtle Top & Bot Objective Pit rings at (0, -27.5) and (0, +27.5)
		{
			const FVector2f TopPit = M(0.f, -27.5f), BotPit = M(0.f, 27.5f);
			D.Disc(TopPit, 5.2f, Hex(TEXT("082238"), 0.78f), 14);
			D.Ring(TopPit, 4.4f, 5.6f, Hex(TEXT("38BDF8"), 0.75f), 0.f, 2.f * PI, 14);
			D.Disc(BotPit, 5.2f, Hex(TEXT("2A1708"), 0.78f), 14);
			D.Ring(BotPit, 4.4f, 5.6f, Hex(TEXT("FB923C"), 0.75f), 0.f, 2.f * PI, 14);
		}

		D.ChamferStroke(MinX, MinY, MW, MH, 2.f, 2.f, 2.f, 2.f, Hex(TEXT("38BDF8"), 0.80f), 1.4f);
	}
	else if (bIsThreeLaneMap)
	{
		const float Hx = (float)ArenaBounds.Max.X / 100.f, Hy = (float)ArenaBounds.Max.Y / 100.f;
		D.RectGradV(MinimapRect.Min.X, MinimapRect.Min.Y, MW, MH, Hex(TEXT("0B2338")), Hex(TEXT("071726")));
		// subtle cyber grid
		for (float Gx = -60.f; Gx <= 60.f; Gx += 20.f)
		{
			D.Line(M(Gx, -Hy), M(Gx, Hy), Hex(TEXT("22618A"), 0.14f), 0.7f);
		}
		for (float Gy = -60.f; Gy <= 60.f; Gy += 20.f)
		{
			D.Line(M(-Hx, Gy), M(Hx, Gy), Hex(TEXT("22618A"), 0.14f), 0.7f);
		}
		// Diagonal plasma-coolant river (NW -> SE)
		D.Line(M(-68.f, -68.f), M(68.f, 68.f), WithA(Cyan, 0.24f), 11.f);
		D.Line(M(-68.f, -68.f), M(68.f, 68.f), WithA(Hex(TEXT("38BDF8")), 0.65f), 3.f);
		// Three main lanes (Top, Mid, Bot)
		const FLinearColor LaneCol = Hex(TEXT("64748B"), 0.55f);
		const FLinearColor LaneTrim = WithA(Cyan, 0.35f);
		// Top lane: Red base -> (-62, -62) -> Blue base
		D.Line(M(-62.f, 52.f), M(-62.f, -62.f), LaneCol, 6.f);
		D.Line(M(-62.f, -62.f), M(52.f, -62.f), LaneCol, 6.f);
		// Mid lane: diagonal SW -> NE
		D.Line(M(-52.f, 52.f), M(52.f, -52.f), LaneCol, 6.f);
		D.Line(M(-52.f, 52.f), M(52.f, -52.f), LaneTrim, 1.4f);
		// Bot lane: Red base -> (+62, +62) -> Blue base
		D.Line(M(-52.f, 62.f), M(62.f, 62.f), LaneCol, 6.f);
		D.Line(M(62.f, 62.f), M(62.f, -52.f), LaneCol, 6.f);
		// Bottom-Left Red/Radiant Citadel Base & Top-Right Blue/Dire Citadel Base
		{
			const FVector2f RA = M(-75.f, 40.f), RB = M(-40.f, 75.f);
			D.Chamfer(FMath::Min(RA.X, RB.X), FMath::Min(RA.Y, RB.Y), FMath::Abs(RB.X - RA.X), FMath::Abs(RB.Y - RA.Y), 4.f, 4.f, 4.f, 4.f, WithA(Red, 0.26f));
			D.ChamferStroke(FMath::Min(RA.X, RB.X), FMath::Min(RA.Y, RB.Y), FMath::Abs(RB.X - RA.X), FMath::Abs(RB.Y - RA.Y), 4.f, 4.f, 4.f, 4.f, WithA(Red, 0.90f), 1.3f);
			const FVector2f BA = M(40.f, -75.f), BB = M(75.f, -40.f);
			D.Chamfer(FMath::Min(BA.X, BB.X), FMath::Min(BA.Y, BB.Y), FMath::Abs(BB.X - BA.X), FMath::Abs(BB.Y - BA.Y), 4.f, 4.f, 4.f, 4.f, WithA(Blue, 0.26f));
			D.ChamferStroke(FMath::Min(BA.X, BB.X), FMath::Min(BA.Y, BB.Y), FMath::Abs(BB.X - BA.X), FMath::Abs(BB.Y - BA.Y), 4.f, 4.f, 4.f, 4.f, WithA(Blue, 0.90f), 1.3f);
		}
		D.ChamferStroke(MinimapRect.Min.X, MinimapRect.Min.Y, MW, MH, 2.f, 2.f, 2.f, 2.f, Hex(TEXT("5C768A"), 0.9f), 1.4f);
	}
	else if (bIsSkybridgeMap)
	{
		// Skybridge ARAM — high-altitude floating cyber skybridge running horizontally across sunlit silver-blue sky clouds!
		const float MinX = MinimapRect.Min.X, MinY = MinimapRect.Min.Y;
		// 1) Bright silver-blue high-altitude sky-cloud backdrop gradient
		D.RectGradV(MinX, MinY, MW, MH * 0.52f, Hex(TEXT("3E6082")), Hex(TEXT("6D93B5")));
		D.RectGradV(MinX, MinY + MH * 0.52f, MW, MH * 0.48f, Hex(TEXT("6D93B5")), Hex(TEXT("446688")));

		// Subtle sunlit cumulus cloud puffs above & below the floating bridge
		static const FVector3f CloudPuffs[] = {
			{ -50.f, -34.f, 22.f }, { -32.f, -38.f, 26.f }, { -14.f, -30.f, 20.f },
			{  18.f, -36.f, 24.f }, {  42.f, -31.f, 22.f }, {  56.f, -38.f, 18.f },
			{ -52.f,  34.f, 24.f }, { -26.f,  38.f, 27.f }, {   4.f,  32.f, 22.f },
			{  30.f,  37.f, 25.f }, {  52.f,  33.f, 21.f }
		};
		for (const FVector3f& CP : CloudPuffs)
		{
			const FVector2f CPos = M(CP.X, CP.Y);
			D.Disc(CPos, CP.Z, Hex(TEXT("DCEBF8"), 0.20f), 16);
			D.Disc(CPos + FVector2f(4.f, -3.f), CP.Z * 0.65f, Hex(TEXT("F0F7FF"), 0.16f), 14);
		}
		// Subtle floating Aerial Relay Citadel beacon at (+32 m, +44 m)
		{
			const FVector2f RelayP = M(32.f, 44.f);
			D.Disc(RelayP, 7.f, WithA(Cyan, 0.18f), 14);
			D.Ring(RelayP, 4.f, 5.5f, Hex(TEXT("243B55"), 0.72f), 0.f, 2.f * PI, 14);
			D.Disc(RelayP, 2.2f, WithA(Cyan, 0.85f), 10);
		}

		// 2) Cascading holographic cyan data-waterfalls pouring off North & South bridge edges (mid waterfalls on new extended wings)
		static const float NorthWF[3] = { -34.f, 2.f, 38.f };
		static const float NorthWFEdge[3] = { -12.f, -24.5f, -12.f };
		static const float SouthWF[3] = { -38.f, -2.f, 34.f };
		static const float SouthWFEdge[3] = { 12.f, 24.5f, 12.f };
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector2f NA = M(NorthWF[I] - 2.8f, NorthWFEdge[I] - 12.5f), NB = M(NorthWF[I] + 2.8f, NorthWFEdge[I]);
			D.RectGradV(NA.X, NA.Y, NB.X - NA.X, NB.Y - NA.Y, WithA(Cyan, 0.0f), WithA(Cyan, 0.50f));
			const FVector2f SA = M(SouthWF[I] - 2.8f, SouthWFEdge[I]), SB = M(SouthWF[I] + 2.8f, SouthWFEdge[I] + 12.5f);
			D.RectGradV(SA.X, SA.Y, SB.X - SA.X, SB.Y - SA.Y, WithA(Cyan, 0.50f), WithA(Cyan, 0.0f));
		}

		// 3) Floating bridge + extended Top & Bottom wings drop shadow over the cloud sea
		{
			const FVector2f SA = M(-65.5f, -12.f), SB = M(65.5f, 12.f);
			D.Chamfer(SA.X + 2.f, SA.Y + 4.f, SB.X - SA.X, SB.Y - SA.Y, 6.f, 6.f, 6.f, 6.f, Hex(TEXT("0B1726"), 0.44f));
			const FVector2f WA = M(-23.5f, -24.5f), WB = M(23.5f, 24.5f);
			D.Chamfer(WA.X + 2.f, WA.Y + 4.f, WB.X - WA.X, WB.Y - WA.Y, 10.f, 10.f, 10.f, 10.f, Hex(TEXT("0B1726"), 0.42f));
		}

		// 4) Chamfered dark-steel Skybridge deck (-65..+65 x -12..+12) + widened Nexus plazas (|X| in [48..65], ±13.2) + center brush alcoves
		const FLinearColor DeckDark = Hex(TEXT("182230"));
		const FLinearColor DeckMid = Hex(TEXT("223042"));
		const FLinearColor RailSteel = Hex(TEXT("7C97B2"));
		{
			const FVector2f DA = M(-65.f, -12.f), DB = M(65.f, 12.f);
			D.ChamferGradV(DA.X, DA.Y, DB.X - DA.X, DB.Y - DA.Y, 5.f, 5.f, 5.f, 5.f, DeckMid, DeckDark);
			// Extended Top (-Y) & Bottom (+Y) mid-battle flank wings matching DECK_HALF_TOP
			const FVector2f TopWing[4] = { M(-24.f, -12.f), M(-18.5f, -24.5f), M(18.5f, -24.5f), M(24.f, -12.f) };
			const FVector2f BotWing[4] = { M(-24.f,  12.f), M(-18.5f,  24.5f), M(18.5f,  24.5f), M(24.f,  12.f) };
			D.Poly(TopWing, 4, DeckMid, false);
			D.Poly(BotWing, 4, DeckDark, false);
			// Widened Red (West) & Blue (East) chamfered Nexus plazas (|X| in [48..65.5], ±13.2)
			const FVector2f RPA = M(-65.5f, -13.2f), RPB = M(-48.f, 13.2f);
			D.Chamfer(RPA.X, RPA.Y, RPB.X - RPA.X, RPB.Y - RPA.Y, 8.f, 3.f, 3.f, 8.f, DeckDark);
			D.Chamfer(RPA.X, RPA.Y, RPB.X - RPA.X, RPB.Y - RPA.Y, 8.f, 3.f, 3.f, 8.f, WithA(Red, 0.22f));
			const FVector2f BPA = M(48.f, -13.2f), BPB = M(65.5f, 13.2f);
			D.Chamfer(BPA.X, BPA.Y, BPB.X - BPA.X, BPB.Y - BPA.Y, 3.f, 8.f, 8.f, 3.f, DeckDark);
			D.Chamfer(BPA.X, BPA.Y, BPB.X - BPA.X, BPB.Y - BPA.Y, 3.f, 8.f, 8.f, 3.f, WithA(Cyan, 0.22f));

			// Subtle Red -> neutral -> Cyan deck energy wash
			const FVector2f WRA = M(-48.f, -11.5f), WRB = M(-14.f, 11.5f);
			D.RectGradH(WRA.X, WRA.Y, WRB.X - WRA.X, WRB.Y - WRA.Y, WithA(Hex(TEXT("FF4D2E")), 0.16f), WithA(Hex(TEXT("FF4D2E")), 0.0f));
			const FVector2f WBA = M(14.f, -11.5f), WBB = M(48.f, 11.5f);
			D.RectGradH(WBA.X, WBA.Y, WBB.X - WBA.X, WBB.Y - WBA.Y, WithA(Cyan, 0.0f), WithA(Cyan, 0.18f));

			// Subtle bridge expansion seams
			for (float Gx = -48.f; Gx <= 48.f; Gx += 12.f)
			{
				const float SeamY = FMath::Abs(Gx) <= 18.f ? 23.8f : 11.5f;
				D.Line(M(Gx, -SeamY), M(Gx, SeamY), Hex(TEXT("0A121D"), 0.55f), 0.8f);
			}

			// Metallic side parapet outline (full extended Top & Bottom silhouette)
			const FVector2f TopPerim[6] = { M(-48.f, -12.f), M(-24.f, -12.f), M(-18.5f, -24.5f), M(18.5f, -24.5f), M(24.f, -12.f), M(48.f, -12.f) };
			const FVector2f BotPerim[6] = { M(-48.f,  12.f), M(-24.f,  12.f), M(-18.5f,  24.5f), M(18.5f,  24.5f), M(24.f,  12.f), M(48.f,  12.f) };
			D.Stroke(TopPerim, 6, false, WithA(RailSteel, 0.90f), 1.5f);
			D.Stroke(BotPerim, 6, false, WithA(RailSteel, 0.90f), 1.5f);
			D.ChamferStroke(RPA.X, RPA.Y, RPB.X - RPA.X, RPB.Y - RPA.Y, 8.f, 3.f, 3.f, 8.f, WithA(Hex(TEXT("FF5A45")), 0.88f), 1.4f);
			D.ChamferStroke(BPA.X, BPA.Y, BPB.X - BPA.X, BPB.Y - BPA.Y, 3.f, 8.f, 8.f, 3.f, WithA(Cyan, 0.90f), 1.4f);
		}

		// 5) Glowing crimson-to-cyan circuit center rail + parallel lane trim lines
		{
			const FVector2f LRed = M(-52.f, 0.f), LMid = M(0.f, 0.f), LBlu = M(52.f, 0.f);
			D.RectGradH(LRed.X, LMid.Y - 1.3f, LMid.X - LRed.X, 2.6f, Hex(TEXT("FF4A2B"), 0.92f), Hex(TEXT("CBD5E1"), 0.72f));
			D.RectGradH(LMid.X, LMid.Y - 1.3f, LBlu.X - LMid.X, 2.6f, Hex(TEXT("CBD5E1"), 0.72f), Hex(TEXT("00E5FF"), 0.94f));
			D.Line(M(-46.f, -5.2f), M(46.f, -5.2f), Hex(TEXT("64748B"), 0.35f), 0.8f);
			D.Line(M(-46.f, 5.2f), M(46.f, 5.2f), Hex(TEXT("64748B"), 0.35f), 0.8f);
			D.Line(M(-17.f, -16.8f), M(17.f, -16.8f), Hex(TEXT("64748B"), 0.42f), 0.85f);
			D.Line(M(-17.f,  16.8f), M(17.f,  16.8f), Hex(TEXT("64748B"), 0.42f), 0.85f);
		}

		// 6) Lush Stealth Grass hiding patches (emerald) & outer Crystal Bushes (teal/violet)
		{
			const FLinearColor GrassFill = Hex(TEXT("10B981"), 0.88f);
			const FLinearColor GrassRim = Hex(TEXT("4ADE80"), 0.95f);
			const FLinearColor CrystalNorth = Hex(TEXT("14B8A6"), 0.90f);
			const FLinearColor CrystalSouth = Hex(TEXT("A78BFA"), 0.88f);

			static const FVector2f GrassPts[10] = {
				{ -12.5f, -19.8f }, { 0.f, -21.2f }, { 12.5f, -19.8f },
				{ -12.5f,  19.8f }, { 0.f,  21.2f }, { 12.5f,  19.8f },
				{ -10.4f, -11.6f }, { 10.4f, -11.6f }, { -10.4f, 11.6f }, { 10.4f, 11.6f }
			};
			for (const FVector2f& GP : GrassPts)
			{
				const FVector2f GA = M(GP.X - 3.0f, GP.Y - 1.9f), GB = M(GP.X + 3.0f, GP.Y + 1.9f);
				D.Chamfer(GA.X, GA.Y, GB.X - GA.X, GB.Y - GA.Y, 2.5f, 2.5f, 2.5f, 2.5f, GrassFill);
				D.ChamferStroke(GA.X, GA.Y, GB.X - GA.X, GB.Y - GA.Y, 2.5f, 2.5f, 2.5f, 2.5f, GrassRim, 0.8f);
			}
			for (float Bx : { -29.0f, 29.0f })
			{
				const FVector2f NA = M(Bx - 2.8f, -11.8f), NB = M(Bx + 2.8f, -9.4f);
				D.Chamfer(NA.X, NA.Y, NB.X - NA.X, NB.Y - NA.Y, 2.f, 2.f, 2.f, 2.f, CrystalNorth);
				const FVector2f SA = M(Bx - 2.8f, 9.4f), SB = M(Bx + 2.8f, 11.8f);
				D.Chamfer(SA.X, SA.Y, SB.X - SA.X, SB.Y - SA.Y, 2.f, 2.f, 2.f, 2.f, CrystalSouth);
			}
		}

		// 7) Glowing Center Relic Pad ring at (0, 0)
		{
			const FVector2f MidP = M(0.f, 0.f);
			D.Disc(MidP, 7.5f, Hex(TEXT("0E1B2B"), 0.90f), 18);
			D.Ring(MidP, 5.5f, 7.5f, WithA(Cyan, 0.88f), 0.f, 2.f * PI, 18);
			D.Disc(MidP, 2.8f, WithA(Hex(TEXT("7EF4FF")), 0.72f), 12);
		}

		// 8) Red & Blue Nexus crystal diamonds (with glowing crimson shield ring on Red) + 5 spawn dots per arc
		{
			const FVector2f RedNex = M(-56.5f, 0.f);
			D.Disc(RedNex, 8.5f, Hex(TEXT("1F141A"), 0.85f), 18);
			D.Ring(RedNex, 7.6f, 9.4f, Hex(TEXT("FF3B30"), 0.92f), 0.f, 2.f * PI, 20);
			D.Ring(RedNex, 5.0f, 6.2f, WithA(Gold, 0.78f), 0.f, 2.f * PI, 16);
			D.Diamond(RedNex, 5.2f, Hex(TEXT("FF453A")));
			D.Diamond(RedNex, 2.6f, Hex(TEXT("FFD2C8")));

			const FVector2f BlueNex = M(56.5f, 0.f);
			D.Disc(BlueNex, 8.0f, Hex(TEXT("0E1D2C"), 0.85f), 18);
			D.Ring(BlueNex, 5.5f, 6.8f, WithA(Gold, 0.82f), 0.f, 2.f * PI, 18);
			D.Diamond(BlueNex, 5.4f, Cyan);
			D.Diamond(BlueNex, 2.6f, White);

			static const FVector2f SpawnOffsets[5] = {
				{ 62.5f, 0.f }, { 61.2f, -4.8f }, { 61.2f, 4.8f }, { 57.0f, -8.6f }, { 57.0f, 8.6f }
			};
			for (const FVector2f& Off : SpawnOffsets)
			{
				D.Disc(M(-Off.X, Off.Y), 2.1f, Hex(TEXT("FF7849"), 0.95f), 10);
				D.Disc(M(Off.X, Off.Y), 2.1f, Hex(TEXT("38BDF8"), 0.95f), 10);
			}
		}

		D.ChamferStroke(MinX, MinY, MW, MH, 2.f, 2.f, 2.f, 2.f, Hex(TEXT("7AA2C4"), 0.85f), 1.4f);
	}
	else
	{
		// Expanded Tactical Coliseum v2 (138.6 m x 96.6 m) — stepped-base regular octagon + NE/SW boss alcoves + crimson tactical walls
		const FLinearColor FloorNavy = Hex(TEXT("223652"));
		const FLinearColor FloorAlcove = Hex(TEXT("182A44"));
		const FLinearColor WallCrimson = Hex(TEXT("D1353A"));
		const FLinearColor AlcoveBorder = Hex(TEXT("4B678A"));

		// 1) Convex central regular octagon (R = 48.3 m, flat = 18.9 m)
		const FVector2f Oct[8] = {
			M(-18.9f, -48.3f), M(18.9f, -48.3f), M(48.3f, -18.9f), M(48.3f, 18.9f),
			M(18.9f, 48.3f), M(-18.9f, 48.3f), M(-48.3f, 18.9f), M(-48.3f, -18.9f)
		};
		FLinearColor OctCols[8];
		for (int32 I = 0; I < 8; ++I)
		{
			OctCols[I] = Lerp(Hex(TEXT("263D5C")), Hex(TEXT("1C2F49")), (Oct[I].Y - MinimapRect.Min.Y) / MH);
		}
		D.PolyGrad(Oct, OctCols, 8);

		// 2) Recessed Red & Blue rectangular base wings (+-48.3..+-69.3, +-18.9)
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const FLinearColor TC = Side < 0 ? Red : Blue;
			const FVector2f A = M(Side * 48.3f, -18.9f), B = M(Side * 69.3f, 18.9f);
			const float X = FMath::Min(A.X, B.X), Y = FMath::Min(A.Y, B.Y);
			const float W = FMath::Abs(B.X - A.X), H = FMath::Abs(B.Y - A.Y);
			D.Rect(X, Y, W, H, FloorNavy);
			D.Rect(X, Y, W, H, WithA(TC, 0.14f));
			// 5 recessed hero spawn pads along each back wall
			const float PadX = Side * 64.8f;
			for (int32 PIdx = -2; PIdx <= 2; ++PIdx)
			{
				const FVector2f PA = M(PadX - 1.6f, PIdx * 6.3f - 1.6f);
				const FVector2f PB = M(PadX + 1.6f, PIdx * 6.3f + 1.6f);
				D.Rect(FMath::Min(PA.X, PB.X), FMath::Min(PA.Y, PB.Y), FMath::Abs(PB.X - PA.X), FMath::Abs(PB.Y - PA.Y), WithA(WallCrimson, 0.72f));
			}
		}

		// 3) Protruding NE & SW dark-navy octagonal Boss Alcoves centered at (+33.6, -33.6) and (-33.6, +33.6)
		const FVector2f AlcNE[6] = { M(29.3f, -37.9f), M(33.6f, -42.2f), M(38.2f, -42.2f), M(42.2f, -38.2f), M(42.2f, -33.6f), M(37.9f, -29.3f) };
		const FVector2f AlcSW[6] = { M(-29.3f, 37.9f), M(-33.6f, 42.2f), M(-38.2f, 42.2f), M(-42.2f, 38.2f), M(-42.2f, 33.6f), M(-37.9f, 29.3f) };
		D.Poly(AlcNE, 6, FloorAlcove, false);
		D.Stroke(AlcNE, 6, false, AlcoveBorder, 1.8f);
		D.Poly(AlcSW, 6, FloorAlcove, false);
		D.Stroke(AlcSW, 6, false, AlcoveBorder, 1.8f);

		// 4) Crisp 4.2 m tactical floor tile grid clipped gently inside bounds (integer indices avoid float-step drift)
		for (int32 K = -15; K <= 15; K += 2)
		{
			const float Gx = K * 4.2f;
			const float MaxY = FMath::Abs(Gx) > 48.3f ? 18.4f : FMath::Min(47.8f, 66.8f - FMath::Abs(Gx));
			if (MaxY > 1.f)
			{
				D.Line(M(Gx, -MaxY), M(Gx, MaxY), Hex(TEXT("0D182A"), 0.42f), 0.75f);
			}
		}
		for (int32 K = -11; K <= 11; K += 2)
		{
			const float Gy = K * 4.2f;
			const float MaxX = FMath::Abs(Gy) <= 18.9f ? 68.8f : FMath::Min(47.8f, 66.8f - FMath::Abs(Gy));
			if (MaxX > 1.f)
			{
				D.Line(M(-MaxX, Gy), M(MaxX, Gy), Hex(TEXT("0D182A"), 0.42f), 0.75f);
			}
		}

		// 5) Bold crimson 12-vertex outer perimeter outline (split cleanly around the NE & SW boss alcove doorways)
		const FVector2f PerimNW[8] = {
			M(-37.55f, 29.65f), M(-48.3f, 18.9f), M(-69.3f, 18.9f), M(-69.3f, -18.9f),
			M(-48.3f, -18.9f), M(-18.9f, -48.3f), M(18.9f, -48.3f), M(29.65f, -37.55f)
		};
		const FVector2f PerimSE[8] = {
			M(37.55f, -29.65f), M(48.3f, -18.9f), M(69.3f, -18.9f), M(69.3f, 18.9f),
			M(48.3f, 18.9f), M(18.9f, 48.3f), M(-18.9f, 48.3f), M(-29.65f, 37.55f)
		};
		D.Stroke(PerimNW, 8, false, WallCrimson, 2.0f);
		D.Stroke(PerimSE, 8, false, WallCrimson, 2.0f);

		// 6) Crimson tactical interior bunker walls, flank cover walls & base bulkheads
		auto WallLine = [&](float X0, float Y0, float X1, float Y1) { D.Line(M(X0, Y0), M(X1, Y1), WallCrimson, 2.1f); };
		// NW & SE central bunkers + spurs
		WallLine(-23.52f, -13.44f, 8.82f, -13.44f);
		WallLine(-23.52f, -13.44f, -23.52f, -2.94f);
		WallLine(8.82f, -13.44f, 8.82f, -2.94f);
		WallLine(4.20f, -13.44f, 4.20f, -29.82f);
		WallLine(-8.82f, 13.44f, 23.52f, 13.44f);
		WallLine(23.52f, 13.44f, 23.52f, 2.94f);
		WallLine(-8.82f, 13.44f, -8.82f, 2.94f);
		WallLine(-4.20f, 13.44f, -4.20f, 29.82f);
		// Standalone NW & SE flank cover walls
		WallLine(-21.42f, -33.18f, -21.42f, -21.84f);
		WallLine(21.42f, 21.84f, 21.42f, 33.18f);
		// Base angled bulkheads
		WallLine(-48.3f, -18.9f, -42.0f, -12.6f);
		WallLine(-42.0f, -12.6f, -42.0f, -6.3f);
		WallLine(-48.3f, 18.9f, -48.3f, 8.4f);
		WallLine(48.3f, 18.9f, 42.0f, 12.6f);
		WallLine(42.0f, 12.6f, 42.0f, 6.3f);
		WallLine(48.3f, -18.9f, 48.3f, -8.4f);

		// 7) Center inlaid red-and-white PC Worth emblem badge at (0, 0) matching the 3D arena floor medallion
		const FVector2f CenterP = M(0.f, 0.f);
		if (BrandMark)
		{
			// pcw_mark is 576 x 515: keep exact aspect, framed cleanly inside the 4 central pillars
			const float LogoW = 20.f;
			const float LogoH = LogoW * 515.f / 576.f;
			D.Image(BrandBrush, CenterP.X - LogoW * 0.5f, CenterP.Y - LogoH * 0.5f, LogoW, LogoH, FLinearColor(1.f, 1.f, 1.f, 0.94f));
		}
		else
		{
			D.Chamfer(CenterP.X - 7.5f, CenterP.Y - 6.5f, 15.f, 13.f, 2.f, 2.f, 2.f, 2.f, Hex(TEXT("0E253B"), 0.94f));
			D.ChamferStroke(CenterP.X - 7.5f, CenterP.Y - 6.5f, 15.f, 13.f, 2.f, 2.f, 2.f, 2.f, WallCrimson, 1.4f);
			D.Rect(CenterP.X - 4.f, CenterP.Y - 3.5f, 8.f, 2.2f, Hex(TEXT("F8FAFC"), 0.95f));
			D.Rect(CenterP.X - 4.f, CenterP.Y - 3.5f, 2.2f, 7.f, Hex(TEXT("F8FAFC"), 0.95f));
			D.Rect(CenterP.X - 1.f, CenterP.Y + 0.2f, 5.f, 3.3f, WallCrimson);
		}
	}

	// Render markers, Fog of War, wards, and units one layer above the floor/center-logo image
	D.L = BaseL + 1;

	// ---- Fog of War manager lookup (active on 3-lane map; spectators always see full map) ----
	const AKWFogOfWarManager* Fow = AKWFogOfWarManager::Get(GetWorld());
	const bool bApplyFow = (Fow != nullptr) && !IsSpectating();
	const uint8 ViewerTeam = GetViewerTeam();

	// ---- markers ----
	const AKWArenaDirector* Dir = GetArenaDirector();
	const bool bHasLocalCamps = Dir && Dir->GetCamps().Num() > 0;
	if (bHasLocalCamps)
	{
		// live camps: tier colour while stocked, grey while respawning (spec §10)
		for (const FKWCampState& Camp : Dir->GetCamps())
		{
			const FVector2f P = WorldToMinimap(Camp.Center);
			const FLinearColor TC = Camp.Tier >= 3 ? Hex(TEXT("F97316")) : (Camp.Tier == 2 ? Hex(TEXT("FACC15")) : Hex(TEXT("22C55E")));
			const bool bUp = Camp.RespawnIn <= 0.f;
			D.Ring(P, 3.f, 4.8f, bUp ? TC : Hex(TEXT("5C768A"), 0.8f));
			if (bUp)
			{
				D.Disc(P, 1.6f, TC);
			}
		}
	}
	{
		const float Pulse = 0.6f + 0.4f * FMath::Sin((float)Now() * 5.f);
		if (GetWorld())
		{
			for (TActorIterator<AKWPowerRune> It(GetWorld()); It; ++It)
			{
				const AKWPowerRune* Rune = *It;
				if (Rune && !Rune->IsPendingKillPending())
				{
					if (bApplyFow && !Fow->IsWorldPointVisible(ViewerTeam, Rune->GetActorLocation()))
					{
						continue;
					}
					const FVector2f P = WorldToMinimap(Rune->GetActorLocation());
					D.Disc(P, 7.f, WithA(Rune->GetRuneColor(), 0.25f * Pulse));
					D.Diamond(P, 5.f, Rune->GetRuneColor());
				}
			}
		}
	}
	for (const FMapMarker& Mk : MapMarkers)
	{
		const FVector2f P = WorldToMinimap(FVector(Mk.P.X, Mk.P.Y, 0.0));
		switch (Mk.Type)
		{
		case 1: if (!bHasLocalCamps) { D.Ring(P, 2.6f, 4.2f, Mk.Color); } break;         // camp (static fallback / LAN client)
		case 2: if (!bTropicalNow) { D.Ring(P, 5.f, 7.f, Mk.Color); D.Disc(P, 2.5f, Mk.Color); } break; // boss pit (Tropical draws custom center/top/bot pits)
		case 3: D.Diamond(P, 4.f, WithA(Mk.Color, 0.4f)); break;                          // rune shrine
		case 4: D.Diamond(P, 4.5f, Mk.Color); D.Diamond(P, 2.f, Ink); break;             // secret shop
		case 5: if (!bIsSkybridgeMap && !bTropicalNow) { D.Rect(P.X - 2.5f, P.Y - 2.5f, 5.f, 5.f, Mk.Color); } break; // turret (live actors draw on Skybridge)
		case 6: if (!bIsSkybridgeMap && !bTropicalNow) { D.Ring(P, 4.f, 5.2f, WithA(Mk.Color, 0.8f)); } break;        // fountain
		case 7: break;                                                                               // teleport pads drawn post-FoW below
		case 8: if (!bIsSkybridgeMap && !bTropicalNow) { D.Diamond(P, 3.f, WithA(Mk.Color, 0.8f)); } break;           // base shop
		default: break;
		}
	}

	// ---- Fog of War minimap grid overlay (Step = 4 -> 32x32 crisp fast cells) ----
	if (bApplyFow)
	{
		const int32 GridN = Fow->GetGridSize();
		const int32 Step = FMath::Max(1, GridN / 32);
		const FVector2D FowMin = Fow->GetBoundsMin();
		const FVector2D FowMax = Fow->GetBoundsMax();
		const FVector2D FowSpan = FowMax - FowMin;
		if (GridN > 0 && FowSpan.X > 1.0 && FowSpan.Y > 1.0)
		{
			for (int32 GY = 0; GY < GridN; GY += Step)
			{
				const int32 SampleY = FMath::Min(GridN - 1, GY + Step / 2);
				const double WY0 = FowMin.Y + ((double)GY / (double)GridN) * FowSpan.Y;
				const double WY1 = FowMin.Y + ((double)FMath::Min(GridN, GY + Step) / (double)GridN) * FowSpan.Y;
				for (int32 GX = 0; GX < GridN; GX += Step)
				{
					const int32 SampleX = FMath::Min(GridN - 1, GX + Step / 2);
					const uint8 Vis = Fow->GetCellVisibility(ViewerTeam, SampleX, SampleY);
					if (Vis < AKWFogOfWarManager::VisVisible)
					{
						const double WX0 = FowMin.X + ((double)GX / (double)GridN) * FowSpan.X;
						const double WX1 = FowMin.X + ((double)FMath::Min(GridN, GX + Step) / (double)GridN) * FowSpan.X;
						if (bTropicalNow)
						{
							// Clip Tropical Unite minimap fog cleanly to the Coastal Island Oval so the turquoise ocean border stays bright!
							const double MidX = 0.5 * (WX0 + WX1);
							const double MidY = 0.5 * (WY0 + WY1);
							if (FMath::Square(MidX / 7150.0) + FMath::Square(MidY / 4350.0) > 1.0)
							{
								continue;
							}
						}
						else if (bIsSkybridgeMap)
						{
							// Clip Skybridge minimap fog cleanly to the floating bridge + extended Top/Bottom wings (keep outer clouds bright!)
							const double MidX = FMath::Abs(0.5 * (WX0 + WX1));
							const double MidY = FMath::Abs(0.5 * (WY0 + WY1));
							double HalfDeckY = 1280.0;
							if (MidX <= 1850.0) { HalfDeckY = 2500.0; }
							else if (MidX <= 2400.0) { HalfDeckY = FMath::Lerp(2500.0, 1250.0, (MidX - 1850.0) / 550.0); }
							else if (MidX >= 4800.0) { HalfDeckY = 1380.0; }
							if (MidX > 6620.0 || MidY > HalfDeckY)
							{
								continue;
							}
						}
						else if (!bIsThreeLaneMap)
						{
							// Clip Classic Coliseum minimap fog cleanly to the expanded 138.6 m x 96.6 m octagon + NE/SW Boss Alcoves
							const double MidX = 0.5 * (WX0 + WX1);
							const double MidY = 0.5 * (WY0 + WY1);
							const double Ax = FMath::Abs(MidX);
							const double Ay = FMath::Abs(MidY);
							const double DOct = FMath::Max3(Ax - 4830.0, Ay - 4830.0, (Ax + Ay - 6720.0) * 0.70710678);
							const double DBase = FMath::Max(Ax - 6930.0, Ay - 1890.0);
							const double UNe = ((MidX - 3360.0) - (MidY + 3360.0)) * 0.70710678;
							const double VNe = FMath::Abs(((MidX - 3360.0) + (MidY + 3360.0)) * 0.70710678);
							const double DAlcNE = FMath::Max(FMath::Max(-180.0 - UNe, UNe - 840.0), FMath::Max(VNe - 560.0, (UNe + VNe - 1080.0) * 0.70710678));
							const double USw = (-(MidX + 3360.0) + (MidY - 3360.0)) * 0.70710678;
							const double VSw = FMath::Abs((-(MidX + 3360.0) - (MidY - 3360.0)) * 0.70710678);
							const double DAlcSW = FMath::Max(FMath::Max(-180.0 - USw, USw - 840.0), FMath::Max(VSw - 560.0, (USw + VSw - 1080.0) * 0.70710678));
							if (FMath::Min(FMath::Min(DOct, DBase), FMath::Min(DAlcNE, DAlcSW)) > 90.0)
							{
								continue;
							}
						}
						const FVector2f P0 = WorldToMinimap(FVector(WX0, WY0, 0.0));
						const FVector2f P1 = WorldToMinimap(FVector(WX1, WY1, 0.0));
						const float Rx0 = FMath::Clamp(FMath::Min(P0.X, P1.X), MinimapRect.Min.X, MinimapRect.Max.X);
						const float Rx1 = FMath::Clamp(FMath::Max(P0.X, P1.X), MinimapRect.Min.X, MinimapRect.Max.X);
						const float Ry0 = FMath::Clamp(FMath::Min(P0.Y, P1.Y), MinimapRect.Min.Y, MinimapRect.Max.Y);
						const float Ry1 = FMath::Clamp(FMath::Max(P0.Y, P1.Y), MinimapRect.Min.Y, MinimapRect.Max.Y);
						if (Rx1 > Rx0 + 0.1f && Ry1 > Ry0 + 0.1f)
						{
							const bool bClassicMap = !bTropicalNow && !bIsSkybridgeMap && !bIsThreeLaneMap;
							const float FogAlpha = bTropicalNow
								? ((Vis == AKWFogOfWarManager::VisUnexplored) ? 0.42f : 0.24f)
								: (bClassicMap
									? ((Vis == AKWFogOfWarManager::VisUnexplored) ? 0.68f : 0.42f)
									: ((Vis == AKWFogOfWarManager::VisUnexplored) ? 0.88f : 0.64f));
							const FLinearColor FogTint = bTropicalNow
								? FLinearColor(0.02f, 0.08f, 0.16f, FogAlpha)
								: (bClassicMap
									? FLinearColor(0.015f, 0.032f, 0.068f, FogAlpha)
									: FLinearColor(0.005f, 0.012f, 0.03f, FogAlpha));
							D.Rect(Rx0, Ry0, Rx1 - Rx0, Ry1 - Ry0, FogTint);
						}
					}
				}
			}
		}
	}

	// ---- Teleportation Pads on minimap (drawn POST-FoW so allied portals shine cleanly even through Fog of War;
	// skipped on Tropical Unite where Base Jump Pads draw their own Unite pad badges) ----
	if (!bTropicalNow)
	{
		const float TpPulse = 0.5f + 0.5f * FMath::Sin((float)Now() * 4.6f);
		const AKWHeroCharacter* TpMe = GetViewHero();
		const float LocalTpCd = (!IsSpectating() && TpMe) ? TpMe->GetTeleportCooldownRemaining() : 0.f;
		const bool bLocalOnCd = (!IsSpectating() && LocalTpCd > 0.05f);
		const float LocalChargeFrac = bLocalOnCd
			? FMath::Clamp(1.f - (LocalTpCd / AKWTeleportPad::PadCooldownRef), 0.f, 1.f)
			: 1.f;

		int32 LivePadCount = 0;
		if (GetWorld())
		{
			TArray<const AKWTeleportPad*, TInlineAllocator<8>> LivePads;
			for (TActorIterator<AKWTeleportPad> It(GetWorld()); It; ++It)
			{
				const AKWTeleportPad* Pad = *It;
				if (Pad && !Pad->IsPendingKillPending())
				{
					LivePads.Add(Pad);
				}
			}
			LivePadCount = LivePads.Num();

			// Subtle dashed link line connecting allied Base <-> Mid portal pair (both teams for spectators)
			for (const AKWTeleportPad* Pad : LivePads)
			{
				if (!Pad->IsBasePad())
				{
					continue;
				}
				const bool bAlliedPad = IsSpectating() || (Pad->GetTeam() == ViewerTeam);
				if (!bAlliedPad)
				{
					continue;
				}
				const FVector LinkedW = Pad->GetLinkedLocation();
				if (LinkedW.IsNearlyZero())
				{
					continue;
				}
				const FVector2f P0 = WorldToMinimap(Pad->GetActorLocation());
				const FVector2f P1 = WorldToMinimap(LinkedW);
				const FLinearColor LinkCol = bLocalOnCd
					? Hex(TEXT("F59E0B"), 0.24f)
					: WithA((Pad->GetTeam() == KWTeam::Red) ? Hex(TEXT("FF3B30")) : Hex(TEXT("00E5FF")), 0.34f);
				const int32 Segs = 7;
				for (int32 s = 0; s < Segs; s += 2)
				{
					const float T0 = (float)s / (float)Segs;
					const float T1 = FMath::Min(1.f, (float)(s + 1) / (float)Segs);
					D.Line(P0 + (P1 - P0) * T0, P0 + (P1 - P0) * T1, LinkCol, 1.15f);
				}
			}

			// Pulsing diamond + concentric ring portal icons
			for (const AKWTeleportPad* Pad : LivePads)
			{
				const bool bAlliedPad = IsSpectating() || (Pad->GetTeam() == ViewerTeam);
				if (bApplyFow && !bAlliedPad && !Fow->IsWorldPointVisible(ViewerTeam, Pad->GetActorLocation()))
				{
					continue;
				}
				const FVector2f P = WorldToMinimap(Pad->GetActorLocation());
				const FLinearColor PadCol = (Pad->GetTeam() == KWTeam::Red) ? Hex(TEXT("FF3B30")) : Hex(TEXT("00E5FF"));
				const bool bShowCd = (!IsSpectating() && bAlliedPad && bLocalOnCd);
				const float WarpFlash = Pad->GetWarpFlashAlpha();

				if (bShowCd)
				{
					const FLinearColor AmberCol = Hex(TEXT("F59E0B"));
					D.Disc(P, 5.2f, Hex(TEXT("040C14"), 0.92f));
					D.Ring(P, 3.6f, 5.0f, Hex(TEXT("475569"), 0.65f));
					if (LocalChargeFrac > 0.01f)
					{
						D.Ring(P, 3.6f, 5.1f, AmberCol, -PI * 0.5f, -PI * 0.5f + 2.f * PI * LocalChargeFrac);
					}
					D.Diamond(P, 2.8f, WithA(AmberCol, 0.90f));
				}
				else
				{
					const float HaloR0 = 5.4f + 1.3f * TpPulse;
					D.Ring(P, HaloR0, HaloR0 + 1.6f, WithA(PadCol, (bAlliedPad ? 0.36f : 0.20f) + 0.32f * TpPulse));
					D.Disc(P, 5.2f, Hex(TEXT("040C14"), 0.92f));
					D.Ring(P, 3.8f, 5.2f, PadCol);
					D.Diamond(P, 3.5f, Lerp(PadCol, White, 0.32f));
					D.Disc(P, 1.4f, White);
				}

				if (WarpFlash > 0.02f)
				{
					const float RippleR = 6.0f + (1.f - WarpFlash) * 8.5f;
					D.Ring(P, RippleR, RippleR + 2.0f, WithA(White, WarpFlash * 0.95f));
				}
			}
		}

		// Fallback if live replicated AKWTeleportPad actors haven't arrived yet on frame 0
		if (LivePadCount == 0)
		{
			for (const FMapMarker& Mk : MapMarkers)
			{
				if (Mk.Type != 7)
				{
					continue;
				}
				const uint8 MkTeam = (Mk.Color.B > Mk.Color.R) ? KWTeam::Blue : KWTeam::Red;
				const bool bAlliedMk = IsSpectating() || (MkTeam == ViewerTeam);
				const FVector MkWorld(Mk.P.X, Mk.P.Y, 0.0);
				if (bApplyFow && !bAlliedMk && !Fow->IsWorldPointVisible(ViewerTeam, MkWorld))
				{
					continue;
				}
				const FVector2f P = WorldToMinimap(MkWorld);
				const FLinearColor PadCol = (MkTeam == KWTeam::Red) ? Hex(TEXT("FF3B30")) : Hex(TEXT("00E5FF"));
				D.Disc(P, 4.8f, Hex(TEXT("040C14"), 0.90f));
				D.Ring(P, 3.6f, 4.9f, PadCol);
				D.Diamond(P, 3.1f, Lerp(PadCol, White, 0.30f));
			}
		}
	}

	// ---- Pokémon UNITE: Live 10 Goal Zone rings & Glowing Golden Energy Orbs (drawn POST-FoW!) ----
	if (bTropicalNow && GetWorld())
	{
		const float GoalPulse = 0.55f + 0.45f * FMath::Sin((float)Now() * 5.2f);
		TArray<const AKWGoalZone*, TInlineAllocator<12>> LiveGoals;
		if (Dir && Dir->GetGoalZones().Num() > 0)
		{
			for (const TObjectPtr<AKWGoalZone>& GP : Dir->GetGoalZones())
			{
				if (GP && !GP->IsPendingKillPending())
				{
					LiveGoals.Add(GP.Get());
				}
			}
		}
		if (LiveGoals.Num() == 0)
		{
			for (TActorIterator<AKWGoalZone> It(GetWorld()); It; ++It)
			{
				if (*It && !It->IsPendingKillPending())
				{
					LiveGoals.Add(*It);
				}
			}
		}

		for (const AKWGoalZone* Goal : LiveGoals)
		{
			const FVector2f GP = WorldToMinimap(Goal->GetActorLocation());
			const float RingR = Goal->IsUnlimited() ? 7.6f : 6.2f;
			const FLinearColor TeamCol = (Goal->GetTeam() == KWTeam::Blue) ? Hex(TEXT("38BDF8")) : Hex(TEXT("FF4D52"));
			if (Goal->IsBroken())
			{
				// Dark broken ring with crisp crossed-out X
				D.Disc(GP, RingR - 0.5f, Hex(TEXT("0B131E"), 0.88f), 16);
				D.Ring(GP, RingR - 1.6f, RingR, Hex(TEXT("475569"), 0.82f), 0.f, 2.f * PI, 16);
				const float CrossR = RingR * 0.58f;
				D.Line(GP + FVector2f(-CrossR, -CrossR), GP + FVector2f(CrossR, CrossR), Hex(TEXT("94A3B8"), 0.90f), 1.6f);
				D.Line(GP + FVector2f(CrossR, -CrossR), GP + FVector2f(-CrossR, CrossR), Hex(TEXT("94A3B8"), 0.90f), 1.6f);
			}
			else if (Goal->IsWeakenedNow())
			{
				// Pulsing golden weakened ring (fast scoring!)
				const FLinearColor WGold = Lerp(Gold, Hex(TEXT("FFF3B0")), GoalPulse);
				D.Disc(GP, RingR + 2.4f, WithA(Gold, 0.25f * GoalPulse), 18);
				D.Disc(GP, RingR - 0.5f, Hex(TEXT("2A1E06"), 0.92f), 18);
				D.Ring(GP, RingR - 2.0f, RingR + 0.6f, WGold, 0.f, 2.f * PI, 18);
				D.Disc(GP, 2.4f, Hex(TEXT("FFE27A")), 10);
			}
			else
			{
				const float RemFrac = FMath::Clamp(Goal->GetRemainingRatio(), 0.f, 1.f);
				D.Disc(GP, RingR, Hex(TEXT("061420"), 0.90f), 18);
				D.Ring(GP, RingR - 2.0f, RingR, WithA(TeamCol, 0.30f), 0.f, 2.f * PI, 18);
				if (RemFrac > 0.01f)
				{
					D.Ring(GP, RingR - 2.0f, RingR + 0.3f, TeamCol, -PI * 0.5f, -PI * 0.5f + 2.f * PI * RemFrac, 20);
				}
				D.Disc(GP, Goal->IsUnlimited() ? 2.8f : 2.1f, Lerp(TeamCol, White, 0.45f), 10);
			}
		}

		// Glowing golden Aeos Energy Orb dots scattered on the arena floor (FoW-filtered)
		for (TActorIterator<AKWEnergyOrb> It(GetWorld()); It; ++It)
		{
			const AKWEnergyOrb* Orb = *It;
			if (!Orb || Orb->IsPendingKillPending() || Orb->IsConsumed())
			{
				continue;
			}
			if (bApplyFow && !Fow->IsWorldPointVisible(ViewerTeam, Orb->GetActorLocation()))
			{
				continue;
			}
			const FVector2f OP = WorldToMinimap(Orb->GetActorLocation());
			const float OrbR = Orb->GetEnergyValue() >= 10 ? 2.4f : 1.7f;
			D.Disc(OP, OrbR + 1.8f, WithA(Gold, 0.26f), 8);
			D.Disc(OP, OrbR, Hex(TEXT("FDE047")), 8);
		}
	}

	// ---- active Vision Wards on minimap (allied + true-sight revealed enemy wards) ----
	if (GetWorld())
	{
		for (TActorIterator<AKWVisionWard> It(GetWorld()); It; ++It)
		{
			const AKWVisionWard* Ward = *It;
			if (!Ward || Ward->IsPendingKillPending())
			{
				continue;
			}
			const bool bAlliedWard = Ward->GetTeam() == ViewerTeam;
			if (bApplyFow && !bAlliedWard && !Ward->IsRevealedByTrueSight())
			{
				continue;
			}
			const FVector2f P = WorldToMinimap(Ward->GetActorLocation());
			const FLinearColor WC = bAlliedWard ? Hex(TEXT("2DD4BF")) : Hex(TEXT("FF5A5F"));
			D.Ring(P, 3.5f, 4.8f, WithA(WC, 0.85f));
			D.Disc(P, 2.2f, White);
		}
	}

	// ---- units ----
	if (UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
	{
		const AKWHeroCharacter* Me = GetViewHero();
		// minions / structures first, heroes on top
		for (const TObjectPtr<AKWUnitBase>& UP : Ev->GetUnits())
		{
			const AKWUnitBase* U = UP.Get();
			if (!U || !U->IsTargetable())
			{
				continue;
			}
			if (bApplyFow && U->GetTeam() != ViewerTeam && U->GetKind() != EKWUnitKind::Structure && U->GetKind() != EKWUnitKind::Pillar)
			{
				if (!Fow->IsUnitVisibleToTeam(U, ViewerTeam))
				{
					continue;
				}
			}
			const FVector2f P = WorldToMinimap(U->GetActorLocation());
			const FLinearColor TC = U->GetTeam() == KWTeam::Red ? Hex(TEXT("FF4D52")) : (U->GetTeam() == KWTeam::Blue ? Hex(TEXT("3AA8FF")) : Gold);
			switch (U->GetKind())
			{
			case EKWUnitKind::Minion:
				if (const AKWMinion* Minion = Cast<AKWMinion>(U); Minion && (Minion->IsSiegeCreep() || Minion->IsFlagbearer() || Minion->GetCreepTier() != EKWCreepTier::Normal || Minion->GetTowerEmpowerTier() > 0))
				{
					const float Rad = Minion->IsSiegeCreep() ? 3.6f : 3.1f;
					const FLinearColor Rim = Minion->IsSiegeCreep() ? Hex(TEXT("F59E0B")) : WithA(Gold, 0.92f);
					D.Disc(P, Rad, TC, 8);
					D.Ring(P, Rad - 0.1f, Rad + 0.9f, Rim, 10);
				}
				else
				{
					D.Disc(P, 2.4f, TC, 8);
				}
				break;
			case EKWUnitKind::Structure:
				if (bIsSkybridgeMap && Cast<AKWCore>(U))
				{
					// Skybridge Nexus crystal diamonds & Red crimson shield ring are painted cleanly on the deck layer; keep a subtle live-health diamond highlight.
					D.Diamond(P, 5.4f, TC);
					D.Diamond(P, 2.5f, White);
				}
				else
				{
					D.Rect(P.X - 5.5f, P.Y - 5.5f, 11.f, 11.f, Ink);
					D.Rect(P.X - 4.f, P.Y - 4.f, 8.f, 8.f, TC);
				}
				break;
			case EKWUnitKind::Pillar: D.Disc(P, 3.2f, Hex(TEXT("94A3B8"))); D.Ring(P, 3.2f, 4.2f, WithA(Cyan, 0.8f)); break;
			case EKWUnitKind::Neutral:
				if (const AKWNeutralUnit* NU = Cast<AKWNeutralUnit>(U); NU && NU->IsBoss())
				{
					if (bTropicalNow && NU->GetUniteObjKind() != EKWUniteObjKind::Wild)
					{
						const EKWUniteObjKind Kind = NU->GetUniteObjKind();
						const FLinearColor BossDotCol = (Kind == EKWUniteObjKind::CenterLegendary) ? Gold
							: ((Kind == EKWUniteObjKind::TopObjective) ? Hex(TEXT("38BDF8")) : Hex(TEXT("FB923C")));
						const float BSize = (Kind == EKWUniteObjKind::CenterLegendary) ? 8.2f : 6.6f;
						D.Disc(P, BSize + 1.4f, Ink, 16);
						D.Diamond(P, BSize, BossDotCol);
						D.Diamond(P, BSize * 0.48f, White);
						D.Ring(P, BSize + 1.2f, BSize + 2.8f, WithA(BossDotCol, 0.55f + 0.45f * FMath::Sin((float)Now() * 5.f)), 0.f, 2.f * PI, 18);
					}
					else
					{
						const AKWWorldBoss* WB = Cast<AKWWorldBoss>(NU);
						const FLinearColor BossDotCol = (WB && WB->GetBossId() == TEXT("BossJensen")) ? Hex(TEXT("22C55E"))
							: ((WB && WB->GetBossId() == TEXT("BossLisa")) ? Hex(TEXT("EF4444")) : Hex(TEXT("E879F9")));
						D.Disc(P, 7.5f, Ink);
						D.Disc(P, 6.f, BossDotCol);
						D.Ring(P, 7.5f, 9.f, WithA(BossDotCol, 0.6f + 0.4f * FMath::Sin((float)Now() * 4.f)));
						if (WB && WB->GetUpgradeTier() >= 1)
						{
							D.Ring(P, 9.5f, 11.2f, WithA(Gold, 0.85f));
						}
					}
				}
				else
				{
					D.Disc(P, 2.6f, Hex(TEXT("FACC15")));
				}
				break;
			default: break;
			}
		}
		++D.L;
		for (const TObjectPtr<AKWUnitBase>& UP : Ev->GetUnits())
		{
			const AKWUnitBase* U = UP.Get();
			if (!U || U->GetKind() != EKWUnitKind::Hero || U->IsDead())
			{
				continue;
			}
			// Hide unrevealed enemy hero dots on the tactical minimap under Fog of War or Stealth Grass!
			if (bApplyFow && U->GetTeam() != ViewerTeam && !Fow->IsUnitVisibleToTeam(U, ViewerTeam))
			{
				continue;
			}
			const AKWHeroCharacter* H = static_cast<const AKWHeroCharacter*>(U);
			const FVector2f P = WorldToMinimap(U->GetActorLocation());
			const bool bMe = H == Me;
			const FLinearColor TC = U->GetTeam() == KWTeam::Red ? Red : Blue;
			D.Disc(P, bMe ? 10.5f : 9.f, bMe ? Gold : TC);
			DrawPortraitCircle(D, H, P, bMe ? 8.5f : 7.5f);
		}
		--D.L;
	}

	// ---- camera view circle (replaces trapezoid frustum with a clean tactical circle) ----
	{
		const AKWPlayerController* KWPC = GetKWController();
		const AKWCameraPawn* Cam = KWPC ? KWPC->GetCameraPawn() : nullptr;
		FVector FocusW = FVector::ZeroVector;
		float ZoomM = 22.f;
		bool bHasCam = false;
		if (Cam)
		{
			FocusW = Cam->GetFocus();
			ZoomM = Cam->GetZoom();
			bHasCam = true;
		}
		else if (APlayerController* PC = GetOwningPlayerController())
		{
			FVector2D VpSize(0.0, 0.0);
			if (GEngine && GEngine->GameViewport)
			{
				GEngine->GameViewport->GetViewportSize(VpSize);
			}
			FVector O, Ray;
			if (VpSize.X > 1.0 && VpSize.Y > 1.0 && PC->DeprojectScreenPositionToWorld((float)(VpSize.X * 0.5), (float)(VpSize.Y * 0.5), O, Ray))
			{
				const double Dz = FMath::Min(Ray.Z, -0.12);
				const double T = FMath::Clamp(-O.Z / Dz, 0.0, 20000.0);
				FocusW = O + Ray * T;
				bHasCam = true;
			}
		}
		if (bHasCam)
		{
			const FVector2f Center = WorldToMinimap(FocusW);
			const float PxPerMeterX = MW / FMath::Max(1.f, (float)ArenaBounds.GetSize().X / 100.f);
			const float PxPerMeterY = MH / FMath::Max(1.f, (float)ArenaBounds.GetSize().Y / 100.f);
			const float Radius = FMath::Clamp(ZoomM * 0.62f * FMath::Min(PxPerMeterX, PxPerMeterY), 18.f, 64.f);
			constexpr int32 Segs = 40;
			FVector2f Pts[Segs];
			for (int32 I = 0; I < Segs; ++I)
			{
				const float Ang = (2.f * PI * I) / Segs;
				const FVector2f Raw = Center + FVector2f(FMath::Cos(Ang), FMath::Sin(Ang)) * Radius;
				Pts[I] = FVector2f(FMath::Clamp(Raw.X, MinimapRect.Min.X, MinimapRect.Max.X), FMath::Clamp(Raw.Y, MinimapRect.Min.Y, MinimapRect.Max.Y));
			}
			++D.L;
			D.Poly(Pts, Segs, FLinearColor(0.75f, 0.94f, 1.f, 0.08f), false);
			D.Stroke(Pts, Segs, true, FLinearColor(0.95f, 0.99f, 1.f, 0.88f), 1.5f);
			const FVector2f ClampedC(FMath::Clamp(Center.X, MinimapRect.Min.X, MinimapRect.Max.X), FMath::Clamp(Center.Y, MinimapRect.Min.Y, MinimapRect.Max.Y));
			D.Disc(ClampedC, 2.f, WithA(Cyan, 0.85f), 8);
			--D.L;
		}
	}

	// ---- header: title + day/night badge (or Unite countdown badge on Tropical) ----
	if (bTropicalNow && GS)
	{
		const float UniteRem = GS->GetUniteTimeRemaining();
		const bool bFinal2M = GS->IsFinalTwoMinutes() || UniteRem <= 120.f;
		const float PulseM = 0.55f + 0.45f * FMath::Sin((float)Now() * 6.5f);
		const FLinearColor TimerC = bFinal2M ? Lerp(Gold, Hex(TEXT("FF4D52")), PulseM) : Cyan;
		const FVector2f Orb(PX + PW - 102.f, PY + 15.f);
		D.Diamond(Orb, 5.5f, TimerC);
		D.Diamond(Orb, 2.6f, White);
		D.L = BaseL + 2;
		D.TextV(TEXT("TROPICAL UNITE"), PX + 14.f, PY + 15.f, Font(TEXT("Black"), 8.5f), Gold);
		D.TextV(FString::Printf(TEXT("%s  %s"), bFinal2M ? TEXT("2X") : TEXT("TIME"), *FormatClock(UniteRem)), Orb.X + 12.f, Orb.Y, Font(TEXT("Black"), 7.8f), TimerC);
	}
	else
	{
		const float MatchT = GS ? GS->GetMatchTime() : 0.f;
		const float Cyc = FMath::Fmod(MatchT, 240.f);
		const bool bNight = Cyc >= 120.f;                    // spec §2: 240 s cycle, 0-120 day, 120-240 night
		const float PhaseLeft = bNight ? 240.f - Cyc : 120.f - Cyc;
		const FVector2f Orb(PX + PW - 98.f, PY + 15.f);
		if (bNight)
		{
			D.Disc(Orb, 7.f, Hex(TEXT("C7D2FE")));
			D.Disc(Orb + FVector2f(3.5f, -2.5f), 6.f, Hex(TEXT("0B2236")));
		}
		else
		{
			D.Disc(Orb, 5.5f, Gold);
			for (int32 I = 0; I < 8; ++I)
			{
				const float A = I * PI / 4.f;
				D.Line(Orb + FVector2f(FMath::Cos(A), FMath::Sin(A)) * 7.5f, Orb + FVector2f(FMath::Cos(A), FMath::Sin(A)) * 10.f, Gold, 1.4f);
			}
		}
		D.L = BaseL + 2;
		D.TextV(TEXT("TACTICAL MAP"), PX + 14.f, PY + 15.f, Font(TEXT("Black"), 8.5f), Light);
		D.TextV(FString::Printf(TEXT("%s  %s"), bNight ? TEXT("NIGHT") : TEXT("DAY"), *FormatClock(PhaseLeft)), Orb.X + 14.f, Orb.Y, Font(TEXT("Bold"), 7.5f), bNight ? Hex(TEXT("C7D2FE")) : Gold);
	}
	D.L = BaseL;
}

// ---------------------------------------------------------------------------------------------------------- top bar

void AKWHUD::PaintTopBar(FKWDraw& D)
{
	const AKWGameState* GS = GetKWGameState();
	if (!GS)
	{
		return;
	}
	const int32 BaseL = D.L;
	const float Cx = D.Size.X * 0.5f;
	const float BlockW = 128.f, MidW = 244.f, Hh = 66.f, Y = 8.f;
	const float X0 = Cx - MidW * 0.5f - BlockW;
	const bool bUnite = GS->IsUniteMode();
	const int32 RedS = bUnite ? GS->GetUniteScore(KWTeam::Red) : GS->GetTeamScore(KWTeam::Red);
	const int32 BlueS = bUnite ? GS->GetUniteScore(KWTeam::Blue) : GS->GetTeamScore(KWTeam::Blue);
	const int32 Limit = FMath::Max(1, GS->GetKillLimit());
	const float UniteRem = bUnite ? GS->GetUniteTimeRemaining() : 0.f;
	const bool bFinal2M = bUnite && (GS->IsFinalTwoMinutes() || (UniteRem <= 120.f && GS->GetPhase() == EKWMatchPhase::Active));
	const float FinalPulse = 0.55f + 0.45f * FMath::Sin((float)Now() * 6.5f);
	bFinalStretchBanner = false;

	// shadow + blocks
	D.Chamfer(X0 + 3.f, Y + 5.f, BlockW * 2.f + MidW, Hh, 0.f, 0.f, 18.f, 18.f, FLinearColor(0, 0, 0, 0.35f));
	D.ChamferGradV(X0, Y, BlockW, Hh, 0.f, 0.f, 0.f, 18.f, Hex(TEXT("E11D24")), Hex(TEXT("8E1216")));
	D.ChamferGradV(Cx + MidW * 0.5f, Y, BlockW, Hh, 0.f, 0.f, 18.f, 0.f, Hex(TEXT("2AA0F5")), Hex(TEXT("11609C")));
	D.ChamferGradV(Cx - MidW * 0.5f, Y, MidW, Hh, 0.f, 0.f, 0.f, 0.f,
		bFinal2M ? Hex(TEXT("362108"), 0.96f) : Hex(TEXT("0F3A58"), 0.96f),
		bFinal2M ? Hex(TEXT("1C0F04"), 0.96f) : Hex(TEXT("071A29"), 0.96f));
	D.Rect(Cx - MidW * 0.5f, Y, 2.f, Hh, bFinal2M ? WithA(Gold, 0.70f + 0.30f * FinalPulse) : WithA(White, 0.25f));
	D.Rect(Cx + MidW * 0.5f - 2.f, Y, 2.f, Hh, bFinal2M ? WithA(Gold, 0.70f + 0.30f * FinalPulse) : WithA(White, 0.25f));
	if (bFinal2M)
	{
		D.Rect(Cx - MidW * 0.5f, Y + Hh - 2.5f, MidW, 2.5f, Lerp(Gold, Hex(TEXT("FF4D52")), FinalPulse));
	}
	else
	{
		D.Rect(X0, Y + Hh - 2.f, BlockW * 2.f + MidW, 2.f, WithA(Cyan, 0.0f));
	}
	// progress bar under the blocks (Unite score share bar OR Kill-Limit race bars)
	const float PBY = Y + Hh + 4.f, PBH = 6.f, PBW = BlockW + MidW * 0.5f - 6.f;
	D.Rect(Cx - PBW - 3.f, PBY, PBW, PBH, Hex(TEXT("061420"), 0.9f));
	D.Rect(Cx + 3.f, PBY, PBW, PBH, Hex(TEXT("061420"), 0.9f));
	if (bUnite)
	{
		const int32 TotalPts = RedS + BlueS;
		const float RP = TotalPts > 0 ? FMath::Clamp((float)RedS / (float)TotalPts, 0.f, 1.f) : 0.f;
		const float BP = TotalPts > 0 ? FMath::Clamp((float)BlueS / (float)TotalPts, 0.f, 1.f) : 0.f;
		D.RectGradH(Cx - 3.f - PBW * RP, PBY, PBW * RP, PBH, bFinal2M ? Gold : Hex(TEXT("FF5A5F")), KWUI::Red);
		D.RectGradH(Cx + 3.f, PBY, PBW * BP, PBH, Blue, bFinal2M ? Gold : Hex(TEXT("38BDF8")));
	}
	else
	{
		const float RP = FMath::Clamp((float)RedS / Limit, 0.f, 1.f), BP = FMath::Clamp((float)BlueS / Limit, 0.f, 1.f);
		D.RectGradH(Cx - 3.f - PBW * RP, PBY, PBW * RP, PBH, Hex(TEXT("FF5A5F")), KWUI::Red);
		D.RectGradH(Cx + 3.f, PBY, PBW * BP, PBH, Blue, Hex(TEXT("38BDF8")));
	}

	// sub bar chips: Unite Objective Boss timers OR classic wave/runes/world boss (+ AI / LAN / Spec / Rock / Tab)
	const float SubY = PBY + PBH + 4.f;
	const bool bSpec = IsSpectating();
	struct FChip { FString Text; FLinearColor Color; };
	FChip Chips[8];
	int32 NumChips = 0;

	const AKWArenaDirector* Dir = GetArenaDirector();
	const AKWWorldBoss* BossSouth = nullptr;
	const AKWWorldBoss* BossNorth = nullptr;
	const AKWNeutralUnit* UniteTopObj = nullptr;
	const AKWNeutralUnit* UniteBotObj = nullptr;
	const AKWNeutralUnit* UniteCenterObj = nullptr;
	bool bShowMinionBanner = false;

	if (bUnite)
	{
		// Resolve live Unite objectives (director pointers on server, replicated units scan on LAN clients)
		if (Dir)
		{
			UniteTopObj = Dir->GetUniteTopObjective();
			UniteBotObj = Dir->GetUniteBotObjective();
			UniteCenterObj = Dir->GetUniteCenterLegendary();
		}
		if (const UKWEventsSubsystem* EvU = UKWEventsSubsystem::Get(this))
		{
			for (const TObjectPtr<AKWUnitBase>& UP : EvU->GetUnits())
			{
				const AKWNeutralUnit* NU = Cast<AKWNeutralUnit>(UP.Get());
				if (!NU || NU->IsDead() || !NU->IsTargetable()) continue;
				switch (NU->GetUniteObjKind())
				{
				case EKWUniteObjKind::TopObjective:    if (!UniteTopObj) UniteTopObj = NU; break;
				case EKWUniteObjKind::BotObjective:    if (!UniteBotObj) UniteBotObj = NU; break;
				case EKWUniteObjKind::CenterLegendary: if (!UniteCenterObj) UniteCenterObj = NU; break;
				default: break;
				}
			}
		}

		// Chip 1: TOP BOSS (Firewall Colossus)
		if (UniteTopObj && !UniteTopObj->IsDead())
		{
			Chips[NumChips++] = { TEXT("TOP: COLOSSUS LIVE"), Hex(TEXT("38BDF8")) };
		}
		else if (GS->TopObjectiveSpawnRemaining > 0.5f)
		{
			Chips[NumChips++] = { FString::Printf(TEXT("TOP BOSS  %s"), *FormatClock(GS->TopObjectiveSpawnRemaining)), Hex(TEXT("7DD3FC")) };
		}
		// Chip 2: BOT BOSS (Overclock Dragon)
		if (UniteBotObj && !UniteBotObj->IsDead())
		{
			Chips[NumChips++] = { TEXT("BOT: DRAGON LIVE"), Hex(TEXT("FB923C")) };
		}
		else if (GS->BotObjectiveSpawnRemaining > 0.5f)
		{
			Chips[NumChips++] = { FString::Printf(TEXT("BOT BOSS  %s"), *FormatClock(GS->BotObjectiveSpawnRemaining)), Hex(TEXT("FDBA74")) };
		}
		// Chip 3: CENTER TITAN (Blue Screen Titan)
		if (UniteCenterObj && !UniteCenterObj->IsDead())
		{
			Chips[NumChips++] = { TEXT("CENTER: TITAN LIVE!"), Gold };
		}
		else if (GS->LegendaryBossSpawnRemaining > 0.5f)
		{
			Chips[NumChips++] = { FString::Printf(TEXT("CENTER TITAN  %s"), *FormatClock(GS->LegendaryBossSpawnRemaining)), Hex(TEXT("FDE047")) };
		}
		else if (bFinal2M)
		{
			Chips[NumChips++] = { TEXT("CENTER TITAN  DOWN"), Hex(TEXT("94A3B8")) };
		}
	}
	else
	{
		const float MinionsSpawnIn = GS->GetMinionsSpawnIn();
		Chips[NumChips++] = MinionsSpawnIn > 0.f
			? FChip{ FString::Printf(TEXT("MINIONS IN  %ds"), FMath::CeilToInt(MinionsSpawnIn)), Gold }
			: FChip{ FString::Printf(TEXT("WAVE  %ds"), FMath::CeilToInt(GS->GetNextWaveIn())), Hex(TEXT("9AD7FF")) };
		// League-style minion timer banner under the score bar ("MINIONS SPAWN IN 0:14")
		if (MinionsSpawnIn > 0.f)
		{
			bShowMinionBanner = true;
			const int32 SecLeft = FMath::CeilToInt(MinionsSpawnIn);
			const FString BannerTxt = FString::Printf(TEXT("MINIONS SPAWN IN  0:%02d"), SecLeft);
			const FSlateFontInfo BannerF = Font(TEXT("Black"), SecLeft <= 5 ? 12.f : 10.5f);
			const float BW = D.Measure(BannerTxt, BannerF).X + 44.f, BH = 28.f, BY = SubY + 26.f;
			const float Pulse = SecLeft <= 5 ? (0.55f + 0.45f * FMath::Abs(FMath::Sin((float)GS->GetServerWorldTimeSeconds() * 3.2f))) : 0.85f;
			D.L = BaseL + 1;
			D.Chamfer(Cx - BW * 0.5f, BY, BW, BH, 9.f, 3.f, 9.f, 3.f, Hex(TEXT("2A1E08"), 0.92f));
			D.ChamferStroke(Cx - BW * 0.5f, BY, BW, BH, 9.f, 3.f, 9.f, 3.f, WithA(Gold, Pulse), 1.4f);
			D.L = BaseL + 2;
			D.TextV(BannerTxt, Cx, BY + BH * 0.5f, BannerF, Gold, EAlign::Center);
			D.L = BaseL;
		}
		{
			const AKWWorldBoss* CandA = (Dir && Dir->GetBoss()) ? Dir->GetBoss() : GS->GetWorldBoss();
			const AKWWorldBoss* CandB = (Dir && Dir->GetBossSecondary()) ? Dir->GetBossSecondary() : GS->GetWorldBossSecondary();
			for (const AKWWorldBoss* C : { CandA, CandB })
			{
				if (!C || C->IsDead()) continue;
				if (C->GetBossId() == TEXT("BossLisa")) BossNorth = C;
				else BossSouth = C;
			}
		}
		int32 RunesUp = 0;
		if (GetWorld())
		{
			for (TActorIterator<AKWPowerRune> It(GetWorld()); It; ++It)
			{
				if (*It && !It->IsPendingKillPending()) { ++RunesUp; }
			}
		}
		const float NextRuneIn = (Dir && Dir->HasAuthority()) ? Dir->GetNextRuneIn() : GS->GetNextRuneIn();
		const float BossRespawnIn = (Dir && Dir->HasAuthority()) ? Dir->GetBossRespawnIn() : GS->GetBossRespawnIn();
		const float NorthRespawnIn = (Dir && Dir->HasAuthority()) ? Dir->GetBossNorthRespawnIn() : BossRespawnIn;
		const float SouthRespawnIn = (Dir && Dir->HasAuthority()) ? Dir->GetBossSouthRespawnIn() : BossRespawnIn;
		if (Dir || GS->IsLanMatch() || BossSouth || BossNorth || NextRuneIn > 0.f)
		{
			Chips[NumChips++] = RunesUp > 0 ? FChip{ FString::Printf(TEXT("RUNES UP  %d"), RunesUp), Cyan }
				: FChip{ FString::Printf(TEXT("RUNES  %s"), *FormatClock(NextRuneIn)), Hex(TEXT("7FA6C2")) };
			if (BossNorth)
			{
				const FString Mk = BossNorth->GetUpgradeTier() > 0 ? (TEXT(" ") + AKWWorldBoss::GetTierRoman(BossNorth->GetUpgradeTier())) : FString();
				Chips[NumChips++] = { FString::Printf(TEXT("N: LISA%s"), *Mk), Hex(TEXT("EF4444")) };
			}
			else if (NorthRespawnIn > 0.f)
			{
				Chips[NumChips++] = { FString::Printf(TEXT("N: LISA  %s"), *FormatClock(NorthRespawnIn)), Hex(TEXT("F87171")) };
			}
			if (BossSouth)
			{
				const FString Mk = BossSouth->GetUpgradeTier() > 0 ? (TEXT(" ") + AKWWorldBoss::GetTierRoman(BossSouth->GetUpgradeTier())) : FString();
				Chips[NumChips++] = { FString::Printf(TEXT("S: JENSEN%s"), *Mk), Hex(TEXT("22C55E")) };
			}
			else if (SouthRespawnIn > 0.f)
			{
				Chips[NumChips++] = { FString::Printf(TEXT("S: JENSEN  %s"), *FormatClock(SouthRespawnIn)), Hex(TEXT("4ADE80")) };
			}
		}
	}
	if (NumChips < 8)
	{
		const FLinearColor DiffC = GS->AiDifficulty == EKWAiDifficulty::Easy ? Emerald
			: (GS->AiDifficulty == EKWAiDifficulty::Hard ? Hex(TEXT("F59E0B"))
				: (GS->AiDifficulty == EKWAiDifficulty::Extreme ? Hex(TEXT("EF4444")) : Hex(TEXT("7FA6C2"))));
		Chips[NumChips++] = { FString::Printf(TEXT("AI: %s"), KWAiDifficultyName(GS->AiDifficulty)), DiffC };
	}
	if (GS->IsLanMatch() && NumChips < 8)
	{
		Chips[NumChips++] = { FString::Printf(TEXT("LAN  %dP"), GS->GetActivePlayerCount()), Emerald };
	}
	if (GS->GetSpectatorCount() > 0 && NumChips < 8)
	{
		Chips[NumChips++] = { FString::Printf(TEXT("%d SPEC"), GS->GetSpectatorCount()), Hex(TEXT("C084FC")) };
	}
	if (bSpec && NumChips < 8)
	{
		Chips[NumChips++] = { TEXT("SPECTATING"), Hex(TEXT("E879F9")) };
	}
	const FSlateFontInfo ChipF = Font(TEXT("Bold"), 7.f);
	const bool bRockOn = GetSettingsData().bBattleRockMusic;
	const FString RockChipTxt = bRockOn ? TEXT("ROCK BGM: ON") : TEXT("ROCK BGM: OFF");
	const float RockChipW = D.Measure(RockChipTxt, ChipF).X + 24.f;
	const bool bScoreOpen = IsScoreboardOpen();
	const FString TabChipTxt = bScoreOpen ? TEXT("TAB: CLOSE") : TEXT("TAB: BUILDS");
	const float TabChipW = D.Measure(TabChipTxt, ChipF).X + 22.f;
	float ChipW[8] = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	float ChipsTotal = 0.f;
	for (int32 I = 0; I < NumChips; ++I)
	{
		ChipW[I] = D.Measure(Chips[I].Text, ChipF).X + 22.f;
		ChipsTotal += ChipW[I] + (I > 0 ? 6.f : 0.f);
	}
	ChipsTotal += (NumChips > 0 ? 6.f : 0.f) + RockChipW + 6.f + TabChipW;
	{
		float Cxp = Cx - ChipsTotal * 0.5f;
		for (int32 I = 0; I < NumChips; ++I)
		{
			D.Chamfer(Cxp, SubY, ChipW[I], 18.f, 0.f, 0.f, 7.f, 7.f, Hex(TEXT("071A29"), 0.9f));
			D.Rect(Cxp + 7.f, SubY + 6.f, 3.f, 6.f, Chips[I].Color);
			Cxp += ChipW[I] + 6.f;
		}
		// Interactive clickable Rock Battle Music ON/OFF toggle pill
		BattleRockToggleRect = FBox2f(FVector2f(Cxp, SubY - 1.f), FVector2f(Cxp + RockChipW, SubY + 19.f));
		const bool bRockHov = BattleRockToggleRect.IsInside(MouseRef);
		const FLinearColor RockCol = bRockOn ? Gold : Hex(TEXT("7FA6C2"));
		D.Chamfer(Cxp, SubY, RockChipW, 18.f, 0.f, 0.f, 7.f, 7.f,
			bRockHov ? Hex(TEXT("1D4E70"), 0.95f) : (bRockOn ? Hex(TEXT("2A1E08"), 0.94f) : Hex(TEXT("071A29"), 0.90f)));
		D.ChamferStroke(Cxp, SubY, RockChipW, 18.f, 0.f, 0.f, 7.f, 7.f, bRockHov ? White : WithA(RockCol, bRockOn ? 0.9f : 0.5f), bRockHov ? 1.4f : 1.f);
		D.Disc(FVector2f(Cxp + 9.f, SubY + 9.f), 3.f, bRockOn ? Gold : Hex(TEXT("5C768A")));
		Cxp += RockChipW + 6.f;
		// Interactive clickable TAB: BUILDS / Game Status toggle pill
		ScoreboardToggleRect = FBox2f(FVector2f(Cxp, SubY - 1.f), FVector2f(Cxp + TabChipW, SubY + 19.f));
		const bool bTabHov = ScoreboardToggleRect.IsInside(MouseRef);
		D.Chamfer(Cxp, SubY, TabChipW, 18.f, 0.f, 0.f, 7.f, 7.f,
			bScoreOpen ? Hex(TEXT("0A3E52"), 0.96f) : (bTabHov ? Hex(TEXT("1D4E70"), 0.95f) : Hex(TEXT("071A29"), 0.90f)));
		D.ChamferStroke(Cxp, SubY, TabChipW, 18.f, 0.f, 0.f, 7.f, 7.f, (bScoreOpen || bTabHov) ? Cyan : WithA(Cyan, 0.55f), (bScoreOpen || bTabHov) ? 1.4f : 1.f);
		D.Rect(Cxp + 7.f, SubY + 6.f, 3.f, 6.f, Cyan);
	}
	// day/night orb in the centre panel (or glowing 2X / Aeos diamond emblem in Unite mode)
	const FVector2f Orb(Cx + MidW * 0.5f - 18.f, Y + 16.f);
	if (bUnite)
	{
		D.Disc(Orb, 9.5f, bFinal2M ? WithA(Gold, 0.25f + 0.35f * FinalPulse) : Hex(TEXT("0A2940")));
		D.Diamond(Orb, 6.2f, bFinal2M ? Lerp(Gold, Hex(TEXT("FFF3B0")), FinalPulse) : Gold);
		D.Diamond(Orb, 2.8f, White);
	}
	else
	{
		const float Cyc = FMath::Fmod(GS->GetMatchTime(), 240.f);
		const bool bNight = Cyc >= 120.f;
		D.Disc(Orb, 8.5f, bNight ? Hex(TEXT("1E3A5F")) : Hex(TEXT("3B2A05")));
		if (bNight)
		{
			D.Disc(Orb, 5.5f, Hex(TEXT("C7D2FE")));
			D.Disc(Orb + FVector2f(2.8f, -2.f), 4.8f, Hex(TEXT("1E3A5F")));
		}
		else
		{
			D.Disc(Orb, 5.f, Gold);
		}
	}
	// PC Worth mark
	if (BrandMark)
	{
		// pcw_mark is 576 x 515: keep its aspect
		D.Image(BrandBrush, Cx - MidW * 0.5f + 10.f, Y + 9.f, 31.f, 31.f * 515.f / 576.f, FLinearColor(1, 1, 1, 0.95f));
	}

	D.L = BaseL + 2;
	D.Text(bUnite ? TEXT("RED SCORE") : TEXT("RED"), X0 + 14.f, Y + 7.f, Font(TEXT("Black"), bUnite ? 7.2f : 8.f), FLinearColor(1, 1, 1, 0.85f));
	const float ScoreFontSz = (RedS >= 1000 || BlueS >= 1000) ? 24.f : ((RedS >= 100 || BlueS >= 100) ? 27.f : 30.f);
	D.TextV(FString::FromInt(RedS), X0 + BlockW - 14.f, Y + Hh * 0.57f, Font(TEXT("Black"), ScoreFontSz, 1.f, FLinearColor(0.3f, 0, 0, 0.6f)), White, EAlign::Right);
	D.Text(bUnite ? TEXT("BLUE SCORE") : TEXT("BLUE"), Cx + MidW * 0.5f + BlockW - 14.f, Y + 7.f, Font(TEXT("Black"), bUnite ? 7.2f : 8.f), FLinearColor(1, 1, 1, 0.85f), EAlign::Right);
	D.TextV(FString::FromInt(BlueS), Cx + MidW * 0.5f + 14.f, Y + Hh * 0.57f, Font(TEXT("Black"), ScoreFontSz, 1.f, FLinearColor(0, 0.1f, 0.3f, 0.6f)), White);
	if (bUnite)
	{
		const FLinearColor ClockCol = bFinal2M ? Lerp(Gold, Hex(TEXT("FF4D52")), FinalPulse) : White;
		D.TextV(FormatClock(UniteRem), Cx, Y + 25.f, Font(TEXT("Black"), 20.f, bFinal2M ? 1.5f : 0.f, FLinearColor(0.25f, 0.05f, 0.f, 0.8f)), ClockCol, EAlign::Center);
		D.TextV(TEXT("TROPICAL UNITE"), Cx, Y + 46.f, Font(TEXT("BoldCondensed"), 7.6f), bFinal2M ? Hex(TEXT("FFE27A")) : Hex(TEXT("8FB3CC")), EAlign::Center);
		D.TextV(bFinal2M ? TEXT("2\u00D7 FINAL STRETCH!") : TEXT("10:00 POINT SCORING"), Cx, Y + 58.f, Font(TEXT("Black"), 7.0f), bFinal2M ? Lerp(Gold, Hex(TEXT("FF6B70")), FinalPulse) : Gold, EAlign::Center);
	}
	else
	{
		D.TextV(FormatClock(GS->GetMatchTime()), Cx, Y + 26.f, Font(TEXT("Black"), 19.f), White, EAlign::Center);
		D.TextV(GS->ModeName.ToString().ToUpper(), Cx, Y + 46.f, Font(TEXT("BoldCondensed"), 7.5f), Hex(TEXT("8FB3CC")), EAlign::Center);
		D.TextV(FString::Printf(TEXT("FIRST TO %d"), Limit), Cx, Y + 58.f, Font(TEXT("Black"), 7.f), Gold, EAlign::Center);
	}
	{
		float Cxp = Cx - ChipsTotal * 0.5f;
		for (int32 I = 0; I < NumChips; ++I)
		{
			D.TextV(Chips[I].Text, Cxp + 14.f, SubY + 9.f, ChipF, Chips[I].Color);
			Cxp += ChipW[I] + 6.f;
		}
		D.TextV(RockChipTxt, Cxp + 16.f, SubY + 9.f, ChipF, bRockOn ? Gold : Hex(TEXT("94B4CC")));
		Cxp += RockChipW + 6.f;
		D.TextV(TabChipTxt, Cxp + 14.f, SubY + 9.f, ChipF, bScoreOpen ? White : Cyan);
	}

	// Glowing golden "FINAL STRETCH · 2× SCORES!" pill during final 2 minutes of Unite mode
	float NextY = SubY + 24.f;
	if (bShowMinionBanner)
	{
		NextY = SubY + 58.f;
	}
	if (bFinal2M)
	{
		bFinalStretchBanner = true;
		const FString FsTxt = TEXT("FINAL STRETCH  \u00B7  2\u00D7 SCORES!");
		const FSlateFontInfo FsF = Font(TEXT("Black"), 10.5f, 1.2f, FLinearColor(0.25f, 0.10f, 0.f, 0.85f));
		const float BW = D.Measure(FsTxt, FsF).X + 54.f, BH = 26.f;
		const float BX = Cx - BW * 0.5f, BY = NextY;
		D.L = BaseL;
		D.Chamfer(BX - 3.f, BY - 3.f, BW + 6.f, BH + 6.f, 10.f, 4.f, 10.f, 4.f, WithA(Gold, 0.24f * FinalPulse));
		D.ChamferGradV(BX, BY, BW, BH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("5E3A06"), 0.96f), Hex(TEXT("261402"), 0.96f));
		D.L = BaseL + 1;
		D.ChamferStroke(BX, BY, BW, BH, 8.f, 3.f, 8.f, 3.f, Lerp(Gold, Hex(TEXT("FFF3B0")), FinalPulse), 1.7f);
		D.Diamond(FVector2f(BX + 14.f, BY + BH * 0.5f), 4.5f, Hex(TEXT("FFE27A")));
		D.Diamond(FVector2f(BX + BW - 14.f, BY + BH * 0.5f), 4.5f, Hex(TEXT("FFE27A")));
		D.L = BaseL + 2;
		D.TextV(FsTxt, Cx, BY + BH * 0.5f, FsF, Lerp(Hex(TEXT("FFE27A")), White, FinalPulse * 0.45f), EAlign::Center);
		D.L = BaseL;
		NextY = BY + BH + 6.f;
	}

	// team portrait strips (clickable in Spectator mode for any hero, and in normal play for your own team!)
	TopBarHeroRects.Reset();
	TopBarHeroPtrs.Reset();
	const FKWUserSettingsData& TopSettings = GetSettingsData();
	const AKWPlayerController* TopPC = GetKWController();
	const TArray<AKWHeroCharacter*> OrderedAllies = (!bSpec && TopPC) ? TopPC->GetOrderedAllies() : TArray<AKWHeroCharacter*>();
	const AKWHeroCharacter* ViewHeroPtr = GetViewHero();
	int32 SpecHotkeyIdx = 0;
	for (int32 Team = 0; Team < 2; ++Team)
	{
		const TArray<AKWHeroCharacter*> Heroes = GS->GetTeamHeroes((uint8)Team);
		const float S = 38.f, G = 5.f;
		for (int32 I = 0; I < Heroes.Num() && I < 5; ++I)
		{
			AKWHeroCharacter* H = Heroes[I];
			const float X = Team == 0 ? X0 - 10.f - (I + 1) * (S + G) + G : Cx + MidW * 0.5f + BlockW + 10.f + I * (S + G);
			const float Py = Y + 4.f;
			const FBox2f PortR(FVector2f(X, Py), FVector2f(X + S, Py + S + 8.f));
			if (H)
			{
				TopBarHeroRects.Add(PortR);
				TopBarHeroPtrs.Add(H);
			}
			const bool bClickableTeamPort = bSpec || (H && Team == GetViewerTeam());
			const bool bPortHov = bClickableTeamPort && PortR.IsInside(MouseRef);
			const bool bWatched = H && H == ViewHeroPtr;
			D.L = BaseL;
			DrawPortrait(D, H, X, Py, S, 6.f);
			D.L = BaseL + 1;
			const FLinearColor RimC = bPortHov ? White : (bWatched ? (bSpec ? Cyan : Gold) : (Team == 0 ? KWUI::Red : Blue));
			D.ChamferStroke(X, Py, S, S, 6.f, 6.f, 6.f, 6.f, RimC, (bWatched || bPortHov) ? 2.2f : 1.4f);
			D.Rect(X, Py + S + 3.f, S, 4.f, Hex(TEXT("061420"), 0.9f));
			if (H && !H->IsDead())
			{
				const FLinearColor BarCol = bSpec ? (Team == 0 ? Hex(TEXT("EF4444")) : Hex(TEXT("38BDF8"))) : (Team == GetViewerTeam() ? HpGreen : Hex(TEXT("EF4444")));
				D.Rect(X, Py + S + 3.f, S * H->GetHealthPct(), 4.f, BarCol);
			}
			if (H && H->IsDead())
			{
				D.Chamfer(X, Py, S, S, 6.f, 6.f, 6.f, 6.f, FLinearColor(0.f, 0.f, 0.f, 0.45f));
			}
			++SpecHotkeyIdx;
			if (H)
			{
				if (bSpec && SpecHotkeyIdx <= 10)
				{
					D.L = BaseL + 2;
					const FString KeyTag = SpecHotkeyIdx == 10 ? TEXT("0") : FString::FromInt(SpecHotkeyIdx);
					D.Text(KeyTag, X + 3.f, Py + 1.f, Font(TEXT("Black"), 6.2f, 1.f), bWatched ? Cyan : Light);
				}
				else if (!bSpec && Team == GetViewerTeam())
				{
					FString CamKeyTag;
					FLinearColor CamKeyCol = Cyan;
					if (H == ViewHeroPtr)
					{
						CamKeyTag = FKWUserSettingsData::KeyShortLabel(TopSettings.CenterHeroKey);
						CamKeyCol = Gold;
					}
					else if (OrderedAllies.Num() > 0 && H == OrderedAllies[0])
					{
						CamKeyTag = FKWUserSettingsData::KeyShortLabel(TopSettings.SelectAlly1Key);
					}
					else if (OrderedAllies.Num() > 1 && H == OrderedAllies[1])
					{
						CamKeyTag = FKWUserSettingsData::KeyShortLabel(TopSettings.SelectAlly2Key);
					}
					if (!CamKeyTag.IsEmpty())
					{
						const float CamChipW = CamKeyTag.Len() > 2 ? 22.f : 16.f;
						D.L = BaseL + 1;
						D.Chamfer(X + 1.5f, Py + 1.5f, CamChipW, 11.f, 2.f, 2.f, 2.f, 2.f, Hex(TEXT("04101A"), 0.88f));
						D.L = BaseL + 2;
						D.TextV(CamKeyTag, X + 1.5f + CamChipW * 0.5f, Py + 7.f, Font(TEXT("Black"), 5.6f), CamKeyCol, EAlign::Center);
					}
				}
				D.L = BaseL + 2;
				if (H->IsDead())
				{
					D.TextV(FString::FromInt(FMath::CeilToInt(H->GetRespawnRemaining())), X + S * 0.5f, Py + S * 0.5f, Font(TEXT("Black"), 13.f, 1.f), White, EAlign::Center);
				}
				D.Text(FString::FromInt(H->GetHeroLevel()), X + S - 3.f, Py + S - 13.f, Font(TEXT("Black"), 6.5f, 1.f), Gold, EAlign::Right);
			}
		}
	}

	// boss context bar (spec §10) — show whichever World Boss OR Unite Objective Boss is engaged or near player/camera
	bContextBar = false;
	{
		const AKWHeroCharacter* Me = GetViewHero();
		const AKWPlayerController* KPC = GetKWController();
		const AKWCameraPawn* Cam = KPC ? KPC->GetCameraPawn() : nullptr;
		const AKWNeutralUnit* ActiveBoss = nullptr;
		float BestDist = BIG_NUMBER;
		const AKWNeutralUnit* BossCands[5] = { BossSouth, BossNorth, UniteCenterObj, UniteTopObj, UniteBotObj };
		for (const AKWNeutralUnit* Cand : BossCands)
		{
			if (!Cand || Cand->IsDead()) continue;
			const FVector BL = Cand->GetActorLocation();
			const float DMe = Me ? FVector::Dist2D(Me->GetActorLocation(), BL) : BIG_NUMBER;
			const float DCam = Cam ? FVector::Dist2D(Cam->GetFocus(), BL) : BIG_NUMBER;
			const float DMin = FMath::Min(DMe, DCam);
			const bool bNear = DMe < 2400.f || DCam < 2000.f;
			if (bNear || bBossBarForced || Cand->GetHealthPct() < 0.995f)
			{
				if (DMin < BestDist)
				{
					BestDist = DMin;
					ActiveBoss = Cand;
				}
			}
		}
		if (ActiveBoss)
		{
			D.L = BaseL;
			PaintContextBar(D, NextY);
			bContextBar = true;
			NextY += 50.f;
		}
	}

	// toast line (spec: fixed, top 78 px, centred)
	const double T = Now();
	if (!ToastText.IsEmpty() && T - ToastTime < 3.2)
	{
		const float A = FMath::Clamp((float)(3.2 - (T - ToastTime)) / 0.5f, 0.f, 1.f);
		const FSlateFontInfo TF = Font(TEXT("Bold"), 10.f);
		const FVector2f Sz = D.Measure(ToastText, TF);
		const float TY = NextY;
		D.L = BaseL;
		D.Chamfer(Cx - Sz.X * 0.5f - 18.f, TY, Sz.X + 36.f, 24.f, 8.f, 8.f, 8.f, 8.f, Hex(TEXT("071A29"), 0.9f * A));
		D.Rect(Cx - Sz.X * 0.5f - 10.f, TY + 22.f, Sz.X + 20.f, 2.f, WithA(Cyan, A));
		D.L = BaseL + 2;
		D.TextV(ToastText, Cx, TY + 12.f, TF, WithA(Light, A), EAlign::Center);
	}
	D.L = BaseL;
}

AKWArenaDirector* AKWHUD::GetArenaDirector() const
{
	const UWorld* W = GetWorld();
	if (const AKWGameMode* GM = W ? W->GetAuthGameMode<AKWGameMode>() : nullptr)
	{
		return GM->GetArenaDirector();
	}
	if (const AKWGameState* GS = GetKWGameState())
	{
		return GS->GetArenaDirector();
	}
	return nullptr;
}

void AKWHUD::PaintContextBar(FKWDraw& D, float Y)
{
	const AKWArenaDirector* Dir = GetArenaDirector();
	const AKWGameState* GS = GetKWGameState();
	const AKWHeroCharacter* Me = GetViewHero();
	const AKWPlayerController* KPC = GetKWController();
	const AKWCameraPawn* Cam = KPC ? KPC->GetCameraPawn() : nullptr;
	const AKWNeutralUnit* BossUnit = nullptr;
	{
		TArray<const AKWNeutralUnit*, TInlineAllocator<6>> Cands;
		if (const AKWWorldBoss* A = (Dir && Dir->GetBoss()) ? Dir->GetBoss() : (GS ? GS->GetWorldBoss() : nullptr)) Cands.Add(A);
		if (const AKWWorldBoss* B = (Dir && Dir->GetBossSecondary()) ? Dir->GetBossSecondary() : (GS ? GS->GetWorldBossSecondary() : nullptr)) Cands.Add(B);
		if (GS && GS->IsUniteMode())
		{
			if (Dir)
			{
				if (Dir->GetUniteCenterLegendary()) Cands.AddUnique(Dir->GetUniteCenterLegendary());
				if (Dir->GetUniteTopObjective()) Cands.AddUnique(Dir->GetUniteTopObjective());
				if (Dir->GetUniteBotObjective()) Cands.AddUnique(Dir->GetUniteBotObjective());
			}
			if (const UKWEventsSubsystem* EvU = UKWEventsSubsystem::Get(this))
			{
				for (const TObjectPtr<AKWUnitBase>& UP : EvU->GetUnits())
				{
					const AKWNeutralUnit* NU = Cast<AKWNeutralUnit>(UP.Get());
					if (NU && !NU->IsDead() && NU->IsBoss() && NU->GetUniteObjKind() != EKWUniteObjKind::Wild)
					{
						Cands.AddUnique(NU);
					}
				}
			}
		}
		float BestDist = BIG_NUMBER;
		for (const AKWNeutralUnit* C : Cands)
		{
			if (!C || C->IsDead()) continue;
			const FVector BL = C->GetActorLocation();
			const float DMin = FMath::Min(Me ? FVector::Dist2D(Me->GetActorLocation(), BL) : BIG_NUMBER,
				Cam ? FVector::Dist2D(Cam->GetFocus(), BL) : BIG_NUMBER);
			if (DMin < BestDist)
			{
				BestDist = DMin;
				BossUnit = C;
			}
		}
	}
	if (!BossUnit)
	{
		return;
	}
	const AKWWorldBoss* Boss = Cast<AKWWorldBoss>(BossUnit);
	const int32 BaseL = D.L;
	const float Cx = D.Size.X * 0.5f;
	const float W = 420.f, Hh = 42.f, X = Cx - W * 0.5f;
	const bool bIsJensen = Boss && Boss->GetBossId() == TEXT("BossJensen");
	const bool bIsLisa = Boss && Boss->GetBossId() == TEXT("BossLisa");
	const EKWUniteObjKind ObjKind = BossUnit->GetUniteObjKind();
	const bool bUniteObj = !Boss && ObjKind != EKWUniteObjKind::Wild;
	const FLinearColor BossC = bUniteObj
		? (ObjKind == EKWUniteObjKind::CenterLegendary ? Gold : (ObjKind == EKWUniteObjKind::TopObjective ? Hex(TEXT("38BDF8")) : Hex(TEXT("FB923C"))))
		: (bIsJensen ? Hex(TEXT("22C55E")) : (bIsLisa ? Hex(TEXT("EF4444")) : Hex(TEXT("E879F9"))));
	const FLinearColor BgTop = bUniteObj
		? (ObjKind == EKWUniteObjKind::CenterLegendary ? Hex(TEXT("3B2705"), 0.94f) : (ObjKind == EKWUniteObjKind::TopObjective ? Hex(TEXT("082C42"), 0.94f) : Hex(TEXT("3B1906"), 0.94f)))
		: (bIsJensen ? Hex(TEXT("0A2E1A"), 0.94f) : (bIsLisa ? Hex(TEXT("3B0D14"), 0.94f) : Hex(TEXT("2A0F3D"), 0.92f)));
	const FLinearColor BarA = bUniteObj
		? (ObjKind == EKWUniteObjKind::CenterLegendary ? Hex(TEXT("B45309")) : (ObjKind == EKWUniteObjKind::TopObjective ? Hex(TEXT("0369A1")) : Hex(TEXT("C2410C"))))
		: (bIsJensen ? Hex(TEXT("15803D")) : (bIsLisa ? Hex(TEXT("B91C1C")) : Hex(TEXT("7E22CE"))));
	const FLinearColor BarB = bUniteObj
		? (ObjKind == EKWUniteObjKind::CenterLegendary ? Hex(TEXT("FDE047")) : (ObjKind == EKWUniteObjKind::TopObjective ? Hex(TEXT("38BDF8")) : Hex(TEXT("FB923C"))))
		: (bIsJensen ? Hex(TEXT("4ADE80")) : (bIsLisa ? Hex(TEXT("F87171")) : Hex(TEXT("E11D48"))));
	D.Chamfer(X + 3.f, Y + 4.f, W, Hh, 10.f, 10.f, 10.f, 10.f, FLinearColor(0, 0, 0, 0.35f));
	D.ChamferGradV(X, Y, W, Hh, 10.f, 10.f, 10.f, 10.f, BgTop, Hex(TEXT("071A29"), 0.94f));
	D.ChamferStroke(X, Y, W, Hh, 10.f, 10.f, 10.f, 10.f, WithA(BossC, 0.85f), 1.3f);
	// boss crest
	const FVector2f Cr(X + 22.f, Y + Hh * 0.5f);
	D.Diamond(Cr, 13.f, WithA(BossC, 0.9f));
	D.Diamond(Cr, 8.f, BgTop);
	D.Disc(Cr, 3.f, BossC);
	const float BX = X + 44.f, BW = W - 56.f;
	const float Pct = FMath::Clamp(BossUnit->GetHealthPct(), 0.f, 1.f);
	D.Bar(BX, Y + 20.f, BW, 11.f, Pct, BarA, BarB, Hex(TEXT("061420"), 0.95f), 3.f);
	const float Tel = Boss ? FMath::Clamp(Boss->GetTelegraphProgress(), 0.f, 1.f) : 0.f;
	if (Tel > 0.f)
	{
		D.Rect(BX, Y + 34.f, BW * Tel, 3.f, Hex(TEXT("F59E0B")));
	}
	D.L = BaseL + 2;
	D.TextV(BossUnit->GetDisplayName().ToString().ToUpper(), BX, Y + 11.f, Font(TEXT("Black"), 9.f), White);
	const FString PitTag = bUniteObj
		? (ObjKind == EKWUniteObjKind::CenterLegendary ? TEXT("CENTER LEGENDARY") : (ObjKind == EKWUniteObjKind::TopObjective ? TEXT("TOP BOSS") : TEXT("BOT BOSS")))
		: (bIsLisa ? TEXT("NORTH BOSS") : (bIsJensen ? TEXT("SOUTH BOSS") : TEXT("FINAL BOSS")));
	const FString Right = (Boss && Tel > 0.f && !Boss->GetSkillName().IsEmpty())
		? FString::Printf(TEXT("CASTING  %s"), *Boss->GetSkillName().ToString().ToUpper())
		: FString::Printf(TEXT("%s  \u00B7  %s / %s"), *PitTag, *FormatNum(BossUnit->GetHealth()), *FormatNum(BossUnit->GetMaxHealth()));
	D.TextV(Right, BX + BW, Y + 11.f, Font(TEXT("Bold"), 7.5f), Tel > 0.f ? Hex(TEXT("FBBF24")) : BossC, EAlign::Right);
	D.L = BaseL;
}

// --------------------------------------------------------------------------------------------------------- kill feed

void AKWHUD::PaintKillFeed(FKWDraw& D)
{
	const int32 BaseL = D.L;
	const double T = Now();
	const float Right = D.Size.X - 14.f;
	float Y = 14.f;
	const FSlateFontInfo NF = Font(TEXT("Bold"), 8.5f);
	const FSlateFontInfo GF = Font(TEXT("Bold"), 7.5f);
	int32 Shown = 0;
	for (int32 I = Feed.Num() - 1; I >= 0 && Shown < 6; --I)
	{
		const FFeedEntry& F = Feed[I];
		const float Age = (float)(T - F.Time);
		if (Age > 12.f)
		{
			break;
		}
		const float A = FMath::Clamp((12.f - Age) / 1.2f, 0.f, 1.f) * FMath::Clamp(Age / 0.15f, 0.f, 1.f);
		const FString GoldS = F.Gold > 0 ? FString::Printf(TEXT("+%sg"), *FormatNum((float)F.Gold)) : FString();
		const FVector2f KS = D.Measure(F.Killer, NF), VS = D.Measure(F.Victim, NF), GS = D.Measure(GoldS, GF);
		const float P = 22.f;
		const float W = 10.f + P + 6.f + KS.X + 34.f + P + 6.f + VS.X + (GoldS.IsEmpty() ? 10.f : GS.X + 18.f);
		const float X = Right - W;
		const float Hh = 28.f;
		const bool bInvolvesMe = (F.KillerHero.IsValid() && F.KillerHero.Get() == GetViewHero()) || (F.VictimHero.IsValid() && F.VictimHero.Get() == GetViewHero());
		const FLinearColor KC = F.KillerTeam == KWTeam::Red ? KWUI::Red : (F.KillerTeam == KWTeam::Blue ? Blue : Gold);
		const FLinearColor VC = F.VictimTeam == KWTeam::Red ? KWUI::Red : Blue;
		D.L = BaseL;
		D.Chamfer(X, Y, W, Hh, 8.f, 0.f, 8.f, 0.f, Hex(TEXT("071A29"), 0.86f * A));
		D.RectGradH(X + 8.f, Y, W * 0.4f, Hh, WithA(KC, 0.28f * A), WithA(KC, 0.f));
		D.RectGradH(X + W * 0.6f, Y, W * 0.4f, Hh, WithA(VC, 0.f), WithA(VC, 0.28f * A));
		if (bInvolvesMe)
		{
			D.ChamferStroke(X, Y, W, Hh, 8.f, 0.f, 8.f, 0.f, WithA(Gold, 0.8f * A), 1.2f);
		}
		if (F.bFirstBlood)
		{
			D.Rect(X + 8.f, Y + Hh - 2.f, W - 8.f, 2.f, WithA(Hex(TEXT("FF243C")), A));
		}
		float Cx = X + 10.f;
		// killer
		if (F.KillerHero.IsValid())
		{
			D.L = BaseL;
			DrawPortraitCircle(D, F.KillerHero.Get(), FVector2f(Cx + P * 0.5f, Y + Hh * 0.5f), P * 0.5f);
		}
		Cx += P + 6.f;
		D.L = BaseL + 2;
		D.TextV(F.Killer, Cx, Y + Hh * 0.5f, NF, WithA(F.KillerTeam == KWTeam::Red ? Hex(TEXT("FF8A8D")) : Hex(TEXT("8FD0FF")), A));
		Cx += KS.X + 6.f;
		// crossed blades glyph
		D.L = BaseL;
		const FVector2f G(Cx + 11.f, Y + Hh * 0.5f);
		D.Line(G + FVector2f(-7.f, -7.f), G + FVector2f(7.f, 7.f), WithA(Light, A), 2.f);
		D.Line(G + FVector2f(7.f, -7.f), G + FVector2f(-7.f, 7.f), WithA(Light, A), 2.f);
		D.Rect(G.X - 8.f, G.Y + 3.f, 4.f, 2.f, WithA(Gold, A));
		D.Rect(G.X + 4.f, G.Y + 3.f, 4.f, 2.f, WithA(Gold, A));
		Cx += 28.f;
		if (F.VictimHero.IsValid())
		{
			DrawPortraitCircle(D, F.VictimHero.Get(), FVector2f(Cx + P * 0.5f, Y + Hh * 0.5f), P * 0.5f);
		}
		Cx += P + 6.f;
		D.L = BaseL + 2;
		D.TextV(F.Victim, Cx, Y + Hh * 0.5f, NF, WithA(F.VictimTeam == KWTeam::Red ? Hex(TEXT("FF8A8D")) : Hex(TEXT("8FD0FF")), A));
		Cx += VS.X + 8.f;
		if (!GoldS.IsEmpty())
		{
			D.TextV(GoldS, Cx, Y + Hh * 0.5f, GF, WithA(Gold, A));
		}
		Y += Hh + 4.f;
		++Shown;
	}
	D.L = BaseL;
}

// ----------------------------------------------------------------------------------------------------------- banners

namespace
{
	FString GetAnnouncerKicker(const FString& IdLower)
	{
		if (IdLower == TEXT("first_blood")) return TEXT("* FIRST BLOOD *");
		if (IdLower == TEXT("multi_2"))     return TEXT("* MULTI-KILL 2X *");
		if (IdLower == TEXT("multi_3"))     return TEXT("* TRIPLE CARNAGE 3X *");
		if (IdLower == TEXT("multi_4"))     return TEXT("* QUADRA CARNAGE 4X *");
		if (IdLower == TEXT("multi_5"))     return TEXT("* ULTRA KILL 5X *");
		if (IdLower == TEXT("multi_6"))     return TEXT("* RAMPAGE!! 6X ANNIHILATION *");
		if (IdLower == TEXT("streak_3"))    return TEXT("* 3-KILL STREAK *");
		if (IdLower == TEXT("streak_4"))    return TEXT("* 4-KILL STREAK *");
		if (IdLower == TEXT("streak_5"))    return TEXT("* 5-KILL STREAK *");
		if (IdLower == TEXT("streak_6"))    return TEXT("* 6-KILL STREAK *");
		if (IdLower == TEXT("streak_7"))    return TEXT("* 7-KILL STREAK *");
		if (IdLower == TEXT("streak_8"))    return TEXT("* 8-KILL STREAK *");
		if (IdLower == TEXT("streak_9"))    return TEXT("* 9-KILL BLOOD LUST *");
		if (IdLower == TEXT("streak_10"))   return TEXT("* 10-KILL SOVEREIGN *");
		if (IdLower == TEXT("streak_11") || IdLower == TEXT("streak_12")) return TEXT("* 11+ BEYOND GODLIKE!! *");
		if (IdLower == TEXT("shutdown"))    return TEXT("* STREAK BROKEN *");
		if (IdLower == TEXT("ownage"))      return TEXT("* TEAM OWNAGE *");
		if (IdLower == TEXT("boss_spawn"))  return TEXT("* WORLD BOSS EVENT *");
		if (IdLower == TEXT("boss_slain"))  return TEXT("* WORLD BOSS VANQUISHED *");
		if (IdLower == TEXT("runes"))       return TEXT("* POWER RUNES *");
		if (IdLower == TEXT("tower_destroyed")) return TEXT("* DEFENSE TOWER SHATTERED *");
		if (IdLower == TEXT("super_creeps"))    return TEXT("* BARRACKS FALLEN \u00B7 SUPER CREEPS *");
		if (IdLower == TEXT("mega_creeps"))     return TEXT("* ALL BARRACKS FALLEN \u00B7 MEGA CREEPS *");
		if (IdLower == TEXT("aegis_claimed"))   return TEXT("* BOSS DROP CLAIMED *");
		if (IdLower == TEXT("final_stretch"))   return TEXT("* FINAL 2 MINUTES \u00B7 2X SCORES *");
		if (IdLower == TEXT("goal_broken"))     return TEXT("* GOAL ZONE DESTROYED *");
		if (IdLower == TEXT("unite_boss") || IdLower == TEXT("legendary_spawn")) return TEXT("* UNITE OBJECTIVE *");
		if (IdLower == TEXT("legendary_slain")) return TEXT("* LEGENDARY TITAN DEFEATED *");
		if (IdLower == TEXT("unite_score"))     return TEXT("* HUGE GOAL SCORE *");
		return FString();
	}

	FString GetCanonicalAnnouncerTitle(const FString& IdLower, const FString& FallbackUpper)
	{
		if (IdLower == TEXT("first_blood")) return TEXT("FIRST BLOOD!");
		if (IdLower == TEXT("multi_2"))     return TEXT("DOUBLE KILL!");
		if (IdLower == TEXT("multi_3"))     return TEXT("TRIPLE KILL!");
		if (IdLower == TEXT("multi_4"))     return TEXT("QUADRA KILL!");
		if (IdLower == TEXT("multi_5"))     return TEXT("ULTRA KILL!");
		if (IdLower == TEXT("multi_6"))     return TEXT("RAMPAGE!");
		if (IdLower == TEXT("streak_3"))    return TEXT("KILLING SPREE!");
		if (IdLower == TEXT("streak_4"))    return TEXT("DOMINATING!");
		if (IdLower == TEXT("streak_5"))    return TEXT("MEGA KILL!");
		if (IdLower == TEXT("streak_6"))    return TEXT("UNSTOPPABLE!");
		if (IdLower == TEXT("streak_7"))    return TEXT("WICKED SICK!");
		if (IdLower == TEXT("streak_8"))    return TEXT("MONSTER KILL!");
		if (IdLower == TEXT("streak_9"))    return TEXT("BLOOD LUST!");
		if (IdLower == TEXT("streak_10"))   return TEXT("GODLIKE!");
		if (IdLower == TEXT("streak_11") || IdLower == TEXT("streak_12")) return TEXT("BEYOND GODLIKE!");
		if (IdLower == TEXT("shutdown"))    return TEXT("SHUTDOWN!");
		if (IdLower == TEXT("ownage"))      return TEXT("OWNAGE!");
		return FallbackUpper;
	}
}

void AKWHUD::PaintBanners(FKWDraw& D)
{
	if (!bBannerActive)
	{
		return;
	}
	const int32 BaseL = D.L;
	const FBanner& B = CurrentBanner;
	const float Age = (float)(Now() - B.Start);
	const float Dur = FMath::Max(0.5f, B.A.Duration);
	if (Age > Dur)
	{
		return;
	}
	const float In = FMath::Clamp(Age / 0.18f, 0.f, 1.f);
	const float OutA = FMath::Clamp((Dur - Age) / 0.45f, 0.f, 1.f);
	const float A = In * OutA;
	const float Ease = 1.f - FMath::Pow(1.f - In, 3.f);

	const AKWHeroCharacter* KH = Cast<AKWHeroCharacter>(B.Killer.Get());
	const AKWHeroCharacter* VH = Cast<AKWHeroCharacter>(B.Victim.Get());
	const FString IdLower = B.A.Id.ToString().ToLower();
	const bool bHasHeroHeader = (KH != nullptr);
	const bool bShowVictimFace = (VH != nullptr) && (IdLower == TEXT("first_blood") || IdLower == TEXT("shutdown"));

	const FString KickerStr = GetAnnouncerKicker(IdLower);
	const FString TitleStr = GetCanonicalAnnouncerTitle(IdLower, B.A.Title.ToString().ToUpper());
	const FString SubStr = B.A.Subtitle.ToString();

	const FLinearColor C = B.A.Color.A > 0.f ? B.A.Color : KWUI::Red;
	const float Cx = D.Size.X * 0.5f;
	const float BaseW = bHasHeroHeader ? 536.f : 560.f;
	const float W = BaseW * (0.86f + 0.14f * Ease);
	const float Hh = bHasHeroHeader ? 148.f : 102.f;
	const float X = Cx - W * 0.5f;
	const float Y = 144.f + (bContextBar ? 44.f : 0.f) + (bFinalStretchBanner ? 30.f : 0.f);
	const float Ch = 14.f;

	// ---- outer glow & dark-glass broadcast card (matches Vercel web announcer card) ----
	D.L = BaseL;
	D.Chamfer(X - 4.f, Y - 4.f, W + 8.f, Hh + 8.f, Ch + 3.f, Ch + 3.f, Ch + 3.f, Ch + 3.f, WithA(C, 0.16f * A));
	D.Chamfer(X + 3.f, Y + 6.f, W, Hh, Ch, Ch, Ch, Ch, FLinearColor(0.f, 0.f, 0.f, 0.45f * A));
	D.ChamferGradV(X, Y, W, Hh, Ch, Ch, Ch, Ch, Hex(TEXT("0D243A"), 0.92f * A), Hex(TEXT("071320"), 0.96f * A));
	// Soft inner color wash radiating from center
	D.RectGradH(X + Ch, Y + 2.f, W * 0.5f - Ch, Hh - 4.f, WithA(C, 0.04f * A), WithA(C, 0.22f * A));
	D.RectGradH(Cx, Y + 2.f, W * 0.5f - Ch, Hh - 4.f, WithA(C, 0.22f * A), WithA(C, 0.04f * A));
	// Glowing border + bottom accent bar
	D.ChamferStroke(X, Y, W, Hh, Ch, Ch, Ch, Ch, WithA(C, 0.96f * A), 2.2f);
	D.Rect(X + 34.f, Y + Hh - 3.f, W - 68.f, 3.f, WithA(C, 0.95f * A));
	// Sweeping highlight
	const float Sweep = FMath::Fmod(Age * 0.85f, 1.45f) - 0.2f;
	if (Sweep > 0.f && Sweep < 1.f)
	{
		const float Sx = X + W * Sweep;
		D.RectGradH(Sx - 54.f, Y + 2.f, 54.f, Hh - 4.f, FLinearColor(1, 1, 1, 0.f), FLinearColor(1, 1, 1, 0.09f * A));
	}

	if (bHasHeroHeader)
	{
		const bool bIsRed = (KH->GetTeam() == KWTeam::Red);
		const bool bIsMe = KH->IsPlayerHero();
		const FLinearColor TeamCol = bIsRed ? Hex(TEXT("DC2626")) : Hex(TEXT("2563EB"));
		const FLinearColor RingCol = bIsMe ? Gold : (bIsRed ? Hex(TEXT("FF4757")) : Hex(TEXT("38BDF8")));

		const FString TeamTag = bIsMe ? (bIsRed ? TEXT("YOU • RED") : TEXT("YOU • BLUE")) : (bIsRed ? TEXT("RED TEAM") : TEXT("BLUE TEAM"));
		const FString KillerName = KH->GetDisplayName().ToString().ToUpper();
		const FKWHeroClassDef CDef = KH->GetClassDef();
		const FString HeroRoleLine = FString::Printf(TEXT("%s • %s"), *CDef.DisplayName.ToString().ToUpper(), *CDef.Role.ToString().ToUpper());

		const FSlateFontInfo TagF = Font(TEXT("Black"), 8.5f);
		const FSlateFontInfo NameF = Font(TEXT("Black"), 14.f, 1.2f, FLinearColor(0, 0, 0, 0.85f * A));
		const FSlateFontInfo RoleF = Font(TEXT("Bold"), 9.5f, 1.f, FLinearColor(0, 0, 0, 0.75f * A));

		const FVector2f TagSz = D.Measure(TeamTag, TagF);
		const float PillW = TagSz.X + 14.f;
		const float PillH = 17.f;
		const FVector2f NameSz = D.Measure(KillerName, NameF);
		const FVector2f RoleSz = D.Measure(HeroRoleLine, RoleF);
		const float TextBlockW = FMath::Max(PillW + 8.f + NameSz.X, RoleSz.X);
		const float PortraitR = 22.f;
		const float VictimExtra = bShowVictimFace ? 60.f : 0.f;
		const float GroupW = (PortraitR * 2.f) + 14.f + TextBlockW + VictimExtra;
		const float StartX = FMath::Max(X + 18.f, Cx - GroupW * 0.5f);

		const FVector2f PPos(StartX + PortraitR, Y + 34.f);
		// Killer portrait disc + 3D bust face icon
		D.Disc(PPos, PortraitR + 3.f, WithA(RingCol, A));
		DrawPortraitCircle(D, KH, PPos, PortraitR);

		// Streak / Multi-Kill pill overlapping bottom-right of portrait (matches flame badge in web card)
		const int32 StreakNum = FMath::Max(B.A.StreakCount, KH->Streak);
		const int32 MultiNum = FMath::Max(B.A.MultiKillCount, KH->MultiKillCount);
		FString BadgeStr;
		if (StreakNum >= 3)
		{
			BadgeStr = FString::Printf(TEXT("%d"), StreakNum);
		}
		else if (MultiNum >= 2)
		{
			BadgeStr = FString::Printf(TEXT("%dX"), MultiNum);
		}

		if (bShowVictimFace)
		{
			const FVector2f VPos(StartX + GroupW - 20.f, Y + 34.f);
			D.Disc(VPos, 21.f, WithA(VH->GetTeam() == KWTeam::Red ? KWUI::Red : Blue, A));
			DrawPortraitCircle(D, VH, VPos, 18.5f);
		}

		// Layer BaseL + 1: header pills, streak badge, victim slash, kicker, big headline & subtitle
		D.L = BaseL + 1;
		if (!BadgeStr.IsEmpty())
		{
			const FSlateFontInfo BF = Font(TEXT("Black"), 8.5f);
			const FVector2f BSz = D.Measure(BadgeStr, BF);
			const float BW = FMath::Max(22.f, BSz.X + 10.f);
			const float BH = 16.f;
			const float BX = PPos.X + PortraitR - BW * 0.62f;
			const float BY = PPos.Y + PortraitR - BH * 0.78f;
			D.Chamfer(BX, BY, BW, BH, 5.f, 5.f, 5.f, 5.f, WithA(Hex(TEXT("EA381F")), 0.98f * A));
			D.ChamferStroke(BX, BY, BW, BH, 5.f, 5.f, 5.f, 5.f, WithA(Gold, 0.95f * A), 1.3f);
			D.TextV(BadgeStr, BX + BW * 0.5f, BY + BH * 0.5f, BF, WithA(White, A), EAlign::Center);
		}

		if (bShowVictimFace)
		{
			const FVector2f VPos(StartX + GroupW - 20.f, Y + 34.f);
			D.Line(VPos + FVector2f(-14.f, 14.f), VPos + FVector2f(14.f, -14.f), WithA(KWUI::Red, A), 2.8f);
		}

		// Team badge pill + Killer display name + Hero Class/Role subtitle
		const float TextX = StartX + PortraitR * 2.f + 14.f;
		const float Row1Y = Y + 16.f;
		D.Chamfer(TextX, Row1Y, PillW, PillH, 4.f, 4.f, 4.f, 4.f, WithA(TeamCol, 0.95f * A));
		D.TextV(TeamTag, TextX + PillW * 0.5f, Row1Y + PillH * 0.5f, TagF, WithA(White, A), EAlign::Center);
		D.TextV(KillerName, TextX + PillW + 8.f, Row1Y + PillH * 0.5f, NameF, WithA(White, A), EAlign::Left);
		D.Text(HeroRoleLine, TextX, Row1Y + 21.f, RoleF, WithA(Lerp(C, White, 0.58f), 0.95f * A), EAlign::Left);

		// Kicker line (e.g. "* QUADRA CARNAGE 4X *")
		if (!KickerStr.IsEmpty())
		{
			D.Text(KickerStr, Cx, Y + 64.f, Font(TEXT("Black"), 9.5f, 1.f, FLinearColor(0, 0, 0, 0.85f * A)), WithA(Lerp(C, Gold, 0.42f), A), EAlign::Center);
		}

		// Huge pop-in announcer headline matching exact spoken callout (e.g. "TRIPLE KILL!", "QUADRA KILL!", "GODLIKE!")
		const float TitleScale = 1.f + 0.30f * (1.f - Ease);
		D.TextScaled(TitleStr, Cx, Y + 98.f, TitleScale, Font(TEXT("Black"), 27.f, 2.2f, FLinearColor(0, 0, 0, 0.82f * A)), WithA(White, A));

		// Bottom play-by-play subtitle (e.g. "[AI] Kachi Seraphina unleashed a QUADRA KILL!")
		if (!SubStr.IsEmpty())
		{
			D.Text(SubStr, Cx, Y + 123.f, Font(TEXT("Bold"), 10.5f, 1.f, FLinearColor(0, 0, 0, 0.88f * A)), WithA(Hex(TEXT("F1F5F9")), A), EAlign::Center);
		}
	}
	else
	{
		// Objective / Match / Team Ownage Broadcast Card (no individual hero portrait)
		D.L = BaseL + 1;
		if (!KickerStr.IsEmpty())
		{
			D.Text(KickerStr, Cx, Y + 13.f, Font(TEXT("Black"), 9.5f, 1.f, FLinearColor(0, 0, 0, 0.85f * A)), WithA(Lerp(C, Gold, 0.42f), A), EAlign::Center);
		}
		const float TitleScale = 1.f + 0.30f * (1.f - Ease);
		D.TextScaled(TitleStr, Cx, Y + 48.f, TitleScale, Font(TEXT("Black"), 26.f, 2.2f, FLinearColor(0, 0, 0, 0.82f * A)), WithA(White, A));
		if (!SubStr.IsEmpty())
		{
			D.Text(SubStr, Cx, Y + 74.f, Font(TEXT("Bold"), 10.5f, 1.f, FLinearColor(0, 0, 0, 0.88f * A)), WithA(Lerp(C, White, 0.65f), A), EAlign::Center);
		}
	}

	D.L = BaseL;
}
