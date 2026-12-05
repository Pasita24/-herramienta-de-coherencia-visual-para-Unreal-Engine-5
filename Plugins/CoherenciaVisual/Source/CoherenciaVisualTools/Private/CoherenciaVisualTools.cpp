// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoherenciaVisualTools.h"
#include "CoherenciaVisualToolsStyle.h"
#include "CoherenciaVisualToolsCommands.h"
#include "LevelEditor.h"
#include "Widgets/Docking/SDockTab.h"
#include "SCoherenciaVisualPanel.h"
#include "CoherenciaVisualLightingController.h"
#include "CoherenciaVisualNiagaraController.h"
#include "ToolMenus.h"

static const FName CoherenciaVisualToolsTabName("CoherenciaVisualTools");

#define LOCTEXT_NAMESPACE "FCoherenciaVisualToolsModule"

void FCoherenciaVisualToolsModule::StartupModule()
{
	Lighting = MakeShared<FCoherenciaVisualLightingController>();
	Niagara = MakeShared<FCoherenciaVisualNiagaraController>();
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	
	FCoherenciaVisualToolsStyle::Initialize();
	FCoherenciaVisualToolsStyle::ReloadTextures();

	FCoherenciaVisualToolsCommands::Register();
	
	PluginCommands = MakeShareable(new FUICommandList);

	PluginCommands->MapAction(
		FCoherenciaVisualToolsCommands::Get().OpenPluginWindow,
		FExecuteAction::CreateRaw(this, &FCoherenciaVisualToolsModule::PluginButtonClicked),
		FCanExecuteAction());

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FCoherenciaVisualToolsModule::RegisterMenus));
	
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(CoherenciaVisualToolsTabName, FOnSpawnTab::CreateRaw(this, &FCoherenciaVisualToolsModule::OnSpawnPluginTab))
		.SetDisplayName(LOCTEXT("FCoherenciaVisualToolsTabTitle", "CoherenciaVisual"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);
}

void FCoherenciaVisualToolsModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.

	UToolMenus::UnRegisterStartupCallback(this);

	UToolMenus::UnregisterOwner(this);

	FCoherenciaVisualToolsStyle::Shutdown();

	FCoherenciaVisualToolsCommands::Unregister();

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(CoherenciaVisualToolsTabName);
	Lighting.Reset();
	Niagara.Reset();
}

TSharedRef<SDockTab> FCoherenciaVisualToolsModule::OnSpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SCoherenciaVisualPanel).LightingController(Lighting).NiagaraController(Niagara)
		];
}

void FCoherenciaVisualToolsModule::PluginButtonClicked()
{
	FGlobalTabmanager::Get()->TryInvokeTab(CoherenciaVisualToolsTabName);
}

void FCoherenciaVisualToolsModule::RegisterMenus()
{
	// Owner will be used for cleanup in call to UToolMenus::UnregisterOwner
	FToolMenuOwnerScoped OwnerScoped(this);

	{
		UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
		{
			FToolMenuSection& Section = Menu->FindOrAddSection("WindowLayout");
			Section.AddMenuEntryWithCommandList(FCoherenciaVisualToolsCommands::Get().OpenPluginWindow, PluginCommands);
		}
	}

	{
		UToolMenu* ToolbarMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar");
		{
			FToolMenuSection& Section = ToolbarMenu->FindOrAddSection("Settings");
			{
				FToolMenuEntry& Entry = Section.AddEntry(FToolMenuEntry::InitToolBarButton(FCoherenciaVisualToolsCommands::Get().OpenPluginWindow));
				Entry.SetCommandList(PluginCommands);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FCoherenciaVisualToolsModule, CoherenciaVisualTools)
