#include "CoherenciaVisualNiagaraController.h"

#include "CoherenciaVisualProfile.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "LevelUtils.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "CoherenciaVisualNiagara"

namespace
{
	const FNiagaraVariableBase& ColorParameter()
	{
		static const FNiagaraVariableBase Key(FNiagaraTypeDefinition::GetColorDef(), TEXT("User.CV_Color"));
		return Key;
	}

	const FNiagaraVariableBase& IntensityParameter()
	{
		static const FNiagaraVariableBase Key(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.CV_Intensity"));
		return Key;
	}

	bool IsFinite(const FCoherenciaNiagaraValues& Values)
	{
		return FMath::IsFinite(Values.Color.R) && FMath::IsFinite(Values.Color.G)
			&& FMath::IsFinite(Values.Color.B) && FMath::IsFinite(Values.Color.A) && FMath::IsFinite(Values.Intensity);
	}

	// Inherited values may change when the artist edits system defaults. Match the
	// ownership of each value and only compare bytes for explicit instance overrides.
	bool SameOverrides(const FCoherenciaNiagaraValues& A, const FCoherenciaNiagaraValues& B)
	{
		return A.bColorOverride == B.bColorOverride && A.bIntensityOverride == B.bIntensityOverride
			&& (!A.bColorOverride || A.Color == B.Color) && (!A.bIntensityOverride || A.Intensity == B.Intensity);
	}

	FCoherenciaNiagaraValues Propose(const FCoherenciaVisualProfile& Profile, const FCoherenciaNiagaraValues& Current)
	{
		FCoherenciaNiagaraValues Result = Current;
		Result.Color = Profile.GetVfxColor();
		Result.Color.A = Current.Color.A;
		Result.Intensity = Profile.VfxIntensity;

		// Leave matching inherited values inherited; only override parameters that change.
		Result.bColorOverride |= Result.Color != Current.Color;
		Result.bIntensityOverride |= Result.Intensity != Current.Intensity;
		return Result;
	}

	struct FEffectChange
	{
		FCoherenciaVisualNiagaraController::FEffect Component;
		TWeakObjectPtr<UNiagaraSystem> System;
		FText Name;
		FCoherenciaNiagaraValues Before;
		FCoherenciaNiagaraValues After;
	};

	bool Write(const FEffectChange& Change, const FCoherenciaNiagaraValues& Values, const UWorld* World)
	{
		UNiagaraComponent* Component = Change.Component.Get();
		UNiagaraSystem* System = Change.System.Get();
		if (!Component || !System || Component->GetAsset() != System
			|| !FCoherenciaVisualNiagaraController::GetCompatibility(Component, World).IsEmpty())
		{
			return false;
		}

		FCoherenciaNiagaraValues Current;
		if (!FCoherenciaVisualNiagaraController::Read(*Component, Current))
		{
			return false;
		}
		if (!SameOverrides(Current, Values))
		{
			Component->SetFlags(RF_Transactional);
			Component->Modify();
			const bool bRemoveColor = !Values.bColorOverride && Current.bColorOverride;
			const bool bRemoveIntensity = !Values.bIntensityOverride && Current.bIntensityOverride;
			const bool bReactivate = (bRemoveColor || bRemoveIntensity) && Component->IsActive();

			if (Values.bColorOverride && (!Current.bColorOverride || Values.Color != Current.Color))
			{
				Component->SetVariableLinearColor(ColorParameter().GetName(), Values.Color);
			}
			if (Values.bIntensityOverride && (!Current.bIntensityOverride || Values.Intensity != Current.Intensity))
			{
				Component->SetVariableFloat(IntensityParameter().GetName(), Values.Intensity);
			}
			if (bRemoveColor)
			{
				Component->RemoveParameterOverride(ColorParameter());
			}
			if (bRemoveIntensity)
			{
				Component->RemoveParameterOverride(IntensityParameter());
			}
			// Native override removal rebuilds this component's parameter store and
			// destroys its simulation instance. Keep previously active effects running.
			if (bReactivate)
			{
				Component->Activate(true);
			}
		}

		return FCoherenciaVisualNiagaraController::Read(*Component, Current) && SameOverrides(Current, Values);
	}

	FCoherenciaNiagaraOperation Execute(const TArray<FEffectChange>& Changes, const UWorld* World, const FText& Title, bool bOwnTransaction)
	{
		if (Changes.IsEmpty())
		{
			return {LOCTEXT("NoChanges", "VFX: no se realizaron cambios."), true};
		}

		FScopedTransaction Transaction(Title, bOwnTransaction);
		for (int32 Index = 0; Index < Changes.Num(); ++Index)
		{
			if (!Write(Changes[Index], Changes[Index].After, World))
			{
				TArray<FText> Unrestored;
				for (int32 Rollback = Index; Rollback >= 0; --Rollback)
				{
					if (!Write(Changes[Rollback], Changes[Rollback].Before, World))
					{
						Unrestored.Add(Changes[Rollback].Name);
					}
				}
				if (Unrestored.IsEmpty())
				{
					if (bOwnTransaction)
					{
						Transaction.Cancel();
					}
					return {FText::Format(LOCTEXT("RolledBack", "VFX: falló la actualización de {0}; se recuperaron los valores anteriores."), Changes[Index].Name), false};
				}
				return {FText::Format(LOCTEXT("Partial", "VFX: operación interrumpida. Verifica estos componentes porque no se pudo confirmar su restauración: {0}."),
					FText::Join(FText::FromString(TEXT(", ")), Unrestored)), false};
			}
		}
		return {FText::Format(LOCTEXT("Written", "VFX: parámetros verificados en {0} componente(s)."), FText::AsNumber(Changes.Num())), true};
	}
}

FText FCoherenciaVisualNiagaraController::GetCompatibility(const UNiagaraComponent* Component, const UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Editor)
	{
		return LOCTEXT("EditingOnly", "Niagara está disponible en modo Edición.");
	}
	const AActor* Owner = IsValid(Component) ? Component->GetOwner() : nullptr;
	if (!IsValid(Owner) || Owner->IsActorBeingDestroyed() || Component->GetWorld() != World || Component->IsTemplate() || !Component->IsRegistered())
	{
		return LOCTEXT("InvalidComponent", "El componente Niagara no está disponible en el nivel activo.");
	}
	if (FLevelUtils::IsLevelLocked(Owner->GetLevel()))
	{
		return LOCTEXT("LockedLevel", "El nivel del efecto está bloqueado.");
	}
	const UNiagaraSystem* System = Component->GetAsset();
	if (!IsValid(System))
	{
		return LOCTEXT("NoAsset", "El componente no tiene un sistema Niagara asignado.");
	}
	const auto& Exposed = System->GetExposedParameters();
	const bool bColor = Exposed.IndexOf(ColorParameter()) != INDEX_NONE;
	const bool bIntensity = Exposed.IndexOf(IntensityParameter()) != INDEX_NONE;
	if (!bColor && !bIntensity)
	{
		return LOCTEXT("MissingBoth", "Se necesitan User.CV_Color (Linear Color) y User.CV_Intensity (Float).");
	}
	if (!bColor)
	{
		return LOCTEXT("MissingColor", "Se necesita User.CV_Color de tipo Linear Color.");
	}
	if (!bIntensity)
	{
		return LOCTEXT("MissingIntensity", "Se necesita User.CV_Intensity de tipo Float.");
	}
	FCoherenciaNiagaraValues Values;
	if (!Read(*Component, Values))
	{
		return LOCTEXT("ReadFailed", "No se pudieron leer los parámetros del componente. Revisa el sistema y sus valores.");
	}
	return FText::GetEmpty();
}

bool FCoherenciaVisualNiagaraController::Read(const UNiagaraComponent& Component, FCoherenciaNiagaraValues& Out)
{
	const auto& Store = Component.GetOverrideParameters();
	const TOptional<FLinearColor> Color = Store.GetParameterOptionalValue<FLinearColor>(ColorParameter());
	const TOptional<float> Intensity = Store.GetParameterOptionalValue<float>(IntensityParameter());
	if (!Color.IsSet() || !Intensity.IsSet())
	{
		return false;
	}
	Out = {Color.GetValue(), Intensity.GetValue(), Component.HasParameterOverride(ColorParameter()), Component.HasParameterOverride(IntensityParameter())};
	return IsFinite(Out);
}

const FCoherenciaVisualNiagaraController::FBinding* FCoherenciaVisualNiagaraController::Find(FEffect Component) const
{
	return Bindings.FindByPredicate([Component](const FBinding& Binding) { return Binding.Component.HasSameIndexAndSerialNumber(Component); });
}

FText FCoherenciaVisualNiagaraController::ValidateBinding(const FBinding& Binding, const UWorld* World)
{
	const UNiagaraComponent* Component = Binding.Component.Get();
	if (Component && Component->GetAsset() != Binding.System.Get())
	{
		return LOCTEXT("ChangedAsset", "El sistema asignado cambió. Desvincula el componente y vuelve a vincularlo.");
	}
	return GetCompatibility(Component, World);
}

const FCoherenciaVisualNiagaraController::FSnapshot* FCoherenciaVisualNiagaraController::FindSnapshot(const FBinding& Binding) const
{
	const FSnapshot* Snapshot = Snapshots.Find(Binding.Component);
	return Snapshot && Snapshot->System == Binding.System ? Snapshot : nullptr;
}

FText FCoherenciaVisualNiagaraController::Bind(UNiagaraComponent* Component, const UWorld* World)
{
	const FText Error = GetCompatibility(Component, World);
	if (!Error.IsEmpty())
	{
		return Error;
	}
	if (Find(Component))
	{
		return LOCTEXT("Duplicate", "El componente ya está en la lista de efectos vinculados.");
	}
	const FText Name = FText::Format(LOCTEXT("EffectName", "{0} / {1} / {2}"),
		FText::FromString(Component->GetOwner()->GetActorLabel()), FText::FromString(Component->GetName()),
		FText::FromString(Component->GetAsset()->GetName()));
	Bindings.Add({Component, Component->GetAsset(), Name});
	return LOCTEXT("Bound", "Efecto vinculado. Comprueba que su emisor o material utiliza ambos parámetros.");
}

FText FCoherenciaVisualNiagaraController::Unbind(FEffect Component)
{
	Bindings.RemoveAll([Component](const FBinding& Binding) { return Binding.Component.HasSameIndexAndSerialNumber(Component); });
	return LOCTEXT("Unbound", "Efecto desvinculado. Puedes volver a vincularlo para recuperar sus valores originales durante esta sesión.");
}

void FCoherenciaVisualNiagaraController::SetIncluded(FEffect Component, bool bIncluded)
{
	if (FBinding* Binding = Bindings.FindByPredicate([Component](const FBinding& Entry) { return Entry.Component.HasSameIndexAndSerialNumber(Component); }))
	{
		Binding->bIncluded = bIncluded;
	}
}

bool FCoherenciaVisualNiagaraController::IsIncluded(FEffect Component) const
{
	const FBinding* Binding = Find(Component);
	return Binding && Binding->bIncluded;
}

bool FCoherenciaVisualNiagaraController::HasIncluded() const
{
	return Bindings.ContainsByPredicate([](const FBinding& Binding) { return Binding.bIncluded; });
}

FText FCoherenciaVisualNiagaraController::Describe(FEffect Component, const FCoherenciaVisualProfile& Profile, const UWorld* World) const
{
	const FBinding* Binding = Find(Component);
	if (!Binding)
	{
		return FText::GetEmpty();
	}
	const FText Error = ValidateBinding(*Binding, World);
	if (!Error.IsEmpty())
	{
		return Error;
	}

	FCoherenciaNiagaraValues Current;
	Read(*Component.Get(), Current);
	const auto Format = [](const FCoherenciaNiagaraValues& Values)
	{
		return FText::Format(LOCTEXT("Values", "#{0} · factor {1}"),
			FText::FromString(Values.Color.ToFColor(true).ToHex().Left(6)), FText::AsNumber(Values.Intensity));
	};
	const FSnapshot* Snapshot = FindSnapshot(*Binding);
	const FText State = Snapshot && !SameOverrides(Current, Snapshot->Original)
		? LOCTEXT("CanRestore", "Vinculado · parámetros compatibles · restauración disponible.")
		: LOCTEXT("Compatible", "Vinculado · parámetros compatibles.");
	return FText::Format(LOCTEXT("Review", "{0}\nActual: {1}\nPropuesta: {2}"), State, Format(Current), Format(Propose(Profile, Current)));
}

bool FCoherenciaVisualNiagaraController::ValidateApply(const FCoherenciaVisualProfile& Profile, const UWorld* World, FText& OutError) const
{
	if (!HasIncluded())
	{
		OutError = LOCTEXT("NoTargets", "Marca al menos un efecto Niagara vinculado.");
		return false;
	}
	for (const FBinding& Binding : Bindings)
	{
		if (Binding.bIncluded)
		{
			const FText Error = ValidateBinding(Binding, World);
			if (!Error.IsEmpty())
			{
				OutError = FText::Format(LOCTEXT("TargetError", "{0}: {1}"), Binding.Name, Error);
				return false;
			}
			FCoherenciaNiagaraValues Current;
			Read(*Binding.Component.Get(), Current);
			const FCoherenciaNiagaraValues Proposed = Propose(Profile, Current);
			if (!IsFinite(Proposed) || Proposed.Intensity < FCoherenciaVisualProfile::MinIntensity || Proposed.Intensity > FCoherenciaVisualProfile::MaxIntensity)
			{
				OutError = LOCTEXT("OutOfRange", "Los parámetros propuestos de VFX no son válidos.");
				return false;
			}
		}
	}
	return true;
}

bool FCoherenciaVisualNiagaraController::CanRestore(const UWorld* World) const
{
	return Bindings.ContainsByPredicate([this, World](const FBinding& Binding)
	{
		const FSnapshot* Snapshot = FindSnapshot(Binding);
		FCoherenciaNiagaraValues Current;
		return Snapshot && ValidateBinding(Binding, World).IsEmpty() && Read(*Binding.Component.Get(), Current)
			&& !SameOverrides(Current, Snapshot->Original);
	});
}

bool FCoherenciaVisualNiagaraController::RestoreOverwritesEdits(const UWorld* World) const
{
	return Bindings.ContainsByPredicate([this, World](const FBinding& Binding)
	{
		const FSnapshot* Snapshot = FindSnapshot(Binding);
		FCoherenciaNiagaraValues Current;
		return Snapshot && ValidateBinding(Binding, World).IsEmpty() && Read(*Binding.Component.Get(), Current)
			&& !SameOverrides(Current, Snapshot->Original) && !SameOverrides(Current, Snapshot->LastApplied);
	});
}

FCoherenciaNiagaraOperation FCoherenciaVisualNiagaraController::Apply(const FCoherenciaVisualProfile& Profile, const UWorld* World, bool bOwnTransaction)
{
	FText Error;
	if (!ValidateApply(Profile, World, Error))
	{
		return {Error, false};
	}

	TArray<FEffectChange> Changes;
	for (const FBinding& Binding : Bindings)
	{
		if (Binding.bIncluded)
		{
			FCoherenciaNiagaraValues Before;
			Read(*Binding.Component.Get(), Before);
			const FCoherenciaNiagaraValues After = Propose(Profile, Before);
			if (!SameOverrides(Before, After))
			{
				Changes.Add({Binding.Component, Binding.System, Binding.Name, Before, After});
			}
		}
	}

	FCoherenciaNiagaraOperation Result = Execute(Changes, World, LOCTEXT("ApplyTransaction", "Aplicar perfil a VFX"), bOwnTransaction);
	// Also retain recovery data for any component still altered after a failed rollback.
	for (const FEffectChange& Change : Changes)
	{
		UNiagaraComponent* Component = Change.Component.Get();
		FCoherenciaNiagaraValues Current;
		if (Component && Component->GetAsset() == Change.System.Get() && Read(*Component, Current) && !SameOverrides(Current, Change.Before))
		{
			FSnapshot& Snapshot = Snapshots.FindOrAdd(Change.Component);
			if (Snapshot.System != Change.System)
			{
				Snapshot = {Change.System, Change.Before, Current};
			}
			Snapshot.LastApplied = Current;
		}
	}
	return Result;
}

FCoherenciaNiagaraOperation FCoherenciaVisualNiagaraController::Restore(const UWorld* World, bool bAllowOverwrite)
{
	if (!bAllowOverwrite && RestoreOverwritesEdits(World))
	{
		return {LOCTEXT("ConfirmRequired", "Confirma la restauración de VFX para reemplazar las ediciones posteriores."), false};
	}
	TArray<FEffectChange> Changes;
	TArray<FText> Skipped;
	for (const FBinding& Binding : Bindings)
	{
		if (const FSnapshot* Snapshot = FindSnapshot(Binding))
		{
			FCoherenciaNiagaraValues Current;
			if (!ValidateBinding(Binding, World).IsEmpty() || !Read(*Binding.Component.Get(), Current))
			{
				Skipped.Add(Binding.Name);
			}
			else if (!SameOverrides(Current, Snapshot->Original))
			{
				Changes.Add({Binding.Component, Binding.System, Binding.Name, Current, Snapshot->Original});
			}
		}
	}
	FCoherenciaNiagaraOperation Result = Execute(Changes, World, LOCTEXT("RestoreTransaction", "Restaurar parámetros Niagara de Coherencia Visual"), true);
	if (Result.bSuccess && !Changes.IsEmpty())
	{
		Result.Message = LOCTEXT("Restored", "VFX: se restauraron los valores de instancia y los parámetros heredados.");
	}
	if (!Skipped.IsEmpty())
	{
		Result.Message = FText::Format(LOCTEXT("Skipped", "{0} Componentes omitidos por no estar disponibles: {1}."),
			Result.Message, FText::Join(FText::FromString(TEXT(", ")), Skipped));
		Result.bSuccess = false;
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE
