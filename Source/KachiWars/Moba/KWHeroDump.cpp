// Kachi Wars - dev-only export of the hero roster for the website lobby (Tools/LobbyWeb/gen_heroes.mjs).
// `kw.DumpHeroes` writes Saved/heroes.json with the values the game uses.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "KachiWars.h"
#include "KWHeroData.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace KWHeroDump
{
	FString Str(const FString& In) { return TEXT("\"") + In.ReplaceCharWithEscapedChar() + TEXT("\""); }
	FString Hex(const FLinearColor& C) { const FColor S = C.ToFColor(true); return FString::Printf(TEXT("\"#%02x%02x%02x\""), S.R, S.G, S.B); }

	FAutoConsoleCommand Cmd(TEXT("kw.DumpHeroes"), TEXT("Writes the hero roster to Saved/heroes.json."), FConsoleCommandDelegate::CreateLambda([]()
	{
		TArray<FString> Heroes;
		for (const FKWHeroClassDef& D : UKWHeroData::GetClasses())
		{
			TArray<FString> Skills;
			for (const FKWSkillDef& S : UKWHeroData::GetClassSkills(D.Id))
			{
				Skills.Add(FString::Printf(TEXT("{\"slot\":%s,\"id\":%s,\"name\":%s,\"description\":%s,\"damageType\":%s,\"element\":%s,\"mana\":%g,\"cooldown\":%g,\"range\":%g,\"radius\":%g,\"baseDamage\":%g,\"perRank\":%g,\"stun\":%g,\"slow\":%g,\"dash\":%g,\"heal\":%g,\"shield\":%g,\"color\":%s}"),
					*Str(StaticEnum<EKWSkillSlot>()->GetNameStringByValue((int64)S.Slot)), *Str(S.Id.ToString()), *Str(S.DisplayName.ToString()), *Str(S.Description.ToString()),
					*Str(StaticEnum<EKWDamageType>()->GetNameStringByValue((int64)S.DamageType)), *Str(S.Element.ToString()), S.Mana, S.Cooldown, S.Range, S.Radius, S.BaseDamage, S.DamagePerRank,
					S.Stun, S.SlowPct, S.DashDist, S.HealAmount, S.ShieldAmount, *Hex(S.VfxColor)));
			}
			Heroes.Add(FString::Printf(TEXT("{\"id\":%s,\"name\":%s,\"role\":%s,\"attr\":%s,\"color\":%s,\"range\":%g,\"hp\":%g,\"mp\":%g,\"atk\":%g,\"armor\":%g,\"move\":%g,\"cd\":%g,\"crit\":%g,\"str\":%g,\"agi\":%g,\"int\":%g,\"strGain\":%g,\"agiGain\":%g,\"intGain\":%g,\"support\":%s,\"passiveName\":%s,\"passiveText\":%s,\"skills\":[%s]}"),
				*Str(D.Id.ToString()), *Str(D.DisplayName.ToString()), *Str(D.Role.ToString()), *Str(D.PrimaryAttribute.ToString()), *Hex(D.Color), D.AttackRange, D.BaseHP, D.BaseMP, D.BaseATK,
				D.BaseArmor, D.MoveSpeed, D.AttackCD, D.Crit, D.Str, D.Agi, D.Int, D.StrGain, D.AgiGain, D.IntGain, D.bSupport ? TEXT("true") : TEXT("false"),
				*Str(D.PassiveName.ToString()), *Str(D.PassiveText.ToString()), *FString::Join(Skills, TEXT(","))));
		}
		const FString Path = FPaths::ProjectSavedDir() / TEXT("heroes.json");
		const bool bOk = FFileHelper::SaveStringToFile(TEXT("[") + FString::Join(Heroes, TEXT(",\n")) + TEXT("]"), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		UE_LOG(LogKachiWars, Display, TEXT("KWHeroDump: %d heroes, %s"), Heroes.Num(), bOk ? TEXT("saved") : TEXT("SAVE FAILED"));
	}));
}

#endif
