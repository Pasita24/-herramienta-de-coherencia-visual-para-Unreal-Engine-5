#include "CoherenciaVisualLightingController.h"

#include "CoherenciaVisualProfile.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "LevelUtils.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "CoherenciaVisualLighting"

namespace
{
	constexpr ECoherenciaLight Roles[] = {ECoherenciaLight::Main, ECoherenciaLight::Ambient};

	ULightComponentBase* FindComponent(ECoherenciaLight Role, AActor* Actor)
	{
		if (!IsValid(Actor) || Actor->IsActorBeingDestroyed())
		{
			return nullptr;
		}
		if (Role == ECoherenciaLight::Main)
		{
			const ADirectionalLight* Light = Cast<ADirectionalLight>(Actor);
			return Light ? Light->GetComponent() : nullptr;
		}
		const ASkyLight* Light = Cast<ASkyLight>(Actor);
		return Light ? Light->GetLightComponent() : nullptr;
	}

	FCoherenciaLightValues Read(const ULightComponentBase& Component)
	{
		return {Component.LightColor, Component.Intensity};
	}

	FText GetEditBlock(const ULightComponentBase& Component)
	{
		if (Component.Mobility == EComponentMobility::Static || !Component.IsRegistered())
		{
			return LOCTEXT("UnavailableComponent", "El componente es estático o no está registrado. Revisa su configuración en Detalles.");
		}
		if (FLevelUtils::IsLevelLocked(Component.GetOwner()->GetLevel()))
		{
			return LOCTEXT("LevelLocked", "El nivel de esta luz está bloqueado.");
		}
		return FText::GetEmpty();
	}

	void Write(ULightComponentBase& Component, const FCoherenciaLightValues& Values)
	{
		Component.SetFlags(RF_Transactional);
		Component.Modify();
		if (ULightComponent* Direct = Cast<ULightComponent>(&Component))
		{
			Direct->SetLightFColor(Values.Color);
			Direct->SetIntensity(Values.Intensity);
		}
		else
		{
			USkyLightComponent& Ambient = *CastChecked<USkyLightComponent>(&Component);
			// The Sky Light setter takes linear color and encodes it to sRGB internally.
			Ambient.SetLightColor(FLinearColor(Values.Color));
			Ambient.SetIntensity(Values.Intensity);
		}
	}

	struct FCoherenciaLightChange
	{
		ULightComponentBase* Component;
		FCoherenciaLightValues Before;
		FCoherenciaLightValues After;
	};
}

UWorld* FCoherenciaVisualLightingController::GetEditableWorld()
{
	if (!GEditor || GEditor->PlayWorld || GEditor->IsPlaySessionInProgress())
	{
		return nullptr;
	}
	UWorld* World = GEditor->GetEditorWorldContext().World();
	return World && World->WorldType == EWorldType::Editor ? World : nullptr;
}

FText FCoherenciaVisualLightingController::Bind(ECoherenciaLight Role, AActor* Actor, const UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Editor)
	{
		return LOCTEXT("EditWorld", "Abre un nivel en modo Edición para operar sobre sus luces.");
	}
	ULightComponentBase* Component = FindComponent(Role, Actor);
	if (!IsValid(Component) || Actor->GetWorld() != World || Component->GetOwner() != Actor)
	{
		return Role == ECoherenciaLight::Main
			? LOCTEXT("SelectDirectional", "Selecciona una sola Directional Light del nivel en el World Outliner.")
			: LOCTEXT("SelectAmbient", "Selecciona una sola Sky Light del nivel en el World Outliner.");
	}

	FBinding& Slot = Binding(Role);
	FText Message = FText::Format(LOCTEXT("Bound", "{0} vinculada correctamente."), FText::FromString(Actor->GetActorLabel()));
	if (Slot.Component.Get() != Component && Slot.Component.IsValid())
	{
		const FSnapshot* Previous = Snapshots.Find(Slot.Component);
		if (Previous && !(Read(*Slot.Component.Get()) == Previous->Original))
		{
			Message = FText::Format(LOCTEXT("Replaced", "{0} La luz anterior conserva sus cambios. Vuelve a vincularla para restaurarla."), Message);
		}
	}
	Slot = {Actor, Component, true};
	return Message;
}

FText FCoherenciaVisualLightingController::Unbind(ECoherenciaLight Role)
{
	FBinding& Slot = Binding(Role);
	bool bHasChanges = false;
	if (ULightComponentBase* Component = Slot.Component.Get())
	{
		const FSnapshot* Snapshot = Snapshots.Find(Slot.Component);
		bHasChanges = Snapshot && !(Read(*Component) == Snapshot->Original);
	}
	Slot = {};
	return bHasChanges
		? LOCTEXT("UnboundHistory", "Luz desvinculada. Vuelve a vincular el mismo actor si quieres restaurar sus valores originales.")
		: LOCTEXT("Unbound", "Luz desvinculada.");
}

bool FCoherenciaVisualLightingController::HasBinding(ECoherenciaLight Role) const
{
	return !Binding(Role).Actor.IsExplicitlyNull();
}

bool FCoherenciaVisualLightingController::IsIncluded(ECoherenciaLight Role) const
{
	return Binding(Role).bIncluded;
}

void FCoherenciaVisualLightingController::SetIncluded(ECoherenciaLight Role, bool bIncluded)
{
	Binding(Role).bIncluded = bIncluded;
}

ULightComponentBase* FCoherenciaVisualLightingController::Resolve(ECoherenciaLight Role, const UWorld* World) const
{
	const FBinding& Slot = Binding(Role);
	AActor* Actor = Slot.Actor.Get();
	ULightComponentBase* Component = Slot.Component.Get();
	if (!World || World->WorldType != EWorldType::Editor || !Actor || !Component || Actor->GetWorld() != World
		|| Component->GetOwner() != Actor || FindComponent(Role, Actor) != Component)
	{
		return nullptr;
	}
	return Component;
}

FCoherenciaLightValues FCoherenciaVisualLightingController::Propose(ECoherenciaLight Role, ULightComponentBase& Component, const FCoherenciaVisualProfile& Profile) const
{
	const FSnapshot* Snapshot = Snapshots.Find(Binding(Role).Component);
	const float Base = Snapshot ? Snapshot->Original.Intensity : Component.Intensity;
	const float Factor = FMath::Clamp(Profile.LightingIntensity, 0.0f, FCoherenciaVisualProfile::MaxIntensity);
	const FLinearColor& Color = Role == ECoherenciaLight::Main ? Profile.Primary : Profile.Secondary;
	return {Color.ToFColor(true), Base * Factor};
}

FCoherenciaLightPreview FCoherenciaVisualLightingController::Describe(ECoherenciaLight Role, const FCoherenciaVisualProfile& Profile, const UWorld* World) const
{
	FCoherenciaLightPreview View;
	View.Name = LOCTEXT("NoActor", "Sin actor vinculado");
	View.State = LOCTEXT("NotLinked", "Selecciona un actor en el World Outliner y vincúlalo.");
	if (!HasBinding(Role))
	{
		return View;
	}

	if (AActor* Actor = Binding(Role).Actor.Get())
	{
		View.Name = FText::FromString(Actor->GetActorLabel());
	}
	ULightComponentBase* Component = Resolve(Role, World);
	if (!Component)
	{
		View.State = World ? LOCTEXT("MissingActor", "El actor o el componente vinculado ya no está disponible en el nivel activo.")
			: LOCTEXT("EditingPaused", "Controles de iluminación disponibles en modo Edición.");
		return View;
	}

	View.Current = Read(*Component);
	View.Proposed = Propose(Role, *Component, Profile);
	const FSnapshot* Snapshot = Snapshots.Find(Binding(Role).Component);
	View.State = GetEditBlock(*Component);
	if (View.State.IsEmpty())
	{
		View.State = Snapshot && !(View.Current.GetValue() == Snapshot->Original)
			? LOCTEXT("PendingRestore", "Vinculada · valores originales disponibles para restaurar.")
			: LOCTEXT("Linked", "Vinculada.");
	}
	return View;
}

bool FCoherenciaVisualLightingController::CanApply(const UWorld* World) const
{
	bool bAny = false;
	for (const ECoherenciaLight Role : Roles)
	{
		if (IsIncluded(Role))
		{
			const ULightComponentBase* Component = Resolve(Role, World);
			if (!Component || !GetEditBlock(*Component).IsEmpty())
			{
				return false;
			}
			bAny = true;
		}
	}
	return bAny;
}

bool FCoherenciaVisualLightingController::HasIncluded() const
{
	return IsIncluded(ECoherenciaLight::Main) || IsIncluded(ECoherenciaLight::Ambient);
}

bool FCoherenciaVisualLightingController::ValidateApply(const FCoherenciaVisualProfile& Profile, const UWorld* World, FText& OutError) const
{
	if (!CanApply(World))
	{
		OutError = LOCTEXT("CannotApply", "Revisa las luces marcadas. Hay una vinculación sin acceso de edición o no se marcó ninguna luz.");
		return false;
	}
	for (const ECoherenciaLight Role : Roles)
	{
		if (IsIncluded(Role))
		{
			const float Intensity = Propose(Role, *Resolve(Role, World), Profile).Intensity;
			if (!FMath::IsFinite(Intensity) || Intensity < 0.0f)
			{
				OutError = LOCTEXT("BadIntensity", "La intensidad propuesta está fuera del rango admitido.");
				return false;
			}
		}
	}
	return true;
}

bool FCoherenciaVisualLightingController::CanRestore(const UWorld* World) const
{
	for (const ECoherenciaLight Role : Roles)
	{
		const ULightComponentBase* Component = Resolve(Role, World);
		const FSnapshot* Snapshot = Snapshots.Find(Binding(Role).Component);
		if (Component && Snapshot && GetEditBlock(*Component).IsEmpty() && !(Read(*Component) == Snapshot->Original))
		{
			return true;
		}
	}
	return false;
}

bool FCoherenciaVisualLightingController::RestoreOverwritesEdits(const UWorld* World) const
{
	for (const ECoherenciaLight Role : Roles)
	{
		const ULightComponentBase* Component = Resolve(Role, World);
		const FSnapshot* Snapshot = Snapshots.Find(Binding(Role).Component);
		if (Component && Snapshot && GetEditBlock(*Component).IsEmpty())
		{
			const FCoherenciaLightValues Current = Read(*Component);
			if ((Current.Color != Snapshot->Original.Color && Current.Color != Snapshot->LastApplied.Color)
				|| (Current.Intensity != Snapshot->Original.Intensity && Current.Intensity != Snapshot->LastApplied.Intensity))
			{
				return true;
			}
		}
	}
	return false;
}

FText FCoherenciaVisualLightingController::Apply(const FCoherenciaVisualProfile& Profile, const UWorld* World, bool bOwnTransaction)
{
	FText Error;
	if (!ValidateApply(Profile, World, Error))
	{
		return Error;
	}

	TArray<FCoherenciaLightChange, TInlineAllocator<2>> Changes;
	for (const ECoherenciaLight Role : Roles)
	{
		if (IsIncluded(Role))
		{
			ULightComponentBase* Component = Resolve(Role, World);
			const FCoherenciaLightValues Before = Read(*Component);
			const FCoherenciaLightValues After = Propose(Role, *Component, Profile);
			if (!(Before == After))
			{
				Changes.Add({Component, Before, After});
			}
		}
	}

	if (Changes.IsEmpty())
	{
		return LOCTEXT("NoChanges", "No se realizaron cambios.");
	}
	const FScopedTransaction Transaction(LOCTEXT("ApplyTransaction", "Aplicar perfil de Coherencia Visual a iluminación"), bOwnTransaction);
	for (const FCoherenciaLightChange& Change : Changes)
	{
		FSnapshot* Snapshot = Snapshots.Find(Change.Component);
		if (!Snapshot)
		{
			Snapshot = &Snapshots.Add(Change.Component, {Change.Before, Change.After});
		}
		Write(*Change.Component, Change.After);
		Snapshot->LastApplied = Change.After;
	}
	return LOCTEXT("Applied", "Perfil aplicado a la iluminación.");
}

FText FCoherenciaVisualLightingController::Restore(const UWorld* World, bool bAllowOverwrite)
{
	if (!bAllowOverwrite && RestoreOverwritesEdits(World))
	{
		return LOCTEXT("OverwriteRequired", "Confirma la restauración para reemplazar los cambios posteriores.");
	}

	TArray<FCoherenciaLightChange, TInlineAllocator<2>> Changes;
	bool bSkipped = false;
	for (const ECoherenciaLight Role : Roles)
	{
		ULightComponentBase* Component = Resolve(Role, World);
		const FSnapshot* Snapshot = Snapshots.Find(Binding(Role).Component);
		if (Snapshot)
		{
			if (!Component || !GetEditBlock(*Component).IsEmpty())
			{
				bSkipped = true;
			}
			else if (!(Read(*Component) == Snapshot->Original))
			{
				Changes.Add({Component, Read(*Component), Snapshot->Original});
			}
		}
	}

	if (Changes.IsEmpty())
	{
		return LOCTEXT("NoRestore", "No hay cambios restaurables en las luces vinculadas disponibles.");
	}
	const FScopedTransaction Transaction(LOCTEXT("RestoreTransaction", "Restaurar iluminación anterior en Coherencia Visual"));
	for (const FCoherenciaLightChange& Change : Changes)
	{
		Write(*Change.Component, Change.After);
		// Preserve both snapshots so Undo/Redo and rebinding can still recover the original values.
	}
	return bSkipped ? LOCTEXT("PartialRestore", "Se restauraron las luces disponibles. Otra vinculación ya no admite cambios.")
		: LOCTEXT("Restored", "Valores de iluminación restaurados.");
}

#undef LOCTEXT_NAMESPACE
