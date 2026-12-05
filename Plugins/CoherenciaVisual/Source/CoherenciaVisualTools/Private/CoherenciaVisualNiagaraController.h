#pragma once

#include "Containers/Map.h"
#include "Internationalization/Text.h"
#include "Math/Color.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UWorld;
struct FCoherenciaVisualProfile;

struct FCoherenciaNiagaraValues
{
	FLinearColor Color = FLinearColor::White;
	float Intensity = 1.0f;
	bool bColorOverride = false;
	bool bIntensityOverride = false;
};

struct FCoherenciaNiagaraOperation
{
	FText Message;
	bool bSuccess = false;
};

class FCoherenciaVisualNiagaraController
{
public:
	using FEffect = TWeakObjectPtr<UNiagaraComponent>;

	struct FBinding
	{
		FEffect Component;
		TWeakObjectPtr<UNiagaraSystem> System;
		FText Name;
		bool bIncluded = true;
	};

	const TArray<FBinding>& GetBindings() const { return Bindings; }
	static FText GetCompatibility(const UNiagaraComponent* Component, const UWorld* World);
	static bool Read(const UNiagaraComponent& Component, FCoherenciaNiagaraValues& Out);
	FText Bind(UNiagaraComponent* Component, const UWorld* World);
	FText Unbind(FEffect Component);
	void SetIncluded(FEffect Component, bool bIncluded);
	bool IsIncluded(FEffect Component) const;
	bool HasIncluded() const;
	FText Describe(FEffect Component, const FCoherenciaVisualProfile& Profile, const UWorld* World) const;

	bool ValidateApply(const FCoherenciaVisualProfile& Profile, const UWorld* World, FText& OutError) const;
	bool CanRestore(const UWorld* World) const;
	bool RestoreOverwritesEdits(const UWorld* World) const;
	FCoherenciaNiagaraOperation Apply(const FCoherenciaVisualProfile& Profile, const UWorld* World, bool bOwnTransaction = true);
	FCoherenciaNiagaraOperation Restore(const UWorld* World, bool bAllowOverwrite);

private:
	struct FSnapshot
	{
		TWeakObjectPtr<UNiagaraSystem> System;
		FCoherenciaNiagaraValues Original;
		FCoherenciaNiagaraValues LastApplied;
	};

	static FText ValidateBinding(const FBinding& Binding, const UWorld* World);
	const FBinding* Find(FEffect Component) const;
	const FSnapshot* FindSnapshot(const FBinding& Binding) const;

	TArray<FBinding> Bindings;
	TMap<FEffect, FSnapshot> Snapshots;
};
