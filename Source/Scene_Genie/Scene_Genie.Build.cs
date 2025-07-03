// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Scene_Genie : ModuleRules
{
	public Scene_Genie(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicIncludePaths.AddRange(
			new string[] {
				// ... add public include paths required here ...
			}
			);
				
		
		PrivateIncludePaths.AddRange(
			new string[] {
				// ... add other private include paths required here ...
			}
			);
			
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"UnrealEd",
				"EditorStyle",
				"Projects",
				"HTTP",
				"Json",
				"JsonUtilities",
				"AssetRegistry",
				"LevelSequence",
				"Niagara",
				"MovieScene",
				"AudioEditor",
				"Landscape",
				"ImageWrapper",
				"RenderCore",
				"RHI",
				"Renderer",
				"PropertyEditor",
				"SequencerWidgets",
				"ContentBrowser",       // For content browser integration
				"AssetTools"            // For asset tools integration
				// ... add other public dependencies that you statically link with here ...
			}
			);
			
		
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"InputCore",
				"EditorFramework",
				"ToolMenus",
				"LevelEditor",
				"EditorWidgets",
				"ToolWidgets",
				"AppFramework"          // For enhanced UI components
				// ... add private dependencies that you statically link with here ...	
			}
			);
		
		
		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
				// ... add any modules that your module loads dynamically here ...
			}
			);
	}
}
