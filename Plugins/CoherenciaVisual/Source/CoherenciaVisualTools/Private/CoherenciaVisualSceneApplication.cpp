#include "CoherenciaVisualSceneApplication.h"

#include "CoherenciaVisualLightingController.h"
#include "CoherenciaVisualNiagaraController.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "CoherenciaVisualSceneApplication"

FText CoherenciaVisualScene::Apply(const FCoherenciaVisualProfile& Profile, const UWorld* World,
	FCoherenciaVisualLightingController& Lighting, FCoherenciaVisualNiagaraController& Niagara)
{
	const bool bLights = Lighting.HasIncluded();
	const bool bVfx = Niagara.HasIncluded();
	if (!bLights && !bVfx)
	{
		return LOCTEXT("NoTargets", "Marca las luces o los efectos que quieres actualizar.");
	}

	FText Error;
	if ((bLights && !Lighting.ValidateApply(Profile, World, Error)) || (bVfx && !Niagara.ValidateApply(Profile, World, Error)))
	{
		return FText::Format(LOCTEXT("SceneRejected", "No se realizaron cambios. {0}"), Error);
	}
	if (!bLights)
	{
		return Niagara.Apply(Profile, World).Message;
	}
	if (!bVfx)
	{
		return Lighting.Apply(Profile, World);
	}

	const FScopedTransaction Transaction(LOCTEXT("SceneTransaction", "Aplicar perfil a la escena"));
	// Verify the Niagara writes first so that a rejected override cannot leave lights modified.
	const FCoherenciaNiagaraOperation Vfx = Niagara.Apply(Profile, World, false);
	if (!Vfx.bSuccess)
	{
		return FText::Format(LOCTEXT("LightsSkipped", "La iluminación quedó intacta. {0}"), Vfx.Message);
	}
	if (!Lighting.ValidateApply(Profile, World, Error))
	{
		return FText::Format(LOCTEXT("LightFailure", "Operación parcial. {0} No se aplicó la iluminación. {1}"), Vfx.Message, Error);
	}
	return FText::Format(LOCTEXT("SceneReport", "{0} {1}"), Lighting.Apply(Profile, World, false), Vfx.Message);
}

#undef LOCTEXT_NAMESPACE
