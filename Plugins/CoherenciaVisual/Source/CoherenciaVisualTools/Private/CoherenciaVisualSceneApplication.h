#pragma once

#include "Internationalization/Text.h"

class FCoherenciaVisualLightingController;
class FCoherenciaVisualNiagaraController;
class UWorld;
struct FCoherenciaVisualProfile;

namespace CoherenciaVisualScene
{
	FText Apply(const FCoherenciaVisualProfile& Profile, const UWorld* World,
		FCoherenciaVisualLightingController& Lighting, FCoherenciaVisualNiagaraController& Niagara);
}
