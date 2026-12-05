// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Framework/Commands/Commands.h"
#include "CoherenciaVisualToolsStyle.h"

class FCoherenciaVisualToolsCommands : public TCommands<FCoherenciaVisualToolsCommands>
{
public:

	FCoherenciaVisualToolsCommands()
		: TCommands<FCoherenciaVisualToolsCommands>(TEXT("CoherenciaVisualTools"), NSLOCTEXT("Contexts", "CoherenciaVisualTools", "CoherenciaVisualTools Plugin"), NAME_None, FCoherenciaVisualToolsStyle::GetStyleSetName())
	{
	}

	// TCommands<> interface
	virtual void RegisterCommands() override;

public:
	TSharedPtr< FUICommandInfo > OpenPluginWindow;
};