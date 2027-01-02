// Kachi Wars HUD — unified floating word-wrapped tooltip engine.
// Provides 5 high-contrast, zero-truncation tooltips painted cleanly at BaseL + 8 / BaseL + 9 and clamped inside
// [8..Size.X-8, 8..Size.Y-8]:
//   1. PaintHeroStatusTooltip      — live hero telemetry, attributes, K/D/A, net worth, active status/buff pills
//   2. PaintHeroClassStatusTooltip — Main Menu & Hero Select class card / stat strip overview + signature loadout
//   3. PaintUnitStatusTooltip      — delegates heroes to PaintHeroStatusTooltip; shows crisp boss/tower/minion/neutral stats
//   4. PaintSkillTooltip           — icon, rank/unlock badge, damage/element/shape tags, full wrapped description, stats & effect pills
//   5. PaintItemTooltip            — icon, live discounted cost, tier badge, wrapped stats/active/description, recipe, builds-into & hints
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "KWItems.h"
#include "KWBossDropItem.h"
#include "KWDefenseTower.h"
#include "KWMinion.h"

using namespace KWUI;

FString KWItemStatLine(const FKWItemStats& S); // KWHudPaint_Panels.cpp

namespace
{
	constexpr float TooltipMargin = 8.f;
	constexpr float TooltipAnchorGap = 10.f;

	struct FKWTooltipPill
	{
		FString Label;
		FLinearColor Accent = Cyan;
		FLinearColor TextColor = White;
		bool bSolid = false;
	};

	struct FKWStatCell
	{
		FString Label;
		FString Value;
		FLinearColor LabelColor = Hex(TEXT("7FA6C2"));
		FLinearColor ValueColor = Light;
	};

	/** Splits Text cleanly on whitespace so lines never exceed MaxWidth (and never truncate a single character). */
	TArray<FString> WrapTextLines(FKWDraw& D, const FString& Text, const FSlateFontInfo& FontInfo, float MaxWidth)
	{
		TArray<FString> OutLines;
		if (Text.IsEmpty())
		{
			return OutLines;
		}
		if (MaxWidth <= 24.f)
		{
			OutLines.Add(Text);
			return OutLines;
		}

		TArray<FString> Paragraphs;
		Text.ParseIntoArray(Paragraphs, TEXT("\n"), false);
		for (const FString& RawPara : Paragraphs)
		{
			const FString Para = RawPara.TrimStartAndEnd();
			if (Para.IsEmpty())
			{
				continue;
			}
			TArray<FString> Words;
			Para.ParseIntoArrayWS(Words);
			FString Current;
			for (const FString& Word : Words)
			{
				const FString Candidate = Current.IsEmpty() ? Word : (Current + TEXT(" ") + Word);
				if (D.Measure(Candidate, FontInfo).X <= MaxWidth)
				{
					Current = Candidate;
					continue;
				}
				if (!Current.IsEmpty())
				{
					OutLines.Add(Current);
					Current.Reset();
				}
				// If a single token is wider than MaxWidth, wrap by character instead of overflowing or truncating.
				if (D.Measure(Word, FontInfo).X <= MaxWidth)
				{
					Current = Word;
				}
				else
				{
					FString Chunk;
					for (int32 CharIdx = 0; CharIdx < Word.Len(); ++CharIdx)
					{
						FString NextChunk = Chunk;
						NextChunk.AppendChar(Word[CharIdx]);
						if (!Chunk.IsEmpty() && D.Measure(NextChunk, FontInfo).X > MaxWidth)
						{
							OutLines.Add(Chunk);
							Chunk.Reset();
							Chunk.AppendChar(Word[CharIdx]);
						}
						else
						{
							Chunk = MoveTemp(NextChunk);
						}
					}
					Current = MoveTemp(Chunk);
				}
			}
			if (!Current.IsEmpty())
			{
				OutLines.Add(Current);
			}
		}
		return OutLines;
	}

	float MeasureLineHeight(FKWDraw& D, const FSlateFontInfo& FontInfo, float ExtraLeading = 3.f)
	{
		return FMath::Max(12.f, FMath::CeilToFloat(D.Measure(TEXT("Ag"), FontInfo).Y) + ExtraLeading);
	}

	FVector2f PlaceTooltip(const FVector2f& ScreenSize, const FBox2f& AnchorRect, const FVector2f& FallbackPos,
		float TipW, float TipH, bool bPreferAbove, bool bPreferRight = false)
	{
		const FBox2f SafeAnchor = AnchorRect.bIsValid && AnchorRect.GetSize().SizeSquared() > 0.25f
			? AnchorRect
			: FBox2f(FallbackPos, FallbackPos + FVector2f(1.f, 1.f));

		float PosX = 0.f;
		float PosY = 0.f;
		if (bPreferRight)
		{
			PosX = SafeAnchor.Max.X + TooltipAnchorGap;
			if (PosX + TipW > ScreenSize.X - TooltipMargin)
			{
				PosX = SafeAnchor.Min.X - TipW - TooltipAnchorGap;
			}
			PosY = SafeAnchor.Min.Y - 4.f;
		}
		else
		{
			PosX = SafeAnchor.GetCenter().X - TipW * 0.5f;
			if (bPreferAbove)
			{
				PosY = SafeAnchor.Min.Y - TipH - TooltipAnchorGap;
				if (PosY < TooltipMargin)
				{
					PosY = SafeAnchor.Max.Y + TooltipAnchorGap;
				}
			}
			else
			{
				PosY = SafeAnchor.Max.Y + TooltipAnchorGap;
				if (PosY + TipH > ScreenSize.Y - TooltipMargin)
				{
					PosY = SafeAnchor.Min.Y - TipH - TooltipAnchorGap;
				}
			}
		}

		const float MaxX = FMath::Max(TooltipMargin, ScreenSize.X - TipW - TooltipMargin);
		const float MaxY = FMath::Max(TooltipMargin, ScreenSize.Y - TipH - TooltipMargin);
		PosX = FMath::Clamp(PosX, TooltipMargin, MaxX);
		PosY = FMath::Clamp(PosY, TooltipMargin, MaxY);
		return FVector2f(FMath::RoundToFloat(PosX), FMath::RoundToFloat(PosY));
	}

	void DrawTooltipFrame(FKWDraw& D, int32 BgLayer, float X, float Y, float W, float H, const FLinearColor& Accent)
	{
		D.L = BgLayer;
		const float Ch = 10.f;
		const float ChSm = 4.f;
		D.Chamfer(X + 4.f, Y + 6.f, W, H, Ch, ChSm, Ch, ChSm, FLinearColor(0.f, 0.f, 0.f, 0.52f));
		D.ChamferGradV(X, Y, W, H, Ch, ChSm, Ch, ChSm, Hex(TEXT("0D314B"), 0.96f), Hex(TEXT("05121E"), 0.98f));
		D.Rect(X, Y + 12.f, 3.f, FMath::Max(4.f, H - 24.f), Accent);
		D.Rect(X + Ch + 4.f, Y, FMath::Min(W * 0.42f, 150.f), 2.f, Accent);
		D.Rect(X + W - 44.f, Y + H - 2.f, 34.f, 2.f, WithA(Cyan, 0.72f));
		D.ChamferStroke(X, Y, W, H, Ch, ChSm, Ch, ChSm, Lerp(Accent, Hex(TEXT("3B5163")), 0.35f), 1.4f);
	}

	float MeasurePillFlowHeight(FKWDraw& D, const TArray<FKWTooltipPill>& Pills, const FSlateFontInfo& FontInfo,
		float MaxWidth, float PillH, float GapX, float GapY, float PadX)
	{
		if (Pills.Num() == 0)
		{
			return 0.f;
		}
		float CurX = 0.f;
		int32 RowCount = 1;
		for (const FKWTooltipPill& Pill : Pills)
		{
			const float PillW = FMath::Min(MaxWidth, D.Measure(Pill.Label, FontInfo).X + PadX * 2.f);
			if (CurX > 0.f && CurX + PillW > MaxWidth)
			{
				++RowCount;
				CurX = 0.f;
			}
			CurX += PillW + GapX;
		}
		return RowCount * PillH + (RowCount - 1) * GapY;
	}

	float DrawPillFlow(FKWDraw& D, int32 ForeLayer, const TArray<FKWTooltipPill>& Pills, const FSlateFontInfo& FontInfo,
		float X0, float Y0, float MaxWidth, float PillH, float GapX, float GapY, float PadX)
	{
		if (Pills.Num() == 0)
		{
			return Y0;
		}
		D.L = ForeLayer;
		float CurX = 0.f;
		float CurY = Y0;
		for (const FKWTooltipPill& Pill : Pills)
		{
			const float PillW = FMath::Min(MaxWidth, D.Measure(Pill.Label, FontInfo).X + PadX * 2.f);
			if (CurX > 0.f && CurX + PillW > MaxWidth)
			{
				CurX = 0.f;
				CurY += PillH + GapY;
			}
			const float Px = X0 + CurX;
			const FLinearColor FillCol = Pill.bSolid ? Pill.Accent : WithA(Pill.Accent, 0.22f);
			D.Chamfer(Px, CurY, PillW, PillH, 4.f, 1.5f, 4.f, 1.5f, FillCol);
			D.ChamferStroke(Px, CurY, PillW, PillH, 4.f, 1.5f, 4.f, 1.5f, WithA(Pill.Accent, 0.85f), 1.f);
			D.TextV(Pill.Label, Px + PillW * 0.5f, CurY + PillH * 0.5f, FontInfo, Pill.TextColor, EAlign::Center);
			CurX += PillW + GapX;
		}
		return CurY + PillH;
	}

	void DrawStatGrid(FKWDraw& D, int32 BgLayer, int32 ForeLayer, const TArray<FKWStatCell>& Cells,
		float X0, float Y0, float TotalW, int32 NumCols, float RowH)
	{
		if (Cells.Num() == 0 || NumCols <= 0)
		{
			return;
		}
		const float ColGap = 8.f;
		const float ColW = (TotalW - ColGap * (NumCols - 1)) / (float)NumCols;
		const FSlateFontInfo LabelF = Font(TEXT("BoldCondensed"), 6.8f);
		const FSlateFontInfo ValF = Font(TEXT("Bold"), 7.6f);

		for (int32 Idx = 0; Idx < Cells.Num(); ++Idx)
		{
			const int32 Row = Idx / NumCols;
			const int32 Col = Idx % NumCols;
			const float Cx = X0 + Col * (ColW + ColGap);
			const float Cy = Y0 + Row * RowH;
			const FKWStatCell& Cell = Cells[Idx];

			D.L = BgLayer;
			D.Rect(Cx, Cy, ColW, RowH - 2.f, (Row % 2 == 0) ? Hex(TEXT("0A2438"), 0.55f) : Hex(TEXT("0F314A"), 0.38f));

			D.L = ForeLayer;
			const float MidY = Cy + (RowH - 2.f) * 0.5f;
			D.TextV(Cell.Label, Cx + 6.f, MidY, LabelF, Cell.LabelColor, EAlign::Left);
			D.TextV(Cell.Value, Cx + ColW - 6.f, MidY, ValF, Cell.ValueColor, EAlign::Right);
		}
	}

	FString TitleCaseElement(FName Element)
	{
		if (Element.IsNone())
		{
			return FString();
		}
		FString Str = Element.ToString();
		if (Str.Len() > 0)
		{
			Str = Str.Left(1).ToUpper() + Str.Mid(1).ToLower();
		}
		return Str;
	}

	FString SkillDamageTypeLabel(EKWDamageType Type, FLinearColor& OutColor)
	{
		switch (Type)
		{
		case EKWDamageType::Magical: OutColor = Hex(TEXT("38BDF8")); return TEXT("Magical");
		case EKWDamageType::Pure:    OutColor = Hex(TEXT("F472B6")); return TEXT("Pure");
		case EKWDamageType::Siege:   OutColor = Gold;                return TEXT("Siege");
		case EKWDamageType::Heal:    OutColor = HpGreen;             return TEXT("Heal");
		default:                     OutColor = Hex(TEXT("FF8A8D")); return TEXT("Physical");
		}
	}

	FString SkillShapeLabel(const FKWSkillDef& Sk)
	{
		if (Sk.Shape == EKWSkillShape::SelfCircle && Sk.BaseDamage <= 0.f && Sk.AllyRadius <= 0.f && Sk.HealAmount <= 0.f)
		{
			return TEXT("Self");
		}
		if (Sk.Shape == EKWSkillShape::DashCorridor && Sk.MoveMode != EKWSkillMove::Dash)
		{
			return Sk.MoveMode == EKWSkillMove::Blink ? TEXT("Blink") : TEXT("Leap Back");
		}
		switch (Sk.Shape)
		{
		case EKWSkillShape::LineShot:     return TEXT("Piercing Line");
		case EKWSkillShape::SelfCircle:   return TEXT("Self AoE");
		case EKWSkillShape::DashCorridor: return TEXT("Dash Strike");
		case EKWSkillShape::SkyStrike:    return TEXT("Sky Strike");
		default:                          return TEXT("Ground AoE");
		}
	}

	FString AutoDescribeSkill(const FKWSkillDef& Sk)
	{
		FLinearColor UnusedCol;
		const FString DmgWord = SkillDamageTypeLabel(Sk.DamageType, UnusedCol);
		FString Out;
		switch (Sk.Shape)
		{
		case EKWSkillShape::DashCorridor:
			Out = FString::Printf(TEXT("Dashes %.1fm forward, striking enemies along the corridor"), Sk.DashDist > 0.f ? Sk.DashDist : Sk.Range);
			break;
		case EKWSkillShape::SelfCircle:
			Out = FString::Printf(TEXT("Unleashes a %.1fm burst around the caster"), Sk.Radius);
			break;
		case EKWSkillShape::SkyStrike:
			Out = Sk.DashDist > 0.f
				? FString::Printf(TEXT("Leaps up to %.1fm and calls down a delayed aerial impact (%.1fm radius)"), Sk.DashDist, Sk.Radius)
				: FString::Printf(TEXT("Calls down a delayed aerial strike across a %.1fm zone"), Sk.Radius);
			break;
		default:
			Out = Sk.DashDist > 0.f
				? FString::Printf(TEXT("Surges up to %.1fm toward the target and detonates a %.1fm zone"), Sk.DashDist, Sk.Radius)
				: FString::Printf(TEXT("Detonates a %.1fm target zone"), Sk.Radius);
			break;
		}
		if (Sk.BaseDamage > 0.f)
		{
			Out += FString::Printf(TEXT(" for %s damage"), *DmgWord);
		}
		TArray<FString> Extras;
		if (Sk.PullStrength > 0.f) Extras.Add(FString::Printf(TEXT("pulls %.1fm inward"), Sk.PullStrength));
		else if (Sk.Knockback > 0.f) Extras.Add(FString::Printf(TEXT("knocks back %.1fm"), Sk.Knockback));
		if (Sk.Stun > 0.f) Extras.Add(FString::Printf(TEXT("stuns %.1fs"), Sk.Stun));
		if (Sk.HealAmount > 0.f) Extras.Add(TEXT("heals self & allies"));
		if (Sk.ShieldAmount > 0.f) Extras.Add(TEXT("grants a 6.5s shield"));
		if (Sk.bGrantsOverdrive) Extras.Add(TEXT("grants 5.5s Overdrive"));
		if (Sk.AwakeningDuration > 0.f) Extras.Add(FString::Printf(TEXT("Awakens %.0fs"), Sk.AwakeningDuration));
		if (Extras.Num() > 0)
		{
			Out += TEXT("; ") + FString::Join(Extras, TEXT(", "));
		}
		Out += TEXT(".");
		return Out;
	}

	FString ItemActiveDisplayName(FName ActiveId)
	{
		if (ActiveId == TEXT("blink"))        return TEXT("SSD Blink");
		if (ActiveId == TEXT("heal_potion"))  return TEXT("Apply Thermal Paste");
		if (ActiveId == TEXT("mana_drink"))   return TEXT("Chug Energy Drink");
		if (ActiveId == TEXT("overclock"))    return TEXT("Overclock Surge");
		if (ActiveId == TEXT("town_portal"))  return TEXT("Express RMA Recall");
		if (ActiveId == TEXT("place_ward"))   return TEXT("Deploy Observer Ward");
		if (ActiveId == TEXT("team_barrier")) return TEXT("Sanctuary Wave (12m Team Heal & Shield)");
		if (ActiveId == TEXT("cleanse_haste")) return TEXT("Rescue Cleanse (Purge Stun + Team Haste & Shield)");
		if (ActiveId == TEXT("fortress_stance")) return TEXT("Fortress Mode (Unstoppable + 35% DR + Shield)");
		return ActiveId.ToString();
	}

	FString ItemTierBadgeLabel(const FKWItemDef& Def, int32 OwnedCoreLevel, int32 CoreMaxLevel, FLinearColor& OutColor)
	{
		if (UKWItemData::IsSecretItem(Def))
		{
			OutColor = Hex(TEXT("C084FC"));
			return TEXT("SECRET SHOP");
		}
		if (UKWItemData::IsCoreItem(Def))
		{
			OutColor = Gold;
			const int32 MaxL = FMath::Max(1, CoreMaxLevel > 0 ? CoreMaxLevel : Def.MaxUpgradeLevel);
			return OwnedCoreLevel > 0
				? FString::Printf(TEXT("CORE LV %d/%d"), FMath::Clamp(OwnedCoreLevel, 1, MaxL), MaxL)
				: FString::Printf(TEXT("CORE LV 1-%d"), MaxL);
		}
		if (Def.Tier <= 0 || Def.Shop == TEXT("consumables"))
		{
			OutColor = Emerald;
			return TEXT("SUPPLY");
		}
		if (Def.Tier >= 6)
		{
			OutColor = Hex(TEXT("A78BFA"));
			return TEXT("T6 SINGULARITY");
		}
		if (Def.Tier == 5)
		{
			OutColor = Hex(TEXT("F43F5E"));
			return TEXT("T5 OMEGA");
		}
		if (Def.Tier == 4)
		{
			OutColor = Hex(TEXT("FB923C"));
			return TEXT("T4 EXASCALE");
		}
		if (Def.Tier == 3)
		{
			OutColor = Hex(TEXT("F0ABFC"));
			return TEXT("T3 FLAGSHIP");
		}
		if (Def.Tier == 2)
		{
			OutColor = Gold;
			return TEXT("T2 PC BUILD");
		}
		OutColor = Cyan;
		return TEXT("T1 PC PART");
	}

	FString FormatCoreUpgradeDelta(const FKWItemDef& Def, int32 FromLevel, int32 ToLevel)
	{
		const FKWItemStats A = Def.GetStatsAtLevel(FromLevel);
		const FKWItemStats B = Def.GetStatsAtLevel(ToLevel);
		TArray<FString> Parts;
		auto AddInt = [&](float DVal, const TCHAR* Suffix)
		{
			const int32 N = FMath::RoundToInt(DVal);
			if (N > 0) Parts.Add(FString::Printf(TEXT("+%d %s"), N, Suffix));
		};
		auto AddPct = [&](float DVal, const TCHAR* Suffix)
		{
			const int32 N = FMath::RoundToInt(DVal * 100.f);
			if (N > 0) Parts.Add(FString::Printf(TEXT("+%d%% %s"), N, Suffix));
		};
		AddInt(B.Atk - A.Atk, TEXT("ATK"));
		AddPct(B.AttackSpeed - A.AttackSpeed, TEXT("AS"));
		AddInt(B.Armor - A.Armor, TEXT("ARM"));
		if (B.MoveSpeed - A.MoveSpeed > 0.5f)
		{
			Parts.Add(FString::Printf(TEXT("+%.2f SPD"), (B.MoveSpeed - A.MoveSpeed) / 50.f));
		}
		AddPct(B.Crit - A.Crit, TEXT("CRIT"));
		if (B.CritMult - A.CritMult > 0.005f)
		{
			Parts.Add(FString::Printf(TEXT("+%.2fx CRIT"), B.CritMult - A.CritMult));
		}
		AddPct(B.Cdr - A.Cdr, TEXT("CDR"));
		AddPct(B.SpellAmp - A.SpellAmp, TEXT("AMP"));
		AddInt(B.Hp - A.Hp, TEXT("HP"));
		if (B.HpRegen - A.HpRegen > 0.05f) Parts.Add(FString::Printf(TEXT("+%.1f HP/s"), B.HpRegen - A.HpRegen));
		AddInt(B.Mp - A.Mp, TEXT("MP"));
		if (B.MpRegen - A.MpRegen > 0.05f) Parts.Add(FString::Printf(TEXT("+%.1f MP/s"), B.MpRegen - A.MpRegen));
		AddPct(B.MagicResist - A.MagicResist, TEXT("MR"));
		AddInt(B.Str - A.Str, TEXT("STR"));
		AddInt(B.Agi - A.Agi, TEXT("AGI"));
		AddInt(B.Int - A.Int, TEXT("INT"));
		AddPct(B.HealPower - A.HealPower, TEXT("HEAL PWR"));
		AddPct(B.Tenacity - A.Tenacity, TEXT("TEN"));
		AddPct(B.DamageReflect - A.DamageReflect, TEXT("THORN"));
		AddInt(B.AllyAuraArmor - A.AllyAuraArmor, TEXT("AURA ARM"));
		AddPct(B.Lifesteal - A.Lifesteal, TEXT("PHYS LIFESTEAL"));
		AddPct(B.SpellLifesteal - A.SpellLifesteal, TEXT("MAGIC LIFESTEAL"));
		AddInt(B.MagicShield - A.MagicShield, TEXT("MAGIC SHIELD"));
		AddPct(B.PhysicalReduction - A.PhysicalReduction, TEXT("PHYS DMG CUT"));
		AddInt(B.ArmorShred - A.ArmorShred, TEXT("ENEMY ARM SHRED"));
		AddPct(B.ThrottleOnPhysical - A.ThrottleOnPhysical, TEXT("HIT THROTTLE"));
		AddPct(B.ThrottleOnMagic - A.ThrottleOnMagic, TEXT("SKILL THROTTLE"));
		if (B.OverheatPctMaxHp - A.OverheatPctMaxHp > 0.0005f) Parts.Add(FString::Printf(TEXT("+%.1f%% OVERHEAT"), (B.OverheatPctMaxHp - A.OverheatPctMaxHp) * 100.f));
		AddPct(B.AuraAttackSlow - A.AuraAttackSlow, TEXT("AURA ATK SLOW"));
		AddPct(B.AuraThrottle - A.AuraThrottle, TEXT("AURA THROTTLE"));
		AddPct(B.ArmorPen - A.ArmorPen, TEXT("ARMOR PEN"));
		AddPct(B.MagicPen - A.MagicPen, TEXT("MAGIC PEN"));
		AddPct(B.MagicStackReduction - A.MagicStackReduction, TEXT("MAGIC CUT/STACK"));
		AddInt(B.LowHpShield - A.LowHpShield, TEXT("LOW-HP SHIELD"));
		AddInt(B.ChargedHitDamage - A.ChargedHitDamage, TEXT("CHARGED HIT"));
		AddPct(B.ExecuteHpPct - A.ExecuteHpPct, TEXT("EXECUTE LINE"));
		AddInt(B.AllyRescueShield - A.AllyRescueShield, TEXT("ALLY SHIELD"));
		AddPct(B.TakedownUltCut - A.TakedownUltCut, TEXT("R/F CUT"));
		const float SpdGain = Def.GetScoreSpeedBonusAtLevel(ToLevel) - Def.GetScoreSpeedBonusAtLevel(FromLevel);
		AddPct(SpdGain, TEXT("SCORE SPD"));
		const float CdDrop = Def.GetActiveCooldownAtLevel(FromLevel) - Def.GetActiveCooldownAtLevel(ToLevel);
		if (CdDrop > 0.05f)
		{
			Parts.Add(FString::Printf(TEXT("-%.1fs CD"), CdDrop));
		}
		return Parts.Num() > 0 ? FString::Join(Parts, TEXT(" \u00B7 ")) : TEXT("Boosted Core stats");
	}
}

// =====================================================================================================================
// 1. Live Hero Status & Combat Telemetry Tooltip
// =====================================================================================================================

void AKWHUD::PaintHeroStatusTooltip(FKWDraw& D, const AKWHeroCharacter* Hero, const FBox2f& AnchorRect, bool bPreferAbove)
{
	if (!Hero)
	{
		return;
	}

	const int32 BaseL = D.L;
	const int32 BgLayer = BaseL + 8;
	const int32 ForeLayer = BaseL + 9;

	const FKWHeroClassDef Def = Hero->GetClassDef();
	const UKWAttributeSet* Attr = Hero->GetAttributes();
	const UKWItemComponent* Items = Hero->GetItems();
	const FKWItemStats ItemStats = Items ? Items->GetItemStats() : FKWItemStats();
	const bool bHasAuth = Hero->HasAuthority();

	const FLinearColor TeamCol = Hero->GetTeam() == KWTeam::Blue ? Blue : Red;
	const FLinearColor AttrCol = UKWHeroData::GetAttrColor(Def.Classification);
	const FLinearColor Accent = Hero->IsAwakened() ? Cyan : TeamCol;

	// Live vitals & combat telemetry (with exact LAN-client derivation fallback for non-replicated GAS fields)
	const float Hp = Hero->GetHealth();
	const float MaxHp = FMath::Max(1.f, Hero->GetMaxHealth());
	const float Mp = Hero->GetMana();
	const float MaxMp = FMath::Max(1.f, Hero->GetMaxMana());
	const float Shield = Hero->GetShield();
	const float HpRegen = Attr ? Attr->GetHealthRegen() : Def.HpRegen;
	const float MpRegen = Attr ? Attr->GetManaRegen() : Def.MpRegen;

	const float StrVal = Hero->GetStrength();
	const float AgiVal = Hero->GetAgility();
	const float IntVal = Hero->GetIntelligence();

	const float Atk = Attr ? Attr->GetAttackDamage() : Def.BaseATK;
	const float Armor = Attr ? Attr->GetArmor() : Def.BaseArmor;
	const float MagicResist = Attr ? Attr->GetMagicResist() : 0.25f;
	const float MoveSpeedMps = (Attr ? Attr->GetMoveSpeed() : Def.MoveSpeed * 100.f) / 100.f;
	const float CritChance = Attr ? Attr->GetCritChance() : Def.Crit;
	const float AttackRangeM = Hero->GetAttackRangeCm() / 100.f;

	float AttackInterval = (Attr && bHasAuth) ? Attr->GetAttackInterval() : Def.AttackCD;
	float CritMult = (Attr && bHasAuth) ? Attr->GetCritMultiplier() : FMath::Clamp(ItemStats.CritMult, 1.75f, UKWItemData::MaxCritMultiplier);
	float Cdr = (Attr && bHasAuth) ? Attr->GetCooldownReduction() : FMath::Min(UKWItemData::GetArchetypeMaxCdrCap(Def.Classification), ItemStats.Cdr);
	float SpellAmp = (Attr && bHasAuth) ? Attr->GetSpellAmp() : UKWItemData::GetEffectiveSpellAmp(Def.Classification, IntVal, ItemStats.SpellAmp);
	float Tenacity = (Attr && bHasAuth) ? Attr->GetTenacity() : FMath::Min(UKWItemData::GetArchetypeMaxTenacityCap(Def.Classification), StrVal * 0.0012f);

	if (!bHasAuth)
	{
		float AsBonus = AgiVal * 0.012f + ItemStats.AttackSpeed;
		if (Hero->GetOverdriveRemaining() > 0.f) AsBonus += 0.35f;
		if (Hero->IsLimitBreakActive()) AsBonus += 0.20f;
		if (Def.Id == TEXT("kachi") && Hero->GetHealthPct() < 0.35f) AsBonus += 0.25f;
		AsBonus = UKWItemData::SoftCap(AsBonus, UKWItemData::GetArchetypeMaxAsBonusCap(Def.Classification));
		AttackInterval = FMath::Max(UKWItemData::MinAttackInterval, Def.AttackCD / (1.f + AsBonus));
	}
	AttackInterval = FMath::Max(0.20f, AttackInterval);
	CritMult = FMath::Max(1.75f, CritMult);
	const float AttacksPerSec = 1.f / AttackInterval;
	const float EstDps = Atk * AttacksPerSec * (1.f + FMath::Clamp(CritChance, 0.f, 1.f) * (CritMult - 1.f));
	const int32 PhysDrPct = FMath::RoundToInt((1.f - UKWCombat::ArmorMultiplier(Armor)) * 100.f);

	// Fonts
	const FSlateFontInfo TitleF = Font(TEXT("Black"), 10.5f);
	const FSlateFontInfo SubF = Font(TEXT("Bold"), 7.4f);
	const FSlateFontInfo BadgeF = Font(TEXT("Black"), 6.4f);
	const FSlateFontInfo BarTxtF = Font(TEXT("Bold"), 7.2f, 1.f);
	const FSlateFontInfo SmallF = Font(TEXT("Medium"), 7.0f);
	const FSlateFontInfo KdaValF = Font(TEXT("Bold"), 8.0f);
	const FSlateFontInfo KdaLblF = Font(TEXT("BoldCondensed"), 6.4f);

	const float TipW = 412.f;
	const float Pad = 12.f;
	const float ContentW = TipW - Pad * 2.f;

	// Build telemetry stat grid (10 cells -> 5 rows x 2 cols)
	TArray<FKWStatCell> StatCells;
	StatCells.Reserve(10);
	StatCells.Add({ TEXT("ATK"), FString::FromInt(FMath::RoundToInt(Atk)), Hex(TEXT("FF8A8D")), White });
	StatCells.Add({ TEXT("ATK SPD / DPS"), FString::Printf(TEXT("%.2f/s \u00B7 %s DPS"), AttacksPerSec, *FormatNum(EstDps)), Hex(TEXT("FFC83D")), Hex(TEXT("FFE27A")) });
	StatCells.Add({ TEXT("ARMOR"), FString::Printf(TEXT("%d (%d%% DR)"), FMath::RoundToInt(Armor), PhysDrPct), Hex(TEXT("FBBF24")), Light });
	StatCells.Add({ TEXT("MAGIC RESIST"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(MagicResist * 100.f)), Hex(TEXT("9AD7FF")), Light });
	StatCells.Add({ TEXT("MOVE SPEED"), FString::Printf(TEXT("%.2f m/s"), MoveSpeedMps), Hex(TEXT("7CF0C5")), Light });
	StatCells.Add({ TEXT("ATTACK RANGE"), FString::Printf(TEXT("%.1f m"), AttackRangeM), Hex(TEXT("94A3B8")), Light });
	StatCells.Add({ TEXT("CRIT"), FString::Printf(TEXT("%d%% (x%.2f)"), FMath::RoundToInt(CritChance * 100.f), CritMult), Hex(TEXT("FACC15")), Light });
	StatCells.Add({ TEXT("COOLDOWN RED."), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Cdr * 100.f)), Cyan, Light });
	StatCells.Add({ TEXT("SPELL AMP"), FString::Printf(TEXT("+%.1f%%"), SpellAmp * 100.f), Hex(TEXT("C084FC")), Light });
	StatCells.Add({ TEXT("TENACITY"), FString::Printf(TEXT("%.1f%%"), Tenacity * 100.f), Hex(TEXT("FF5A36")), Light });

	// Primary attribute & archetype role-cap summary lines (word-wrapped)
	const FString RoleRule = UKWItemData::GetArchetypeRuleSummary(Def.Classification, Hero->GetHeroLevel());
	const FString AttrSummary = RoleRule.IsEmpty()
		? UKWHeroData::GetClassAttrBonusSummary(Def)
		: (RoleRule + TEXT("  \u00B7  HP Regen 10%"));
	const TArray<FString> AttrLines = WrapTextLines(D, AttrSummary, SmallF, ContentW);
	const float SmallLineH = MeasureLineHeight(D, SmallF, 2.5f);

	// Active Status / Buff badges
	TArray<FKWTooltipPill> StatusPills;
	if (Hero->IsDead())
	{
		StatusPills.Add({ FString::Printf(TEXT("DEAD (%ds)"), FMath::CeilToInt(Hero->GetRespawnRemaining())), HpLow, White, true });
	}
	if (AKWBossDropItem::IsAegisStasisActive(Hero))
	{
		StatusPills.Add({ TEXT("AEGIS REVIVING"), Gold, Ink, true });
	}
	else if (AKWBossDropItem::HasAegisRevive(Hero))
	{
		const float AegisRem = AKWBossDropItem::GetAegisReviveRemaining(Hero);
		StatusPills.Add({ FString::Printf(TEXT("AEGIS REVIVE (%s)"), AegisRem > 0.f ? *FormatClock(AegisRem) : TEXT("ACTIVE")), Gold, Ink, true });
	}
	if (Hero->IsStunned())
	{
		StatusPills.Add({ FString::Printf(TEXT("STUNNED (%.1fs)"), Hero->GetStunRemaining()), Hex(TEXT("EF4444")), White, true });
	}
	if (Hero->HasDivineDefense())
	{
		StatusPills.Add({ FString::Printf(TEXT("DIVINE DEF +%d (%.1fs)"), FMath::RoundToInt(Hero->GetDivineDefenseBonus()), Hero->GetDivineDefenseRemaining()), Gold, Ink, true });
	}
	{
		TArray<AKWUnitBase::FStatusBadge> Badges;
		Hero->GetStatusBadges(Badges);
		Hero->GetBuffBadges(Badges);
		for (const AKWUnitBase::FStatusBadge& B : Badges)
		{
			StatusPills.Add({ B.Text, B.Color, Ink, true });
		}
	}
	if (Hero->GetDefenseBreakStacks() > 0)
	{
		StatusPills.Add({ FString::Printf(TEXT("DEF BREAK -%d%% (%.1fs)"), FMath::RoundToInt(Hero->GetDefenseBreakPct() * 100.f), Hero->GetDefenseBreakRemaining()), Orange, Ink, true });
	}
	if (Def.Id == TEXT("seraphina"))
	{
		if (Hero->GetSeraphinaDefStacks() > 0)
		{
			StatusPills.Add({ FString::Printf(TEXT("PRISM DEF +%d%% (%d HITS)"), Hero->GetSeraphinaDefStacks() * 3, Hero->GetSeraphinaDefStacks()), Gold, Ink, true });
		}
		if (Hero->GetSeraphinaFatalRegenRemaining() > 0.f)
		{
			StatusPills.Add({ FString::Printf(TEXT("1-HP REGEN SURGE +20%% (%.1fs)"), Hero->GetSeraphinaFatalRegenRemaining()), Emerald, Ink, true });
		}
		else if (Hero->CanTriggerSeraphinaFatalSurvive())
		{
			StatusPills.Add({ TEXT("PASSIVE: 1-HP GRACE READY"), Gold, Ink, false });
		}
	}
	if (Hero->IsAwakened())
	{
		StatusPills.Add({ FString::Printf(TEXT("AWAKENED (%.1fs)"), Hero->GetAwakeningRemaining()), Cyan, Ink, true });
	}
	if (Hero->GetOverdriveRemaining() > 0.f)
	{
		StatusPills.Add({ FString::Printf(TEXT("OVERDRIVE (%.1fs)"), Hero->GetOverdriveRemaining()), Orange, Ink, true });
	}
	if (Hero->IsLimitBreakActive())
	{
		StatusPills.Add({ TEXT("LIMIT BREAK ACTIVE"), Hex(TEXT("FF5A5F")), White, true });
	}
	else if (Hero->GetLimitBreak() >= 99.9f)
	{
		StatusPills.Add({ TEXT("LIMIT BREAK READY"), Gold, Ink, true });
	}
	if (Hero->IsRecalling())
	{
		StatusPills.Add({ FString::Printf(TEXT("RECALLING (%d%%)"), FMath::RoundToInt(Hero->GetRecallProgress() * 100.f)), Cyan, White, false });
	}
	if (Hero->GetHasteRemaining() > 0.f)
	{
		StatusPills.Add({ FString::Printf(TEXT("HASTE (%.0fs)"), Hero->GetHasteRemaining()), Emerald, Ink, true });
	}
	if (Hero->GetDoubleDamageRemaining() > 0.f)
	{
		StatusPills.Add({ FString::Printf(TEXT("DOUBLE DAMAGE (%.0fs)"), Hero->GetDoubleDamageRemaining()), Blue, White, true });
	}
	if (Hero->GetRuneRegenRemaining() > 0.f)
	{
		StatusPills.Add({ FString::Printf(TEXT("REGENERATION (%.0fs)"), Hero->GetRuneRegenRemaining()), Emerald, Ink, true });
	}
	if (Hero->GetInvisibleRemaining() > 0.f)
	{
		StatusPills.Add({ FString::Printf(TEXT("INVISIBLE (%.0fs)"), Hero->GetInvisibleRemaining()), Hex(TEXT("C084FC")), Ink, true });
	}
	if (Hero->HasPairingSynergy())
	{
		StatusPills.Add({ FString::Printf(TEXT("\u2605 %s (%s)"), *Hero->GetPairingSynergyLabel(), *Hero->GetPairingSynergyDetail()), Emerald, Ink, true });
	}
	if (Hero->GetOffSpecItemCount() > 0)
	{
		StatusPills.Add({ FString::Printf(TEXT("OFF-SPEC (%d): -%d%% DMG"), Hero->GetOffSpecItemCount(), FMath::RoundToInt(Hero->GetOffSpecDamagePenaltyPct() * 100.f)), Hex(TEXT("EF4444")), White, true });
	}
	if (Hero->IsInFountain())
	{
		StatusPills.Add({ TEXT("FOUNTAIN REGEN"), Emerald, White, false });
	}
	if (const AKWGameState* UniteGS = GetKWGameState(); UniteGS && UniteGS->IsUniteMode())
	{
		const int32 CurE = Hero->GetCarriedEnergy();
		const int32 MaxE = FMath::Max(1, Hero->GetMaxEnergyCapacity());
		if (Hero->IsScoring())
		{
			StatusPills.Add({ FString::Printf(TEXT("SCORING +%d (%d%%)"), UniteGS->IsFinalTwoMinutes() ? CurE * 2 : CurE, FMath::RoundToInt(Hero->GetScoreChannelProgress() * 100.f)), Gold, Ink, true });
		}
		else
		{
			StatusPills.Add({ FString::Printf(TEXT("ENERGY %d / %d"), CurE, MaxE), CurE >= MaxE ? Gold : Cyan, CurE >= MaxE ? Ink : White, CurE >= MaxE });
		}
	}
	if (Hero->Streak >= 3)
	{
		StatusPills.Add({ UKWHeroData::StreakName(Hero->Streak).ToString(), Hex(TEXT("F43F5E")), White, false });
	}
	if (StatusPills.Num() == 0)
	{
		StatusPills.Add({ FString::Printf(TEXT("COMBAT READY  \u00B7  LIMIT %d%%"), FMath::RoundToInt(Hero->GetLimitBreak())), Hex(TEXT("22618A")), Silver, false });
	}

	const float PillH = 18.f;
	const float StatusH = MeasurePillFlowHeight(D, StatusPills, BadgeF, ContentW, PillH, 5.f, 4.f, 7.f);

	// Layout vertical measurements
	const float HeaderH = 54.f;
	const float ScoreStripH = 32.f;
	const float HpBarH = 18.f;
	const float MpBarH = 15.f;
	const float ShieldRowH = Shield > 0.5f ? 14.f : 0.f;
	const float VitalsH = HpBarH + 4.f + ShieldRowH + MpBarH;
	const float GridRowH = 19.f;
	const float GridRows = (float)((StatCells.Num() + 1) / 2);
	const float GridH = GridRows * GridRowH;
	const float AttrRowH = 26.f;
	const float AttrDescH = AttrLines.Num() * SmallLineH;

	const float TipH = Pad + HeaderH + 8.f + ScoreStripH + 8.f + VitalsH + 8.f + GridH + 8.f + AttrRowH + 5.f + AttrDescH + 10.f + StatusH + Pad;
	const FVector2f Pos = PlaceTooltip(D.Size, AnchorRect, MouseRef, TipW, TipH, bPreferAbove, false);
	const float X = Pos.X;
	const float Y = Pos.Y;

	DrawTooltipFrame(D, BgLayer, X, Y, TipW, TipH, Accent);

	// ---- Header: Portrait + Name + Class/Role + Primary Attr Pill + Level/XP ----
	float CurY = Y + Pad;
	const float PortS = 50.f;
	D.L = BgLayer;
	DrawPortrait(D, Hero, X + Pad, CurY, PortS, 7.f, true);
	D.L = ForeLayer;
	D.ChamferStroke(X + Pad, CurY, PortS, PortS, 7.f, 7.f, 7.f, 7.f, Accent, 1.8f);

	const float HeadTextX = X + Pad + PortS + 10.f;
	const FString AttrShort = UKWHeroData::GetAttrShort(Def.Classification);
	const FString LevelTxt = FString::Printf(TEXT("LV %d"), Hero->GetHeroLevel());
	const float LvPillW = D.Measure(LevelTxt, BadgeF).X + 14.f;
	const float AttrPillW = D.Measure(AttrShort, BadgeF).X + 12.f;
	const float RightBadgesX = X + TipW - Pad - LvPillW;

	// Top-right Level + Classification pills
	D.Chamfer(RightBadgesX, CurY + 1.f, LvPillW, 17.f, 4.f, 1.5f, 4.f, 1.5f, WithA(Gold, 0.25f));
	D.ChamferStroke(RightBadgesX, CurY + 1.f, LvPillW, 17.f, 4.f, 1.5f, 4.f, 1.5f, Gold, 1.1f);
	D.TextV(LevelTxt, RightBadgesX + LvPillW * 0.5f, CurY + 9.5f, BadgeF, Gold, EAlign::Center);

	const float AttrBadgeX = RightBadgesX - AttrPillW - 5.f;
	D.Chamfer(AttrBadgeX, CurY + 1.f, AttrPillW, 17.f, 4.f, 1.5f, 4.f, 1.5f, AttrCol);
	D.TextV(AttrShort, AttrBadgeX + AttrPillW * 0.5f, CurY + 9.5f, BadgeF, Ink, EAlign::Center);

	const FString HeroNameUpper = Hero->GetDisplayName().ToString().ToUpper();
	const float MaxHeroTitleW = FMath::Max(80.f, AttrBadgeX - HeadTextX - 6.f);
	const FSlateFontInfo HeroTitleUseF = (D.Measure(HeroNameUpper, TitleF).X > MaxHeroTitleW) ? Font(TEXT("Black"), 8.8f) : TitleF;
	D.Text(HeroNameUpper, HeadTextX, CurY, HeroTitleUseF, White);
	const FString RoleTeam = FString::Printf(TEXT("%s  \u00B7  %s  \u00B7  %s"),
		*Def.Role.ToString(),
		Hero->GetTeam() == KWTeam::Blue ? TEXT("BLUE") : TEXT("RED"),
		Hero->bBot ? TEXT("AI") : TEXT("PLAYER"));
	D.Text(RoleTeam, HeadTextX, CurY + 19.f, SubF, Lerp(TeamCol, White, 0.45f));

	const bool bMaxLv = Hero->GetHeroLevel() >= UKWHeroData::MaxLevel;
	const float XpInto = Hero->GetXpIntoLevel();
	const float XpNext = FMath::Max(1.f, Hero->GetXpForNextLevel());
	const float XpPct = bMaxLv ? 1.f : FMath::Clamp(XpInto / XpNext, 0.f, 1.f);
	const FString XpText = bMaxLv
		? TEXT("MAX LEVEL (30)")
		: FString::Printf(TEXT("XP %s / %s (%d%%)"), *FormatNum(XpInto), *FormatNum(XpNext), FMath::RoundToInt(XpPct * 100.f));
	D.Text(XpText, HeadTextX, CurY + 34.f, SmallF, Hex(TEXT("D8B765")));
	D.Bar(HeadTextX, CurY + 48.f, X + TipW - Pad - HeadTextX, 4.f, XpPct, Hex(TEXT("B7791F")), XpGold, Hex(TEXT("061420")));
	CurY += HeaderH + 8.f;

	// ---- Match Telemetry Strip: K/D/A · CS · HERO DMG · NET WORTH ----
	D.L = BgLayer;
	D.Chamfer(X + Pad, CurY, ContentW, ScoreStripH, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("071D30"), 0.92f));
	D.L = ForeLayer;
	D.ChamferStroke(X + Pad, CurY, ContentW, ScoreStripH, 5.f, 2.f, 5.f, 2.f, WithA(Steel, 0.7f), 1.f);
	const float SegW = ContentW * 0.25f;
	const struct { const TCHAR* Lbl; FString Val; FLinearColor Col; } ScoreCols[4] = {
		{ TEXT("K / D / A"), FString::Printf(TEXT("%d / %d / %d"), Hero->Kills, Hero->Deaths, Hero->Assists), White },
		{ TEXT("CREEP SCORE"), FString::FromInt(Hero->LastHits), Light },
		{ TEXT("HERO DMG"), FormatNum(Hero->HeroDamageDealt), Hex(TEXT("FF8A8D")) },
		{ TEXT("NET WORTH"), FormatNum(Hero->GetNetWorth()) + TEXT(" g"), Gold }
	};
	for (int32 SIdx = 0; SIdx < 4; ++SIdx)
	{
		const float Sx = X + Pad + SIdx * SegW;
		if (SIdx > 0)
		{
			D.Rect(Sx, CurY + 5.f, 1.f, ScoreStripH - 10.f, WithA(Steel, 0.45f));
		}
		D.TextV(ScoreCols[SIdx].Lbl, Sx + SegW * 0.5f, CurY + 9.f, KdaLblF, Hex(TEXT("7FA6C2")), EAlign::Center);
		D.TextV(ScoreCols[SIdx].Val, Sx + SegW * 0.5f, CurY + 22.5f, KdaValF, ScoreCols[SIdx].Col, EAlign::Center);
	}
	CurY += ScoreStripH + 8.f;

	// ---- Live Vitals Bars: HP (+Shield) & MP ----
	const float HpPct = FMath::Clamp(Hp / MaxHp, 0.f, 1.f);
	const bool bLowHp = HpPct < 0.35f;
	D.L = ForeLayer;
	D.Bar(X + Pad, CurY, ContentW, HpBarH, HpPct, bLowHp ? Hex(TEXT("B91C1C")) : Hex(TEXT("15803D")), bLowHp ? HpLow : HpGreen, Hex(TEXT("061420")), 4.f);
	if (Shield > 0.5f)
	{
		const float ShFrac = FMath::Clamp(Shield / MaxHp, 0.f, 1.f);
		const float ShX = X + Pad + FMath::Min(ContentW * HpPct, ContentW * (1.f - ShFrac));
		D.Rect(ShX, CurY, ContentW * ShFrac, HpBarH, FLinearColor(0.92f, 0.96f, 1.f, 0.72f));
	}
	D.TextV(TEXT("HP"), X + Pad + 6.f, CurY + HpBarH * 0.5f, BadgeF, White);
	D.TextV(FString::Printf(TEXT("%s / %s"), *FormatNum(Hp), *FormatNum(MaxHp)), X + TipW * 0.5f, CurY + HpBarH * 0.5f, BarTxtF, White, EAlign::Center);
	D.TextV(FString::Printf(TEXT("+%.1f/s"), HpRegen), X + TipW - Pad - 6.f, CurY + HpBarH * 0.5f, BarTxtF, Hex(TEXT("BBF7D0")), EAlign::Right);
	CurY += HpBarH + 4.f;

	if (Shield > 0.5f)
	{
		D.Text(FString::Printf(TEXT("ACTIVE SHIELD: +%s HP"), *FormatNum(Shield)), X + Pad + 2.f, CurY, Font(TEXT("Bold"), 6.8f), Hex(TEXT("E2F1FF")));
		CurY += ShieldRowH;
	}

	const float MpPct = FMath::Clamp(Mp / MaxMp, 0.f, 1.f);
	D.Bar(X + Pad, CurY, ContentW, MpBarH, MpPct, Hex(TEXT("1565C0")), Hex(TEXT("38BDF8")), Hex(TEXT("061420")), 3.f);
	D.TextV(TEXT("MP"), X + Pad + 6.f, CurY + MpBarH * 0.5f, BadgeF, White);
	D.TextV(FString::Printf(TEXT("%s / %s"), *FormatNum(Mp), *FormatNum(MaxMp)), X + TipW * 0.5f, CurY + MpBarH * 0.5f, BarTxtF, White, EAlign::Center);
	D.TextV(FString::Printf(TEXT("+%.1f/s"), MpRegen), X + TipW - Pad - 6.f, CurY + MpBarH * 0.5f, BarTxtF, Hex(TEXT("BAE6FD")), EAlign::Right);
	CurY += MpBarH + 8.f;

	// ---- Combat Telemetry Stat Grid ----
	DrawStatGrid(D, BgLayer, ForeLayer, StatCells, X + Pad, CurY, ContentW, 2, GridRowH);
	CurY += GridH + 8.f;

	// ---- STR / AGI / INT Row + Primary Bonus Summary ----
	const float AttrGap = 6.f;
	const float AttrBoxW = (ContentW - AttrGap * 2.f) / 3.f;
	const struct { EKWHeroAttr Kind; const TCHAR* Short; float Val; } AttrItems[3] = {
		{ EKWHeroAttr::Strength, TEXT("STR"), StrVal },
		{ EKWHeroAttr::Agility, TEXT("AGI"), AgiVal },
		{ EKWHeroAttr::Intelligence, TEXT("INT"), IntVal }
	};
	for (int32 AIdx = 0; AIdx < 3; ++AIdx)
	{
		const float Ax = X + Pad + AIdx * (AttrBoxW + AttrGap);
		const bool bPrim = Def.Classification == AttrItems[AIdx].Kind;
		const FLinearColor ACol = UKWHeroData::GetAttrColor(AttrItems[AIdx].Kind);
		D.L = BgLayer;
		D.Chamfer(Ax, CurY, AttrBoxW, AttrRowH, 4.f, 2.f, 4.f, 2.f, bPrim ? WithA(ACol, 0.24f) : Hex(TEXT("081C2C"), 0.85f));
		D.L = ForeLayer;
		D.ChamferStroke(Ax, CurY, AttrBoxW, AttrRowH, 4.f, 2.f, 4.f, 2.f, bPrim ? ACol : WithA(ACol, 0.42f), bPrim ? 1.5f : 1.f);
		const FString Lbl = bPrim ? FString::Printf(TEXT("\u2605 %s"), AttrItems[AIdx].Short) : FString(AttrItems[AIdx].Short);
		D.TextV(Lbl, Ax + 8.f, CurY + AttrRowH * 0.5f, Font(TEXT("Black"), 7.4f), ACol);
		D.TextV(FString::FromInt(FMath::RoundToInt(AttrItems[AIdx].Val)), Ax + AttrBoxW - 8.f, CurY + AttrRowH * 0.5f, Font(TEXT("Black"), 8.8f), bPrim ? White : Light, EAlign::Right);
	}
	CurY += AttrRowH + 5.f;

	D.L = ForeLayer;
	for (const FString& Line : AttrLines)
	{
		D.Text(Line, X + Pad, CurY, SmallF, Lerp(AttrCol, Silver, 0.42f));
		CurY += SmallLineH;
	}
	CurY += 4.f;

	// ---- Active Statuses & Buffs Row ----
	D.L = BgLayer;
	D.Rect(X + Pad, CurY, ContentW, 1.f, WithA(Accent, 0.35f));
	CurY += 6.f;
	DrawPillFlow(D, ForeLayer, StatusPills, BadgeF, X + Pad, CurY, ContentW, PillH, 5.f, 4.f, 7.f);

	D.L = BaseL;
}

// =====================================================================================================================
// 2. Hero Class Status Tooltip (Main Menu & Hero Select)
// =====================================================================================================================

void AKWHUD::PaintHeroClassStatusTooltip(FKWDraw& D, const FKWHeroClassDef& ClassDef, const FBox2f& AnchorRect, bool bPreferAbove)
{
	const int32 BaseL = D.L;
	const int32 BgLayer = BaseL + 8;
	const int32 ForeLayer = BaseL + 9;

	const FLinearColor AttrCol = UKWHeroData::GetAttrColor(ClassDef.Classification);
	const FLinearColor Accent = ClassDef.Color;
	const bool bRanged = UKWHeroData::IsRangedClass(ClassDef.Id);
	const bool bSupport = UKWHeroData::IsSupportClass(ClassDef.Id);

	FString WeaponName, ArmorName;
	GetClassGearNames(ClassDef.Id, WeaponName, ArmorName);

	const FSlateFontInfo TitleF = Font(TEXT("Black"), 10.5f);
	const FSlateFontInfo SubF = Font(TEXT("Bold"), 7.4f);
	const FSlateFontInfo BadgeF = Font(TEXT("Black"), 6.4f);
	const FSlateFontInfo SmallF = Font(TEXT("Medium"), 7.1f);
	const FSlateFontInfo GearLblF = Font(TEXT("Bold"), 6.8f);

	const float TipW = 404.f;
	const float Pad = 12.f;
	const float ContentW = TipW - Pad * 2.f;

	const FString AttrSummary = UKWHeroData::GetClassAttrBonusSummary(ClassDef);
	const TArray<FString> AttrLines = WrapTextLines(D, AttrSummary, SmallF, ContentW);
	const float SmallLineH = MeasureLineHeight(D, SmallF, 2.5f);

	const FString WeaponLine = FString::Printf(TEXT("WEAPON:  %s"), WeaponName.IsEmpty() ? TEXT("Standard Issue") : *WeaponName);
	const FString ArmorLine = FString::Printf(TEXT("ARMOR:  %s"), ArmorName.IsEmpty() ? TEXT("PC Worth Combat Frame") : *ArmorName);
	const TArray<FString> WeaponLines = WrapTextLines(D, WeaponLine, GearLblF, ContentW);
	const TArray<FString> ArmorLines = WrapTextLines(D, ArmorLine, GearLblF, ContentW);
	const float GearLineH = MeasureLineHeight(D, GearLblF, 2.5f);

	TArray<FKWStatCell> StatCells;
	StatCells.Reserve(8);
	StatCells.Add({ TEXT("BASE HP"), FString::Printf(TEXT("%s (+%.1f/s)"), *FormatNum(ClassDef.BaseHP), ClassDef.HpRegen), HpGreen, White });
	StatCells.Add({ TEXT("BASE MP"), FString::Printf(TEXT("%s (+%.1f/s)"), *FormatNum(ClassDef.BaseMP), ClassDef.MpRegen), Hex(TEXT("38BDF8")), White });
	StatCells.Add({ TEXT("BASE ATK"), FString::FromInt(FMath::RoundToInt(ClassDef.BaseATK)), Hex(TEXT("FF8A8D")), Light });
	StatCells.Add({ TEXT("BASE ARMOR"), FString::FromInt(FMath::RoundToInt(ClassDef.BaseArmor)), Hex(TEXT("FBBF24")), Light });
	StatCells.Add({ TEXT("MOVE SPEED"), FString::Printf(TEXT("%.2f m/s"), ClassDef.MoveSpeed), Hex(TEXT("7CF0C5")), Light });
	StatCells.Add({ TEXT("CRIT CHANCE"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(ClassDef.Crit * 100.f)), Gold, Light });
	StatCells.Add({ TEXT("ATTACK CD"), FString::Printf(TEXT("%.2fs (%.2f/s)"), ClassDef.AttackCD, 1.f / FMath::Max(0.2f, ClassDef.AttackCD)), Cyan, Light });
	StatCells.Add({ TEXT("RANGE"), FString::Printf(TEXT("%.1f m (%s)"), ClassDef.AttackRange, bRanged ? TEXT("Ranged") : TEXT("Melee")), Hex(TEXT("9AD7FF")), Light });

	const float HeaderH = 52.f;
	const float GridRowH = 19.f;
	const float GridH = ((StatCells.Num() + 1) / 2) * GridRowH;
	const float AttrRowH = 36.f;
	const float AttrDescH = AttrLines.Num() * SmallLineH;
	const float GearH = (WeaponLines.Num() + ArmorLines.Num()) * GearLineH + 6.f;
	const FSlateFontInfo PassiveTitleF = Font(TEXT("Black"), 7.6f);
	const bool bHasPassive = !ClassDef.PassiveName.IsEmpty();
	const TArray<FString> PassiveLines = WrapTextLines(D, ClassDef.PassiveText.ToString(), SmallF, ContentW);
	const float PassiveTitleH = MeasureLineHeight(D, PassiveTitleF, 2.f);
	const float PassiveH = bHasPassive ? PassiveTitleH + PassiveLines.Num() * SmallLineH + 8.f : 0.f;

	const float TipH = Pad + HeaderH + 6.f + PassiveH + AttrDescH + 8.f + GridH + 8.f + AttrRowH + 8.f + GearH + Pad;
	const FVector2f Pos = PlaceTooltip(D.Size, AnchorRect, MouseRef, TipW, TipH, bPreferAbove, false);
	const float X = Pos.X;
	const float Y = Pos.Y;

	DrawTooltipFrame(D, BgLayer, X, Y, TipW, TipH, Accent);

	// ---- Header: Bust Portrait + Name + Role + Primary Attr & Archetype pills ----
	float CurY = Y + Pad;
	const float PortS = 48.f;
	D.L = BgLayer;
	D.ChamferGradV(X + Pad, CurY, PortS, PortS, 7.f, 7.f, 7.f, 7.f, Lerp(Accent, Navy, 0.45f), Hex(TEXT("061420")));
	DrawClassPortrait(D, ClassDef.Id, X + Pad, CurY, PortS, PortS, 7.f);
	D.L = ForeLayer;
	D.ChamferStroke(X + Pad, CurY, PortS, PortS, 7.f, 7.f, 7.f, 7.f, Accent, 1.8f);

	const float HeadTextX = X + Pad + PortS + 10.f;
	const FString AttrShort = UKWHeroData::GetAttrShort(ClassDef.Classification);
	const float AttrPillW = D.Measure(AttrShort, BadgeF).X + 14.f;
	const float AttrBadgeX = X + TipW - Pad - AttrPillW;
	D.Chamfer(AttrBadgeX, CurY + 1.f, AttrPillW, 17.f, 4.f, 1.5f, 4.f, 1.5f, AttrCol);
	D.TextV(AttrShort, AttrBadgeX + AttrPillW * 0.5f, CurY + 9.5f, BadgeF, Ink, EAlign::Center);

	D.Text(ClassDef.DisplayName.ToString().ToUpper(), HeadTextX, CurY, TitleF, White);
	D.Text(ClassDef.Role.ToString(), HeadTextX, CurY + 18.f, SubF, Lerp(Accent, White, 0.45f));

	const FString ArchLine = FString::Printf(TEXT("%s  \u00B7  %.1fm RANGE%s"),
		bRanged ? TEXT("RANGED") : TEXT("MELEE"),
		ClassDef.AttackRange,
		bSupport ? TEXT("  \u00B7  SUPPORT HEALER") : TEXT(""));
	D.Text(ArchLine, HeadTextX, CurY + 34.f, Font(TEXT("Bold"), 6.8f), bRanged ? Cyan : Gold);
	CurY += HeaderH + 6.f;

	D.L = ForeLayer;
	if (bHasPassive)
	{
		D.Text(FString::Printf(TEXT("PASSIVE  \u00B7  %s"), *ClassDef.PassiveName.ToString().ToUpper()), X + Pad, CurY, PassiveTitleF, Gold);
		CurY += PassiveTitleH;
		for (const FString& Line : PassiveLines)
		{
			D.Text(Line, X + Pad, CurY, SmallF, Light);
			CurY += SmallLineH;
		}
		CurY += 8.f;
	}

	// ---- Primary Attribute Scaling Summary ----
	for (const FString& Line : AttrLines)
	{
		D.Text(Line, X + Pad, CurY, SmallF, Lerp(AttrCol, Silver, 0.35f));
		CurY += SmallLineH;
	}
	CurY += 8.f;

	// ---- Base Combat Stats Grid ----
	DrawStatGrid(D, BgLayer, ForeLayer, StatCells, X + Pad, CurY, ContentW, 2, GridRowH);
	CurY += GridH + 8.f;

	// ---- STR / AGI / INT Base + Per-Level Growth ----
	const float AttrGap = 6.f;
	const float AttrBoxW = (ContentW - AttrGap * 2.f) / 3.f;
	const struct { EKWHeroAttr Kind; const TCHAR* Short; float Base; float Gain; } AttrRows[3] = {
		{ EKWHeroAttr::Strength, TEXT("STR"), ClassDef.Str, ClassDef.StrGain },
		{ EKWHeroAttr::Agility, TEXT("AGI"), ClassDef.Agi, ClassDef.AgiGain },
		{ EKWHeroAttr::Intelligence, TEXT("INT"), ClassDef.Int, ClassDef.IntGain }
	};
	for (int32 AIdx = 0; AIdx < 3; ++AIdx)
	{
		const float Ax = X + Pad + AIdx * (AttrBoxW + AttrGap);
		const bool bPrim = ClassDef.Classification == AttrRows[AIdx].Kind;
		const FLinearColor ACol = UKWHeroData::GetAttrColor(AttrRows[AIdx].Kind);
		D.L = BgLayer;
		D.Chamfer(Ax, CurY, AttrBoxW, AttrRowH, 5.f, 2.f, 5.f, 2.f, bPrim ? WithA(ACol, 0.24f) : Hex(TEXT("081C2C"), 0.85f));
		D.L = ForeLayer;
		D.ChamferStroke(Ax, CurY, AttrBoxW, AttrRowH, 5.f, 2.f, 5.f, 2.f, bPrim ? ACol : WithA(ACol, 0.42f), bPrim ? 1.5f : 1.f);
		const FString Lbl = bPrim ? FString::Printf(TEXT("\u2605 %s"), AttrRows[AIdx].Short) : FString(AttrRows[AIdx].Short);
		D.Text(Lbl, Ax + 8.f, CurY + 4.f, Font(TEXT("Black"), 7.0f), ACol);
		D.Text(FString::FromInt(FMath::RoundToInt(AttrRows[AIdx].Base)), Ax + AttrBoxW - 8.f, CurY + 3.f, Font(TEXT("Black"), 8.6f), bPrim ? White : Light, EAlign::Right);
		D.Text(FString::Printf(TEXT("+%.1f / lv"), AttrRows[AIdx].Gain), Ax + AttrBoxW * 0.5f, CurY + 19.f, Font(TEXT("Bold"), 6.6f), Silver, EAlign::Center);
	}
	CurY += AttrRowH + 8.f;

	// ---- Signature Weapon & Armor ----
	D.L = BgLayer;
	D.Rect(X + Pad, CurY, ContentW, 1.f, WithA(Accent, 0.35f));
	CurY += 6.f;
	D.L = ForeLayer;
	for (const FString& Line : WeaponLines)
	{
		D.Text(Line, X + Pad, CurY, GearLblF, Hex(TEXT("FFE27A")));
		CurY += GearLineH;
	}
	for (const FString& Line : ArmorLines)
	{
		D.Text(Line, X + Pad, CurY, GearLblF, Hex(TEXT("9AD7FF")));
		CurY += GearLineH;
	}

	D.L = BaseL;
}

// =====================================================================================================================
// 3. Generic Unit Status Tooltip (Heroes delegate to PaintHeroStatusTooltip)
// =====================================================================================================================

void AKWHUD::PaintUnitStatusTooltip(FKWDraw& D, const AKWUnitBase* Unit, const FBox2f& AnchorRect, bool bPreferAbove)
{
	if (!Unit)
	{
		return;
	}
	if (const AKWHeroCharacter* Hero = Cast<AKWHeroCharacter>(Unit))
	{
		PaintHeroStatusTooltip(D, Hero, AnchorRect, bPreferAbove);
		return;
	}

	const int32 BaseL = D.L;
	const int32 BgLayer = BaseL + 8;
	const int32 ForeLayer = BaseL + 9;

	const AKWWorldBoss* Boss = Cast<AKWWorldBoss>(Unit);
	const AKWDefenseTower* Tower = Cast<AKWDefenseTower>(Unit);
	const AKWCore* Core = Cast<AKWCore>(Unit);
	const AKWPillar* Pillar = Cast<AKWPillar>(Unit);
	const AKWNeutralUnit* Neutral = Cast<AKWNeutralUnit>(Unit);
	const UKWAttributeSet* Attr = Unit->GetAttributes();

	const FLinearColor TeamCol = KWTeam::Color(Unit->GetTeam());
	FString KindTag;
	FLinearColor Accent = TeamCol;
	if (Boss)
	{
		KindTag = FString::Printf(TEXT("WORLD BOSS  \u00B7  %s (LV %d)"), *AKWWorldBoss::GetTierRoman(Boss->GetUpgradeTier()), Boss->GetBossLevel());
		Accent = Boss->GetBossId() == TEXT("BossLisa") ? Hex(TEXT("FF5A5F")) : Emerald;
	}
	else if (Tower)
	{
		// Skybridge ARAM and 3-Lane Cyber Rift towers both use the Skybridge rules, so label by lane rather than by map.
		KindTag = FString::Printf(TEXT("TIER %d %s DEFENSE TOWER"), Tower->TowerTier, *Tower->LaneId.ToString().ToUpper());
		Accent = TeamCol;
	}
	else if (Core)
	{
		KindTag = Cast<AKWInhibitor>(Core) ? TEXT("CRYSTAL INHIBITOR") : TEXT("ANCIENT REACTOR CORE");
		Accent = Gold;
	}
	else if (Pillar)
	{
		KindTag = TEXT("DESTRUCTIBLE ARENA PILLAR");
		Accent = Orange;
	}
	else if (Neutral)
	{
		switch (Neutral->GetUniteObjKind())
		{
		case EKWUniteObjKind::CenterLegendary:
			KindTag = TEXT("CENTER LEGENDARY BOSS  \u00B7  WEAKENS ALL ENEMY GOALS");
			Accent = Gold;
			break;
		case EKWUniteObjKind::TopObjective:
			KindTag = TEXT("TOP OBJECTIVE BOSS  \u00B7  WEAKENS TOP GOAL");
			Accent = Hex(TEXT("38BDF8"));
			break;
		case EKWUniteObjKind::BotObjective:
			KindTag = TEXT("BOT OBJECTIVE BOSS  \u00B7  TEAM SHIELD & EXP");
			Accent = Hex(TEXT("FB923C"));
			break;
		case EKWUniteObjKind::BuffAttack:
			KindTag = TEXT("WILD BUFF MONSTER  \u00B7  ATTACK BUFF");
			Accent = Orange;
			break;
		case EKWUniteObjKind::BuffSpeed:
			KindTag = TEXT("WILD BUFF MONSTER  \u00B7  SPEED BUFF");
			Accent = Cyan;
			break;
		default:
			KindTag = Neutral->IsBluMonster()
				? FString::Printf(TEXT("TROPICAL WILD MONSTER  \u00B7  TIER %d"), Neutral->GetTier())
				: FString::Printf(TEXT("NEUTRAL CREEP  \u00B7  TIER %d"), Neutral->GetTier());
			Accent = Gold;
			break;
		}
	}
	else if (Unit->GetKind() == EKWUnitKind::Minion)
	{
		const AKWMinion* MinionUnit = Cast<AKWMinion>(Unit);
		const int32 EmpowerTier = MinionUnit ? MinionUnit->GetTowerEmpowerTier() : 0;
		if (EmpowerTier >= 2)
		{
			KindTag = FString::Printf(TEXT("%s TITAN MINION  \u00B7  2 TOWERS"), *KWTeam::Name(Unit->GetTeam()).ToUpper());
			Accent = Gold;
		}
		else if (EmpowerTier == 1)
		{
			KindTag = FString::Printf(TEXT("%s SUPER MINION  \u00B7  1 TOWER"), *KWTeam::Name(Unit->GetTeam()).ToUpper());
			Accent = Gold;
		}
		else
		{
			KindTag = FString::Printf(TEXT("%s LANE MINION"), *KWTeam::Name(Unit->GetTeam()).ToUpper());
			Accent = TeamCol;
		}
	}
	else
	{
		KindTag = TEXT("ARENA UNIT");
	}

	const float Hp = Unit->GetHealth();
	const float MaxHp = FMath::Max(1.f, Unit->GetMaxHealth());
	const float Mp = Unit->GetMana();
	const float MaxMp = Unit->GetMaxMana();
	const float Shield = Unit->GetShield();
	const float Atk = Attr ? Attr->GetAttackDamage() : 0.f;
	const float Armor = Attr ? Attr->GetArmor() : 0.f;
	const float MagicResist = Attr ? Attr->GetMagicResist() : 0.25f;
	const float MoveSpeedMps = (Attr ? Attr->GetMoveSpeed() : 0.f) / 100.f;
	const float RangeM = Tower ? (Tower->AttackRangeCm / 100.f) : ((Attr ? Attr->GetAttackRange() : 0.f) / 100.f);
	const int32 PhysDrPct = FMath::RoundToInt((1.f - UKWCombat::ArmorMultiplier(Armor)) * 100.f);

	TArray<FKWStatCell> StatCells;
	StatCells.Add({ TEXT("ATK"), FString::FromInt(FMath::RoundToInt(Atk)), Hex(TEXT("FF8A8D")), White });
	StatCells.Add({ TEXT("ARMOR"), FString::Printf(TEXT("%d (%d%% DR)"), FMath::RoundToInt(Armor), PhysDrPct), Hex(TEXT("FBBF24")), Light });
	StatCells.Add({ TEXT("MAGIC RESIST"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(MagicResist * 100.f)), Hex(TEXT("9AD7FF")), Light });
	StatCells.Add({ TEXT("MOVE SPEED"), MoveSpeedMps > 0.05f ? FString::Printf(TEXT("%.2f m/s"), MoveSpeedMps) : TEXT("Stationary"), Hex(TEXT("7CF0C5")), Light });
	if (RangeM > 0.1f)
	{
		StatCells.Add({ TEXT("ATTACK RANGE"), FString::Printf(TEXT("%.1f m"), RangeM), Cyan, Light });
	}
	if (Boss)
	{
		StatCells.Add({ TEXT("TEAM BOUNTY"), FString::Printf(TEXT("%s g / %s XP"), *FormatNum(Boss->TeamGold), *FormatNum(Boss->TeamXp)), Gold, Hex(TEXT("FFE27A")) });
	}
	else if (Tower)
	{
		StatCells.Add({ TEXT("VS HEROES"), FString::Printf(TEXT("+%d%% CURRENT HP, +%d/HIT"), FMath::RoundToInt(AKWDefenseTower::HeroCurrentHpDamagePct * 100.f), FMath::RoundToInt(AKWDefenseTower::HeroCurrentHpRampPerHit * 100.f)), Hex(TEXT("FF8A8D")), Hex(TEXT("FCA5A5")) });
		if (Tower->GetDefensePenetrationPct() > 0.001f)
		{
			StatCells.Add({ TEXT("DEFENSE PEN"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Tower->GetDefensePenetrationPct() * 100.f)), Orange, Hex(TEXT("FDBA74")) });
		}
		if (Tower->IsSkybridgeRules())
		{
			const float MaxMult = 1.f + (float)Tower->MaxRampStacks * Tower->SameTargetRampPerHit;
			StatCells.Add({ TEXT("SAME-TARGET RAMP"), FString::Printf(TEXT("+%d%%/HIT (MAX %.1fx)"), FMath::RoundToInt(Tower->SameTargetRampPerHit * 100.f), MaxMult), Hex(TEXT("FF8A8D")), Hex(TEXT("FCA5A5")) });
		}
		const int32 FortDmgPct = FMath::RoundToInt((Tower->GetNoMinionDamageMultiplier() - 1.f) * 100.f);
		const int32 FortDrPct = FMath::RoundToInt(Tower->GetNoMinionDamageReductionPct() * 100.f);
		StatCells.Add({ TEXT("BACKDOOR FORTIFY"), FString::Printf(TEXT("+%d%% DMG / %d%% DR"), FortDmgPct, FortDrPct), Hex(TEXT("F59E0B")), Tower->IsFortifiedNoMinions() ? Hex(TEXT("FDE68A")) : Light });
		StatCells.Add({ TEXT("TEAM BOUNTY"), FormatNum(Tower->GetTeamGoldBounty()) + TEXT(" g"), Gold, Hex(TEXT("FFE27A")) });
	}
	else if (Cast<AKWInhibitor>(Unit))
	{
		StatCells.Add({ TEXT("DAMAGE TYPE"), TEXT("IGNORES DEFENSE"), Orange, Hex(TEXT("FDBA74")) });
		StatCells.Add({ TEXT("SAME-TARGET RAMP"), FString::Printf(TEXT("+%d%%/HIT (MAX %.1fx)"), FMath::RoundToInt(AKWInhibitor::RampPerHit * 100.f),
			AKWInhibitor::DamageMultiplier(AKWInhibitor::MaxStacks)), Hex(TEXT("FF8A8D")), Hex(TEXT("FCA5A5")) });
		StatCells.Add({ TEXT("VS HEROES"), FString::Printf(TEXT("+%d%% / HERO LEVEL"), FMath::RoundToInt(AKWInhibitor::HeroLevelBonus * 100.f)), Hex(TEXT("FF8A8D")), Hex(TEXT("FCA5A5")) });
	}
	else if (Unit->GetGoldBounty() > 0.f)
	{
		StatCells.Add({ TEXT("BOUNTY"), FString::Printf(TEXT("%s g / %s XP"), *FormatNum(Unit->GetGoldBounty()), *FormatNum(Unit->GetXpBounty())), Gold, Hex(TEXT("FFE27A")) });
	}
	if (Neutral && Neutral->GetEnergyDropCount() > 0)
	{
		if (const AKWGameState* UniteGS = GetKWGameState(); UniteGS && UniteGS->IsUniteMode())
		{
			StatCells.Add({ TEXT("ENERGY DROP"), FString::Printf(TEXT("+%d ORBS"), Neutral->GetEnergyDropCount()), Cyan, Gold });
		}
	}

	TArray<FKWTooltipPill> Pills;
	if (Unit->IsDead())
	{
		Pills.Add({ TEXT("DESTROYED / DEAD"), HpLow, White, true });
	}
	if (Unit->IsStunned())
	{
		Pills.Add({ FString::Printf(TEXT("STUNNED (%.1fs)"), Unit->GetStunRemaining()), Hex(TEXT("EF4444")), White, true });
	}
	{
		TArray<AKWUnitBase::FStatusBadge> Badges;
		Unit->GetStatusBadges(Badges);
		for (const AKWUnitBase::FStatusBadge& B : Badges)
		{
			Pills.Add({ B.Text, B.Color, Ink, true });
		}
	}
	if (Shield > 0.5f)
	{
		Pills.Add({ FString::Printf(TEXT("SHIELD +%s"), *FormatNum(Shield)), Cyan, Ink, true });
	}
	if (Boss && Boss->GetTelegraphProgress() > 0.01f && !Boss->GetSkillName().IsEmpty())
	{
		Pills.Add({ FString::Printf(TEXT("CHARGING: %s"), *Boss->GetSkillName().ToString().ToUpper()), Hex(TEXT("F59E0B")), Ink, true });
	}
	if (Tower)
	{
		if (Tower->IsFortifiedNoMinions())
		{
			const int32 FortDmgPct = FMath::RoundToInt((Tower->GetNoMinionDamageMultiplier() - 1.f) * 100.f);
			const int32 FortDrPct = FMath::RoundToInt(Tower->GetNoMinionDamageReductionPct() * 100.f);
			Pills.Add({ FString::Printf(TEXT("FORTIFIED (NO MINIONS): +%d%% DMG \u00B7 -%d%% DMG TAKEN"), FortDmgPct, FortDrPct), Hex(TEXT("F59E0B")), Ink, true });
		}
		if (Tower->bLateWeakened)
		{
			Pills.Add({ FString::Printf(TEXT("WEAKENED: DEFENSE AT %d%%"), FMath::RoundToInt(AKWDefenseTower::LateDefenseMult * 100.f)), HpLow, White, true });
		}
		Pills.Add({ FString::Printf(TEXT("TRUE SIGHT %.0fm"), Tower->TrueSightRadiusCm / 100.f), Cyan, White, false });
		if (Tower->IsSkybridgeRules())
		{
			Pills.Add({ TEXT("CLOSEST TARGET \u00B7 HERO AGGRO SHIFT"), Orange, White, false });
			if (Tower->GetConsecutiveHitStacks() > 0)
			{
				Pills.Add({ FString::Printf(TEXT("HEAT x%d (%.1fx DMG)"), Tower->GetConsecutiveHitStacks(), Tower->GetCurrentRampMultiplier()), HpLow, White, true });
			}
		}
		if (Tower->IsHeroAggroActive())
		{
			Pills.Add({ TEXT("HERO AGGRO LOCKED"), HpLow, White, true });
		}
	}
	if (const AKWMinion* MinionUnit = Cast<AKWMinion>(Unit); MinionUnit && MinionUnit->GetTowerEmpowerTier() > 0)
	{
		const int32 SizePct = FMath::RoundToInt((MinionUnit->GetMinionScale() - 1.f) * 100.f);
		Pills.Add({ FString::Printf(TEXT("TOWER EMPOWERED: +%d%% SIZE"), SizePct), Gold, Ink, true });
	}
	if (Core)
	{
		Pills.Add({ TEXT("BASIC ATTACKS & MINIONS ONLY"), Gold, Ink, true });
		if (const AKWInhibitor* Inhib = Cast<AKWInhibitor>(Core))
		{
			Pills.Add({ TEXT("BURNS HEROES WHEN NO MINIONS ARE NEAR"), Orange, White, false });
			Pills.Add({ TEXT("KILLS HEROES WHO COME ALONE"), HpLow, White, false });
			if (Inhib->GetHitStacks() > 0)
			{
				Pills.Add({ FString::Printf(TEXT("HEAT x%d (%.1fx DMG)"), Inhib->GetHitStacks(), AKWInhibitor::DamageMultiplier(Inhib->GetHitStacks())), HpLow, White, true });
			}
		}
	}
	if (Pillar)
	{
		Pills.Add({ TEXT("WALL SLAM HAZARD (+15% DMG \u00B7 1.0s STUN)"), Orange, White, false });
	}

	const FSlateFontInfo TitleF = Font(TEXT("Black"), 10.f);
	const FSlateFontInfo SubF = Font(TEXT("Bold"), 7.0f);
	const FSlateFontInfo BadgeF = Font(TEXT("Black"), 6.4f);
	const FSlateFontInfo BarTxtF = Font(TEXT("Bold"), 7.0f, 1.f);

	const float TipW = 352.f;
	const float Pad = 12.f;
	const float ContentW = TipW - Pad * 2.f;

	const float HeaderH = 34.f;
	const float HpBarH = 18.f;
	const float MpBarH = MaxMp > 0.f ? 14.f : 0.f;
	const float VitalsH = HpBarH + (MaxMp > 0.f ? (4.f + MpBarH) : 0.f);
	const float GridRowH = 19.f;
	const float GridH = ((StatCells.Num() + 1) / 2) * GridRowH;
	const float PillH = 18.f;
	const float PillsH = Pills.Num() > 0 ? (MeasurePillFlowHeight(D, Pills, BadgeF, ContentW, PillH, 5.f, 4.f, 7.f) + 8.f) : 0.f;

	const float TipH = Pad + HeaderH + 8.f + VitalsH + 8.f + GridH + PillsH + Pad;
	const FVector2f Pos = PlaceTooltip(D.Size, AnchorRect, MouseRef, TipW, TipH, bPreferAbove, false);
	const float X = Pos.X;
	const float Y = Pos.Y;

	DrawTooltipFrame(D, BgLayer, X, Y, TipW, TipH, Accent);

	// ---- Header ----
	float CurY = Y + Pad;
	D.L = ForeLayer;
	const FString LvTxt = FString::Printf(TEXT("LV %d"), Unit->GetUnitLevel());
	const float LvPillW = D.Measure(LvTxt, BadgeF).X + 12.f;
	D.Chamfer(X + TipW - Pad - LvPillW, CurY + 1.f, LvPillW, 16.f, 4.f, 1.5f, 4.f, 1.5f, WithA(Gold, 0.24f));
	D.ChamferStroke(X + TipW - Pad - LvPillW, CurY + 1.f, LvPillW, 16.f, 4.f, 1.5f, 4.f, 1.5f, Gold, 1.f);
	D.TextV(LvTxt, X + TipW - Pad - LvPillW * 0.5f, CurY + 9.f, BadgeF, Gold, EAlign::Center);

	const FString UnitNameUpper = Unit->GetDisplayName().ToString().ToUpper();
	const float MaxUnitTitleW = FMath::Max(80.f, ContentW - LvPillW - 8.f);
	const FSlateFontInfo UnitTitleUseF = (D.Measure(UnitNameUpper, TitleF).X > MaxUnitTitleW) ? Font(TEXT("Black"), 8.6f) : TitleF;
	D.Text(UnitNameUpper, X + Pad, CurY, UnitTitleUseF, White);
	D.Text(KindTag, X + Pad, CurY + 18.f, SubF, Lerp(Accent, White, 0.35f));
	CurY += HeaderH + 8.f;

	// ---- Vitals ----
	const bool bFriend = IsFriendly(Unit);
	const float HpPct = FMath::Clamp(Hp / MaxHp, 0.f, 1.f);
	D.Bar(X + Pad, CurY, ContentW, HpBarH, HpPct,
		bFriend ? Hex(TEXT("15803D")) : Hex(TEXT("B91C1C")),
		bFriend ? HpGreen : Hex(TEXT("EF4444")),
		Hex(TEXT("061420")), 4.f);
	if (Shield > 0.5f)
	{
		const float ShFrac = FMath::Clamp(Shield / MaxHp, 0.f, 1.f);
		const float ShX = X + Pad + FMath::Min(ContentW * HpPct, ContentW * (1.f - ShFrac));
		D.Rect(ShX, CurY, ContentW * ShFrac, HpBarH, FLinearColor(0.92f, 0.96f, 1.f, 0.72f));
	}
	D.TextV(TEXT("HP"), X + Pad + 6.f, CurY + HpBarH * 0.5f, BadgeF, White);
	D.TextV(FString::Printf(TEXT("%s / %s  (%d%%)"), *FormatNum(Hp), *FormatNum(MaxHp), FMath::RoundToInt(HpPct * 100.f)),
		X + TipW * 0.5f, CurY + HpBarH * 0.5f, BarTxtF, White, EAlign::Center);
	CurY += HpBarH;

	if (MaxMp > 0.f)
	{
		CurY += 4.f;
		D.Bar(X + Pad, CurY, ContentW, MpBarH, FMath::Clamp(Mp / MaxMp, 0.f, 1.f), Hex(TEXT("1565C0")), Hex(TEXT("38BDF8")), Hex(TEXT("061420")), 3.f);
		D.TextV(TEXT("MP"), X + Pad + 6.f, CurY + MpBarH * 0.5f, BadgeF, White);
		D.TextV(FString::Printf(TEXT("%s / %s"), *FormatNum(Mp), *FormatNum(MaxMp)), X + TipW * 0.5f, CurY + MpBarH * 0.5f, BarTxtF, White, EAlign::Center);
		CurY += MpBarH;
	}
	CurY += 8.f;

	// ---- Stats Grid ----
	DrawStatGrid(D, BgLayer, ForeLayer, StatCells, X + Pad, CurY, ContentW, 2, GridRowH);
	CurY += GridH;

	// ---- Status Pills ----
	if (Pills.Num() > 0)
	{
		CurY += 8.f;
		DrawPillFlow(D, ForeLayer, Pills, BadgeF, X + Pad, CurY, ContentW, PillH, 5.f, 4.f, 7.f);
	}

	D.L = BaseL;
}

// =====================================================================================================================
// 4. Skill Tooltip (Console, Main Menu, Hero Select)
// =====================================================================================================================

void AKWHUD::PaintSkillTooltip(FKWDraw& D, FName ClassId, const FKWSkillDef& Sk, int32 Rank, int32 MaxRank,
	float ManaCost, float Cooldown, const FString& KeyLabel, const FBox2f& AnchorRect, bool bPreferAbove)
{
	const int32 BaseL = D.L;
	const int32 BgLayer = BaseL + 8;
	const int32 ForeLayer = BaseL + 9;

	const FLinearColor Accent = Sk.VfxColor;
	const FSlateFontInfo TitleF = Font(TEXT("Black"), 10.f);
	const FSlateFontInfo TagF = Font(TEXT("Bold"), 7.0f);
	const FSlateFontInfo DescF = Font(TEXT("Medium"), 7.6f);
	const FSlateFontInfo BadgeF = Font(TEXT("Black"), 6.4f);

	const float TipW = 384.f;
	const float Pad = 12.f;
	const float ContentW = TipW - Pad * 2.f;
	const float IconS = 50.f;

	// Rank / Preview badge
	FString RankBadge;
	FLinearColor RankCol = Gold;
	if (MaxRank <= 0)
	{
		RankBadge = TEXT("PREVIEW");
		RankCol = Cyan;
	}
	else if (Rank <= 0)
	{
		RankBadge = FString::Printf(TEXT("UNLOCK LV %d"), Sk.UnlockLevel);
		RankCol = Hex(TEXT("F59E0B"));
	}
	else
	{
		RankBadge = FString::Printf(TEXT("RANK %d / %d"), Rank, MaxRank);
		RankCol = Gold;
	}
	const float RankPillW = D.Measure(RankBadge, BadgeF).X + 14.f;

	// Title wrapped safely so long names never collide with the Rank badge
	const FString TitleStr = KeyLabel.IsEmpty()
		? Sk.DisplayName.ToString()
		: FString::Printf(TEXT("[%s]  %s"), *KeyLabel, *Sk.DisplayName.ToString());
	const float TitleMaxW = FMath::Max(100.f, ContentW - IconS - 10.f - RankPillW - 8.f);
	const TArray<FString> TitleLines = WrapTextLines(D, TitleStr, TitleF, TitleMaxW);
	const float TitleLineH = MeasureLineHeight(D, TitleF, 1.5f);

	// Damage Type / Element / Targeting Shape tag line
	FLinearColor DmgTypeCol = Hex(TEXT("FF8A8D"));
	FString DmgTypeStr = SkillDamageTypeLabel(Sk.DamageType, DmgTypeCol);
	if (Sk.DamageType == EKWDamageType::Heal && Sk.HealAmount <= 0.f)
	{
		DmgTypeStr = TEXT("Utility");
		DmgTypeCol = Cyan;
	}
	const FString ElemStr = TitleCaseElement(Sk.Element);
	const FString ShapeStr = SkillShapeLabel(Sk);
	const FString TagLine = ElemStr.IsEmpty()
		? FString::Printf(TEXT("%s  \u00B7  %s"), *DmgTypeStr, *ShapeStr)
		: FString::Printf(TEXT("%s  \u00B7  %s  \u00B7  %s"), *DmgTypeStr, *ElemStr, *ShapeStr);
	const float TagLineH = MeasureLineHeight(D, TagF, 2.f);

	const float HeaderTextH = TitleLines.Num() * TitleLineH + 2.f + TagLineH;
	const float HeaderH = FMath::Max(IconS, HeaderTextH);

	// Full word-wrapped description (with smart fallback if empty)
	const FString DescStr = Sk.Description.IsEmpty() ? AutoDescribeSkill(Sk) : Sk.Description.ToString();
	const TArray<FString> DescLines = WrapTextLines(D, DescStr, DescF, ContentW);
	const float DescLineH = MeasureLineHeight(D, DescF, 3.f);
	const float DescH = DescLines.Num() * DescLineH;

	// Live Stats Grid
	const int32 EffRank = FMath::Max(1, Rank);
	const float LiveDmg = Sk.BaseDamage + Sk.DamagePerRank * (float)(EffRank - 1);
	TArray<FKWStatCell> StatCells;
	StatCells.Add({ TEXT("MANA"), ManaCost > 0.f ? FString::FromInt(FMath::RoundToInt(ManaCost)) : TEXT("Free"), Hex(TEXT("7CC4FF")), Hex(TEXT("BAE6FD")) });
	StatCells.Add({ TEXT("COOLDOWN"), FString::Printf(TEXT("%.1fs"), Cooldown), Cyan, White });
	StatCells.Add({ TEXT("RANGE"), Sk.Range > 0.f ? FString::Printf(TEXT("%.1f m"), Sk.Range) : TEXT("Self"), Hex(TEXT("94A3B8")), Light });
	StatCells.Add({ TEXT("RADIUS"), FString::Printf(TEXT("%.1f m"), Sk.Radius), Hex(TEXT("94A3B8")), Light });
	if (Sk.BaseDamage > 0.f)
	{
		const FString DmgVal = Sk.DamagePerRank > 0.f
			? FString::Printf(TEXT("%d (+%d/rk)"), FMath::RoundToInt(LiveDmg), FMath::RoundToInt(Sk.DamagePerRank))
			: FString::FromInt(FMath::RoundToInt(LiveDmg));
		StatCells.Add({ TEXT("DAMAGE"), DmgVal, DmgTypeCol, White });
		StatCells.Add({ TEXT("SCALING"), Sk.DamageType == EKWDamageType::Physical ? TEXT("+45% ATK \u00B7 AMP") : TEXT("AMP"), Hex(TEXT("C084FC")), Silver });
	}
	const float GridRowH = 19.f;
	const float GridH = ((StatCells.Num() + 1) / 2) * GridRowH;

	// Effect Pills Footer
	auto ScaleSelfEffect = [EffRank](float Base) -> int32
	{
		return FMath::RoundToInt(Base + (EffRank - 1) * FMath::RoundToFloat(Base * 0.22f));
	};
	TArray<FKWTooltipPill> EffectPills;
	if (Sk.Stun > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("STUN %.1fs"), Sk.Stun), Gold, Ink, true });
	}
	if (Sk.StunImmuneSeconds > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("STUN IMMUNE %.1fs"), Sk.StunImmuneSeconds), Hex(TEXT("FF5A5F")), White, true });
	}
	if (Sk.PullStrength > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("PULL %.1fm"), Sk.PullStrength), Hex(TEXT("A855F7")), White, false });
	}
	if (Sk.Knockback > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("KNOCKBACK %.1fm"), Sk.Knockback), Orange, White, false });
	}
	if (Sk.DashDist > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("%s %.1fm"), Sk.MoveMode == EKWSkillMove::Blink ? TEXT("BLINK") : Sk.MoveMode == EKWSkillMove::DashBack ? TEXT("LEAP BACK") : TEXT("DASH"), Sk.DashDist), Emerald, White, false });
	}
	auto PctOf = [](float V) { return FMath::RoundToInt(V * 100.f); };
	if (Sk.SlowPct > 0.f) EffectPills.Add({ FString::Printf(TEXT("SLOW %d%% %.1fs"), PctOf(Sk.SlowPct), Sk.SlowSeconds), Hex(TEXT("7DD3FC")), Ink, true });
	if (Sk.DotKind != EKWDotKind::None)
	{
		const bool bBurn = Sk.DotKind == EKWDotKind::Burn, bBleed = Sk.DotKind == EKWDotKind::Bleed;
		EffectPills.Add({ FString::Printf(TEXT("%s +%d%% %.0fs"), bBurn ? TEXT("BURN") : bBleed ? TEXT("BLEED") : TEXT("POISON"), PctOf(Sk.DotPct), Sk.DotSeconds),
			Hex(bBurn ? TEXT("FB923C") : bBleed ? TEXT("EF4444") : TEXT("A3E635")), bBleed ? White : Ink, true });
	}
	if (Sk.ExecuteBonusPct > 0.f) EffectPills.Add({ FString::Printf(TEXT("EXECUTE +%d%%"), PctOf(Sk.ExecuteBonusPct)), Hex(TEXT("EF4444")), White, true });
	if (Sk.ControlledBonusPct > 0.f) EffectPills.Add({ FString::Printf(TEXT("+%d%% VS SLOWED"), PctOf(Sk.ControlledBonusPct)), Hex(TEXT("7DD3FC")), Ink, true });
	if (Sk.MarkHits > 0) EffectPills.Add({ FString::Printf(TEXT("MARK +%d%% x%d"), PctOf(Sk.MarkPct), Sk.MarkHits), Hex(TEXT("C4B5FD")), Ink, true });
	if (Sk.ResistShred > 0.f) EffectPills.Add({ FString::Printf(TEXT("MAGIC RES -%d"), PctOf(Sk.ResistShred)), Hex(TEXT("E879F9")), Ink, true });
	if (Sk.HealPerHeroHit > 0.f) EffectPills.Add({ FString::Printf(TEXT("HEAL %d / HERO HIT"), ScaleSelfEffect(Sk.HealPerHeroHit)), HpGreen, Ink, true });
	if (Sk.HealPctOfDamage > 0.f) EffectPills.Add({ FString::Printf(TEXT("HEAL %d%% OF DMG"), PctOf(Sk.HealPctOfDamage)), HpGreen, Ink, true });
	if (Sk.MoveSpeedPct > 0.f) EffectPills.Add({ FString::Printf(TEXT("SPEED +%d%% %.1fs"), PctOf(Sk.MoveSpeedPct), Sk.MoveSpeedSeconds), Hex(TEXT("86EFAC")), Ink, true });
	if (Sk.AttackSpeedPct > 0.f) EffectPills.Add({ FString::Printf(TEXT("ATK SPEED +%d%% %.0fs"), PctOf(Sk.AttackSpeedPct), Sk.AttackSpeedSeconds), Gold, Ink, true });
	if (Sk.ForcedCrits > 0) EffectPills.Add({ FString::Printf(TEXT("%d SURE CRITS"), Sk.ForcedCrits), Gold, Ink, true });
	if (Sk.KillRefundPct > 0.f) EffectPills.Add({ FString::Printf(TEXT("KILL: CD -%d%%"), PctOf(Sk.KillRefundPct)), Cyan, Ink, true });
	if (Sk.ShieldAmount > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("SHIELD %d"), ScaleSelfEffect(Sk.ShieldAmount)), Cyan, White, false });
	}
	if (Sk.HealAmount > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("%s %d"), Sk.bGlobalHeal ? TEXT("GLOBAL HEAL") : TEXT("HEAL"), ScaleSelfEffect(Sk.HealAmount)), HpGreen, Ink, true });
	}
	if (Sk.TeamDefenseBonus > 0.f && Sk.TeamDefenseDuration > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("TEAM DEF +%d (%.0fs)"), FMath::RoundToInt(Sk.TeamDefenseBonus), Sk.TeamDefenseDuration), Gold, Ink, true });
	}
	if (Sk.DefenseBreakPctPerHit > 0.f)
	{
		EffectPills.Add({ FString::Printf(TEXT("DEF BREAK -%d%%/HIT"), FMath::RoundToInt(Sk.DefenseBreakPctPerHit * 100.f)), Orange, Ink, true });
	}
	if (Sk.bSynergyFullReset)
	{
		EffectPills.Add({ TEXT("AGI+POW: 100% CD RESET (2-5 HITS)"), Cyan, Ink, true });
	}
	if (Sk.bGrantsOverdrive)
	{
		EffectPills.Add({ TEXT("OVERDRIVE 5.5s"), Gold, White, false });
	}
	if (Sk.AwakeningDuration > 0.f)
	{
		EffectPills.Add({
			Sk.LimitBreakBonusPct > 0.f
				? FString::Printf(TEXT("AWAKEN %.0fs (+%d%% LB)"), Sk.AwakeningDuration, FMath::RoundToInt(Sk.LimitBreakBonusPct * 100.f))
				: FString::Printf(TEXT("AWAKEN %.0fs"), Sk.AwakeningDuration),
			Cyan, Ink, true
		});
	}
	EffectPills.Add({ FString::Printf(TEXT("UNLOCK LV %d"), Sk.UnlockLevel), Hex(TEXT("3B5163")), Silver, false });

	const float PillH = 18.f;
	const float PillsH = MeasurePillFlowHeight(D, EffectPills, BadgeF, ContentW, PillH, 5.f, 4.f, 7.f);

	const float TipH = Pad + HeaderH + 10.f + DescH + 8.f + GridH + 8.f + PillsH + Pad;
	const FVector2f Pos = PlaceTooltip(D.Size, AnchorRect, MouseRef, TipW, TipH, bPreferAbove, false);
	const float X = Pos.X;
	const float Y = Pos.Y;

	DrawTooltipFrame(D, BgLayer, X, Y, TipW, TipH, Accent);

	// ---- Header: Icon + Title + Rank Badge + Tags ----
	float CurY = Y + Pad;
	const FSlateBrush* IconBrush = GetHeroSkillIcon(ClassId, Sk.Slot);
	D.L = BgLayer;
	D.ChamferGradV(X + Pad, CurY, IconS, IconS, 6.f, 6.f, 6.f, 6.f, Lerp(Accent, Navy, 0.42f), Hex(TEXT("061420")));
	if (IconBrush)
	{
		D.TexChamfer(*IconBrush, X + Pad, CurY, IconS, IconS, 6.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
	}
	D.L = ForeLayer;
	if (!IconBrush)
	{
		DrawSkillGlyph(D, Sk.Slot, FVector2f(X + Pad + IconS * 0.5f, CurY + IconS * 0.5f), IconS * 0.64f, Light);
	}
	D.ChamferStroke(X + Pad, CurY, IconS, IconS, 6.f, 6.f, 6.f, 6.f, WithA(Accent, 0.95f), 1.6f);

	// Top-right Rank pill
	const float RankPillX = X + TipW - Pad - RankPillW;
	D.Chamfer(RankPillX, CurY + 1.f, RankPillW, 17.f, 4.f, 1.5f, 4.f, 1.5f, WithA(RankCol, 0.24f));
	D.ChamferStroke(RankPillX, CurY + 1.f, RankPillW, 17.f, 4.f, 1.5f, 4.f, 1.5f, RankCol, 1.1f);
	D.TextV(RankBadge, RankPillX + RankPillW * 0.5f, CurY + 9.5f, BadgeF, RankCol, EAlign::Center);

	const float HeadTextX = X + Pad + IconS + 10.f;
	float Hty = CurY;
	for (const FString& Line : TitleLines)
	{
		D.Text(Line, HeadTextX, Hty, TitleF, White);
		Hty += TitleLineH;
	}
	D.Text(TagLine, HeadTextX, Hty + 2.f, TagF, DmgTypeCol);
	CurY += HeaderH + 4.f;

	D.L = BgLayer;
	D.Rect(X + Pad, CurY, ContentW, 1.f, WithA(Accent, 0.38f));
	CurY += 6.f;

	// ---- Full Word-Wrapped Description ----
	D.L = ForeLayer;
	for (const FString& Line : DescLines)
	{
		D.Text(Line, X + Pad, CurY, DescF, Silver);
		CurY += DescLineH;
	}
	CurY += 8.f;

	// ---- Stats Grid ----
	DrawStatGrid(D, BgLayer, ForeLayer, StatCells, X + Pad, CurY, ContentW, 2, GridRowH);
	CurY += GridH + 8.f;

	// ---- Effect Pills ----
	DrawPillFlow(D, ForeLayer, EffectPills, BadgeF, X + Pad, CurY, ContentW, PillH, 5.f, 4.f, 7.f);

	D.L = BaseL;
}

// =====================================================================================================================
// 5. Item Tooltip (Inventory, Shop, Build Guide, Scoreboard)
// =====================================================================================================================

void AKWHUD::PaintItemTooltip(FKWDraw& D, const FKWItemDef* Def, const UKWItemComponent* Items, int32 OwnedSlotIdx,
	const FString& OwnerName, int32 Charges, bool bShowBuyContext, const FBox2f& AnchorRect, bool bPreferRight)
{
	if (!Def)
	{
		return;
	}

	const int32 BaseL = D.L;
	const int32 BgLayer = BaseL + 8;
	const int32 ForeLayer = BaseL + 9;

	const bool bIsCore = UKWItemData::IsCoreItem(*Def);
	const int32 MaxLvl = FMath::Max(1, Def->MaxUpgradeLevel);
	int32 ResolvedSlot = OwnedSlotIdx;
	if (ResolvedSlot < 0 && bIsCore && Items)
	{
		ResolvedSlot = Items->FindSlot(Def->Id);
	}
	const bool bOwnsCore = bIsCore && ResolvedSlot >= 0 && Items != nullptr;
	const int32 CurLvl = bOwnsCore ? FMath::Clamp(Items->GetSlotLevel(ResolvedSlot), 1, MaxLvl) : 1;
	const bool bCoreMax = bOwnsCore && CurLvl >= MaxLvl;

	FLinearColor TierCol = Cyan;
	const FString TierLabel = ItemTierBadgeLabel(*Def, bOwnsCore ? CurLvl : 0, MaxLvl, TierCol);
	const FLinearColor Accent = (bIsCore || Def->Tier >= 2 || Def->Tier <= 0) ? TierCol : Def->Color;

	const FSlateFontInfo TitleF = Font(TEXT("Black"), 10.f);
	const FSlateFontInfo PriceF = Font(TEXT("Black"), 9.4f);
	const FSlateFontInfo BadgeF = Font(TEXT("Black"), 6.2f);
	const FSlateFontInfo StatF = Font(TEXT("Bold"), 7.6f);
	const FSlateFontInfo ActiveF = Font(TEXT("Bold"), 7.3f);
	const FSlateFontInfo DescF = Font(TEXT("Medium"), 7.3f);
	const FSlateFontInfo RecipeF = Font(TEXT("Bold"), 7.0f);
	const FSlateFontInfo HintF = Font(TEXT("Black"), 7.2f);

	const float TipW = 392.f;
	const float Pad = 12.f;
	const float ContentW = TipW - Pad * 2.f;
	const float IconS = 46.f;

	// Pricing (live discounted purchase cost OR live Core upgrade cost when bShowBuyContext && Items)
	const int32 LiveCost = (bShowBuyContext && Items)
		? (bOwnsCore ? Items->GetUpgradeSlotCost(ResolvedSlot) : Items->GetPurchaseCost(Def->Id))
		: (bOwnsCore ? Def->GetTotalInvestedCostAtLevel(CurLvl) : Def->Cost);
	const bool bDiscounted = bShowBuyContext && Items && !bOwnsCore && Def->IsFusion() && LiveCost < Def->Cost;
	const bool bShowMaxPrice = bShowBuyContext && bCoreMax;
	const bool bAfford = bShowMaxPrice || !bShowBuyContext || !Items || (Items->GetGold() + 0.01f >= (float)LiveCost);
	const FString PriceStr = bShowMaxPrice ? TEXT("\u2605 LV 5 MAX") : (FormatNum((float)LiveCost) + TEXT(" g"));
	FString OrigPriceStr;
	if (bShowMaxPrice)
	{
		OrigPriceStr = FString::Printf(TEXT("INVESTED %s g"), *FormatNum((float)Def->GetTotalInvestedCostAtLevel(CurLvl)));
	}
	else if (bShowBuyContext && bOwnsCore)
	{
		OrigPriceStr = FString::Printf(TEXT("UPGRADE LV %d \u2192 %d"), CurLvl, CurLvl + 1);
	}
	else if (bDiscounted)
	{
		OrigPriceStr = FString::Printf(TEXT("FULL %s g (-%s)"), *FormatNum((float)Def->Cost), *FormatNum((float)(Def->Cost - LiveCost)));
	}
	else if (!bShowBuyContext && bOwnsCore && CurLvl > 1)
	{
		OrigPriceStr = FString::Printf(TEXT("TOTAL VALUE (LV %d)"), CurLvl);
	}
	const float PriceBlockW = FMath::Max(D.Measure(PriceStr, PriceF).X + (bShowMaxPrice ? 6.f : 18.f),
		OrigPriceStr.IsEmpty() ? 0.f : (D.Measure(OrigPriceStr, BadgeF).X + 4.f));

	// Title wrapped cleanly beside icon and price
	const float TitleMaxW = FMath::Max(100.f, ContentW - IconS - 10.f - PriceBlockW - 8.f);
	const TArray<FString> TitleLines = WrapTextLines(D, Def->DisplayName.ToString(), TitleF, TitleMaxW);
	const float TitleLineH = MeasureLineHeight(D, TitleF, 1.5f);

	// Header metadata subtitle (Owner + Charges)
	FString MetaRight;
	if (!OwnerName.IsEmpty())
	{
		MetaRight = OwnerName;
	}
	if (Charges > 0)
	{
		MetaRight += MetaRight.IsEmpty() ? FString::Printf(TEXT("x%d"), Charges) : FString::Printf(TEXT("  (x%d)"), Charges);
	}
	else if (OwnedSlotIdx < 0 && Def->Charges > 0)
	{
		const FString ChStr = FString::Printf(TEXT("%d CHARGES"), Def->Charges);
		MetaRight += MetaRight.IsEmpty() ? ChStr : (TEXT("  \u00B7  ") + ChStr);
	}

	const float HeaderTextH = TitleLines.Num() * TitleLineH + 20.f;
	const float HeaderH = FMath::Max(IconS, HeaderTextH);

	// Word-wrapped Live Upgraded Stat Breakdown (Core items scale by CurLvl!)
	const FKWItemStats LiveStats = bIsCore ? Def->GetStatsAtLevel(CurLvl) : Def->Stats;
	FString StatsStr = KWItemStatLine(LiveStats);
	const float LiveScoreSpd = Def->GetScoreSpeedBonusAtLevel(CurLvl);
	if (LiveScoreSpd > 0.001f)
	{
		const FString SpdPart = FString::Printf(TEXT("+%d%% Score Spd"), FMath::RoundToInt(LiveScoreSpd * 100.f));
		StatsStr = StatsStr.IsEmpty() ? SpdPart : (StatsStr + TEXT("  \u00B7  ") + SpdPart);
	}
	const TArray<FString> StatLines = WrapTextLines(D, StatsStr, StatF, ContentW);
	const float StatLineH = MeasureLineHeight(D, StatF, 2.5f);

	// Core Lv.1-Lv.5 Upgrade Preview (next-level cost & exact stat gain preview!)
	FString CorePreviewStr;
	if (bIsCore && MaxLvl > 1)
	{
		if (bCoreMax)
		{
			CorePreviewStr = FString::Printf(TEXT("\u2605 MAX CORE LEVEL REACHED (LV %d/%d)  \u00B7  ALL SCALING UNLOCKED"), CurLvl, MaxLvl);
		}
		else
		{
			const int32 NextLvl = CurLvl + 1;
			const int32 NextCost = bOwnsCore ? Items->GetUpgradeSlotCost(ResolvedSlot) : Def->GetUpgradeCostFromLevel(CurLvl);
			const FString GainStr = FormatCoreUpgradeDelta(*Def, CurLvl, NextLvl);
			CorePreviewStr = bOwnsCore
				? FString::Printf(TEXT("NEXT LV %d/%d (%s g):  %s"), NextLvl, MaxLvl, *FormatNum((float)NextCost), *GainStr)
				: FString::Printf(TEXT("CORE UPGRADE LV 1\u2192%d  \u00B7  LV 2 (%s g):  %s"), MaxLvl, *FormatNum((float)NextCost), *GainStr);
		}
	}
	const TArray<FString> CorePreviewLines = WrapTextLines(D, CorePreviewStr, RecipeF, ContentW - 10.f);
	const float CorePreviewLineH = MeasureLineHeight(D, RecipeF, 2.5f);

	// Active Effect Line (uses level-scaled cooldown for Core actives like Blink Charm)
	FString ActiveStr;
	if (!Def->ActiveId.IsNone())
	{
		const FString ActName = ItemActiveDisplayName(Def->ActiveId);
		FString KeyPart;
		if (OwnedSlotIdx >= 0 && OwnedSlotIdx < UKWItemComponent::NumSlots)
		{
			KeyPart = FString::Printf(TEXT(" [%s]"), *FKWUserSettingsData::KeyShortLabel(GetSettingsData().ItemKeys[OwnedSlotIdx]));
		}
		FString CdPart;
		const float LiveActiveCd = bIsCore ? Def->GetActiveCooldownAtLevel(CurLvl) : Def->ActiveCooldown;
		if (LiveActiveCd > 0.f)
		{
			CdPart = FString::Printf(TEXT("  \u00B7  %.1fs CD"), LiveActiveCd);
		}
		if (OwnedSlotIdx >= 0 && Items)
		{
			const float RemCd = Items->GetSlotCooldownRemaining(OwnedSlotIdx);
			if (RemCd > 0.f)
			{
				CdPart += FString::Printf(TEXT(" (READY IN %.1fs)"), RemCd);
			}
		}
		if (Charges > 0)
		{
			CdPart += FString::Printf(TEXT("  \u00B7  %d left"), Charges);
		}
		else if (Def->Charges > 0)
		{
			CdPart += FString::Printf(TEXT("  \u00B7  %d charges"), Def->Charges);
		}
		ActiveStr = FString::Printf(TEXT("ACTIVE%s: %s%s"), *KeyPart, *ActName, *CdPart);
	}
	const TArray<FString> ActiveLines = WrapTextLines(D, ActiveStr, ActiveF, ContentW);
	const float ActiveLineH = MeasureLineHeight(D, ActiveF, 2.5f);

	// Off-Archetype Item Limitation Warning (when hovering a mismatched STR/AGI/INT item for this hero)
	FString OffSpecWarnStr;
	if (const AKWHeroCharacter* TipHero = Items ? Cast<AKWHeroCharacter>(Items->GetOwner()) : GetViewHero())
	{
		OffSpecWarnStr = UKWItemData::GetOffSpecWarningText(*Def, TipHero->GetClassDef().Classification, TipHero->GetHeroLevel());
	}
	const TArray<FString> OffSpecWarnLines = WrapTextLines(D, OffSpecWarnStr, RecipeF, ContentW - 10.f);

	// Word-wrapped Full Description (never truncated)
	const FString DescStr = Def->Description.ToString();
	const TArray<FString> DescLines = WrapTextLines(D, DescStr, DescF, ContentW);
	const float DescLineH = MeasureLineHeight(D, DescF, 2.5f);

	// Recipe ("Built from:")
	FString RecipeStr;
	if (Def->IsFusion())
	{
		TArray<FString> Parts;
		for (const FName& CompId : Def->Components)
		{
			const FKWItemDef* CompDef = UKWItemData::Find(CompId);
			const bool bOwnedComp = Items && Items->HasRecipeComponentOwned(CompId);
			const FString CompName = CompDef ? CompDef->DisplayName.ToString() : CompId.ToString();
			Parts.Add(bOwnedComp ? (TEXT("[OK] ") + CompName) : CompName);
		}
		if (Def->RecipeFee > 0)
		{
			RecipeStr = FString::Printf(TEXT("Built from: %s + %s g recipe"), *FString::Join(Parts, TEXT(" + ")), *FormatNum((float)Def->RecipeFee));
		}
		else
		{
			RecipeStr = TEXT("Built from: ") + FString::Join(Parts, TEXT(" + "));
		}
	}
	const TArray<FString> RecipeLines = WrapTextLines(D, RecipeStr, RecipeF, ContentW);
	const float RecipeLineH = MeasureLineHeight(D, RecipeF, 2.5f);

	// Builds Into ("Upgrades to:") across full T1 -> T6 upgrade trees
	FString BuildsIntoStr;
	if (Def->Tier >= 1 && Def->Tier <= 5)
	{
		TArray<FString> Targets;
		for (const FKWItemDef& Cand : UKWItemData::GetItems())
		{
			if (Cand.Components.Contains(Def->Id))
			{
				Targets.Add(FString::Printf(TEXT("%s (%s)"), *Cand.DisplayName.ToString(), *UKWItemData::GetTierLabel(Cand)));
			}
		}
		if (Targets.Num() > 0)
		{
			BuildsIntoStr = TEXT("Upgrades to: ") + FString::Join(Targets, TEXT(", "));
		}
	}
	const TArray<FString> BuildsIntoLines = WrapTextLines(D, BuildsIntoStr, RecipeF, ContentW);

	// Live Action Hint Footer
	FString FooterStr;
	FLinearColor FooterCol = Emerald;
	if (bShowBuyContext && Items)
	{
		if (bCoreMax)
		{
			FooterStr = FString::Printf(TEXT("\u2605 CORE ITEM MAXED AT LV %d/%d"), CurLvl, MaxLvl);
			FooterCol = Gold;
		}
		else if (bOwnsCore)
		{
			const FText UpBlocker = Items->GetUpgradeBlocker(ResolvedSlot);
			if (UpBlocker.IsEmpty())
			{
				FooterStr = FString::Printf(TEXT("CLICK TO UPGRADE CORE TO LV %d (-%s g)"), CurLvl + 1, *FormatNum((float)LiveCost));
				FooterCol = Gold;
			}
			else
			{
				FooterStr = UpBlocker.ToString().ToUpper();
				FooterCol = Hex(TEXT("FF8A8D"));
			}
		}
		else
		{
			const FText Blocker = Items->GetBuyBlocker(Def->Id);
			if (Blocker.IsEmpty())
			{
				if (bDiscounted)
				{
					FooterStr = TEXT("CLICK TO UPGRADE (AUTO-FORGE DISCOUNT APPLIED)");
					FooterCol = Cyan;
				}
				else if (Def->IsFusion())
				{
					FooterStr = TEXT("CLICK TO BUILD FUSION");
					FooterCol = Cyan;
				}
				else
				{
					FooterStr = TEXT("CLICK TO PURCHASE");
					FooterCol = Emerald;
				}
			}
			else
			{
				FooterStr = Blocker.ToString().ToUpper();
				FooterCol = FooterStr.Contains(TEXT("SECRET")) ? Hex(TEXT("C084FC")) : Hex(TEXT("FF8A8D"));
			}
		}
	}
	else if (OwnedSlotIdx >= 0 && OwnerName.IsEmpty() && !IsSpectating())
	{
		const int32 Refund = Items ? Items->GetSellValue(OwnedSlotIdx) : FMath::RoundToInt(Def->Cost * UKWItemData::SellRefund);
		const bool bInRange = Items && Items->IsInShopRange();
		if (bInRange)
		{
			FooterStr = (bOwnsCore && !bCoreMax)
				? FString::Printf(TEXT("OPEN SHOP (N) TO UPGRADE LV %d\u2192%d  \u00B7  RMB SELL (+%s g)"), CurLvl, CurLvl + 1, *FormatNum((float)Refund))
				: FString::Printf(TEXT("RIGHT-CLICK TO SELL (+%s g \u00B7 70%%)"), *FormatNum((float)Refund));
			FooterCol = Gold;
		}
		else
		{
			FooterStr = FString::Printf(TEXT("Return to base to sell (+%s g \u00B7 70%%)"), *FormatNum((float)Refund));
			FooterCol = Hex(TEXT("FF8A8D"));
		}
	}
	const TArray<FString> FooterLines = WrapTextLines(D, FooterStr, HintF, ContentW);
	const float FooterLineH = MeasureLineHeight(D, HintF, 2.f);

	// Compute total height dynamically
	float BodyH = 0.f;
	if (StatLines.Num() > 0)        BodyH += StatLines.Num() * StatLineH + 5.f;
	if (CorePreviewLines.Num() > 0) BodyH += CorePreviewLines.Num() * CorePreviewLineH + 12.f;
	if (OffSpecWarnLines.Num() > 0) BodyH += OffSpecWarnLines.Num() * RecipeLineH + 12.f;
	if (ActiveLines.Num() > 0)      BodyH += ActiveLines.Num() * ActiveLineH + 5.f;
	if (DescLines.Num() > 0)        BodyH += DescLines.Num() * DescLineH + 5.f;
	if (RecipeLines.Num() > 0)      BodyH += RecipeLines.Num() * RecipeLineH + 4.f;
	if (BuildsIntoLines.Num() > 0)  BodyH += BuildsIntoLines.Num() * RecipeLineH + 4.f;
	if (FooterLines.Num() > 0)      BodyH += 7.f + FooterLines.Num() * FooterLineH;

	const float TipH = Pad + HeaderH + 10.f + BodyH + Pad;
	const FVector2f Pos = PlaceTooltip(D.Size, AnchorRect, MouseRef, TipW, TipH, true, bPreferRight);
	const float X = Pos.X;
	const float Y = Pos.Y;

	DrawTooltipFrame(D, BgLayer, X, Y, TipW, TipH, Accent);

	// ---- Header: Icon + Name + Price + Tier/Attr/Owner ----
	float CurY = Y + Pad;
	const FSlateBrush* IconBrush = GetItemIcon(Def->Id);
	D.L = BgLayer;
	D.ChamferGradV(X + Pad, CurY, IconS, IconS, 6.f, 2.f, 6.f, 2.f, Lerp(Def->Color, Navy, 0.35f), Hex(TEXT("061420")));
	if (IconBrush)
	{
		D.TexChamfer(*IconBrush, X + Pad + 1.f, CurY + 1.f, IconS - 2.f, IconS - 2.f, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
	}
	D.L = ForeLayer;
	D.ChamferStroke(X + Pad, CurY, IconS, IconS, 6.f, 2.f, 6.f, 2.f, WithA(Accent, 0.95f), 1.5f);
	if (!IconBrush)
	{
		const FString Sym = Def->Symbol.IsEmpty() ? Def->Id.ToString().Left(3).ToUpper() : Def->Symbol;
		D.TextV(Sym, X + Pad + IconS * 0.5f, CurY + IconS * 0.5f, Font(TEXT("Black"), 9.5f, 1.f), White, EAlign::Center);
	}

	// Right-aligned Gold Price (+ original / upgrade subtitle)
	const FLinearColor PriceCol = bShowMaxPrice ? Gold : (bAfford ? (bDiscounted ? Cyan : Gold) : Hex(TEXT("FF6B78")));
	const FVector2f PriceSz = D.Text(PriceStr, X + TipW - Pad, CurY + 1.f, PriceF, PriceCol, EAlign::Right);
	if (!bShowMaxPrice)
	{
		DrawGoldCoin(D, FVector2f(X + TipW - Pad - PriceSz.X - 9.f, CurY + 8.5f), 5.f);
	}
	if (!OrigPriceStr.IsEmpty())
	{
		D.Text(OrigPriceStr, X + TipW - Pad, CurY + 18.f, BadgeF, bOwnsCore ? Gold : Emerald, EAlign::Right);
	}

	// Title lines
	const float HeadTextX = X + Pad + IconS + 10.f;
	float Hty = CurY;
	for (const FString& Line : TitleLines)
	{
		D.Text(Line, HeadTextX, Hty, TitleF, White);
		Hty += TitleLineH;
	}

	// Tier badge + optional Attr affinity badge + Owner/Charges tag
	float PillX = HeadTextX;
	const float PillY = Hty + 2.f;
	const float TierPillW = D.Measure(TierLabel, BadgeF).X + 10.f;
	D.Chamfer(PillX, PillY, TierPillW, 15.f, 3.5f, 1.5f, 3.5f, 1.5f, WithA(TierCol, 0.24f));
	D.ChamferStroke(PillX, PillY, TierPillW, 15.f, 3.5f, 1.5f, 3.5f, 1.5f, TierCol, 1.f);
	D.TextV(TierLabel, PillX + TierPillW * 0.5f, PillY + 7.5f, BadgeF, TierCol, EAlign::Center);
	PillX += TierPillW + 5.f;

	if (Def->AttrFocus != EKWHeroAttr::None)
	{
		const FLinearColor ACol = UKWHeroData::GetAttrColor(Def->AttrFocus);
		const FString AShort = UKWHeroData::GetAttrShort(Def->AttrFocus);
		const float APillW = D.Measure(AShort, BadgeF).X + 10.f;
		D.Chamfer(PillX, PillY, APillW, 15.f, 3.5f, 1.5f, 3.5f, 1.5f, ACol);
		D.TextV(AShort, PillX + APillW * 0.5f, PillY + 7.5f, BadgeF, Ink, EAlign::Center);
		PillX += APillW + 6.f;
	}
	if (!MetaRight.IsEmpty())
	{
		D.TextV(MetaRight, PillX, PillY + 7.5f, Font(TEXT("Bold"), 6.6f), Silver);
	}

	CurY += HeaderH + 4.f;
	D.L = BgLayer;
	D.Rect(X + Pad, CurY, ContentW, 1.f, WithA(Accent, 0.38f));
	CurY += 6.f;

	// ---- Body Sections ----
	D.L = ForeLayer;
	if (StatLines.Num() > 0)
	{
		for (const FString& Line : StatLines)
		{
			D.Text(Line, X + Pad, CurY, StatF, Hex(TEXT("9AD7FF")));
			CurY += StatLineH;
		}
		CurY += 5.f;
	}
	if (CorePreviewLines.Num() > 0)
	{
		const float BoxH = CorePreviewLines.Num() * CorePreviewLineH + 6.f;
		D.L = BgLayer;
		D.Chamfer(X + Pad, CurY, ContentW, BoxH, 4.f, 2.f, 4.f, 2.f, bCoreMax ? Hex(TEXT("3B2A06"), 0.85f) : Hex(TEXT("261D06"), 0.82f));
		D.Rect(X + Pad, CurY + 2.f, 2.5f, BoxH - 4.f, Gold);
		D.L = ForeLayer;
		D.ChamferStroke(X + Pad, CurY, ContentW, BoxH, 4.f, 2.f, 4.f, 2.f, WithA(Gold, 0.72f), 1.f);
		float Py = CurY + 3.f;
		for (const FString& Line : CorePreviewLines)
		{
			D.Text(Line, X + Pad + 6.f, Py, RecipeF, bCoreMax ? Hex(TEXT("FFE27A")) : Gold);
			Py += CorePreviewLineH;
		}
		CurY += BoxH + 6.f;
	}
	if (OffSpecWarnLines.Num() > 0)
	{
		const float BoxH = OffSpecWarnLines.Num() * RecipeLineH + 6.f;
		D.L = BgLayer;
		D.Chamfer(X + Pad, CurY, ContentW, BoxH, 4.f, 2.f, 4.f, 2.f, Hex(TEXT("3B0E14"), 0.90f));
		D.Rect(X + Pad, CurY + 2.f, 2.5f, BoxH - 4.f, Hex(TEXT("FF5A5F")));
		D.L = ForeLayer;
		D.ChamferStroke(X + Pad, CurY, ContentW, BoxH, 4.f, 2.f, 4.f, 2.f, Hex(TEXT("FF5A5F"), 0.85f), 1.f);
		float Wy = CurY + 3.f;
		for (const FString& Line : OffSpecWarnLines)
		{
			D.Text(Line, X + Pad + 6.f, Wy, RecipeF, Hex(TEXT("FCA5A5")));
			Wy += RecipeLineH;
		}
		CurY += BoxH + 6.f;
	}
	if (ActiveLines.Num() > 0)
	{
		for (const FString& Line : ActiveLines)
		{
			D.Text(Line, X + Pad, CurY, ActiveF, Emerald);
			CurY += ActiveLineH;
		}
		CurY += 5.f;
	}
	if (DescLines.Num() > 0)
	{
		for (const FString& Line : DescLines)
		{
			D.Text(Line, X + Pad, CurY, DescF, Silver);
			CurY += DescLineH;
		}
		CurY += 5.f;
	}
	if (RecipeLines.Num() > 0)
	{
		for (const FString& Line : RecipeLines)
		{
			D.Text(Line, X + Pad, CurY, RecipeF, Hex(TEXT("7CF0C5")));
			CurY += RecipeLineH;
		}
		CurY += 4.f;
	}
	if (BuildsIntoLines.Num() > 0)
	{
		for (const FString& Line : BuildsIntoLines)
		{
			D.Text(Line, X + Pad, CurY, RecipeF, Hex(TEXT("8FB3CC")));
			CurY += RecipeLineH;
		}
		CurY += 4.f;
	}
	if (FooterLines.Num() > 0)
	{
		D.L = BgLayer;
		D.Rect(X + Pad, CurY, ContentW, 1.f, WithA(FooterCol, 0.35f));
		CurY += 6.f;
		D.L = ForeLayer;
		for (const FString& Line : FooterLines)
		{
			D.Text(Line, X + Pad, CurY, HintF, FooterCol);
			CurY += FooterLineH;
		}
	}

	D.L = BaseL;
}

TArray<FString> KWWrapText(FKWDraw& D, const FString& Text, const FSlateFontInfo& FontInfo, float MaxWidth)
{
	return WrapTextLines(D, Text, FontInfo, MaxWidth);
}

TArray<int32> KWRosterOfAttr(EKWHeroAttr Attr)
{
	TArray<int32> Out;
	const TArray<FKWHeroClassDef>& Classes = UKWHeroData::GetClasses();
	for (int32 I = 0; I < Classes.Num(); ++I)
	{
		if (Classes[I].Classification == Attr) Out.Add(I);
	}
	return Out;
}
