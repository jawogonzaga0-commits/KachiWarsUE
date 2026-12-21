#include "KWArenaLauncher.h"
#include "KWOnlineSubsystem.h"
#include "KachiWars.h"

#if !defined(PLATFORM_WASM)
#define PLATFORM_WASM 0
#endif

#if PLATFORM_WASM
#include <emscripten.h>
#include <emscripten/em_js.h>
#include <emscripten/proxying.h>
#include <emscripten/threading.h>
#endif

#include "HttpModule.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformProcess.h"

const TCHAR* FKWArenaLauncher::DefaultArenaUrl = TEXT("https://www.pcworth.com/kachiwar/arena/");

#if PLATFORM_WASM
// Navigates this tab to Kachi Arena. Target: window.__kwArenaUrl when it is a string, else the page's own directory
// (trailing file name stripped, then a trailing /engine or /play mount removed, same as KWWasmHttp_GetBaseApiUrl) + "arena/".
EM_JS(void, WasmKWArena_Navigate, (double QueryPtr), {
	try {
		var Root = (typeof window !== "undefined") ? window : globalThis;
		if (!Root.location) { return; }
		var Query = QueryPtr ? UTF8ToString(QueryPtr) : "";
		var Base = "";
		if (Root.__kwArenaUrl && typeof Root.__kwArenaUrl === "string") {
			Base = Root.__kwArenaUrl;
		} else {
			var Origin = Root.location.origin ? String(Root.location.origin) : "";
			if (Origin === "null") { Origin = ""; }
			var Path = Root.location.pathname ? String(Root.location.pathname) : "/";
			var LastSlash = Path.lastIndexOf("/");
			if (LastSlash >= 0 && Path.slice(LastSlash + 1).indexOf(".") >= 0) {
				Path = Path.slice(0, LastSlash);
			}
			while (Path.length > 0 && Path.charAt(Path.length - 1) === "/") {
				Path = Path.slice(0, Path.length - 1);
			}
			if (Path.length >= 7 && Path.slice(Path.length - 7).toLowerCase() === "/engine") {
				Path = Path.slice(0, Path.length - 7);
			} else if (Path.length >= 5 && Path.slice(Path.length - 5).toLowerCase() === "/play") {
				Path = Path.slice(0, Path.length - 5);
			}
			while (Path.length > 0 && Path.charAt(Path.length - 1) === "/") {
				Path = Path.slice(0, Path.length - 1);
			}
			Base = Origin + Path + "/arena/";
		}
		var Url = Base;
		if (Query) {
			Url = Base + (Base.indexOf("?") >= 0 ? "&" : "?") + Query;
		}
		Root.location.assign(Url);
	} catch (Err) {
	}
});
#endif // PLATFORM_WASM

namespace KWArenaLauncherPrivate
{
#if PLATFORM_WASM
	// Same pattern as RunOnBrowserMainThread in KWOnlineSubsystem.cpp (separately named so unity builds do not collide).
	template <typename TFunc>
	void RunArenaOnBrowserMainThread(TFunc&& Func)
	{
		if (emscripten_is_main_runtime_thread())
		{
			Func();
			return;
		}
		TFunc* FuncPtr = &Func;
		emscripten_proxy_sync(
			emscripten_proxy_get_system_queue(),
			emscripten_main_runtime_thread_id(),
			[](void* Arg)
			{
				(*static_cast<TFunc*>(Arg))();
			},
			FuncPtr);
	}
#endif

	void AppendParam(FString& Query, const TCHAR* Key, const FString& Value)
	{
		if (!Query.IsEmpty())
		{
			Query += TEXT("&");
		}
		Query += Key;
		Query += TEXT("=");
		Query += FGenericPlatformHttp::UrlEncode(Value);
	}
}

FString FKWArenaLauncher::BuildQueryString(const FString& PlayerName, bool bAutoCreate, bool bIncludeReturn)
{
	using namespace KWArenaLauncherPrivate;
	FString Query;
	const FString CleanName = PlayerName.TrimStartAndEnd();
	if (!CleanName.IsEmpty())
	{
		AppendParam(Query, TEXT("name"), CleanName);
	}
	AppendParam(Query, TEXT("mode"), TEXT("kills"));
	AppendParam(Query, TEXT("killTarget"), TEXT("30"));
	AppendParam(Query, TEXT("duels"), TEXT("1"));
	AppendParam(Query, TEXT("rpg"), TEXT("0"));
	AppendParam(Query, TEXT("noCd"), TEXT("0"));
	AppendParam(Query, TEXT("pick"), TEXT("normal"));
	AppendParam(Query, TEXT("autoCreate"), bAutoCreate ? TEXT("1") : TEXT("0"));
	if (bIncludeReturn)
	{
		AppendParam(Query, TEXT("return"), TEXT("../"));
	}
	return Query;
}

FString FKWArenaLauncher::GetConfiguredArenaUrl()
{
	FString Url;
	if (GConfig)
	{
		GConfig->GetString(TEXT("KachiWars.Arena"), TEXT("KachiArenaUrl"), Url, GGameIni);
	}
	Url.TrimStartAndEndInline();
	// Empty, or mangled by the ini reader (an unquoted https://... value is read as "https:"): use the built-in URL
	const bool bHttps = Url.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase) && Url.Len() > 8;
	const bool bHttp = Url.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase) && Url.Len() > 7;
	if (!bHttps && !bHttp)
	{
		Url = DefaultArenaUrl;
	}
	return Url;
}

bool FKWArenaLauncher::Open(const UObject* WorldContext, bool bAutoCreate, FString* OutError)
{
	FString PlayerName;
	if (const UKWOnlineSubsystem* Online = WorldContext ? UKWOnlineSubsystem::Get(WorldContext) : nullptr)
	{
		PlayerName = Online->GetLocalPlayerName();
	}

#if PLATFORM_WASM
	const FString Query = BuildQueryString(PlayerName, bAutoCreate, true);
	UE_LOG(LogKachiWars, Log, TEXT("[KachiArena] Navigating browser tab to Kachi Arena (autoCreate=%d)"), bAutoCreate ? 1 : 0);
	const FTCHARToUTF8 Utf8Query(*Query);
	KWArenaLauncherPrivate::RunArenaOnBrowserMainThread([&]()
	{
		WasmKWArena_Navigate(Utf8Query.Length() > 0 ? double(UPTRINT(Utf8Query.Get())) : 0.0);
	});
	return true;
#else
	const FString Query = BuildQueryString(PlayerName, bAutoCreate, false);
	const FString BaseUrl = GetConfiguredArenaUrl();
	FString Url = BaseUrl;
	FString Fragment;
	int32 HashIdx = INDEX_NONE;
	if (Url.FindChar(TEXT('#'), HashIdx))
	{
		Fragment = Url.Mid(HashIdx);
		Url.LeftInline(HashIdx);
	}
	Url += Url.Contains(TEXT("?")) ? TEXT("&") : TEXT("?");
	Url += Query;
	Url += Fragment;

	FString LaunchError;
	FPlatformProcess::LaunchURL(*Url, nullptr, &LaunchError);
	if (!LaunchError.IsEmpty())
	{
		UE_LOG(LogKachiWars, Warning, TEXT("[KachiArena] Failed to open %s: %s"), *BaseUrl, *LaunchError);
		if (OutError)
		{
			*OutError = LaunchError;
		}
		return false;
	}
	UE_LOG(LogKachiWars, Log, TEXT("[KachiArena] Opened %s in the default browser (autoCreate=%d)"), *BaseUrl, bAutoCreate ? 1 : 0);
	return true;
#endif
}
