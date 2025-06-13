// Copyright Epic Games, Inc. All Rights Reserved.

#include "Scene_GenieCommands.h"

#define LOCTEXT_NAMESPACE "FScene_GenieModule"

void FScene_GenieCommands::RegisterCommands()
{
	UI_COMMAND(OpenPluginWindow, "Scene Genie", "Bring up Scene Genie window", EUserInterfaceActionType::Button, FInputChord());
}

#undef LOCTEXT_NAMESPACE
