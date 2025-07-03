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
#include "SceneGenieData.h"
#include "ThumbnailRendering/ThumbnailManager.h"
#include "AssetThumbnail.h"

static const FName SceneGenieTabName("SceneGenie");

#define LOCTEXT_NAMESPACE "FScene_GenieModule"

// Initialize static thumbnail pool
TSharedPtr<FAssetThumbnailPool> FScene_GenieModule::SharedThumbnailPool = nullptr;

void FScene_GenieModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	
	FScene_GenieStyle::Initialize();
	FScene_GenieStyle::ReloadTextures();

	FScene_GenieCommands::Register();
	
	// Initialize LLM Service
	ULLMService::Initialize();
	
	// Initialize shared thumbnail pool for enhanced performance
	if (!SharedThumbnailPool.IsValid())
	{
		// Create a larger pool for better performance with 512 thumbnails
		// Allow 0.01 seconds per frame for thumbnail processing
		// Allow up to 5 real-time thumbnails per frame
		SharedThumbnailPool = MakeShared<FAssetThumbnailPool>(512, 0.01, 5);
		
		// Register for thumbnail events
		if (SharedThumbnailPool.IsValid())
		{
			ThumbnailRenderedHandle = SharedThumbnailPool->OnThumbnailRendered().AddRaw(this, &FScene_GenieModule::OnThumbnailRendered);
			ThumbnailRenderFailedHandle = SharedThumbnailPool->OnThumbnailRenderFailed().AddRaw(this, &FScene_GenieModule::OnThumbnailRenderFailed);
		}
	}
	
	// Load API keys from settings
	LoadApiKeys();
	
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

	// Unregister thumbnail events
	if (SharedThumbnailPool.IsValid())
	{
		if (ThumbnailRenderedHandle.IsValid())
		{
			SharedThumbnailPool->OnThumbnailRendered().Remove(ThumbnailRenderedHandle);
		}
		if (ThumbnailRenderFailedHandle.IsValid())
		{
			SharedThumbnailPool->OnThumbnailRenderFailed().Remove(ThumbnailRenderFailedHandle);
		}
	}

	// Clean up shared thumbnail pool
	SharedThumbnailPool.Reset();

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

TSharedPtr<FAssetThumbnailPool> FScene_GenieModule::GetSharedThumbnailPool()
{
	if (!SharedThumbnailPool.IsValid())
	{
		// Create shared pool if not already created
		SharedThumbnailPool = MakeShared<FAssetThumbnailPool>(512, 0.01, 5);
	}
	return SharedThumbnailPool;
}

FScene_GenieModule& FScene_GenieModule::Get()
{
	return FModuleManager::LoadModuleChecked<FScene_GenieModule>("Scene_Genie");
}

void FScene_GenieModule::OnThumbnailRendered(const FAssetData& AssetData)
{
	// Handle thumbnail rendered event
	UE_LOG(LogTemp, VeryVerbose, TEXT("Scene Genie: Thumbnail rendered for asset: %s"), *AssetData.AssetName.ToString());
}

void FScene_GenieModule::OnThumbnailRenderFailed(const FAssetData& AssetData)
{
	// Handle thumbnail render failure
	UE_LOG(LogTemp, Warning, TEXT("Scene Genie: Thumbnail render failed for asset: %s"), *AssetData.AssetName.ToString());
}

void FScene_GenieModule::SetProviderApiKey(ELLMProvider Provider, const FString& ApiKey)
{
	// Set the API key in the LLM service
	ULLMService::SetApiKey(Provider, ApiKey);
	
	// Save to settings
	SaveApiKeys();
}

FString FScene_GenieModule::GetProviderApiKey(ELLMProvider Provider) const
{
	return ULLMService::GetApiKey(Provider);
}

void FScene_GenieModule::LoadApiKeys()
{
	// Load API keys from environment variables
	FString AnthropicApiKey = FPlatformMisc::GetEnvironmentVariable(TEXT("ANTHROPIC_API_KEY"));
	FString OpenAIApiKey = FPlatformMisc::GetEnvironmentVariable(TEXT("OPENAI_API_KEY"));
	FString GoogleApiKey = FPlatformMisc::GetEnvironmentVariable(TEXT("GOOGLE_API_KEY"));
	
	// Set API keys, with fallback to empty string if env var not found
	ULLMService::SetApiKey(ELLMProvider::Anthropic, AnthropicApiKey);
	ULLMService::SetApiKey(ELLMProvider::OpenAI, OpenAIApiKey);
	ULLMService::SetApiKey(ELLMProvider::Google, GoogleApiKey);
	
	// Log status of API keys (in development only, remove in production)
	UE_LOG(LogTemp, Display, TEXT("Loaded API keys from environment variables:"));
	UE_LOG(LogTemp, Display, TEXT("  Anthropic: %s"), AnthropicApiKey.IsEmpty() ? TEXT("Not found") : TEXT("Found"));
	UE_LOG(LogTemp, Display, TEXT("  OpenAI: %s"), OpenAIApiKey.IsEmpty() ? TEXT("Not found") : TEXT("Found"));
	UE_LOG(LogTemp, Display, TEXT("  Google: %s"), GoogleApiKey.IsEmpty() ? TEXT("Not found") : TEXT("Found"));
}

void FScene_GenieModule::SaveApiKeys()
{
	// In production, save keys to secure storage or plugin settings
	// Example:
	// GConfig->SetString(TEXT("SceneGenie"), TEXT("AnthropicApiKey"), *ULLMService::GetApiKey(ELLMProvider::Anthropic), GEngineIni);
	// GConfig->Flush(false, GEngineIni);
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FScene_GenieModule, Scene_Genie)