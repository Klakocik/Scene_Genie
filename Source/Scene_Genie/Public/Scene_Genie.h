// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "SceneGenieData.h"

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
	
	/** Load API keys from settings */
	void LoadApiKeys();
	
	/** Save API keys to settings */
	void SaveApiKeys();
	
private:

	void RegisterMenus();

	TSharedRef<class SDockTab> OnSpawnPluginTab(const class FSpawnTabArgs& SpawnTabArgs);

private:
	TSharedPtr<class FUICommandList> PluginCommands;
};
