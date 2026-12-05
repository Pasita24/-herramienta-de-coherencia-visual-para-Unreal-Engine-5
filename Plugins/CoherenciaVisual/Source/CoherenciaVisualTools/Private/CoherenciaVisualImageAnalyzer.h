#pragma once

#include "ImageCore.h"

struct FCoherenciaVisualProfile;

struct FCoherenciaVisualPaletteColor
{
	FLinearColor Color;
	float Proportion = 0.0f;
};

struct FCoherenciaVisualAnalysis
{
	TArray<FCoherenciaVisualPaletteColor> Palette;
	float MeanLuminance = 0.0f;
	float MeanSaturation = 0.0f;

	// Apply only the proposed fields. A single-color reference preserves Secondary.
	void ApplyTo(FCoherenciaVisualProfile& Profile) const;
};

namespace CoherenciaVisualImage
{
	// Expects one slice of BGRA8 sRGB. Returns an empty palette when no visible pixels exist.
	FCoherenciaVisualAnalysis Analyze(const FImage& Image);
}
