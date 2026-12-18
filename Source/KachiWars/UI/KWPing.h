// Kachi Wars — ping wheel types (hold H). Shared by KWPlayerController (network) and KWHUD (wheel, world + minimap markers).
// Eight choices round the wheel, clockwise from the top, plus the plain ping in the centre. Original icons are drawn as
// thin-line vector shapes in KWHudPaint_Ping.cpp; colours follow the PC Worth cyber palette, not gold.
#pragma once

#include "CoreMinimal.h"

enum class EKWPing : uint8
{
	Ping = 0,      // centre: "look here"
	Danger,        // top
	Attack,        // top-right
	OnMyWay,       // right
	Assist,        // bottom-right
	Objective,     // bottom
	Retreat,       // bottom-left
	Missing,       // left
	Vision,        // top-left
	Count
};

namespace KWPing
{
	inline constexpr int32 NumSectors = 8;
	/** Sector index 0..7 (clockwise from the top) -> ping type. */
	inline EKWPing FromSector(int32 Sector) { return (EKWPing)(1 + ((Sector % NumSectors) + NumSectors) % NumSectors); }

	inline const TCHAR* Label(EKWPing T)
	{
		switch (T)
		{
		case EKWPing::Danger:    return TEXT("DANGER");
		case EKWPing::Attack:    return TEXT("ATTACK");
		case EKWPing::OnMyWay:   return TEXT("ON MY WAY");
		case EKWPing::Assist:    return TEXT("NEED HELP");
		case EKWPing::Objective: return TEXT("PUSH HERE");
		case EKWPing::Retreat:   return TEXT("FALL BACK");
		case EKWPing::Missing:   return TEXT("ENEMY MISSING");
		case EKWPing::Vision:    return TEXT("WATCH HERE");
		default:                 return TEXT("PING");
		}
	}

	/** Chat line shown to the team. */
	inline const TCHAR* ChatText(EKWPing T)
	{
		switch (T)
		{
		case EKWPing::Danger:    return TEXT("Danger here!");
		case EKWPing::Attack:    return TEXT("Attack here!");
		case EKWPing::OnMyWay:   return TEXT("On my way.");
		case EKWPing::Assist:    return TEXT("Need help here!");
		case EKWPing::Objective: return TEXT("Push this objective.");
		case EKWPing::Retreat:   return TEXT("Fall back!");
		case EKWPing::Missing:   return TEXT("Enemy missing!");
		case EKWPing::Vision:    return TEXT("Watch this area.");
		default:                 return TEXT("Look here.");
		}
	}

	inline FLinearColor Color(EKWPing T)
	{
		switch (T)
		{
		case EKWPing::Danger:    return FLinearColor(1.00f, 0.16f, 0.30f);   // neon crimson
		case EKWPing::Attack:    return FLinearColor(1.00f, 0.42f, 0.10f);   // hot orange
		case EKWPing::OnMyWay:   return FLinearColor(0.10f, 0.75f, 1.00f);   // electric blue
		case EKWPing::Assist:    return FLinearColor(0.70f, 0.35f, 1.00f);   // violet
		case EKWPing::Objective: return FLinearColor(0.15f, 1.00f, 0.55f);   // emerald
		case EKWPing::Retreat:   return FLinearColor(1.00f, 0.82f, 0.15f);   // amber
		case EKWPing::Missing:   return FLinearColor(1.00f, 0.92f, 0.30f);   // yellow
		case EKWPing::Vision:    return FLinearColor(0.35f, 1.00f, 0.95f);   // aqua
		default:                 return FLinearColor(0.00f, 0.90f, 1.00f);   // cyan
		}
	}
}
