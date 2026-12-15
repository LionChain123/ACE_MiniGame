// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ACE_MiniGame : ModuleRules
{
	public ACE_MiniGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"CommonUI",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "GameplayTasks", "NavigationSystem", "SlateCore" });

		PublicIncludePaths.AddRange(new string[] {
			"ACE_MiniGame",
			"ACE_MiniGame/Variant_Platforming",
			"ACE_MiniGame/Variant_Platforming/Animation",
			"ACE_MiniGame/Variant_Combat",
			"ACE_MiniGame/Variant_Combat/AI",
			"ACE_MiniGame/Variant_Combat/Animation",
			"ACE_MiniGame/Variant_Combat/Gameplay",
			"ACE_MiniGame/Variant_Combat/Interfaces",
			"ACE_MiniGame/Variant_Combat/UI",
			"ACE_MiniGame/Variant_SideScrolling",
			"ACE_MiniGame/Variant_SideScrolling/AI",
			"ACE_MiniGame/Variant_SideScrolling/Gameplay",
			"ACE_MiniGame/Variant_SideScrolling/Interfaces",
			"ACE_MiniGame/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
