#pragma once

#include "ImageCore.h"

namespace CoherenciaVisualImage
{
	// Returns false for cancellation or failure. Only failures populate OutError.
	bool SelectFile(const void* ParentWindow, FString& OutPath, FText& OutError);

	// On success OutImage holds sRGB BGRA8 pixels. On failure it is preserved.
	bool LoadFile(const FString& Path, FImage& OutImage, FText& OutError);
}
