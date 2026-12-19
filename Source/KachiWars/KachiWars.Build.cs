// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class KachiWars : ModuleRules
{
	public KachiWars(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"Niagara",
			"UMG",
			"Slate",
			"SlateCore",
			// Kachi Wars gameplay framework (Moba/**): Gameplay Ability System + LAN discovery/networking
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"Sockets",
			"Networking"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"ApplicationCore",	// FPlatformApplicationMisc::ClipboardPaste for Online Server URL box
			"RenderCore",	// GGameThreadTime / GRenderThreadTime for the KWMatch perf log
			"RHI",			// RHIGetGPUFrameCycles
			"HTTP",			// GitHub OTA version check + Online Server Lobby API
			"Json",			// Parse ota-manifest.json, GitHub Releases API & Online Lobby JSON
			"ProceduralMeshComponent"	// sword trail ribbon (KWWeaponTrailComponent)
		});

		// desktop clients join online rooms through the server's WebSocket-to-UDP relay (KWWsUdpBridge);
		// the browser build has its own relay inside SocketSubsystemWasm
		if (!Target.Platform.ToString().Contains("Wasm"))
		{
			PrivateDependencyModuleNames.Add("WebSockets");
		}

		PublicIncludePaths.AddRange(new string[] {
			"KachiWars",
			"KachiWars/Moba",
			"KachiWars/Variant_Strategy",
			"KachiWars/Variant_Strategy/UI",
			"KachiWars/Variant_TwinStick",
			"KachiWars/Variant_TwinStick/AI",
			"KachiWars/Variant_TwinStick/Gameplay",
			"KachiWars/Variant_TwinStick/UI"
		});
	}
}
