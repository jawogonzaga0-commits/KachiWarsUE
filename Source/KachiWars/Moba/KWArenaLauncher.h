// Kachi Arena launcher: opens Blu's Kachi Arena (16-hero Three.js brawl mode, vendored at Tools/KachiArena) from the
// UE main menu. Wasm builds navigate the current browser tab to the arena page (window.__kwArenaUrl, else
// "<page dir minus /engine|/play>/arena/"); desktop builds open [KachiWars.Arena] KachiArenaUrl (DefaultGame.ini) in the
// default browser. Query parameters mirror Tools/LobbyWeb/src/services/api.ts buildKachiArenaUrl and are parsed by
// Tools/KachiArena/client/src/main.js (name, mode, killTarget, duels, rpg, noCd, pick, autoCreate, return).
#pragma once

#include "CoreMinimal.h"

class UObject;

class KACHIWARS_API FKWArenaLauncher
{
public:
	/** Default desktop arena URL used when [KachiWars.Arena] KachiArenaUrl is missing or empty. */
	static const TCHAR* DefaultArenaUrl;

	/**
	 * Opens Kachi Arena. bAutoCreate = true hosts a fresh arena room on arrival (autoCreate=1), false lands in the arena
	 * lobby for quick play. Returns false when the URL could not be opened (OutError explains why, desktop only); on Wasm the
	 * page navigates away, so true only means the navigation was requested.
	 */
	static bool Open(const UObject* WorldContext, bool bAutoCreate, FString* OutError = nullptr);

	/** Query string (without the leading '?') shared by both platforms. bIncludeReturn adds return=../ (Wasm only). */
	static FString BuildQueryString(const FString& PlayerName, bool bAutoCreate, bool bIncludeReturn);

	/** Desktop arena base URL from [KachiWars.Arena] KachiArenaUrl in DefaultGame.ini (falls back to DefaultArenaUrl). */
	static FString GetConfiguredArenaUrl();
};
