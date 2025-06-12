// Copyright Epic Games, Inc. All Rights Reserved.

#include "Scene_Genie.h"
#include "Scene_GenieStyle.h"
#include "Scene_GenieCommands.h"
#include "LevelEditor.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "ToolMenus.h"

static const FName Scene_GenieTabName("Scene_Genie");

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
	
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(Scene_GenieTabName, FOnSpawnTab::CreateRaw(this, &FScene_GenieModule::OnSpawnPluginTab))
		.SetDisplayName(LOCTEXT("FScene_GenieTabTitle", "Scene_Genie"))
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

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(Scene_GenieTabName);
}

TSharedRef<SDockTab> FScene_GenieModule::OnSpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs)
{
	FText WidgetText = FText::Format(
		LOCTEXT("WindowWidgetText", "Add code to {0} in {1} to override this window's contents"),
		FText::FromString(TEXT("FScene_GenieModule::OnSpawnPluginTab")),
		FText::FromString(TEXT("Scene_Genie.cpp"))
		);

	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			// Put your tab content here!
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(WidgetText)
			]
		];
}

void FScene_GenieModule::PluginButtonClicked()
{
	FGlobalTabmanager::Get()->TryInvokeTab(Scene_GenieTabName);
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

	{
		UToolMenu* ToolbarMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar");
		{
			FToolMenuSection& Section = ToolbarMenu->FindOrAddSection("PluginTools");
			{
				FToolMenuEntry& Entry = Section.AddEntry(FToolMenuEntry::InitToolBarButton(FScene_GenieCommands::Get().OpenPluginWindow));
				Entry.SetCommandList(PluginCommands);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FScene_GenieModule, Scene_Genie)