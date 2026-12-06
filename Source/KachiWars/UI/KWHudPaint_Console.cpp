// Kachi Wars HUD — bottom dock: hero console (portrait, level, stat strip, Q W E D R F skill row, universal chips, Limit Break,
// HP / MP / XP bars), inventory + gold + SHOP button, shared panel / portrait / glyph helpers, top-left hero & target cards.
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "KWItems.h"
#include "KWBossDropItem.h"

using namespace KWUI;

FString KWItemStatLine(const FKWItemStats& S); // KWHudPaint_Panels.cpp

// ------------------------------------------------------------------------------------------------------- shared bits

void AKWHUD::DrawPanel(FKWDraw& D, float X, float Y, float W, float H, float Ch, const FLinearColor& Accent, bool bCircuit)
{
	// drop shadow, navy glass body, steel rim, accent strip
	D.Chamfer(X + 3.f, Y + 5.f, W, H, Ch, Ch * 0.5f, Ch, Ch * 0.5f, FLinearColor(0.f, 0.f, 0.f, 0.35f));
	D.ChamferGradV(X, Y, W, H, Ch, Ch * 0.5f, Ch, Ch * 0.5f, Hex(TEXT("0F3A58"), 0.90f), Hex(TEXT("071A29"), 0.94f));
	if (bCircuit)
	{
		// faint circuit traces (brand "tech panel" background)
		const FLinearColor Tr = Hex(TEXT("22618A"), 0.22f);
		const float Step = 46.f;
		for (float Tx = X + 24.f; Tx < X + W - 30.f; Tx += Step * 2.3f)
		{
			const FVector2f P[4] = { FVector2f(Tx, Y + H - 6.f), FVector2f(Tx, Y + H * 0.62f), FVector2f(Tx + 18.f, Y + H * 0.62f - 18.f), FVector2f(Tx + 18.f + Step, Y + H * 0.62f - 18.f) };
			D.Stroke(P, 4, false, Tr, 1.f);
			D.Disc(P[3], 2.2f, Tr);
		}
	}
	D.ChamferStroke(X, Y, W, H, Ch, Ch * 0.5f, Ch, Ch * 0.5f, Hex(TEXT("3B5163"), 0.95f), 1.2f);
	D.Rect(X + Ch + 6.f, Y, FMath::Max(0.f, W * 0.28f), 2.f, Accent);
	D.Rect(X + W - Ch * 0.5f - 6.f - W * 0.08f, Y + H - 2.f, W * 0.08f, 2.f, WithA(Cyan, 0.85f));
}

void AKWHUD::DrawPortrait(FKWDraw& D, const AKWHeroCharacter* Hero, float X, float Y, float Size, float Ch, bool bGreyIfDead)
{
	const uint8 Team = Hero ? Hero->GetTeam() : KWTeam::Red;
	const FLinearColor TeamC = Team == KWTeam::Blue ? Blue : Red;
	const bool bDead = Hero && Hero->IsDead();
	const FName Cid = Hero ? Hero->GetClassDef().Id : FName(TEXT("kachi"));
	D.ChamferGradV(X, Y, Size, Size, Ch, Ch, Ch, Ch, Lerp(TeamC, Navy, bDead ? 0.85f : 0.45f), Hex(TEXT("061420")));
	if (const FSlateBrush* B = GetPortraitBrush(Hero))
	{
		const FLinearColor Tint = (bDead && bGreyIfDead) ? FLinearColor(0.32f, 0.34f, 0.38f, 1.f) : FLinearColor::White;
		D.TexChamfer(*B, X, Y, Size, Size, Ch, GetPortraitUV(Cid), Tint);
	}
}

void AKWHUD::DrawPortraitCircle(FKWDraw& D, const AKWHeroCharacter* Hero, FVector2f C, float R)
{
	const uint8 Team = Hero ? Hero->GetTeam() : KWTeam::Red;
	const FLinearColor TeamC = Team == KWTeam::Blue ? Blue : Red;
	const bool bDead = Hero && Hero->IsDead();
	const FName Cid = Hero ? Hero->GetClassDef().Id : FName(TEXT("kachi"));
	D.Disc(C, R, Lerp(TeamC, Navy, bDead ? 0.85f : 0.5f));
	if (const FSlateBrush* B = GetPortraitBrush(Hero))
	{
		D.TexCircle(*B, C, R - 1.f, GetPortraitUV(Cid), bDead ? FLinearColor(0.3f, 0.32f, 0.36f, 1.f) : FLinearColor::White);
	}
}

void AKWHUD::DrawGoldCoin(FKWDraw& D, FVector2f C, float R)
{
	D.Disc(C, R, Hex(TEXT("B7791F")));
	D.Disc(C, R * 0.78f, Gold);
	D.Ring(C, R * 0.42f, R * 0.56f, Hex(TEXT("B7791F")));
}

void AKWHUD::DrawSkillGlyph(FKWDraw& D, EKWSkillSlot Slot, FVector2f C, float S, const FLinearColor& Col)
{
	const float T = FMath::Max(1.6f, S * 0.07f);
	switch (Slot)
	{
	case EKWSkillSlot::Q: // Fastest Fist: fist + speed lines
	{
		D.Chamfer(C.X - S * 0.12f, C.Y - S * 0.22f, S * 0.42f, S * 0.40f, S * 0.08f, S * 0.12f, S * 0.12f, S * 0.04f, Col);
		D.Rect(C.X - S * 0.12f, C.Y - S * 0.10f, S * 0.42f, T * 0.6f, WithA(Ink, 0.55f));
		D.Rect(C.X - S * 0.12f, C.Y + S * 0.02f, S * 0.42f, T * 0.6f, WithA(Ink, 0.55f));
		for (int32 I = 0; I < 3; ++I)
		{
			const float Y = C.Y - S * 0.16f + I * S * 0.14f;
			D.Line(FVector2f(C.X - S * 0.44f + I * S * 0.04f, Y), FVector2f(C.X - S * 0.18f, Y), WithA(Col, 0.85f - I * 0.15f), T);
		}
		break;
	}
	case EKWSkillSlot::W: // Wind Cyclone: spiral of arcs
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const float R = S * (0.40f - I * 0.11f);
			const FVector2f O = C + FVector2f(I * S * 0.03f, -I * S * 0.02f);
			D.Ring(O, R - T * 0.5f, R + T * 0.5f, WithA(Col, 1.f - I * 0.15f), I * 1.3f, I * 1.3f + PI * 1.45f);
		}
		D.Disc(C + FVector2f(S * 0.07f, -S * 0.05f), S * 0.07f, Col);
		break;
	}
	case EKWSkillSlot::E: // One-Hand Smash: arrow down onto a cracked ground line
	{
		const FVector2f A[3] = { C + FVector2f(-S * 0.18f, -S * 0.06f), C + FVector2f(S * 0.18f, -S * 0.06f), C + FVector2f(0.f, S * 0.18f) };
		D.Poly(A, 3, Col);
		D.Rect(C.X - S * 0.07f, C.Y - S * 0.40f, S * 0.14f, S * 0.36f, Col);
		D.Line(C + FVector2f(-S * 0.42f, S * 0.30f), C + FVector2f(S * 0.42f, S * 0.30f), Col, T);
		D.Line(C + FVector2f(-S * 0.02f, S * 0.30f), C + FVector2f(-S * 0.18f, S * 0.42f), WithA(Col, 0.8f), T * 0.8f);
		D.Line(C + FVector2f(S * 0.04f, S * 0.30f), C + FVector2f(S * 0.22f, S * 0.43f), WithA(Col, 0.8f), T * 0.8f);
		break;
	}
	case EKWSkillSlot::D: // Power Enhancement: shield with a plus
	case EKWSkillSlot::Guard:
	{
		const FVector2f P[5] = { C + FVector2f(-S * 0.32f, -S * 0.34f), C + FVector2f(S * 0.32f, -S * 0.34f), C + FVector2f(S * 0.30f, S * 0.06f),
			C + FVector2f(0.f, S * 0.40f), C + FVector2f(-S * 0.30f, S * 0.06f) };
		D.Poly(P, 5, WithA(Col, Slot == EKWSkillSlot::Guard ? 0.35f : 0.30f));
		D.Stroke(P, 5, true, Col, T);
		if (Slot == EKWSkillSlot::D)
		{
			D.Rect(C.X - S * 0.04f, C.Y - S * 0.20f, S * 0.08f, S * 0.36f, Col);
			D.Rect(C.X - S * 0.18f, C.Y - S * 0.06f, S * 0.36f, S * 0.08f, Col);
		}
		else
		{
			D.Line(C + FVector2f(-S * 0.14f, -S * 0.02f), C + FVector2f(-S * 0.02f, S * 0.12f), Col, T);
			D.Line(C + FVector2f(-S * 0.02f, S * 0.12f), C + FVector2f(S * 0.18f, -S * 0.14f), Col, T);
		}
		break;
	}
	case EKWSkillSlot::R: // Meteor Strike: meteor + trail
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const float O = (I - 1) * S * 0.12f;
			D.Line(C + FVector2f(-S * 0.42f + O, -S * 0.42f - O), C + FVector2f(-S * 0.02f + O * 0.4f, -S * 0.02f - O * 0.4f), WithA(Col, 0.55f + 0.2f * (I == 1)), T * (I == 1 ? 1.3f : 0.9f));
		}
		D.Disc(C + FVector2f(S * 0.10f, S * 0.10f), S * 0.22f, Col);
		D.Disc(C + FVector2f(S * 0.05f, S * 0.05f), S * 0.08f, WithA(White, 0.7f));
		break;
	}
	case EKWSkillSlot::F: // Supercyan Aura: starburst
	{
		for (int32 I = 0; I < 8; ++I)
		{
			const float A = I * PI / 4.f;
			const float R0 = S * 0.18f, R1 = S * ((I % 2) ? 0.32f : 0.44f);
			D.Line(C + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R0, C + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R1, Col, T);
		}
		D.Disc(C, S * 0.14f, Col);
		D.Ring(C, S * 0.18f, S * 0.18f + T * 0.7f, WithA(Col, 0.7f));
		break;
	}
	case EKWSkillSlot::FlashStep: // lightning bolt
	{
		const FVector2f A[4] = { C + FVector2f(S * 0.06f, -S * 0.42f), C + FVector2f(S * 0.16f, -S * 0.42f), C + FVector2f(S * 0.04f, -S * 0.04f), C + FVector2f(-S * 0.20f, S * 0.02f) };
		const FVector2f B[4] = { C + FVector2f(-S * 0.04f, -S * 0.06f), C + FVector2f(S * 0.22f, -S * 0.06f), C + FVector2f(-S * 0.10f, S * 0.44f), C + FVector2f(-S * 0.02f, S * 0.04f) };
		D.Poly(A, 4, Col);
		D.Poly(B, 4, Col);
		break;
	}
	case EKWSkillSlot::Recall: // circular arrow home
	{
		D.Ring(C, S * 0.26f, S * 0.26f + T, Col, -PI * 0.35f, PI * 1.35f);
		const FVector2f End = C + FVector2f(FMath::Cos(-PI * 0.35f), FMath::Sin(-PI * 0.35f)) * (S * 0.26f + T * 0.5f);
		const FVector2f A[3] = { End + FVector2f(-S * 0.13f, -S * 0.04f), End + FVector2f(S * 0.10f, -S * 0.10f), End + FVector2f(S * 0.02f, S * 0.14f) };
		D.Poly(A, 3, Col);
		D.Rect(C.X - S * 0.07f, C.Y - S * 0.05f, S * 0.14f, S * 0.14f, Col);
		break;
	}
	default:
		D.Disc(C, S * 0.25f, Col);
		break;
	}
}

// -------------------------------------------------------------------------------------------------------- console

static FString SlotKey(const FKWUserSettingsData& Settings, EKWSkillSlot Slot)
{
	return FKWUserSettingsData::KeyShortLabel(Settings.GetKeyForSlot(Slot));
}

void AKWHUD::PaintConsole(FKWDraw& D)
{
	AKWHeroCharacter* H = GetViewHero();
	if (!H)
	{
		return;
	}
	const int32 BaseL = D.L;
	const float W = 830.f, Hh = 172.f;
	const float X0 = FMath::RoundToFloat(D.Size.X * 0.5f - W * 0.5f);
	const float Y0 = D.Size.Y - Hh - 10.f;
	const FLinearColor TeamC = H->GetTeam() == KWTeam::Blue ? Blue : Red;

	// ---------- header strip (name + stats) ----------
	const float HdrW = 560.f, HdrH = 26.f;
	const float HdrX = X0 + 132.f, HdrY = Y0 - HdrH + 2.f;
	D.Chamfer(HdrX, HdrY, HdrW, HdrH, 10.f, 10.f, 0.f, 0.f, Hex(TEXT("071A29"), 0.9f));
	D.ChamferStroke(HdrX, HdrY, HdrW, HdrH, 10.f, 10.f, 0.f, 0.f, Hex(TEXT("3B5163"), 0.9f), 1.f);
	DrawPanel(D, X0, Y0, W, Hh, 16.f, TeamC);

	// ---------- portrait ----------
	const float PX = X0 + 14.f, PY = Y0 + 12.f, PS = 108.f;
	DrawPortrait(D, H, PX, PY, PS, 12.f);
	D.L = BaseL + 1;
	D.ChamferStroke(PX, PY, PS, PS, 12.f, 12.f, 12.f, 12.f, H->IsAwakened() ? Cyan : WithA(TeamC, 1.f), 2.f);

	// ---------- golden AEGIS REVIVE shield badge right above hero portrait ----------
	const bool bHasAegis = AKWBossDropItem::HasAegisRevive(H);
	const bool bAegisStasis = AKWBossDropItem::IsAegisStasisActive(H);
	if (bHasAegis || bAegisStasis)
	{
		const float Pulse = 0.62f + 0.38f * FMath::Sin((float)Now() * (bAegisStasis ? 10.f : 4.5f));
		const float AW = PS + 10.f, AH = 26.f;
		const float AX = PX - 2.f, AY = Y0 - AH - 2.f;
		const FLinearColor BrightGold = Hex(TEXT("FFE27A"));
		D.L = BaseL;
		D.Chamfer(AX - 2.f, AY - 2.f, AW + 4.f, AH + 4.f, 8.f, 8.f, 4.f, 4.f, WithA(Gold, 0.24f * Pulse));
		D.ChamferGradV(AX, AY, AW, AH, 7.f, 7.f, 3.f, 3.f, Hex(TEXT("4A3506"), 0.96f), Hex(TEXT("1C1302"), 0.96f));
		D.L = BaseL + 1;
		D.ChamferStroke(AX, AY, AW, AH, 7.f, 7.f, 3.f, 3.f, Lerp(Gold, BrightGold, Pulse), 1.6f);
		// Mini golden shield glyph on left side of badge
		const FVector2f SC(AX + 15.f, AY + AH * 0.5f);
		const FVector2f ShieldPts[5] = {
			SC + FVector2f(-6.5f, -7.5f), SC + FVector2f(6.5f, -7.5f), SC + FVector2f(6.f, 1.f),
			SC + FVector2f(0.f, 8.f), SC + FVector2f(-6.f, 1.f)
		};
		D.Poly(ShieldPts, 5, WithA(Gold, 0.38f + 0.25f * Pulse));
		D.Stroke(ShieldPts, 5, true, BrightGold, 1.5f);
		D.Disc(SC + FVector2f(0.f, -1.f), 2.2f, White);
		D.L = BaseL + 2;
		if (bAegisStasis)
		{
			D.TextV(TEXT("AEGIS REVIVING!"), AX + 26.f, AY + AH * 0.5f, Font(TEXT("Black"), 7.0f), BrightGold);
		}
		else
		{
			const float Rem = AKWBossDropItem::GetAegisReviveRemaining(H);
			D.Text(TEXT("AEGIS REVIVE"), AX + 26.f, AY + 2.5f, Font(TEXT("Black"), 6.5f), BrightGold);
			D.Text(Rem > 0.f ? FormatClock(Rem) : TEXT("ACTIVE"), AX + 26.f, AY + 13.f, Font(TEXT("Bold"), 7.2f), White);
		}
		D.L = BaseL + 1;
	}
	// level crest (hexagon)
	const FVector2f Crest(PX + PS - 4.f, PY + PS - 16.f);
	FVector2f Hex6[6];
	for (int32 I = 0; I < 6; ++I)
	{
		const float A = PI / 6.f + I * PI / 3.f;
		Hex6[I] = Crest + FVector2f(FMath::Cos(A), FMath::Sin(A)) * 19.f;
	}
	D.Poly(Hex6, 6, Hex(TEXT("071A29")));
	D.Stroke(Hex6, 6, true, Gold, 2.f);
	const float Respawn = H->GetRespawnRemaining();
	if (H->IsDead())
	{
		D.Chamfer(PX, PY, PS, PS, 12.f, 12.f, 12.f, 12.f, FLinearColor(0.05f, 0.f, 0.f, 0.55f));
	}
	D.L = BaseL + 2;
	D.TextV(FString::FromInt(H->GetHeroLevel()), Crest.X, Crest.Y, Font(TEXT("Black"), 13.f), Gold, EAlign::Center);
	if (H->IsDead())
	{
		D.TextV(TEXT("RESPAWN"), PX + PS * 0.5f, PY + PS * 0.34f, Font(TEXT("BoldCondensed"), 9.f, 1.f), Silver, EAlign::Center);
		D.TextV(FString::FromInt(FMath::CeilToInt(Respawn)), PX + PS * 0.5f, PY + PS * 0.58f, Font(TEXT("Black"), 26.f, 2.f), White, EAlign::Center);
	}
	// name / classification badge under & on the portrait
	const FKWHeroClassDef Def = H->GetClassDef();
	const FLinearColor AttrCol = UKWHeroData::GetAttrColor(Def.Classification);
	D.L = BaseL + 1;
	D.Chamfer(PX + 5.f, PY + 5.f, 34.f, 15.f, 4.f, 0.f, 4.f, 0.f, AttrCol);
	D.L = BaseL + 2;
	D.TextV(UKWHeroData::GetAttrShort(Def.Classification), PX + 22.f, PY + 12.5f, Font(TEXT("Black"), 7.f), Ink, EAlign::Center);
	D.Text(Def.DisplayName.ToString().ToUpper(), PX + PS * 0.5f, PY + PS + 6.f, Font(TEXT("Black"), 9.5f), White, EAlign::Center);
	D.Text(FString::Printf(TEXT("%s  \u00B7  %s"), *Def.Role.ToString(), *UKWHeroData::GetAttrShort(Def.Classification)), PX + PS * 0.5f, PY + PS + 22.f, Font(TEXT("Medium"), 7.5f), AttrCol, EAlign::Center);

	// header stats (hero's primary classification attribute is starred & highlighted)
	{
		const UKWAttributeSet* A = H->GetAttributes();
		const FSlateFontInfo LF = Font(TEXT("BoldCondensed"), 8.f);
		const FSlateFontInfo VF = Font(TEXT("Bold"), 9.f);
		float Sx = HdrX + 16.f;
		const float Cy = HdrY + HdrH * 0.5f + 1.f;
		auto Stat = [&](const TCHAR* Label, const FString& Value, const FLinearColor& LC, bool bPrimary = false)
		{
			const FVector2f A1 = D.TextV(Label, Sx, Cy, bPrimary ? Font(TEXT("Black"), 8.2f) : LF, LC);
			const FVector2f A2 = D.TextV(Value, Sx + A1.X + 4.f, Cy, bPrimary ? Font(TEXT("Black"), 9.2f) : VF, bPrimary ? White : Light);
			Sx += A1.X + A2.X + 14.f;
		};
		if (A)
		{
			Stat(TEXT("ATK"), FString::FromInt(FMath::RoundToInt(A->GetAttackDamage())), Hex(TEXT("FF8A8D")));
			Stat(TEXT("ARM"), FString::FromInt(FMath::RoundToInt(A->GetArmor())), Hex(TEXT("FFC83D")));
			Stat(TEXT("MR"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(A->GetMagicResist() * 100.f)), Hex(TEXT("9AD7FF")));
			Stat(TEXT("SPD"), FString::Printf(TEXT("%.1f"), A->GetMoveSpeed() / 100.f), Hex(TEXT("7CF0C5")));
			Stat(TEXT("CRIT"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(A->GetCritChance() * 100.f)), Hex(TEXT("FFC83D")));
		}
		const bool bStr = Def.Classification == EKWHeroAttr::Strength;
		const bool bAgi = Def.Classification == EKWHeroAttr::Agility;
		const bool bInt = Def.Classification == EKWHeroAttr::Intelligence;
		Stat(bStr ? TEXT("\u2605STR") : TEXT("STR"), FString::FromInt(FMath::RoundToInt(H->GetStrength())), UKWHeroData::GetAttrColor(EKWHeroAttr::Strength), bStr);
		Stat(bAgi ? TEXT("\u2605AGI") : TEXT("AGI"), FString::FromInt(FMath::RoundToInt(H->GetAgility())), UKWHeroData::GetAttrColor(EKWHeroAttr::Agility), bAgi);
		Stat(bInt ? TEXT("\u2605INT") : TEXT("INT"), FString::FromInt(FMath::RoundToInt(H->GetIntelligence())), UKWHeroData::GetAttrColor(EKWHeroAttr::Intelligence), bInt);
	}

	// ---------- skill row ----------
	D.L = BaseL;
	const float RowX = X0 + 140.f;
	const float SlotS = 62.f, Gap = 9.f;
	const float SY = Y0 + 12.f;
	const float Mana = H->GetMana();
	const int32 SkillPoints = H->GetSkillPoints();
	const FSlateFontInfo KeyF = Font(TEXT("Black"), 8.f);
	const FSlateFontInfo CdF = Font(TEXT("Black"), 15.f, 2.f);
	const FSlateFontInfo SmallF = Font(TEXT("BoldCondensed"), 7.5f, 1.f);
	int32 HoverSlot = INDEX_NONE;
	FBox2f HoverRect(ForceInit);
	HoverSkillSlot = EKWSkillSlot::MAX;
	const FKWUserSettingsData& Settings = GetSettingsData();
	const AKWPlayerController* KWPC = GetKWController();
	const EKWSkillSlot ActiveAimSlot = (KWPC && KWPC->IsTargeting()) ? KWPC->GetTargetingSlot() : ForcedAimSlot;
	for (int32 I = 0; I < 6; ++I)
	{
		const EKWSkillSlot Slot = KWSlotFromIndex(I);
		const FKWSkillDef Sk = H->GetSkillDef(Slot);
		const float X = RowX + I * (SlotS + Gap);
		SkillSlotRects[I] = FBox2f(FVector2f(X, SY), FVector2f(X + SlotS, SY + SlotS));
		const int32 Rank = H->GetSkillRank(Slot);
		const int32 MaxRank = FMath::Max(1, H->GetSkillMaxRank(Slot));
		const bool bLearned = Rank > 0;
		const float Cd = H->GetCooldownRemaining(Slot);
		const float CdTotal = FMath::Max(0.01f, H->GetCooldownDuration(Slot));
		const float Cost = H->GetManaCost(Slot);
		const bool bNoMana = bLearned && Cost > Mana + 0.5f;
		const bool bReady = bLearned && Cd <= 0.f && !bNoMana && !H->IsDead() && !H->IsStunned();
		const FLinearColor SkC = Sk.VfxColor;

		D.L = BaseL;
		// tile: per-hero skill icon drawn full-bleed (fallback to shared Kachi icon / vector glyph), cooldown sweep on top, key label below
		const FSlateBrush* Icon = GetHeroSkillIcon(Def.Id, Slot);
		const float IconCh = 6.f;
		D.Chamfer(X - 2.f, SY - 2.f, SlotS + 4.f, SlotS + 4.f, IconCh + 1.f, IconCh + 1.f, IconCh + 1.f, IconCh + 1.f, bReady ? WithA(SkC, 0.75f) : Hex(TEXT("3B5163"), 0.85f));
		D.Chamfer(X, SY, SlotS, SlotS, IconCh, IconCh, IconCh, IconCh, Hex(TEXT("061420")));
		if (Icon)
		{
			const FLinearColor Tint = !bLearned ? FLinearColor(0.26f, 0.28f, 0.32f, 1.f) : (bNoMana ? FLinearColor(0.5f, 0.62f, 1.f, 1.f) : FLinearColor::White);
			D.TexChamfer(*Icon, X, SY, SlotS, SlotS, IconCh, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), Tint);
		}
		else
		{
			D.ChamferGradV(X, SY, SlotS, SlotS, IconCh, IconCh, IconCh, IconCh, Lerp(SkC, Navy, bLearned ? 0.45f : 0.82f), Hex(TEXT("061420")));
			DrawSkillGlyph(D, Slot, FVector2f(X + SlotS * 0.5f, SY + SlotS * 0.5f + 2.f), SlotS * 0.62f, bLearned ? Light : Hex(TEXT("5C768A")));
		}
		// overlays
		D.L = BaseL + 1;
		if (!bLearned && !Icon)
		{
			D.Chamfer(X, SY, SlotS, SlotS, IconCh, IconCh, IconCh, IconCh, FLinearColor(0.01f, 0.02f, 0.04f, 0.55f));
		}
		else if (bLearned && Cd > 0.f)
		{
			D.SweepRect(X, SY, SlotS, SlotS, Cd / CdTotal, FLinearColor(0.f, 0.02f, 0.05f, 0.74f));
		}
		if (bNoMana)
		{
			D.Chamfer(X, SY, SlotS, SlotS, IconCh, IconCh, IconCh, IconCh, Hex(TEXT("1D4ED8"), 0.30f));
		}
		if (ActiveAimSlot == Slot)
		{
			const float AimPulse = 0.72f + 0.28f * FMath::Sin((float)Now() * 9.f);
			D.ChamferStroke(X - 2.f, SY - 2.f, SlotS + 4.f, SlotS + 4.f, IconCh + 1.f, IconCh + 1.f, IconCh + 1.f, IconCh + 1.f, WithA(Cyan, AimPulse), 2.6f);
		}
		else if (bReady)
		{
			D.ChamferStroke(X, SY, SlotS, SlotS, IconCh, IconCh, IconCh, IconCh, WithA(SkC, 0.95f), 1.6f);
		}
		// level-up badge (direct clickable [+] button above top-right corner; hidden for Spectators)
		const bool bCanLevel = !IsSpectating() && SkillPoints > 0 && H->CanLevelSkill(Slot);
		if (bCanLevel)
		{
			const FVector2f PlusC(X + SlotS - 4.f, SY + 4.f);
			SkillPlusRects[I] = FBox2f(PlusC - FVector2f(14.f, 14.f), PlusC + FVector2f(14.f, 14.f));
			const bool bPlusHover = SkillPlusRects[I].IsInside(MouseRef);
			const float Pulse = bPlusHover ? 1.f : (0.80f + 0.20f * FMath::Sin((float)Now() * 6.f));
			const float Rad = bPlusHover ? 11.5f : 10.f;
			D.L = BaseL + 2;
			D.Disc(PlusC, Rad + 2.f, bPlusHover ? White : WithA(Ink, 0.85f));
			D.Disc(PlusC, Rad, WithA(bPlusHover ? Hex(TEXT("FFF08A")) : Gold, Pulse));
			D.Rect(PlusC.X - 5.5f, PlusC.Y - 1.2f, 11.f, 2.4f, Ink);
			D.Rect(PlusC.X - 1.2f, PlusC.Y - 5.5f, 2.4f, 11.f, Ink);
			D.L = BaseL + 1;
		}
		else
		{
			SkillPlusRects[I] = FBox2f(FVector2f(-1000.f, -1000.f), FVector2f(-1000.f, -1000.f));
		}
		// mana cost pill
		if (Cost > 0.f)
		{
			D.Chamfer(X + SlotS - 26.f, SY + SlotS - 13.f, 26.f, 13.f, 4.f, 0.f, IconCh, 0.f, FLinearColor(0.f, 0.03f, 0.08f, 0.85f));
		}
		// key label + rank pips on one row under the icon
		const float PipX0 = X + 15.f, PipSpan = SlotS - 15.f;
		const float PipW = (PipSpan - (MaxRank - 1) * 3.f) / MaxRank;
		for (int32 R = 0; R < MaxRank; ++R)
		{
			D.Rect(PipX0 + R * (PipW + 3.f), SY + SlotS + 6.f, PipW, 4.f, R < Rank ? Gold : Hex(TEXT("3B5163")));
		}
		// text
		D.L = BaseL + 2;
		D.TextV(SlotKey(Settings, Slot), X + 1.f, SY + SlotS + 8.f, KeyF, bLearned ? Light : Hex(TEXT("7FA6C2")));
		if (Cost > 0.f)
		{
			D.TextV(FString::FromInt(FMath::RoundToInt(Cost)), X + SlotS - 3.f, SY + SlotS - 6.5f, SmallF, bNoMana ? Hex(TEXT("FF6B78")) : Hex(TEXT("7CC4FF")), EAlign::Right);
		}
		if (!bLearned)
		{
			if (bCanLevel)
			{
				D.TextV(TEXT("LEARN"), X + SlotS * 0.5f, SY + SlotS * 0.5f + 2.f, Font(TEXT("Black"), 9.f, 1.f), Gold, EAlign::Center);
			}
			else if (H->GetHeroLevel() < Sk.UnlockLevel)
			{
				D.TextV(FString::Printf(TEXT("LV %d"), Sk.UnlockLevel), X + SlotS * 0.5f, SY + SlotS * 0.5f + 2.f, Font(TEXT("BoldCondensed"), 9.f, 1.f), Silver, EAlign::Center);
			}
		}
		else if (Cd > 0.f)
		{
			D.TextV(Cd >= 1.f ? FString::FromInt(FMath::CeilToInt(Cd)) : FString::Printf(TEXT("%.1f"), FMath::Max(0.1f, Cd)), X + SlotS * 0.5f, SY + SlotS * 0.5f, CdF, White, EAlign::Center);
		}
		if (SkillSlotRects[I].IsInside(MouseRef))
		{
			HoverSlot = I;
			HoverRect = SkillSlotRects[I];
			HoverSkillSlot = Slot;
		}
	}

	// ---------- universal chips (Flash Step / Parry / Recall) ----------
	{
		const EKWSkillSlot Chips[3] = { EKWSkillSlot::FlashStep, EKWSkillSlot::Guard, EKWSkillSlot::Recall };
		const TCHAR* Names[3] = { TEXT("FLASH"), TEXT("PARRY"), TEXT("RECALL") };
		const FLinearColor Cols[3] = { Cyan, Hex(TEXT("FACC15")), Hex(TEXT("7CF0C5")) };
		const float CS = 50.f, CG = 8.f;
		const float CX0 = RowX + 6.f * (SlotS + Gap) + 14.f;
		for (int32 I = 0; I < 3; ++I)
		{
			const float X = CX0 + I * (CS + CG);
			const float Y = SY + 2.f;
			const FBox2f ChipR(FVector2f(X, Y), FVector2f(X + CS, Y + CS));
			if (I == 0)
			{
				FlashChipRect = ChipR;
			}
			const float Cd = H->GetCooldownRemaining(Chips[I]);
			const float CdT = FMath::Max(0.01f, H->GetCooldownDuration(Chips[I]));
			const bool bActive = Chips[I] == EKWSkillSlot::Recall && H->IsRecalling();
			D.L = BaseL;
			const FSlateBrush* ChipIcon = GetSkillIcon(Chips[I]);
			D.Chamfer(X - 1.5f, Y - 1.5f, CS + 3.f, CS + 3.f, 6.f, 6.f, 6.f, 6.f, Cd <= 0.f ? WithA(Cols[I], 0.85f) : Hex(TEXT("3B5163")));
			if (ChipIcon)
			{
				D.TexChamfer(*ChipIcon, X, Y, CS, CS, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
			}
			else
			{
				D.Chamfer(X, Y, CS, CS, 5.f, 5.f, 5.f, 5.f, Hex(TEXT("0A2438"), 0.95f));
				DrawSkillGlyph(D, Chips[I], FVector2f(X + CS * 0.5f, Y + CS * 0.44f), CS * 0.55f, Cd <= 0.f ? Cols[I] : Hex(TEXT("5C768A")));
			}
			D.L = BaseL + 1;
			if (Cd > 0.f)
			{
				D.SweepRect(X, Y, CS, CS, Cd / CdT, FLinearColor(0.f, 0.02f, 0.05f, 0.72f));
			}
			if (bActive)
			{
				D.Rect(X, Y + CS - 4.f, CS * H->GetRecallProgress(), 4.f, Cols[I]);
			}
			D.L = BaseL + 2;
			// key label under the icon (the skill name is in the icon art and the tooltip)
			D.Text(SlotKey(Settings, Chips[I]), X + CS * 0.5f, Y + CS + 4.f, Font(TEXT("Black"), 7.f), Light, EAlign::Center);
			if (Cd > 0.f)
			{
				D.TextV(FString::FromInt(FMath::CeilToInt(Cd)), X + CS * 0.5f, Y + CS * 0.5f, Font(TEXT("Black"), 12.f, 1.f), White, EAlign::Center);
			}
			if (ActiveAimSlot == Chips[I])
			{
				const float AimPulse = 0.72f + 0.28f * FMath::Sin((float)Now() * 9.f);
				D.ChamferStroke(X - 2.f, Y - 2.f, CS + 4.f, CS + 4.f, 6.f, 6.f, 6.f, 6.f, WithA(Cyan, AimPulse), 2.4f);
			}
			if (Settings.bShowTooltips && ChipR.IsInside(MouseRef))
			{
				if (Chips[I] == EKWSkillSlot::FlashStep)
				{
					HoverSkillSlot = EKWSkillSlot::FlashStep;
				}
				// small tooltip: icon + name + cooldown
				const FString Line = FString::Printf(TEXT("[%s]  %s"), *SlotKey(Settings, Chips[I]), Names[I]);
				const FString Sub = Chips[I] == EKWSkillSlot::FlashStep
					? FString::Printf(TEXT("Tap: Blink  ·  Hold: Center Hero  ·  CD %.0fs"), CdT)
					: FString::Printf(TEXT("Cooldown %.0fs%s"), CdT, Cd > 0.f ? *FString::Printf(TEXT("  \u00B7  ready in %.1fs"), Cd) : TEXT("  \u00B7  READY"));
				const float TW = 285.f, TH = 64.f, TX = FMath::Clamp(X - 60.f, 8.f, D.Size.X - TW - 8.f), TY = Y0 - TH - 36.f;
				D.L = BaseL + 3;
				DrawPanel(D, TX, TY, TW, TH, 10.f, Cols[I], false);
				if (ChipIcon)
				{
					D.TexChamfer(*ChipIcon, TX + 10.f, TY + 10.f, 44.f, 44.f, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
				}
				D.L = BaseL + 4;
				D.Text(Line, TX + 64.f, TY + 12.f, Font(TEXT("Black"), 10.f), White);
				D.Text(Sub, TX + 64.f, TY + 34.f, Font(TEXT("Medium"), 7.5f), Hex(TEXT("9AD7FF")));
			}
		}
	}

	// ---------- Limit Break gauge ----------
	const float BarX = RowX, BarW = W - (RowX - X0) - 16.f;
	{
		D.L = BaseL;
		const float LB = FMath::Clamp(H->GetLimitBreak() / 100.f, 0.f, 1.f);
		const bool bFull = LB >= 0.999f;
		const float Y = SY + SlotS + 16.f, Hb = 11.f;
		D.Chamfer(BarX, Y, BarW, Hb, 0.f, 5.f, 0.f, 5.f, Hex(TEXT("061420"), 0.95f));
		D.RectGradH(BarX + 80.f, Y + 2.f, (BarW - 86.f) * LB, Hb - 4.f, Hex(TEXT("AC171B")), bFull ? Hex(TEXT("FFE27A")) : Hex(TEXT("FF5A5F")));
		for (int32 T = 1; T < 10; ++T)
		{
			D.Rect(BarX + 80.f + (BarW - 86.f) * T / 10.f, Y + 2.f, 1.f, Hb - 4.f, FLinearColor(0, 0, 0, 0.55f));
		}
		if (bFull || H->IsLimitBreakActive())
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin((float)Now() * 7.f);
			D.ChamferStroke(BarX, Y, BarW, Hb, 0.f, 5.f, 0.f, 5.f, WithA(Gold, 0.5f + 0.5f * Pulse), 1.4f);
		}
		D.L = BaseL + 2;
		D.TextV(TEXT("LIMIT"), BarX + 6.f, Y + Hb * 0.5f, Font(TEXT("Black"), 7.f), Hex(TEXT("FF8A8D")));
		D.TextV(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(LB * 100.f)), BarX + 74.f, Y + Hb * 0.5f, Font(TEXT("Bold"), 7.f), Light, EAlign::Right);
		if (bFull && !H->IsLimitBreakActive())
		{
			const FVector2f Rs = D.TextV(TEXT("READY  ALT+F"), BarX + BarW - 8.f, Y + Hb * 0.5f, Font(TEXT("Black"), 7.f), Ink, EAlign::Right);
			if (const FSlateBrush* LbIcon = GetSkillIcon(EKWSkillSlot::LimitBurst))
			{
				D.TexChamfer(*LbIcon, BarX + BarW - 8.f - Rs.X - 26.f, Y + Hb * 0.5f - 10.f, 20.f, 20.f, 3.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
			}
		}
	}

	// ---------- HP / MP / XP ----------
	{
		D.L = BaseL;
		const float Y = SY + SlotS + 33.f;
		const float HpH = 20.f, MpH = 12.f;
		const float Hp = H->GetHealth(), MaxHp = FMath::Max(1.f, H->GetMaxHealth());
		const float Pct = FMath::Clamp(Hp / MaxHp, 0.f, 1.f);
		const bool bLow = Pct < 0.35f;
		D.Bar(BarX, Y, BarW, HpH, Pct, bLow ? Hex(TEXT("B91C1C")) : Hex(TEXT("15803D")), bLow ? HpLow : HpGreen, Hex(TEXT("061420"), 0.95f), 5.f);
		const float Sh = FMath::Clamp(H->GetShield() / MaxHp, 0.f, 1.f);
		if (Sh > 0.f)
		{
			const float Sx = BarX + FMath::Min(BarW * Pct, BarW * (1.f - Sh));
			D.Rect(Sx, Y, BarW * Sh, HpH, FLinearColor(0.92f, 0.96f, 1.f, 0.7f));
		}
		const int32 Ticks = FMath::Min(60, FMath::FloorToInt(MaxHp / 250.f));
		for (int32 T = 1; T <= Ticks; ++T)
		{
			const float Tx = BarX + BarW * (T * 250.f / MaxHp);
			if (Tx > BarX + BarW - 2.f) break;
			D.Rect(Tx, Y, (T % 4) == 0 ? 1.4f : 0.8f, (T % 4) == 0 ? HpH : HpH * 0.45f, FLinearColor(0, 0, 0, 0.45f));
		}
		const float Mp = H->GetMana(), MaxMp = FMath::Max(1.f, H->GetMaxMana());
		D.Bar(BarX, Y + HpH + 3.f, BarW, MpH, Mp / MaxMp, Hex(TEXT("1565C0")), Hex(TEXT("38BDF8")), Hex(TEXT("061420"), 0.95f), 4.f);
		const float XpPct = H->GetHeroLevel() >= UKWHeroData::MaxLevel ? 1.f : FMath::Clamp(H->GetXpIntoLevel() / FMath::Max(1.f, H->GetXpForNextLevel()), 0.f, 1.f);
		D.Bar(BarX, Y + HpH + MpH + 6.f, BarW, 5.f, XpPct, Hex(TEXT("B7791F")), XpGold, Hex(TEXT("061420"), 0.95f));

		D.L = BaseL + 2;
		const UKWAttributeSet* A = H->GetAttributes();
		const FSlateFontInfo BarF = Font(TEXT("Bold"), 9.5f, 1.f);
		D.TextV(FString::Printf(TEXT("%s / %s"), *FormatNum(Hp), *FormatNum(MaxHp)), BarX + BarW * 0.5f, Y + HpH * 0.5f, BarF, White, EAlign::Center);
		if (A)
		{
			D.TextV(FString::Printf(TEXT("+%.1f"), A->GetHealthRegen()), BarX + BarW - 8.f, Y + HpH * 0.5f, Font(TEXT("Bold"), 7.5f, 1.f), Hex(TEXT("BBF7D0")), EAlign::Right);
			D.TextV(FString::Printf(TEXT("+%.1f"), A->GetManaRegen()), BarX + BarW - 8.f, Y + HpH + 3.f + MpH * 0.5f, Font(TEXT("Bold"), 6.5f, 1.f), Hex(TEXT("BAE6FD")), EAlign::Right);
		}
		D.TextV(FString::Printf(TEXT("%s / %s"), *FormatNum(Mp), *FormatNum(MaxMp)), BarX + BarW * 0.5f, Y + HpH + 3.f + MpH * 0.5f, Font(TEXT("Bold"), 7.5f, 1.f), White, EAlign::Center);
		if (Sh > 0.f)
		{
			D.TextV(FString::Printf(TEXT("SHIELD %s"), *FormatNum(H->GetShield())), BarX + 8.f, Y + HpH * 0.5f, Font(TEXT("BoldCondensed"), 7.5f, 1.f), White);
		}
		D.TextV(FString::Printf(TEXT("XP %s / %s"), *FormatNum(H->GetXpIntoLevel()), *FormatNum(H->GetXpForNextLevel())), BarX + BarW - 4.f, Y + HpH + MpH + 18.f, Font(TEXT("Medium"), 6.5f), Hex(TEXT("C9A24A")), EAlign::Right);
	}

	// ---------- ribbons above the console ----------
	D.L = BaseL;
	if (H->IsRecalling())
	{
		const float RW = 300.f, RX = D.Size.X * 0.5f - RW * 0.5f, RY = Y0 - 70.f;
		D.Chamfer(RX, RY, RW, 26.f, 8.f, 8.f, 8.f, 8.f, Hex(TEXT("071A29"), 0.9f));
		D.Bar(RX + 10.f, RY + 17.f, RW - 20.f, 5.f, H->GetRecallProgress(), Hex(TEXT("0E7490")), Cyan, Hex(TEXT("0A2438")));
		D.L = BaseL + 2;
		D.Text(TEXT("RECALLING TO BASE"), D.Size.X * 0.5f, RY + 2.f, Font(TEXT("Black"), 8.f), Cyan, EAlign::Center);
		D.L = BaseL;
	}
	if (!IsSpectating() && SkillPoints > 0 && !H->IsDead())
	{
		const FString S = SkillPoints > 1 ? FString::Printf(TEXT("+%d SKILL POINTS  \u00B7  CLICK [+] OR CTRL + Q W E D R F"), SkillPoints) : TEXT("SKILL POINT AVAILABLE  \u00B7  CLICK [+] OR CTRL + Q W E D R F");
		const FSlateFontInfo RF = Font(TEXT("Black"), 8.f);
		const FVector2f Sz = D.Measure(S, RF);
		const float RX = RowX, RY = HdrY - 24.f;
		D.Chamfer(RX + 230.f, RY, Sz.X + 24.f, 18.f, 6.f, 6.f, 0.f, 0.f, WithA(Gold, 0.92f));
		D.L = BaseL + 2;
		D.TextV(S, RX + 242.f, RY + 9.5f, RF, Ink);
		D.L = BaseL;
	}

	// ---------- skill tooltip ----------
	if (Settings.bShowTooltips && HoverSlot != INDEX_NONE)
	{
		const EKWSkillSlot Slot = KWSlotFromIndex(HoverSlot);
		const FKWSkillDef Sk = H->GetSkillDef(Slot);
		const float TW = 340.f, TH = 92.f;
		const float TX0 = FMath::Clamp(HoverRect.Min.X - 20.f, 8.f, D.Size.X - TW - 8.f), TY = Y0 - TH - 36.f;
		D.L = BaseL + 3;
		DrawPanel(D, TX0, TY, TW, TH, 10.f, Sk.VfxColor, false);
		if (const FSlateBrush* TipIcon = GetHeroSkillIcon(Def.Id, Slot))
		{
			D.TexChamfer(*TipIcon, TX0 + 10.f, TY + 12.f, 64.f, 64.f, 6.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
		}
		const float TX = TX0 + 74.f;
		D.L = BaseL + 4;
		D.Text(FString::Printf(TEXT("[%s]  %s"), *SlotKey(Settings, Slot), *Sk.DisplayName.ToString()), TX + 12.f, TY + 8.f, Font(TEXT("Black"), 10.f), White);
		D.Text(FString::Printf(TEXT("Rank %d / %d"), H->GetSkillRank(Slot), H->GetSkillMaxRank(Slot)), TX0 + TW - 12.f, TY + 10.f, Font(TEXT("Bold"), 7.5f), Gold, EAlign::Right);
		const float Dmg = Sk.BaseDamage + Sk.DamagePerRank * FMath::Max(0, H->GetSkillRank(Slot) - 1);
		D.Text(FString::Printf(TEXT("Mana %d   \u00B7   Cooldown %.1fs   \u00B7   Range %.1f m"), FMath::RoundToInt(H->GetManaCost(Slot)), H->ComputeCooldown(Slot), Sk.Range), TX + 12.f, TY + 32.f, Font(TEXT("Medium"), 7.5f), Hex(TEXT("9AD7FF")));
		if (Dmg > 0.f)
		{
			D.Text(FString::Printf(TEXT("%s damage %d  \u00B7  radius %.1f m"), Sk.DamageType == EKWDamageType::Magical ? TEXT("Magical") : (Sk.DamageType == EKWDamageType::Pure ? TEXT("Pure") : TEXT("Physical")), FMath::RoundToInt(Dmg), Sk.Radius), TX + 12.f, TY + 50.f, Font(TEXT("Medium"), 7.5f), Light);
		}
		FString Extra;
		if (Sk.Stun > 0.f) Extra += FString::Printf(TEXT("Stun %.1fs  "), Sk.Stun);
		if (Sk.ShieldAmount > 0.f) Extra += FString::Printf(TEXT("Shield %d  "), FMath::RoundToInt(Sk.ShieldAmount));
		if (Sk.HealAmount > 0.f) Extra += FString::Printf(TEXT("Heal %d  "), FMath::RoundToInt(Sk.HealAmount));
		if (Sk.AwakeningDuration > 0.f) Extra += FString::Printf(TEXT("Awakening %.0fs  "), Sk.AwakeningDuration);
		if (Sk.Knockback > 0.f) Extra += FString::Printf(TEXT("Knockback %.1f m"), Sk.Knockback);
		D.Text(Extra.IsEmpty() ? FString(TEXT("Unlocks at level ")) + FString::FromInt(Sk.UnlockLevel) : Extra, TX + 12.f, TY + 68.f, Font(TEXT("Medium"), 7.5f), Hex(TEXT("8FB3CC")));
	}
	D.L = BaseL;
}

// ------------------------------------------------------------------------------------------------------ inventory

void AKWHUD::PaintInventory(FKWDraw& D)
{
	AKWHeroCharacter* H = GetViewHero();
	UKWItemComponent* Items = H ? H->GetItems() : nullptr;
	const int32 BaseL = D.L;
	const float ConsoleW = 830.f;
	const float X0 = FMath::RoundToFloat(D.Size.X * 0.5f + ConsoleW * 0.5f + 10.f);
	const float W = 236.f, Hh = 172.f;
	const float Y0 = D.Size.Y - Hh - 10.f;
	DrawPanel(D, X0, Y0, W, Hh, 14.f, Gold);

	const float S = 56.f, G = 8.f;
	const float GX = X0 + 14.f, GY = Y0 + 12.f;
	const FSlateFontInfo SymF = Font(TEXT("Black"), 10.f, 1.f);
	const FKWUserSettingsData& Settings = GetSettingsData();
	const FKWItemDef* HoverDef = nullptr;
	int32 HoverSlotIdx = INDEX_NONE;
	float HoverX = 0.f;
	for (int32 I = 0; I < 6; ++I)
	{
		const float X = GX + (I % 3) * (S + G);
		const float Y = GY + (I / 3) * (S + G);
		InventorySlotRects[I] = FBox2f(FVector2f(X, Y), FVector2f(X + S, Y + S));
		const FName Id = Items ? Items->GetItemInSlot(I) : NAME_None;
		const FKWItemDef* Def = Id.IsNone() ? nullptr : UKWItemData::Find(Id);
		const bool bSlotHov = InventorySlotRects[I].IsInside(MouseRef);
		if (Def && bSlotHov)
		{
			HoverDef = Def;
			HoverSlotIdx = I;
			HoverX = X;
		}
		D.L = BaseL;
		if (Def)
		{
			D.ChamferGradV(X, Y, S, S, 7.f, 2.f, 7.f, 2.f, Lerp(Def->Color, Navy, 0.35f), Hex(TEXT("061420")));
			const FSlateBrush* IconB = GetItemIcon(Def->Id);
			if (IconB)
			{
				D.L = BaseL + 1;
				D.TexChamfer(*IconB, X + 1.5f, Y + 1.5f, S - 3.f, S - 3.f, 6.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
			}
			D.L = BaseL + 1;
			D.ChamferStroke(X, Y, S, S, 7.f, 2.f, 7.f, 2.f, bSlotHov ? Gold : WithA(Def->Color, 0.92f), bSlotHov ? 1.8f : 1.3f);
			const float Cd = Items->GetSlotCooldownRemaining(I);
			if (Cd > 0.f)
			{
				D.SweepRect(X, Y, S, S, Cd / FMath::Max(0.01f, Items->GetSlotCooldownDuration(I)), FLinearColor(0.f, 0.02f, 0.05f, 0.7f));
			}
			D.L = BaseL + 2;
			if (!IconB)
			{
				D.TextV(Def->Symbol.IsEmpty() ? Def->Id.ToString().Left(3).ToUpper() : Def->Symbol, X + S * 0.5f, Y + S * 0.48f, SymF, White, EAlign::Center);
			}
			const int32 Ch = Items->GetSlotCharges(I);
			if (Ch > 0)
			{
				D.Text(FString::FromInt(Ch), X + S - 5.f, Y + S - 16.f, Font(TEXT("Black"), 8.f, 1.f), Gold, EAlign::Right);
			}
			if (Cd > 0.f)
			{
				D.TextV(FString::FromInt(FMath::CeilToInt(Cd)), X + S * 0.5f, Y + S * 0.5f, Font(TEXT("Black"), 13.f, 1.f), White, EAlign::Center);
			}
		}
		else
		{
			D.Chamfer(X, Y, S, S, 7.f, 2.f, 7.f, 2.f, Hex(TEXT("061420"), 0.8f));
			D.ChamferStroke(X, Y, S, S, 7.f, 2.f, 7.f, 2.f, Hex(TEXT("22618A"), 0.55f), 1.f);
		}
		D.L = BaseL + 2;
		D.Text(FKWUserSettingsData::KeyShortLabel(Settings.ItemKeys[I]), X + 4.f, Y + 3.f, Font(TEXT("Black"), 6.5f, 1.f), Hex(TEXT("D8EEF9")));
	}

	// gold + shop button (or read-only SPECTATING pill for Spectators)
	D.L = BaseL;
	const float RowY = GY + 2.f * (S + G) + 4.f;
	const bool bSpec = IsSpectating();
	DrawGoldCoin(D, FVector2f(GX + 10.f, RowY + 14.f), 9.f);
	const bool bInRange = Items && Items->IsInShopRange();
	if (bSpec)
	{
		ShopButtonRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		const float BadgeX = X0 + W - 102.f;
		D.Chamfer(BadgeX, RowY + 2.f, 88.f, 24.f, 7.f, 0.f, 7.f, 0.f, Hex(TEXT("3B0764"), 0.92f));
		D.ChamferStroke(BadgeX, RowY + 2.f, 88.f, 24.f, 7.f, 0.f, 7.f, 0.f, Hex(TEXT("C084FC"), 0.85f), 1.1f);
		D.L = BaseL + 2;
		D.TextV(Items ? FormatNum(Items->GetGold()) : TEXT("0"), GX + 25.f, RowY + 14.f, Font(TEXT("Black"), 13.f), Gold);
		D.TextV(TEXT("SPECTATING"), BadgeX + 44.f, RowY + 14.f, Font(TEXT("Black"), 7.6f), Hex(TEXT("E9D5FF")), EAlign::Center);
	}
	else
	{
		ShopButtonRect = FBox2f(FVector2f(X0 + W - 96.f, RowY + 2.f), FVector2f(X0 + W - 14.f, RowY + 26.f));
		const bool bHover = ShopButtonRect.IsInside(MouseRef);
		D.Chamfer(ShopButtonRect.Min.X, ShopButtonRect.Min.Y, 82.f, 24.f, 7.f, 0.f, 7.f, 0.f, bShopOpen ? Gold : (bHover ? Hex(TEXT("E11D24")) : Red));
		if (bInRange)
		{
			D.Disc(FVector2f(ShopButtonRect.Min.X + 10.f, ShopButtonRect.Min.Y + 12.f), 3.5f, Emerald);
		}
		D.L = BaseL + 2;
		D.TextV(Items ? FormatNum(Items->GetGold()) : TEXT("0"), GX + 25.f, RowY + 14.f, Font(TEXT("Black"), 13.f), Gold);
		D.TextV(FString::Printf(TEXT("SHOP %s"), *FKWUserSettingsData::KeyShortLabel(Settings.ShopKey)), ShopButtonRect.Min.X + 46.f, RowY + 14.f, Font(TEXT("Black"), 8.5f), bShopOpen ? Ink : White, EAlign::Center);
	}

	// item tooltip (hover)
	if (Settings.bShowTooltips && HoverDef)
	{
		const FString Stats = KWItemStatLine(HoverDef->Stats);
		const FString Desc = HoverDef->Description.ToString();
		const FString Active = HoverDef->ActiveId.IsNone() ? FString() : FString::Printf(TEXT("ACTIVE  \u00B7  key %s  \u00B7  %.0fs cooldown"), *FKWUserSettingsData::KeyShortLabel(Settings.ItemKeys[FMath::Clamp(HoverSlotIdx, 0, 5)]), HoverDef->ActiveCooldown);
		const int32 Refund = Items ? Items->GetSellValue(HoverSlotIdx) : FMath::RoundToInt(HoverDef->Cost * UKWItemData::SellRefund);
		const FString SellHint = bSpec ? FString()
			: (bInRange
				? FString::Printf(TEXT("RIGHT-CLICK TO SELL  (+%s g · 70%%)"), *FormatNum((float)Refund))
				: FString::Printf(TEXT("Return to base to sell  (+%s g · 70%%)"), *FormatNum((float)Refund)));
		const FSlateFontInfo BodyF = Font(TEXT("Medium"), 7.5f);
		float TW = 290.f;
		TW = FMath::Max(TW, D.Measure(Stats, BodyF).X + 24.f);
		TW = FMath::Max(TW, D.Measure(Desc, BodyF).X + 24.f);
		if (!SellHint.IsEmpty()) { TW = FMath::Max(TW, D.Measure(SellHint, BodyF).X + 24.f); }
		TW = FMath::Min(TW, 520.f);
		const float TH = (SellHint.IsEmpty() ? 42.f : 58.f) + (Stats.IsEmpty() ? 0.f : 17.f) + (Desc.IsEmpty() ? 0.f : 17.f) + (Active.IsEmpty() ? 0.f : 17.f);
		const float TX = FMath::Clamp(HoverX - 20.f, 8.f, D.Size.X - TW - 8.f), TY = Y0 - TH - 10.f;
		D.L = BaseL + 3;
		DrawPanel(D, TX, TY, TW, TH, 10.f, HoverDef->Color, false);
		D.L = BaseL + 4;
		D.Text(HoverDef->DisplayName.ToString(), TX + 12.f, TY + 9.f, Font(TEXT("Black"), 10.f), White);
		D.Text(FString::Printf(TEXT("%s g"), *FormatNum((float)HoverDef->Cost)), TX + TW - 12.f, TY + 11.f, Font(TEXT("Bold"), 8.f), Gold, EAlign::Right);
		float Ly = TY + 30.f;
		if (!Stats.IsEmpty()) { D.Text(Stats, TX + 12.f, Ly, BodyF, Hex(TEXT("9AD7FF"))); Ly += 17.f; }
		if (!Active.IsEmpty()) { D.Text(Active, TX + 12.f, Ly, BodyF, Emerald); Ly += 17.f; }
		if (!Desc.IsEmpty()) { D.Text(Desc, TX + 12.f, Ly, BodyF, Hex(TEXT("8FB3CC"))); Ly += 17.f; }
		if (!SellHint.IsEmpty()) { D.Text(SellHint, TX + 12.f, Ly, Font(TEXT("Bold"), 7.5f), bInRange ? Gold : Hex(TEXT("FF8A8D"))); }
	}
	D.L = BaseL;
}

// ------------------------------------------------------------------------------------------- top-left hero / target card

void AKWHUD::PaintHeroCard(FKWDraw& D)
{
	AKWHeroCharacter* H = GetViewHero();
	const int32 BaseL = D.L;
	const float X = 14.f, Y = 14.f;
	SpecPrevRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	SpecNextRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	SpecFollowRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	SpecFreeRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	SpecCenterRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

	if (IsSpectating())
	{
		const AKWPlayerController* KWPC = GetKWController();
		const bool bFollowing = KWPC && KWPC->IsSpectatorFollowing();
		const float W = 368.f, Hh = 108.f;
		HeroCardRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + Hh));
		const FLinearColor SpecCol = Hex(TEXT("A855F7"));
		const float Pulse = 0.6f + 0.4f * FMath::Sin((float)Now() * 4.5f);
		DrawPanel(D, X, Y, W, Hh, 11.f, SpecCol, false);
		D.Rect(X, Y + 12.f, 3.5f, Hh - 24.f, SpecCol);
		// Live pulsing broadcast dot
		D.Disc(FVector2f(X + 18.f, Y + 15.f), 5.f, WithA(SpecCol, 0.30f * Pulse));
		D.Disc(FVector2f(X + 18.f, Y + 15.f), 3.2f, WithA(Hex(TEXT("E879F9")), Pulse));
		// Camera mode status badge top-right
		const FLinearColor ModeC = bFollowing ? Cyan : Emerald;
		D.Chamfer(X + W - 92.f, Y + 6.f, 82.f, 18.f, 4.f, 2.f, 4.f, 2.f, WithA(ModeC, 0.22f));
		D.ChamferStroke(X + W - 92.f, Y + 6.f, 82.f, 18.f, 4.f, 2.f, 4.f, 2.f, ModeC, 1.1f);
		// Watched hero summary strip
		if (H)
		{
			DrawPortrait(D, H, X + 12.f, Y + 28.f, 26.f, 4.f);
			D.L = BaseL + 1;
			D.ChamferStroke(X + 12.f, Y + 28.f, 26.f, 26.f, 4.f, 4.f, 4.f, 4.f, H->GetTeam() == KWTeam::Red ? KWUI::Red : Blue, 1.4f);
		}
		// 5 Spectator camera buttons: PREV | NEXT | FOLLOW | FREE CAM | ARENA
		const float BtnY = Y + 60.f, BtnH = 24.f, Gap = 4.f;
		const float BtnWs[5] = { 62.f, 62.f, 68.f, 76.f, 60.f };
		const TCHAR* BtnLbls[5] = { TEXT("\u25C0 PREV"), TEXT("NEXT \u25B6"), TEXT("FOLLOW"), TEXT("FREE CAM"), TEXT("ARENA") };
		FBox2f* BtnRects[5] = { &SpecPrevRect, &SpecNextRect, &SpecFollowRect, &SpecFreeRect, &SpecCenterRect };
		float Bx = X + 12.f;
		for (int32 I = 0; I < 5; ++I)
		{
			const FBox2f R(FVector2f(Bx, BtnY), FVector2f(Bx + BtnWs[I], BtnY + BtnH));
			*BtnRects[I] = R;
			const bool bHov = R.IsInside(MouseRef);
			const bool bAct = (I == 2 && bFollowing) || (I == 3 && !bFollowing);
			const FLinearColor AC = I == 2 ? Cyan : (I == 3 ? Emerald : SpecCol);
			D.L = BaseL + 1;
			D.Chamfer(Bx, BtnY, BtnWs[I], BtnH, 4.f, 2.f, 4.f, 2.f,
				bAct ? WithA(AC, 0.30f) : (bHov ? Hex(TEXT("22618A"), 0.72f) : Hex(TEXT("0B2133"), 0.92f)));
			D.ChamferStroke(Bx, BtnY, BtnWs[I], BtnH, 4.f, 2.f, 4.f, 2.f,
				bAct ? AC : (bHov ? White : Hex(TEXT("22618A"), 0.65f)), bAct ? 1.4f : 1.f);
			D.L = BaseL + 2;
			D.TextV(BtnLbls[I], Bx + BtnWs[I] * 0.5f, BtnY + BtnH * 0.5f, Font(TEXT("Black"), 7.0f), (bAct || bHov) ? White : Silver, EAlign::Center);
			Bx += BtnWs[I] + Gap;
		}
		D.L = BaseL + 2;
		D.TextV(TEXT("SPECTATOR MODE"), X + 28.f, Y + 15.f, Font(TEXT("Black"), 8.6f), Hex(TEXT("E9D5FF")));
		D.TextV(bFollowing ? TEXT("FOLLOWING") : TEXT("FREE CAM"), X + W - 51.f, Y + 15.f, Font(TEXT("Black"), 7.0f), ModeC, EAlign::Center);
		if (H)
		{
			const FLinearColor TC = H->GetTeam() == KWTeam::Red ? Hex(TEXT("FF6B70")) : Hex(TEXT("5AB8FF"));
			D.TextV(FString::Printf(TEXT("%s  \u00B7  %s"), *H->GetDisplayName().ToString(), H->GetTeam() == KWTeam::Red ? TEXT("RED") : TEXT("BLUE")),
				X + 44.f, Y + 41.f, Font(TEXT("Black"), 8.5f), White);
			D.TextV(FString::Printf(TEXT("LV %d   %d/%d/%d"), H->GetHeroLevel(), H->Kills, H->Deaths, H->Assists),
				X + W - 12.f, Y + 41.f, Font(TEXT("Bold"), 7.6f), TC, EAlign::Right);
		}
		else
		{
			D.TextV(TEXT("Click any hero or press 1-9 to inspect"), X + 14.f, Y + 41.f, Font(TEXT("Medium"), 7.8f), Silver);
		}
		D.Text(TEXT("1-9 Heroes  \u00B7  Space Follow  \u00B7  WASD Pan  \u00B7  Wheel Zoom  \u00B7  Tab Board"),
			X + 12.f, Y + 90.f, Font(TEXT("Medium"), 6.6f), Hex(TEXT("8FB3CC")));
		D.L = BaseL;
		return;
	}
	if (H)
	{
		const float W = 250.f, Hh = 62.f;
		HeroCardRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + Hh));
		DrawPanel(D, X, Y, W, Hh, 10.f, H->GetTeam() == KWTeam::Blue ? Blue : Red, false);
		if (HeroCardRect.IsInside(MouseRef))
		{
			D.ChamferStroke(X, Y, W, Hh, 10.f, 5.f, 10.f, 5.f, WithA(Cyan, 0.8f), 1.4f);
		}
		DrawPortrait(D, H, X + 8.f, Y + 8.f, 46.f, 6.f);
		D.Chamfer(X + 8.f, Y + 8.f, 18.f, 12.f, 0.f, 0.f, 4.f, 0.f, Gold);
		const float BX = X + 62.f, BW = W - 72.f;
		D.Bar(BX, Y + 34.f, BW, 7.f, H->GetHealthPct(), Hex(TEXT("15803D")), HpGreen, Hex(TEXT("061420")));
		D.Bar(BX, Y + 44.f, BW, 4.f, H->GetMaxMana() > 0.f ? H->GetMana() / H->GetMaxMana() : 0.f, Hex(TEXT("1565C0")), Hex(TEXT("38BDF8")), Hex(TEXT("061420")));
		D.L = BaseL + 2;
		D.TextV(FKWUserSettingsData::KeyShortLabel(GetSettingsData().CenterHeroKey), X + 17.f, Y + 14.f, Font(TEXT("Black"), 6.5f), Ink, EAlign::Center);
		D.Text(FString::Printf(TEXT("%s"), *H->GetDisplayName().ToString()), BX, Y + 8.f, Font(TEXT("Black"), 9.f), White);
		D.Text(FString::Printf(TEXT("LV %d"), H->GetHeroLevel()), X + W - 10.f, Y + 9.f, Font(TEXT("Bold"), 7.5f), Gold, EAlign::Right);
		D.Text(FString::Printf(TEXT("%d / %d / %d"), H->Kills, H->Deaths, H->Assists), BX, Y + 21.f, Font(TEXT("Bold"), 7.5f), Hex(TEXT("9AD7FF")));
		// buffs
		float Bx = BX + 64.f;
		auto Buff = [&](const TCHAR* Label, const FLinearColor& C)
		{
			const FSlateFontInfo BF = Font(TEXT("Black"), 6.f);
			const FVector2f Sz = D.Measure(Label, BF);
			D.L = BaseL + 1;
			D.Chamfer(Bx, Y + 21.f, Sz.X + 8.f, 11.f, 3.f, 0.f, 3.f, 0.f, C);
			D.L = BaseL + 2;
			D.TextV(Label, Bx + 4.f, Y + 26.5f, BF, Ink);
			Bx += Sz.X + 11.f;
		};
		if (H->IsAwakened()) Buff(TEXT("AWAKENED"), Cyan);
		if (AKWBossDropItem::HasAegisRevive(H)) Buff(TEXT("AEGIS"), Gold);
		if (H->GetOverdriveRemaining() > 0.f) Buff(TEXT("OVERDRIVE"), Gold);
		if (H->IsLimitBreakActive()) Buff(TEXT("LIMIT"), Hex(TEXT("FF5A5F")));
		if (H->IsStunned()) Buff(TEXT("STUN"), Hex(TEXT("FF3B4E")));
		if (H->IsInFountain()) Buff(TEXT("FOUNTAIN"), Emerald);
		D.L = BaseL;
	}

	// target inspection drawer (LMB-selected unit other than the hero)
	const AKWPlayerController* PC = GetKWController();
	const AKWUnitBase* Sel = PC ? PC->GetSelectedUnit() : nullptr;
	if (Sel && Sel != H && !Sel->IsDead())
	{
		const float TY = Y + 72.f, W = 250.f, Hh = 70.f;
		const bool bFriend = IsFriendly(Sel);
		DrawPanel(D, X, TY, W, Hh, 10.f, bFriend ? HpGreen : HpLow, false);
		const AKWHeroCharacter* SH = Cast<AKWHeroCharacter>(Sel);
		float BX = X + 12.f;
		if (SH)
		{
			DrawPortrait(D, SH, X + 8.f, TY + 8.f, 46.f, 6.f);
			BX = X + 62.f;
		}
		const float BW = X + W - 10.f - BX;
		D.Bar(BX, TY + 30.f, BW, 8.f, Sel->GetHealthPct(), bFriend ? Hex(TEXT("15803D")) : Hex(TEXT("B91C1C")), bFriend ? HpGreen : Hex(TEXT("EF4444")), Hex(TEXT("061420")));
		if (Sel->GetMaxMana() > 0.f)
		{
			D.Bar(BX, TY + 41.f, BW, 4.f, Sel->GetMana() / Sel->GetMaxMana(), Hex(TEXT("1565C0")), Hex(TEXT("38BDF8")), Hex(TEXT("061420")));
		}
		D.L = BaseL + 2;
		D.Text(Sel->GetDisplayName().ToString(), BX, TY + 9.f, Font(TEXT("Black"), 9.f), bFriend ? White : Hex(TEXT("FFC9CB")));
		D.Text(FString::Printf(TEXT("LV %d"), Sel->GetUnitLevel()), X + W - 10.f, TY + 10.f, Font(TEXT("Bold"), 7.5f), Gold, EAlign::Right);
		if (const UKWAttributeSet* A = Sel->GetAttributes())
		{
			D.Text(FString::Printf(TEXT("%s / %s   ATK %d   ARM %d   MR %d%%"), *FormatNum(Sel->GetHealth()), *FormatNum(Sel->GetMaxHealth()),
				FMath::RoundToInt(A->GetAttackDamage()), FMath::RoundToInt(A->GetArmor()), FMath::RoundToInt(A->GetMagicResist() * 100.f)),
				BX, TY + 50.f, Font(TEXT("Medium"), 6.8f), Hex(TEXT("9AD7FF")));
		}
		D.L = BaseL;
	}
}

// ----------------------------------------------------------------------------------------- recommended PC build guide

void AKWHUD::PaintBuildGuide(FKWDraw& D)
{
	AKWHeroCharacter* H = GetViewHero();
	if (!H || IsSpectating())
	{
		BuildGuidePanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		BuildGuideToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		BuildGuideCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		BuildGuideRowRects.Reset();
		BuildGuideRowIds.Reset();
		return;
	}

	const int32 BaseL = D.L;
	UKWItemComponent* Items = H->GetItems();
	const FKWHeroClassDef CDef = H->GetClassDef();
	const FLinearColor AttrCol = UKWHeroData::GetAttrColor(CDef.Classification);
	const TArray<FKWBuildGuideStage>& Stages = UKWItemData::GetRecommendedBuildStages(CDef.Id);
	const bool bInRange = Items && Items->IsInShopRange();
	const bool bDead = H->IsDead();
	const float Pulse = 0.58f + 0.42f * FMath::Sin((float)Now() * 5.0f);

	bool bAnyBuyReady = false;
	int32 TotalItems = 0;
	for (const FKWBuildGuideStage& Stage : Stages)
	{
		for (const FName& Id : Stage.ItemIds)
		{
			if (!UKWItemData::Find(Id)) continue;
			++TotalItems;
			if (Items && !Items->HasItemOrUpgrade(Id) && Items->CanBuyItem(Id))
			{
				bAnyBuyReady = true;
			}
		}
	}

	// Dock neatly on the left side right above the tactical minimap (Y = 806 on 1080p) and well clear of the top-left hero card.
	const float MinimapTop = GetSettingsData().bShowMinimap ? (D.Size.Y - 274.f) : (D.Size.Y - 20.f);
	const float GX = 14.f;

	if (!bBuildGuideOpen)
	{
		BuildGuidePanelRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		BuildGuideCloseRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		BuildGuideRowRects.Reset();
		BuildGuideRowIds.Reset();

		const float GW = bAnyBuyReady ? 194.f : 122.f;
		const float GH = 26.f;
		const float GY = MinimapTop - GH - 8.f;
		BuildGuideToggleRect = FBox2f(FVector2f(GX, GY), FVector2f(GX + GW, GY + GH));
		const bool bHov = BuildGuideToggleRect.IsInside(MouseRef);
		const FLinearColor Accent = bAnyBuyReady ? Emerald : AttrCol;

		D.L = BaseL;
		D.ChamferGradV(GX, GY, GW, GH, 7.f, 3.f, 7.f, 3.f,
			bHov ? Hex(TEXT("1C4666"), 0.95f) : Hex(TEXT("0B2336"), 0.92f), Hex(TEXT("061420"), 0.96f));
		D.Rect(GX, GY + 5.f, 3.f, GH - 10.f, Accent);
		D.ChamferStroke(GX, GY, GW, GH, 7.f, 3.f, 7.f, 3.f, bHov ? White : WithA(Accent, bAnyBuyReady ? (0.65f + 0.35f * Pulse) : 0.8f), 1.3f);
		D.Disc(FVector2f(GX + 13.f, GY + GH * 0.5f), 3.4f, bAnyBuyReady ? WithA(Emerald, Pulse) : AttrCol);
		D.L = BaseL + 1;
		D.TextV(TEXT("BUILD GUIDE"), GX + 23.f, GY + GH * 0.5f, Font(TEXT("Black"), 7.6f), White);
		if (bAnyBuyReady)
		{
			D.TextV(TEXT("BUY READY"), GX + GW - 10.f, GY + GH * 0.5f, Font(TEXT("Black"), 7.0f), WithA(Emerald, 0.75f + 0.25f * Pulse), EAlign::Right);
		}
		D.L = BaseL;
		return;
	}

	BuildGuideToggleRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	BuildGuideRowRects.Reset();
	BuildGuideRowIds.Reset();

	const float GW = 286.f;
	const float HeaderH = 34.f;
	const float StageHdrH = 17.f;
	const float RowH = 36.f;
	const float FooterH = 21.f;
	const float TotalH = HeaderH + Stages.Num() * (StageHdrH + 2.f) + TotalItems * RowH + FooterH + 10.f;
	const float GY = FMath::Max(166.f, MinimapTop - TotalH - 10.f);
	BuildGuidePanelRect = FBox2f(FVector2f(GX, GY), FVector2f(GX + GW, GY + TotalH));

	D.L = BaseL;
	DrawPanel(D, GX, GY, GW, TotalH, 10.f, AttrCol, false);
	D.Rect(GX, GY + 10.f, 3.f, TotalH - 20.f, AttrCol);

	// Header: Title + Hero Class Tag + [X] Minimize button
	BuildGuideCloseRect = FBox2f(FVector2f(GX + GW - 28.f, GY + 7.f), FVector2f(GX + GW - 8.f, GY + 27.f));
	const bool bCloseHov = BuildGuideCloseRect.IsInside(MouseRef);
	D.L = BaseL + 1;
	D.Chamfer(BuildGuideCloseRect.Min.X, BuildGuideCloseRect.Min.Y, 20.f, 20.f, 4.f, 4.f, 4.f, 4.f,
		bCloseHov ? KWUI::Red : Hex(TEXT("0A2438"), 0.92f));
	D.Line(BuildGuideCloseRect.GetCenter() + FVector2f(-4.5f, -4.5f), BuildGuideCloseRect.GetCenter() + FVector2f(4.5f, 4.5f), White, 1.6f);
	D.Line(BuildGuideCloseRect.GetCenter() + FVector2f(4.5f, -4.5f), BuildGuideCloseRect.GetCenter() + FVector2f(-4.5f, 4.5f), White, 1.6f);
	D.Rect(GX + 10.f, GY + HeaderH - 1.f, GW - 20.f, 1.f, WithA(AttrCol, 0.55f));

	// Classification micro-badge right beside title
	D.Chamfer(GX + 10.f, GY + 8.f, 26.f, 17.f, 3.f, 0.f, 3.f, 0.f, AttrCol);
	D.L = BaseL + 2;
	D.TextV(UKWHeroData::GetAttrShort(CDef.Classification), GX + 23.f, GY + 16.5f, Font(TEXT("Black"), 6.4f), Ink, EAlign::Center);
	D.Text(TEXT("RECOMMENDED PC BUILD"), GX + 41.f, GY + 6.f, Font(TEXT("Black"), 8.0f), White);
	D.Text(FString::Printf(TEXT("%s  \u00B7  %s"), *CDef.DisplayName.ToString().ToUpper(),
		bDead ? TEXT("DEAD SHOP") : (bInRange ? TEXT("SHOP READY") : TEXT("BASE SHOP"))),
		GX + 41.f, GY + 19.f, Font(TEXT("Bold"), 6.3f), bDead ? Cyan : (bInRange ? Emerald : Hex(TEXT("8FB3CC"))));

	// 3-Stage Build Progression Rows
	static const FLinearColor StageCols[3] = {
		Hex(TEXT("FACC15")), // Stage 1: Starter Parts
		Hex(TEXT("38BDF8")), // Stage 2: Mid-Range T2
		Hex(TEXT("E879F9"))  // Stage 3: Flagship T3
	};
	const FKWItemDef* HoverDef = nullptr;
	float HoverRowY = GY;
	const bool bMouseOverShop = bShopOpen && ShopPanelRect.IsInside(MouseRef);

	float CurY = GY + HeaderH + 4.f;
	for (int32 SIdx = 0; SIdx < Stages.Num(); ++SIdx)
	{
		const FKWBuildGuideStage& Stage = Stages[SIdx];
		const FLinearColor SCol = StageCols[FMath::Clamp(SIdx, 0, 2)];
		D.L = BaseL;
		D.RectGradH(GX + 8.f, CurY, GW - 16.f, StageHdrH, WithA(SCol, 0.22f), WithA(SCol, 0.02f));
		D.Rect(GX + 8.f, CurY + 3.f, 2.5f, StageHdrH - 6.f, SCol);
		D.L = BaseL + 2;
		D.TextV(Stage.StageTitle, GX + 15.f, CurY + StageHdrH * 0.5f, Font(TEXT("Black"), 6.6f), SCol);
		CurY += StageHdrH + 2.f;

		for (const FName& ItemId : Stage.ItemIds)
		{
			const FKWItemDef* Def = UKWItemData::Find(ItemId);
			if (!Def) continue;

			const FBox2f RowR(FVector2f(GX + 8.f, CurY), FVector2f(GX + GW - 8.f, CurY + RowH - 3.f));
			BuildGuideRowRects.Add(RowR);
			BuildGuideRowIds.Add(ItemId);

			const bool bRowHov = !bMouseOverShop && RowR.IsInside(MouseRef);
			if (bRowHov)
			{
				HoverDef = Def;
				HoverRowY = CurY;
			}
			const bool bOwned = Items && Items->HasItemOrUpgrade(ItemId);
			const int32 Cost = Items ? Items->GetPurchaseCost(ItemId) : Def->Cost;
			const bool bHasDiscount = !bOwned && Def->IsFusion() && Cost < Def->Cost;
			const bool bCanBuy = !bOwned && Items && Items->CanBuyItem(ItemId);
			const bool bAfford = Items && (Items->GetGold() + 0.01f >= (float)Cost);

			D.L = BaseL;
			const FLinearColor Bg = bOwned
				? Hex(TEXT("092820"), 0.58f)
				: (bCanBuy
					? (bRowHov ? WithA(bHasDiscount ? Cyan : Emerald, 0.34f) : Hex(TEXT("0E3142"), 0.86f))
					: (bRowHov ? Hex(TEXT("1A3C57"), 0.72f) : Hex(TEXT("081C2C"), 0.72f)));
			D.Rect(RowR.Min.X, RowR.Min.Y, RowR.GetSize().X, RowR.GetSize().Y, Bg);
			if (bOwned)
			{
				D.Rect(RowR.Min.X, RowR.Min.Y, 2.5f, RowR.GetSize().Y, Emerald);
			}
			else if (bCanBuy)
			{
				D.Rect(RowR.Min.X, RowR.Min.Y, 3.f, RowR.GetSize().Y, bHasDiscount ? Cyan : Emerald);
				D.ChamferStroke(RowR.Min.X, RowR.Min.Y, RowR.GetSize().X, RowR.GetSize().Y, 2.f, 2.f, 2.f, 2.f,
					WithA(bHasDiscount ? Cyan : Emerald, bRowHov ? 0.98f : (0.50f + 0.35f * Pulse)), 1.1f);
			}
			else if (bRowHov)
			{
				D.Rect(RowR.Min.X, RowR.Min.Y, 2.5f, RowR.GetSize().Y, Gold);
			}

			// Item icon (27x27)
			const float Is = 27.f;
			const float Ix = RowR.Min.X + 6.f, Iy = RowR.Min.Y + 3.f;
			D.ChamferGradV(Ix, Iy, Is, Is, 4.f, 2.f, 4.f, 2.f, Lerp(Def->Color, Navy, 0.35f), Hex(TEXT("061420")));
			if (const FSlateBrush* IconB = GetItemIcon(Def->Id))
			{
				D.L = BaseL + 1;
				D.TexChamfer(*IconB, Ix + 1.f, Iy + 1.f, Is - 2.f, Is - 2.f, 3.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)),
					bOwned ? FLinearColor(0.75f, 0.95f, 0.85f, 1.f) : FLinearColor::White);
			}
			D.L = BaseL + 1;
			D.ChamferStroke(Ix, Iy, Is, Is, 4.f, 2.f, 4.f, 2.f, bOwned ? Emerald : WithA(Def->Color, 0.88f), 1.1f);

			// Right-side action badge (56x20)
			const float PillW = 56.f, PillH = 19.f;
			const float PillX = RowR.Max.X - PillW - 5.f;
			const float PillY = RowR.Min.Y + (RowR.GetSize().Y - PillH) * 0.5f;
			if (bOwned)
			{
				D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, Hex(TEXT("064E3B"), 0.92f));
				D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, Emerald, 1.f);
			}
			else if (bCanBuy)
			{
				const FLinearColor BtnC = (bHasDiscount || Def->IsFusion()) ? Cyan : Emerald;
				D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, bRowHov ? BtnC : WithA(BtnC, 0.28f));
				D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, BtnC, 1.3f);
			}
			else
			{
				D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, Hex(TEXT("0A1D2B"), 0.85f));
				D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, Hex(TEXT("224660"), 0.55f), 0.9f);
			}

			D.L = BaseL + 2;
			if (!GetItemIcon(Def->Id))
			{
				D.TextV(Def->Symbol, Ix + Is * 0.5f, Iy + Is * 0.5f, Font(TEXT("Black"), 6.8f), White, EAlign::Center);
			}
			FString NameStr = Def->DisplayName.ToString();
			if (NameStr.Len() > 21)
			{
				NameStr = NameStr.Left(19) + TEXT("..");
			}
			const float TextX = Ix + Is + 7.f;
			D.Text(NameStr, TextX, RowR.Min.Y + 3.f, Font(TEXT("Bold"), 7.4f), bOwned ? Hex(TEXT("86EFAC")) : White);

			// Subline: Tier tag + live discounted gold cost
			const TCHAR* TierStr = Def->Tier >= 3 ? TEXT("T3") : (Def->Tier == 2 ? TEXT("T2") : TEXT("T1"));
			if (bOwned)
			{
				D.Text(FString::Printf(TEXT("%s  \u00B7  BUILT"), TierStr), TextX, RowR.Min.Y + 18.f, Font(TEXT("Bold"), 6.4f), Hex(TEXT("6EE7B7")));
			}
			else
			{
				D.Text(FString::Printf(TEXT("%s  \u00B7  %s g%s"), TierStr, *FormatNum((float)Cost), bHasDiscount ? TEXT(" (DISC)") : TEXT("")),
					TextX, RowR.Min.Y + 18.f, Font(TEXT("Bold"), 6.5f),
					bAfford ? (bHasDiscount ? Cyan : Gold) : Hex(TEXT("94A3B8")));
			}

			// Pill text
			if (bOwned)
			{
				D.TextV(TEXT("\u2713 OWNED"), PillX + PillW * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Black"), 6.4f), Hex(TEXT("A7F3D0")), EAlign::Center);
			}
			else if (bCanBuy)
			{
				const TCHAR* ActionTxt = (bHasDiscount || Def->IsFusion()) ? TEXT("UPGRADE") : TEXT("BUY");
				D.TextV(ActionTxt, PillX + PillW * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Black"), 6.8f), bRowHov ? Ink : White, EAlign::Center);
			}
			else if (!bInRange)
			{
				D.TextV(TEXT("BASE"), PillX + PillW * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Bold"), 6.3f), Hex(TEXT("64748B")), EAlign::Center);
			}
			else
			{
				D.TextV(TEXT("GOLD"), PillX + PillW * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Bold"), 6.3f), Hex(TEXT("F87171")), EAlign::Center);
			}

			CurY += RowH;
		}
	}

	// Footer hint
	D.L = BaseL + 2;
	const TCHAR* FootHint = bDead
		? TEXT("DEAD SHOPPING ACTIVE  \u00B7  1-CLICK ANY ROW TO BUY")
		: (bInRange
			? TEXT("1-CLICK ROW TO BUY / UPGRADE  \u00B7  N = FULL STORE")
			: TEXT("RETURN TO BASE (OR WHILE DEAD) FOR 1-CLICK BUY"));
	D.TextV(FootHint, GX + GW * 0.5f, GY + TotalH - FooterH * 0.5f - 1.f, Font(TEXT("Bold"), 6.2f), bDead ? Cyan : Hex(TEXT("8FB3CC")), EAlign::Center);

	// Right-side Hover Tooltip for hovered Build Guide item
	if (GetSettingsData().bShowTooltips && HoverDef)
	{
		const bool bOwned = Items && Items->HasItemOrUpgrade(HoverDef->Id);
		const int32 Cost = Items ? Items->GetPurchaseCost(HoverDef->Id) : HoverDef->Cost;
		const FString Stats = KWItemStatLine(HoverDef->Stats);
		FString RecipeLine;
		if (HoverDef->IsFusion())
		{
			TArray<FString> Parts;
			for (const FName& Comp : HoverDef->Components)
			{
				const FKWItemDef* CD = UKWItemData::Find(Comp);
				const bool bHas = Items && Items->HasRecipeComponentOwned(Comp);
				Parts.Add((bHas ? TEXT("[OK] ") : TEXT("")) + (CD ? CD->DisplayName.ToString() : Comp.ToString()));
			}
			RecipeLine = FString::Printf(TEXT("RECIPE: %s + %s g"), *FString::Join(Parts, TEXT(" + ")), *FormatNum((float)HoverDef->RecipeFee));
		}
		const FText Block = (!bOwned && Items) ? Items->GetBuyBlocker(HoverDef->Id) : FText::GetEmpty();
		const FString StatusLine = bOwned
			? TEXT("ALREADY OWNED / UPGRADED")
			: (Block.IsEmpty() ? TEXT("CLICK TO BUY / UPGRADE NOW") : Block.ToString());

		const FSlateFontInfo BodyF = Font(TEXT("Medium"), 7.3f);
		float TW = 290.f;
		TW = FMath::Max(TW, D.Measure(Stats, BodyF).X + 24.f);
		if (!RecipeLine.IsEmpty()) TW = FMath::Max(TW, D.Measure(RecipeLine, BodyF).X + 24.f);
		TW = FMath::Min(TW, 420.f);
		const float TH = 56.f + (Stats.IsEmpty() ? 0.f : 16.f) + (RecipeLine.IsEmpty() ? 0.f : 16.f);
		const float TX = GX + GW + 10.f;
		const float TY = FMath::Clamp(HoverRowY - 12.f, 160.f, D.Size.Y - TH - 20.f);
		D.L = BaseL + 2;
		DrawPanel(D, TX, TY, TW, TH, 8.f, HoverDef->Color, false);
		D.L = BaseL + 3;
		D.Text(HoverDef->DisplayName.ToString(), TX + 11.f, TY + 8.f, Font(TEXT("Black"), 9.2f), White);
		D.Text(FString::Printf(TEXT("%s g"), *FormatNum((float)Cost)), TX + TW - 11.f, TY + 9.f, Font(TEXT("Bold"), 8.0f), Gold, EAlign::Right);
		float Ly = TY + 27.f;
		if (!Stats.IsEmpty()) { D.Text(Stats, TX + 11.f, Ly, BodyF, Hex(TEXT("9AD7FF"))); Ly += 16.f; }
		if (!RecipeLine.IsEmpty()) { D.Text(RecipeLine.Len() > 58 ? RecipeLine.Left(56) + TEXT("...") : RecipeLine, TX + 11.f, Ly, Font(TEXT("Bold"), 6.8f), Hex(TEXT("7CF0C5"))); Ly += 16.f; }
		D.Text(StatusLine, TX + 11.f, Ly, Font(TEXT("Bold"), 7.2f), bOwned ? Emerald : (Block.IsEmpty() ? Emerald : Hex(TEXT("FF8A8D"))));
	}
	D.L = BaseL;
}

// ------------------------------------------------------------------------------------------------------ death overlay

void AKWHUD::PaintDeathOverlay(FKWDraw& D)
{
	if (IsSpectating())
	{
		return;
	}
	const AKWHeroCharacter* H = GetViewHero();
	if (!H || (!H->IsDead() && !bDeathForced))
	{
		return;
	}
	const float Respawn = H->IsDead() ? H->GetRespawnRemaining() : 12.f;
	const int32 BaseL = D.L;
	const float Cx = D.Size.X * 0.5f;
	const float Y = D.Size.Y * 0.29f;
	// soft desaturating vignette band + respawn timer (spec §10 "dead overlay with respawn timer")
	D.RectGradV(0.f, 0.f, D.Size.X, D.Size.Y * 0.5f, FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.02f, 0.f, 0.f, 0.22f));
	D.RectGradV(0.f, D.Size.Y * 0.5f, D.Size.X, D.Size.Y * 0.5f, FLinearColor(0.02f, 0.f, 0.f, 0.22f), FLinearColor(0.f, 0.f, 0.f, 0.f));
	D.RectGradH(Cx - 380.f, Y, 380.f, 84.f, Hex(TEXT("071A29"), 0.f), Hex(TEXT("071A29"), 0.86f));
	D.RectGradH(Cx, Y, 380.f, 84.f, Hex(TEXT("071A29"), 0.86f), Hex(TEXT("071A29"), 0.f));
	D.RectGradH(Cx - 280.f, Y, 280.f, 2.f, WithA(KWUI::Red, 0.f), KWUI::Red);
	D.RectGradH(Cx, Y, 280.f, 2.f, KWUI::Red, WithA(KWUI::Red, 0.f));
	D.RectGradH(Cx - 280.f, Y + 82.f, 280.f, 2.f, WithA(KWUI::Red, 0.f), WithA(KWUI::Red, 0.6f));
	D.RectGradH(Cx, Y + 82.f, 280.f, 2.f, WithA(KWUI::Red, 0.6f), WithA(KWUI::Red, 0.f));
	D.L = BaseL + 1;
	D.Text(TEXT("YOU HAVE FALLEN"), Cx, Y + 7.f, Font(TEXT("Black"), 11.f), Hex(TEXT("FF8A8D")), EAlign::Center);
	D.Text(FString::Printf(TEXT("RESPAWN IN %d"), FMath::CeilToInt(Respawn)), Cx, Y + 26.f, Font(TEXT("Black"), 22.f, 2.f, FLinearColor(0, 0, 0, 0.7f)), White, EAlign::Center);
	D.Text(TEXT("SHOPPING ENABLED WHILE DEAD  \u00B7  PRESS N OR CLICK BUILD GUIDE"), Cx, Y + 60.f, Font(TEXT("Bold"), 7.8f), Cyan, EAlign::Center);
	D.L = BaseL;
}
