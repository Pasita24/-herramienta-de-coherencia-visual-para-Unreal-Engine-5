#pragma once

#include "CoherenciaVisualProfile.h"
#include "CoherenciaVisualImageAnalyzer.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"

enum class ECheckBoxState : uint8;
enum class ECoherenciaLight : uint8;
class FCoherenciaVisualLightingController;
class FCoherenciaVisualNiagaraController;
class UNiagaraComponent;
class SBox;
class UTexture2D;

class SCoherenciaVisualPanel final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCoherenciaVisualPanel) {}
		SLATE_ARGUMENT(TSharedPtr<FCoherenciaVisualLightingController>, LightingController)
		SLATE_ARGUMENT(TSharedPtr<FCoherenciaVisualNiagaraController>, NiagaraController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FCoherenciaVisualReferenceTest;
#endif

	enum class EColorField { Primary, Secondary, Vfx };

	TSharedRef<SWidget> BuildHeader();
	TSharedRef<SWidget> BuildReference();
	TSharedRef<SWidget> BuildAnalysis();
	TSharedRef<SWidget> BuildProfile();
	TSharedRef<SWidget> BuildSceneActions();
	TSharedRef<SWidget> BuildEffects();
	TSharedRef<SWidget> BuildEffectMenu();
	void RefreshEffects();
	TSharedRef<SWidget> BuildLightBinding(ECoherenciaLight Role, const FText& Title, const FText& ComponentType, const FText& IncludeLabel);
	TSharedRef<SWidget> BuildStatus();

	TSharedRef<SWidget> BuildColorRow(const FText& Label, EColorField Field);
	TSharedRef<SWidget> BuildIntensityRow(const FText& Label, float FCoherenciaVisualProfile::* Field);
	FLinearColor GetColor(EColorField Field) const;
	FReply OpenProfileColorPicker(EColorField Field);
	void SetColor(FLinearColor Color, EColorField Field);
	void SetIntensity(float Value, float FCoherenciaVisualProfile::* Field);
	void SetLinked(ECheckBoxState State);
	FReply ResetProfile();
	FReply SelectReference();
	void LoadReference(const FString& Path);
	FReply AnalyzeReference();
	FReply ClearReference();
	FReply ApplyAnalysis();
	FReply BindSelectedLight(ECoherenciaLight Role);
	FReply UnbindLight(ECoherenciaLight Role);
	FReply ApplyLighting();
	FReply RestoreLighting();
	FReply BindEffect(TWeakObjectPtr<UNiagaraComponent> Component);
	FReply UnbindEffect(TWeakObjectPtr<UNiagaraComponent> Component);
	FReply ApplyVfx();
	FReply RestoreVfx();
	FReply ApplyScene();
	void RefreshPreview();
	void RefreshAnalysis();
	void MarkUpdated();

	FCoherenciaVisualProfile Profile;
	FText Status;
	FText ReferenceError;
	FText LightingStatus;
	FText EffectStatus;
	FText SceneStatus;
	TSharedPtr<FCoherenciaVisualLightingController> Lighting;
	TSharedPtr<FCoherenciaVisualNiagaraController> Niagara;
	FImage ReferenceImage;
	FString ReferenceName;
	FCoherenciaVisualAnalysis Analysis;
	bool bAnalyzed = false;

	// The brush is borrowed by SImage. Keep the texture alive for the same lifetime.
	TStrongObjectPtr<UTexture2D> PreviewTexture;
	FSlateBrush PreviewBrush;
	TSharedPtr<SBox> PreviewContent;
	TSharedPtr<SBox> AnalysisContent;
	TSharedPtr<SBox> EffectsContent;
};
