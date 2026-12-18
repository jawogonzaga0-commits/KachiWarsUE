// Kachi Wars HUD — world-space layer: League-style 3D ground skill range & targeting indicators, overhead HP/MP/name bars
// for every registered unit, and the pooled floating combat text.
// Everything is projected once per frame with the cached view-projection matrix and drawn into the batched vertex buffer
// (no widget components, no per-unit widgets).
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWCameraPawn.h"
#include "KWPublicApi.h"
#include "KWFogOfWar.h"
#include "KWDefenseTower.h"
#include "KWMinion.h"
#include "KWTeleportPad.h"
#include "KWGoalZone.h"
#include "EngineUtils.h"

using namespace KWUI;

// ----------------------------------------------------------------------------------------------- LoL skill targeting

namespace
{
	/** Draw a 3D ground-plane circle projected through the live camera (League of Legends range / AoE ring). */
	void DrawGroundRing(FKWDraw& D, const TFunctionRef<bool(const FVector&, FVector2f&)>& ProjFn,
		const FVector& Center, float RadiusCm, float GroundZ,
		const FLinearColor& FillCol, const FLinearColor& StrokeCol, const FLinearColor& GlowCol,
		float Thickness, bool bTicks = false, int32 Segs = 56)
	{
		if (RadiusCm <= 5.f)
		{
			return;
		}
		TArray<FVector2f, TInlineAllocator<72>> Pts;
		Pts.Reserve(Segs);
		bool bAllOk = true;
		for (int32 I = 0; I < Segs; ++I)
		{
			const float Ang = (2.f * PI * I) / Segs;
			const FVector W(Center.X + FMath::Cos(Ang) * RadiusCm, Center.Y + FMath::Sin(Ang) * RadiusCm, GroundZ);
			FVector2f S;
			if (ProjFn(W, S))
			{
				Pts.Add(S);
			}
			else
			{
				bAllOk = false;
			}
		}
		if (Pts.Num() < 8)
		{
			return;
		}
		if (bAllOk && FillCol.A > 0.001f)
		{
			D.Poly(Pts.GetData(), Pts.Num(), FillCol, false);
		}
		if (GlowCol.A > 0.001f)
		{
			D.Stroke(Pts.GetData(), Pts.Num(), bAllOk, GlowCol, Thickness * 2.8f);
		}
		D.Stroke(Pts.GetData(), Pts.Num(), bAllOk, StrokeCol, Thickness);

		if (bTicks)
		{
			for (int32 T = 0; T < 8; ++T)
			{
				const float Ang = T * (PI * 0.25f);
				const float InFrac = (T % 2 == 0) ? 0.90f : 0.945f;
				const FVector P0(Center.X + FMath::Cos(Ang) * RadiusCm * InFrac, Center.Y + FMath::Sin(Ang) * RadiusCm * InFrac, GroundZ);
				const FVector P1(Center.X + FMath::Cos(Ang) * RadiusCm, Center.Y + FMath::Sin(Ang) * RadiusCm, GroundZ);
				FVector2f S0, S1;
				if (ProjFn(P0, S0) && ProjFn(P1, S1))
				{
					D.Line(S0, S1, WithA(StrokeCol, StrokeCol.A * 0.85f), (T % 2 == 0) ? 2.0f : 1.3f);
				}
			}
		}
	}

	/** Ground-plane dashed guide line between two world points. */
	void DrawGroundDashedLine(FKWDraw& D, const TFunctionRef<bool(const FVector&, FVector2f&)>& ProjFn,
		const FVector& A, const FVector& B, float GroundZ, const FLinearColor& Col, float Thick = 1.6f, float DashCm = 65.f)
	{
		const FVector Delta(B.X - A.X, B.Y - A.Y, 0.f);
		const float Dist = Delta.Size();
		if (Dist < 20.f)
		{
			return;
		}
		const FVector Dir = Delta / Dist;
		const float Step = DashCm * 1.9f;
		for (float T = 0.f; T < Dist; T += Step)
		{
			const float T1 = FMath::Min(Dist, T + DashCm);
			FVector2f S0, S1;
			if (ProjFn(FVector(A.X + Dir.X * T, A.Y + Dir.Y * T, GroundZ), S0) &&
				ProjFn(FVector(A.X + Dir.X * T1, A.Y + Dir.Y * T1, GroundZ), S1))
			{
				D.Line(S0, S1, Col, Thick);
			}
		}
	}

	/** Ground-plane 4-way LoL crosshair reticle at an aimed impact point. */
	void DrawGroundCrosshair(FKWDraw& D, const TFunctionRef<bool(const FVector&, FVector2f&)>& ProjFn,
		const FVector& Center, float SizeCm, float GroundZ, const FLinearColor& Col)
	{
		const float Inner = SizeCm * 0.35f;
		const FVector2D Dirs[4] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		for (const FVector2D& Dr : Dirs)
		{
			FVector2f S0, S1;
			if (ProjFn(FVector(Center.X + Dr.X * Inner, Center.Y + Dr.Y * Inner, GroundZ), S0) &&
				ProjFn(FVector(Center.X + Dr.X * SizeCm, Center.Y + Dr.Y * SizeCm, GroundZ), S1))
			{
				D.Line(S0, S1, Col, 2.2f);
			}
		}
		FVector2f SC;
		if (ProjFn(FVector(Center.X, Center.Y, GroundZ), SC))
		{
			D.Disc(SC, 3.8f, White, 10);
			D.Ring(SC, 4.f, 6.2f, Col, 0.f, 2.f * PI, 12);
		}
	}
}

void AKWHUD::PaintSkillTargeting(FKWDraw& D)
{
	if (!bViewValid || IsSpectating())
	{
		return;
	}
	const AKWHeroCharacter* Hero = GetViewHero();
	if (!Hero || Hero->IsDead())
	{
		return;
	}

	const AKWPlayerController* PC = GetKWController();
	auto ProjFn = [this](const FVector& W, FVector2f& Out) { return Project(W, Out); };
	const FVector HeroLoc = Hero->GetActorLocation();
	const float GroundZ = Hero->GetFeetLocation().Z + 7.f;
	const float Pulse = 0.65f + 0.35f * FMath::Sin((float)Now() * 6.5f);

	// Ring the enemy a right-click would attack, so it is clear whether the cursor is on it.
	if (const AKWUnitBase* Hov = PC ? PC->GetHoveredEnemy() : nullptr)
	{
		DrawGroundRing(D, ProjFn, Hov->GetActorLocation() + Hov->GetNetSmoothOffset(), FMath::Max(60.f, Hov->GetUnitRadius() + 18.f), Hov->GetFeetLocation().Z + 8.f,
			WithA(KWUI::Red, 0.12f), WithA(Hex(TEXT("FF5A5F")), 0.95f), WithA(KWUI::Red, 0.25f), 2.4f, false, 40);
	}

	// Optional Turret / Structure range indicators (Options -> Game -> Show Turret range indicators)
	if (GetSettingsData().bShowTurretRange)
	{
		const uint8 MyTeam = Hero->GetTeam();
		const float TurretRangeCm = KW_M(11.f);
		for (const FMapMarker& Mk : MapMarkers)
		{
			if (Mk.Type != 5)
			{
				continue;
			}
			const bool bMarkerBlue = Mk.Color.B > Mk.Color.R;
			const uint8 MarkerTeam = bMarkerBlue ? KWTeam::Blue : KWTeam::Red;
			if (MarkerTeam == MyTeam)
			{
				continue;
			}
			const FVector TLoc(Mk.P.X, Mk.P.Y, GroundZ);
			const float Dist = FVector::Dist2D(HeroLoc, TLoc);
			if (Dist < TurretRangeCm + KW_M(10.f))
			{
				const bool bInDanger = Dist <= TurretRangeCm;
				DrawGroundRing(D, ProjFn, TLoc, TurretRangeCm, GroundZ,
					WithA(bInDanger ? KWUI::Red : Gold, bInDanger ? 0.09f * Pulse : 0.035f),
					WithA(bInDanger ? Hex(TEXT("FF5A5F")) : Gold, bInDanger ? 0.85f : 0.45f),
					WithA(bInDanger ? KWUI::Red : Gold, bInDanger ? 0.22f * Pulse : 0.08f),
					bInDanger ? 2.2f : 1.5f, true, 56);
			}
		}
	}

	const bool bForced = ForcedAimSlot != EKWSkillSlot::MAX;
	const bool bActiveAim = bForced || (PC && PC->IsTargeting());

	// Camera focused on your own hero (hold the centre-hero key, or camera lock): show the basic attack range,
	// unless an attack-move aim is already drawing it.
	if (const AKWCameraPawn* Cam = PC ? PC->GetCameraPawn() : nullptr)
	{
		const bool bFocused = Cam->GetFollowTarget() == Hero && (Cam->IsHoldFollowing() || Cam->IsLocked());
		const bool bAimingBasic = bActiveAim && (bForced ? ForcedAimSlot : PC->GetTargetingSlot()) == EKWSkillSlot::Basic;
		if (bFocused && !bAimingBasic)
		{
			DrawGroundRing(D, ProjFn, HeroLoc, Hero->GetAttackRangeCm(), GroundZ,
				FLinearColor(0.22f, 0.74f, 0.97f, 0.05f),
				FLinearColor(0.55f, 0.90f, 1.f, 0.80f),
				FLinearColor(0.0f, 0.85f, 1.f, 0.16f),
				1.6f, true, 64);
		}
	}
	const bool bHoverPreview = !bActiveAim && HoverSkillSlot != EKWSkillSlot::MAX;
	if (!bActiveAim && !bHoverPreview)
	{
		return;
	}

	const EKWSkillSlot Slot = bForced ? ForcedAimSlot : (bActiveAim ? PC->GetTargetingSlot() : HoverSkillSlot);
	const bool bAttackMove = (Slot == EKWSkillSlot::Basic);

	// Resolve world aim point (real cursor raycast during play; nearest enemy or forward point during -KWUIShow=aim shots)
	FVector RawAim = HeroLoc + Hero->GetActorForwardVector().GetSafeNormal2D() * KW_M(6.5f);
	if (bForced)
	{
		if (const UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this))
		{
			if (AKWUnitBase* E = Ev->FindNearestEnemy(Hero->GetTeam(), HeroLoc, KW_M(18.f), EKWUnitKind::Hero, true))
			{
				RawAim = E->GetActorLocation();
			}
			else if (AKWUnitBase* AnyE = Ev->FindNearestEnemy(Hero->GetTeam(), HeroLoc, KW_M(18.f), EKWUnitKind::Minion, false))
			{
				RawAim = AnyE->GetActorLocation();
			}
		}
	}
	else if (PC)
	{
		PC->GetCursorGround(RawAim);
	}
	RawAim.Z = GroundZ;

	// Helper: highlight visible enemy units caught inside the current hitbox with pulsing crimson/gold ground rings
	// (never reveals hidden enemies inside Fog of War or Stealth Grass!)
	const AKWFogOfWarManager* FowAim = AKWFogOfWarManager::Get(GetWorld());
	auto HighlightEnemy = [&](const AKWUnitBase* U)
	{
		if (!U || U->IsHidden() || (FowAim && !FowAim->IsUnitVisibleToTeam(U, Hero->GetTeam()))) return;
		const float R = FMath::Max(55.f, U->GetUnitRadius() + 26.f);
		const FVector UL = U->GetActorLocation();
		DrawGroundRing(D, ProjFn, UL, R, U->GetFeetLocation().Z + 9.f,
			WithA(KWUI::Red, 0.22f * Pulse), WithA(Hex(TEXT("FF5A5F")), 0.96f), WithA(Gold, 0.35f * Pulse), 2.6f, false, 32);
	};

	const UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this);

	// Helper: crisp compact LoL-style aiming status chip above the bottom HUD console
	auto DrawAimBanner = [&](const FString& KeyStr, const FString& NameStr, const FString& ActionStr)
	{
		if (!bActiveAim)
		{
			return;
		}
		const FString Label = FString::Printf(TEXT("AIMING [%s] %s   \u00B7   %s   \u00B7   RMB / ESC CANCEL"),
			*KeyStr, *NameStr, *ActionStr);
		const FSlateFontInfo F = Font(TEXT("Black"), 8.5f);
		const FVector2f Sz = D.Measure(Label, F);
		const float BW = Sz.X + 34.f, BH = 26.f;
		const float BX = D.Size.X * 0.5f - BW * 0.5f;
		const float BY = D.Size.Y - 266.f;
		D.L = 4;
		D.Chamfer(BX, BY, BW, BH, 8.f, 8.f, 8.f, 8.f, Hex(TEXT("071A29"), 0.88f));
		D.ChamferStroke(BX, BY, BW, BH, 8.f, 8.f, 8.f, 8.f, WithA(Cyan, 0.85f), 1.3f);
		D.L = 5;
		D.TextV(Label, BX + BW * 0.5f, BY + BH * 0.5f, F, White, EAlign::Center);
		D.L = 0;
	};

	// -------------------------------------------------------------------------
	// 1. ATTACK-MOVE / BASIC ATTACK RANGE (A key)
	// -------------------------------------------------------------------------
	if (bAttackMove)
	{
		const float AtkRange = Hero->GetAttackRangeCm();
		DrawGroundRing(D, ProjFn, HeroLoc, AtkRange, GroundZ,
			FLinearColor(0.22f, 0.74f, 0.97f, 0.07f),
			FLinearColor(0.55f, 0.90f, 1.f, 0.90f),
			FLinearColor(0.0f, 0.85f, 1.f, 0.20f),
			2.0f, true, 64);

		if (bActiveAim)
		{
			DrawGroundCrosshair(D, ProjFn, RawAim, 70.f, GroundZ, Hex(TEXT("FF5A5F")));
			if (Ev)
			{
				const AKWUnitBase* NearE = Ev->FindNearestEnemy(Hero->GetTeam(), RawAim, KW_M(4.5f), EKWUnitKind::Hero, true);
				if (!NearE)
				{
					NearE = Ev->FindNearestEnemy(Hero->GetTeam(), HeroLoc, AtkRange + Hero->GetUnitRadius() + 140.f, EKWUnitKind::Hero, true);
				}
				if (!NearE)
				{
					NearE = Ev->FindNearestEnemy(Hero->GetTeam(), RawAim, KW_M(4.5f), EKWUnitKind::Structure, false);
				}
				if (NearE)
				{
					HighlightEnemy(NearE);
				}
			}
			DrawAimBanner(TEXT("A"), TEXT("ATTACK-MOVE"), TEXT("RELEASE A / LMB ATTACK"));
		}
		return;
	}

	// -------------------------------------------------------------------------
	// 2. FLASH STEP (Space) / BLINK CHARM — Range Ring + Clamped Blink Reticle
	// -------------------------------------------------------------------------
	if (Slot == EKWSkillSlot::FlashStep)
	{
		const bool bBlinkItem = PC && PC->GetTargetingItemSlot() != INDEX_NONE;
		const float MaxBlink = bBlinkItem ? KW_M(14.f) : KW_M(6.2f);
		const FLinearColor Col = bBlinkItem ? Hex(TEXT("7EF4FF")) : Cyan;
		DrawGroundRing(D, ProjFn, HeroLoc, MaxBlink, GroundZ,
			WithA(Col, bHoverPreview ? 0.05f : 0.07f),
			WithA(Col, bHoverPreview ? 0.65f : 0.90f),
			WithA(Col, bHoverPreview ? 0.12f : 0.22f),
			2.0f, true, 60);

		if (bActiveAim)
		{
			FVector Delta(RawAim.X - HeroLoc.X, RawAim.Y - HeroLoc.Y, 0.f);
			const float RawDist = Delta.Size();
			const FVector Dir = RawDist > 10.f ? Delta / RawDist : Hero->GetActorForwardVector().GetSafeNormal2D();
			const float ClampedDist = RawDist > 10.f ? FMath::Min(RawDist, MaxBlink) : MaxBlink;
			const FVector Dest = HeroLoc + Dir * ClampedDist;

			DrawGroundDashedLine(D, ProjFn, HeroLoc, Dest, GroundZ, WithA(Col, 0.72f), 1.8f, 55.f);
			if (RawDist > MaxBlink + 30.f)
			{
				DrawGroundDashedLine(D, ProjFn, Dest, RawAim, GroundZ, FLinearColor(0.85f, 0.92f, 1.f, 0.28f), 1.2f, 45.f);
			}
			DrawGroundRing(D, ProjFn, Dest, 78.f, GroundZ,
				WithA(Col, 0.20f), White, WithA(Col, 0.34f * Pulse), 2.4f, false, 36);
			DrawGroundCrosshair(D, ProjFn, Dest, 58.f, GroundZ, Col);
			DrawAimBanner(bBlinkItem ? FString::FromInt(PC->GetTargetingItemSlot() + 1) : FKWUserSettingsData::KeyShortLabel(GetSettingsData().FlashKey),
				bBlinkItem ? TEXT("SSD BLINK") : TEXT("FLASH STEP"), TEXT("LMB BLINK"));
		}
		return;
	}

	// -------------------------------------------------------------------------
	// 3. CLASS SKILLS (Q / W / E / D / R / F)
	// -------------------------------------------------------------------------
	const FKWSkillDef Def = Hero->GetSkillDef(Slot);
	if (Def.Id.IsNone())
	{
		return;
	}
	const FLinearColor Accent = Def.VfxColor;
	const FLinearColor RangeCyan = Hex(TEXT("38BDF8"));
	const float RangeCm = KW_M(Def.Range);
	const float RadiusCm = KW_M(FMath::Max(1.5f, Def.Radius));
	const float DashCm = KW_M(Def.DashDist);

	// Hover-only preview on bottom HUD console: clean LoL outer range ring around the hero
	if (bHoverPreview)
	{
		const float PreviewR = (Def.Shape == EKWSkillShape::SelfCircle || RangeCm <= 1.f)
			? RadiusCm
			: (Def.Shape == EKWSkillShape::DashCorridor && DashCm > 1.f ? DashCm : RangeCm);
		DrawGroundRing(D, ProjFn, HeroLoc, PreviewR, GroundZ,
			WithA(RangeCyan, 0.055f), WithA(RangeCyan, 0.72f), WithA(Accent, 0.14f), 1.8f, true, 64);
		return;
	}

	switch (Def.Shape)
	{
	case EKWSkillShape::DashCorridor:
	{
		// League of Legends Linear Skillshot Arrow + End-Impact Circle
		// (Clean convex 5-point skillshot lane — sleek LoL proportions, no concave flare artifacts)
		const float LenCm = DashCm > 10.f ? DashCm : FMath::Max(RangeCm, KW_M(5.f));
		const float HitHalfW = RadiusCm * 0.78f;
		const float LaneHalfW = FMath::Clamp(HitHalfW * 0.44f, 88.f, LenCm * 0.26f);

		// Subtle outer dash-range reference circle
		DrawGroundRing(D, ProjFn, HeroLoc, LenCm, GroundZ,
			FLinearColor(0, 0, 0, 0), WithA(RangeCyan, 0.42f), FLinearColor(0, 0, 0, 0), 1.4f, true, 56);

		FVector Dir(RawAim.X - HeroLoc.X, RawAim.Y - HeroLoc.Y, 0.f);
		Dir = Dir.SizeSquared() > 25.f ? Dir.GetSafeNormal() : Hero->GetActorForwardVector().GetSafeNormal2D();
		const bool bBack = Def.MoveMode == EKWSkillMove::DashBack;
		const bool bHits = Def.BaseDamage > 0.f;
		if (bBack)
		{
			Dir = -Dir; // the arrow shows where the hero goes
		}
		const FVector Right(-Dir.Y, Dir.X, 0.f);
		const FVector StartP = HeroLoc + Dir * 32.f;
		const FVector End = HeroLoc + Dir * LenCm;

		// End-impact AoE circle (drawn first so the crisp arrow sits cleanly on top)
		DrawGroundRing(D, ProjFn, bBack && bHits ? HeroLoc : End, bHits ? RadiusCm : 70.f, GroundZ,
			WithA(Accent, 0.09f), WithA(Accent, 0.72f), WithA(Accent, 0.18f), 1.8f, false, 48);

		// Sleek convex 5-vertex LoL arrow: [BackL, ShoulderL, Tip, ShoulderR, BackR]
		const float TipLen = FMath::Clamp(LaneHalfW * 1.15f, 90.f, LenCm * 0.34f);
		const FVector ShoulderC = End - Dir * TipLen;
		const FVector PolyW[5] = {
			StartP - Right * LaneHalfW,
			ShoulderC - Right * LaneHalfW,
			End,
			ShoulderC + Right * LaneHalfW,
			StartP + Right * LaneHalfW
		};
		FVector2f PolyS[5];
		bool bArrowOk = true;
		for (int32 I = 0; I < 5; ++I)
		{
			bArrowOk &= ProjFn(FVector(PolyW[I].X, PolyW[I].Y, GroundZ), PolyS[I]);
		}
		if (bArrowOk)
		{
			// Soft translucent lane body + brighter tip triangle
			D.Poly(PolyS, 5, WithA(RangeCyan, 0.22f), false);
			const FVector2f TipTri[3] = { PolyS[1], PolyS[2], PolyS[3] };
			D.Poly(TipTri, 3, WithA(Lerp(RangeCyan, White, 0.45f), 0.24f), false);

			// Soft outer glow + crisp LoL bright icy-white outline
			D.Stroke(PolyS, 5, true, WithA(RangeCyan, 0.38f), 6.5f);
			D.Stroke(PolyS, 5, true, WithA(Lerp(RangeCyan, White, 0.72f), 0.96f), 2.3f);

			// Highlighted tip V-chevron edges
			D.Line(PolyS[1], PolyS[2], White, 2.8f);
			D.Line(PolyS[2], PolyS[3], White, 2.8f);
		}

		// Centerline dashed guide + 3 animated scrolling LoL directional chevrons (>>>)
		DrawGroundDashedLine(D, ProjFn, StartP, End - Dir * (TipLen * 0.6f), GroundZ, WithA(White, 0.30f), 1.2f, 44.f);
		const float Phase = FMath::Fmod((float)Now() * 2.0f, 1.f);
		const float ShaftTravel = FMath::Max(60.f, LenCm - TipLen - 55.f);
		for (int32 C = 0; C < 3; ++C)
		{
			const float Frac = FMath::Fmod((C / 3.f) + Phase * (1.f / 3.f), 1.f);
			const float Dist = 70.f + Frac * ShaftTravel;
			const float ChevW = LaneHalfW * 0.56f;
			const float ChevBack = LaneHalfW * 0.46f;
			FVector2f SL, STip, SR;
			const FVector BaseP = HeroLoc + Dir * Dist;
			if (ProjFn(FVector(BaseP.X - Dir.X * ChevBack - Right.X * ChevW, BaseP.Y - Dir.Y * ChevBack - Right.Y * ChevW, GroundZ), SL) &&
				ProjFn(FVector(BaseP.X, BaseP.Y, GroundZ), STip) &&
				ProjFn(FVector(BaseP.X - Dir.X * ChevBack + Right.X * ChevW, BaseP.Y - Dir.Y * ChevBack + Right.Y * ChevW, GroundZ), SR))
			{
				const float Alpha = FMath::Sin(Frac * PI) * 0.88f;
				const FVector2f ChPts[3] = { SL, STip, SR };
				D.Stroke(ChPts, 3, false, WithA(White, Alpha), 2.4f);
			}
		}

		// Crisp landing reticle dot at dash tip
		DrawGroundCrosshair(D, ProjFn, End, 52.f, GroundZ, Lerp(Accent, White, 0.4f));

		// Enemy hit preview matching KWAbilities.cpp:468-469
		if (Ev && bHits)
		{
			for (const TObjectPtr<AKWUnitBase>& UP : Ev->GetUnits())
			{
				const AKWUnitBase* U = UP.Get();
				if (!U || !U->IsTargetable() || U->GetTeam() == Hero->GetTeam()) continue;
				const FVector Rel = (U->GetActorLocation() - HeroLoc) * FVector(1, 1, 0);
				const float T = FVector::DotProduct(Rel, Dir);
				const float Perp = (Rel - Dir * T).Size();
				const bool bInCorridor = !bBack && T >= -KW_M(0.8f) && T <= LenCm + KW_M(3.2f) && Perp <= HitHalfW + U->GetUnitRadius();
				const bool bAtEnd = FVector::Dist2D(U->GetActorLocation(), bBack ? HeroLoc : End) <= RadiusCm + U->GetUnitRadius();
				if (bInCorridor || bAtEnd)
				{
					HighlightEnemy(U);
				}
			}
		}
		break;
	}

	case EKWSkillShape::LineShot:
	{
		// straight lane of the real length and width; everything inside is hit
		const float HalfW = KW_M(Def.Radius);
		DrawGroundRing(D, ProjFn, HeroLoc, RangeCm, GroundZ, FLinearColor(0, 0, 0, 0), WithA(RangeCyan, 0.42f), FLinearColor(0, 0, 0, 0), 1.4f, true, 56);
		FVector Dir(RawAim.X - HeroLoc.X, RawAim.Y - HeroLoc.Y, 0.f);
		Dir = Dir.SizeSquared() > 25.f ? Dir.GetSafeNormal() : Hero->GetActorForwardVector().GetSafeNormal2D();
		const FVector Side(-Dir.Y * HalfW, Dir.X * HalfW, 0.f);
		const FVector End = HeroLoc + Dir * RangeCm;
		const FVector LaneW[4] = { HeroLoc - Side, End - Side, End + Side, HeroLoc + Side };
		FVector2f LaneS[4];
		bool bLaneOk = true;
		for (int32 I = 0; I < 4; ++I)
		{
			bLaneOk &= ProjFn(FVector(LaneW[I].X, LaneW[I].Y, GroundZ), LaneS[I]);
		}
		if (bLaneOk)
		{
			D.Poly(LaneS, 4, WithA(Accent, 0.18f), false);
			D.Stroke(LaneS, 4, true, WithA(Accent, 0.35f), 6.f);
			D.Stroke(LaneS, 4, true, WithA(Lerp(Accent, White, 0.6f), 0.95f), 2.2f);
		}
		DrawGroundDashedLine(D, ProjFn, HeroLoc, End, GroundZ, WithA(White, 0.35f), 1.2f, 60.f);
		if (Ev)
		{
			for (const TObjectPtr<AKWUnitBase>& UP : Ev->GetUnits())
			{
				const AKWUnitBase* U = UP.Get();
				if (!U || !U->IsTargetable() || U->GetTeam() == Hero->GetTeam()) continue;
				const FVector Rel = (U->GetActorLocation() - HeroLoc) * FVector(1, 1, 0);
				const float T = FVector::DotProduct(Rel, Dir);
				if (T >= 0.f && T <= RangeCm + U->GetUnitRadius() && (Rel - Dir * T).Size() <= HalfW + U->GetUnitRadius())
				{
					HighlightEnemy(U);
				}
			}
		}
		break;
	}

	case EKWSkillShape::GroundCircle:
	case EKWSkillShape::SkyStrike:
	{
		// League of Legends Cast-Range Ring + Clamped AoE Target Circle
		const float CastRange = FMath::Max(RangeCm, KW_M(3.f));
		DrawGroundRing(D, ProjFn, HeroLoc, CastRange, GroundZ,
			WithA(RangeCyan, 0.055f),
			WithA(RangeCyan, 0.86f),
			WithA(RangeCyan, 0.18f),
			2.0f, true, 64);

		FVector Delta(RawAim.X - HeroLoc.X, RawAim.Y - HeroLoc.Y, 0.f);
		const float RawDist = Delta.Size();
		const bool bClamped = RawDist > CastRange;
		const FVector TargetPos = bClamped ? (HeroLoc + (Delta / RawDist) * CastRange) : RawAim;

		DrawGroundDashedLine(D, ProjFn, HeroLoc, TargetPos, GroundZ, WithA(RangeCyan, 0.45f), 1.4f, 65.f);
		if (bClamped)
		{
			DrawGroundDashedLine(D, ProjFn, TargetPos, RawAim, GroundZ, FLinearColor(1.f, 0.78f, 0.3f, 0.35f), 1.2f, 45.f);
		}

		// Inner AoE circle at cursor (clamped to cast range)
		DrawGroundRing(D, ProjFn, TargetPos, RadiusCm, GroundZ,
			WithA(Accent, 0.16f),
			WithA(Lerp(Accent, White, 0.35f), 0.96f),
			WithA(Accent, 0.30f * Pulse),
			2.5f, true, 52);

		if (Def.Shape == EKWSkillShape::SkyStrike)
		{
			// Secondary pulsing impact ring for SkyStrike (Meteor Strike / Orbital Beam)
			const float InnerR = RadiusCm * (0.28f + 0.48f * (1.f - FMath::Fmod((float)Now() * 1.4f, 1.f)));
			DrawGroundRing(D, ProjFn, TargetPos, InnerR, GroundZ,
				FLinearColor(0, 0, 0, 0), WithA(Gold, 0.80f), FLinearColor(0, 0, 0, 0), 1.8f, false, 36);
		}
		DrawGroundCrosshair(D, ProjFn, TargetPos, FMath::Clamp(RadiusCm * 0.22f, 45.f, 110.f), GroundZ, White);

		// Enemy hit preview matching ExecuteCircle radius
		if (Ev)
		{
			for (const TObjectPtr<AKWUnitBase>& UP : Ev->GetUnits())
			{
				const AKWUnitBase* U = UP.Get();
				if (!U || !U->IsTargetable() || U->GetTeam() == Hero->GetTeam()) continue;
				if (FVector::Dist2D(U->GetActorLocation(), TargetPos) <= RadiusCm + U->GetUnitRadius())
				{
					HighlightEnemy(U);
				}
			}
		}
		break;
	}

	case EKWSkillShape::SelfCircle:
	default:
	{
		// League of Legends Self-Centered AoE / Nova Ring
		DrawGroundRing(D, ProjFn, HeroLoc, RadiusCm, GroundZ,
			WithA(Accent, 0.13f * Pulse),
			WithA(Lerp(Accent, White, 0.3f), 0.95f),
			WithA(Accent, 0.28f * Pulse),
			2.4f, true, 56);

		if (Ev)
		{
			for (const TObjectPtr<AKWUnitBase>& UP : Ev->GetUnits())
			{
				const AKWUnitBase* U = UP.Get();
				if (!U || !U->IsTargetable() || U->GetTeam() == Hero->GetTeam()) continue;
				if (FVector::Dist2D(U->GetActorLocation(), HeroLoc) <= RadiusCm + U->GetUnitRadius())
				{
					HighlightEnemy(U);
				}
			}
		}
		break;
	}
	}

	// Crisp compact LoL-style aiming status chip above the bottom HUD console
	if (bActiveAim)
	{
		const FString KeyStr = (Slot == EKWSkillSlot::Q ? TEXT("Q") : Slot == EKWSkillSlot::W ? TEXT("W")
			: Slot == EKWSkillSlot::E ? TEXT("E") : Slot == EKWSkillSlot::D ? TEXT("D")
			: Slot == EKWSkillSlot::R ? TEXT("R") : TEXT("F"));
		DrawAimBanner(KeyStr, Def.DisplayName.ToString().ToUpper(), TEXT("RELEASE / LMB CAST"));
	}
}

void AKWHUD::PaintWorld(FKWDraw& D)
{
	UniteScorePromptRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	UKWEventsSubsystem* Ev = UKWEventsSubsystem::Get(this);
	if (!Ev || !bViewValid)
	{
		return;
	}
	const AKWGameState* GS = GetKWGameState();
	const bool bUniteMode = GS && GS->IsUniteMode();
	const AKWHeroCharacter* ViewHero = GetViewHero();
	const AKWPlayerController* PC = GetKWController();
	const AKWUnitBase* Selected = PC ? PC->GetSelectedUnit() : nullptr;
	const float Margin = 80.f;
	HeroPlates.Reset();
	const FSlateFontInfo NameFont = Font(TEXT("Bold"), 9.f, 1.f);
	const FSlateFontInfo LvlFont = Font(TEXT("Black"), 8.f);
	const FSlateFontInfo ChipFont = Font(TEXT("BoldCondensed"), 7.5f);
	const FSlateFontInfo CoreFont = Font(TEXT("BoldCondensed"), 9.f, 1.f);

	// ---- 3D World Overhead Holographic Teleport Pad Labels (drawn beneath hero plates so combat plates stay uncluttered;
	// skipped on Tropical Unite where Base Jump Pads render their own dedicated JUMP PAD indicator) ----
	if (GetWorld() && !bUniteMode)
	{
		const AKWFogOfWarManager* FowPads = AKWFogOfWarManager::Get(GetWorld());
		const bool bSpecPads = IsSpectating();
		const uint8 ViewerTeamPads = GetViewerTeam();
		const float PadPulse = 0.5f + 0.5f * FMath::Sin((float)Now() * 4.5f);
		const FSlateFontInfo PadTitleFont = Font(TEXT("BoldCondensed"), 8.2f, 1.f);
		const FSlateFontInfo PadStatusFont = Font(TEXT("Black"), 7.2f);
		const FLinearColor AmberCol = Hex(TEXT("F59E0B"));

		for (TActorIterator<AKWTeleportPad> It(GetWorld()); It; ++It)
		{
			const AKWTeleportPad* Pad = *It;
			if (!Pad || Pad->IsPendingKillPending())
			{
				continue;
			}
			const bool bAlliedPad = bSpecPads || (Pad->GetTeam() == ViewerTeamPads);
			if (!bAlliedPad && FowPads && !FowPads->IsWorldPointVisible(ViewerTeamPads, Pad->GetActorLocation()))
			{
				continue;
			}
			FVector2f SPad;
			if (!Project(Pad->GetActorLocation() + FVector(0.f, 0.f, 290.f), SPad)
				|| SPad.X < -Margin || SPad.X > D.Size.X + Margin
				|| SPad.Y < -Margin || SPad.Y > D.Size.Y + Margin)
			{
				continue;
			}

			const FLinearColor PadTeamCol = (Pad->GetTeam() == KWTeam::Red) ? Hex(TEXT("FF3B30")) : Hex(TEXT("00E5FF"));
			const float LocalCd = (!bSpecPads && bAlliedPad && ViewHero) ? ViewHero->GetTeleportCooldownRemaining() : 0.f;
			const bool bOnCd = (!bSpecPads && bAlliedPad && LocalCd > 0.05f);
			const float ChargeFrac = bOnCd
				? FMath::Clamp(1.f - (LocalCd / AKWTeleportPad::PadCooldownRef), 0.f, 1.f)
				: 1.f;
			const bool bNearHero = (!bSpecPads && bAlliedPad && !bOnCd && ViewHero && !ViewHero->IsDead()
				&& FVector::Dist2D(ViewHero->GetActorLocation(), Pad->GetActorLocation()) <= 850.f);
			const float WarpAlpha = Pad->GetWarpFlashAlpha();

			const FString DestName = Pad->GetDestinationLabel().IsEmpty()
				? (Pad->IsBasePad() ? TEXT("MID") : TEXT("BASE"))
				: Pad->GetDestinationLabel();

			FString TitleStr;
			FString StatusStr;
			if (!bAlliedPad)
			{
				TitleStr = TEXT("ENEMY TELEPORT");
			}
			else if (bSpecPads)
			{
				TitleStr = FString::Printf(TEXT("%s TELEPORT -> %s"),
					Pad->GetTeam() == KWTeam::Red ? TEXT("RED") : TEXT("BLUE"), *DestName);
				StatusStr = TEXT("READY");
			}
			else
			{
				TitleStr = FString::Printf(TEXT("TELEPORT -> %s"), *DestName);
				if (bOnCd)
				{
					StatusStr = FString::Printf(TEXT("CD %ds"), FMath::Max(1, FMath::CeilToInt(LocalCd)));
				}
				else if (bNearHero)
				{
					StatusStr = TEXT("STEP TO WARP");
				}
				else
				{
					StatusStr = TEXT("READY");
				}
			}

			const FLinearColor BorderCol = bOnCd
				? AmberCol
				: (WarpAlpha > 0.05f ? Lerp(PadTeamCol, White, WarpAlpha * 0.7f) : PadTeamCol);
			const FLinearColor StatusBgCol = bOnCd
				? WithA(AmberCol, 0.92f)
				: (bNearHero ? Hex(TEXT("10B981"), 0.96f) : WithA(PadTeamCol, 0.92f));

			const FVector2f TitleSz = D.Measure(TitleStr, PadTitleFont);
			const FVector2f StatusSz = StatusStr.IsEmpty() ? FVector2f::ZeroVector : D.Measure(StatusStr, PadStatusFont);
			const float BadgeW = StatusStr.IsEmpty() ? 0.f : (StatusSz.X + 12.f);
			const float GapW = StatusStr.IsEmpty() ? 0.f : 8.f;
			const float BoxW = TitleSz.X + BadgeW + GapW + 24.f;
			const float BoxH = bOnCd ? 27.f : 23.f;
			const float BX = SPad.X - BoxW * 0.5f;
			const float BY = SPad.Y - BoxH - 14.f;

			// Subtle holographic vertical tether down to the orbital rings
			D.Line(FVector2f(SPad.X, BY + BoxH), FVector2f(SPad.X, SPad.Y), WithA(BorderCol, 0.55f), 1.4f);
			D.Diamond(SPad, 3.2f, WithA(BorderCol, 0.85f));

			// Cyber-glass chamfered label housing + team left accent bar
			D.Chamfer(BX, BY, BoxW, BoxH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("05111D"), bAlliedPad ? 0.86f : 0.72f));
			D.ChamferStroke(BX, BY, BoxW, BoxH, 6.f, 2.f, 6.f, 2.f,
				WithA(BorderCol, bOnCd ? 0.85f : (0.72f + 0.26f * PadPulse)),
				WarpAlpha > 0.05f ? 2.2f : 1.35f);
			D.Rect(BX + 2.f, BY + 4.f, 3.2f, BoxH - 8.f, BorderCol);

			const float ContentMidY = BY + (bOnCd ? 11.5f : BoxH * 0.5f);
			float BadgeX = 0.f;
			if (!StatusStr.IsEmpty())
			{
				BadgeX = BX + BoxW - BadgeW - 7.f;
				D.Chamfer(BadgeX, ContentMidY - 7.5f, BadgeW, 15.f, 3.5f, 1.5f, 3.5f, 1.5f, StatusBgCol);
			}

			// Sleek amber recharge progress bar along bottom edge when on cooldown
			if (bOnCd)
			{
				const float BarX = BX + 9.f;
				const float BarW = BoxW - 16.f;
				const float BarY = BY + BoxH - 4.5f;
				D.Rect(BarX, BarY, BarW, 2.5f, Hex(TEXT("0F172A"), 0.95f));
				D.RectGradH(BarX, BarY, BarW * ChargeFrac, 2.5f, AmberCol, Hex(TEXT("FDE68A")));
			}

			++D.L;
			D.TextV(TitleStr, BX + 10.f, ContentMidY, PadTitleFont,
				bAlliedPad ? (bOnCd ? Hex(TEXT("FDE68A")) : White) : Hex(TEXT("CBD5E1")), EAlign::Left);
			if (!StatusStr.IsEmpty())
			{
				D.TextV(StatusStr, BadgeX + BadgeW * 0.5f, ContentMidY, PadStatusFont, Ink, EAlign::Center);
			}
			--D.L;
		}
	}

	// ---- Pokémon UNITE: 3D World Overhead Goal Zone Badges & Point-Limit Progress Bars ----
	if (bUniteMode && GetWorld())
	{
		const float GoalPulse = 0.55f + 0.45f * FMath::Sin((float)Now() * 5.6f);
		const FSlateFontInfo GoalTitleFont = Font(TEXT("Black"), 8.2f, 1.f);
		const FSlateFontInfo GoalSubFont = Font(TEXT("BoldCondensed"), 7.4f);
		for (TActorIterator<AKWGoalZone> It(GetWorld()); It; ++It)
		{
			const AKWGoalZone* Goal = *It;
			if (!Goal || Goal->IsPendingKillPending())
			{
				continue;
			}
			FVector2f SGoal;
			if (!Project(Goal->GetActorLocation() + FVector(0.f, 0.f, 265.f), SGoal)
				|| SGoal.X < -120.f || SGoal.X > D.Size.X + 120.f
				|| SGoal.Y < -100.f || SGoal.Y > D.Size.Y + 100.f)
			{
				continue;
			}

			const bool bBroken = Goal->IsBroken();
			const bool bUnlimited = Goal->IsUnlimited();
			const bool bWeakened = !bBroken && Goal->IsWeakenedNow();
			const float ScoreFlash = Goal->GetScoreFlashAlpha();
			const FLinearColor TeamCol = (Goal->GetTeam() == KWTeam::Blue) ? Hex(TEXT("38BDF8")) : Hex(TEXT("FF4D52"));
			const FString LaneUpper = Goal->GetLaneId().ToString().ToUpper();
			const FString ZoneTag = bUnlimited ? TEXT("BASE GOAL") : FString::Printf(TEXT("%s T%d"), *LaneUpper, Goal->GetGoalTier());

			FString BadgeLabel;
			FLinearColor AccentCol = TeamCol;
			FLinearColor TextCol = White;
			if (bBroken)
			{
				BadgeLabel = FString::Printf(TEXT("%s  \u00B7  BROKEN"), *ZoneTag);
				AccentCol = Hex(TEXT("475569"));
				TextCol = Hex(TEXT("94A3B8"));
			}
			else if (bWeakened)
			{
				BadgeLabel = FString::Printf(TEXT("%s  \u00B7  WEAKENED (%ds) \u00B7 FAST SCORE!"), *ZoneTag, FMath::Max(1, FMath::CeilToInt(Goal->GetWeakenedRemaining())));
				AccentCol = Lerp(Gold, Hex(TEXT("FFF3B0")), GoalPulse);
				TextCol = Hex(TEXT("FFE27A"));
			}
			else if (bUnlimited)
			{
				BadgeLabel = FString::Printf(TEXT("%s  \u00B7  \u221E"), *ZoneTag);
				AccentCol = ScoreFlash > 0.05f ? Lerp(TeamCol, Gold, ScoreFlash) : TeamCol;
			}
			else
			{
				BadgeLabel = FString::Printf(TEXT("%s  \u00B7  %d PTS"), *ZoneTag, Goal->GetRemainingPoints());
				AccentCol = ScoreFlash > 0.05f ? Lerp(TeamCol, Gold, ScoreFlash) : TeamCol;
			}

			const FVector2f LblSz = D.Measure(BadgeLabel, GoalTitleFont);
			const float BoxW = FMath::Max(124.f, LblSz.X + 26.f);
			const float BoxH = bBroken ? 22.f : 31.f;
			const float BX = SGoal.X - BoxW * 0.5f;
			const float BY = SGoal.Y - BoxH - 12.f;

			// Vertical tether down to goal center sigil
			D.Line(FVector2f(SGoal.X, BY + BoxH), FVector2f(SGoal.X, SGoal.Y), WithA(AccentCol, bBroken ? 0.30f : 0.62f), 1.4f);
			D.Diamond(SGoal, 3.2f, WithA(AccentCol, bBroken ? 0.40f : 0.90f));

			// Cyber-glass overhead pill
			if (bWeakened)
			{
				D.Chamfer(BX - 2.f, BY - 2.f, BoxW + 4.f, BoxH + 4.f, 7.f, 3.f, 7.f, 3.f, WithA(Gold, 0.24f * GoalPulse));
			}
			D.Chamfer(BX, BY, BoxW, BoxH, 6.f, 2.f, 6.f, 2.f,
				bBroken ? Hex(TEXT("0B131E"), 0.72f) : (bWeakened ? Hex(TEXT("332204"), 0.92f) : Hex(TEXT("061524"), 0.88f)));
			D.ChamferStroke(BX, BY, BoxW, BoxH, 6.f, 2.f, 6.f, 2.f,
				WithA(AccentCol, bBroken ? 0.50f : (bWeakened ? 0.98f : 0.88f)),
				(bWeakened || ScoreFlash > 0.05f) ? 1.9f : 1.3f);
			D.Rect(BX + 2.f, BY + 4.f, 3.2f, BoxH - 8.f, bBroken ? Hex(TEXT("475569")) : TeamCol);

			// Live point-limit progress bar inside bottom of pill
			if (!bBroken)
			{
				const float BarX = BX + 10.f;
				const float BarW = BoxW - 18.f;
				const float BarY = BY + BoxH - 8.5f;
				const float BarH = 4.5f;
				const float Ratio = bUnlimited ? 1.f : FMath::Clamp(Goal->GetRemainingRatio(), 0.f, 1.f);
				const FLinearColor FillA = bWeakened ? Hex(TEXT("B45309")) : (Goal->GetTeam() == KWTeam::Blue ? Hex(TEXT("1D4ED8")) : Hex(TEXT("B91C1C")));
				const FLinearColor FillB = bWeakened ? Hex(TEXT("FDE047")) : (Goal->GetTeam() == KWTeam::Blue ? Hex(TEXT("38BDF8")) : Hex(TEXT("FF6B70")));
				D.Rect(BarX, BarY, BarW, BarH, Hex(TEXT("030A12"), 0.95f));
				D.RectGradH(BarX, BarY, BarW * Ratio, BarH, FillA, FillB);
				if (!bUnlimited && Goal->GetMaxPoints() >= 40)
				{
					const int32 Segs = FMath::Clamp(Goal->GetMaxPoints() / 20, 2, 6);
					for (int32 S = 1; S < Segs; ++S)
					{
						D.Rect(BarX + BarW * ((float)S / (float)Segs), BarY, 1.f, BarH, FLinearColor(0.f, 0.f, 0.f, 0.55f));
					}
				}
			}

			++D.L;
			D.TextV(BadgeLabel, BX + BoxW * 0.5f + 2.f, bBroken ? (BY + BoxH * 0.5f) : (BY + 11.f), GoalTitleFont, TextCol, EAlign::Center);
			--D.L;
		}
	}

	for (const TObjectPtr<AKWUnitBase>& UnitPtr : Ev->GetUnits())
	{
		const AKWUnitBase* U = UnitPtr.Get();
		if (!U || !U->IsTargetable() || U->IsHidden())
		{
			continue;
		}
		FVector2f S;
		if (!Project(U->GetPopupLocation(), S) || S.X < -Margin || S.X > D.Size.X + Margin || S.Y < -Margin || S.Y > D.Size.Y + Margin)
		{
			continue;
		}
		const bool bSpec = IsSpectating();
		const bool bFriendly = IsFriendly(U);
		const float HpPct = FMath::Clamp(U->GetHealthPct(), 0.f, 1.f);
		const float MaxHp = FMath::Max(1.f, U->GetMaxHealth());
		const float ShieldPct = FMath::Clamp(U->GetShield() / MaxHp, 0.f, 1.f);
		const FLinearColor HpA = bSpec ? (U->GetTeam() == KWTeam::Red ? Hex(TEXT("B91C1C")) : Hex(TEXT("1D4ED8"))) : (bFriendly ? Hex(TEXT("16A34A")) : Hex(TEXT("B91C1C")));
		const FLinearColor HpB = bSpec ? (U->GetTeam() == KWTeam::Red ? Hex(TEXT("EF4444")) : Hex(TEXT("38BDF8"))) : (bFriendly ? HpGreen : Hex(TEXT("EF4444")));
		const FLinearColor TeamC = U->GetTeam() == KWTeam::Red ? Red : (U->GetTeam() == KWTeam::Blue ? Blue : Gold);

		switch (U->GetKind())
		{
		case EKWUnitKind::Hero:
		{
			// drawn after every other bar, decluttered (see below)
			HeroPlates.Add({ static_cast<const AKWHeroCharacter*>(U), S, S });
			break;
		}
		case EKWUnitKind::Minion:
		{
			const AKWMinion* Minion = Cast<AKWMinion>(U);
			const float MScale = Minion ? Minion->GetMinionScale() : 1.f;
			const int32 EmpowerTier = Minion ? Minion->GetTowerEmpowerTier() : 0;
			const bool bFlag = Minion && Minion->IsFlagbearer();
			const bool bSiege = Minion && Minion->IsSiegeCreep();
			const bool bSuperOrMega = Minion && (Minion->GetCreepTier() != EKWCreepTier::Normal || EmpowerTier > 0);
			const bool bMega = Minion && (Minion->GetCreepTier() == EKWCreepTier::Mega || EmpowerTier >= 2);
			const float BaseW = bSiege ? 62.f : (bFlag ? 54.f : 46.f);
			const float W = BaseW * FMath::Lerp(1.f, MScale, 0.55f);
			const float Hh = (bSiege || bSuperOrMega) ? 6.5f : (bFlag ? 6.f : 5.f);
			const float X = S.X - W * 0.5f, Y = S.Y - 4.f;
			const FLinearColor BorderCol = bMega ? Hex(TEXT("FFD700"))
				: (bFlag ? Hex(TEXT("FACC15"))
				: (bSiege ? Hex(TEXT("F59E0B"))
				: (bSuperOrMega ? WithA(Gold, 0.90f) : FLinearColor(0.f, 0.f, 0.f, 0.75f))));
			D.Rect(X - 1.f, Y - 1.f, W + 2.f, Hh + 2.f, BorderCol);
			D.Rect(X, Y, W, Hh, FLinearColor(0.03f, 0.04f, 0.06f, 0.85f));
			D.RectGradH(X, Y, W * HpPct, Hh, HpA, HpB);
			D.Rect(X - 1.f, Y - 1.f, 2.f, Hh + 2.f, TeamC);
			if (bFlag)
			{
				// Crisp gold banner diamond above Flagbearer health bar so players spot the regen-aura & AoE-gold target immediately.
				D.Diamond(FVector2f(S.X, Y - 5.5f), 3.6f, Hex(TEXT("FACC15")));
			}
			else if (bSiege)
			{
				// Heavy amber chevron pips above Siege GPU bar.
				D.Rect(S.X - 6.f, Y - 4.5f, 12.f, 2.5f, Hex(TEXT("F59E0B")));
			}
			break;
		}
		case EKWUnitKind::Structure:
		{
			const AKWDefenseTower* Tower = Cast<AKWDefenseTower>(U);
			const bool bFortified = Tower && Tower->IsFortifiedNoMinions();
			const FLinearColor AmberCol = Hex(TEXT("F59E0B"));
			const float W = 190.f, Hh = 12.f;
			const float X = S.X - W * 0.5f, Y = S.Y - 10.f;
			D.Chamfer(X - 4.f, Y - 20.f, W + 8.f, Hh + 24.f, 5.f, 5.f, 5.f, 5.f, FLinearColor(0.01f, 0.03f, 0.06f, 0.78f));
			if (bFortified)
			{
				D.ChamferStroke(X - 4.f, Y - 20.f, W + 8.f, Hh + 24.f, 5.f, 5.f, 5.f, 5.f, WithA(AmberCol, 0.98f), 1.8f);
			}
			D.Rect(X, Y, W, Hh, FLinearColor(0.02f, 0.02f, 0.03f, 0.95f));
			D.RectGradH(X, Y, W * HpPct, Hh, HpA, HpB);
			D.Rect(X, Y, W * HpPct, 4.f, FLinearColor(1, 1, 1, 0.18f));
			const FString FortPill = TEXT("FORTIFIED \u00B7 NO MINIONS");
			float PillW = 0.f, PillH = 16.f, PillX = 0.f, PillY = Y + Hh + 7.f;
			if (bFortified)
			{
				const FVector2f Psz = D.Measure(FortPill, ChipFont);
				PillW = Psz.X + 14.f;
				PillX = S.X - PillW * 0.5f;
				D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 1.5f, 4.f, 1.5f, WithA(AmberCol, 0.94f));
				D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 1.5f, 4.f, 1.5f, Hex(TEXT("FDE68A"), 0.90f), 1.f);
			}
			++D.L;
			D.Text(FString::Printf(TEXT("%s  %s"), *U->GetDisplayName().ToString().ToUpper(), *FormatNum(U->GetHealth())), S.X, Y - 18.f, CoreFont, bFriendly ? Light : Hex(TEXT("FFC9CB")), EAlign::Center);
			if (bFortified)
			{
				D.TextV(FortPill, S.X, PillY + PillH * 0.5f, ChipFont, Ink, EAlign::Center);
			}
			--D.L;
			break;
		}
		case EKWUnitKind::Pillar:
		{
			if (HpPct >= 0.999f)
			{
				break;
			}
			const float W = 70.f, Hh = 6.f;
			const float X = S.X - W * 0.5f, Y = S.Y;
			D.Rect(X - 1.f, Y - 1.f, W + 2.f, Hh + 2.f, FLinearColor(0.f, 0.f, 0.f, 0.75f));
			D.RectGradH(X, Y, W * HpPct, Hh, Hex(TEXT("0E7490")), Cyan);
			break;
		}
		default:
		{
			const AKWNeutralUnit* N = Cast<AKWNeutralUnit>(U);
			if (N && N->IsBoss())
			{
				// world boss: wide named plate
				const float W = 200.f, Hh = 11.f;
				const float X = S.X - W * 0.5f, Y = S.Y - 14.f;
				D.Chamfer(X - 6.f, Y - 20.f, W + 12.f, Hh + 25.f, 6.f, 6.f, 6.f, 6.f, FLinearColor(0.05f, 0.01f, 0.08f, 0.8f));
				D.ChamferStroke(X - 6.f, Y - 20.f, W + 12.f, Hh + 25.f, 6.f, 6.f, 6.f, 6.f, Hex(TEXT("E879F9"), 0.8f), 1.f);
				D.Rect(X, Y, W, Hh, FLinearColor(0.02f, 0.02f, 0.03f, 0.95f));
				D.RectGradH(X, Y, W * HpPct, Hh, Hex(TEXT("7E22CE")), Hex(TEXT("E11D48")));
				D.Rect(X, Y, W * HpPct, 3.f, FLinearColor(1, 1, 1, 0.18f));
				const int32 Ticks = FMath::Min(40, FMath::FloorToInt(MaxHp / 2500.f));
				for (int32 T = 1; T <= Ticks; ++T)
				{
					const float Tx = X + W * (T * 2500.f / MaxHp);
					if (Tx >= X + W - 1.f) break;
					D.Rect(Tx, Y, 1.f, Hh * 0.6f, FLinearColor(0, 0, 0, 0.6f));
				}
				++D.L;
				D.Text(U->GetDisplayName().ToString().ToUpper(), S.X, Y - 18.f, CoreFont, Hex(TEXT("F5D0FE")), EAlign::Center);
				--D.L;
				break;
			}
			// neutral creep: compact bar with a tier-coloured edge (spec §6/§10 tier colours)
			const int32 Tier = N ? N->GetTier() : 1;
			const FLinearColor TierC = Tier >= 3 ? Hex(TEXT("F97316")) : (Tier == 2 ? Hex(TEXT("FACC15")) : Hex(TEXT("22C55E")));
			const float W = 54.f, Hh = 6.f;
			const float X = S.X - W * 0.5f, Y = S.Y - 4.f;
			D.Rect(X - 1.f, Y - 1.f, W + 2.f, Hh + 2.f, FLinearColor(0.f, 0.f, 0.f, 0.75f));
			D.RectGradH(X, Y, W * HpPct, Hh, Hex(TEXT("B45309")), Hex(TEXT("FBBF24")));
			D.Rect(X - 1.f, Y - 1.f, 3.f, Hh + 2.f, TierC);
			break;
		}
		}
	}
	// ---- hero plates: declutter so bunched heroes stay readable (spec §10 diagnostic overhead bars) ----
	HeroPlates.Sort([](const FHeroPlate& A, const FHeroPlate& B) { return A.Anchor.Y > B.Anchor.Y; });
	const float PlateW = 150.f, PlateH = 40.f;
	for (int32 I = 0; I < HeroPlates.Num(); ++I)
	{
		FVector2f& P = HeroPlates[I].Pos;
		for (int32 Pass = 0; Pass < 8; ++Pass)
		{
			bool bMoved = false;
			for (int32 J = 0; J < I; ++J)
			{
				const FVector2f& Q = HeroPlates[J].Pos;
				if (FMath::Abs(P.X - Q.X) < PlateW && FMath::Abs(P.Y - Q.Y) < PlateH)
				{
					P.Y = Q.Y - PlateH;
					bMoved = true;
				}
			}
			if (!bMoved)
			{
				break;
			}
		}
	}
	for (const FHeroPlate& Plate : HeroPlates)
	{
		const AKWHeroCharacter* H = Plate.Hero;
		const AKWUnitBase* U = H;
		const FVector2f S = Plate.Pos;
		const bool bSpec = IsSpectating();
		const bool bFriendly = IsFriendly(U);
		const float HpPct = FMath::Clamp(U->GetHealthPct(), 0.f, 1.f);
		const float MaxHp = FMath::Max(1.f, U->GetMaxHealth());
		const float ShieldPct = FMath::Clamp(U->GetShield() / MaxHp, 0.f, 1.f);
		const FLinearColor HpA = bSpec ? (U->GetTeam() == KWTeam::Red ? Hex(TEXT("B91C1C")) : Hex(TEXT("1D4ED8"))) : (bFriendly ? Hex(TEXT("16A34A")) : Hex(TEXT("B91C1C")));
		const FLinearColor HpB = bSpec ? (U->GetTeam() == KWTeam::Red ? Hex(TEXT("EF4444")) : Hex(TEXT("38BDF8"))) : (bFriendly ? HpGreen : Hex(TEXT("EF4444")));
		const FLinearColor TeamC = U->GetTeam() == KWTeam::Red ? Red : Blue;
		if (Plate.Pos.Y < Plate.Anchor.Y - 4.f)
		{
			// leader line back to the unit when the plate was pushed up
			D.Line(FVector2f(Plate.Anchor.X, Plate.Anchor.Y - 4.f), FVector2f(S.X, S.Y - 5.f), FLinearColor(1.f, 1.f, 1.f, 0.4f), 1.2f);
		}
		{
			const bool bMe = H == ViewHero;
			const float W = 116.f, Hh = 10.f, Mh = 4.f;
			const float X = S.X - W * 0.5f + 11.f;
			const float Y = S.Y - 22.f;
			// plate
			D.Chamfer(X - 26.f, Y - 3.f, W + 30.f, Hh + Mh + 9.f, 0.f, 5.f, 0.f, 5.f, FLinearColor(0.01f, 0.03f, 0.06f, 0.72f));
			if (bMe || H == Selected)
			{
				D.ChamferStroke(X - 26.f, Y - 3.f, W + 30.f, Hh + Mh + 9.f, 0.f, 5.f, 0.f, 5.f, bMe ? WithA(Gold, 0.95f) : WithA(Cyan, 0.9f), 1.2f);
			}
			// level badge (team colour)
			D.Chamfer(X - 23.f, Y - 1.f, 19.f, Hh + Mh + 5.f, 4.f, 0.f, 4.f, 0.f, TeamC);
			// HP track
			D.Rect(X, Y, W, Hh, FLinearColor(0.02f, 0.02f, 0.03f, 0.95f));
			D.RectGradH(X, Y, W * HpPct, Hh, HpA, HpB);
			D.Rect(X, Y, W * HpPct, 3.f, FLinearColor(1, 1, 1, 0.18f));
			if (ShieldPct > 0.f)
			{
				const float Sx = X + FMath::Min(W * HpPct, W * (1.f - ShieldPct));
				D.Rect(Sx, Y, W * ShieldPct, Hh, FLinearColor(0.92f, 0.96f, 1.f, 0.78f));
			}
			// 250-HP segment ticks (spec: segmented HP bar)
			const float Seg = 250.f;
			const int32 Ticks = FMath::Min(40, FMath::FloorToInt(MaxHp / Seg));
			for (int32 T = 1; T <= Ticks; ++T)
			{
				const float Tx = X + W * (T * Seg / MaxHp);
				if (Tx >= X + W - 1.f) break;
				const bool bMajor = (T % 4) == 0;
				D.Rect(Tx, Y, bMajor ? 1.2f : 0.7f, bMajor ? Hh : Hh * 0.55f, FLinearColor(0, 0, 0, 0.6f));
			}
			// MP
			const float MpPct = H->GetMaxMana() > 0.f ? FMath::Clamp(H->GetMana() / H->GetMaxMana(), 0.f, 1.f) : 0.f;
			D.Rect(X, Y + Hh + 1.f, W, Mh, FLinearColor(0.02f, 0.02f, 0.03f, 0.95f));
			D.RectGradH(X, Y + Hh + 1.f, W * MpPct, Mh, Hex(TEXT("1565C0")), Hex(TEXT("38BDF8")));
			// text (layer above)
			++D.L;
			D.TextV(FString::FromInt(H->GetHeroLevel()), X - 13.5f, Y + (Hh + Mh + 3.f) * 0.5f, LvlFont, White, EAlign::Center);
			D.Text(H->GetDisplayName().ToString(), S.X, Y - 19.f, NameFont, bMe ? (bSpec ? Cyan : Gold) : (bSpec ? (U->GetTeam() == KWTeam::Red ? Hex(TEXT("FFC9CB")) : Hex(TEXT("BAE6FD"))) : (bFriendly ? Light : Hex(TEXT("FFC9CB")))), EAlign::Center);
			// Pokémon UNITE: compact glowing golden-cyan Energy orb badge right beside every hero plate
			float RightAddonOffset = 0.f;
			if (bUniteMode)
			{
				const int32 CurE = H->GetCarriedEnergy();
				const int32 MaxE = FMath::Max(1, H->GetMaxEnergyCapacity());
				const bool bFullE = CurE >= MaxE;
				const FString ETxt = FString::Printf(TEXT("%d/%d"), CurE, MaxE);
				const FVector2f ESize = D.Measure(ETxt, ChipFont);
				const float BadgeH = Hh + Mh + 5.f;
				const float BadgeW = 16.f + ESize.X + 7.f;
				const float Ex = X + W + 6.f;
				const float Ey = Y - 2.f;
				const FLinearColor RimCol = bFullE ? Gold : Lerp(Cyan, Gold, 0.45f);
				--D.L;
				D.Chamfer(Ex, Ey, BadgeW, BadgeH, 4.f, 2.f, 4.f, 2.f, bFullE ? Hex(TEXT("4A3506"), 0.94f) : Hex(TEXT("072033"), 0.90f));
				D.ChamferStroke(Ex, Ey, BadgeW, BadgeH, 4.f, 2.f, 4.f, 2.f, RimCol, bFullE ? 1.4f : 1.0f);
				const FVector2f OrbC(Ex + 8.5f, Ey + BadgeH * 0.5f);
				D.Diamond(OrbC, 4.3f, bFullE ? Hex(TEXT("FFE27A")) : Gold);
				D.Diamond(OrbC, 2.0f, White);
				++D.L;
				D.TextV(ETxt, Ex + 15.f, Ey + BadgeH * 0.5f, ChipFont, bFullE ? Hex(TEXT("FFE27A")) : Hex(TEXT("E2F4FF")));
				RightAddonOffset = BadgeW + 5.f;
			}
			// status chip
			FString Chip;
			FLinearColor ChipC = Gold;
			const AKWFogOfWarManager* FowWorld = AKWFogOfWarManager::Get(GetWorld());
			if (H->IsStunned() && H->GetStunRemaining() > 0.1f) { Chip = FString::Printf(TEXT("STUN %.1fs"), H->GetStunRemaining()); ChipC = Hex(TEXT("FACC15")); }
			else if (bUniteMode && H->IsScoring()) { Chip = TEXT("SCORING!"); ChipC = Gold; }
			else if (H->IsRecalling()) { Chip = TEXT("RECALL"); ChipC = Cyan; }
			else if (FowWorld && bFriendly && !bSpec && FowWorld->IsUnitInStealthGrass(H))
			{
				const uint8 EnemyTeam = (H->GetTeam() == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
				const bool bConcealed = FowWorld->IsUnitHiddenInGrass(H, EnemyTeam);
				Chip = bConcealed ? TEXT("HIDDEN") : TEXT("REVEALED");
				ChipC = bConcealed ? Hex(TEXT("10B981")) : Hex(TEXT("F59E0B"));
			}
			else if (TArray<AKWUnitBase::FStatusBadge> Badges; H->GetStatusBadges(Badges), Badges.Num() > 0)
			{
				Chip = Badges[0].Text;
				ChipC = Badges[0].Color;
			}
			else if (H->IsAwakened()) { Chip = TEXT("AWAKENED"); ChipC = Cyan; }
			else if (H->IsLimitBreakActive()) { Chip = TEXT("LIMIT BREAK"); ChipC = Red; }
			if (!Chip.IsEmpty())
			{
				const FVector2f Csz = D.Measure(Chip, ChipFont);
				--D.L;
				// status chip sits cleanly to the right of the plate (and past the Unite Energy badge) so nothing overlaps
				const float ChX = X + W + 7.f + RightAddonOffset, ChY = Y - 2.f;
				D.Chamfer(ChX, ChY, Csz.X + 10.f, Hh + Mh + 5.f, 4.f, 0.f, 4.f, 0.f, WithA(ChipC, 0.92f));
				++D.L;
				D.TextV(Chip, ChX + 5.f, ChY + (Hh + Mh + 5.f) * 0.5f, ChipFont, Ink);
			}
			--D.L;
		}
	}
	HeroPlates.Reset();

	// ---- Pokémon UNITE: Local Player Scoring Channel Progress Bar & Clickable Floating [X] SCORE Prompt ----
	if (bUniteMode && ViewHero && !ViewHero->IsDead() && !IsSpectating())
	{
		const int32 CurE = ViewHero->GetCarriedEnergy();
		const bool bFinal2M = GS->IsFinalTwoMinutes();
		const int32 DunkPts = bFinal2M ? (CurE * 2) : CurE;
		const float SPulse = 0.62f + 0.38f * FMath::Sin((float)Now() * 8.f);
		auto ProjFn = [this](const FVector& W, FVector2f& Out) { return Project(W, Out); };

		if (ViewHero->IsScoring())
		{
			const float Prog = FMath::Clamp(ViewHero->GetScoreChannelProgress(), 0.f, 1.f);
			const float TotalDur = FMath::Max(0.1f, ViewHero->GetScoreChannelDuration());
			const float RemSec = FMath::Max(0.f, TotalDur * (1.f - Prog));

			// World-space pulsing golden scoring ring around hero (+ dashed tether to target goal)
			const float GroundZ = ViewHero->GetFeetLocation().Z + 8.f;
			D.L = 0;
			DrawGroundRing(D, ProjFn, ViewHero->GetActorLocation(), 145.f + 35.f * Prog, GroundZ,
				WithA(Gold, 0.16f + 0.12f * SPulse),
				Lerp(Gold, White, SPulse * 0.5f),
				WithA(Gold, 0.35f * SPulse),
				2.8f, true, 48);
			if (const AKWGoalZone* TargetG = ViewHero->GetScoringGoal())
			{
				DrawGroundDashedLine(D, ProjFn, ViewHero->GetActorLocation(), TargetG->GetActorLocation(), GroundZ, WithA(Gold, 0.85f), 2.2f, 55.f);
			}

			// Bold animated Scoring Channel Progress Bar (centered at Y = Size.Y - 344, clear of Stealth Grass & Console!)
			const float BW = 420.f, BH = 48.f;
			const float BX = D.Size.X * 0.5f - BW * 0.5f;
			const float BY = D.Size.Y - 344.f;
			D.L = 4;
			D.Chamfer(BX - 3.f, BY - 3.f, BW + 6.f, BH + 6.f, 10.f, 4.f, 10.f, 4.f, WithA(Gold, 0.24f * SPulse));
			D.ChamferGradV(BX, BY, BW, BH, 8.f, 3.f, 8.f, 3.f, Hex(TEXT("332104"), 0.95f), Hex(TEXT("0A1624"), 0.96f));
			D.ChamferStroke(BX, BY, BW, BH, 8.f, 3.f, 8.f, 3.f, Lerp(Gold, Hex(TEXT("FFF3B0")), SPulse), 1.8f);
			D.Bar(BX + 12.f, BY + 21.f, BW - 24.f, 10.f, Prog, Hex(TEXT("D97706")), Hex(TEXT("FDE047")), Hex(TEXT("05101A"), 0.96f), 3.f);
			D.L = 5;
			const FString TitleTxt = bFinal2M
				? FString::Printf(TEXT("SCORING +%d PTS (2\u00D7 FINAL!)..."), DunkPts)
				: FString::Printf(TEXT("SCORING +%d PTS..."), DunkPts);
			D.TextV(TitleTxt, BX + 14.f, BY + 11.f, Font(TEXT("Black"), 9.2f), Hex(TEXT("FFE27A")));
			D.TextV(FString::Printf(TEXT("%.1fs"), RemSec), BX + BW - 14.f, BY + 11.f, Font(TEXT("Black"), 9.2f), White, EAlign::Right);
			D.TextV(TEXT("VULNERABLE TO ATTACK  \u00B7  DAMAGE INTERRUPTS CHANNEL"),
				BX + BW * 0.5f, BY + 39.5f, Font(TEXT("Bold"), 7.0f), Hex(TEXT("FCA5A5")), EAlign::Center);
			D.L = 0;
		}
		else if (CurE > 0)
		{
			FText ScoreBlocker;
			const AKWGoalZone* ScorableGoal = ViewHero->FindScorableEnemyGoal(&ScoreBlocker);
			if (ScorableGoal)
			{
				const bool bGoalWeak = ScorableGoal->IsWeakenedNow();
				const float GroundZ = ViewHero->GetFeetLocation().Z + 8.f;
				D.L = 0;
				DrawGroundRing(D, ProjFn, ViewHero->GetActorLocation(), 135.f, GroundZ,
					WithA(Gold, 0.10f * SPulse), WithA(Gold, 0.85f), WithA(Gold, 0.22f * SPulse), 2.2f, false, 40);

				const FString MainLbl = (bFinal2M && bGoalWeak)
					? FString::Printf(TEXT("[X]  FAST SCORE +%d PTS (2\u00D7 FINAL!)"), DunkPts)
					: (bFinal2M
						? FString::Printf(TEXT("[X]  SCORE +%d PTS (2\u00D7 FINAL!)"), DunkPts)
						: (bGoalWeak
							? FString::Printf(TEXT("[X]  FAST SCORE +%d PTS!"), DunkPts)
							: FString::Printf(TEXT("[X]  SCORE +%d PTS"), DunkPts)));
				const FSlateFontInfo PromptF = Font(TEXT("Black"), 10.5f);
				const FVector2f Sz = D.Measure(MainLbl, PromptF);
				const float BW = FMath::Max(258.f, Sz.X + 56.f);
				const float BH = 40.f;
				const float BX = D.Size.X * 0.5f - BW * 0.5f;
				const float BY = D.Size.Y - 336.f;
				UniteScorePromptRect = FBox2f(FVector2f(BX, BY), FVector2f(BX + BW, BY + BH));
				const bool bPromptHov = UniteScorePromptRect.IsInside(MouseRef);

				D.L = 4;
				D.Chamfer(BX - 3.f, BY - 3.f, BW + 6.f, BH + 6.f, 10.f, 4.f, 10.f, 4.f, WithA(Gold, (bPromptHov ? 0.42f : 0.24f) * SPulse));
				D.ChamferGradV(BX, BY, BW, BH, 8.f, 3.f, 8.f, 3.f,
					bPromptHov ? Hex(TEXT("FDE047"), 0.98f) : Hex(TEXT("F59E0B"), 0.96f),
					bPromptHov ? Hex(TEXT("F59E0B"), 0.98f) : Hex(TEXT("B45309"), 0.96f));
				D.ChamferStroke(BX, BY, BW, BH, 8.f, 3.f, 8.f, 3.f, bPromptHov ? White : Hex(TEXT("FFF3B0")), bPromptHov ? 2.2f : 1.6f);
				D.Diamond(FVector2f(BX + 15.f, BY + BH * 0.5f), 5.f, White);
				D.Diamond(FVector2f(BX + BW - 15.f, BY + BH * 0.5f), 5.f, White);
				D.L = 5;
				D.TextV(MainLbl, BX + BW * 0.5f, BY + 15.f, PromptF, Ink, EAlign::Center);
				D.TextV(bGoalWeak ? TEXT("WEAKENED GOAL  \u00B7  CLICK OR PRESS X FOR INSTANT DUNK") : TEXT("CLICK BUTTON OR PRESS [X] TO DUNK ENERGY"),
					BX + BW * 0.5f, BY + 31.f, Font(TEXT("Black"), 6.8f), Hex(TEXT("1C1202")), EAlign::Center);
				D.L = 0;
			}
			else if (!ScoreBlocker.IsEmpty())
			{
				const FString LockLbl = FString::Printf(TEXT("GOAL LOCKED  \u00B7  %s"), *ScoreBlocker.ToString().ToUpper());
				const FSlateFontInfo LockF = Font(TEXT("Black"), 8.0f);
				const FVector2f Sz = D.Measure(LockLbl, LockF);
				const float BW = Sz.X + 28.f, BH = 24.f;
				const float BX = D.Size.X * 0.5f - BW * 0.5f;
				const float BY = D.Size.Y - 322.f;
				D.L = 4;
				D.Chamfer(BX, BY, BW, BH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("2A1014"), 0.90f));
				D.ChamferStroke(BX, BY, BW, BH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("F87171"), 0.85f), 1.2f);
				D.L = 5;
				D.TextV(LockLbl, BX + BW * 0.5f, BY + BH * 0.5f, LockF, Hex(TEXT("FCA5A5")), EAlign::Center);
				D.L = 0;
			}
		}
	}

	// Sleek bottom-center stealth grass badge when the local hero is hiding inside grass (or revealed in battle!)
	if (ViewHero && !ViewHero->IsDead() && !IsSpectating())
	{
		if (const AKWFogOfWarManager* FowLocal = AKWFogOfWarManager::Get(GetWorld()))
		{
			if (FowLocal->IsUnitInStealthGrass(ViewHero))
			{
				const uint8 EnemyTeam = (ViewHero->GetTeam() == KWTeam::Red) ? KWTeam::Blue : KWTeam::Red;
				const bool bConcealed = FowLocal->IsUnitHiddenInGrass(ViewHero, EnemyTeam);
				const FString Label = bConcealed
					? TEXT("HIDDEN IN STEALTH GRASS  \u00B7  ENEMIES CANNOT SEE YOU")
					: TEXT("STEALTH REVEALED  \u00B7  VISIBLE IN BATTLE / SPOTTED");
				const FLinearColor Accent = bConcealed ? Hex(TEXT("10B981")) : Hex(TEXT("F59E0B"));
				const FSlateFontInfo BadgeFont = Font(TEXT("Black"), 8.5f);
				const FVector2f Sz = D.Measure(Label, BadgeFont);
				const float BW = Sz.X + 30.f, BH = 24.f;
				const float BX = D.Size.X * 0.5f - BW * 0.5f;
				const float BY = D.Size.Y - 274.f;
				D.L = 4;
				D.Chamfer(BX, BY, BW, BH, 7.f, 7.f, 7.f, 7.f, Hex(TEXT("061914"), 0.90f));
				D.ChamferStroke(BX, BY, BW, BH, 7.f, 7.f, 7.f, 7.f, WithA(Accent, 0.92f), 1.4f);
				D.L = 5;
				D.TextV(Label, BX + BW * 0.5f, BY + BH * 0.5f, BadgeFont, bConcealed ? Hex(TEXT("6EE7B7")) : Hex(TEXT("FDE68A")), EAlign::Center);
				D.L = 0;
			}
		}
	}
}

void AKWHUD::PaintPopups(FKWDraw& D)
{
	if (!bViewValid)
	{
		return;
	}
	const double T = Now();
	static const FSlateFontInfo PopFont = Font(TEXT("Black"), 15.f, 2.f, FLinearColor(0.f, 0.f, 0.f, 0.9f));
	for (FPopup& P : Popups)
	{
		if (!P.bActive)
		{
			continue;
		}
		const float Age = (float)(T - P.Born);
		if (Age > P.Life)
		{
			P.bActive = false;
			continue;
		}
		FVector2f S;
		if (!Project(P.World, S))
		{
			continue;
		}
		const float K = Age / P.Life;                       // 0..1
		const float Ratio = 1.f - K;
		// web: scale 0.85 + sin(min(1,(1-ratio)*4) * pi/2) * 0.22, opacity min(1, ratio * 1.8); rise ~1.1 m
		const float Pop = 0.85f + FMath::Sin(FMath::Min(1.f, K * 4.f) * PI * 0.5f) * 0.22f;
		const float Alpha = FMath::Min(1.f, Ratio * 1.8f);
		const float Rise = 46.f * FMath::Sin(K * PI * 0.5f) + 10.f;
		const float StackY = P.Stack * 21.f;
		const float StackX = (P.Stack % 2 ? 1.f : -1.f) * (P.Stack > 0 ? 14.f : 0.f);
		// Slate does not fade the outline with the text colour: fade it explicitly or fading numbers turn black
		FSlateFontInfo F = PopFont;
		F.OutlineSettings.OutlineColor.A = 0.9f * Alpha;
		D.TextScaled(P.Text, S.X + StackX + P.DriftX * K, S.Y - Rise - StackY, Pop * P.Scale, F, WithA(P.Color, Alpha));
	}
}
