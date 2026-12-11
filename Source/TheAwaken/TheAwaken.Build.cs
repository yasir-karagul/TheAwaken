// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class TheAwaken : ModuleRules
{
	public TheAwaken(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine",
			"InputCore", "EnhancedInput",
			"GameplayAbilities", "GameplayTasks",
			"GameplayTags", "DeveloperSettings",
			"Json", "JsonUtilities",
			"GameplayMessageRuntime",
			"NetCore",          // FFastArraySerializer, push model (FS_InventoryEntryList)
			"PhysicsCore",  // UPhysicalMaterial (DA_GroundTypeMap bake and property)
			"LevelSequence", "MovieScene",  // Doc R17: ULevelSequencePlayer, ALevelSequenceActor, ULevelSequence
			"UMG", "Slate", "SlateCore", "CommonUI",   // Doc B16: the widget base classes sit in public headers (cover, bridge, failure dialogue)
			"CommonInput",      // Doc B17: FUIInputConfig and the input mode types used by the screens
			"Niagara",          // Doc R15: UNiagaraSystem, UNiagaraComponent, UNiagaraFunctionLibrary (VFX framework)
			"Landscape",        // Doc B01 (BD36): ALandscapeProxy is real ground for building pieces
			"AIModule", "NavigationSystem",                 // Doc B12: AAIController, AI Perception, path following, the nav mesh
			"StateTreeModule", "GameplayStateTreeModule"    // Doc B12 §14: StateTree tasks, conditions and UStateTreeAIComponent
		});
		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry" });   // Camera guide step 1: DA_ScreenEffectMapping data check
		PrivateDependencyModuleNames.Add("MoviePlayer");   // Doc B16: the engine-level loading screen of the MoviePlayer bridge
		PrivateDependencyModuleNames.AddRange(new string[] { "RHI", "RenderCore" });   // FIX-6: the ShadersReady gate reads the PSO precache counters

		// Doc B17 (settings framework, guide Step 1.2 and 13.x): the monitor list (FDisplayMetrics), the DLSS and
		// frame generation capability checks, and the audio output device subsystem. DLSSBlueprint and
		// StreamlineDLSSGBlueprint belong to the NVIDIA plugins: enable them in TheAwaken.uproject first.
		PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore", "AudioMixer" });

		// Integration change (see Implementation Guide/INTEGRATION_CHANGES_Mohamed.md): the two NVIDIA modules are added only
		// when their plugin is enabled in TheAwaken.uproject, because UBT stops the build on a module it cannot find (or on a module
		// of a plugin that is not enabled). AwakenGameUserSettings.cpp already checks the headers with __has_include, so without the
		// plugins DLSS / frame generation simply report "not supported".
		if(IsProjectPluginEnabled(Target, "DLSS")){
			PrivateDependencyModuleNames.Add("DLSSBlueprint");
		}
		if(IsProjectPluginEnabled(Target, "StreamlineDLSSG")){
			PrivateDependencyModuleNames.Add("StreamlineDLSSGBlueprint");
		}

		// K11 (Doc B05 step 11, player authentication): the EOS SDK for both store providers (EOS Connect ID tokens), and Steamworks for the
		// Steam ticket and licence check. Each is compiled in only when its plugin is enabled in TheAwaken.uproject; without it the provider
		// fails closed (AWAKEN_WITH_EOS / AWAKEN_WITH_STEAMWORKS = 0).
		bool withEos = IsProjectPluginEnabled(Target, "EOSShared");
		if(withEos){
			PrivateDependencyModuleNames.AddRange(new string[] { "EOSSDK", "EOSShared" });
		}
		PublicDefinitions.Add("AWAKEN_WITH_EOS=" + (withEos ? "1" : "0"));
		bool withSteam = Target.Platform == UnrealTargetPlatform.Win64 && IsProjectPluginEnabled(Target, "SteamShared");
		if(withSteam){
			PrivateDependencyModuleNames.Add("SteamShared");
			AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
		}
		PublicDefinitions.Add("AWAKEN_WITH_STEAMWORKS=" + (withSteam ? "1" : "0"));

		// Doc R17 (Cinematic guide step 1): the editor test helpers of the tier 2 test. Editor builds only, so shipping and server builds never see it.
		if(Target.bBuildEditor){
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}

	// Integration change: true when TheAwaken.uproject lists the plugin as enabled.
	private static bool IsProjectPluginEnabled(ReadOnlyTargetRules Target, string pluginName)
	{
		if(Target.ProjectFile == null){
			return false;
		}
		ProjectDescriptor project = ProjectDescriptor.FromFile(Target.ProjectFile);
		if(project.Plugins == null){
			return false;
		}
		foreach(PluginReferenceDescriptor plugin in project.Plugins){
			if(plugin.bEnabled && string.Equals(plugin.Name, pluginName, System.StringComparison.OrdinalIgnoreCase)){
				return true;
			}
		}
		return false;
	}
}