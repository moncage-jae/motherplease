// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class kumamaru : ModuleRules
{
	public kumamaru(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore",
			"MediaAssets",
			"LevelSequence",
			"MovieScene",
			"GameplayCameras",
			"DeveloperSettings"
		});

		PublicIncludePaths.Add(ModuleDirectory);	//"Data/...", "Input/..."처럼 모듈 기준 경로로 include

		PrivateDependencyModuleNames.AddRange(new string[] { });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
