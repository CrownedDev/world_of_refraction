// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class world_of_refraction : ModuleRules
{
	public world_of_refraction(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		// AIModule: ACombatAIController's base class (AAIController). Combat AI
		// decisions still live in UAIDecisionManager — the controller is only a
		// possession host so engine control queries (IsPlayerControlled /
		// IsBotControlled) report the truth.
		// CommonUI + CommonInput: both ship in the CommonUI plugin, and both are
		// needed here — CommonUI for UCommonActivatableWidget and the widget
		// stacks, CommonInput for FUIInputConfig / ECommonInputMode, which
		// GetDesiredInputConfig overrides return by value.
		// GameplayAbilities + GameplayTasks: the GAS migration (Design/GASMigration.md), from
		// stage 2's attribute sets and ability system component on (B-041).
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Niagara", "UMG", "MotionWarping", "NetCore", "GameplayTags", "AIModule", "CommonUI", "CommonInput", "LevelSequence", "MovieScene", "GameplayAbilities", "GameplayTasks" });

		// ProceduralMeshComponent: the battle transition's shards are cut at runtime (B-500).
		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry", "ProceduralMeshComponent" });

		// S-109: the hitch log counts PSO precompiles in flight (PipelineStateCache).
		PrivateDependencyModuleNames.Add("RHI");

		// Uncomment if you are using Slate UI
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// B-233: online sessions (host, find, join). The Null subsystem (LAN) until EOS is configured (Q-233).
		// B-234b: CoreOnline for FUniqueNetIdWrapper (the host order's player ids).
		PrivateDependencyModuleNames.AddRange(new string[] { "OnlineSubsystem", "OnlineSubsystemUtils", "CoreOnline" });

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
