#include "CoherenciaVisualLightingController.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CoherenciaVisualImageAnalyzer.h"
#include "CoherenciaVisualProfile.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoherenciaVisualLightingTest, "CoherenciaVisual.Phase3.Lighting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCoherenciaVisualLightingTest::RunTest(const FString& Parameters)
{
	// This world is separate from the open level and is never saved.
	UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false);
	if (!TestNotNull(TEXT("Temporary test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ADirectionalLight* Main = World->SpawnActor<ADirectionalLight>();
	ADirectionalLight* Unbound = World->SpawnActor<ADirectionalLight>();
	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	if (!TestNotNull(TEXT("Main fixture"), Main) || !TestNotNull(TEXT("Unbound fixture"), Unbound) || !TestNotNull(TEXT("Sky fixture"), Sky))
	{
		return false;
	}
	UDirectionalLightComponent* Direct = Main->GetComponent();
	UDirectionalLightComponent* Other = Unbound->GetComponent();
	USkyLightComponent* Ambient = Sky->GetLightComponent();
	Direct->SetMobility(EComponentMobility::Movable);
	Other->SetMobility(EComponentMobility::Movable);
	Ambient->SetMobility(EComponentMobility::Stationary);
	Direct->SetLightFColor(FColor(71, 133, 209));
	Direct->SetIntensity(10.0f);
	Ambient->SetLightColor(FLinearColor::White);
	Ambient->SetIntensity(4.0f);
	Other->SetIntensity(27.0f);
	const FColor OriginalDirect = Direct->LightColor;
	const FColor OriginalAmbient = Ambient->LightColor;
	const FColor OtherColor = Other->LightColor;

	const ECoherenciaLight Key = ECoherenciaLight::Main;
	const ECoherenciaLight Fill = ECoherenciaLight::Ambient;
	FCoherenciaVisualLightingController Controller;
	FCoherenciaVisualProfile Profile;
	Profile.Primary = FLinearColor::Red;
	Profile.Secondary = FLinearColor(0.12f, 0.36f, 0.72f);

	Controller.Bind(Key, Main, World);
	Controller.Bind(Fill, Main, World);
	TestFalse(TEXT("B: reject wrong actor for Sky Light"), Controller.HasBinding(Fill));
	Controller.Bind(Fill, Sky, World);
	TestTrue(TEXT("A: both supported actors are bound"), Controller.HasBinding(Key) && Controller.HasBinding(Fill));
	TestTrue(TEXT("A: both bound movable/stationary components can be edited"), Controller.CanApply(World));
	TestEqual(TEXT("B: binding did not modify intensity"), Direct->Intensity, 10.0f);
	TestFalse(TEXT("PIE/no editable world cannot apply"), Controller.CanApply(nullptr));

	Controller.SetIncluded(Fill, false);
	Controller.Apply(Profile, World);
	TestEqual(TEXT("Unchecked Sky Light preserves its color"), Ambient->LightColor, OriginalAmbient);
	Controller.SetIncluded(Fill, true);

	for (const float Factor : {0.0f, 1.0f, 1.5f, 2.0f})
	{
		Profile.LightingIntensity = Factor;
		const FCoherenciaLightPreview Proposed = Controller.Describe(Key, Profile, World);
		TestTrue(TEXT("D: proposed intensity uses the captured base"), Proposed.Proposed.IsSet()
			&& Proposed.Proposed->Intensity == 10.0f * Factor);
		Controller.Apply(Profile, World);
		TestEqual(TEXT("C: directional color matches the sRGB encoding"), Direct->LightColor, Profile.Primary.ToFColor(true));
		TestEqual(TEXT("C: Sky Light color matches the sRGB encoding"), Ambient->LightColor, Profile.Secondary.ToFColor(true));
		TestEqual(TEXT("D: directional factor"), Direct->Intensity, 10.0f * Factor);
		TestEqual(TEXT("D: atmospheric factor"), Ambient->Intensity, 4.0f * Factor);
	}
	Controller.Apply(Profile, World);
	TestEqual(TEXT("E: second application does not compound"), Direct->Intensity, 20.0f);
	TestTrue(TEXT("G: Undo application"), GEditor->UndoTransaction());
	TestEqual(TEXT("G: Undo restores previous directional intensity"), Direct->Intensity, 15.0f);
	TestEqual(TEXT("G: Undo restores previous ambient intensity"), Ambient->Intensity, 6.0f);
	TestTrue(TEXT("G: Redo application"), GEditor->RedoTransaction());
	TestEqual(TEXT("G: Redo restores both intensities"), Direct->Intensity + Ambient->Intensity, 28.0f);

	Direct->SetIntensity(19.0f);
	TestTrue(TEXT("F: manual change requires confirmation"), Controller.RestoreOverwritesEdits(World));
	Controller.Restore(World, false);
	TestEqual(TEXT("F: unconfirmed restore preserves manual change"), Direct->Intensity, 19.0f);
	Controller.Unbind(Key);
	TestEqual(TEXT("K: unbinding does not restore"), Direct->Intensity, 19.0f);
	Controller.Bind(Key, Main, World);
	TestTrue(TEXT("K: rebinding preserves the restoration snapshot"), Controller.CanRestore(World));
	Controller.Restore(World, true);
	TestEqual(TEXT("F: original directional color restored exactly"), Direct->LightColor, OriginalDirect);
	TestEqual(TEXT("F: original ambient color restored exactly"), Ambient->LightColor, OriginalAmbient);
	TestEqual(TEXT("F: original directional intensity restored"), Direct->Intensity, 10.0f);
	TestEqual(TEXT("F: original ambient intensity restored"), Ambient->Intensity, 4.0f);
	TestTrue(TEXT("G: Undo restore"), GEditor->UndoTransaction());
	TestEqual(TEXT("G: Undo restore recovers pre-restore intensity"), Direct->Intensity, 19.0f);
	TestTrue(TEXT("G: Redo restore"), GEditor->RedoTransaction());
	TestEqual(TEXT("G: Redo restore returns to original"), Direct->Intensity, 10.0f);

	FImage Image(1, 1, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	Image.AsBGRA8()[0] = FColor::Green;
	const FCoherenciaVisualAnalysis Analysis = CoherenciaVisualImage::Analyze(Image);
	Analysis.ApplyTo(Profile);
	TestEqual(TEXT("I: accepting image colors in profile leaves the scene alone"), Direct->LightColor, OriginalDirect);
	Controller.Apply(Profile, World);
	TestEqual(TEXT("I: explicit application changes color"), Direct->LightColor, FColor::Green);
	TestEqual(TEXT("J: unbound fixture keeps its intensity"), Other->Intensity, 27.0f);
	TestEqual(TEXT("J: unbound fixture keeps its color"), Other->LightColor, OtherColor);

	Ambient->SetMobility(EComponentMobility::Static);
	TestFalse(TEXT("Static included component blocks editing"), Controller.CanApply(World));
	Controller.Apply(Profile, World);
	TestEqual(TEXT("Blocked application protects unbound fixture"), Other->Intensity, 27.0f);
	World->DestroyActor(Main);
	TestFalse(TEXT("H: invalidated actor disables application"), Controller.CanApply(World));
	TestFalse(TEXT("H: invalidated actor has no proposed values"), Controller.Describe(Key, Profile, World).Proposed.IsSet());
	Controller.Restore(World, true);
	return true;
}

#endif
