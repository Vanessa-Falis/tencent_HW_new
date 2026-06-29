// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class tencent_HW_new : ModuleRules
{
	public tencent_HW_new(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"GameplayTasks",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"tencent_HW_new",
			"tencent_HW_new/Variant_Horror",
			"tencent_HW_new/Variant_Horror/UI",
			"tencent_HW_new/Variant_Shooter",
			"tencent_HW_new/Variant_Shooter/AI",
			"tencent_HW_new/Variant_Shooter/UI",
			"tencent_HW_new/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
