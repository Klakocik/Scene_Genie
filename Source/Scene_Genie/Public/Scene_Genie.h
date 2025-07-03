// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "SceneGenieData.h"
#include "AssetThumbnail.h"

class FToolBarBuilder;
class FMenuBuilder;

class FScene_GenieModule : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	
	/** This function will be bound to Command (by default it will bring up plugin window) */
	void PluginButtonClicked();
	
	/** Set API key for a specific LLM provider */
	void SetProviderApiKey(ELLMProvider Provider, const FString& ApiKey);
	
	/** Get API key for a specific LLM provider */
	FString GetProviderApiKey(ELLMProvider Provider) const;
	
	/** Get shared thumbnail pool for efficient thumbnail management */
	static TSharedPtr<FAssetThumbnailPool> GetSharedThumbnailPool();
	
	/** Get the module instance */
	static FScene_GenieModule& Get();
	
	/** Load API keys from settings */
	void LoadApiKeys();
	
	/** Save API keys to settings */
	void SaveApiKeys();
	
private:

	void RegisterMenus();

	TSharedRef<class SDockTab> OnSpawnPluginTab(const class FSpawnTabArgs& SpawnTabArgs);

	/** Thumbnail event handlers */
	void OnThumbnailRendered(const FAssetData& AssetData);
	void OnThumbnailRenderFailed(const FAssetData& AssetData);

private:
	TSharedPtr<class FUICommandList> PluginCommands;
	
	/** Shared thumbnail pool for all plugin windows */
	static TSharedPtr<FAssetThumbnailPool> SharedThumbnailPool;
	
	/** Event handlers for thumbnail events */
	FDelegateHandle ThumbnailRenderedHandle;
	FDelegateHandle ThumbnailRenderFailedHandle;
};
