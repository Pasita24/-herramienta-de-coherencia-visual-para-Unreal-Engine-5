// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoherenciaVisualToolsStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "Framework/Application/SlateApplication.h"
#include "Slate/SlateGameResources.h"
#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyleMacros.h"

#define RootToContentDir Style->RootToContentDir

TSharedPtr<FSlateStyleSet> FCoherenciaVisualToolsStyle::StyleInstance = nullptr;

void FCoherenciaVisualToolsStyle::Initialize()
{
	if (!StyleInstance.IsValid())
	{
		StyleInstance = Create();
		FSlateStyleRegistry::RegisterSlateStyle(*StyleInstance);
	}
}

void FCoherenciaVisualToolsStyle::Shutdown()
{
	FSlateStyleRegistry::UnRegisterSlateStyle(*StyleInstance);
	ensure(StyleInstance.IsUnique());
	StyleInstance.Reset();
}

FName FCoherenciaVisualToolsStyle::GetStyleSetName()
{
	static FName StyleSetName(TEXT("CoherenciaVisualToolsStyle"));
	return StyleSetName;
}

const FVector2D Icon16x16(16.0f, 16.0f);
const FVector2D Icon20x20(20.0f, 20.0f);

TSharedRef< FSlateStyleSet > FCoherenciaVisualToolsStyle::Create()
{
	TSharedRef< FSlateStyleSet > Style = MakeShareable(new FSlateStyleSet("CoherenciaVisualToolsStyle"));
	Style->SetContentRoot(IPluginManager::Get().FindPlugin("CoherenciaVisual")->GetBaseDir() / TEXT("Resources"));

	Style->Set("CoherenciaVisualTools.OpenPluginWindow", new IMAGE_BRUSH_SVG(TEXT("PlaceholderButtonIcon"), Icon20x20));

	return Style;
}

void FCoherenciaVisualToolsStyle::ReloadTextures()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().GetRenderer()->ReloadTextureResources();
	}
}

const ISlateStyle& FCoherenciaVisualToolsStyle::Get()
{
	return *StyleInstance;
}
