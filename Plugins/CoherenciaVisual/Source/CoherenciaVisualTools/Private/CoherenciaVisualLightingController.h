#pragma once

#include "Containers/Map.h"
#include "Internationalization/Text.h"
#include "Math/Color.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class ULightComponentBase;
class UWorld;
struct FCoherenciaVisualProfile;

enum class ECoherenciaLight : uint8 { Main, Ambient };

struct FCoherenciaLightValues
{
	FColor Color = FColor::White;
	float Intensity = 0.0f;

	bool operator==(const FCoherenciaLightValues& Other) const
	{
		return Color == Other.Color && Intensity == Other.Intensity;
	}
};

struct FCoherenciaLightPreview
{
	FText Name;
	FText State;
	TOptional<FCoherenciaLightValues> Current;
	TOptional<FCoherenciaLightValues> Proposed;
};

// Owned by the editor module. Weak references never keep levels or actors alive.
class FCoherenciaVisualLightingController
{
public:
	static UWorld* GetEditableWorld();

	FText Bind(ECoherenciaLight Role, AActor* Actor, const UWorld* World);
	FText Unbind(ECoherenciaLight Role);
	bool HasBinding(ECoherenciaLight Role) const;
	bool IsIncluded(ECoherenciaLight Role) const;
	void SetIncluded(ECoherenciaLight Role, bool bIncluded);
	FCoherenciaLightPreview Describe(ECoherenciaLight Role, const FCoherenciaVisualProfile& Profile, const UWorld* World) const;

	bool CanApply(const UWorld* World) const;
	bool HasIncluded() const;
	bool ValidateApply(const FCoherenciaVisualProfile& Profile, const UWorld* World, FText& OutError) const;
	bool CanRestore(const UWorld* World) const;
	bool RestoreOverwritesEdits(const UWorld* World) const;
	FText Apply(const FCoherenciaVisualProfile& Profile, const UWorld* World, bool bOwnTransaction = true);
	FText Restore(const UWorld* World, bool bAllowOverwrite);

private:
	struct FBinding
	{
		TWeakObjectPtr<AActor> Actor;
		TWeakObjectPtr<ULightComponentBase> Component;
		bool bIncluded = false;
	};

	struct FSnapshot
	{
		FCoherenciaLightValues Original;
		FCoherenciaLightValues LastApplied;
	};

	const FBinding& Binding(ECoherenciaLight Role) const { return Bindings[static_cast<int32>(Role)]; }
	FBinding& Binding(ECoherenciaLight Role) { return Bindings[static_cast<int32>(Role)]; }
	ULightComponentBase* Resolve(ECoherenciaLight Role, const UWorld* World) const;
	FCoherenciaLightValues Propose(ECoherenciaLight Role, ULightComponentBase& Component, const FCoherenciaVisualProfile& Profile) const;

	FBinding Bindings[2];
	TMap<TWeakObjectPtr<ULightComponentBase>, FSnapshot> Snapshots;
};
