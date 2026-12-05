#include "CoherenciaVisualNiagaraController.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CoherenciaVisualImageAnalyzer.h"
#include "CoherenciaVisualImageLoader.h"
#include "CoherenciaVisualLightingController.h"
#include "CoherenciaVisualProfile.h"
#include "CoherenciaVisualSceneApplication.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NiagaraActor.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoherenciaVisualNiagaraTest, "CoherenciaVisual.Phase4.Niagara",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCoherenciaVisualNiagaraTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false);
	if (!TestNotNull(TEXT("Temporary test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FNiagaraVariable ColorKey(FNiagaraTypeDefinition::GetColorDef(), TEXT("User.CV_Color"));
	const FNiagaraVariable IntensityKey(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.CV_Intensity"));
	const FNiagaraVariable UnrelatedKey(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.Unrelated"));
	const FLinearColor DefaultColor(0.2f, 0.3f, 0.4f, 0.45f);
	UNiagaraSystem* Compatible = NewObject<UNiagaraSystem>();
	Compatible->GetExposedParameters().AddParameter(ColorKey);
	Compatible->GetExposedParameters().SetParameterValue(DefaultColor, ColorKey);
	Compatible->GetExposedParameters().AddParameter(IntensityKey);
	Compatible->GetExposedParameters().SetParameterValue(1.0f, IntensityKey);
	Compatible->GetExposedParameters().AddParameter(UnrelatedKey);

	UNiagaraSystem* Incompatible = NewObject<UNiagaraSystem>();
	Incompatible->GetExposedParameters().AddParameter(FNiagaraVariable(FNiagaraTypeDefinition::GetIntDef(), ColorKey.GetName()));

	const auto SpawnEffect = [World](UNiagaraSystem* System)
	{
		ANiagaraActor* Actor = World->SpawnActor<ANiagaraActor>();
		UNiagaraComponent* Component = Actor->GetNiagaraComponent();
		Component->SetAutoActivate(false);
		Component->SetAsset(System);
		return Component;
	};

	UNiagaraComponent* Effect = SpawnEffect(Compatible);
	UNiagaraComponent* Other = SpawnEffect(Compatible);
	UNiagaraComponent* Invalid = SpawnEffect(Incompatible);
	Effect->SetVariableFloat(IntensityKey.GetName(), 0.75f);
	Effect->SetVariableFloat(UnrelatedKey.GetName(), 9.0f);

	FCoherenciaVisualNiagaraController Niagara;
	const FText Rejection = Niagara.Bind(Invalid, World);
	TestTrue(TEXT("B: wrong type and missing parameter are reported"), Rejection.ToString().Contains(TEXT("User.CV_Color"))
		&& Rejection.ToString().Contains(TEXT("User.CV_Intensity")));
	TestTrue(TEXT("B: incompatible component was not linked"), Niagara.GetBindings().IsEmpty());
	Niagara.Bind(Effect, World);
	Niagara.Bind(Effect, World);
	TestEqual(TEXT("A: compatible component is linked only once"), Niagara.GetBindings().Num(), 1);

	Niagara.Bind(Other, World);
	TestEqual(TEXT("A: multiple compatible components can be linked"), Niagara.GetBindings().Num(), 2);
	Niagara.SetIncluded(Other, false);
	Niagara.Unbind(Other);

	FCoherenciaNiagaraValues Values;
	if (!TestTrue(TEXT("Read effective defaults and instance overrides"), Niagara.Read(*Effect, Values)))
	{
		return false;
	}
	TestEqual(TEXT("H: original effective color"), Values.Color, DefaultColor);
	TestFalse(TEXT("H: color is inherited"), Values.bColorOverride);
	TestTrue(TEXT("H: intensity was overridden"), Values.bIntensityOverride);

	ADirectionalLight* Main = World->SpawnActor<ADirectionalLight>();
	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	Main->GetComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Stationary);
	Main->GetComponent()->SetIntensity(10.0f);
	Sky->GetLightComponent()->SetIntensity(4.0f);
	FCoherenciaVisualLightingController Lighting;
	Lighting.Bind(ECoherenciaLight::Main, Main, World);
	Lighting.Bind(ECoherenciaLight::Ambient, Sky, World);

	FCoherenciaVisualProfile Profile;
	Profile.Primary = FLinearColor::Blue;
	Profile.Secondary = FLinearColor::Green;
	Profile.SetVfxColor(FLinearColor::Red);
	Profile.LightingIntensity = 1.5f;
	Profile.VfxIntensity = 2.0f;

	CoherenciaVisualScene::Apply(Profile, World, Lighting, Niagara);
	Niagara.Read(*Effect, Values);
	TestEqual(TEXT("C/E/F: VFX uses independent linear color and retains alpha"), Values.Color, FLinearColor(1, 0, 0, DefaultColor.A));
	TestEqual(TEXT("D/G: VFX factor assigned directly"), Values.Intensity, 2.0f);
	TestEqual(TEXT("G: combined directional color"), Main->GetComponent()->LightColor, FColor::Blue);
	TestEqual(TEXT("G: combined ambient color"), Sky->GetLightComponent()->LightColor, FColor::Green);
	TestEqual(TEXT("G: combined directional intensity"), Main->GetComponent()->Intensity, 15.0f);
	TestEqual(TEXT("G: combined ambient intensity"), Sky->GetLightComponent()->Intensity, 6.0f);

	CoherenciaVisualScene::Apply(Profile, World, Lighting, Niagara);
	Niagara.Read(*Effect, Values);
	TestEqual(TEXT("I: VFX factor does not compound"), Values.Intensity, 2.0f);
	TestEqual(TEXT("I: light intensity does not compound"), Main->GetComponent()->Intensity, 15.0f);
	TestTrue(TEXT("M: Undo the combined transaction"), GEditor->UndoTransaction());
	Niagara.Read(*Effect, Values);
	TestEqual(TEXT("M: Undo changes both lights and effect"), Main->GetComponent()->Intensity + Sky->GetLightComponent()->Intensity, 14.0f);
	TestEqual(TEXT("M: Undo restores prior intensity override"), Values.Intensity, 0.75f);
	TestTrue(TEXT("M: Undo restores inherited color"), !Values.bColorOverride && Values.Color == DefaultColor);
	TestTrue(TEXT("M: Redo the combined transaction"), GEditor->RedoTransaction());
	Niagara.Read(*Effect, Values);
	TestEqual(TEXT("M: Redo restores VFX parameters"), Values.Intensity, 2.0f);
	TestTrue(TEXT("M: Redo restores joint application"), Values.bColorOverride && Main->GetComponent()->Intensity == 15.0f);

	Profile.bLinkVfxColor = true;
	Profile.VfxIntensity = 0.0f;
	Niagara.Apply(Profile, World);
	Niagara.Read(*Effect, Values);
	TestEqual(TEXT("E: linked effect follows primary RGB"), Values.Color, FLinearColor(0, 0, 1, DefaultColor.A));
	TestEqual(TEXT("D: zero factor is accepted"), Values.Intensity, 0.0f);
	Effect->SetVariableFloat(IntensityKey.GetName(), 3.0f);
	TestTrue(TEXT("H: detects manual edits"), Niagara.RestoreOverwritesEdits(World));
	TestFalse(TEXT("H: unconfirmed restore is blocked"), Niagara.Restore(World, false).bSuccess);
	TestTrue(TEXT("H: restore accepts explicit confirmation"), Niagara.Restore(World, true).bSuccess);
	Niagara.Read(*Effect, Values);
	TestTrue(TEXT("H: removes only the previously inherited color override"), !Values.bColorOverride && Values.Color == DefaultColor);
	TestTrue(TEXT("H: retains original instance intensity override"), Values.bIntensityOverride && Values.Intensity == 0.75f);
	TestEqual(TEXT("H: unrelated override preserved"),
		Effect->GetOverrideParameters().GetParameterValue<float>(UnrelatedKey), 9.0f);
	TestTrue(TEXT("M: Undo Niagara restoration"), GEditor->UndoTransaction());
	Niagara.Read(*Effect, Values);
	TestTrue(TEXT("M: Undo restoration returns to manual state"), Values.bColorOverride && Values.Intensity == 3.0f);
	TestTrue(TEXT("M: Redo Niagara restoration"), GEditor->RedoTransaction());
	Niagara.Read(*Effect, Values);
	TestTrue(TEXT("M: Redo restoration removes inherited override again"), !Values.bColorOverride && Values.Intensity == 0.75f);

	const FString FixtureDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Diagnostics/Phase4/Fixtures"));
	IFileManager::Get().MakeDirectory(*FixtureDir, true);
	IImageWrapperModule& Codec = FModuleManager::LoadModuleChecked<IImageWrapperModule>("ImageWrapper");
	const auto WriteFixture = [&](const TCHAR* Name, const FColor& Color)
	{
		FImage Source(2, 2, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		for (FColor& Pixel : Source.AsBGRA8())
		{
			Pixel = Color;
		}
		TArray64<uint8> Bytes;
		return Codec.CompressImage(Bytes, EImageFormat::PNG, Source) && FFileHelper::SaveArrayToFile(Bytes, *(FixtureDir / Name));
	};
	if (!TestTrue(TEXT("N: create local reference fixtures"), WriteFixture(TEXT("azul.png"), FColor::Blue)
		&& WriteFixture(TEXT("verde.png"), FColor::Green)))
	{
		return false;
	}
	FImage Image;
	FText Error;
	if (!TestTrue(TEXT("N: load the local reference fixture"), CoherenciaVisualImage::LoadFile(FixtureDir / TEXT("azul.png"), Image, Error)))
	{
		AddError(Error.ToString());
		return false;
	}
	CoherenciaVisualImage::Analyze(Image).ApplyTo(Profile);
	Niagara.Read(*Effect, Values);
	TestEqual(TEXT("L: first reference analysis does not affect VFX"), Values.Color, DefaultColor);
	if (!TestTrue(TEXT("L: load a second local image"), CoherenciaVisualImage::LoadFile(FixtureDir / TEXT("verde.png"), Image, Error)))
	{
		AddError(Error.ToString());
		return false;
	}
	CoherenciaVisualImage::Analyze(Image).ApplyTo(Profile);
	TestEqual(TEXT("L: second reference analysis does not affect lights"), Main->GetComponent()->Intensity, 15.0f);
	Profile.VfxIntensity = 1.5f;
	CoherenciaVisualScene::Apply(Profile, World, Lighting, Niagara);
	Niagara.Read(*Effect, Values);
	TestEqual(TEXT("L/N: explicit application uses the new reference color"), Values.Color.ToFColor(true).G, uint8(255));
	TestEqual(TEXT("N: edited factor applied to VFX"), Values.Intensity, 1.5f);

	Niagara.Read(*Other, Values);
	TestTrue(TEXT("J: unbound effect still inherits both parameters"),
		!Values.bColorOverride && !Values.bIntensityOverride && Values.Color == DefaultColor && Values.Intensity == 1.0f);
	const float MainBefore = Main->GetComponent()->Intensity;
	Effect->SetAsset(Incompatible);
	Profile.LightingIntensity = 4.0f;
	CoherenciaVisualScene::Apply(Profile, World, Lighting, Niagara);
	TestEqual(TEXT("G/K: replaced Niagara system prevents partial scene application"), Main->GetComponent()->Intensity, MainBefore);

	World->DestroyActor(Effect->GetOwner());
	Error = FText::GetEmpty();
	TestFalse(TEXT("K: destroyed effect cannot be edited"), Niagara.ValidateApply(Profile, World, Error));
	TestFalse(TEXT("K: no restoration through invalid reference"), Niagara.CanRestore(World));
	TestTrue(TEXT("H/N: light restoration remains available"), Lighting.CanRestore(World));
	Lighting.Restore(World, true);
	TestEqual(TEXT("H/N: original directional intensity restored"), Main->GetComponent()->Intensity, 10.0f);
	TestEqual(TEXT("H/N: original ambient intensity restored"), Sky->GetLightComponent()->Intensity, 4.0f);
	return true;
}

#endif
