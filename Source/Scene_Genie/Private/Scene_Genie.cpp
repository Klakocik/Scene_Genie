// Copyright Epic Games, Inc. All Rights Reserved.

#include "Scene_Genie.h"
#include "Scene_GenieStyle.h"
#include "Scene_GenieCommands.h"
#include "LevelEditor.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "ToolMenus.h"
#include "SSceneGeniePanel.h"

static const FName SceneGenieTabName("SceneGenie");

#define LOCTEXT_NAMESPACE "FScene_GenieModule"

void FScene_GenieModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	
	FScene_GenieStyle::Initialize();
	FScene_GenieStyle::ReloadTextures();

	FScene_GenieCommands::Register();
	
	PluginCommands = MakeShareable(new FUICommandList);

	PluginCommands->MapAction(
		FScene_GenieCommands::Get().OpenPluginWindow,
		FExecuteAction::CreateRaw(this, &FScene_GenieModule::PluginButtonClicked),
		FCanExecuteAction());

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FScene_GenieModule::RegisterMenus));
	
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(SceneGenieTabName, FOnSpawnTab::CreateRaw(this, &FScene_GenieModule::OnSpawnPluginTab))
		.SetDisplayName(LOCTEXT("FSceneGenieTabTitle", "Scene Genie"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);
}

void FScene_GenieModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.

	UToolMenus::UnRegisterStartupCallback(this);

	UToolMenus::UnregisterOwner(this);

	FScene_GenieStyle::Shutdown();

	FScene_GenieCommands::Unregister();

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(SceneGenieTabName);
}

TSharedRef<SDockTab> FScene_GenieModule::OnSpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SSceneGeniePanel)
		];
}

void FScene_GenieModule::PluginButtonClicked()
{
	FGlobalTabmanager::Get()->TryInvokeTab(SceneGenieTabName);
}

void FScene_GenieModule::RegisterMenus()
{
	// Owner will be used for cleanup in call to UToolMenus::UnregisterOwner
	FToolMenuOwnerScoped OwnerScoped(this);

	{
		UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
		{
			FToolMenuSection& Section = Menu->FindOrAddSection("WindowLayout");
			Section.AddMenuEntryWithCommandList(FScene_GenieCommands::Get().OpenPluginWindow, PluginCommands);
		}
	}
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FScene_GenieModule, Scene_Genie)