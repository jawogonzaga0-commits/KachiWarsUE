#include "KWOnlineSubsystem.h"
#include "KWLanSubsystem.h"
#include "KachiWars.h"

#if !defined(PLATFORM_WASM)
#define PLATFORM_WASM 0
#endif

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Modules/ModuleManager.h"

namespace
{
	const TCHAR* OnlineConfigSection = TEXT("/Script/KachiWars.KWOnlineSettings");
	constexpr float MenuPollIntervalSeconds = 4.0f;
	constexpr float RoomHeartbeatIntervalSeconds = 8.0f;

	FString SerializeJsonObject(const TSharedRef<FJsonObject>& Obj)
	{
		FString Out;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Obj, Writer);
		return Out;
	}

	int32 ReadJsonInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, int32 DefaultValue)
	{
		if (!Obj.IsValid())
		{
			return DefaultValue;
		}
		double Val = 0.0;
		if (Obj->TryGetNumberField(FieldName, Val))
		{
			return FMath::RoundToInt(Val);
		}
		return DefaultValue;
	}

	bool ReadJsonBool(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, bool DefaultValue)
	{
		if (!Obj.IsValid())
		{
			return DefaultValue;
		}
		bool Val = DefaultValue;
		return Obj->TryGetBoolField(FieldName, Val) ? Val : DefaultValue;
	}

	FString ReadJsonString(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, const FString& DefaultValue = FString())
	{
		if (!Obj.IsValid())
		{
			return DefaultValue;
		}
		FString Val;
		return Obj->TryGetStringField(FieldName, Val) ? Val : DefaultValue;
	}

	FString ResolveArenaMapPath(const FString& MapShortName)
	{
		FString Clean = MapShortName.TrimStartAndEnd();
		if (Clean.IsEmpty())
		{
			return TEXT("/Game/KachiWars/Maps/L_Arena");
		}
		if (Clean.StartsWith(TEXT("/Game/")))
		{
			return Clean;
		}
		if (Clean.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase))
		{
			return TEXT("/Game/KachiWars/Maps/L_Arena_3Lane");
		}
		return FString::Printf(TEXT("/Game/KachiWars/Maps/%s"), *Clean);
	}

	FString ExtractJsonErrorMessage(const FString& Body)
	{
		if (Body.IsEmpty())
		{
			return FString();
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			FString Msg;
			if (Root->TryGetStringField(TEXT("error"), Msg) && !Msg.IsEmpty())
			{
				return Msg;
			}
			if (Root->TryGetStringField(TEXT("message"), Msg) && !Msg.IsEmpty())
			{
				return Msg;
			}
		}
		return FString();
	}
}

UKWOnlineSubsystem* UKWOnlineSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UKWOnlineSubsystem>() : nullptr;
}

void UKWOnlineSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadConfigFromDisk();

	LocalPlayerName = FPlatformProcess::ComputerName();
	FString CliName;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWName="), CliName) && !CliName.TrimStartAndEnd().IsEmpty())
	{
		LocalPlayerName = CliName.TrimStartAndEnd();
	}
	if (LocalPlayerName.IsEmpty())
	{
		const FString Suffix = PersistentPlayerId.Len() >= 4 ? PersistentPlayerId.Left(4).ToUpper() : TEXT("0001");
		LocalPlayerName = FString::Printf(TEXT("Kachi_%s"), *Suffix);
	}
	LocalPlayerName.ReplaceInline(TEXT("|"), TEXT("-"));
	LocalPlayerName.ReplaceInline(TEXT("?"), TEXT(""));
	LocalPlayerName.ReplaceInline(TEXT("&"), TEXT(""));
	LocalPlayerName.ReplaceInline(TEXT("\n"), TEXT(""));
	LocalPlayerName.ReplaceInline(TEXT("\r"), TEXT(""));

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UKWOnlineSubsystem::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UKWOnlineSubsystem::HandleTravelFailure);
	}

	UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Initialized ApiUrl=%s PlayerId=%s Name=%s Dedicated=%d Wasm=%d"),
		*ServerApiUrl, *PersistentPlayerId.Left(8), *LocalPlayerName, IsRunningDedicatedServer() ? 1 : 0, PLATFORM_WASM);
}

void UKWOnlineSubsystem::Deinitialize()
{
	if (GEngine)
	{
		if (NetworkFailureHandle.IsValid())
		{
			GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
			NetworkFailureHandle.Reset();
		}
		if (TravelFailureHandle.IsValid())
		{
			GEngine->OnTravelFailure().Remove(TravelFailureHandle);
			TravelFailureHandle.Reset();
		}
	}

	CancelPendingMenuRequests();
	if (HostRequest.IsValid())
	{
		HostRequest->OnProcessRequestComplete().Unbind();
		HostRequest->CancelRequest();
		HostRequest.Reset();
	}
	if (HeartbeatRequest.IsValid())
	{
		HeartbeatRequest->OnProcessRequestComplete().Unbind();
		HeartbeatRequest->CancelRequest();
		HeartbeatRequest.Reset();
	}
	StopRoomHeartbeat();

	Super::Deinitialize();
}

FString UKWOnlineSubsystem::GetIniPath() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Config"), TEXT("KachiWarsOnline.ini"));
}

FString UKWOnlineSubsystem::NormalizeApiUrl(const FString& RawUrl)
{
	FString Clean = RawUrl.TrimStartAndEnd();
	Clean.ReplaceInline(TEXT(" "), TEXT(""));
	if (Clean.IsEmpty())
	{
		return DefaultServerApiUrl;
	}
	if (!Clean.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase) &&
		!Clean.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
	{
		Clean = FString::Printf(TEXT("http://%s"), *Clean);
	}
	while (Clean.EndsWith(TEXT("/")))
	{
		Clean.LeftChopInline(1);
	}
	return Clean.IsEmpty() ? FString(DefaultServerApiUrl) : Clean;
}

FString UKWOnlineSubsystem::SanitizeUrlOptionValue(const FString& Raw)
{
	FString Out = Raw.TrimStartAndEnd();
	Out.ReplaceInline(TEXT("?"), TEXT("%3F"));
	Out.ReplaceInline(TEXT("#"), TEXT("%23"));
	Out.ReplaceInline(TEXT(" "), TEXT("_"));
	Out.ReplaceInline(TEXT("\n"), TEXT(""));
	Out.ReplaceInline(TEXT("\r"), TEXT(""));
	return Out;
}

FString UKWOnlineSubsystem::ResolveWsRelayUrl(const FString& RawRelayUrl) const
{
	FString Relay = RawRelayUrl.TrimStartAndEnd();
	if (Relay.IsEmpty())
	{
		return FString();
	}
	if (Relay.StartsWith(TEXT("ws://"), ESearchCase::IgnoreCase) ||
		Relay.StartsWith(TEXT("wss://"), ESearchCase::IgnoreCase))
	{
		return Relay;
	}
	if (Relay.StartsWith(TEXT("/")))
	{
		FString Base = ServerApiUrl;
		if (Base.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
		{
			Base = TEXT("wss://") + Base.RightChop(8);
		}
		else if (Base.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase))
		{
			Base = TEXT("ws://") + Base.RightChop(7);
		}
		else
		{
			Base = TEXT("ws://") + Base;
		}
		return Base + Relay;
	}
	return Relay;
}

void UKWOnlineSubsystem::LoadConfigFromDisk()
{
	ServerApiUrl = DefaultServerApiUrl;
	PersistentPlayerId.Reset();

	bool bNeedsSave = false;
	const FString IniPath = GetIniPath();
	if (FPaths::FileExists(IniPath))
	{
		FConfigFile Cfg;
		Cfg.Read(IniPath);

		FString SavedUrl;
		if (Cfg.GetString(OnlineConfigSection, TEXT("ServerApiUrl"), SavedUrl) && !SavedUrl.TrimStartAndEnd().IsEmpty())
		{
			ServerApiUrl = NormalizeApiUrl(SavedUrl);
		}

		FString SavedId;
		if (Cfg.GetString(OnlineConfigSection, TEXT("PersistentPlayerId"), SavedId) && !SavedId.TrimStartAndEnd().IsEmpty())
		{
			PersistentPlayerId = SavedId.TrimStartAndEnd();
		}
	}

	if (PersistentPlayerId.IsEmpty())
	{
		PersistentPlayerId = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower);
		bNeedsSave = true;
	}

	if (bNeedsSave)
	{
		SaveConfigToDisk();
	}

	// Command-line overrides (applied after SaveConfigToDisk so CLI overrides do not clobber saved user config)
	FString CliApiUrl;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWOnlineApi="), CliApiUrl) && !CliApiUrl.TrimStartAndEnd().IsEmpty())
	{
		ServerApiUrl = NormalizeApiUrl(CliApiUrl);
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("KWApiUrl="), CliApiUrl) && !CliApiUrl.TrimStartAndEnd().IsEmpty())
	{
		ServerApiUrl = NormalizeApiUrl(CliApiUrl);
	}

	FString CliPlayerId;
	if (FParse::Value(FCommandLine::Get(), TEXT("KWPlayerId="), CliPlayerId) && !CliPlayerId.TrimStartAndEnd().IsEmpty())
	{
		PersistentPlayerId = CliPlayerId.TrimStartAndEnd();
	}
}

void UKWOnlineSubsystem::SaveConfigToDisk() const
{
	const FString IniPath = GetIniPath();
	const FString Dir = FPaths::GetPath(IniPath);
	if (!Dir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*Dir, true);
	}

	FConfigFile Cfg;
	Cfg.SetString(OnlineConfigSection, TEXT("ServerApiUrl"), *ServerApiUrl);
	Cfg.SetString(OnlineConfigSection, TEXT("PersistentPlayerId"), *PersistentPlayerId);
	Cfg.Dirty = true;
	Cfg.Write(IniPath);
}

void UKWOnlineSubsystem::CancelPendingMenuRequests()
{
	if (PingRequest.IsValid())
	{
		PingRequest->OnProcessRequestComplete().Unbind();
		PingRequest->CancelRequest();
		PingRequest.Reset();
	}
	bIsPinging = false;

	if (RoomsRequest.IsValid())
	{
		RoomsRequest->OnProcessRequestComplete().Unbind();
		RoomsRequest->CancelRequest();
		RoomsRequest.Reset();
	}
	bIsRefreshingRooms = false;
}

void UKWOnlineSubsystem::SetServerApiUrl(const FString& InUrl, bool bSaveToDisk)
{
	const FString Normalized = NormalizeApiUrl(InUrl);
	ServerApiUrl = Normalized;

	if (bSaveToDisk)
	{
		SaveConfigToDisk();
	}

	CancelPendingMenuRequests();
	bServerReachable = false;
	ServerPingMs = -1;
	bServerDedicatedCapable = false;
	bServerWasmReady = false;
	ServerWsRelayPath.Reset();
	ServerPublicHost.Reset();
	Rooms.Reset();
	MenuPollAccumulator = 0.f;
	bHasDoneInitialMenuPoll = true;

	SetStatus(FString::Printf(TEXT("Connecting to Online Server %s..."), *ServerApiUrl));
	PingServer();
	RefreshRooms();
}

void UKWOnlineSubsystem::SetStatus(const FString& Msg, bool bIsError)
{
	LastStatusMessage = Msg;
	LastStatusTime = FPlatformTime::Seconds();
	bLastStatusIsError = bIsError;
	if (bIsError)
	{
		UE_LOG(LogKachiWars, Warning, TEXT("KWONLINE ERROR: %s"), *Msg);
	}
	else
	{
		UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: %s"), *Msg);
	}
}

void UKWOnlineSubsystem::PingServer()
{
	if (bIsPinging)
	{
		return;
	}

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/api/health"), *ServerApiUrl));
	Req->SetVerb(TEXT("GET"));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetHeader(TEXT("Cache-Control"), TEXT("no-cache"));
	Req->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("KachiWars-Online/%d"), OnlineProtocolVersion));
	Req->SetTimeout(5.0f);

	bIsPinging = true;
	const double StartSec = FPlatformTime::Seconds();
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);

	Req->OnProcessRequestComplete().BindLambda([WeakThis, StartSec](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		UKWOnlineSubsystem* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		Self->PingRequest.Reset();
		Self->bIsPinging = false;

		const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
		if (bSucceeded && Response.IsValid() && Code >= 200 && Code < 300)
		{
			const int32 RttMs = FMath::Max(1, FMath::RoundToInt((FPlatformTime::Seconds() - StartSec) * 1000.0));
			bool bOk = true;
			bool bDedCapable = false;
			bool bWasm = false;
			FString RelayPath;
			FString PubHost;

			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				bOk = ReadJsonBool(Root, TEXT("ok"), true);
				bDedCapable = ReadJsonBool(Root, TEXT("dedicatedCapable"), false);
				bWasm = ReadJsonBool(Root, TEXT("wasmReady"), false);
				RelayPath = ReadJsonString(Root, TEXT("wsRelayPath"));
				PubHost = ReadJsonString(Root, TEXT("publicHost"));
			}

			if (bOk)
			{
				Self->bServerReachable = true;
				Self->ServerPingMs = RttMs;
				Self->bServerDedicatedCapable = bDedCapable;
				Self->bServerWasmReady = bWasm;
				Self->ServerWsRelayPath = RelayPath;
				Self->ServerPublicHost = PubHost;
				return;
			}
		}

		Self->bServerReachable = false;
		Self->ServerPingMs = -1;
		Self->bServerDedicatedCapable = false;
		Self->bServerWasmReady = false;
	});

	PingRequest = Req;
	if (!Req->ProcessRequest())
	{
		PingRequest.Reset();
		bIsPinging = false;
		bServerReachable = false;
		ServerPingMs = -1;
	}
}

void UKWOnlineSubsystem::RefreshRooms()
{
	if (bIsRefreshingRooms)
	{
		return;
	}

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/api/rooms"), *ServerApiUrl));
	Req->SetVerb(TEXT("GET"));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetHeader(TEXT("Cache-Control"), TEXT("no-cache"));
	Req->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("KachiWars-Online/%d"), OnlineProtocolVersion));
	Req->SetTimeout(6.0f);

	bIsRefreshingRooms = true;
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);

	Req->OnProcessRequestComplete().BindLambda([WeakThis](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		UKWOnlineSubsystem* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		Self->RoomsRequest.Reset();
		Self->bIsRefreshingRooms = false;

		const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
		if (!bSucceeded || !Response.IsValid() || Code < 200 || Code >= 300)
		{
			if (Code == 0)
			{
				Self->Rooms.Reset();
				Self->bServerReachable = false;
				Self->ServerPingMs = -1;
			}
			return;
		}

		TSharedPtr<FJsonValue> ParsedVal;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (!FJsonSerializer::Deserialize(Reader, ParsedVal) || !ParsedVal.IsValid())
		{
			return;
		}

		const TArray<TSharedPtr<FJsonValue>>* RoomsArr = nullptr;
		if (ParsedVal->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> RootObj = ParsedVal->AsObject();
			if (RootObj.IsValid())
			{
				RootObj->TryGetArrayField(TEXT("rooms"), RoomsArr);
			}
		}
		else if (ParsedVal->Type == EJson::Array)
		{
			RoomsArr = &ParsedVal->AsArray();
		}

		if (!RoomsArr)
		{
			return;
		}

		TArray<FKWOnlineRoomInfo> ParsedRooms;
		ParsedRooms.Reserve(RoomsArr->Num());

		for (const TSharedPtr<FJsonValue>& Entry : *RoomsArr)
		{
			const TSharedPtr<FJsonObject> Obj = Entry.IsValid() ? Entry->AsObject() : nullptr;
			if (!Obj.IsValid())
			{
				continue;
			}

			FKWOnlineRoomInfo Info;
			Info.RoomId = ReadJsonString(Obj, TEXT("roomId"));
			Info.RoomName = ReadJsonString(Obj, TEXT("roomName"));
			Info.HostName = ReadJsonString(Obj, TEXT("hostName"));
			Info.ConnectEndpoint = ReadJsonString(Obj, TEXT("connectEndpoint"));
			Info.WsRelayUrl = Self->ResolveWsRelayUrl(ReadJsonString(Obj, TEXT("wsRelayUrl")));
			Info.MapName = ReadJsonString(Obj, TEXT("mapName"), TEXT("L_Arena"));
			Info.Phase = ReadJsonString(Obj, TEXT("phase"), TEXT("LOBBY")).ToUpper();
			const FString HostClassStr = ReadJsonString(Obj, TEXT("hostClassId"), TEXT("kachi"));
			Info.HostClassId = HostClassStr.IsEmpty() ? FName(TEXT("kachi")) : FName(*HostClassStr);
			Info.TeamSize = FMath::Clamp(ReadJsonInt(Obj, TEXT("teamSize"), 4), 1, 5);
			Info.KillLimit = FMath::Max(1, ReadJsonInt(Obj, TEXT("killLimit"), 50));
			Info.PlayerCount = FMath::Max(0, ReadJsonInt(Obj, TEXT("playerCount"), 1));
			Info.MaxPlayers = FMath::Max(2, ReadJsonInt(Obj, TEXT("maxPlayers"), Info.TeamSize * 2));
			Info.ProtocolVersion = ReadJsonInt(Obj, TEXT("protocolVersion"), OnlineProtocolVersion);
			Info.bIsDedicated = ReadJsonBool(Obj, TEXT("isDedicated"), true);
			Info.bFillBots = ReadJsonBool(Obj, TEXT("fillBots"), true);

			if (Info.RoomName.IsEmpty())
			{
				Info.RoomName = !Info.HostName.IsEmpty()
					? FString::Printf(TEXT("%s's Arena"), *Info.HostName)
					: Info.ConnectEndpoint;
			}

			if (!Info.RoomId.IsEmpty() || !Info.ConnectEndpoint.IsEmpty())
			{
				ParsedRooms.Add(MoveTemp(Info));
			}
		}

		Self->Rooms = MoveTemp(ParsedRooms);
		Self->bServerReachable = true;
	});

	RoomsRequest = Req;
	if (!Req->ProcessRequest())
	{
		RoomsRequest.Reset();
		bIsRefreshingRooms = false;
	}
}

void UKWOnlineSubsystem::PollOnlineMenu(float DeltaSeconds)
{
	if (bIsConnecting)
	{
		return;
	}

	if (!bHasDoneInitialMenuPoll)
	{
		bHasDoneInitialMenuPoll = true;
		MenuPollAccumulator = 0.f;
		PingServer();
		RefreshRooms();
		return;
	}

	MenuPollAccumulator += FMath::Max(0.f, DeltaSeconds);
	if (MenuPollAccumulator >= MenuPollIntervalSeconds)
	{
		MenuPollAccumulator = 0.f;
		PingServer();
		RefreshRooms();
	}
}

void UKWOnlineSubsystem::HostOnlineMatch(UObject* WorldContext, FName ClassId, int32 KillLimit, int32 TeamSize, int32 PreferredTeam, bool bFillBots, const FString& MapShortName)
{
	if (bIsConnecting || bIsCreatingRoom)
	{
		SetStatus(TEXT("Already creating or joining an online match..."));
		return;
	}

	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W)
	{
		SetStatus(TEXT("Cannot host online match — world context is invalid."), true);
		return;
	}

	const int32 ClampedTeamSize = FMath::Clamp(TeamSize, 1, 5);
	const int32 ClampedKillLimit = FMath::Max(1, KillLimit);
	const FString CleanMap = MapShortName.TrimStartAndEnd().IsEmpty() ? TEXT("L_Arena") : MapShortName.TrimStartAndEnd();
	const FString DefaultRoomName = FString::Printf(TEXT("%s's Arena"), *LocalPlayerName);

	PendingClassId = ClassId;
	PendingPreferredTeam = PreferredTeam;
	bIsCreatingRoom = true;
	bIsConnecting = true;

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("roomName"), DefaultRoomName);
	BodyObj->SetStringField(TEXT("hostName"), LocalPlayerName);
	BodyObj->SetStringField(TEXT("mapName"), CleanMap);
	BodyObj->SetNumberField(TEXT("teamSize"), ClampedTeamSize);
	BodyObj->SetNumberField(TEXT("killLimit"), ClampedKillLimit);
	BodyObj->SetBoolField(TEXT("fillBots"), bFillBots);
	BodyObj->SetStringField(TEXT("classId"), ClassId.ToString());
	BodyObj->SetStringField(TEXT("playerId"), PersistentPlayerId);
	BodyObj->SetNumberField(TEXT("protocolVersion"), OnlineProtocolVersion);

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/api/rooms"), *ServerApiUrl));
	Req->SetVerb(TEXT("POST"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("KachiWars-Online/%d"), OnlineProtocolVersion));
	Req->SetContentAsString(SerializeJsonObject(BodyObj));
	Req->SetTimeout(12.0f);

	SetStatus(FString::Printf(TEXT("Requesting Online Room from %s..."), *ServerApiUrl));

	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	TWeakObjectPtr<UWorld> WeakWorld(W);
	TWeakObjectPtr<APlayerController> WeakPC(W->GetFirstPlayerController());

	Req->OnProcessRequestComplete().BindLambda(
		[WeakThis, WeakWorld, WeakPC, ClassId, ClampedKillLimit, ClampedTeamSize, PreferredTeam, bFillBots, CleanMap, DefaultRoomName]
		(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
		{
			UKWOnlineSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			Self->HostRequest.Reset();
			Self->bIsCreatingRoom = false;

			const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
			const FString Body = Response.IsValid() ? Response->GetContentAsString() : FString();

			if (!bSucceeded || !Response.IsValid() || Code < 200 || Code >= 300)
			{
				Self->bIsConnecting = false;
				const FString ServerErr = ExtractJsonErrorMessage(Body);
				if (Code == 0 || ServerErr.IsEmpty())
				{
					Self->bServerReachable = false;
					Self->ServerPingMs = -1;
					Self->SetStatus(FString::Printf(
						TEXT("Online Server unreachable (%s) — check the Server URL or start Tools/OnlineServer/server.mjs"),
						*Self->ServerApiUrl), true);
				}
				else
				{
					Self->SetStatus(FString::Printf(TEXT("Online Server error (%d): %s"), Code, *ServerErr), true);
				}
				return;
			}

			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
			if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
			{
				Self->bIsConnecting = false;
				Self->SetStatus(FString::Printf(
					TEXT("Invalid response from %s — verify Server URL points to Tools/OnlineServer/server.mjs"),
					*Self->ServerApiUrl), true);
				return;
			}

			if (!ReadJsonBool(Root, TEXT("ok"), true))
			{
				Self->bIsConnecting = false;
				const FString Err = ReadJsonString(Root, TEXT("error"), TEXT("Server declined room creation"));
				Self->SetStatus(Err, true);
				return;
			}

			const FString Mode = ReadJsonString(Root, TEXT("mode"), TEXT("listen")).ToLower();
			FString RoomId = ReadJsonString(Root, TEXT("roomId"));
			if (RoomId.IsEmpty())
			{
				RoomId = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower).Left(12);
			}
			const FString RoomName = ReadJsonString(Root, TEXT("roomName"), DefaultRoomName);
			const FString ConnectEndpoint = ReadJsonString(Root, TEXT("connectEndpoint"));
			const FString WsRelayUrl = Self->ResolveWsRelayUrl(ReadJsonString(Root, TEXT("wsRelayUrl")));

			if (Mode == TEXT("dedicated") && !ConnectEndpoint.IsEmpty())
			{
				Self->bIsConnecting = false;
				APlayerController* PC = WeakPC.Get();
				if (!PC && WeakWorld.IsValid())
				{
					PC = WeakWorld->GetFirstPlayerController();
				}
				if (!PC)
				{
					Self->SetStatus(TEXT("Dedicated room ready, but no local PlayerController found to join."), true);
					return;
				}
				Self->JoinOnlineMatch(PC, ConnectEndpoint, ClassId, PreferredTeam, RoomName, WsRelayUrl);
				return;
			}

			// Registry / Listen Server fallback mode
#if PLATFORM_WASM
			Self->bIsConnecting = false;
			Self->SetStatus(TEXT("Web/Wasm browser clients require a Dedicated Server slot — configure DEDICATED_SERVER_BIN or DEFAULT_DEDICATED_ENDPOINT on the Online Server."), true);
#else
			UWorld* World = WeakWorld.Get();
			if (!World)
			{
				Self->bIsConnecting = false;
				return;
			}

			FString HostEndpoint = ConnectEndpoint;
			if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(World))
			{
				Lan->StopDiscovery();
				Lan->StopHostBeacon();
				if (HostEndpoint.IsEmpty())
				{
					HostEndpoint = FString::Printf(TEXT("%s:%d"), *Lan->GetLocalIPv4(), UKWLanSubsystem::GamePort);
				}
			}
			if (HostEndpoint.IsEmpty())
			{
				HostEndpoint = FString::Printf(TEXT("127.0.0.1:%d"), UKWLanSubsystem::GamePort);
			}

			Self->bOnlineSessionActive = true;
			Self->bHostingListenRoom = true;
			Self->bHasActiveReconnectSession = false;
			Self->bReturnToOnlineTab = false;

			Self->StartRoomHeartbeat(RoomId, RoomName, HostEndpoint, CleanMap, ClampedTeamSize, ClampedKillLimit, bFillBots, false, TEXT("LOBBY"));

			UGameplayStatics::SetGamePaused(World, false);

			const int32 HostTeamPref = (PreferredTeam == 2) ? -1 : PreferredTeam;
			const FString TeamStr = HostTeamPref == 0 ? TEXT("red") : (HostTeamPref == 1 ? TEXT("blue") : TEXT("auto"));
			const FString SafeName = SanitizeUrlOptionValue(Self->LocalPlayerName);
			const FString SafePlayerId = SanitizeUrlOptionValue(Self->PersistentPlayerId);
			const FString SafeRoomId = SanitizeUrlOptionValue(RoomId);
			const FString MapPath = ResolveArenaMapPath(CleanMap);
			const FString MapTag = CleanMap.Contains(TEXT("3Lane"), ESearchCase::IgnoreCase) ? TEXT("3Lane") : TEXT("Classic");

			const FString Opts = FString::Printf(
				TEXT("listen?KWNoMenu=1?KWLan=1?KWOnline=1?KWLobby=1?KWRoomId=%s?KWMap=%s?KWPlayerId=%s?KWPlayerClass=%s?KWKillLimit=%d?KWTeamSize=%d?KWFillBots=%d?KWTeam=%s?KWName=%s"),
				*SafeRoomId,
				*MapTag,
				*SafePlayerId,
				*ClassId.ToString(),
				ClampedKillLimit,
				ClampedTeamSize,
				bFillBots ? 1 : 0,
				*TeamStr,
				*SafeName);

			Self->SetStatus(FString::Printf(TEXT("Hosting Online Lobby %s (%s)..."), *RoomName, *HostEndpoint));
			UGameplayStatics::OpenLevel(World, FName(*MapPath), true, Opts);
#endif
		});

	HostRequest = Req;
	if (!Req->ProcessRequest())
	{
		HostRequest.Reset();
		bIsCreatingRoom = false;
		bIsConnecting = false;
		SetStatus(FString::Printf(TEXT("Failed to send online room request to %s."), *ServerApiUrl), true);
	}
}

bool UKWOnlineSubsystem::JoinOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, FName ClassId, int32 PreferredTeam, const FString& RoomName, const FString& WsRelayUrl)
{
	if (!PC)
	{
		return false;
	}

	FString Target = EndpointOrRoomId.TrimStartAndEnd();
	FString ResolvedRoomName = RoomName.TrimStartAndEnd();
	FString ResolvedRelay = ResolveWsRelayUrl(WsRelayUrl);

	// Allow joining by RoomId by looking up cached rooms
	for (const FKWOnlineRoomInfo& Room : Rooms)
	{
		if (!Room.RoomId.IsEmpty() && Room.RoomId.Equals(Target, ESearchCase::IgnoreCase))
		{
			if (!Room.ConnectEndpoint.IsEmpty())
			{
				Target = Room.ConnectEndpoint.TrimStartAndEnd();
			}
			if (ResolvedRoomName.IsEmpty())
			{
				ResolvedRoomName = Room.RoomName;
			}
			if (ResolvedRelay.IsEmpty())
			{
				ResolvedRelay = ResolveWsRelayUrl(Room.WsRelayUrl);
			}
			break;
		}
	}

	Target.RemoveFromStart(TEXT("http://"), ESearchCase::IgnoreCase);
	Target.RemoveFromStart(TEXT("https://"), ESearchCase::IgnoreCase);
	Target.ReplaceInline(TEXT(" "), TEXT(""));
	while (Target.EndsWith(TEXT("/")))
	{
		Target.LeftChopInline(1);
	}
	if (Target.Equals(TEXT("localhost"), ESearchCase::IgnoreCase))
	{
		Target = TEXT("127.0.0.1");
	}
	else if (Target.StartsWith(TEXT("localhost:"), ESearchCase::IgnoreCase))
	{
		Target = TEXT("127.0.0.1") + Target.RightChop(9);
	}

	if (Target.IsEmpty())
	{
		SetStatus(TEXT("Online room has no valid connect endpoint."), true);
		return false;
	}

	if (!Target.Contains(TEXT(":")))
	{
		Target = FString::Printf(TEXT("%s:%d"), *Target, UKWLanSubsystem::GamePort);
	}

	StopRoomHeartbeat();
	if (UKWLanSubsystem* Lan = UKWLanSubsystem::Get(PC))
	{
		Lan->StopDiscovery();
		Lan->StopHostBeacon();
		Lan->bReturnToLanTab = false;
	}

	// Save reconnect state BEFORE ClientTravel so disconnects can 1-click reconnect to exact hero
	LastOnlineEndpoint = Target;
	LastOnlineRoomName = ResolvedRoomName.IsEmpty() ? Target : ResolvedRoomName;
	LastWsRelayUrl = ResolvedRelay;
	PendingClassId = ClassId;
	PendingPreferredTeam = PreferredTeam;
	bHasActiveReconnectSession = true;
	bOnlineSessionActive = true;
	bHostingListenRoom = false;
	bReturnToOnlineTab = false;
	bIsConnecting = true;

	const bool bSpectate = (PreferredTeam == 2);
	const FString TeamStr = bSpectate ? TEXT("spectator") : (PreferredTeam == 0 ? TEXT("red") : (PreferredTeam == 1 ? TEXT("blue") : TEXT("auto")));
	const FString SafeName = SanitizeUrlOptionValue(LocalPlayerName);
	const FString SafePlayerId = SanitizeUrlOptionValue(PersistentPlayerId);

	FString Url = FString::Printf(
		TEXT("%s?KWOnline=1?KWPlayerId=%s?KWPlayerClass=%s?KWTeam=%s?KWName=%s"),
		*Target,
		*SafePlayerId,
		*ClassId.ToString(),
		*TeamStr,
		*SafeName);

	if (bSpectate)
	{
		Url += TEXT("?KWSpectator=1");
	}
	if (!ResolvedRelay.IsEmpty())
	{
		Url += FString::Printf(TEXT("?KWRelay=%s"), *SanitizeUrlOptionValue(ResolvedRelay));
	}

	SetStatus(FString::Printf(TEXT("%s %s (%s)..."),
		bSpectate ? TEXT("Spectating") : TEXT("Connecting to"),
		*LastOnlineRoomName,
		*Target));

	PC->ClientTravel(Url, ETravelType::TRAVEL_Absolute);
	return true;
}

bool UKWOnlineSubsystem::SpectateOnlineMatch(APlayerController* PC, const FString& EndpointOrRoomId, const FString& RoomName, const FString& WsRelayUrl)
{
	return JoinOnlineMatch(PC, EndpointOrRoomId, PendingClassId, 2, RoomName, WsRelayUrl);
}

bool UKWOnlineSubsystem::HasReconnectSession() const
{
	return bHasActiveReconnectSession && !LastOnlineEndpoint.IsEmpty();
}

FString UKWOnlineSubsystem::GetReconnectSummary() const
{
	if (!HasReconnectSession())
	{
		return FString();
	}
	if (!LastOnlineRoomName.IsEmpty() && LastOnlineRoomName != LastOnlineEndpoint)
	{
		return FString::Printf(TEXT("%s (%s)"), *LastOnlineRoomName, *LastOnlineEndpoint);
	}
	return LastOnlineEndpoint;
}

bool UKWOnlineSubsystem::ReconnectToLastMatch(APlayerController* PC)
{
	if (!HasReconnectSession() || !PC)
	{
		return false;
	}
	const FString Endpoint = LastOnlineEndpoint;
	const FString RoomName = LastOnlineRoomName;
	const FString Relay = LastWsRelayUrl;
	SetStatus(FString::Printf(TEXT("Reconnecting to %s..."), *GetReconnectSummary()));
	return JoinOnlineMatch(PC, Endpoint, PendingClassId, PendingPreferredTeam, RoomName, Relay);
}

void UKWOnlineSubsystem::ClearReconnectSession()
{
	bHasActiveReconnectSession = false;
	bOnlineSessionActive = false;
	LastOnlineEndpoint.Reset();
	LastOnlineRoomName.Reset();
	LastWsRelayUrl.Reset();
}

void UKWOnlineSubsystem::MarkMatchEndedCleanly()
{
	ClearReconnectSession();
	bIsConnecting = false;
	if (!IsRunningDedicatedServer() && bHostingListenRoom)
	{
		bHostingListenRoom = false;
		StopRoomHeartbeat();
	}
}

void UKWOnlineSubsystem::NotifyEnteredMainMenu()
{
	bIsConnecting = false;
	bOnlineSessionActive = false;
	bHasDoneInitialMenuPoll = false;
	MenuPollAccumulator = 0.f;

	if (bHostingListenRoom)
	{
		bHostingListenRoom = false;
		StopRoomHeartbeat();
	}
}

void UKWOnlineSubsystem::StartRoomHeartbeat(const FString& InRoomId, const FString& InRoomName, const FString& InEndpoint, const FString& InMapName, int32 InTeamSize, int32 InKillLimit, bool bInFillBots, bool bInDedicated, const FString& InitialPhase)
{
	ActiveRoomId = InRoomId.TrimStartAndEnd();
	if (ActiveRoomId.IsEmpty())
	{
		ActiveRoomId = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower).Left(12);
	}
	ActiveRoomName = InRoomName.TrimStartAndEnd();
	if (ActiveRoomName.IsEmpty())
	{
		ActiveRoomName = FString::Printf(TEXT("%s's Arena"), *LocalPlayerName);
	}
	ActiveEndpoint = InEndpoint.TrimStartAndEnd();
	ActiveMapName = InMapName.TrimStartAndEnd().IsEmpty() ? TEXT("L_Arena") : InMapName.TrimStartAndEnd();
	ActiveTeamSize = FMath::Clamp(InTeamSize, 1, 5);
	ActiveKillLimit = FMath::Max(1, InKillLimit);
	ActivePlayerCount = bInDedicated ? 0 : 1;
	ActiveMaxPlayers = ActiveTeamSize * 2;
	bActiveFillBots = bInFillBots;
	bActiveDedicated = bInDedicated;
	ActivePhase = InitialPhase.TrimStartAndEnd().IsEmpty() ? TEXT("LOBBY") : InitialPhase.TrimStartAndEnd().ToUpper();
	bHeartbeatActive = true;

	if (!HeartbeatTicker.IsValid())
	{
		HeartbeatTicker = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UKWOnlineSubsystem::TickRoomHeartbeat),
			RoomHeartbeatIntervalSeconds);
	}

	if (bInDedicated)
	{
		SendRoomRegister();
	}
	else
	{
		SendRoomHeartbeatOnce();
	}

	UE_LOG(LogKachiWars, Display, TEXT("KWONLINE: Room heartbeat started id=%s name=%s endpoint=%s dedicated=%d phase=%s"),
		*ActiveRoomId, *ActiveRoomName, *ActiveEndpoint, bActiveDedicated ? 1 : 0, *ActivePhase);
}

void UKWOnlineSubsystem::UpdateRoomHeartbeatStats(int32 InPlayerCount, int32 InMaxPlayers, const FString& InPhase, int32 InTeamSize, int32 InKillLimit)
{
	const FString CleanPhase = InPhase.TrimStartAndEnd().IsEmpty() ? ActivePhase : InPhase.TrimStartAndEnd().ToUpper();
	const int32 NewPlayerCount = FMath::Max(0, InPlayerCount);
	const int32 NewMaxPlayers = FMath::Max(2, InMaxPlayers);
	const int32 NewTeamSize = InTeamSize > 0 ? FMath::Clamp(InTeamSize, 1, 5) : ActiveTeamSize;
	const int32 NewKillLimit = InKillLimit > 0 ? FMath::Max(1, InKillLimit) : ActiveKillLimit;

	const bool bPhaseChanged = (CleanPhase != ActivePhase);
	const bool bStatsChanged = bPhaseChanged || (NewPlayerCount != ActivePlayerCount) || (NewTeamSize != ActiveTeamSize) || (NewKillLimit != ActiveKillLimit);

	ActivePlayerCount = NewPlayerCount;
	ActiveMaxPlayers = NewMaxPlayers;
	ActivePhase = CleanPhase;
	ActiveTeamSize = NewTeamSize;
	ActiveKillLimit = NewKillLimit;

	if (bHeartbeatActive && bStatsChanged)
	{
		const double Now = FPlatformTime::Seconds();
		if (bPhaseChanged || (Now - LastHeartbeatSentTime) >= 1.5)
		{
			SendRoomHeartbeatOnce();
		}
	}
}

void UKWOnlineSubsystem::StopRoomHeartbeat()
{
	if (HeartbeatTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HeartbeatTicker);
		HeartbeatTicker.Reset();
	}

	const bool bWasActive = bHeartbeatActive;
	const FString RoomIdCopy = ActiveRoomId;

	bHeartbeatActive = false;
	ActiveRoomId.Reset();
	ActiveEndpoint.Reset();

	if (bWasActive && !RoomIdCopy.IsEmpty())
	{
		SendRoomDelete(RoomIdCopy);
	}
}

bool UKWOnlineSubsystem::TickRoomHeartbeat(float DeltaTime)
{
	if (!bHeartbeatActive)
	{
		return false;
	}
	SendRoomHeartbeatOnce();
	return true;
}

void UKWOnlineSubsystem::SendRoomRegister()
{
	if (!bHeartbeatActive || ActiveRoomId.IsEmpty() || IsEngineExitRequested())
	{
		return;
	}

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("roomId"), ActiveRoomId);
	BodyObj->SetStringField(TEXT("roomName"), ActiveRoomName);
	BodyObj->SetStringField(TEXT("hostName"), LocalPlayerName);
	BodyObj->SetStringField(TEXT("connectEndpoint"), ActiveEndpoint);
	BodyObj->SetStringField(TEXT("mapName"), ActiveMapName);
	BodyObj->SetNumberField(TEXT("teamSize"), ActiveTeamSize);
	BodyObj->SetNumberField(TEXT("killLimit"), ActiveKillLimit);
	BodyObj->SetNumberField(TEXT("playerCount"), ActivePlayerCount);
	BodyObj->SetNumberField(TEXT("maxPlayers"), ActiveMaxPlayers);
	BodyObj->SetStringField(TEXT("phase"), ActivePhase);
	BodyObj->SetStringField(TEXT("hostClassId"), PendingClassId.ToString());
	BodyObj->SetNumberField(TEXT("protocolVersion"), OnlineProtocolVersion);
	BodyObj->SetBoolField(TEXT("isDedicated"), bActiveDedicated);
	BodyObj->SetBoolField(TEXT("fillBots"), bActiveFillBots);

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/api/rooms/register"), *ServerApiUrl));
	Req->SetVerb(TEXT("POST"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetContentAsString(SerializeJsonObject(BodyObj));
	Req->SetTimeout(6.0f);

	LastHeartbeatSentTime = FPlatformTime::Seconds();
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	Req->OnProcessRequestComplete().BindLambda([WeakThis](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		UKWOnlineSubsystem* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		if (Self->HeartbeatRequest == Request)
		{
			Self->HeartbeatRequest.Reset();
		}
		const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
		if (!bSucceeded || Code < 200 || Code >= 300)
		{
			UE_LOG(LogKachiWars, Verbose, TEXT("KWONLINE: room register HTTP %d"), Code);
		}
	});

	HeartbeatRequest = Req;
	Req->ProcessRequest();
}

void UKWOnlineSubsystem::SendRoomHeartbeatOnce()
{
	if (!bHeartbeatActive || ActiveRoomId.IsEmpty() || IsEngineExitRequested())
	{
		return;
	}

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("roomId"), ActiveRoomId);
	BodyObj->SetStringField(TEXT("roomName"), ActiveRoomName);
	BodyObj->SetStringField(TEXT("hostName"), LocalPlayerName);
	BodyObj->SetStringField(TEXT("connectEndpoint"), ActiveEndpoint);
	BodyObj->SetStringField(TEXT("mapName"), ActiveMapName);
	BodyObj->SetNumberField(TEXT("teamSize"), ActiveTeamSize);
	BodyObj->SetNumberField(TEXT("killLimit"), ActiveKillLimit);
	BodyObj->SetNumberField(TEXT("playerCount"), ActivePlayerCount);
	BodyObj->SetNumberField(TEXT("maxPlayers"), ActiveMaxPlayers);
	BodyObj->SetStringField(TEXT("phase"), ActivePhase);
	BodyObj->SetBoolField(TEXT("isDedicated"), bActiveDedicated);
	BodyObj->SetBoolField(TEXT("fillBots"), bActiveFillBots);
	BodyObj->SetNumberField(TEXT("protocolVersion"), OnlineProtocolVersion);

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/api/rooms/%s/heartbeat"), *ServerApiUrl, *ActiveRoomId));
	Req->SetVerb(TEXT("PUT"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetContentAsString(SerializeJsonObject(BodyObj));
	Req->SetTimeout(6.0f);

	LastHeartbeatSentTime = FPlatformTime::Seconds();
	TWeakObjectPtr<UKWOnlineSubsystem> WeakThis(this);
	Req->OnProcessRequestComplete().BindLambda([WeakThis](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		UKWOnlineSubsystem* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		if (Self->HeartbeatRequest == Request)
		{
			Self->HeartbeatRequest.Reset();
		}
		const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
		if (bSucceeded && Code == 404 && Self->bHeartbeatActive)
		{
			// Registry server restarted or pruned the room — re-register automatically
			Self->SendRoomRegister();
		}
	});

	HeartbeatRequest = Req;
	Req->ProcessRequest();
}

void UKWOnlineSubsystem::SendRoomDelete(const FString& RoomIdToDelete)
{
	if (RoomIdToDelete.IsEmpty() || (IsEngineExitRequested() && !FModuleManager::Get().IsModuleLoaded(TEXT("HTTP"))))
	{
		return;
	}

	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/api/rooms/%s"), *ServerApiUrl, *RoomIdToDelete));
	Req->SetVerb(TEXT("DELETE"));
	Req->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Req->SetTimeout(4.0f);
	Req->ProcessRequest();
}

void UKWOnlineSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (!bOnlineSessionActive && !bIsConnecting)
	{
		return;
	}

	bIsConnecting = false;
	bOnlineSessionActive = false;
	bReturnToOnlineTab = true;

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UKWLanSubsystem* Lan = GI->GetSubsystem<UKWLanSubsystem>())
		{
			Lan->bReturnToLanTab = false;
		}
	}

	FString Friendly;
	switch (FailureType)
	{
	case ENetworkFailure::NetChecksumMismatch:
		bHasActiveReconnectSession = false;
		Friendly = TEXT("BUILD MISMATCH with Online Server — update Kachi Wars to the matching build!");
		break;
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer:
		bHasActiveReconnectSession = false;
		Friendly = TEXT("VERSION MISMATCH with Online Server — update Kachi Wars to the latest release.");
		break;
	case ENetworkFailure::ConnectionTimeout:
	case ENetworkFailure::PendingConnectionFailure:
		// Keep bHasActiveReconnectSession = true so user can 1-click RECONNECT
		Friendly = FString::Printf(TEXT("TIMED OUT joining %s — click RECONNECT to retry."), *LastOnlineEndpoint);
		break;
	case ENetworkFailure::ConnectionLost:
		// Keep bHasActiveReconnectSession = true so user can 1-click RECONNECT to their exact hero
		Friendly = TEXT("DISCONNECTED from Online Server — click RECONNECT to rejoin your hero!");
		break;
	default:
		Friendly = FString::Printf(TEXT("Online connection failed (%s): %s — click RECONNECT to retry."),
			ENetworkFailure::ToString(FailureType), *ErrorString.Left(96));
		break;
	}

	SetStatus(Friendly, true);
}

void UKWOnlineSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (!bOnlineSessionActive && !bIsConnecting)
	{
		return;
	}

	bIsConnecting = false;
	bOnlineSessionActive = false;
	bReturnToOnlineTab = true;

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UKWLanSubsystem* Lan = GI->GetSubsystem<UKWLanSubsystem>())
		{
			Lan->bReturnToLanTab = false;
		}
	}

	SetStatus(FString::Printf(TEXT("Online travel failed (%s): %s — click RECONNECT to retry."),
		ETravelFailure::ToString(FailureType), *ErrorString.Left(96)), true);
}
