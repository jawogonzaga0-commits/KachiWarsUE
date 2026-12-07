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
			"RenderCore",	// GGameThreadTime / GRenderThreadTime for the KWMatch perf log
			"RHI",			// RHIGetGPUFrameCycles
			"HTTP",			// GitHub OTA version check + streaming release auto-download
			"Json"			// Parse ota-manifest.json & GitHub Releases API JSON
		});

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
