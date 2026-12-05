// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoherenciaVisualToolsCommands.h"

#define LOCTEXT_NAMESPACE "FCoherenciaVisualToolsModule"

void FCoherenciaVisualToolsCommands::RegisterCommands()
{
	UI_COMMAND(OpenPluginWindow, "CoherenciaVisual", "Open the CoherenciaVisual window", EUserInterfaceActionType::Button, FInputChord());
}

#undef LOCTEXT_NAMESPACE
