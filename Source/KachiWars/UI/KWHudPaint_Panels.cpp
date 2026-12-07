// Kachi Wars HUD — modal panels: Tab scoreboard, N shop (UKWItemData catalog / UKWItemComponent::BuyItem), victory / defeat +
// MVP screen (spec §9 MVP score = K*3.5 + A*1.6 - D*1.4 + heroDamage/2500 + 4 on the winning team).
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "KWBossDropItem.h"
#include "KWDefenseTower.h"
#include "KWItems.h"
#include "KWSecretShopVolume.h"
#include "EngineUtils.h"

using namespace KWUI;

FString KWItemStatLine(const FKWItemStats& S)
{
	TArray<FString> P;
	if (S.Str) P.Add(FString::Printf(TEXT("+%d STR"), FMath::RoundToInt(S.Str)));
	if (S.Agi) P.Add(FString::Printf(TEXT("+%d AGI"), FMath::RoundToInt(S.Agi)));
	if (S.Int) P.Add(FString::Printf(TEXT("+%d INT"), FMath::RoundToInt(S.Int)));
	if (S.Atk) P.Add(FString::Printf(TEXT("+%d ATK"), FMath::RoundToInt(S.Atk)));
	if (S.AttackSpeed) P.Add(FString::Printf(TEXT("+%d%% AS"), FMath::RoundToInt(S.AttackSpeed * 100.f)));
	if (S.Armor) P.Add(FString::Printf(TEXT("+%d ARM"), FMath::RoundToInt(S.Armor)));
	if (S.MoveSpeed) P.Add(FString::Printf(TEXT("+%d MS"), FMath::RoundToInt(S.MoveSpeed)));
	if (S.Crit) P.Add(FString::Printf(TEXT("+%d%% CRIT"), FMath::RoundToInt(S.Crit * 100.f)));
	if (S.CritMult) P.Add(FString::Printf(TEXT("x%.2f CRIT"), S.CritMult));
	if (S.Cdr) P.Add(FString::Printf(TEXT("+%d%% CDR"), FMath::RoundToInt(S.Cdr * 100.f)));
	if (S.SpellAmp) P.Add(FString::Printf(TEXT("+%d%% AMP"), FMath::RoundToInt(S.SpellAmp * 100.f)));
	if (S.Hp) P.Add(FString::Printf(TEXT("+%d HP"), FMath::RoundToInt(S.Hp)));
	if (S.HpRegen) P.Add(FString::Printf(TEXT("+%.0f HP/s"), S.HpRegen));
	if (S.Mp) P.Add(FString::Printf(TEXT("+%d MP"), FMath::RoundToInt(S.Mp)));
	if (S.MpRegen) P.Add(FString::Printf(TEXT("+%.0f MP/s"), S.MpRegen));
	if (S.MagicResist) P.Add(FString::Printf(TEXT("+%d%% MR"), FMath::RoundToInt(S.MagicResist * 100.f)));
	return FString::Join(P, TEXT("  "));
}

// -------------------------------------------------------------------------------------------------------- scoreboard

void AKWHUD::PaintScoreboard(FKWDraw& D)
{
	const AKWGameState* GS = GetKWGameState();
	if (!GS)
	{
		return;
	}
	const int32 BaseL = D.L;
	const float W = 1360.f, RowH = 54.f;
	const TArray<AKWHeroCharacter*> Teams[2] = { GS->GetTeamHeroes(KWTeam::Red), GS->GetTeamHeroes(KWTeam::Blue) };
	const int32 Rows = Teams[0].Num() + Teams[1].Num();
	const float HeaderH = 114.f;
	const float Hh = HeaderH + Rows * RowH + 2.f * 36.f + 22.f;
	const float X = D.Size.X * 0.5f - W * 0.5f;
	const float Y = FMath::Clamp(D.Size.Y * 0.43f - Hh * 0.5f, 110.f, FMath::Max(110.f, D.Size.Y - Hh - 24.f));

	ScoreboardPanelRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + Hh));
	ScoreboardCloseRect = FBox2f(FVector2f(X + W - 44.f, Y + 14.f), FVector2f(X + W - 16.f, Y + 42.f));

	// Compute live team totals (Net Worth + alive Defense Towers on 3-lane)
	float TeamNetWorth[2] = { 0.f, 0.f };
	for (int32 Team = 0; Team < 2; ++Team)
	{
		for (const AKWHeroCharacter* H : Teams[Team])
		{
			if (H && H->GetItems())
			{
				TeamNetWorth[Team] += H->GetItems()->GetGold() + H->GetItems()->GetItemValue();
			}
		}
	}
	int32 TowersAlive[2] = { 0, 0 };
	int32 TotalTowers = 0;
	int32 RunesUp = 0;
	if (GetWorld())
	{
		for (TActorIterator<AKWDefenseTower> It(GetWorld()); It; ++It)
		{
			const AKWDefenseTower* T = *It;
			if (!T || T->IsPendingKillPending()) continue;
			++TotalTowers;
			if (!T->IsDead() && T->GetTeam() <= KWTeam::Blue)
			{
				++TowersAlive[T->GetTeam()];
			}
		}
		for (TActorIterator<AKWPowerRune> It(GetWorld()); It; ++It)
		{
			if (*It && !It->IsPendingKillPending()) { ++RunesUp; }
		}
	}

	// Boss Lisa (North) & Boss Jensen (South) live status
	const AKWArenaDirector* Dir = GetArenaDirector();
	const AKWWorldBoss* BossNorth = nullptr;
	const AKWWorldBoss* BossSouth = nullptr;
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
	const float NextRuneIn = (Dir && Dir->HasAuthority()) ? Dir->GetNextRuneIn() : GS->GetNextRuneIn();
	const float BossRespawnFallback = (Dir && Dir->HasAuthority()) ? Dir->GetBossRespawnIn() : GS->GetBossRespawnIn();
	const float NorthRespawnIn = (Dir && Dir->HasAuthority()) ? Dir->GetBossNorthRespawnIn() : BossRespawnFallback;
	const float SouthRespawnIn = (Dir && Dir->HasAuthority()) ? Dir->GetBossSouthRespawnIn() : BossRespawnFallback;
	const bool bNight = FMath::Fmod(GS->GetMatchTime(), 240.f) >= 120.f;

	DrawPanel(D, X, Y, W, Hh, 18.f, Cyan);

	// Close [X] button
	D.L = BaseL + 1;
	const bool bCloseHov = ScoreboardCloseRect.IsInside(MouseRef);
	D.Chamfer(ScoreboardCloseRect.Min.X, ScoreboardCloseRect.Min.Y, 28.f, 28.f, 6.f, 2.f, 6.f, 2.f,
		bCloseHov ? KWUI::Red : Hex(TEXT("0E2B42")));
	D.ChamferStroke(ScoreboardCloseRect.Min.X, ScoreboardCloseRect.Min.Y, 28.f, 28.f, 6.f, 2.f, 6.f, 2.f,
		bCloseHov ? White : WithA(Cyan, 0.5f), 1.2f);

	// Header title + Game Status summary
	D.L = BaseL + 2;
	D.Text(TEXT("GAME STATUS  &  PLAYER ITEM BUILDS"), X + 22.f, Y + 13.f, Font(TEXT("Black"), 15.f), White);
	const FLinearColor DiffCol = GS->AiDifficulty == EKWAiDifficulty::Easy ? Emerald
		: (GS->AiDifficulty == EKWAiDifficulty::Hard ? Hex(TEXT("F59E0B"))
			: (GS->AiDifficulty == EKWAiDifficulty::Extreme ? Hex(TEXT("EF4444")) : Cyan));
	D.Text(FString::Printf(TEXT("%s   \u00B7   CLOCK %s   \u00B7   FIRST TO %d KILLS   \u00B7   %s   \u00B7   AI: %s"),
		*GS->ModeName.ToString().ToUpper(), *FormatClock(GS->GetMatchTime()), GS->GetKillLimit(),
		bNight ? TEXT("NIGHT") : TEXT("DAY"), KWAiDifficultyName(GS->AiDifficulty)),
		X + 22.f, Y + 39.f, Font(TEXT("Bold"), 8.2f), Hex(TEXT("8FB3CC")));

	// Team Kill Score + Net Worth comparison in top-right
	D.TextV(FString::Printf(TEXT("RED  %d"), GS->GetTeamScore(KWTeam::Red)), X + W - 360.f, Y + 26.f, Font(TEXT("Black"), 20.f), Hex(TEXT("FF5A5F")), EAlign::Right);
	D.TextV(TEXT(":"), X + W - 342.f, Y + 26.f, Font(TEXT("Black"), 18.f), Silver, EAlign::Center);
	D.TextV(FString::Printf(TEXT("%d  BLUE"), GS->GetTeamScore(KWTeam::Blue)), X + W - 324.f, Y + 26.f, Font(TEXT("Black"), 20.f), Hex(TEXT("5AB8FF")));
	D.TextV(FString::Printf(TEXT("NET WORTH:  %s g   vs   %s g"), *FormatNum(TeamNetWorth[0]), *FormatNum(TeamNetWorth[1])),
		X + W - 342.f, Y + 48.f, Font(TEXT("Bold"), 7.5f), Gold, EAlign::Center);

	D.TextV(TEXT("TAB / ESC"), ScoreboardCloseRect.Min.X - 10.f, Y + 28.f, Font(TEXT("Bold"), 7.f), Hex(TEXT("7FA6C2")), EAlign::Right);
	D.TextV(TEXT("X"), ScoreboardCloseRect.GetCenter().X, ScoreboardCloseRect.GetCenter().Y, Font(TEXT("Black"), 10.f), White, EAlign::Center);

	// Live Game Status Strip (5 structured objective / arena status tiles)
	const float StripY = Y + 64.f, StripH = 34.f;
	struct FStatusTile { FString Label; FString Value; FLinearColor Accent; };
	FStatusTile Tiles[5];
	if (TotalTowers > 0)
	{
		Tiles[0] = { TEXT("DEFENSE TOWERS"), FString::Printf(TEXT("RED %d  ·  BLUE %d"), TowersAlive[0], TowersAlive[1]), Cyan };
	}
	else
	{
		Tiles[0] = { TEXT("ARENA MODE"), GS->IsLanMatch() ? FString::Printf(TEXT("LAN (%dP)"), GS->GetActivePlayerCount()) : TEXT("LOCAL ARENA"), Cyan };
	}
	if (BossNorth)
	{
		const FString Mk = AKWWorldBoss::GetTierRoman(BossNorth->GetUpgradeTier());
		Tiles[1] = { TEXT("NORTH BOSS LISA"), FString::Printf(TEXT("ALIVE %s · %d%% HP"), *Mk, FMath::RoundToInt(BossNorth->GetHealthPct() * 100.f)), Hex(TEXT("FF5A5F")) };
	}
	else
	{
		Tiles[1] = { TEXT("NORTH BOSS LISA"), NorthRespawnIn > 0.f ? FString::Printf(TEXT("RESPAWN  %s"), *FormatClock(NorthRespawnIn)) : TEXT("DORMANT"), Hex(TEXT("F87171")) };
	}
	if (BossSouth)
	{
		const FString Mk = AKWWorldBoss::GetTierRoman(BossSouth->GetUpgradeTier());
		Tiles[2] = { TEXT("SOUTH BOSS JENSEN"), FString::Printf(TEXT("ALIVE %s · %d%% HP"), *Mk, FMath::RoundToInt(BossSouth->GetHealthPct() * 100.f)), Hex(TEXT("22C55E")) };
	}
	else
	{
		Tiles[2] = { TEXT("SOUTH BOSS JENSEN"), SouthRespawnIn > 0.f ? FString::Printf(TEXT("RESPAWN  %s"), *FormatClock(SouthRespawnIn)) : TEXT("DORMANT"), Hex(TEXT("4ADE80")) };
	}
	Tiles[3] = {
		TEXT("WAVE & RUNES"),
		RunesUp > 0
			? FString::Printf(TEXT("WAVE %ds · %d RUNES UP"), FMath::CeilToInt(GS->GetNextWaveIn()), RunesUp)
			: FString::Printf(TEXT("WAVE %ds · RUNE %s"), FMath::CeilToInt(GS->GetNextWaveIn()), *FormatClock(NextRuneIn)),
		Gold
	};
	Tiles[4] = {
		TEXT("AI & TEAM ECONOMY"),
		FString::Printf(TEXT("AI %s · SHARED XP/GOLD"), KWAiDifficultyName(GS->AiDifficulty)),
		DiffCol
	};

	const float TileGap = 8.f;
	const float TileW = (W - 32.f - TileGap * 4.f) / 5.f;
	for (int32 T = 0; T < 5; ++T)
	{
		const float Tx = X + 16.f + T * (TileW + TileGap);
		D.L = BaseL + 1;
		D.Chamfer(Tx, StripY, TileW, StripH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("071D30"), 0.92f));
		D.Rect(Tx, StripY + 3.f, 3.f, StripH - 6.f, Tiles[T].Accent);
		D.ChamferStroke(Tx, StripY, TileW, StripH, 6.f, 2.f, 6.f, 2.f, WithA(Tiles[T].Accent, 0.35f), 1.f);
		D.L = BaseL + 2;
		D.Text(Tiles[T].Label, Tx + 10.f, StripY + 4.f, Font(TEXT("Black"), 6.2f), Hex(TEXT("7FA6C2")));
		D.Text(Tiles[T].Value, Tx + 10.f, StripY + 16.f, Font(TEXT("Black"), 8.4f), Tiles[T].Accent);
	}

	// Column layout (W = 1360, zero overlap, dedicated 6-slot Item Builds strip!)
	const float ColHero   = X + 22.f;
	const float ColLv     = X + 300.f;
	const float ColKda    = X + 346.f;
	const float ColCs     = X + 452.f;
	const float ColDmg    = X + 508.f;
	const float ColItems  = X + 610.f; // 6 * 40 + 5 * 6 = 270px (610..880)
	const float ColGold   = X + 902.f;
	const float ColNet    = X + 998.f;
	const float ColStreak = X + 1110.f;
	const float ColStatus = X + W - 22.f;

	const FSlateFontInfo HF = Font(TEXT("Black"), 7.4f);
	const FSlateFontInfo RF = Font(TEXT("Bold"), 9.8f);

	// Track hovered item build icon & hovered hero row so we render a rich floating tooltip above the scoreboard!
	const FKWItemDef* HoveredDef = nullptr;
	FString HoveredOwner;
	int32 HoveredCharges = 0;
	FBox2f HoveredRect(FVector2f::ZeroVector, FVector2f::ZeroVector);
	const AKWHeroCharacter* HoveredHero = nullptr;
	FBox2f HoveredHeroRect(FVector2f::ZeroVector, FVector2f::ZeroVector);

	float Yc = Y + HeaderH;
	for (int32 Team = 0; Team < 2; ++Team)
	{
		const FLinearColor TC = Team == 0 ? KWUI::Red : Blue;
		D.L = BaseL;
		D.RectGradH(X + 14.f, Yc, W - 28.f, 28.f, WithA(TC, 0.58f), WithA(TC, 0.08f));
		D.L = BaseL + 2;
		int32 TK = 0, TD = 0, TA = 0;
		for (const AKWHeroCharacter* H : Teams[Team]) { if (H) { TK += H->Kills; TD += H->Deaths; TA += H->Assists; } }
		D.TextV(Team == 0 ? TEXT("RED TEAM") : TEXT("BLUE TEAM"), ColHero, Yc + 14.f, Font(TEXT("Black"), 9.2f), White);
		D.TextV(FString::Printf(TEXT("%d / %d / %d  ·  NET %s g"), TK, TD, TA, *FormatNum(TeamNetWorth[Team])),
			ColHero + 104.f, Yc + 14.f, Font(TEXT("Bold"), 7.6f), FLinearColor(1.f, 1.f, 1.f, 0.88f));
		D.TextV(TEXT("LV"), ColLv, Yc + 14.f, HF, FLinearColor(1, 1, 1, 0.78f));
		D.TextV(TEXT("K / D / A"), ColKda, Yc + 14.f, HF, FLinearColor(1, 1, 1, 0.78f));
		D.TextV(TEXT("CS"), ColCs, Yc + 14.f, HF, FLinearColor(1, 1, 1, 0.78f));
		D.TextV(TEXT("HERO DMG"), ColDmg, Yc + 14.f, HF, FLinearColor(1, 1, 1, 0.78f));
		D.TextV(TEXT("ITEM BUILD  (HOVER TO INSPECT)"), ColItems, Yc + 14.f, HF, Cyan);
		D.TextV(TEXT("GOLD"), ColGold, Yc + 14.f, HF, Gold);
		D.TextV(TEXT("NET WORTH"), ColNet, Yc + 14.f, HF, FLinearColor(1, 1, 1, 0.78f));
		D.TextV(TEXT("STREAK"), ColStreak, Yc + 14.f, HF, FLinearColor(1, 1, 1, 0.78f));
		D.TextV(TEXT("STATUS"), ColStatus, Yc + 14.f, HF, FLinearColor(1, 1, 1, 0.78f), EAlign::Right);
		Yc += 32.f;

		for (int32 I = 0; I < Teams[Team].Num(); ++I)
		{
			const AKWHeroCharacter* H = Teams[Team][I];
			if (!H)
			{
				continue;
			}
			const bool bMe = H == GetViewHero();
			const bool bSpec = IsSpectating();
			D.L = BaseL;
			D.Rect(X + 14.f, Yc, W - 28.f, RowH - 4.f,
				bMe ? (bSpec ? WithA(Cyan, 0.14f) : Hex(TEXT("FFC845"), 0.11f))
					: ((I % 2) ? Hex(TEXT("0A2438"), 0.56f) : Hex(TEXT("0F3A58"), 0.36f)));
			if (bMe)
			{
				D.Rect(X + 14.f, Yc, 3.5f, RowH - 4.f, bSpec ? Cyan : Gold);
			}
			const float PortS = RowH - 12.f;
			const FBox2f HeroCellRect(FVector2f(ColHero - 4.f, Yc), FVector2f(ColLv - 8.f, Yc + RowH - 4.f));
			const bool bHeroCellHov = HeroCellRect.IsInside(MouseRef);
			if (bHeroCellHov)
			{
				HoveredHero = H;
				HoveredHeroRect = HeroCellRect;
				D.Rect(HeroCellRect.Min.X, HeroCellRect.Min.Y, HeroCellRect.GetSize().X, HeroCellRect.GetSize().Y, WithA(Cyan, 0.10f));
			}
			DrawPortrait(D, H, ColHero, Yc + 4.f, PortS, 5.f);
			if (bHeroCellHov)
			{
				D.L = BaseL + 1;
				D.ChamferStroke(ColHero, Yc + 4.f, PortS, PortS, 5.f, 5.f, 5.f, 5.f, Cyan, 1.8f);
			}

			const UKWItemComponent* Items = H->GetItems();
			const float CurGold = Items ? Items->GetGold() : 0.f;
			const float Net = Items ? CurGold + Items->GetItemValue() : 0.f;
			const float Mid = Yc + (RowH - 4.f) * 0.5f;
			const FKWHeroClassDef HDef = H->GetClassDef();
			const FLinearColor HAttrCol = UKWHeroData::GetAttrColor(HDef.Classification);

			// Hero name + classification pill + role + Aegis indicator
			const float NameX = ColHero + PortS + 10.f;
			D.L = BaseL + 1;
			D.Chamfer(NameX, Yc + 26.f, 28.f, 14.f, 3.f, 1.f, 3.f, 1.f, WithA(HAttrCol, 0.26f));
			D.ChamferStroke(NameX, Yc + 26.f, 28.f, 14.f, 3.f, 1.f, 3.f, 1.f, HAttrCol, 1.f);
			D.L = BaseL + 2;
			D.Text(H->GetDisplayName().ToString(), NameX, Yc + 6.f, Font(TEXT("Black"), 10.f), bMe ? (bSpec ? Cyan : Gold) : White);
			D.TextV(UKWHeroData::GetAttrShort(HDef.Classification), NameX + 14.f, Yc + 33.f, Font(TEXT("Black"), 6.2f), HAttrCol, EAlign::Center);
			const FString RoleTag = FString::Printf(TEXT("%s%s"),
				*HDef.Role.ToString(),
				bMe ? (bSpec ? TEXT(" · WATCHING") : TEXT(" · YOU")) : (H->bBot ? TEXT(" · AI") : TEXT("")));
			D.Text(RoleTag.Len() > 26 ? RoleTag.Left(25) + TEXT("..") : RoleTag, NameX + 34.f, Yc + 27.f, Font(TEXT("Medium"), 7.2f), Hex(TEXT("8FB3CC")));

			// Stats columns
			D.TextV(FString::FromInt(H->GetHeroLevel()), ColLv, Mid, RF, Gold);
			D.TextV(FString::Printf(TEXT("%d"), H->Kills), ColKda, Mid, RF, White);
			D.TextV(TEXT("/"), ColKda + 24.f, Mid, Font(TEXT("Bold"), 8.5f), Hex(TEXT("5C768A")));
			D.TextV(FString::Printf(TEXT("%d"), H->Deaths), ColKda + 34.f, Mid, RF, Hex(TEXT("FF8A8D")));
			D.TextV(TEXT("/"), ColKda + 58.f, Mid, Font(TEXT("Bold"), 8.5f), Hex(TEXT("5C768A")));
			D.TextV(FString::Printf(TEXT("%d"), H->Assists), ColKda + 68.f, Mid, RF, Hex(TEXT("9AD7FF")));
			D.TextV(FString::FromInt(H->LastHits), ColCs, Mid, RF, Light);
			D.TextV(FormatNum(H->HeroDamageDealt), ColDmg, Mid, RF, Light);

			// 6-Slot Player Item Build strip
			const float SlotS = 40.f, SlotGap = 6.f;
			const float SlotY = Yc + (RowH - 4.f - SlotS) * 0.5f;
			for (int32 S = 0; S < UKWItemComponent::NumSlots; ++S)
			{
				const float Sx = ColItems + S * (SlotS + SlotGap);
				const FBox2f IR(FVector2f(Sx, SlotY), FVector2f(Sx + SlotS, SlotY + SlotS));
				const FName SlotId = Items ? Items->GetItemInSlot(S) : NAME_None;
				const FKWItemDef* Def = UKWItemData::Find(SlotId);
				if (!Def)
				{
					D.L = BaseL + 1;
					D.Chamfer(Sx, SlotY, SlotS, SlotS, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("061420"), 0.72f));
					D.ChamferStroke(Sx, SlotY, SlotS, SlotS, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("1B425E"), 0.50f), 1.f);
					D.L = BaseL + 2;
					D.TextV(FString::FromInt(S + 1), Sx + SlotS * 0.5f, SlotY + SlotS * 0.5f, Font(TEXT("Bold"), 7.f), Hex(TEXT("2A5270"), 0.65f), EAlign::Center);
					continue;
				}
				const bool bHov = IR.IsInside(MouseRef);
				const int32 Charges = Items ? Items->GetSlotCharges(S) : 0;
				const FLinearColor BorderCol = bHov ? Gold
					: (Def->Tier >= 4 ? Hex(TEXT("C084FC"))
						: (Def->Tier >= 3 ? Hex(TEXT("F0ABFC"))
							: (Def->Tier == 2 ? Gold : WithA(Def->Color, 0.90f))));
				D.L = BaseL + 1;
				D.ChamferGradV(Sx, SlotY, SlotS, SlotS, 5.f, 2.f, 5.f, 2.f, Lerp(Def->Color, Navy, 0.35f), Hex(TEXT("061420")));
				if (const FSlateBrush* IconB = GetItemIcon(Def->Id))
				{
					D.L = BaseL + 2;
					D.TexChamfer(*IconB, Sx + 1.f, SlotY + 1.f, SlotS - 2.f, SlotS - 2.f, 4.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
				}
				else
				{
					D.L = BaseL + 2;
					D.TextV(Def->Symbol, Sx + SlotS * 0.5f, SlotY + SlotS * 0.5f, Font(TEXT("Black"), 8.f), White, EAlign::Center);
				}
				D.L = BaseL + 3;
				D.ChamferStroke(Sx, SlotY, SlotS, SlotS, 5.f, 2.f, 5.f, 2.f, BorderCol, bHov ? 2.2f : (Def->Tier >= 2 ? 1.6f : 1.1f));
				// Tier micro-pill on T2 / T3 / Secret upgraded rigs
				if (Def->Tier >= 2)
				{
					const FString TTag = Def->Tier >= 4 ? TEXT("S") : (Def->Tier >= 3 ? TEXT("T3") : TEXT("T2"));
					const FLinearColor TCol = Def->Tier >= 4 ? Hex(TEXT("A855F7")) : (Def->Tier >= 3 ? Hex(TEXT("E879F9")) : Gold);
					D.Chamfer(Sx, SlotY, 16.f, 11.f, 3.f, 0.f, 3.f, 0.f, TCol);
					D.L = BaseL + 4;
					D.TextV(TTag, Sx + 8.f, SlotY + 5.5f, Font(TEXT("Black"), 5.5f), Ink, EAlign::Center);
					D.L = BaseL + 3;
				}
				// Charges badge on consumables
				if (Def->Charges > 0 && Charges > 0)
				{
					D.Chamfer(Sx + SlotS - 16.f, SlotY + SlotS - 12.f, 16.f, 12.f, 3.f, 0.f, 3.f, 0.f, Hex(TEXT("050F1A"), 0.92f));
					D.L = BaseL + 4;
					D.TextV(FString::Printf(TEXT("x%d"), Charges), Sx + SlotS - 8.f, SlotY + SlotS - 6.f, Font(TEXT("Black"), 5.8f), White, EAlign::Center);
					D.L = BaseL + 3;
				}
				if (bHov)
				{
					HoveredDef = Def;
					HoveredOwner = H->GetDisplayName().ToString();
					HoveredCharges = Charges;
					HoveredRect = IR;
				}
			}

			// Gold, Net Worth, Streak, Status (+ Aegis badge)
			D.L = BaseL + 2;
			D.TextV(FormatNum(CurGold) + TEXT(" g"), ColGold, Mid, Font(TEXT("Bold"), 9.f), Gold);
			D.TextV(FormatNum(Net) + TEXT(" g"), ColNet, Mid, RF, White);
			D.TextV(H->Streak >= 3 ? UKWHeroData::StreakName(H->Streak).ToString() : FString::FromInt(H->Streak),
				ColStreak, Mid, Font(TEXT("Bold"), H->Streak >= 3 ? 7.8f : 9.4f), H->Streak >= 3 ? Hex(TEXT("FF8A8D")) : Light);

			const bool bHasAegis = AKWBossDropItem::HasAegisRevive(H);
			if (bHasAegis)
			{
				D.TextV(TEXT("AEGIS"), ColStatus, Yc + 13.f, Font(TEXT("Black"), 6.8f), Gold, EAlign::Right);
			}
			const float StatusY = bHasAegis ? (Yc + 32.f) : Mid;
			if (H->IsDead())
			{
				D.TextV(FString::Printf(TEXT("DEAD  %ds"), FMath::CeilToInt(H->GetRespawnRemaining())), ColStatus, StatusY, Font(TEXT("Black"), 8.4f), HpLow, EAlign::Right);
			}
			else
			{
				D.TextV(FString::Printf(TEXT("%d%% HP"), FMath::RoundToInt(H->GetHealthPct() * 100.f)), ColStatus, StatusY, Font(TEXT("Bold"), 8.4f), HpGreen, EAlign::Right);
			}
			Yc += RowH;
		}
		Yc += 4.f;
	}

	// Floating Tooltips: Item Build inspection takes priority; otherwise Hero Status on Hero Portrait/Name hover
	const bool bCanShowTooltips = GetSettingsData().bShowTooltips
		&& !IsPauseMenuOpen() && !IsOptionsOpen() && !bControlsOpen && !IsEndScreenVisible();
	if (bCanShowTooltips)
	{
		if (HoveredDef)
		{
			D.L = BaseL + 6;
			PaintItemTooltip(D, HoveredDef, nullptr, INDEX_NONE, HoveredOwner, HoveredCharges, false, HoveredRect, true);
		}
		else if (HoveredHero)
		{
			D.L = BaseL + 6;
			PaintHeroStatusTooltip(D, HoveredHero, HoveredHeroRect, false);
		}
	}

	D.L = BaseL;
}

// -------------------------------------------------------------------------------------------------------------- shop

void AKWHUD::PaintShop(FKWDraw& D)
{
	const int32 BaseL = D.L;
	AKWHeroCharacter* H = GetViewHero();
	UKWItemComponent* Items = H ? H->GetItems() : nullptr;
	const EKWHeroAttr HeroAttr = H ? H->GetClassDef().Classification : EKWHeroAttr::Agility;
	const bool bInSecretShop = H && AKWSecretShopVolume::IsHeroInAnySecretShop(H);
	const float SecretPulse = 0.55f + 0.45f * FMath::Sin((float)Now() * 5.2f);
	const FLinearColor SecretNeon = Lerp(Hex(TEXT("A855F7")), Cyan, 0.38f * SecretPulse);
	static const TCHAR* TabNames[7] = {
		TEXT("STR BUILDS"), TEXT("AGI BUILDS"), TEXT("INT BUILDS"),
		TEXT("CORE PARTS"), TEXT("UPGRADED BUILDS"), TEXT("SUPPLIES"),
		TEXT("SECRET TIER")
	};
	const FLinearColor TabCols[7] = {
		UKWHeroData::GetAttrColor(EKWHeroAttr::Strength),
		UKWHeroData::GetAttrColor(EKWHeroAttr::Agility),
		UKWHeroData::GetAttrColor(EKWHeroAttr::Intelligence),
		Gold,
		Hex(TEXT("E879F9")),
		Emerald,
		bInSecretShop ? SecretNeon : Hex(TEXT("7E22CE"))
	};
	ShopTab = FMath::Clamp(ShopTab, 0, 6);

	TArray<const FKWItemDef*> TabDefs;
	for (const FKWItemDef& Def : UKWItemData::GetItems())
	{
		bool bInclude = false;
		switch (ShopTab)
		{
		case 0: bInclude = Def.Shop != TEXT("secret") && Def.AttrFocus == EKWHeroAttr::Strength; break;
		case 1: bInclude = Def.Shop != TEXT("secret") && Def.AttrFocus == EKWHeroAttr::Agility; break;
		case 2: bInclude = Def.Shop != TEXT("secret") && Def.AttrFocus == EKWHeroAttr::Intelligence; break;
		case 3: bInclude = Def.AttrFocus == EKWHeroAttr::None && Def.Shop == TEXT("basic"); break;
		case 4: bInclude = Def.IsFusion(); break;
		case 5: bInclude = Def.Shop == TEXT("consumables"); break;
		case 6: bInclude = Def.Shop == TEXT("secret"); break;
		default: break;
		}
		if (bInclude)
		{
			TabDefs.Add(&Def);
		}
	}
	// Sort by Tier progression (T1 Parts -> T2 Builds -> T3 Flagship Upgrades) and on Upgraded Builds group STR/AGI/INT cleanly.
	TabDefs.StableSort([this](const FKWItemDef& A, const FKWItemDef& B)
	{
		if (A.Tier != B.Tier)
		{
			return A.Tier < B.Tier;
		}
		if (ShopTab == 4 && A.AttrFocus != B.AttrFocus)
		{
			return (uint8)A.AttrFocus < (uint8)B.AttrFocus;
		}
		return A.Cost < B.Cost;
	});

	const bool bTwoCol = TabDefs.Num() > 4;
	const int32 MaxGridRows = 6;
	const int32 GridRows = bTwoCol ? ((TabDefs.Num() + 1) / 2) : FMath::Max(2, TabDefs.Num());
	const float RowH = GridRows >= 6 ? 58.f : 62.f;
	const float CatalogH = FMath::Min(GridRows, MaxGridRows) * RowH;
	const float SellStripH = 110.f;
	const float W = 980.f;
	const float Hh = FMath::Clamp(118.f + CatalogH + 14.f + SellStripH + 34.f, 440.f, 686.f);
	const float X = FMath::RoundToFloat(D.Size.X * 0.5f - W * 0.5f);
	const float Y = FMath::Max(96.f, FMath::RoundToFloat(D.Size.Y * 0.44f - Hh * 0.5f));
	ShopPanelRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + Hh));
	DrawPanel(D, X, Y, W, Hh, 18.f, TabCols[ShopTab]);

	// Tabs (STR BUILDS | AGI BUILDS | INT BUILDS | CORE PARTS | UPGRADED BUILDS | SUPPLIES | SECRET TIER)
	ShopTabRects.Reset();
	float Tx = X + 20.f;
	const FSlateFontInfo TabF = Font(TEXT("Black"), 7.4f);
	for (int32 I = 0; I < 7; ++I)
	{
		const bool bSecretTab = (I == 6);
		const bool bMyClassTab = (I == 0 && HeroAttr == EKWHeroAttr::Strength)
			|| (I == 1 && HeroAttr == EKWHeroAttr::Agility)
			|| (I == 2 && HeroAttr == EKWHeroAttr::Intelligence);
		const FString TabLabel = bSecretTab
			? (bInSecretShop ? FString(TEXT("\u25C6 SECRET TIER")) : FString(TEXT("SECRET [LOCKED]")))
			: (bMyClassTab ? FString::Printf(TEXT("\u2605 %s"), TabNames[I]) : FString(TabNames[I]));
		const FVector2f Sz = D.Measure(TabLabel, TabF);
		const FBox2f R(FVector2f(Tx, Y + 58.f), FVector2f(Tx + Sz.X + 18.f, Y + 84.f));
		ShopTabRects.Add(R);
		const bool bSel = I == ShopTab;
		D.L = BaseL;
		if (bSecretTab)
		{
			const FLinearColor SecretFill = bSel
				? (bInSecretShop ? SecretNeon : Hex(TEXT("581C87")))
				: (bInSecretShop
					? Lerp(Hex(TEXT("3B0764"), 0.94f), Hex(TEXT("0E4A66"), 0.94f), SecretPulse * 0.45f)
					: (R.IsInside(MouseRef) ? Hex(TEXT("2E1065"), 0.90f) : Hex(TEXT("180B26"), 0.90f)));
			D.Chamfer(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 7.f, 0.f, 0.f, 0.f, SecretFill);
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 7.f, 0.f, 0.f, 0.f,
				bInSecretShop ? WithA(SecretNeon, 0.70f + 0.30f * SecretPulse) : Hex(TEXT("7E22CE"), 0.72f),
				bInSecretShop ? 1.8f : 1.1f);
			D.L = BaseL + 2;
			D.TextV(TabLabel, R.Min.X + 9.f, R.GetCenter().Y, TabF,
				bSel ? (bInSecretShop ? Ink : White) : (bInSecretShop ? Hex(TEXT("F0ABFC")) : Hex(TEXT("A78BFA"))));
		}
		else
		{
			D.Chamfer(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 7.f, 0.f, 0.f, 0.f,
				bSel ? TabCols[I] : (R.IsInside(MouseRef) ? Hex(TEXT("22618A")) : Hex(TEXT("0A2438"))));
			if (bMyClassTab && !bSel)
			{
				D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 7.f, 0.f, 0.f, 0.f, WithA(TabCols[I], 0.85f), 1.2f);
			}
			D.L = BaseL + 2;
			D.TextV(TabLabel, R.Min.X + 9.f, R.GetCenter().Y, TabF, bSel ? Ink : (bMyClassTab ? TabCols[I] : Silver));
		}
		Tx = R.Max.X + 5.f;
	}
	ShopCloseRect = FBox2f(FVector2f(X + W - 46.f, Y + 14.f), FVector2f(X + W - 18.f, Y + 42.f));
	D.L = BaseL;
	D.Chamfer(ShopCloseRect.Min.X, ShopCloseRect.Min.Y, 28.f, 28.f, 6.f, 6.f, 6.f, 6.f, ShopCloseRect.IsInside(MouseRef) ? KWUI::Red : Hex(TEXT("0A2438")));
	D.Line(ShopCloseRect.GetCenter() + FVector2f(-6, -6), ShopCloseRect.GetCenter() + FVector2f(6, 6), White, 2.f);
	D.Line(ShopCloseRect.GetCenter() + FVector2f(6, -6), ShopCloseRect.GetCenter() + FVector2f(-6, 6), White, 2.f);
	D.Rect(X + 18.f, Y + 84.f, W - 36.f, 2.f, WithA(TabCols[ShopTab], 0.85f));

	D.L = BaseL + 2;
	D.Text(TEXT("PC WORTH STORE"), X + 24.f, Y + 16.f, Font(TEXT("Black"), 16.f), White);
	const bool bRange = Items && Items->IsInShopRange();
	const bool bDeadShop = H && H->IsDead();
	const TCHAR* RangeText = bInSecretShop
		? TEXT("SECRET SHOP CONNECTED  \u00B7  BLACK-MARKET TIER-4 CYBER PROTOTYPES UNLOCKED!")
		: (bDeadShop
			? TEXT("DEAD SHOPPING ACTIVE  \u00B7  BUY & SELL BASE ITEMS WHILE RESPAWNING")
			: (bRange
				? TEXT("PC PARTS & CUSTOM RIG COUNTER  \u00B7  PARTS AUTO-FORGE INTO T2 & T3 BUILDS")
				: TEXT("OUT OF STORE RANGE  \u00B7  return to base PC Worth counter or jungle Secret Shop")));
	const FLinearColor RangeCol = bInSecretShop ? SecretNeon : (bDeadShop ? Cyan : (bRange ? Emerald : Hex(TEXT("FF8A8D"))));
	D.Text(RangeText, X + 224.f, Y + 24.f, Font(TEXT("Bold"), 7.8f), RangeCol);
	if (Items)
	{
		D.L = BaseL;
		DrawGoldCoin(D, FVector2f(X + W - 178.f, Y + 28.f), 9.f);
		D.L = BaseL + 2;
		D.TextV(FormatNum(Items->GetGold()), X + W - 164.f, Y + 28.f, Font(TEXT("Black"), 13.f), Gold);
	}

	// Active classification & upgrade progression helper bar right beneath tabs
	{
		const EKWHeroAttr BarAttr = ShopTab == 0 ? EKWHeroAttr::Strength
			: (ShopTab == 1 ? EKWHeroAttr::Agility : (ShopTab == 2 ? EKWHeroAttr::Intelligence : HeroAttr));
		const FLinearColor BarCol = ShopTab == 6 ? (bInSecretShop ? SecretNeon : Hex(TEXT("C084FC")))
			: (ShopTab == 4 ? Hex(TEXT("E879F9")) : UKWHeroData::GetAttrColor(BarAttr));
		D.L = BaseL + 2;
		const FString Tip = ShopTab == 6
			? (bInSecretShop
				? TEXT("BLACK-MARKET SECRET TIER (T4)  \u00B7  Contraband cyber prototypes unlocked — purchase directly inside this Jungle Secret Shop!")
				: TEXT("SECRET TIER LOCKED  \u00B7  Find a Hidden Jungle Secret Shop (West / East Alcove) to unlock Black-Market T4 prototypes!"))
			: (ShopTab <= 2
				? FString::Printf(TEXT("%s PROGRESSION:  T1 PARTS -> T2 BUILDS -> T3 FLAGSHIP RIGS  \u00B7  %s"), *UKWHeroData::GetAttrFullName(BarAttr), *UKWHeroData::GetAttrBonusSummary(BarAttr))
				: (ShopTab == 4
					? TEXT("UPGRADED BUILD PROGRESSION:  Combine T1 Parts into T2 Builds, then upgrade T2 Builds + Parts into T3 Flagship Rigs (owned parts auto-discount!)")
					: FString::Printf(TEXT("YOUR HERO (%s)  \u00B7  %s"), *UKWHeroData::GetAttrFullName(HeroAttr), *UKWHeroData::GetAttrBonusSummary(HeroAttr))));
		D.Text(Tip, X + 22.f, Y + 92.f, Font(TEXT("Bold"), 7.1f), WithA(BarCol, 0.95f));
	}

	// Catalog grid (decluttered rows; full description, stats, recipe & upgrade tree shown in hover tooltip)
	ShopRowRects.Reset();
	ShopRowIds.Reset();
	ShopHover = INDEX_NONE;
	const FKWItemDef* HoveredShopDef = nullptr;
	FBox2f HoveredShopRect(FVector2f::ZeroVector, FVector2f::ZeroVector);
	auto FitShopLine = [&](const FString& In, const FSlateFontInfo& F, float MaxW) -> FString
	{
		if (In.IsEmpty() || D.Measure(In, F).X <= MaxW)
		{
			return In;
		}
		FString Out = In;
		while (Out.Len() > 3 && D.Measure(Out + TEXT("..."), F).X > MaxW)
		{
			Out.LeftChopInline(1);
		}
		return Out + TEXT("...");
	};
	const float GridTop = Y + 112.f;
	const float ColGap = 10.f;
	const float InnerW = W - 36.f;
	const float CellW = bTwoCol ? (InnerW - ColGap) * 0.5f : InnerW;
	for (int32 Idx = 0; Idx < TabDefs.Num(); ++Idx)
	{
		const FKWItemDef& Def = *TabDefs[Idx];
		const int32 Col = bTwoCol ? (Idx % 2) : 0;
		const int32 Row = bTwoCol ? (Idx / 2) : Idx;
		const float Rx = X + 18.f + Col * (CellW + ColGap);
		const float Ry = GridTop + Row * RowH;
		if (Row >= MaxGridRows)
		{
			break;
		}
		const FBox2f R(FVector2f(Rx, Ry), FVector2f(Rx + CellW, Ry + RowH - 4.f));
		ShopRowRects.Add(R);
		ShopRowIds.Add(Def.Id);
		const bool bHover = R.IsInside(MouseRef);
		if (bHover)
		{
			ShopHover = Idx;
			HoveredShopDef = &Def;
			HoveredShopRect = R;
		}
		const int32 Cost = Items ? Items->GetPurchaseCost(Def.Id) : Def.Cost;
		const bool bHasDiscount = Def.IsFusion() && Cost < Def.Cost;
		const FText Block = Items ? Items->GetBuyBlocker(Def.Id) : FText::GetEmpty();
		const bool bCan = Items && Block.IsEmpty();
		const bool bAfford = Items && Items->GetGold() >= Cost;

		D.L = BaseL;
		const FLinearColor CardBg = bHover
			? (Def.Tier >= 4 ? Hex(TEXT("3B1663"), 0.80f) : Hex(TEXT("22618A"), 0.58f))
			: (Def.Tier >= 4
				? Hex(TEXT("220F3A"), 0.78f)
				: (Def.Tier >= 3
					? Hex(TEXT("1C1438"), 0.65f)
					: ((Row % 2) ? Hex(TEXT("0A2438"), 0.58f) : Hex(TEXT("0F3A58"), 0.36f))));
		D.Rect(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, CardBg);
		if (Def.Tier >= 4)
		{
			D.Rect(R.Min.X, R.Min.Y, 3.5f, R.GetSize().Y, bHover ? Cyan : SecretNeon);
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 2.f, 2.f, 2.f, 2.f,
				bHover ? Cyan : (bInSecretShop ? WithA(SecretNeon, 0.55f) : Hex(TEXT("6B21A8"), 0.45f)), bHover ? 1.4f : 1.f);
		}
		else if (Def.Tier >= 3)
		{
			D.Rect(R.Min.X, R.Min.Y, 3.f, R.GetSize().Y, bHover ? Gold : Hex(TEXT("E879F9")));
			if (bHover)
			{
				D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 2.f, 2.f, 2.f, 2.f, WithA(Gold, 0.85f), 1.2f);
			}
		}
		else if (bHover)
		{
			D.Rect(R.Min.X, R.Min.Y, 3.f, R.GetSize().Y, Gold);
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 2.f, 2.f, 2.f, 2.f, WithA(Gold, 0.78f), 1.1f);
		}

		// Item Icon + Classification micro-badge
		const float IconS = RowH - 12.f;
		const float Ix = R.Min.X + 7.f, Iy = R.Min.Y + 4.f;
		D.ChamferGradV(Ix, Iy, IconS, IconS, 6.f, 2.f, 6.f, 2.f, Lerp(Def.Color, Navy, 0.3f), Hex(TEXT("061420")));
		if (const FSlateBrush* IconB = GetItemIcon(Def.Id))
		{
			D.L = BaseL + 1;
			D.TexChamfer(*IconB, Ix + 1.f, Iy + 1.f, IconS - 2.f, IconS - 2.f, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
		}
		D.L = BaseL + 2;
		D.ChamferStroke(Ix, Iy, IconS, IconS, 6.f, 2.f, 6.f, 2.f, bHover ? Gold : WithA(Def.Color, 0.92f), Def.Tier >= 3 ? 1.8f : 1.3f);
		if (Def.AttrFocus != EKWHeroAttr::None)
		{
			const FLinearColor AC = UKWHeroData::GetAttrColor(Def.AttrFocus);
			D.Chamfer(Ix, Iy, 24.f, 12.f, 3.f, 0.f, 3.f, 0.f, AC);
			D.L = BaseL + 3;
			D.TextV(UKWHeroData::GetAttrShort(Def.AttrFocus), Ix + 12.f, Iy + 6.f, Font(TEXT("Black"), 5.8f), Ink, EAlign::Center);
			D.L = BaseL + 2;
		}

		// Right-side Cost & BUY / UPGRADE pill
		const float CardH = R.GetSize().Y;
		const FString CostStr = FormatNum((float)Cost);
		const FSlateFontInfo CostF = Font(TEXT("Black"), 9.0f);
		const float CostW = D.Measure(CostStr, CostF).X;
		DrawGoldCoin(D, FVector2f(R.Max.X - 10.f - CostW - 9.f, R.Min.Y + 13.f), 5.2f);

		const float PillW = 78.f, PillH = 18.f;
		const float PillX = R.Max.X - PillW - 8.f;
		const float PillY = R.Min.Y + CardH - PillH - 5.f;
		const bool bSecretBlk = !bCan && Block.ToString().Contains(TEXT("Secret"));
		const FLinearColor ActionCol = bHasDiscount ? Cyan : (Def.IsFusion() ? Hex(TEXT("E879F9")) : Emerald);
		if (bCan)
		{
			D.L = BaseL + 1;
			D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, bHover ? ActionCol : WithA(ActionCol, 0.24f));
			D.L = BaseL + 2;
			D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, ActionCol, bHover ? 1.4f : 1.1f);
		}
		else if (!Block.IsEmpty())
		{
			D.L = BaseL + 1;
			D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, bSecretBlk ? Hex(TEXT("2E1065"), 0.85f) : Hex(TEXT("0A1D2B"), 0.85f));
			D.L = BaseL + 2;
			D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, bSecretBlk ? Hex(TEXT("A855F7"), 0.72f) : Hex(TEXT("2C4A63"), 0.65f), 0.9f);
		}

		// Middle text area (Item Name + Tier badge, compact stats/active line, compact recipe/upgrade tag)
		const float TextX = R.Min.X + IconS + 14.f;
		const float TextMaxW = FMath::Max(120.f, (PillX - 10.f) - TextX);
		const FSlateFontInfo NameF = Font(TEXT("Black"), bTwoCol ? 8.6f : 9.8f);
		const FSlateFontInfo BadgeF = Font(TEXT("Black"), 5.8f);
		const FString TierBadgeTxt = Def.Tier >= 4 ? TEXT("T4 SECRET")
			: (Def.Tier >= 3 ? TEXT("T3")
				: (Def.Tier == 2 ? TEXT("T2")
					: (Def.Tier == 1 ? TEXT("T1") : TEXT("USE"))));
		const FLinearColor TierBadgeCol = Def.Tier >= 4 ? Hex(TEXT("A855F7"))
			: (Def.Tier >= 3 ? Hex(TEXT("E879F9"))
				: (Def.Tier == 2 ? Gold
					: (Def.Tier == 1 ? Hex(TEXT("38BDF8")) : Emerald)));
		const float BadgeW = D.Measure(TierBadgeTxt, BadgeF).X + 10.f;
		const FString DisplayNameStr = FitShopLine(Def.DisplayName.ToString(), NameF, FMath::Max(60.f, TextMaxW - BadgeW - 8.f));
		const float NameW = D.Measure(DisplayNameStr, NameF).X;
		const float BadgeX = TextX + NameW + 6.f;
		const float BadgeY = R.Min.Y + 4.f;
		D.L = BaseL + 1;
		D.Chamfer(BadgeX, BadgeY, BadgeW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(TierBadgeCol, 0.24f));
		D.L = BaseL + 2;
		D.ChamferStroke(BadgeX, BadgeY, BadgeW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(TierBadgeCol, 0.85f), 0.9f);

		D.L = BaseL + 3;
		if (!GetItemIcon(Def.Id))
		{
			D.TextV(Def.Symbol, Ix + IconS * 0.5f, Iy + IconS * 0.5f, Font(TEXT("Black"), 8.5f, 1.f), White, EAlign::Center);
		}
		const FLinearColor TitleCol = Def.Tier >= 4 ? Hex(TEXT("F0ABFC")) : (Def.Tier >= 3 ? Hex(TEXT("F0ABFC")) : (Def.Tier == 2 ? Hex(TEXT("FFE27A")) : White));
		D.Text(DisplayNameStr, TextX, R.Min.Y + 3.f, NameF, TitleCol);
		D.TextV(TierBadgeTxt, BadgeX + BadgeW * 0.5f, BadgeY + 6.5f, BadgeF, TierBadgeCol, EAlign::Center);

		// Compact line 2: primary stats or compact active ability tag (full description lives in hover tooltip)
		const FString Stats = KWItemStatLine(Def.Stats);
		FString SubLine;
		if (!Stats.IsEmpty())
		{
			SubLine = Stats;
			if (!Def.ActiveId.IsNone())
			{
				SubLine += FString::Printf(TEXT("  \u00B7  Active (%.0fs)"), Def.ActiveCooldown);
			}
		}
		else if (Def.ActiveId == TEXT("blink"))
		{
			SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Blink Teleport (%.0fs CD)"), Def.ActiveCooldown);
		}
		else if (Def.ActiveId == TEXT("heal_potion"))
		{
			SubLine = TEXT("ACTIVE  \u00B7  Health Restoration");
		}
		else if (Def.ActiveId == TEXT("mana_drink"))
		{
			SubLine = TEXT("ACTIVE  \u00B7  Mana Restoration");
		}
		else if (Def.ActiveId == TEXT("overclock"))
		{
			SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Overclock Boost (%.0fs CD)"), Def.ActiveCooldown);
		}
		else if (Def.ActiveId == TEXT("town_portal"))
		{
			SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Base Teleport (%.0fs CD)"), Def.ActiveCooldown);
		}
		else if (Def.ActiveId == TEXT("place_ward"))
		{
			SubLine = TEXT("ACTIVE  \u00B7  Deploy Vision Ward");
		}
		else if (Def.Charges > 0)
		{
			SubLine = FString::Printf(TEXT("SUPPLY  \u00B7  %d %s"), Def.Charges, Def.Charges == 1 ? TEXT("Charge") : TEXT("Charges"));
		}
		else
		{
			SubLine = TEXT("Hover for full item specs");
		}
		const FSlateFontInfo SubF = Font(TEXT("Medium"), bTwoCol ? 6.6f : 7.4f);
		D.Text(FitShopLine(SubLine, SubF, TextMaxW), TextX, R.Min.Y + 20.f, SubF, Hex(TEXT("9AD7FF")));

		// Compact line 3: concise recipe progress / upgrade count / secret shop tag
		const FSlateFontInfo MetaF = Font(TEXT("Bold"), 6.2f);
		if (Def.Tier >= 4)
		{
			const FString SecretLine = bInSecretShop
				? TEXT("BLACK-MARKET T4  \u00B7  Hover for full specs")
				: TEXT("SECRET SHOP ONLY  \u00B7  Jungle Alcove");
			D.Text(FitShopLine(SecretLine, MetaF, TextMaxW), TextX, R.Min.Y + 36.f, MetaF, bInSecretShop ? SecretNeon : Hex(TEXT("C084FC")));
		}
		else if (Def.IsFusion())
		{
			int32 OwnedParts = 0;
			for (const FName& C : Def.Components)
			{
				if (Items && Items->HasRecipeComponentOwned(C))
				{
					++OwnedParts;
				}
			}
			const TCHAR* RecipePrefix = Def.Tier >= 3 ? TEXT("T3 UPGRADE") : TEXT("T2 RECIPE");
			const FString RecipeTag = (OwnedParts > 0 && bHasDiscount)
				? FString::Printf(TEXT("%s  \u00B7  %d/%d parts owned (-%s g)"), RecipePrefix, OwnedParts, Def.Components.Num(), *FormatNum((float)(Def.Cost - Cost)))
				: FString::Printf(TEXT("%s  \u00B7  %d parts + %s g fee"), RecipePrefix, Def.Components.Num(), *FormatNum((float)Def.RecipeFee));
			D.Text(FitShopLine(RecipeTag, MetaF, TextMaxW), TextX, R.Min.Y + 36.f, MetaF, bHasDiscount ? Emerald : Hex(TEXT("8FB3CC")));
		}
		else if (Def.Tier == 1)
		{
			TArray<FString> UsedIn;
			for (const FKWItemDef& Cand : UKWItemData::GetItems())
			{
				if (Cand.Components.Contains(Def.Id))
				{
					UsedIn.Add(Cand.DisplayName.ToString());
				}
			}
			if (UsedIn.Num() > 0)
			{
				const FString Hint = UsedIn.Num() == 1
					? FString::Printf(TEXT("Upgrades -> %s"), *UsedIn[0])
					: FString::Printf(TEXT("Upgrades -> %s (+%d)"), *UsedIn[0], UsedIn.Num() - 1);
				D.Text(FitShopLine(Hint, MetaF, TextMaxW), TextX, R.Min.Y + 36.f, MetaF, Hex(TEXT("7CA3BD")));
			}
		}
		else if (Def.Charges > 0)
		{
			const FString ChargeTag = FString::Printf(TEXT("CONSUMABLE  \u00B7  %d %s"), Def.Charges, Def.Charges == 1 ? TEXT("charge") : TEXT("charges"));
			D.Text(FitShopLine(ChargeTag, MetaF, TextMaxW), TextX, R.Min.Y + 36.f, MetaF, Hex(TEXT("7CF0C5")));
		}

		// Right-side cost & pill text
		D.TextV(CostStr, R.Max.X - 10.f, R.Min.Y + 13.f, CostF, bAfford ? (bHasDiscount ? Cyan : Gold) : Hex(TEXT("FF6B78")), EAlign::Right);
		if (!bCan && !Block.IsEmpty())
		{
			const FString ShortBlock = bSecretBlk ? TEXT("SECRET SHOP")
				: Block.ToString().Contains(TEXT("range")) ? TEXT("BASE ONLY")
				: Block.ToString().Contains(TEXT("gold")) ? TEXT("NEED GOLD")
				: Block.ToString().Contains(TEXT("full")) ? TEXT("BAG FULL") : TEXT("LOCKED");
			D.TextV(ShortBlock, PillX + PillW * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Black"), 6.2f),
				bSecretBlk ? Hex(TEXT("D8B4FE")) : Hex(TEXT("FF8A8D")), EAlign::Center);
		}
		else if (bCan)
		{
			const TCHAR* Cta = bHasDiscount ? TEXT("UPGRADE") : (Def.IsFusion() ? TEXT("BUILD") : TEXT("BUY"));
			D.TextV(Cta, PillX + PillW * 0.5f, PillY + PillH * 0.5f, Font(TEXT("Black"), 6.8f), bHover ? Ink : White, EAlign::Center);
		}
	}

	// ---- YOUR INVENTORY: SELL OWNED ITEMS (70% REFUND) ----
	const float SellY = Y + Hh - SellStripH - 34.f;
	D.L = BaseL;
	D.Rect(X + 18.f, SellY, W - 36.f, 1.5f, WithA(Gold, 0.45f));
	D.L = BaseL + 2;
	D.Text(TEXT("YOUR RIG SLOTS"), X + 22.f, SellY + 8.f, Font(TEXT("Black"), 9.f), Gold);
	D.Text(bDeadShop
			? TEXT("DEAD SHOPPING ACTIVE  \u00B7  CLICK ANY INSTALLED PART TO SELL (70% GOLD REFUND)")
			: (bRange ? TEXT("CLICK ANY INSTALLED PART TO SELL / TRADE-IN  (70% GOLD REFUND)") : TEXT("RETURN TO BASE PC WORTH COUNTER TO SELL PARTS")),
		X + 154.f, SellY + 10.f, Font(TEXT("Bold"), 7.5f), bDeadShop ? Cyan : (bRange ? Hex(TEXT("7CF0C5")) : Hex(TEXT("FF8A8D"))));

	const float SlotGap = 8.f;
	const float SlotW = (InnerW - SlotGap * 5.f) / 6.f;
	const float SlotH = 68.f;
	const float SlotY = SellY + 30.f;
	const FKWItemDef* HoveredRigDef = nullptr;
	int32 HoveredRigSlotIdx = INDEX_NONE;
	FBox2f HoveredRigRect(FVector2f::ZeroVector, FVector2f::ZeroVector);
	for (int32 I = 0; I < 6; ++I)
	{
		const float Sx = X + 18.f + I * (SlotW + SlotGap);
		const FBox2f SR(FVector2f(Sx, SlotY), FVector2f(Sx + SlotW, SlotY + SlotH));
		ShopInvSlotRects[I] = SR;
		const FName Id = Items ? Items->GetItemInSlot(I) : NAME_None;
		const FKWItemDef* Def = Id.IsNone() ? nullptr : UKWItemData::Find(Id);
		const bool bHov = SR.IsInside(MouseRef);
		if (Def && bHov)
		{
			HoveredRigDef = Def;
			HoveredRigSlotIdx = I;
			HoveredRigRect = SR;
		}

		D.L = BaseL;
		if (Def)
		{
			const int32 Refund = Items ? Items->GetSellValue(I) : FMath::RoundToInt(Def->Cost * UKWItemData::SellRefund);
			D.ChamferGradV(Sx, SlotY, SlotW, SlotH, 6.f, 2.f, 6.f, 2.f,
				bHov ? (bRange ? Hex(TEXT("4A1B20"), 0.95f) : Hex(TEXT("22384A"), 0.9f)) : Hex(TEXT("0A2235"), 0.92f), Hex(TEXT("05121D"), 0.96f));
			D.ChamferStroke(Sx, SlotY, SlotW, SlotH, 6.f, 2.f, 6.f, 2.f,
				bHov ? (bRange ? Hex(TEXT("FF6B78")) : Silver) : WithA(Def->Color, 0.8f), bHov ? 1.6f : 1.1f);

			const float Is = 42.f;
			const float Ix = Sx + 7.f, Iy = SlotY + 13.f;
			if (const FSlateBrush* IconB = GetItemIcon(Def->Id))
			{
				D.L = BaseL + 1;
				D.TexChamfer(*IconB, Ix, Iy, Is, Is, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
			}
			else
			{
				D.Chamfer(Ix, Iy, Is, Is, 5.f, 2.f, 5.f, 2.f, Lerp(Def->Color, Navy, 0.45f));
			}
			D.L = BaseL + 1;
			D.ChamferStroke(Ix, Iy, Is, Is, 5.f, 2.f, 5.f, 2.f, WithA(Def->Color, 0.9f), 1.1f);
			// Sell pill button inside right half of card
			const float PillX = Ix + Is + 6.f, PillW = SlotW - (Is + 19.f);
			D.Chamfer(PillX, SlotY + 38.f, PillW, 21.f, 4.f, 2.f, 4.f, 2.f,
				bRange ? (bHov ? KWUI::Red : Hex(TEXT("7A1822"), 0.92f)) : Hex(TEXT("1A2A36"), 0.8f));
			D.L = BaseL + 2;
			if (!GetItemIcon(Def->Id))
			{
				D.TextV(Def->Symbol, Ix + Is * 0.5f, Iy + Is * 0.5f, Font(TEXT("Black"), 8.f), White, EAlign::Center);
			}
			const int32 Ch = Items ? Items->GetSlotCharges(I) : 0;
			if (Ch > 0)
			{
				D.Text(FString::FromInt(Ch), Ix + Is - 3.f, Iy + Is - 13.f, Font(TEXT("Black"), 7.5f, 1.f), Gold, EAlign::Right);
			}
			const FString ShortName = Def->DisplayName.ToString();
			D.Text(ShortName.Len() > 12 ? ShortName.Left(11) + TEXT(".") : ShortName, PillX, SlotY + 7.f, Font(TEXT("Black"), 7.2f), White);
			D.Text(FString::Printf(TEXT("+%s g"), *FormatNum((float)Refund)), PillX, SlotY + 21.f, Font(TEXT("Bold"), 7.4f), Gold);
			D.TextV(bRange ? TEXT("SELL") : TEXT("LOCKED"), PillX + PillW * 0.5f, SlotY + 48.5f, Font(TEXT("Black"), 7.2f), bRange ? White : Silver, EAlign::Center);
		}
		else
		{
			D.Chamfer(Sx, SlotY, SlotW, SlotH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("05121D"), 0.72f));
			D.ChamferStroke(Sx, SlotY, SlotW, SlotH, 6.f, 2.f, 6.f, 2.f, Hex(TEXT("1E3D54"), 0.55f), 1.f);
			D.L = BaseL + 2;
			D.TextV(FString::Printf(TEXT("SLOT %d"), I + 1), Sx + SlotW * 0.5f, SlotY + SlotH * 0.5f, Font(TEXT("Bold"), 7.5f), Hex(TEXT("446075")), EAlign::Center);
		}
	}

	D.L = BaseL + 2;
	const bool bMsg = Now() - ShopMessageTime < 3.0;
	const FString ShopKeyLbl = FKWUserSettingsData::KeyShortLabel(GetSettingsData().ShopKey);
	D.Text(bMsg ? ShopMessage : FString::Printf(TEXT("%s / ESC to close   \u00B7   Hover any item for full specs & recipe   \u00B7   Click catalog to buy   \u00B7   Click Rig Slot to sell (70%%)"), *ShopKeyLbl),
		X + 24.f, Y + Hh - 26.f, Font(TEXT("Medium"), 7.5f), bMsg ? Gold : Hex(TEXT("7CA0B8")));

	// Floating Item Tooltip rendered above all shop elements
	const bool bCanShowTooltips = GetSettingsData().bShowTooltips
		&& !IsPauseMenuOpen() && !IsOptionsOpen() && !bControlsOpen && !IsEndScreenVisible() && !IsScoreboardOpen();
	if (bCanShowTooltips)
	{
		if (HoveredShopDef)
		{
			D.L = BaseL + 5;
			PaintItemTooltip(D, HoveredShopDef, Items, INDEX_NONE, FString(), 0, true, HoveredShopRect, true);
		}
		else if (HoveredRigDef && HoveredRigSlotIdx >= 0)
		{
			D.L = BaseL + 5;
			PaintItemTooltip(D, HoveredRigDef, Items, HoveredRigSlotIdx, FString(), Items ? Items->GetSlotCharges(HoveredRigSlotIdx) : 0, false, HoveredRigRect, false);
		}
	}
	D.L = BaseL;
}

// --------------------------------------------------------------------------------------------------------- end screen

void AKWHUD::PaintEndScreen(FKWDraw& D)
{
	const AKWGameState* GS = GetKWGameState();
	const int32 BaseL = D.L;
	const int32 Winner = EndWinner >= 0 ? EndWinner : (GS ? GS->GetWinningTeam() : -1);
	const bool bSpec = IsSpectating();
	const bool bWon = Winner == (int32)GetViewerTeam();
	const float Age = bMatchEnded ? (float)(Now() - EndTime) : 10.f;
	const float A = FMath::Clamp(Age / 0.6f, 0.f, 1.f);
	const FLinearColor C = bSpec
		? (Winner == KWTeam::Blue ? Blue : (Winner == KWTeam::Red ? KWUI::Red : Gold))
		: (bWon ? Gold : KWUI::Red);

	D.RectGradV(0.f, 0.f, D.Size.X, D.Size.Y, FLinearColor(0.01f, 0.03f, 0.06f, 0.62f * A), FLinearColor(0.f, 0.01f, 0.02f, 0.86f * A));
	const float Cx = D.Size.X * 0.5f;
	// title band
	D.RectGradH(0.f, 110.f, Cx, 120.f, WithA(C, 0.f), WithA(C, 0.32f * A));
	D.RectGradH(Cx, 110.f, Cx, 120.f, WithA(C, 0.32f * A), WithA(C, 0.f));
	D.Rect(Cx - 420.f, 228.f, 840.f, 3.f, WithA(C, A));
	D.L = BaseL + 1;
	const float Pop = 1.f + 0.25f * (1.f - FMath::Clamp(Age / 0.35f, 0.f, 1.f));
	const TCHAR* BannerTitle = Winner < 0 ? TEXT("MATCH OVER")
		: (bSpec ? (Winner == KWTeam::Red ? TEXT("RED TEAM WINS!") : TEXT("BLUE TEAM WINS!"))
			: (bWon ? TEXT("VICTORY") : TEXT("DEFEAT")));
	const FLinearColor BannerTextCol = bSpec
		? (Winner == KWTeam::Blue ? Hex(TEXT("7CC4FF")) : (Winner == KWTeam::Red ? Hex(TEXT("FF6B70")) : Hex(TEXT("FFE27A"))))
		: (bWon ? Hex(TEXT("FFE27A")) : Hex(TEXT("FF4D52")));
	D.TextScaled(BannerTitle, Cx, 166.f, Pop, Font(TEXT("Black"), 54.f, 3.f, FLinearColor(0, 0, 0, 0.7f * A)), WithA(BannerTextCol, A));
	const FString Reason = !EndReason.IsEmpty() ? EndReason : (GS ? GS->GetEndReason() : FString());
	if (GS)
	{
		D.Text(FString::Printf(TEXT("%s   \u00B7   RED %d  :  %d BLUE   \u00B7   %s"), *Reason.ToUpper(), GS->GetTeamScore(KWTeam::Red), GS->GetTeamScore(KWTeam::Blue), *FormatClock(GS->GetMatchTime())),
			Cx, 240.f, Font(TEXT("Bold"), 11.f), WithA(Light, A), EAlign::Center);
	}
	if (!GS)
	{
		D.L = BaseL;
		return;
	}

	// MVP + awards
	TArray<AKWHeroCharacter*> All = GS->GetTeamHeroes(KWTeam::Red);
	All.Append(GS->GetTeamHeroes(KWTeam::Blue));
	All.RemoveAll([](const AKWHeroCharacter* H) { return H == nullptr; });
	if (All.Num() == 0)
	{
		D.L = BaseL;
		return;
	}
	const int32 WinT = Winner;
	All.Sort([this, WinT](const AKWHeroCharacter& L, const AKWHeroCharacter& R) { return MvpScore(&L, WinT) > MvpScore(&R, WinT); });
	const AKWHeroCharacter* Mvp = All[0];
	const AKWHeroCharacter* TopKills = All[0];
	const AKWHeroCharacter* TopDmg = All[0];
	const AKWHeroCharacter* TopLevel = All[0];
	for (const AKWHeroCharacter* H : All)
	{
		if (H->Kills > TopKills->Kills) TopKills = H;
		if (H->HeroDamageDealt > TopDmg->HeroDamageDealt) TopDmg = H;
		if (H->GetHeroLevel() > TopLevel->GetHeroLevel()) TopLevel = H;
	}

	const float CardW = 380.f, CardH = 300.f, CardX = Cx - 560.f, CardY = 300.f;
	D.L = BaseL + 2;
	DrawPanel(D, CardX, CardY, CardW, CardH, 18.f, Gold);
	DrawPortrait(D, Mvp, CardX + CardW * 0.5f - 80.f, CardY + 40.f, 160.f, 16.f, false);
	D.L = BaseL + 3;
	D.ChamferStroke(CardX + CardW * 0.5f - 80.f, CardY + 40.f, 160.f, 160.f, 16.f, 16.f, 16.f, 16.f, Gold, 2.5f);
	D.Chamfer(CardX + CardW * 0.5f - 46.f, CardY + 14.f, 92.f, 24.f, 8.f, 8.f, 0.f, 0.f, Gold);
	D.L = BaseL + 4;
	D.TextV(TEXT("MATCH MVP"), CardX + CardW * 0.5f, CardY + 26.f, Font(TEXT("Black"), 9.f), Ink, EAlign::Center);
	D.Text(Mvp->GetDisplayName().ToString().ToUpper(), CardX + CardW * 0.5f, CardY + 210.f, Font(TEXT("Black"), 17.f), White, EAlign::Center);
	D.Text(FString::Printf(TEXT("%s TEAM   \u00B7   LV %d"), Mvp->GetTeam() == KWTeam::Red ? TEXT("RED") : TEXT("BLUE"), Mvp->GetHeroLevel()), CardX + CardW * 0.5f, CardY + 238.f, Font(TEXT("Bold"), 8.5f), Mvp->GetTeam() == KWTeam::Red ? Hex(TEXT("FF8A8D")) : Hex(TEXT("8FD0FF")), EAlign::Center);
	D.Text(FString::Printf(TEXT("%d / %d / %d   \u00B7   MVP %.1f"), Mvp->Kills, Mvp->Deaths, Mvp->Assists, MvpScore(Mvp, WinT)), CardX + CardW * 0.5f, CardY + 260.f, Font(TEXT("Bold"), 10.f), Gold, EAlign::Center);

	// awards + results table
	const float TX = CardX + CardW + 24.f, TW = 720.f;
	D.L = BaseL + 2;
	DrawPanel(D, TX, CardY, TW, CardH + 120.f, 18.f, Cyan);
	const struct { const TCHAR* Label; const AKWHeroCharacter* H; FString V; } Awards[3] = {
		{ TEXT("MOST KILLS"), TopKills, FString::FromInt(TopKills->Kills) },
		{ TEXT("TOP DAMAGE"), TopDmg, FormatNum(TopDmg->HeroDamageDealt) },
		{ TEXT("HIGHEST LEVEL"), TopLevel, FString::FromInt(TopLevel->GetHeroLevel()) } };
	for (int32 I = 0; I < 3; ++I)
	{
		const float AX = TX + 18.f + I * 232.f, AY = CardY + 16.f;
		D.L = BaseL + 2;
		D.Chamfer(AX, AY, 222.f, 64.f, 8.f, 2.f, 8.f, 2.f, Hex(TEXT("0A2438"), 0.85f));
		DrawPortrait(D, Awards[I].H, AX + 8.f, AY + 8.f, 48.f, 6.f, false);
		D.L = BaseL + 4;
		D.Text(Awards[I].Label, AX + 66.f, AY + 9.f, Font(TEXT("Black"), 7.5f), Gold);
		D.Text(Awards[I].H->GetDisplayName().ToString(), AX + 66.f, AY + 24.f, Font(TEXT("Bold"), 9.f), White);
		D.Text(Awards[I].V, AX + 66.f, AY + 41.f, Font(TEXT("Black"), 10.f), Hex(TEXT("9AD7FF")));
	}
	float Ry = CardY + 96.f;
	const FSlateFontInfo RF = Font(TEXT("Bold"), 9.f);
	D.L = BaseL + 4;
	const float C1 = TX + 70.f, C2 = TX + 300.f, C3 = TX + 400.f, C4 = TX + 520.f, C5 = TX + TW - 20.f;
	D.Text(TEXT("HERO"), C1, Ry, Font(TEXT("Black"), 7.f), Hex(TEXT("8FB3CC")));
	D.Text(TEXT("K / D / A"), C2, Ry, Font(TEXT("Black"), 7.f), Hex(TEXT("8FB3CC")));
	D.Text(TEXT("LV"), C3, Ry, Font(TEXT("Black"), 7.f), Hex(TEXT("8FB3CC")));
	D.Text(TEXT("HERO DMG"), C4, Ry, Font(TEXT("Black"), 7.f), Hex(TEXT("8FB3CC")));
	D.Text(TEXT("MVP"), C5, Ry, Font(TEXT("Black"), 7.f), Hex(TEXT("8FB3CC")), EAlign::Right);
	Ry += 18.f;
	for (int32 I = 0; I < All.Num() && I < 10; ++I)
	{
		const AKWHeroCharacter* H = All[I];
		const float RH = 38.f;
		D.L = BaseL + 2;
		D.Rect(TX + 14.f, Ry, TW - 28.f, RH - 3.f, H->GetTeam() == KWTeam::Red ? Hex(TEXT("CF151A"), 0.14f) : Hex(TEXT("1D8FE1"), 0.14f));
		DrawPortrait(D, H, TX + 22.f, Ry + 3.f, RH - 9.f, 4.f, false);
		D.L = BaseL + 4;
		const float Mid = Ry + (RH - 3.f) * 0.5f;
		D.TextV(FString::Printf(TEXT("%d"), I + 1), TX + 62.f, Mid, Font(TEXT("Black"), 8.f), Hex(TEXT("5C768A")), EAlign::Right);
		D.TextV(H->GetDisplayName().ToString(), C1, Mid, RF, H == GetViewHero() ? Gold : White);
		D.TextV(FString::Printf(TEXT("%d / %d / %d"), H->Kills, H->Deaths, H->Assists), C2, Mid, RF, Light);
		D.TextV(FString::FromInt(H->GetHeroLevel()), C3, Mid, RF, Gold);
		D.TextV(FormatNum(H->HeroDamageDealt), C4, Mid, RF, Light);
		D.TextV(FString::Printf(TEXT("%.1f"), MvpScore(H, WinT)), C5, Mid, RF, I == 0 ? Gold : Silver, EAlign::Right);
		Ry += RH;
		if (Ry > CardY + CardH + 100.f)
		{
			break;
		}
	}

	// Post-match CTAs (Play Again / Main Menu — LAN clients only see Disconnect to Menu)
	const bool bIsHost = GetWorld() && GetWorld()->GetAuthGameMode<AKWGameMode>() != nullptr;
	const float BtnY = CardY + CardH + 144.f;
	const float BtnW = 240.f, BtnH = 54.f, BtnGap = 20.f;
	if (bIsHost)
	{
		EndPlayAgainRect = FBox2f(FVector2f(Cx - BtnW - BtnGap * 0.5f, BtnY), FVector2f(Cx - BtnGap * 0.5f, BtnY + BtnH));
		EndMainMenuRect = FBox2f(FVector2f(Cx + BtnGap * 0.5f, BtnY), FVector2f(Cx + BtnW + BtnGap * 0.5f, BtnY + BtnH));
		const bool bHoverPlay = EndPlayAgainRect.IsInside(MouseRef);
		D.L = BaseL + 3;
		D.ChamferGradV(EndPlayAgainRect.Min.X, EndPlayAgainRect.Min.Y, BtnW, BtnH, 10.f, 4.f, 10.f, 4.f,
			bHoverPlay ? Hex(TEXT("E71E24")) : KWUI::Red, bHoverPlay ? KWUI::Red : DeepRed);
		D.ChamferStroke(EndPlayAgainRect.Min.X, EndPlayAgainRect.Min.Y, BtnW, BtnH, 10.f, 4.f, 10.f, 4.f,
			bHoverPlay ? White : WithA(White, 0.35f), 1.5f);
		D.L = BaseL + 4;
		D.TextV(bSpec ? TEXT("\u25B6   WATCH NEW MATCH") : TEXT("\u25B6   PLAY AGAIN"), EndPlayAgainRect.GetCenter().X, EndPlayAgainRect.GetCenter().Y, Font(TEXT("Black"), 12.f), White, EAlign::Center);
	}
	else
	{
		EndPlayAgainRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
		EndMainMenuRect = FBox2f(FVector2f(Cx - BtnW * 0.5f, BtnY), FVector2f(Cx + BtnW * 0.5f, BtnY + BtnH));
	}
	const bool bHoverMenu = EndMainMenuRect.IsInside(MouseRef);
	D.L = BaseL + 3;
	D.ChamferGradV(EndMainMenuRect.Min.X, EndMainMenuRect.Min.Y, BtnW, BtnH, 10.f, 4.f, 10.f, 4.f,
		bHoverMenu ? Hex(TEXT("22618A")) : Hex(TEXT("0F3A58"), 0.92f), Hex(TEXT("071A29"), 0.95f));
	D.ChamferStroke(EndMainMenuRect.Min.X, EndMainMenuRect.Min.Y, BtnW, BtnH, 10.f, 4.f, 10.f, 4.f,
		bHoverMenu ? Cyan : Hex(TEXT("3B5163")), 1.4f);
	D.L = BaseL + 4;
	D.TextV(bIsHost ? TEXT("MAIN MENU") : TEXT("DISCONNECT TO MENU"), EndMainMenuRect.GetCenter().X, EndMainMenuRect.GetCenter().Y, Font(TEXT("Black"), 11.5f), bHoverMenu ? White : Light, EAlign::Center);
	D.L = BaseL;
}
