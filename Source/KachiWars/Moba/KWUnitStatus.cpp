// Kachi Wars - timed effects on a unit: slow, damage over time (burn / bleed / poison), mark, resist shred.
// Set on the server only; AKWUnitBase::Status is replicated for the HUD.
#include "KWUnitBase.h"
#include "KachiWars.h"
#include "KWAttributeSet.h"
#include "KWCombat.h"
#include "KWEventsSubsystem.h"
#include "KWHeroCharacter.h"
#include "KWGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"

namespace
{
	constexpr float DotTickSeconds = 0.5f;

	/** Buildings and pillars cannot be slowed, marked or set on fire. */
	bool CanCarryStatus(const AKWUnitBase& U)
	{
		return U.GetKind() == EKWUnitKind::Hero || U.GetKind() == EKWUnitKind::Minion || U.GetKind() == EKWUnitKind::Neutral;
	}

	FLinearColor DotColor(EKWDotKind Kind)
	{
		return KWColors::Hex(Kind == EKWDotKind::Burn ? TEXT("FB923C") : Kind == EKWDotKind::Bleed ? TEXT("EF4444") : Kind == EKWDotKind::Overheat ? TEXT("F97316") : TEXT("A3E635"));
	}
}

float AKWUnitBase::GetStatusTime() const
{
	const UWorld* W = GetWorld();
	const AGameStateBase* GS = W ? W->GetGameState() : nullptr;
	return GS ? (float)GS->GetServerWorldTimeSeconds() : (W ? (float)W->GetTimeSeconds() : 0.f);
}

void AKWUnitBase::ApplySlow(float Pct, float Seconds)
{
	if (!HasAuthority() || !IsTargetable() || !CanCarryStatus(*this) || Pct <= 0.f || Seconds <= 0.f
		|| AbilitySystem->HasMatchingGameplayTag(KWTags::Buff_Unstoppable))
	{
		return;
	}
	Pct = FMath::Min(0.8f, Pct * (GetKnockbackScale() < 0.5f ? 0.5f : 1.f));
	const float Now = GetStatusTime();
	const float End = Now + UKWCombat::CcDuration(Seconds, Attributes->GetTenacity());
	const float Active = GetSlowPct();
	if (Active > Pct + 0.001f)
	{
		return; // a stronger slow is running
	}
	Status.SlowEnd = Active >= Pct - 0.001f ? FMath::Max(Status.SlowEnd, End) : End;
	if (Status.SlowPct != Pct)
	{
		Status.SlowPct = Pct;
		OnSlowChanged();
	}
	ForceNetUpdate();
}

void AKWUnitBase::OnSlowChanged()
{
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = Attributes->GetMoveSpeed() * GetSlowMultiplier();
	}
}

void AKWUnitBase::ApplyDamageOverTime(EKWDotKind DotKind, float TotalDamage, float Seconds, AKWUnitBase* Source, EKWSkillSlot Slot)
{
	if (!HasAuthority() || !IsTargetable() || !CanCarryStatus(*this) || DotKind == EKWDotKind::None || TotalDamage <= 0.f || Seconds <= 0.f)
	{
		return;
	}
	const float Now = GetStatusTime();
	const int32 Ticks = FMath::Max(1, FMath::RoundToInt(Seconds / DotTickSeconds));
	const float PerTick = TotalDamage / Ticks;
	FDotEffect* Dot = Dots.FindByPredicate([&](const FDotEffect& D) { return D.Kind == DotKind && D.Source == Source; });
	if (!Dot)
	{
		Dot = &Dots.AddDefaulted_GetRef();
		Dot->Kind = DotKind;
		Dot->Source = Source;
		Dot->NextTick = Now + DotTickSeconds;
	}
	Dot->Slot = Slot;
	Dot->PerTick = FMath::Max(Dot->PerTick, PerTick);
	Dot->TicksLeft = FMath::Max(Dot->TicksLeft, Ticks);
	float& End = DotKind == EKWDotKind::Burn ? Status.BurnEnd : DotKind == EKWDotKind::Bleed ? Status.BleedEnd
		: DotKind == EKWDotKind::Overheat ? Status.OverheatEnd : Status.PoisonEnd;
	End = FMath::Max(End, Now + Seconds);
	ForceNetUpdate();
}

void AKWUnitBase::ApplyMark(int32 Hits, float Pct, float Seconds)
{
	if (!HasAuthority() || !IsTargetable() || !CanCarryStatus(*this) || Hits <= 0 || Pct <= 0.f || Seconds <= 0.f)
	{
		return;
	}
	const bool bActive = GetMarkHits() > 0;
	Status.MarkPct = bActive ? FMath::Max(Status.MarkPct, Pct) : Pct;
	Status.MarkHits = (uint8)FMath::Max(bActive ? (int32)Status.MarkHits : 0, Hits);
	Status.MarkEnd = GetStatusTime() + Seconds;
	ForceNetUpdate();
}

float AKWUnitBase::ConsumeMark()
{
	if (GetMarkHits() <= 0)
	{
		return 1.f;
	}
	const float Mult = 1.f + Status.MarkPct;
	--Status.MarkHits;
	return Mult;
}

void AKWUnitBase::ApplyResistShred(float Add, float Max, float Seconds)
{
	if (!HasAuthority() || !IsTargetable() || !CanCarryStatus(*this) || Add <= 0.f || Seconds <= 0.f)
	{
		return;
	}
	const float Active = GetResistShred();
	Status.ResistShred = FMath::Max(Active, FMath::Min(Max, Active + Add));
	Status.ResistShredEnd = FMath::Max(Status.ResistShredEnd, GetStatusTime() + Seconds);
	ForceNetUpdate();
}

void AKWUnitBase::ApplyArmorShred(float Amount, float Seconds)
{
	if (!HasAuthority() || !IsTargetable() || !CanCarryStatus(*this) || Amount <= 0.f || Seconds <= 0.f)
	{
		return;
	}
	const bool bWasOn = GetArmorShred() > 0.f;
	Status.ArmorShred = FMath::Max(GetArmorShred(), Amount);
	Status.ArmorShredEnd = GetStatusTime() + Seconds;
	if (!bWasOn)
	{
		ForceNetUpdate();
	}
}

void AKWUnitBase::ApplyThrottle(float Pct, float Seconds)
{
	if (!HasAuthority() || !IsTargetable() || !CanCarryStatus(*this) || Pct <= 0.f || Seconds <= 0.f)
	{
		return;
	}
	const float Now = GetStatusTime();
	const float Active = GetThrottlePct();
	if (Active > Pct + 0.001f)
	{
		return; // a stronger throttle is running
	}
	const bool bNew = Active <= 0.f;
	Status.ThrottlePct = Pct;
	Status.ThrottleEnd = Active >= Pct - 0.001f ? FMath::Max(Status.ThrottleEnd, Now + Seconds) : Now + Seconds;
	if (bNew)
	{
		ForceNetUpdate();
	}
}

void AKWUnitBase::ApplyAttackSlow(float Pct, float Seconds)
{
	if (!HasAuthority() || !IsTargetable() || !CanCarryStatus(*this) || Pct <= 0.f || Seconds <= 0.f)
	{
		return;
	}
	const float Now = GetStatusTime();
	const float Active = GetAttackSlowPct();
	if (Active > Pct + 0.001f)
	{
		return;
	}
	Status.AttackSlowEnd = Active >= Pct - 0.001f ? FMath::Max(Status.AttackSlowEnd, Now + Seconds) : Now + Seconds;
	if (!FMath::IsNearlyEqual(Status.AttackSlowPct, Pct) || Active <= 0.f)
	{
		Status.AttackSlowPct = Pct;
		OnAttackSlowChanged();
		ForceNetUpdate();
	}
}

void AKWUnitBase::ClearStatusEffects()
{
	if (!HasAuthority())
	{
		return;
	}
	const bool bWasSlowed = Status.SlowPct > 0.f;
	const bool bWasAttackSlowed = Status.AttackSlowPct > 0.f;
	Status = FKWUnitStatus();
	Dots.Reset();
	if (bWasSlowed)
	{
		OnSlowChanged();
	}
	if (bWasAttackSlowed)
	{
		OnAttackSlowChanged();
	}
}

void AKWUnitBase::TickStatusEffects()
{
	if (Status.SlowPct <= 0.f && Status.AttackSlowPct <= 0.f && Dots.Num() == 0)
	{
		return;
	}
	const float Now = GetStatusTime();
	if (Status.AttackSlowPct > 0.f && Now >= Status.AttackSlowEnd)
	{
		Status.AttackSlowPct = 0.f;
		OnAttackSlowChanged();
	}
	if (Status.SlowPct > 0.f && Now >= Status.SlowEnd)
	{
		Status.SlowPct = 0.f;
		OnSlowChanged();
	}
	for (int32 i = Dots.Num() - 1; i >= 0; --i)
	{
		if (Now < Dots[i].NextTick)
		{
			continue;
		}
		Dots[i].NextTick += DotTickSeconds;
		--Dots[i].TicksLeft;
		const FDotEffect Dot = Dots[i];
		if (Dot.TicksLeft <= 0)
		{
			Dots.RemoveAt(i);
		}
		FKWDamageSpec Spec;
		Spec.RawAmount = Dot.PerTick;
		if (Dot.Kind == EKWDotKind::Burn)
		{
			if (const AKWHeroCharacter* Burner = Cast<AKWHeroCharacter>(Dot.Source.Get()))
			{
				Spec.RawAmount *= Burner->GetBurnDamageMult(); // Searing Heat
			}
		}
#if !UE_BUILD_SHIPPING
		static IConsoleVariable* LogDots = IConsoleManager::Get().RegisterConsoleVariable(TEXT("kw.LogDots"), 0, TEXT("1: log every damage-over-time tick (KWDot:)"));
		if (LogDots && LogDots->GetInt() > 0)
		{
			UE_LOG(LogKachiWars, Display, TEXT("KWDot: kind=%d target=%s raw=%.1f"), (int32)Dot.Kind, *GetName(), Spec.RawAmount);
		}
#endif
		Spec.Type = (Dot.Kind == EKWDotKind::Burn || Dot.Kind == EKWDotKind::Overheat) ? EKWDamageType::Magical : EKWDamageType::Physical;
		Spec.Slot = Dot.Slot;
		Spec.bDamageOverTime = true;
		UKWCombat::ApplyDamage(Dot.Source.Get(), this, Spec);
		if (UKWEventsSubsystem* Events = IsHero() ? UKWEventsSubsystem::Get(this) : nullptr)
		{
			Events->SpawnVfx(TEXT("NS_HitImpact"), GetActorLocation(), FRotator::ZeroRotator, DotColor(Dot.Kind), 0.45f, 45.f);
		}
		if (bDead || bPooled || Dots.Num() == 0)
		{
			return; // the tick killed this unit (or a revive cleared everything)
		}
		i = FMath::Min(i, Dots.Num());
	}
}

void AKWUnitBase::GetStatusBadges(TArray<FStatusBadge>& Out) const
{
	const float Now = GetStatusTime();
	auto Left = [Now](float End) { return End - Now; };
	if (GetSlowPct() > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("SLOW %d%% %.1fs"), FMath::RoundToInt(Status.SlowPct * 100.f), Left(Status.SlowEnd)), KWColors::Hex(TEXT("7DD3FC")) });
	}
	if (Left(Status.BurnEnd) > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("BURN %.1fs"), Left(Status.BurnEnd)), DotColor(EKWDotKind::Burn) });
	}
	if (Left(Status.BleedEnd) > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("BLEED %.1fs"), Left(Status.BleedEnd)), DotColor(EKWDotKind::Bleed) });
	}
	if (Left(Status.OverheatEnd) > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("OVERHEAT %.1fs"), Left(Status.OverheatEnd)), DotColor(EKWDotKind::Overheat) });
	}
	if (GetThrottlePct() > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("THROTTLED -%d%% HEAL %.1fs"), FMath::RoundToInt(Status.ThrottlePct * 100.f), Left(Status.ThrottleEnd)), KWColors::Hex(TEXT("F43F5E")) });
	}
	if (GetAttackSlowPct() > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("ATK SLOW %d%% %.1fs"), FMath::RoundToInt(Status.AttackSlowPct * 100.f), Left(Status.AttackSlowEnd)), KWColors::Hex(TEXT("93C5FD")) });
	}
	if (Left(Status.PoisonEnd) > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("POISON %.1fs"), Left(Status.PoisonEnd)), DotColor(EKWDotKind::Poison) });
	}
	if (GetMarkHits() > 0)
	{
		Out.Add({ FString::Printf(TEXT("MARKED x%d %.1fs"), GetMarkHits(), Left(Status.MarkEnd)), KWColors::Hex(TEXT("C4B5FD")) });
	}
	if (GetResistShred() > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("MAGIC RES -%d %.1fs"), FMath::RoundToInt(Status.ResistShred * 100.f), Left(Status.ResistShredEnd)), KWColors::Hex(TEXT("E879F9")) });
	}
	if (GetArmorShred() > 0.f)
	{
		Out.Add({ FString::Printf(TEXT("ARMOR -%d %.1fs"), FMath::RoundToInt(Status.ArmorShred), Left(Status.ArmorShredEnd)), KWColors::Hex(TEXT("FB923C")) });
	}
}
