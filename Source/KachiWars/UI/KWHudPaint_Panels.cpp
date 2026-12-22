// Kachi Wars HUD — modal panels: Tab scoreboard, N shop (UKWItemData catalog / UKWItemComponent::BuyItem), victory / defeat +
// MVP screen (spec §9 MVP score = K*3.5 + A*1.6 - D*1.4 + heroDamage/2500 + 4 on the winning team).
#include "UI/KWHUD.h"
#include "UI/KWHudDraw.h"
#include "KWPublicApi.h"
#include "KWBossDropItem.h"
#include "KWDefenseTower.h"
#include "KWGoalZone.h"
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
	if (S.HealPower) P.Add(FString::Printf(TEXT("+%d%% HEAL"), FMath::RoundToInt(S.HealPower * 100.f)));
	if (S.Tenacity) P.Add(FString::Printf(TEXT("+%d%% TEN"), FMath::RoundToInt(S.Tenacity * 100.f)));
	if (S.DamageReflect) P.Add(FString::Printf(TEXT("%d%% THORN"), FMath::RoundToInt(S.DamageReflect * 100.f)));
	if (S.AllyAuraArmor) P.Add(FString::Printf(TEXT("+%d AURA ARM"), FMath::RoundToInt(S.AllyAuraArmor)));
	if (S.Lifesteal) P.Add(FString::Printf(TEXT("+%d%% PHYS LIFESTEAL"), FMath::RoundToInt(S.Lifesteal * 100.f)));
	if (S.SpellLifesteal) P.Add(FString::Printf(TEXT("+%d%% MAGIC LIFESTEAL"), FMath::RoundToInt(S.SpellLifesteal * 100.f)));
	if (S.MagicShield) P.Add(FString::Printf(TEXT("+%d MAGIC SHIELD"), FMath::RoundToInt(S.MagicShield)));
	if (S.PhysicalReduction) P.Add(FString::Printf(TEXT("-%d%% PHYS DMG"), FMath::RoundToInt(S.PhysicalReduction * 100.f)));
	if (S.ArmorShred) P.Add(FString::Printf(TEXT("-%d ENEMY ARM"), FMath::RoundToInt(S.ArmorShred)));
	// effect parts go first: the card line is cut at its end
	TArray<FString> Fx;
	auto Pct = [](float V) { return FMath::RoundToInt(V * 100.f); };
	if (S.ThrottleOnPhysical) Fx.Add(FString::Printf(TEXT("HITS THROTTLE %d%%"), Pct(S.ThrottleOnPhysical)));
	if (S.ThrottleOnMagic) Fx.Add(FString::Printf(TEXT("SKILLS THROTTLE %d%%"), Pct(S.ThrottleOnMagic)));
	if (S.OverheatPctMaxHp) Fx.Add(FString::Printf(TEXT("OVERHEAT %.1f%% HP"), S.OverheatPctMaxHp * 100.f));
	if (S.AuraAttackSlow) Fx.Add(FString::Printf(TEXT("AURA -%d%% ATK SPD"), Pct(S.AuraAttackSlow)));
	if (S.AuraThrottle) Fx.Add(FString::Printf(TEXT("AURA THROTTLE %d%%"), Pct(S.AuraThrottle)));
	if (S.ArmorPen) Fx.Add(FString::Printf(TEXT("%d%% ARMOR PEN"), Pct(S.ArmorPen)));
	if (S.MagicPen) Fx.Add(FString::Printf(TEXT("%d%% MAGIC PEN"), Pct(S.MagicPen)));
	if (S.MagicStackReduction) Fx.Add(FString::Printf(TEXT("-%d%% MAGIC/STACK"), Pct(S.MagicStackReduction)));
	if (S.LowHpShield) Fx.Add(FString::Printf(TEXT("LOW-HP SHIELD %d"), FMath::RoundToInt(S.LowHpShield)));
	if (S.ChargedHitDamage) Fx.Add(FString::Printf(TEXT("CHARGED HIT +%d"), FMath::RoundToInt(S.ChargedHitDamage)));
	if (S.ExecuteHpPct) Fx.Add(FString::Printf(TEXT("EXECUTE <%.0f%% HP"), S.ExecuteHpPct * 100.f));
	if (S.AllyRescueShield) Fx.Add(FString::Printf(TEXT("ALLY SHIELD %d"), FMath::RoundToInt(S.AllyRescueShield)));
	if (S.TakedownUltCut) Fx.Add(FString::Printf(TEXT("TAKEDOWN -%d%% R/F CD"), Pct(S.TakedownUltCut)));
	if (S.AttackerSlow) Fx.Add(FString::Printf(TEXT("SLOWS ATTACKERS %d%%"), Pct(S.AttackerSlow)));
	Fx.Append(P);
	return FString::Join(Fx, TEXT("  "));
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
	const bool bUnite = GS->IsUniteMode();
	D.L = BaseL + 2;
	D.Text(bUnite ? TEXT("TROPICAL UNITE  &  PLAYER ITEM BUILDS") : TEXT("GAME STATUS  &  PLAYER ITEM BUILDS"), X + 22.f, Y + 13.f, Font(TEXT("Black"), 15.f), White);
	const FLinearColor DiffCol = GS->AiDifficulty == EKWAiDifficulty::Easy ? Emerald
		: (GS->AiDifficulty == EKWAiDifficulty::Hard ? Hex(TEXT("F59E0B"))
			: (GS->AiDifficulty == EKWAiDifficulty::Extreme ? Hex(TEXT("EF4444")) : Cyan));
	if (bUnite)
	{
		D.Text(FString::Printf(TEXT("TROPICAL UNITE   \u00B7   TIME LEFT %s   \u00B7   %s   \u00B7   AI: %s"),
			*FormatClock(GS->GetUniteTimeRemaining()),
			GS->IsFinalTwoMinutes() ? TEXT("FINAL STRETCH 2\u00D7 SCORES") : TEXT("10:00 POINT SCORING"),
			KWAiDifficultyName(GS->AiDifficulty)),
			X + 22.f, Y + 39.f, Font(TEXT("Bold"), 8.2f), GS->IsFinalTwoMinutes() ? Gold : Hex(TEXT("8FB3CC")));
	}
	else
	{
		D.Text(FString::Printf(TEXT("%s   \u00B7   CLOCK %s   \u00B7   FIRST TO %d KILLS   \u00B7   %s   \u00B7   AI: %s"),
			*GS->ModeName.ToString().ToUpper(), *FormatClock(GS->GetMatchTime()), GS->GetKillLimit(),
			bNight ? TEXT("NIGHT") : TEXT("DAY"), KWAiDifficultyName(GS->AiDifficulty)),
			X + 22.f, Y + 39.f, Font(TEXT("Bold"), 8.2f), Hex(TEXT("8FB3CC")));
	}

	// Team Score + Net Worth comparison in top-right
	const int32 BoardRedScore = bUnite ? GS->GetUniteScore(KWTeam::Red) : GS->GetTeamScore(KWTeam::Red);
	const int32 BoardBlueScore = bUnite ? GS->GetUniteScore(KWTeam::Blue) : GS->GetTeamScore(KWTeam::Blue);
	D.TextV(FString::Printf(TEXT("RED  %d"), BoardRedScore), X + W - 360.f, Y + 26.f, Font(TEXT("Black"), 20.f), Hex(TEXT("FF5A5F")), EAlign::Right);
	D.TextV(TEXT(":"), X + W - 342.f, Y + 26.f, Font(TEXT("Black"), 18.f), Silver, EAlign::Center);
	D.TextV(FString::Printf(TEXT("%d  BLUE"), BoardBlueScore), X + W - 324.f, Y + 26.f, Font(TEXT("Black"), 20.f), Hex(TEXT("5AB8FF")));
	D.TextV(FString::Printf(TEXT("NET WORTH:  %s g   vs   %s g"), *FormatNum(TeamNetWorth[0]), *FormatNum(TeamNetWorth[1])),
		X + W - 342.f, Y + 48.f, Font(TEXT("Bold"), 7.5f), Gold, EAlign::Center);

	D.TextV(TEXT("TAB / ESC"), ScoreboardCloseRect.Min.X - 10.f, Y + 28.f, Font(TEXT("Bold"), 7.f), Hex(TEXT("7FA6C2")), EAlign::Right);
	D.TextV(TEXT("X"), ScoreboardCloseRect.GetCenter().X, ScoreboardCloseRect.GetCenter().Y, Font(TEXT("Black"), 10.f), White, EAlign::Center);

	// Live Game Status Strip (5 structured objective / arena status tiles)
	const float StripY = Y + 64.f, StripH = 34.f;
	struct FStatusTile { FString Label; FString Value; FLinearColor Accent; };
	FStatusTile Tiles[5];
	if (bUnite)
	{
		int32 GoalsAlive[2] = { 0, 0 };
		if (GetWorld())
		{
			for (TActorIterator<AKWGoalZone> It(GetWorld()); It; ++It)
			{
				const AKWGoalZone* Gz = *It;
				if (Gz && !Gz->IsPendingKillPending() && !Gz->IsBroken() && Gz->GetTeam() <= KWTeam::Blue)
				{
					++GoalsAlive[Gz->GetTeam()];
				}
			}
		}
		const AKWNeutralUnit* TopObj = Dir ? Dir->GetUniteTopObjective() : nullptr;
		const AKWNeutralUnit* BotObj = Dir ? Dir->GetUniteBotObjective() : nullptr;
		const AKWNeutralUnit* CenterObj = Dir ? Dir->GetUniteCenterLegendary() : nullptr;
		if (const UKWEventsSubsystem* EvU = UKWEventsSubsystem::Get(this))
		{
			for (const TObjectPtr<AKWUnitBase>& UP : EvU->GetUnits())
			{
				const AKWNeutralUnit* NU = Cast<AKWNeutralUnit>(UP.Get());
				if (!NU || NU->IsDead() || !NU->IsTargetable()) continue;
				switch (NU->GetUniteObjKind())
				{
				case EKWUniteObjKind::TopObjective:    if (!TopObj) TopObj = NU; break;
				case EKWUniteObjKind::BotObjective:    if (!BotObj) BotObj = NU; break;
				case EKWUniteObjKind::CenterLegendary: if (!CenterObj) CenterObj = NU; break;
				default: break;
				}
			}
		}
		const bool bFinal2M = GS->IsFinalTwoMinutes();
		const FString TopVal = (TopObj && !TopObj->IsDead())
			? FString::Printf(TEXT("ALIVE \u00B7 %d%% HP"), FMath::RoundToInt(TopObj->GetHealthPct() * 100.f))
			: (GS->TopObjectiveSpawnRemaining > 0.5f
				? FString::Printf(TEXT("SPAWN  %s"), *FormatClock(GS->TopObjectiveSpawnRemaining))
				: (bFinal2M ? TEXT("ENDED") : TEXT("SLAIN")));
		const FString BotVal = (BotObj && !BotObj->IsDead())
			? FString::Printf(TEXT("ALIVE \u00B7 %d%% HP"), FMath::RoundToInt(BotObj->GetHealthPct() * 100.f))
			: (GS->BotObjectiveSpawnRemaining > 0.5f
				? FString::Printf(TEXT("SPAWN  %s"), *FormatClock(GS->BotObjectiveSpawnRemaining))
				: (bFinal2M ? TEXT("ENDED") : TEXT("SLAIN")));
		const FString CenterVal = (CenterObj && !CenterObj->IsDead())
			? FString::Printf(TEXT("ALIVE \u00B7 %d%% HP"), FMath::RoundToInt(CenterObj->GetHealthPct() * 100.f))
			: (GS->LegendaryBossSpawnRemaining > 0.5f
				? FString::Printf(TEXT("SPAWN  %s"), *FormatClock(GS->LegendaryBossSpawnRemaining))
				: (bFinal2M ? TEXT("SLAIN") : TEXT("DORMANT")));
		Tiles[0] = { TEXT("ACTIVE GOAL ZONES"), FString::Printf(TEXT("RED %d  \u00B7  BLUE %d"), GoalsAlive[0], GoalsAlive[1]), Hex(TEXT("14B8A6")) };
		Tiles[1] = { TEXT("TOP: FIREWALL COLOSSUS"), TopVal, (TopObj && !TopObj->IsDead()) ? Hex(TEXT("38BDF8")) : (GS->TopObjectiveSpawnRemaining > 0.5f ? Hex(TEXT("7DD3FC")) : Hex(TEXT("94A3B8"))) };
		Tiles[2] = { TEXT("BOT: OVERCLOCK DRAGON"), BotVal, (BotObj && !BotObj->IsDead()) ? Hex(TEXT("FB923C")) : (GS->BotObjectiveSpawnRemaining > 0.5f ? Hex(TEXT("FDBA74")) : Hex(TEXT("94A3B8"))) };
		Tiles[3] = { TEXT("CENTER: BLUE SCREEN TITAN"), CenterVal, (CenterObj && !CenterObj->IsDead()) ? Gold : (GS->LegendaryBossSpawnRemaining > 0.5f ? Hex(TEXT("FDE047")) : Hex(TEXT("94A3B8"))) };
		Tiles[4] = { TEXT("UNITE MATCH RULE"), bFinal2M ? TEXT("FINAL STRETCH \u00B7 2\u00D7 SCORES!") : TEXT("10:00 POINT RACE \u00B7 [X] DUNK"), bFinal2M ? Gold : Cyan };
	}
	else
	{
		if (TotalTowers > 0)
		{
			Tiles[0] = { TEXT("DEFENSE TOWERS"), FString::Printf(TEXT("RED %d  \u00B7  BLUE %d"), TowersAlive[0], TowersAlive[1]), Cyan };
		}
		else
		{
			Tiles[0] = { TEXT("ARENA MODE"), GS->IsLanMatch() ? FString::Printf(TEXT("LAN (%dP)"), GS->GetActivePlayerCount()) : TEXT("LOCAL ARENA"), Cyan };
		}
		if (BossNorth)
		{
			const FString Mk = AKWWorldBoss::GetTierRoman(BossNorth->GetUpgradeTier());
			Tiles[1] = { TEXT("NORTH BOSS LISA"), FString::Printf(TEXT("ALIVE %s \u00B7 %d%% HP"), *Mk, FMath::RoundToInt(BossNorth->GetHealthPct() * 100.f)), Hex(TEXT("FF5A5F")) };
		}
		else
		{
			Tiles[1] = { TEXT("NORTH BOSS LISA"), NorthRespawnIn > 0.f ? FString::Printf(TEXT("RESPAWN  %s"), *FormatClock(NorthRespawnIn)) : TEXT("DORMANT"), Hex(TEXT("F87171")) };
		}
		if (BossSouth)
		{
			const FString Mk = AKWWorldBoss::GetTierRoman(BossSouth->GetUpgradeTier());
			Tiles[2] = { TEXT("SOUTH BOSS JENSEN"), FString::Printf(TEXT("ALIVE %s \u00B7 %d%% HP"), *Mk, FMath::RoundToInt(BossSouth->GetHealthPct() * 100.f)), Hex(TEXT("22C55E")) };
		}
		else
		{
			Tiles[2] = { TEXT("SOUTH BOSS JENSEN"), SouthRespawnIn > 0.f ? FString::Printf(TEXT("RESPAWN  %s"), *FormatClock(SouthRespawnIn)) : TEXT("DORMANT"), Hex(TEXT("4ADE80")) };
		}
		Tiles[3] = {
			TEXT("WAVE & RUNES"),
			RunesUp > 0
				? FString::Printf(TEXT("WAVE %ds \u00B7 %d RUNES UP"), FMath::CeilToInt(GS->GetNextWaveIn()), RunesUp)
				: FString::Printf(TEXT("WAVE %ds \u00B7 RUNE %s"), FMath::CeilToInt(GS->GetNextWaveIn()), *FormatClock(NextRuneIn)),
			Gold
		};
		Tiles[4] = {
			TEXT("AI & TEAM ECONOMY"),
			FString::Printf(TEXT("AI %s \u00B7 SHARED XP/GOLD"), KWAiDifficultyName(GS->AiDifficulty)),
			DiffCol
		};
	}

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
	const UKWItemComponent* HoveredItems = nullptr;
	int32 HoveredSlotIdx = INDEX_NONE;
	FString HoveredOwner;
	int32 HoveredCharges = 0;
	FBox2f HoveredRect(FVector2f::ZeroVector, FVector2f::ZeroVector);
	const AKWHeroCharacter* HoveredHero = nullptr;
	FBox2f HoveredHeroRect(FVector2f::ZeroVector, FVector2f::ZeroVector);

	const bool bSpecBoard = IsSpectating();
	const FKWUserSettingsData& BoardSettings = GetSettingsData();
	const AKWPlayerController* BoardPC = GetKWController();
	const TArray<AKWHeroCharacter*> BoardAllies = (!bSpecBoard && BoardPC) ? BoardPC->GetOrderedAllies() : TArray<AKWHeroCharacter*>();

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
			const bool bSpec = bSpecBoard;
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
			if (!bSpec && Team == GetViewerTeam())
			{
				FString BoardKeyTag;
				FLinearColor BoardKeyCol = Cyan;
				if (bMe)
				{
					BoardKeyTag = FKWUserSettingsData::KeyShortLabel(BoardSettings.CenterHeroKey);
					BoardKeyCol = Gold;
				}
				else if (BoardAllies.Num() > 0 && H == BoardAllies[0])
				{
					BoardKeyTag = FKWUserSettingsData::KeyShortLabel(BoardSettings.SelectAlly1Key);
				}
				else if (BoardAllies.Num() > 1 && H == BoardAllies[1])
				{
					BoardKeyTag = FKWUserSettingsData::KeyShortLabel(BoardSettings.SelectAlly2Key);
				}
				if (!BoardKeyTag.IsEmpty())
				{
					const float BoardChipW = BoardKeyTag.Len() > 2 ? 22.f : 16.f;
					D.L = BaseL + 1;
					D.Chamfer(ColHero + 1.5f, Yc + 5.5f, BoardChipW, 11.f, 2.f, 2.f, 2.f, 2.f, Hex(TEXT("04101A"), 0.88f));
					D.L = BaseL + 2;
					D.TextV(BoardKeyTag, ColHero + 1.5f + BoardChipW * 0.5f, Yc + 11.f, Font(TEXT("Black"), 5.6f), BoardKeyCol, EAlign::Center);
				}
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
			{
				FString BoardName = H->GetDisplayName().ToString();
				const float MaxBoardNameW = FMath::Max(110.f, ColLv - NameX - 10.f);
				float NameSz = 10.f;
				FSlateFontInfo NameF = Font(TEXT("Black"), NameSz);
				while (NameSz > 7.2f && D.Measure(BoardName, NameF).X > MaxBoardNameW)
				{
					NameSz = FMath::Max(7.2f, NameSz - 0.7f);
					NameF = Font(TEXT("Black"), NameSz);
				}
				while (BoardName.Len() > 8 && D.Measure(BoardName, NameF).X > MaxBoardNameW)
				{
					BoardName = BoardName.Left(BoardName.Len() - 3) + TEXT("..");
				}
				D.Text(BoardName, NameX, Yc + 6.f, NameF, bMe ? (bSpec ? Cyan : Gold) : White);
			}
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
				const int32 SlotLvl = Items ? Items->GetSlotLevel(S) : 0;
				const int32 SlotMaxLvl = Items ? Items->GetSlotMaxLevel(S) : 1;
				const bool bSecret = UKWItemData::IsSecretItem(*Def);
				const FLinearColor BorderCol = bHov ? Gold
					: (bSecret ? Hex(TEXT("C084FC"))
						: (Def->Tier >= 6 ? Hex(TEXT("FF2D55"))
							: (Def->Tier == 5 ? Hex(TEXT("00E5FF"))
								: (Def->Tier == 4 ? Hex(TEXT("FB923C"))
									: (Def->Tier == 3 ? Hex(TEXT("F0ABFC"))
										: (Def->Tier == 2 ? Gold : WithA(Def->Color, 0.90f)))))));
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
				D.ChamferStroke(Sx, SlotY, SlotS, SlotS, 5.f, 2.f, 5.f, 2.f, BorderCol, bHov ? 2.2f : (Def->Tier >= 2 || SlotMaxLvl > 1 ? 1.6f : 1.1f));
				// Tier micro-pill on T2..T6 / Secret rigs, or Core Lv badge
				if (SlotLvl > 0 && SlotMaxLvl > 1)
				{
					D.Chamfer(Sx, SlotY, 18.f, 11.f, 3.f, 0.f, 3.f, 0.f, Gold);
					D.L = BaseL + 4;
					D.TextV(FString::Printf(TEXT("L%d"), SlotLvl), Sx + 9.f, SlotY + 5.5f, Font(TEXT("Black"), 5.5f), Ink, EAlign::Center);
					D.L = BaseL + 3;
				}
				else if (bSecret || Def->Tier >= 2)
				{
					const FString TTag = bSecret ? TEXT("S") : UKWItemData::GetTierLabel(*Def);
					const FLinearColor TCol = bSecret ? Hex(TEXT("A855F7"))
						: (Def->Tier >= 6 ? Hex(TEXT("FF2D55"))
							: (Def->Tier == 5 ? Hex(TEXT("00E5FF"))
								: (Def->Tier == 4 ? Hex(TEXT("FB923C"))
									: (Def->Tier == 3 ? Hex(TEXT("E879F9")) : Gold))));
					D.Chamfer(Sx, SlotY, 16.f, 11.f, 3.f, 0.f, 3.f, 0.f, TCol);
					D.L = BaseL + 4;
					D.TextV(TTag, Sx + 8.f, SlotY + 5.5f, Font(TEXT("Black"), 5.5f), Def->Tier >= 6 ? White : Ink, EAlign::Center);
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
					HoveredItems = Items;
					HoveredSlotIdx = S;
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
			PaintItemTooltip(D, HoveredDef, HoveredItems, HoveredSlotIdx, HoveredOwner, HoveredCharges, false, HoveredRect, true);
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

namespace KWShopRoles
{
	enum ERole : uint8 { Fighter, Mage, Marksman, Assassin };
	/** Which role tabs an item shows in (an item can be in several). Tank and support use the items' own flags. */
	static bool IsFor(const FKWItemDef& D, ERole Role)
	{
		if (UKWItemData::IsSecretItem(D) || D.Shop == TEXT("consumables"))
		{
			return false;
		}
		const FKWItemStats& S = D.Stats;
		const bool bSupportOrTank = UKWItemData::IsSupportItem(D) || UKWItemData::IsTankItem(D);
		switch (Role)
		{
		case Mage:
			return D.AttrFocus == EKWHeroAttr::Intelligence || S.SpellAmp > 0.f || S.Int > 0.f || S.MagicPen > 0.f || S.OverheatPctMaxHp > 0.f;
		case Marksman:
			return !bSupportOrTank && (S.AttackSpeed > 0.f || (S.Crit > 0.f && D.AttrFocus != EKWHeroAttr::Strength) || S.Agi > 0.f);
		case Assassin:
			return !bSupportOrTank && (S.ExecuteHpPct > 0.f || S.ArmorPen > 0.f || S.ChargedHitDamage > 0.f || S.CritMult > 0.f
				|| (S.Atk > 0.f && S.MoveSpeed > 0.f) || (S.Agi > 0.f && S.Crit > 0.f));
		case Fighter:
		default:
			return !UKWItemData::IsSupportItem(D) && (D.AttrFocus == EKWHeroAttr::Strength || S.Str > 0.f || S.Lifesteal > 0.f
				|| (S.Atk > 0.f && (S.Hp > 0.f || S.Armor > 0.f)) || S.ThrottleOnPhysical > 0.f || S.LowHpShield > 0.f);
		}
	}
	/** FOR YOU: the items that suit this hero (its attribute or universal; tank gear for STR heroes, support gear for supports). */
	static bool IsForHero(const FKWItemDef& D, const AKWHeroCharacter* H)
	{
		if (!H || UKWItemData::IsSecretItem(D) || D.Shop == TEXT("consumables"))
		{
			return false;
		}
		const FKWHeroClassDef C = H->GetClassDef();
		if (UKWItemData::IsOffSpecItem(D, C.Classification))
		{
			return false;
		}
		const bool bSupportHero = UKWHeroData::IsSupportClass(C.Id);
		if (UKWItemData::IsSupportItem(D) && !bSupportHero)
		{
			return false;
		}
		if (UKWItemData::IsTankItem(D) && C.Classification != EKWHeroAttr::Strength)
		{
			return false;
		}
		return true;
	}
}

void AKWHUD::PaintShop(FKWDraw& D)
{
	const int32 BaseL = D.L;
	AKWHeroCharacter* H = GetViewHero();
	UKWItemComponent* Items = H ? H->GetItems() : nullptr;
	const EKWHeroAttr HeroAttr = H ? H->GetClassDef().Classification : EKWHeroAttr::Agility;
	const bool bInSecretShop = H && AKWSecretShopVolume::IsHeroInAnySecretShop(H);
	const float SecretPulse = 0.55f + 0.45f * FMath::Sin((float)Now() * 5.2f);
	const FLinearColor SecretNeon = Lerp(Hex(TEXT("A855F7")), Cyan, 0.38f * SecretPulse);

	// 11 compact tabs: 0:ALL, 1:FOR YOU, 2:CORE ★, 3:TANK, 4:FIGHTER, 5:MAGE, 6:MARKSMAN, 7:ASSASSIN, 8:SUPPORT, 9:BUILDS (T1-T6), 10:USE
	static const TCHAR* TabNames[11] = {
		TEXT("ALL"), TEXT("FOR YOU"), TEXT("CORE \u2605"), TEXT("TANK"), TEXT("FIGHTER"), TEXT("MAGE"), TEXT("MARKSMAN"), TEXT("ASSASSIN"), TEXT("SUPPORT"), TEXT("BUILDS"), TEXT("USE")
	};
	const FLinearColor TabCols[11] = {
		Cyan,
		Hex(TEXT("A3E635")),
		Gold,
		Hex(TEXT("FF5A36")),
		Hex(TEXT("FB923C")),
		Hex(TEXT("A855F7")),
		Hex(TEXT("38BDF8")),
		Hex(TEXT("FF2D55")),
		Hex(TEXT("34D399")),
		Hex(TEXT("FBBF24")),
		Emerald
	};
	ShopTab = FMath::Clamp(ShopTab, 0, 10);

	TArray<const FKWItemDef*> TabDefs;
	for (const FKWItemDef& Def : UKWItemData::GetItems())
	{
		bool bInclude = false;
		switch (ShopTab)
		{
		case 0:  bInclude = true; break; // ALL
		case 1:  bInclude = KWShopRoles::IsForHero(Def, H); break; // FOR YOU
		case 2:  bInclude = UKWItemData::IsCoreItem(Def); break; // CORE ★
		case 3:  bInclude = !UKWItemData::IsSecretItem(Def) && UKWItemData::IsTankItem(Def); break; // TANK
		case 4:  bInclude = KWShopRoles::IsFor(Def, KWShopRoles::Fighter); break; // FIGHTER
		case 5:  bInclude = KWShopRoles::IsFor(Def, KWShopRoles::Mage); break; // MAGE
		case 6:  bInclude = KWShopRoles::IsFor(Def, KWShopRoles::Marksman); break; // MARKSMAN
		case 7:  bInclude = KWShopRoles::IsFor(Def, KWShopRoles::Assassin); break; // ASSASSIN
		case 8:  bInclude = !UKWItemData::IsSecretItem(Def) && UKWItemData::IsSupportItem(Def); break; // SUPPORT
		case 9:  bInclude = !UKWItemData::IsSecretItem(Def) && !UKWItemData::IsCoreItem(Def) && Def.Tier >= 1 && Def.Shop != TEXT("consumables"); break; // BUILDS T1-T6
		case 10: bInclude = Def.Shop == TEXT("consumables"); break; // USE
		default: break;
		}
		if (bInclude)
		{
			TabDefs.Add(&Def);
		}
	}

	auto ItemSortBucket = [this, Items, bInSecretShop](const FKWItemDef& D) -> int32
	{
		if (ShopTab == 0)
		{
			if (UKWItemData::IsSecretItem(D)) { return bInSecretShop ? 0 : 90; }
			if (D.Shop == TEXT("consumables")) { return 80; }
			if (UKWItemData::IsCoreItem(D))
			{
				const int32 Slot = Items ? Items->FindSlot(D.Id) : INDEX_NONE;
				if (Slot != INDEX_NONE && Items->GetSlotLevel(Slot) < D.MaxUpgradeLevel) { return 5; }
				return D.Shop == TEXT("core") ? 10 : 12;
			}
			return 15 + FMath::Clamp(D.Tier, 1, 6) * 10;
		}
		if (ShopTab == 1)
		{
			// FOR YOU: Core gear you can upgrade first, then cheapest first within each tier
			const int32 Slot = Items ? Items->FindSlot(D.Id) : INDEX_NONE;
			if (Slot != INDEX_NONE && UKWItemData::IsCoreItem(D) && Items->GetSlotLevel(Slot) < D.MaxUpgradeLevel) { return 0; }
			return UKWItemData::IsCoreItem(D) ? 1 : 2 + FMath::Clamp(D.Tier, 0, 6);
		}
		if (ShopTab == 2)
		{
			const int32 Slot = Items ? Items->FindSlot(D.Id) : INDEX_NONE;
			if (Slot != INDEX_NONE && Items->GetSlotLevel(Slot) < D.MaxUpgradeLevel) { return 0; }
			if (Slot != INDEX_NONE) { return 2; }
			return D.Shop == TEXT("core") ? 1 : 3;
		}
		return FMath::Clamp(D.Tier, 0, 6);
	};
	TabDefs.StableSort([&](const FKWItemDef& A, const FKWItemDef& B)
	{
		const int32 BA = ItemSortBucket(A);
		const int32 BB = ItemSortBucket(B);
		if (BA != BB) { return BA < BB; }
		const bool bMatchA = (A.AttrFocus == HeroAttr);
		const bool bMatchB = (B.AttrFocus == HeroAttr);
		if (bMatchA != bMatchB) { return bMatchA; }
		if (A.AttrFocus != B.AttrFocus) { return (uint8)A.AttrFocus < (uint8)B.AttrFocus; }
		return A.Cost < B.Cost;
	});

	const bool bTwoCol = TabDefs.Num() > 4;
	const int32 MaxVisibleRows = 6;
	const int32 TotalGridRows = bTwoCol ? ((TabDefs.Num() + 1) / 2) : FMath::Max(2, TabDefs.Num());
	ShopMaxScrollRow = FMath::Max(0, TotalGridRows - MaxVisibleRows);
	ShopScrollRow = FMath::Clamp(ShopScrollRow, 0, ShopMaxScrollRow);
	const bool bShowScroll = ShopMaxScrollRow > 0;
	const int32 VisibleRows = FMath::Min(TotalGridRows, MaxVisibleRows);
	const float RowH = 59.f;
	const float CatalogH = VisibleRows * RowH;
	const float SellStripH = 110.f;
	const float W = 1040.f;
	const float Hh = FMath::Clamp(118.f + CatalogH + 14.f + SellStripH + 34.f, 440.f, 650.f);
	const float X = FMath::RoundToFloat(D.Size.X * 0.5f - W * 0.5f);
	const float Y = FMath::Clamp(FMath::RoundToFloat(D.Size.Y * 0.44f - Hh * 0.5f), 96.f, FMath::Max(96.f, D.Size.Y - Hh - 196.f));
	ShopPanelRect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + Hh));
	ShopScrollUpRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	ShopScrollDownRect = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);
	DrawPanel(D, X, Y, W, Hh, 18.f, TabCols[ShopTab]);

	// 11 Compact Tabs (ALL | CORE ★ | TANK | SUP | T1 | T2 | T3 | T4 | T5 | T6 | USE)
	ShopTabRects.Reset();
	float Tx = X + 20.f;
	const FSlateFontInfo TabF = Font(TEXT("Black"), 7.5f);
	for (int32 I = 0; I < 11; ++I)
	{
		const FString TabLabel = TabNames[I];
		const FVector2f Sz = D.Measure(TabLabel, TabF);
		const float TabW = FMath::Max(44.f, Sz.X + 18.f);
		const FBox2f R(FVector2f(Tx, Y + 56.f), FVector2f(Tx + TabW, Y + 83.f));
		ShopTabRects.Add(R);
		const bool bSel = I == ShopTab;
		const bool bCoreTab = (I == 2);
		D.L = BaseL;
		D.Chamfer(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 7.f, 0.f, 0.f, 0.f,
			bSel ? TabCols[I] : (R.IsInside(MouseRef) ? Hex(TEXT("22618A")) : (bCoreTab ? Hex(TEXT("2A1F08")) : Hex(TEXT("0A2438")))));
		if (bCoreTab && !bSel)
		{
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 7.f, 0.f, 0.f, 0.f, WithA(Gold, 0.85f), 1.2f);
		}
		D.L = BaseL + 2;
		const FLinearColor TabTxtCol = bSel ? (I == 7 ? White : Ink) : (bCoreTab ? Gold : Silver);
		D.TextV(TabLabel, R.GetCenter().X, R.GetCenter().Y, TabF, TabTxtCol, EAlign::Center);
		Tx = R.Max.X + 5.f;
	}
	// Secret Shop active badge on right side of tab bar when near Secret Shop
	if (bInSecretShop)
	{
		const FString SecBadge = TEXT("\u25C6 SECRET SHOP ACTIVE");
		const FSlateFontInfo SecF = Font(TEXT("Black"), 7.0f);
		const float SecW = D.Measure(SecBadge, SecF).X + 18.f;
		const float SecX = X + W - 20.f - SecW;
		D.L = BaseL + 1;
		D.Chamfer(SecX, Y + 58.f, SecW, 22.f, 5.f, 2.f, 5.f, 2.f, Hex(TEXT("2E1065"), 0.94f));
		D.ChamferStroke(SecX, Y + 58.f, SecW, 22.f, 5.f, 2.f, 5.f, 2.f, SecretNeon, 1.4f);
		D.L = BaseL + 2;
		D.TextV(SecBadge, SecX + SecW * 0.5f, Y + 69.f, SecF, Hex(TEXT("F0ABFC")), EAlign::Center);
	}

	ShopCloseRect = FBox2f(FVector2f(X + W - 46.f, Y + 14.f), FVector2f(X + W - 18.f, Y + 42.f));
	D.L = BaseL;
	D.Chamfer(ShopCloseRect.Min.X, ShopCloseRect.Min.Y, 28.f, 28.f, 6.f, 6.f, 6.f, 6.f, ShopCloseRect.IsInside(MouseRef) ? KWUI::Red : Hex(TEXT("0A2438")));
	D.Line(ShopCloseRect.GetCenter() + FVector2f(-6, -6), ShopCloseRect.GetCenter() + FVector2f(6, 6), White, 2.f);
	D.Line(ShopCloseRect.GetCenter() + FVector2f(6, -6), ShopCloseRect.GetCenter() + FVector2f(-6, 6), White, 2.f);
	D.Rect(X + 18.f, Y + 83.f, W - 36.f, 2.f, WithA(TabCols[ShopTab], 0.85f));

	D.L = BaseL + 2;
	D.Text(TEXT("PC WORTH STORE"), X + 24.f, Y + 16.f, Font(TEXT("Black"), 16.f), White);
	const bool bRange = Items && Items->IsInShopRange();
	const bool bDeadShop = H && H->IsDead();
	const TCHAR* RangeText = bInSecretShop
		? TEXT("SECRET SHOP CONNECTED  \u00B7  BLACK-MARKET PROTOTYPES UNLOCKED IN [ALL] TAB!")
		: (bDeadShop
			? TEXT("DEAD SHOPPING ACTIVE  \u00B7  BUY, UPGRADE CORE LV.1-5 & SELL WHILE RESPAWNING")
			: (bRange
				? TEXT("T1\u2013T6 CUSTOM RIGS & LV.1\u20135 UPGRADEABLE CORE GEAR  \u00B7  OWNED PARTS AUTO-DISCOUNT")
				: TEXT("OUT OF STORE RANGE  \u00B7  return to base PC Worth counter or jungle Secret Shop")));
	const FLinearColor RangeCol = bInSecretShop ? SecretNeon : (bDeadShop ? Cyan : (bRange ? Emerald : Hex(TEXT("FF8A8D"))));
	D.Text(RangeText, X + 224.f, Y + 24.f, Font(TEXT("Bold"), 7.6f), RangeCol);
	if (Items)
	{
		D.L = BaseL;
		DrawGoldCoin(D, FVector2f(X + W - 178.f, Y + 28.f), 9.f);
		D.L = BaseL + 2;
		D.TextV(FormatNum(Items->GetGold()), X + W - 164.f, Y + 28.f, Font(TEXT("Black"), 13.f), Gold);
	}

	// Active tab helper bar right beneath tabs
	{
		D.L = BaseL + 2;
		FString Tip;
		switch (ShopTab)
		{
		case 0:  Tip = FString::Printf(TEXT("FULL PC WORTH CATALOG (%d ITEMS)  \u00B7  T1\u2013T6 Auto-Forge Builds, Tank, Support, Core Lv.1-5 & Secret Prototypes"), TabDefs.Num()); break;
		case 1:  Tip = FString::Printf(TEXT("PICKED FOR YOUR HERO (%d)  \u00B7  %s gear and universal parts, no off-spec penalty  \u00B7  Core upgrades first"), TabDefs.Num(), *UKWHeroData::GetAttrFullName(HeroAttr)); break;
		case 2:  Tip = TEXT("CORE GEAR (UPGRADEABLE LV.1 \u2192 LV.5)  \u00B7  +35% per level  \u00B7  Effect parts: anti-heal, penetration, execute, shields"); break;
		case 3:  Tip = FString::Printf(TEXT("TANK FRONTLINE ARMORY (%d ITEMS)  \u00B7  Thornmail reflect + slow, cold auras, magic stacks, Fortress DR & armor auras"), TabDefs.Num()); break;
		case 4:  Tip = FString::Printf(TEXT("FIGHTER GEAR (%d)  \u00B7  Attack with health or armor, lifesteal and anti-heal for the front line"), TabDefs.Num()); break;
		case 5:  Tip = FString::Printf(TEXT("MAGE GEAR (%d)  \u00B7  Spell amp, mana, magic penetration and Overheat burns"), TabDefs.Num()); break;
		case 6:  Tip = FString::Printf(TEXT("MARKSMAN GEAR (%d)  \u00B7  Attack speed, crit and agility for ranged damage"), TabDefs.Num()); break;
		case 7:  Tip = FString::Printf(TEXT("ASSASSIN GEAR (%d)  \u00B7  Armor penetration, crit damage, charged hits and Blue Screen executes"), TabDefs.Num()); break;
		case 8:  Tip = FString::Printf(TEXT("SUPPORT SANCTUARY ARMORY (%d ITEMS)  \u00B7  Heal/Shield Power, Sanctuary Wave, rescue shields & cleanse (0%% Off-Spec Penalty)"), TabDefs.Num()); break;
		case 9:  Tip = FString::Printf(TEXT("PC BUILDS T1 \u2192 T6 (%d)  \u00B7  Each tier forges from the one before; owned parts auto-discount"), TabDefs.Num()); break;
		case 10: Tip = TEXT("PC WORTH SUPPLIES & CONSUMABLES  \u00B7  Healing Paste, Energy Drinks, Overclock Chips, Recall & Vision Wards"); break;
		default: break;
		}
		D.Text(Tip, X + 22.f, Y + 91.f, Font(TEXT("Bold"), 7.0f), WithA(TabCols[ShopTab], 0.96f));
	}

	// Catalog grid (scrollable when > 6 rows; full description, stats, recipe & Core upgrade preview in hover tooltip)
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
	const float GridTop = Y + 110.f;
	const float ColGap = 10.f;
	const float ScrollTrackW = bShowScroll ? 22.f : 0.f;
	const float InnerW = W - 36.f - ScrollTrackW;
	const float CellW = bTwoCol ? (InnerW - ColGap) * 0.5f : InnerW;
	const int32 StartIdx = bTwoCol ? (ShopScrollRow * 2) : ShopScrollRow;
	const int32 EndIdx = FMath::Min(TabDefs.Num(), StartIdx + (bTwoCol ? (MaxVisibleRows * 2) : MaxVisibleRows));
	for (int32 Idx = StartIdx; Idx < EndIdx; ++Idx)
	{
		const FKWItemDef& Def = *TabDefs[Idx];
		const int32 LocalIdx = Idx - StartIdx;
		const int32 Col = bTwoCol ? (LocalIdx % 2) : 0;
		const int32 Row = bTwoCol ? (LocalIdx / 2) : LocalIdx;
		const float Rx = X + 18.f + Col * (CellW + ColGap);
		const float Ry = GridTop + Row * RowH;
		const FBox2f R(FVector2f(Rx, Ry), FVector2f(Rx + CellW, Ry + RowH - 4.f));
		ShopRowRects.Add(R);
		ShopRowIds.Add(Def.Id);
		const bool bHover = R.IsInside(MouseRef);
		if (bHover)
		{
			ShopHover = ShopRowRects.Num() - 1;
			HoveredShopDef = &Def;
			HoveredShopRect = R;
		}

		const bool bSecret = UKWItemData::IsSecretItem(Def);
		const bool bCore = UKWItemData::IsCoreItem(Def);
		const int32 OwnedCoreSlot = (Items && bCore) ? Items->FindSlot(Def.Id) : INDEX_NONE;
		const int32 CoreLvl = (OwnedCoreSlot != INDEX_NONE) ? Items->GetSlotLevel(OwnedCoreSlot) : 0;
		const int32 CoreMaxLvl = FMath::Max(1, Def.MaxUpgradeLevel);
		const bool bOwnedCoreUpgrade = (OwnedCoreSlot != INDEX_NONE) && (CoreLvl < CoreMaxLvl);
		const bool bOwnedCoreMaxed = (OwnedCoreSlot != INDEX_NONE) && (CoreLvl >= CoreMaxLvl);

		const int32 Cost = bOwnedCoreUpgrade ? Items->GetUpgradeSlotCost(OwnedCoreSlot) : (Items ? Items->GetPurchaseCost(Def.Id) : Def.Cost);
		const bool bHasDiscount = !bOwnedCoreUpgrade && !bOwnedCoreMaxed && Def.IsFusion() && Cost < Def.Cost;
		const FText Block = bOwnedCoreUpgrade ? Items->GetUpgradeBlocker(OwnedCoreSlot)
			: (bOwnedCoreMaxed ? FText::GetEmpty() : (Items ? Items->GetBuyBlocker(Def.Id) : FText::GetEmpty()));
		const bool bCan = !bOwnedCoreMaxed && Items && Block.IsEmpty();
		const bool bAfford = bOwnedCoreMaxed || (Items && Items->GetGold() >= Cost);

		const FLinearColor TierAccentCol = bSecret ? SecretNeon
			: (bCore ? Gold
				: (Def.Tier >= 6 ? Hex(TEXT("FF2D55"))
					: (Def.Tier == 5 ? Hex(TEXT("00E5FF"))
						: (Def.Tier == 4 ? Hex(TEXT("FB923C"))
							: (Def.Tier == 3 ? Hex(TEXT("E879F9"))
								: (Def.Tier == 2 ? Gold
									: (Def.Tier == 1 ? Hex(TEXT("38BDF8")) : Emerald)))))));

		D.L = BaseL;
		const FLinearColor CardBg = bHover
			? (bSecret ? Hex(TEXT("3B1663"), 0.84f) : ((bOwnedCoreUpgrade || bOwnedCoreMaxed) ? Hex(TEXT("3D2B07"), 0.84f) : Hex(TEXT("22618A"), 0.58f)))
			: (bSecret ? Hex(TEXT("220F3A"), 0.78f)
				: (bOwnedCoreUpgrade ? Hex(TEXT("2B1E06"), 0.78f)
					: (bOwnedCoreMaxed ? Hex(TEXT("142C1F"), 0.76f)
						: (Def.Tier >= 6 ? Hex(TEXT("2E0D1B"), 0.74f)
							: (Def.Tier == 5 ? Hex(TEXT("092A3D"), 0.72f)
								: (Def.Tier == 4 ? Hex(TEXT("2E1A0B"), 0.70f)
									: (Def.Tier == 3 ? Hex(TEXT("1C1438"), 0.65f)
										: ((Row % 2) ? Hex(TEXT("0A2438"), 0.58f) : Hex(TEXT("0F3A58"), 0.36f)))))))));
		D.Rect(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, CardBg);
		if (bOwnedCoreUpgrade)
		{
			const float GoldPulse = 0.62f + 0.38f * FMath::Sin((float)Now() * 5.5f);
			D.Rect(R.Min.X, R.Min.Y, 3.5f, R.GetSize().Y, Gold);
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 2.f, 2.f, 2.f, 2.f,
				bHover ? White : WithA(Gold, bCan ? (0.65f + 0.35f * GoldPulse) : 0.45f), bHover ? 1.6f : 1.2f);
		}
		else if (bOwnedCoreMaxed)
		{
			D.Rect(R.Min.X, R.Min.Y, 3.5f, R.GetSize().Y, Emerald);
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 2.f, 2.f, 2.f, 2.f,
				WithA(Gold, bHover ? 0.95f : 0.65f), 1.1f);
		}
		else if (bSecret || Def.Tier >= 3)
		{
			D.Rect(R.Min.X, R.Min.Y, 3.5f, R.GetSize().Y, bHover ? White : TierAccentCol);
			if (bHover || bSecret || Def.Tier >= 5)
			{
				D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 2.f, 2.f, 2.f, 2.f,
					bHover ? Gold : WithA(TierAccentCol, 0.48f), bHover ? 1.4f : 1.f);
			}
		}
		else if (bHover)
		{
			D.Rect(R.Min.X, R.Min.Y, 3.f, R.GetSize().Y, Gold);
			D.ChamferStroke(R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y, 2.f, 2.f, 2.f, 2.f, WithA(Gold, 0.78f), 1.1f);
		}

		// Item Icon + Classification / Core Lv micro-badge
		const float IconS = RowH - 12.f;
		const float Ix = R.Min.X + 7.f, Iy = R.Min.Y + 4.f;
		D.ChamferGradV(Ix, Iy, IconS, IconS, 6.f, 2.f, 6.f, 2.f, Lerp(Def.Color, Navy, 0.3f), Hex(TEXT("061420")));
		if (const FSlateBrush* IconB = GetItemIcon(Def.Id))
		{
			D.L = BaseL + 1;
			D.TexChamfer(*IconB, Ix + 1.f, Iy + 1.f, IconS - 2.f, IconS - 2.f, 5.f, FBox2f(FVector2f(0.f, 0.f), FVector2f(1.f, 1.f)), FLinearColor::White);
		}
		D.L = BaseL + 2;
		D.ChamferStroke(Ix, Iy, IconS, IconS, 6.f, 2.f, 6.f, 2.f, bHover ? Gold : (bCore ? Gold : WithA(Def.Color, 0.92f)), (bCore || Def.Tier >= 3) ? 1.7f : 1.3f);
		if (OwnedCoreSlot != INDEX_NONE)
		{
			D.Chamfer(Ix, Iy, 26.f, 12.f, 3.f, 0.f, 3.f, 0.f, Gold);
			D.L = BaseL + 3;
			D.TextV(FString::Printf(TEXT("LV %d"), CoreLvl), Ix + 13.f, Iy + 6.f, Font(TEXT("Black"), 5.6f), Ink, EAlign::Center);
			D.L = BaseL + 2;
		}
		else if (Def.AttrFocus != EKWHeroAttr::None)
		{
			const FLinearColor AC = UKWHeroData::GetAttrColor(Def.AttrFocus);
			D.Chamfer(Ix, Iy, 24.f, 12.f, 3.f, 0.f, 3.f, 0.f, AC);
			D.L = BaseL + 3;
			D.TextV(UKWHeroData::GetAttrShort(Def.AttrFocus), Ix + 12.f, Iy + 6.f, Font(TEXT("Black"), 5.8f), Ink, EAlign::Center);
			D.L = BaseL + 2;
		}

		// Right-side Cost & BUY / BUILD / UPGRADE LV X->Y / ★ LV 5 MAX pill
		const float CardH = R.GetSize().Y;
		const FSlateFontInfo CostF = Font(TEXT("Black"), 8.8f);
		const FString CostStr = bOwnedCoreMaxed ? TEXT("MAXED") : FormatNum((float)Cost);
		const float CostW = D.Measure(CostStr, CostF).X;
		if (!bOwnedCoreMaxed)
		{
			DrawGoldCoin(D, FVector2f(R.Max.X - 10.f - CostW - 9.f, R.Min.Y + 12.f), 5.0f);
		}

		FString PillText;
		FLinearColor PillCol = Emerald;
		float PillW = 78.f;
		const float PillH = 19.f;
		const bool bSecretBlk = !bCan && Block.ToString().Contains(TEXT("Secret"));
		if (bOwnedCoreMaxed)
		{
			PillText = FString::Printf(TEXT("\u2605 LV %d MAX"), CoreMaxLvl);
			PillCol = Gold;
			PillW = 86.f;
		}
		else if (bOwnedCoreUpgrade)
		{
			PillText = FString::Printf(TEXT("UPGRADE LV %d\u2192%d \u00B7 %sg"), CoreLvl, CoreLvl + 1, *FormatNum((float)Cost));
			PillCol = bCan ? Gold : Hex(TEXT("B45309"));
			PillW = FMath::Max(136.f, D.Measure(PillText, Font(TEXT("Black"), 6.1f)).X + 14.f);
		}
		else if (bCan)
		{
			PillText = bHasDiscount ? TEXT("UPGRADE") : (Def.IsFusion() ? TEXT("BUILD") : TEXT("BUY"));
			PillCol = bHasDiscount ? Cyan : (Def.IsFusion() ? TierAccentCol : Emerald);
		}
		else if (!Block.IsEmpty())
		{
			PillText = bSecretBlk ? TEXT("SECRET SHOP")
				: Block.ToString().Contains(TEXT("range")) ? TEXT("BASE ONLY")
				: Block.ToString().Contains(TEXT("gold")) ? TEXT("NEED GOLD")
				: Block.ToString().Contains(TEXT("full")) ? TEXT("BAG FULL") : TEXT("LOCKED");
			PillCol = bSecretBlk ? Hex(TEXT("A855F7")) : Hex(TEXT("2C4A63"));
		}

		const float PillX = R.Max.X - PillW - 8.f;
		const float PillY = R.Min.Y + CardH - PillH - 5.f;
		if (bOwnedCoreMaxed)
		{
			D.L = BaseL + 1;
			D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, WithA(Gold, 0.28f));
			D.L = BaseL + 2;
			D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, Gold, 1.3f);
		}
		else if (bOwnedCoreUpgrade)
		{
			const float UpgPulse = 0.65f + 0.35f * FMath::Sin((float)Now() * 6.f);
			D.L = BaseL + 1;
			D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f,
				bCan ? (bHover ? Gold : WithA(Gold, 0.34f + 0.14f * UpgPulse)) : Hex(TEXT("1C1405"), 0.88f));
			D.L = BaseL + 2;
			D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f,
				bCan ? Lerp(Gold, White, bHover ? 0.6f : 0.25f * UpgPulse) : Hex(TEXT("92400E"), 0.8f), bCan ? 1.5f : 1.f);
		}
		else if (bCan)
		{
			D.L = BaseL + 1;
			D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, bHover ? PillCol : WithA(PillCol, 0.24f));
			D.L = BaseL + 2;
			D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, PillCol, bHover ? 1.4f : 1.1f);
		}
		else if (!Block.IsEmpty())
		{
			D.L = BaseL + 1;
			D.Chamfer(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, bSecretBlk ? Hex(TEXT("2E1065"), 0.85f) : Hex(TEXT("0A1D2B"), 0.85f));
			D.L = BaseL + 2;
			D.ChamferStroke(PillX, PillY, PillW, PillH, 4.f, 2.f, 4.f, 2.f, bSecretBlk ? Hex(TEXT("A855F7"), 0.72f) : Hex(TEXT("2C4A63"), 0.65f), 0.9f);
		}

		// Middle text area (Item Name + Tier/Core badge, live stats line, recipe / Core upgrade meta line)
		const float TextX = R.Min.X + IconS + 14.f;
		const float TopRightReserve = CostW + 28.f;
		const float TitleAreaW = FMath::Max(110.f, (R.Max.X - TopRightReserve - 8.f) - TextX);
		const float LowerAreaW = FMath::Max(110.f, (PillX - 8.f) - TextX);
		const FSlateFontInfo NameF = Font(TEXT("Black"), bTwoCol ? 8.5f : 9.8f);
		const FSlateFontInfo BadgeF = Font(TEXT("Black"), 5.7f);
		const FString TierBadgeTxt = bSecret ? TEXT("SECRET")
			: (bCore ? (OwnedCoreSlot != INDEX_NONE ? FString::Printf(TEXT("CORE %d/%d"), CoreLvl, CoreMaxLvl) : TEXT("CORE 1-5"))
				: UKWItemData::GetTierLabel(Def));
		const float BadgeW = D.Measure(TierBadgeTxt, BadgeF).X + 10.f;
		const FString DisplayNameStr = FitShopLine(Def.DisplayName.ToString(), NameF, FMath::Max(55.f, TitleAreaW - BadgeW - 11.f));
		const float NameW = D.Measure(DisplayNameStr, NameF).X;
		const float BadgeX = TextX + NameW + 9.f;
		const float BadgeY = R.Min.Y + 4.f;
		D.L = BaseL + 1;
		D.Chamfer(BadgeX, BadgeY, BadgeW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(TierAccentCol, 0.24f));
		D.L = BaseL + 2;
		D.ChamferStroke(BadgeX, BadgeY, BadgeW, 13.f, 3.f, 1.f, 3.f, 1.f, WithA(TierAccentCol, 0.85f), 0.9f);

		D.L = BaseL + 3;
		if (!GetItemIcon(Def.Id))
		{
			D.TextV(Def.Symbol, Ix + IconS * 0.5f, Iy + IconS * 0.5f, Font(TEXT("Black"), 8.5f, 1.f), White, EAlign::Center);
		}
		const FLinearColor TitleCol = bSecret ? Hex(TEXT("F0ABFC"))
			: (bCore ? Hex(TEXT("FFE27A"))
				: (Def.Tier >= 6 ? Hex(TEXT("FF9EB5"))
					: (Def.Tier == 5 ? Hex(TEXT("7EF4FF"))
						: (Def.Tier == 4 ? Hex(TEXT("FDBA74"))
							: (Def.Tier == 3 ? Hex(TEXT("F0ABFC"))
								: (Def.Tier == 2 ? Hex(TEXT("FFE27A")) : White))))));
		D.Text(DisplayNameStr, TextX, R.Min.Y + 3.f, NameF, TitleCol);
		D.TextV(TierBadgeTxt, BadgeX + BadgeW * 0.5f, BadgeY + 6.5f, BadgeF, TierAccentCol, EAlign::Center);

		// Compact line 2: live level-scaled stats or active ability tag
		const int32 StatPreviewLvl = FMath::Max(1, CoreLvl);
		const FString Stats = KWItemStatLine(Def.GetStatsAtLevel(StatPreviewLvl));
		const float ScoreSpd = Def.GetScoreSpeedBonusAtLevel(StatPreviewLvl);
		FString SubLine;
		if (!Stats.IsEmpty())
		{
			SubLine = Stats;
			if (ScoreSpd > 0.001f)
			{
				SubLine += FString::Printf(TEXT("  +%d%% SCORE"), FMath::RoundToInt(ScoreSpd * 100.f));
			}
			if (!Def.ActiveId.IsNone())
			{
				SubLine += FString::Printf(TEXT("  \u00B7  Active (%.0fs)"), Def.GetActiveCooldownAtLevel(StatPreviewLvl));
			}
		}
		else if (Def.ActiveId == TEXT("blink"))
		{
			SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Blink Teleport (%.1fs CD)"), Def.GetActiveCooldownAtLevel(StatPreviewLvl));
		}
		else if (Def.ActiveId == TEXT("heal_potion")) { SubLine = TEXT("ACTIVE  \u00B7  Health Restoration"); }
		else if (Def.ActiveId == TEXT("mana_drink")) { SubLine = TEXT("ACTIVE  \u00B7  Mana Restoration"); }
		else if (Def.ActiveId == TEXT("overclock")) { SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Overclock Boost (%.0fs CD)"), Def.ActiveCooldown); }
		else if (Def.ActiveId == TEXT("town_portal")) { SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Base Teleport (%.0fs CD)"), Def.ActiveCooldown); }
		else if (Def.ActiveId == TEXT("place_ward")) { SubLine = TEXT("ACTIVE  \u00B7  Deploy Vision Ward"); }
		else if (Def.ActiveId == TEXT("team_barrier")) { SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Sanctuary Team Heal+Shield (%.0fs CD)"), Def.GetActiveCooldownAtLevel(StatPreviewLvl)); }
		else if (Def.ActiveId == TEXT("cleanse_haste")) { SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Rescue Cleanse+Team Haste (%.0fs CD)"), Def.GetActiveCooldownAtLevel(StatPreviewLvl)); }
		else if (Def.ActiveId == TEXT("fortress_stance")) { SubLine = FString::Printf(TEXT("ACTIVE  \u00B7  Fortress Unstoppable -35%% DMG (%.0fs CD)"), Def.GetActiveCooldownAtLevel(StatPreviewLvl)); }
		else if (Def.Charges > 0) { SubLine = FString::Printf(TEXT("SUPPLY  \u00B7  %d %s"), Def.Charges, Def.Charges == 1 ? TEXT("Charge") : TEXT("Charges")); }
		else { SubLine = TEXT("Hover for full item specs"); }
		const FSlateFontInfo SubF = Font(TEXT("Medium"), bTwoCol ? 6.5f : 7.4f);
		D.Text(FitShopLine(SubLine, SubF, LowerAreaW), TextX, R.Min.Y + 20.f, SubF, Hex(TEXT("9AD7FF")));

		// Compact line 3: Core Lv progression / recipe progress / secret shop tag
		const FSlateFontInfo MetaF = Font(TEXT("Bold"), 6.1f);
		if (bOwnedCoreMaxed)
		{
			D.Text(FitShopLine(TEXT("CORE MAXED (LV 5/5)  \u00B7  Full upgrade power active"), MetaF, LowerAreaW), TextX, R.Min.Y + 36.f, MetaF, Emerald);
		}
		else if (bOwnedCoreUpgrade)
		{
			const FString CoreLine = FString::Printf(TEXT("OWNED LV %d/%d  \u00B7  Click to upgrade (+35%% stats)"), CoreLvl, CoreMaxLvl);
			D.Text(FitShopLine(CoreLine, MetaF, LowerAreaW), TextX, R.Min.Y + 36.f, MetaF, Gold);
		}
		else if (bCore)
		{
			D.Text(FitShopLine(TEXT("UPGRADEABLE CORE  \u00B7  Lv.1 \u2192 Lv.5 in-slot upgrades!"), MetaF, LowerAreaW), TextX, R.Min.Y + 36.f, MetaF, Hex(TEXT("FDE68A")));
		}
		else if (bSecret)
		{
			const FString SecretLine = bInSecretShop
				? TEXT("BLACK-MARKET SECRET  \u00B7  Unlocked right now!")
				: TEXT("SECRET SHOP ONLY  \u00B7  Jungle Alcove");
			D.Text(FitShopLine(SecretLine, MetaF, LowerAreaW), TextX, R.Min.Y + 36.f, MetaF, bInSecretShop ? SecretNeon : Hex(TEXT("C084FC")));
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
			const FString RecipePrefix = FString::Printf(TEXT("%s RECIPE"), *UKWItemData::GetTierLabel(Def));
			const FString RecipeTag = (OwnedParts > 0 && bHasDiscount)
				? FString::Printf(TEXT("%s  \u00B7  %d/%d owned (-%sg)"), *RecipePrefix, OwnedParts, Def.Components.Num(), *FormatNum((float)(Def.Cost - Cost)))
				: FString::Printf(TEXT("%s  \u00B7  %d parts + %sg"), *RecipePrefix, Def.Components.Num(), *FormatNum((float)Def.RecipeFee));
			D.Text(FitShopLine(RecipeTag, MetaF, LowerAreaW), TextX, R.Min.Y + 36.f, MetaF, bHasDiscount ? Emerald : Hex(TEXT("8FB3CC")));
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
					? FString::Printf(TEXT("Upgrades \u2192 %s"), *UsedIn[0])
					: FString::Printf(TEXT("Upgrades \u2192 %s (+%d)"), *UsedIn[0], UsedIn.Num() - 1);
				D.Text(FitShopLine(Hint, MetaF, LowerAreaW), TextX, R.Min.Y + 36.f, MetaF, Hex(TEXT("7CA3BD")));
			}
		}
		else if (Def.Charges > 0)
		{
			const FString ChargeTag = FString::Printf(TEXT("CONSUMABLE  \u00B7  %d %s"), Def.Charges, Def.Charges == 1 ? TEXT("charge") : TEXT("charges"));
			D.Text(FitShopLine(ChargeTag, MetaF, LowerAreaW), TextX, R.Min.Y + 36.f, MetaF, Hex(TEXT("7CF0C5")));
		}

		// Right-side cost & pill text
		D.TextV(CostStr, R.Max.X - 10.f, R.Min.Y + 12.f, CostF, bOwnedCoreMaxed ? Gold : (bAfford ? (bHasDiscount ? Cyan : Gold) : Hex(TEXT("FF6B78"))), EAlign::Right);
		if (!PillText.IsEmpty())
		{
			const FSlateFontInfo PillF = Font(TEXT("Black"), bOwnedCoreUpgrade ? 6.1f : (bCan ? 6.8f : 6.2f));
			const FLinearColor PillTxtC = bOwnedCoreMaxed ? Gold
				: (bOwnedCoreUpgrade ? (bCan ? (bHover ? Ink : Hex(TEXT("FFF3B0"))) : Hex(TEXT("F59E0B")))
					: (bCan ? (bHover ? Ink : White) : (bSecretBlk ? Hex(TEXT("D8B4FE")) : Hex(TEXT("FF8A8D")))));
			D.TextV(PillText, PillX + PillW * 0.5f, PillY + PillH * 0.5f, PillF, PillTxtC, EAlign::Center);
		}
	}

	// Scrollbar & clickable Up/Down buttons when current tab has > 6 rows (e.g. ALL, T1)
	if (bShowScroll)
	{
		const float Sx = X + W - 18.f - 16.f;
		const float Sy = GridTop;
		const float Sh = CatalogH - 4.f;
		const float BtnH = 18.f;
		ShopScrollUpRect = FBox2f(FVector2f(Sx, Sy), FVector2f(Sx + 16.f, Sy + BtnH));
		ShopScrollDownRect = FBox2f(FVector2f(Sx, Sy + Sh - BtnH), FVector2f(Sx + 16.f, Sy + Sh));
		const bool bUpHov = ShopScrollUpRect.IsInside(MouseRef);
		const bool bDnHov = ShopScrollDownRect.IsInside(MouseRef);
		D.L = BaseL + 1;
		D.Rect(Sx + 4.f, Sy + BtnH + 2.f, 8.f, FMath::Max(12.f, Sh - BtnH * 2.f - 4.f), Hex(TEXT("061420"), 0.85f));
		const float TrackH = FMath::Max(16.f, Sh - BtnH * 2.f - 6.f);
		const float ThumbH = FMath::Max(22.f, TrackH * ((float)MaxVisibleRows / (float)FMath::Max(1, TotalGridRows)));
		const float ThumbFrac = ShopMaxScrollRow > 0 ? ((float)ShopScrollRow / (float)ShopMaxScrollRow) : 0.f;
		const float ThumbY = Sy + BtnH + 3.f + ThumbFrac * (TrackH - ThumbH);
		D.Chamfer(Sx + 3.f, ThumbY, 10.f, ThumbH, 3.f, 3.f, 3.f, 3.f, WithA(TabCols[ShopTab], 0.82f));
		D.Chamfer(ShopScrollUpRect.Min.X, ShopScrollUpRect.Min.Y, 16.f, BtnH, 3.f, 3.f, 3.f, 3.f, bUpHov ? TabCols[ShopTab] : Hex(TEXT("0E2A40")));
		D.Chamfer(ShopScrollDownRect.Min.X, ShopScrollDownRect.Min.Y, 16.f, BtnH, 3.f, 3.f, 3.f, 3.f, bDnHov ? TabCols[ShopTab] : Hex(TEXT("0E2A40")));
		D.L = BaseL + 2;
		D.TextV(TEXT("\u25B2"), ShopScrollUpRect.GetCenter().X, ShopScrollUpRect.GetCenter().Y, Font(TEXT("Black"), 6.5f), bUpHov ? Ink : Light, EAlign::Center);
		D.TextV(TEXT("\u25BC"), ShopScrollDownRect.GetCenter().X, ShopScrollDownRect.GetCenter().Y, Font(TEXT("Black"), 6.5f), bDnHov ? Ink : Light, EAlign::Center);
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
	const float RigStripW = W - 36.f;
	const float SlotW = (RigStripW - SlotGap * 5.f) / 6.f;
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
			const int32 RigSlotLvl = Items ? Items->GetSlotLevel(I) : 0;
			const int32 RigSlotMax = Items ? Items->GetSlotMaxLevel(I) : 1;
			D.ChamferStroke(Ix, Iy, Is, Is, 5.f, 2.f, 5.f, 2.f, RigSlotMax > 1 ? Gold : WithA(Def->Color, 0.9f), RigSlotMax > 1 ? 1.4f : 1.1f);
			if (RigSlotLvl > 0 && RigSlotMax > 1)
			{
				D.Chamfer(Ix + Is - 20.f, Iy, 20.f, 10.f, 2.f, 0.f, 2.f, 0.f, Gold);
				const float PipG = 1.5f;
				const float PipW = (Is - 4.f - PipG * (RigSlotMax - 1)) / (float)RigSlotMax;
				for (int32 P = 0; P < RigSlotMax; ++P)
				{
					D.Rect(Ix + 2.f + P * (PipW + PipG), Iy + Is + 2.5f, PipW, 3.f, P < RigSlotLvl ? Gold : Hex(TEXT("1E293B")));
				}
			}
			// Sell pill button inside right half of card
			const float PillX = Ix + Is + 6.f, PillW = SlotW - (Is + 19.f);
			D.Chamfer(PillX, SlotY + 38.f, PillW, 21.f, 4.f, 2.f, 4.f, 2.f,
				bRange ? (bHov ? KWUI::Red : Hex(TEXT("7A1822"), 0.92f)) : Hex(TEXT("1A2A36"), 0.8f));
			D.L = BaseL + 2;
			if (!GetItemIcon(Def->Id))
			{
				D.TextV(Def->Symbol, Ix + Is * 0.5f, Iy + Is * 0.5f, Font(TEXT("Black"), 8.f), White, EAlign::Center);
			}
			if (RigSlotLvl > 0 && RigSlotMax > 1)
			{
				D.TextV(FString::Printf(TEXT("L%d"), RigSlotLvl), Ix + Is - 10.f, Iy + 5.f, Font(TEXT("Black"), 5.5f), Ink, EAlign::Center);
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
		const FString ScoreLine = GS->IsUniteMode()
			? FString::Printf(TEXT("%s   \u00B7   RED %d PTS  :  %d PTS BLUE   \u00B7   %s"), *Reason.ToUpper(), GS->GetUniteScore(KWTeam::Red), GS->GetUniteScore(KWTeam::Blue), *FormatClock(GS->GetMatchTime()))
			: FString::Printf(TEXT("%s   \u00B7   RED %d  :  %d BLUE   \u00B7   %s"), *Reason.ToUpper(), GS->GetTeamScore(KWTeam::Red), GS->GetTeamScore(KWTeam::Blue), *FormatClock(GS->GetMatchTime()));
		D.Text(ScoreLine, Cx, 240.f, Font(TEXT("Bold"), 11.f), WithA(Light, A), EAlign::Center);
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
	{
		FString MvpName = Mvp->GetDisplayName().ToString().ToUpper();
		const float MaxMvpW = CardW - 28.f;
		float MvpSz = 17.f;
		FSlateFontInfo MvpF = Font(TEXT("Black"), MvpSz);
		while (MvpSz > 10.5f && D.Measure(MvpName, MvpF).X > MaxMvpW)
		{
			MvpSz = FMath::Max(10.5f, MvpSz - 1.2f);
			MvpF = Font(TEXT("Black"), MvpSz);
		}
		D.Text(MvpName, CardX + CardW * 0.5f, CardY + 210.f, MvpF, White, EAlign::Center);
	}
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
		{
			FString AwardName = Awards[I].H->GetDisplayName().ToString();
			const float MaxAwardW = 148.f;
			float AwSz = 9.f;
			FSlateFontInfo AwF = Font(TEXT("Bold"), AwSz);
			while (AwSz > 6.6f && D.Measure(AwardName, AwF).X > MaxAwardW)
			{
				AwSz = FMath::Max(6.6f, AwSz - 0.6f);
				AwF = Font(TEXT("Bold"), AwSz);
			}
			while (AwardName.Len() > 7 && D.Measure(AwardName, AwF).X > MaxAwardW)
			{
				AwardName = AwardName.Left(AwardName.Len() - 3) + TEXT("..");
			}
			D.Text(AwardName, AX + 66.f, AY + 24.f, AwF, White);
		}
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
		{
			FString RowName = H->GetDisplayName().ToString();
			const float MaxRowW = FMath::Max(120.f, C2 - C1 - 12.f);
			float RowSz = 9.f;
			FSlateFontInfo RowF = RF;
			while (RowSz > 6.8f && D.Measure(RowName, RowF).X > MaxRowW)
			{
				RowSz = FMath::Max(6.8f, RowSz - 0.6f);
				RowF = Font(TEXT("Bold"), RowSz);
			}
			while (RowName.Len() > 8 && D.Measure(RowName, RowF).X > MaxRowW)
			{
				RowName = RowName.Left(RowName.Len() - 3) + TEXT("..");
			}
			D.TextV(RowName, C1, Mid, RowF, H == GetViewHero() ? Gold : White);
		}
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
