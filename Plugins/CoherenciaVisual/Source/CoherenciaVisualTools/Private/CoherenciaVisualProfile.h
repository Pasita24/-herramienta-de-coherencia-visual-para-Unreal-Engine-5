#pragma once

#include "Math/Color.h"
#include "Math/UnrealMathUtility.h"

// A profile belongs to one open tab. It has no references to editor objects.
struct FCoherenciaVisualProfile
{
	static constexpr float MinIntensity = 0.0f;
	static constexpr float MaxIntensity = 4.0f;

	FLinearColor Primary = FLinearColor(0.22f, 0.40f, 0.60f);
	FLinearColor Secondary = FLinearColor(0.57f, 0.65f, 0.71f);
	float LightingIntensity = 1.0f;
	float VfxIntensity = 1.0f;
	bool bLinkVfxColor = false;

	FLinearColor GetVfxColor() const { return bLinkVfxColor ? Primary : IndependentVfxColor; }

	void SetVfxColor(FLinearColor Color)
	{
		if (!bLinkVfxColor)
		{
			IndependentVfxColor = Color;
		}
	}

private:
	// Keep the artist's independent choice when switching the link off again.
	FLinearColor IndependentVfxColor = FLinearColor(0.32f, 0.52f, 0.58f);
};
