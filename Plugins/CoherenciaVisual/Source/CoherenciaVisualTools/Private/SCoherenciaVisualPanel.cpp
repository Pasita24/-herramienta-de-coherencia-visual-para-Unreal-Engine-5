#include "SCoherenciaVisualPanel.h"

#include "CoherenciaVisualImageLoader.h"
#include "CoherenciaVisualLightingController.h"
#include "CoherenciaVisualNiagaraController.h"
#include "CoherenciaVisualSceneApplication.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "Widgets/Input/SComboButton.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Misc/MessageDialog.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"

#include "Styling/AppStyle.h"
#include "Styling/StarshipCoreStyle.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Colors/SColorPicker.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "CoherenciaVisualPanel"

namespace
{
	TSharedRef<SWidget> Section(const FText& Heading, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("Brushes.Panel"))
			.Padding(14)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(STextBlock).Text(Heading).Font(FStyleFonts::Get().HeadingExtraSmall).AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight()[Content]
			];
	}

	TSharedRef<SWidget> Field(const FText& Label, const TSharedRef<SWidget>& Control)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
			[
				SNew(STextBlock).Text(Label).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Control];
	}
}

void SCoherenciaVisualPanel::Construct(const FArguments& InArgs)
{
	Lighting = InArgs._LightingController.IsValid() ? InArgs._LightingController : MakeShared<FCoherenciaVisualLightingController>();
	Niagara = InArgs._NiagaraController.IsValid() ? InArgs._NiagaraController : MakeShared<FCoherenciaVisualNiagaraController>();
	Status = LOCTEXT("Ready", "Perfil temporal listo para editar.");

	ChildSlot
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(16, 16, 16, 12)[BuildHeader()]
		+ SScrollBox::Slot().Padding(16, 0, 16, 12)[BuildReference()]
		+ SScrollBox::Slot().Padding(16, 0, 16, 12)[BuildAnalysis()]
		+ SScrollBox::Slot().Padding(16, 0, 16, 12)[BuildProfile()]
		+ SScrollBox::Slot().Padding(16, 0, 16, 12)[BuildSceneActions()]
		+ SScrollBox::Slot().Padding(16, 0, 16, 16)[BuildStatus()]
	];
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildHeader()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(STextBlock).Text(LOCTEXT("Title", "Coherencia Visual"))
				.Font(FStyleFonts::Get().HeadingMedium).AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(STextBlock).Text(LOCTEXT("Subtitle", "Herramienta de apoyo para iluminación y VFX.")).AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("Phase", "Prototipo inicial | Fase 4")).AutoWrapText(true)
		];
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildReference()
{
	TSharedRef<SWidget> Content = Section(LOCTEXT("ReferenceHeading", "Imagen de referencia"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(SBorder).BorderImage(FAppStyle::GetBrush("Brushes.Recessed")).Padding(8)
			[
				SAssignNew(PreviewContent, SBox)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]
			{
				if (ReferenceName.IsEmpty())
				{
					return LOCTEXT("ImageName", "Archivo: —");
				}
				return FText::Format(LOCTEXT("ImageDetails", "{0} · {1} × {2} px"),
					FText::FromString(ReferenceName), FText::AsNumber(ReferenceImage.SizeX), FText::AsNumber(ReferenceImage.SizeY));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 6)
		[
			SNew(SButton).Text(LOCTEXT("SelectImage", "Seleccionar imagen"))
				.ToolTipText(LOCTEXT("SelectHelp", "PNG, JPG o JPEG local. Máximo: 20 MB y 4096 × 4096 píxeles."))
				.OnClicked(this, &SCoherenciaVisualPanel::SelectReference)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 6)
		[
			SNew(SButton).Text(LOCTEXT("AnalyzeImage", "Analizar imagen"))
				.IsEnabled_Lambda([this] { return !ReferenceName.IsEmpty(); })
				.OnClicked(this, &SCoherenciaVisualPanel::AnalyzeReference)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[
			SNew(SButton).Text(LOCTEXT("ClearImage", "Limpiar referencia"))
				.IsEnabled_Lambda([this] { return !ReferenceName.IsEmpty(); })
				.OnClicked(this, &SCoherenciaVisualPanel::ClearReference)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
		[
			SNew(STextBlock).AutoWrapText(true).Text_Lambda([this] { return ReferenceError; })
				.Visibility_Lambda([this] { return ReferenceError.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		]);
	RefreshPreview();
	return Content;
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildAnalysis()
{
	TSharedRef<SWidget> Content = Section(LOCTEXT("AnalysisHeading", "Resultado del análisis"), SAssignNew(AnalysisContent, SBox));
	RefreshAnalysis();
	return Content;
}

void SCoherenciaVisualPanel::RefreshPreview()
{
	if (!PreviewTexture.IsValid())
	{
		PreviewContent->SetContent(SNew(SBox).MinDesiredHeight(68).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[SNew(STextBlock).Text(LOCTEXT("NoImage", "No hay ninguna imagen seleccionada.")).AutoWrapText(true)]);
		return;
	}

	PreviewContent->SetContent(
		SNew(SBox).HeightOverride(220)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SImage).Image(&PreviewBrush)
			]
		]);
}

void SCoherenciaVisualPanel::RefreshAnalysis()
{
	if (Analysis.Palette.IsEmpty())
	{
		const FText Message = bAnalyzed ? LOCTEXT("NoVisiblePixels", "La imagen es completamente transparente.")
			: LOCTEXT("NoAnalysis", "Todavía no se ha analizado una imagen.");
		AnalysisContent->SetContent(SNew(STextBlock).Text(Message).AutoWrapText(true));
		return;
	}

	const TSharedRef<SVerticalBox> Results = SNew(SVerticalBox);
	Results->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
	[
		SNew(STextBlock).Text(LOCTEXT("AnalysisCompleted", "Análisis completado. Propuesta editable.")).AutoWrapText(true)
	];
	for (int32 Index = 0; Index < Analysis.Palette.Num(); ++Index)
	{
		const FCoherenciaVisualPaletteColor& Entry = Analysis.Palette[Index];
		const FText Role = Index == 0 ? LOCTEXT("SuggestedPrimary", "Color principal sugerido")
			: Index == 1 ? LOCTEXT("SuggestedSecondary", "Color secundario sugerido")
			: LOCTEXT("OtherColor", "Color representativo");
		const FString Hex = FString(TEXT("#")) + Entry.Color.ToFColor(true).ToHex().Left(6);
		Results->AddSlot().AutoHeight().Padding(0, 0, 0, 5)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(SColorBlock).Size(FVector2D(30, 14)).Color(Entry.Color)
			]
			+ SHorizontalBox::Slot().FillWidth(1)
			[
				SNew(STextBlock).AutoWrapText(true).Text(FText::Format(LOCTEXT("PaletteEntry", "{0} · {1} · {2}"),
					Role, FText::FromString(Hex), FText::AsPercent(Entry.Proportion)))
			]
		];
	}
	if (Analysis.Palette.Num() == 1)
	{
		Results->AddSlot().AutoHeight().Padding(0, 0, 0, 5)
		[
			SNew(STextBlock).Text(LOCTEXT("NoSecondary", "Sin color secundario sugerido. Se conserva el color secundario del perfil.")).AutoWrapText(true)
		];
	}

	FNumberFormattingOptions Precision;
	Precision.SetMinimumFractionalDigits(3).SetMaximumFractionalDigits(3);
	Results->AddSlot().AutoHeight().Padding(0, 6, 0, 4)
	[
		SNew(STextBlock).AutoWrapText(true)
			.Text(FText::Format(LOCTEXT("MeanLuminance", "Brillo promedio de la imagen: {0}"), FText::AsNumber(Analysis.MeanLuminance, &Precision)))
			.ToolTipText(LOCTEXT("MeanLuminanceHelp", "Luminancia relativa de los píxeles entre 0 y 1. No mide la intensidad de luz de la escena."))
	];
	Results->AddSlot().AutoHeight()
	[
		SNew(STextBlock).AutoWrapText(true)
			.Text(FText::Format(LOCTEXT("MeanSaturation", "Saturación promedio: {0}"), FText::AsNumber(Analysis.MeanSaturation, &Precision)))
			.ToolTipText(LOCTEXT("MeanSaturationHelp", "Promedio de saturación HSV en sRGB entre 0 y 1."))
	];
	AnalysisContent->SetContent(Results);
}

FReply SCoherenciaVisualPanel::SelectReference()
{
	FString Path;
	FText Error;
	const void* ParentWindow = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(SharedThis(this));
	if (!CoherenciaVisualImage::SelectFile(ParentWindow, Path, Error))
	{
		if (!Error.IsEmpty())
		{
			ReferenceError = Status = Error;
		}
		return FReply::Handled();
	}

	LoadReference(Path);
	return FReply::Handled();
}

void SCoherenciaVisualPanel::LoadReference(const FString& Path)
{
	FImage Image;
	FText Error;
	if (!CoherenciaVisualImage::LoadFile(Path, Image, Error))
	{
		ReferenceError = Status = Error;
		return;
	}

	// Keep the texture small. The full decoded reference remains available for analysis.
	constexpr int32 PreviewMaxSize = 512;
	const double Scale = FMath::Min(1.0, double(PreviewMaxSize) / FMath::Max(Image.SizeX, Image.SizeY));
	const int32 Width = FMath::Max(1, FMath::RoundToInt(Image.SizeX * Scale));
	const int32 Height = FMath::Max(1, FMath::RoundToInt(Image.SizeY * Scale));
	FImage Thumbnail;
	const FImage* Preview = &Image;
	if (Scale < 1.0)
	{
		FImageCore::ResizeImageAllocDest(Image, Thumbnail, Width, Height);
		Preview = &Thumbnail;
	}

	TStrongObjectPtr<UTexture2D> Texture(UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, Preview->RawData));
	if (!Texture.IsValid())
	{
		ReferenceError = Status = LOCTEXT("PreviewFailed", "No se pudo crear la vista previa de la imagen.");
		return;
	}
	Texture->SRGB = true;
	Texture->NeverStream = true;
	Texture->UpdateResource();

	PreviewBrush.DrawAs = ESlateBrushDrawType::Image;
	// Use the original ratio even when a very narrow thumbnail rounds to one pixel.
	PreviewBrush.SetImageSize(FVector2D(Image.SizeX * Scale, Image.SizeY * Scale));
	PreviewBrush.SetResourceObject(Texture.Get());
	PreviewTexture = MoveTemp(Texture);
	ReferenceImage = MoveTemp(Image);
	ReferenceName = FPaths::GetCleanFilename(Path);
	ReferenceError = FText::GetEmpty();
	Analysis = {};
	bAnalyzed = false;
	Status = LOCTEXT("ImageLoaded", "Imagen cargada correctamente.");
	RefreshPreview();
	RefreshAnalysis();
}

FReply SCoherenciaVisualPanel::AnalyzeReference()
{
	Analysis = CoherenciaVisualImage::Analyze(ReferenceImage);
	bAnalyzed = true;
	Status = Analysis.Palette.IsEmpty() ? LOCTEXT("AnalysisInvisible", "La imagen no contiene píxeles visibles para analizar.")
		: LOCTEXT("AnalysisDone", "Análisis completado.");
	RefreshAnalysis();
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::ClearReference()
{
	PreviewBrush.SetResourceObject(nullptr);
	PreviewTexture.Reset();
	ReferenceImage = {};
	ReferenceName.Reset();
	ReferenceError = FText::GetEmpty();
	Analysis = {};
	bAnalyzed = false;
	Status = LOCTEXT("ReferenceCleared", "Referencia eliminada.");
	RefreshPreview();
	RefreshAnalysis();
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::ApplyAnalysis()
{
	if (!Analysis.Palette.IsEmpty())
	{
		Analysis.ApplyTo(Profile);
		Status = LOCTEXT("ProfileApplied", "Perfil actualizado con los colores de referencia.");
	}
	return FReply::Handled();
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildProfile()
{
	return Section(LOCTEXT("ProfileHeading", "Perfil visual editable"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			SNew(STextBlock).Text(LOCTEXT("DemoValues", "Ajusta los valores de prueba o incorpora una propuesta de la imagen.")).AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			BuildColorRow(LOCTEXT("PrimaryColor", "Color principal del perfil"), EColorField::Primary)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			BuildColorRow(LOCTEXT("SecondaryColor", "Color secundario del perfil"), EColorField::Secondary)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			BuildIntensityRow(LOCTEXT("LightingIntensity", "Intensidad relativa de iluminación"), &FCoherenciaVisualProfile::LightingIntensity)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SCheckBox)
				.IsChecked_Lambda([this] { return Profile.bLinkVfxColor ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged(this, &SCoherenciaVisualPanel::SetLinked)
				.ToolTipText(LOCTEXT("LinkHelp", "VFX usa el color principal mientras la opción está activa. Al desactivarla, recupera su color independiente."))
			[
				SNew(STextBlock).Text(LOCTEXT("LinkVfx", "Vincular color de VFX al perfil")).AutoWrapText(true)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			BuildColorRow(LOCTEXT("VfxColor", "Color de VFX"), EColorField::Vfx)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			BuildIntensityRow(LOCTEXT("VfxIntensity", "Intensidad relativa de VFX"), &FCoherenciaVisualProfile::VfxIntensity)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 8)
		[
			SNew(SButton).Text(LOCTEXT("UseColors", "Utilizar colores en el perfil"))
				.ToolTipText(LOCTEXT("UseColorsHelp", "Transfiere los colores sugeridos disponibles y la intensidad relativa de iluminación. Conserva los ajustes de VFX."))
				.IsEnabled_Lambda([this] { return !Analysis.Palette.IsEmpty(); })
				.OnClicked(this, &SCoherenciaVisualPanel::ApplyAnalysis)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[
			SNew(SButton).Text(LOCTEXT("Reset", "Restablecer valores"))
				.ToolTipText(LOCTEXT("ResetHelp", "Restaura los colores, las intensidades y la vinculación iniciales."))
				.OnClicked(this, &SCoherenciaVisualPanel::ResetProfile)
		]);
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildSceneActions()
{
	return Section(LOCTEXT("SceneHeading", "Aplicación a la escena"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(STextBlock).Text(LOCTEXT("LightingHeading", "Iluminación de la escena"))
				.Font(FStyleFonts::Get().NormalBold).AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			SNew(STextBlock).Text(LOCTEXT("LightingHelp", "Selecciona una luz en el World Outliner y vincúlala. La propuesta solo se aplica al confirmar."))
				.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			BuildLightBinding(ECoherenciaLight::Main, LOCTEXT("MainLight", "Luz principal"),
				LOCTEXT("DirectionalType", "Directional Light"), LOCTEXT("IncludeMain", "Aplicar a luz principal"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			BuildLightBinding(ECoherenciaLight::Ambient, LOCTEXT("AmbientLight", "Iluminación ambiental"),
				LOCTEXT("SkyType", "Sky Light"), LOCTEXT("IncludeAmbient", "Aplicar a iluminación ambiental"))
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 6)
		[
			SNew(SButton).Text(LOCTEXT("ApplyLighting", "Aplicar perfil a iluminación"))
				.IsEnabled_Lambda([this] { return Lighting->CanApply(FCoherenciaVisualLightingController::GetEditableWorld()); })
				.ToolTipText(LOCTEXT("ApplyLightingHelp", "Aplica el color y multiplica la intensidad original de cada luz marcada por el factor del perfil."))
				.OnClicked(this, &SCoherenciaVisualPanel::ApplyLighting)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 8)
		[
			SNew(SButton).Text(LOCTEXT("RestoreLighting", "Restaurar iluminación anterior"))
				.IsEnabled_Lambda([this] { return Lighting->CanRestore(FCoherenciaVisualLightingController::GetEditableWorld()); })
				.ToolTipText(LOCTEXT("RestoreLightingHelp", "Recupera los valores originales de las luces actualmente vinculadas, aunque su casilla de aplicación esté desmarcada."))
				.OnClicked(this, &SCoherenciaVisualPanel::RestoreLighting)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(STextBlock).Text_Lambda([this] { return LightingStatus; }).AutoWrapText(true)
				.Visibility_Lambda([this] { return LightingStatus.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 12)
		[
			BuildEffects()
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 6)
		[
			SNew(SButton).Text(LOCTEXT("ApplyScene", "Aplicar perfil a la escena"))
				.IsEnabled_Lambda([this]
				{
					return FCoherenciaVisualLightingController::GetEditableWorld() && (Lighting->HasIncluded() || Niagara->HasIncluded());
				})
				.ToolTipText(LOCTEXT("ApplySceneHelp", "Actualiza las luces y los efectos marcados. Si un objetivo marcado es incompatible, la operación se detiene."))
				.OnClicked(this, &SCoherenciaVisualPanel::ApplyScene)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text_Lambda([this] { return SceneStatus; }).AutoWrapText(true)
				.Visibility_Lambda([this] { return SceneStatus.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		]);
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildLightBinding(ECoherenciaLight Role, const FText& Title, const FText& ComponentType, const FText& IncludeLabel)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(STextBlock).Text(FText::Format(LOCTEXT("LightTitle", "{0} · {1}"), Title, ComponentType))
				.Font(FStyleFonts::Get().NormalBold).AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(STextBlock).AutoWrapText(true).Text_Lambda([this, Role]
			{
				const FCoherenciaLightPreview Preview = Lighting->Describe(Role, Profile, FCoherenciaVisualLightingController::GetEditableWorld());
				if (!Preview.Current.IsSet())
				{
					return FText::Format(LOCTEXT("BindingState", "{0}\n{1}"), Preview.Name, Preview.State);
				}

				const auto FormatValues = [](const FCoherenciaLightValues& Values)
				{
					FNumberFormattingOptions Precision;
					Precision.SetMaximumFractionalDigits(6);
					return FText::Format(LOCTEXT("LightValues", "#{0} · intensidad {1}"),
						FText::FromString(Values.Color.ToHex().Left(6)), FText::AsNumber(Values.Intensity, &Precision));
				};
				return FText::Format(LOCTEXT("LightReview", "{0}\n{1}\nActual: {2}\nPropuesta: {3}"), Preview.Name, Preview.State,
					FormatValues(Preview.Current.GetValue()), FormatValues(Preview.Proposed.GetValue()));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 4)
		[
			SNew(SButton).Text(LOCTEXT("BindSelected", "Vincular actor seleccionado"))
				.IsEnabled_Lambda([] { return FCoherenciaVisualLightingController::GetEditableWorld() != nullptr; })
				.OnClicked(this, &SCoherenciaVisualPanel::BindSelectedLight, Role)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 4)
		[
			SNew(SButton).Text(LOCTEXT("Unbind", "Desvincular"))
				.IsEnabled_Lambda([this, Role] { return Lighting->HasBinding(Role); })
				.OnClicked(this, &SCoherenciaVisualPanel::UnbindLight, Role)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SCheckBox)
				.IsEnabled_Lambda([this, Role] { return Lighting->HasBinding(Role); })
				.IsChecked_Lambda([this, Role] { return Lighting->IsIncluded(Role) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this, Role](ECheckBoxState State) { Lighting->SetIncluded(Role, State == ECheckBoxState::Checked); })
			[
				SNew(STextBlock).Text(IncludeLabel).AutoWrapText(true)
			]
		];
}

FReply SCoherenciaVisualPanel::BindSelectedLight(ECoherenciaLight Role)
{
	UWorld* World = FCoherenciaVisualLightingController::GetEditableWorld();
	TArray<AActor*> Selected;
	if (World && GEditor->GetSelectedActors())
	{
		GEditor->GetSelectedActors()->GetSelectedObjects(Selected);
	}

	LightingStatus = Status = Lighting->Bind(Role, Selected.Num() == 1 ? Selected[0] : nullptr, World);
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::UnbindLight(ECoherenciaLight Role)
{
	LightingStatus = Status = Lighting->Unbind(Role);
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::ApplyLighting()
{
	LightingStatus = Status = Lighting->Apply(Profile, FCoherenciaVisualLightingController::GetEditableWorld());
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::RestoreLighting()
{
	const bool bNeedsConfirmation = Lighting->RestoreOverwritesEdits(FCoherenciaVisualLightingController::GetEditableWorld());
	if (bNeedsConfirmation && FMessageDialog::Open(EAppMsgType::YesNo,
		LOCTEXT("ConfirmRestore", "Hay valores que cambiaron después de la aplicación. Restaurar los originales reemplazará esos cambios. ¿Continuar?")) != EAppReturnType::Yes)
	{
		LightingStatus = Status = LOCTEXT("RestoreCancelled", "Restauración cancelada. No se realizaron cambios.");
		return FReply::Handled();
	}
	LightingStatus = Status = Lighting->Restore(FCoherenciaVisualLightingController::GetEditableWorld(), bNeedsConfirmation);
	return FReply::Handled();
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildEffects()
{
	const TSharedRef<SWidget> Content = Section(LOCTEXT("EffectsHeading", "Efectos visuales de la escena"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(STextBlock).Text(LOCTEXT("EffectsHelp", "Selecciona un actor en el World Outliner, elige su componente Niagara y marca los efectos que quieres actualizar."))
				.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 8)
		[
			SNew(SComboButton)
				.IsEnabled_Lambda([] { return FCoherenciaVisualLightingController::GetEditableWorld() != nullptr; })
				.OnGetMenuContent(this, &SCoherenciaVisualPanel::BuildEffectMenu)
				.ButtonContent()
				[
					SNew(STextBlock).Text(LOCTEXT("BindEffect", "Vincular efecto seleccionado"))
				]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SAssignNew(EffectsContent, SBox)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 6)
		[
			SNew(SButton).Text(LOCTEXT("ApplyVfx", "Aplicar perfil a VFX"))
				.IsEnabled_Lambda([this] { return Niagara->HasIncluded() && FCoherenciaVisualLightingController::GetEditableWorld(); })
				.OnClicked(this, &SCoherenciaVisualPanel::ApplyVfx)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 6)
		[
			SNew(SButton).Text(LOCTEXT("RestoreVfx", "Restaurar VFX"))
				.IsEnabled_Lambda([this] { return Niagara->CanRestore(FCoherenciaVisualLightingController::GetEditableWorld()); })
				.ToolTipText(LOCTEXT("RestoreVfxHelp", "Restaura los parámetros de los efectos vinculados, incluidos los efectos desmarcados."))
				.OnClicked(this, &SCoherenciaVisualPanel::RestoreVfx)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text_Lambda([this] { return EffectStatus; }).AutoWrapText(true)
				.Visibility_Lambda([this] { return EffectStatus.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		]);
	RefreshEffects();
	return Content;
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildEffectMenu()
{
	UWorld* World = FCoherenciaVisualLightingController::GetEditableWorld();
	TArray<AActor*> Selected;
	TArray<UNiagaraComponent*> Components;
	if (World && GEditor->GetSelectedActors())
	{
		GEditor->GetSelectedActors()->GetSelectedObjects(Selected);
		if (Selected.Num() == 1 && IsValid(Selected[0]) && Selected[0]->GetWorld() == World)
		{
			Selected[0]->GetComponents(Components);
		}
	}
	if (Components.IsEmpty())
	{
		return SNew(SBorder).Padding(8)
		[
			SNew(STextBlock).Text(LOCTEXT("SelectEffectActor", "Selecciona un solo actor con un componente Niagara."))
		];
	}

	const TSharedRef<SVerticalBox> Choices = SNew(SVerticalBox);
	for (UNiagaraComponent* Component : Components)
	{
		const FText Compatibility = FCoherenciaVisualNiagaraController::GetCompatibility(Component, World);
		Choices->AddSlot().AutoHeight().Padding(2)
		[
			SNew(SButton)
				.Text(FText::FromString(Component->GetName()))
				.ToolTipText(Compatibility.IsEmpty() ? LOCTEXT("ChooseComponent", "Vincular este componente Niagara.") : Compatibility)
				.OnClicked(this, &SCoherenciaVisualPanel::BindEffect, TWeakObjectPtr<UNiagaraComponent>(Component))
		];
	}
	return SNew(SBox).MaxDesiredHeight(240)
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot()[Choices]
	];
}

void SCoherenciaVisualPanel::RefreshEffects()
{
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	if (Niagara->GetBindings().IsEmpty())
	{
		Rows->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("NoEffects", "No hay efectos Niagara vinculados."))
		];
	}
	for (const auto& Entry : Niagara->GetBindings())
	{
		const auto Component = Entry.Component;
		Rows->AddSlot().AutoHeight().Padding(0, 0, 0, 10)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
			[
				SNew(STextBlock).Text(Entry.Name).AutoWrapText(true).Font(FStyleFonts::Get().NormalBold)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
			[
				SNew(STextBlock).AutoWrapText(true).Text_Lambda([this, Component]
				{
					return Niagara->Describe(Component, Profile, FCoherenciaVisualLightingController::GetEditableWorld());
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SCheckBox)
					.IsChecked_Lambda([this, Component] { return Niagara->IsIncluded(Component) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this, Component](ECheckBoxState State) { Niagara->SetIncluded(Component, State == ECheckBoxState::Checked); })
				[
					SNew(STextBlock).Text(LOCTEXT("IncludeEffect", "Aplicar a este efecto"))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 4, 0, 0)
			[
				SNew(SButton).Text(LOCTEXT("UnbindEffect", "Desvincular efecto"))
					.OnClicked(this, &SCoherenciaVisualPanel::UnbindEffect, Component)
			]
		];
	}
	EffectsContent->SetContent(Rows);
}

FReply SCoherenciaVisualPanel::BindEffect(TWeakObjectPtr<UNiagaraComponent> Component)
{
	FSlateApplication::Get().DismissAllMenus();
	EffectStatus = Status = Niagara->Bind(Component.Get(), FCoherenciaVisualLightingController::GetEditableWorld());
	RefreshEffects();
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::UnbindEffect(TWeakObjectPtr<UNiagaraComponent> Component)
{
	EffectStatus = Status = Niagara->Unbind(Component);
	RefreshEffects();
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::ApplyVfx()
{
	EffectStatus = Status = Niagara->Apply(Profile, FCoherenciaVisualLightingController::GetEditableWorld()).Message;
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::RestoreVfx()
{
	const bool bNeedsConfirmation = Niagara->RestoreOverwritesEdits(FCoherenciaVisualLightingController::GetEditableWorld());
	if (bNeedsConfirmation && FMessageDialog::Open(EAppMsgType::YesNo,
		LOCTEXT("ConfirmVfxRestore", "Hay parámetros Niagara editados después de la aplicación. Restaurar reemplazará esas ediciones. ¿Continuar?")) != EAppReturnType::Yes)
	{
		EffectStatus = Status = LOCTEXT("VfxRestoreCancelled", "Restauración de VFX cancelada.");
		return FReply::Handled();
	}
	EffectStatus = Status = Niagara->Restore(FCoherenciaVisualLightingController::GetEditableWorld(), bNeedsConfirmation).Message;
	return FReply::Handled();
}

FReply SCoherenciaVisualPanel::ApplyScene()
{
	UWorld* World = FCoherenciaVisualLightingController::GetEditableWorld();
	FText Error;
	if ((Lighting->HasIncluded() && !Lighting->ValidateApply(Profile, World, Error))
		|| (Niagara->HasIncluded() && !Niagara->ValidateApply(Profile, World, Error)))
	{
		SceneStatus = Status = FText::Format(LOCTEXT("InvalidSceneSelection", "No se realizaron cambios. {0}"), Error);
		return FReply::Handled();
	}

	TArray<FText> Targets;
	for (const ECoherenciaLight Role : {ECoherenciaLight::Main, ECoherenciaLight::Ambient})
	{
		if (Lighting->IsIncluded(Role))
		{
			Targets.Add(Lighting->Describe(Role, Profile, World).Name);
		}
	}
	for (const auto& Effect : Niagara->GetBindings())
	{
		if (Effect.bIncluded)
		{
			Targets.Add(Effect.Name);
		}
	}
	if (!Targets.IsEmpty() && FMessageDialog::Open(EAppMsgType::YesNo,
		FText::Format(LOCTEXT("ConfirmSceneTargets", "Se aplicará el perfil a estos objetivos:\n\n{0}\n\n¿Continuar?"),
			FText::Join(FText::FromString(TEXT("\n")), Targets))) == EAppReturnType::Yes)
	{
		SceneStatus = Status = CoherenciaVisualScene::Apply(Profile, FCoherenciaVisualLightingController::GetEditableWorld(), *Lighting, *Niagara);
	}
	else
	{
		SceneStatus = Status = LOCTEXT("SceneCancelled", "No se realizaron cambios.");
	}
	return FReply::Handled();
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildStatus()
{
	return Section(LOCTEXT("StatusHeading", "Estado del sistema"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(STextBlock).Text_Lambda([this] { return Status; }).AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
				.Text(LOCTEXT("StatusDetails", "Fase 4. El perfil y la imagen se reinician al cerrar la pestaña. Las vinculaciones y los valores originales se conservan hasta cerrar el editor."))
				.AutoWrapText(true)
		]);
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildColorRow(const FText& Label, EColorField FieldId)
{
	return Field(Label,
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton)
				.IsEnabled_Lambda([this, FieldId] { return FieldId != EColorField::Vfx || !Profile.bLinkVfxColor; })
				.ToolTipText(FText::Format(LOCTEXT("ColorHelp", "Editar {0} con el selector de color."), Label))
				.OnClicked(this, &SCoherenciaVisualPanel::OpenProfileColorPicker, FieldId)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
				[
					SNew(SColorBlock).Size(FVector2D(28, 13))
						.Color_Lambda([this, FieldId] { return GetColor(FieldId); })
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text_Lambda([this, FieldId]
					{
						const FString Hex = GetColor(FieldId).ToFColor(true).ToHex().Left(6);
						return FText::FromString(FString(TEXT("#")) + Hex);
					})
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
		[
			SNew(STextBlock).Text(LOCTEXT("Linked", "Vinculado"))
				.Visibility_Lambda([this, FieldId]
				{
					return FieldId == EColorField::Vfx && Profile.bLinkVfxColor ? EVisibility::Visible : EVisibility::Collapsed;
				})
		]);
}

TSharedRef<SWidget> SCoherenciaVisualPanel::BuildIntensityRow(const FText& Label, float FCoherenciaVisualProfile::* FieldValue)
{
	return Field(Label,
		SNew(SBox).WidthOverride(140)
		[
			SNew(SNumericEntryBox<float>)
				.AllowSpin(true)
				.MinValue(FCoherenciaVisualProfile::MinIntensity)
				.MaxValue(FCoherenciaVisualProfile::MaxIntensity)
				.MinSliderValue(FCoherenciaVisualProfile::MinIntensity)
				.MaxSliderValue(FCoherenciaVisualProfile::MaxIntensity)
				.MinFractionalDigits(1)
				.MaxFractionalDigits(2)
				.Delta(0.01f)
				.ToolTipText(LOCTEXT("IntensityHelp", "Escribe o arrastra para ajustar entre 0 y 4. El valor de referencia es 1,0."))
				.Value_Lambda([this, FieldValue]() -> TOptional<float> { return Profile.*FieldValue; })
				.OnValueChanged(this, &SCoherenciaVisualPanel::SetIntensity, FieldValue)
				.OnValueCommitted_Lambda([this, FieldValue](float Value, ETextCommit::Type)
				{
					SetIntensity(Value, FieldValue);
				})
		]);
}

FLinearColor SCoherenciaVisualPanel::GetColor(EColorField Field) const
{
	switch (Field)
	{
	case EColorField::Primary: return Profile.Primary;
	case EColorField::Secondary: return Profile.Secondary;
	case EColorField::Vfx: return Profile.GetVfxColor();
	}
	checkNoEntry();
	return FLinearColor::White;
}

FReply SCoherenciaVisualPanel::OpenProfileColorPicker(EColorField Field)
{
	FColorPickerArgs Args(GetColor(Field),
		FOnLinearColorValueChanged::CreateSP(this, &SCoherenciaVisualPanel::SetColor, Field));
	// Anchor the live picker to the panel so clicking elsewhere dismisses it.
	Args.bOpenAsMenu = true;
	Args.ParentWidget = SharedThis(this);
	Args.bExpandAdvancedSection = false;
	OpenColorPicker(Args);
	return FReply::Handled();
}

void SCoherenciaVisualPanel::SetColor(FLinearColor Color, EColorField Field)
{
	// This profile uses displayable colors and stores intensity separately.
	if (!FMath::IsFinite(Color.R) || !FMath::IsFinite(Color.G) || !FMath::IsFinite(Color.B))
	{
		return;
	}
	Color = Color.GetClamped();
	Color.A = 1.0f;

	if ((Field == EColorField::Vfx && Profile.bLinkVfxColor) || Color.Equals(GetColor(Field)))
	{
		return;
	}

	switch (Field)
	{
	case EColorField::Primary: Profile.Primary = Color; break;
	case EColorField::Secondary: Profile.Secondary = Color; break;
	case EColorField::Vfx: Profile.SetVfxColor(Color); break;
	}
	MarkUpdated();
}

void SCoherenciaVisualPanel::SetIntensity(float Value, float FCoherenciaVisualProfile::* Field)
{
	if (!FMath::IsFinite(Value))
	{
		return;
	}

	const float ValidValue = FMath::Clamp(Value, FCoherenciaVisualProfile::MinIntensity, FCoherenciaVisualProfile::MaxIntensity);
	if (Profile.*Field != ValidValue)
	{
		Profile.*Field = ValidValue;
		MarkUpdated();
	}
}

void SCoherenciaVisualPanel::SetLinked(ECheckBoxState State)
{
	Profile.bLinkVfxColor = State == ECheckBoxState::Checked;
	MarkUpdated();
}

FReply SCoherenciaVisualPanel::ResetProfile()
{
	Profile = FCoherenciaVisualProfile();
	Status = LOCTEXT("Restored", "Valores del perfil restablecidos.");
	return FReply::Handled();
}

void SCoherenciaVisualPanel::MarkUpdated()
{
	Status = LOCTEXT("Updated", "Valores temporales actualizados.");
}

#undef LOCTEXT_NAMESPACE
