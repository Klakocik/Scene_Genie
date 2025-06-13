// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Framework/Commands/Commands.h"
#include "Scene_GenieStyle.h"

class FScene_GenieCommands : public TCommands<FScene_GenieCommands>
{
public:

	FScene_GenieCommands()
		: TCommands<FScene_GenieCommands>(TEXT("SceneGenie"), NSLOCTEXT("Contexts", "SceneGenie", "Scene Genie Plugin"), NAME_None, FScene_GenieStyle::GetStyleSetName())
	{
	}

	// TCommands<> interface
	virtual void RegisterCommands() override;

public:
	TSharedPtr< FUICommandInfo > OpenPluginWindow;
};