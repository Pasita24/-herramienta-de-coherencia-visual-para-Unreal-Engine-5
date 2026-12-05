#include "CoherenciaVisualImageAnalyzer.h"
#include "CoherenciaVisualImageLoader.h"
#include "CoherenciaVisualProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SCoherenciaVisualPanel.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "IImageWrapperModule.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Styling/SlateTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoherenciaVisualReferenceTest, "CoherenciaVisual.Phase2.LocalReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCoherenciaVisualReferenceTest::RunTest(const FString& Parameters)
{
	const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Diagnostics/Phase2/Fixtures"));
	IFileManager::Get().MakeDirectory(*Directory, true);
	IImageWrapperModule& Codec = FModuleManager::LoadModuleChecked<IImageWrapperModule>("ImageWrapper");

	const auto WriteImage = [&](const TCHAR* Name, const FImage& Image, EImageFormat Format = EImageFormat::PNG)
	{
		TArray64<uint8> Bytes;
		return Codec.CompressImage(Bytes, Format, Image) && FFileHelper::SaveArrayToFile(Bytes, *(Directory / Name));
	};
	const auto Load = [&](const TCHAR* Name, FImage& Image)
	{
		FText Error;
		const bool bLoaded = CoherenciaVisualImage::LoadFile(Directory / Name, Image, Error);
		if (!bLoaded)
		{
			AddError(FString::Printf(TEXT("%s: %s"), Name, *Error.ToString()));
		}
		return bLoaded;
	};

	FImage Source(64, 32, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	for (FColor& Pixel : Source.AsBGRA8())
	{
		Pixel = FColor::Blue;
	}

	FImage Reference;
	if (!TestTrue(TEXT("Create uniform blue PNG"), WriteImage(TEXT("azul.png"), Source)) || !Load(TEXT("azul.png"), Reference))
	{
		return false;
	}
	const FCoherenciaVisualAnalysis Blue = CoherenciaVisualImage::Analyze(Reference);
	TestEqual(TEXT("A: uniform image has one color"), Blue.Palette.Num(), 1);
	if (Blue.Palette.Num() == 1)
	{
		TestEqual(TEXT("A: BGRA decode preserves blue"), Blue.Palette[0].Color.ToFColor(true), FColor::Blue);
		TestEqual(TEXT("A: blue occupies all visible pixels"), Blue.Palette[0].Proportion, 1.0f);
	}
	TestTrue(TEXT("A: blue luminance is 0.0722"), FMath::IsNearlyEqual(Blue.MeanLuminance, 0.0722f));
	TestEqual(TEXT("A: blue HSV saturation is 1"), Blue.MeanSaturation, 1.0f);

	for (int64 Index = 0; Index < Source.AsBGRA8().Num(); ++Index)
	{
		Source.AsBGRA8()[Index] = (Index % Source.SizeX) < Source.SizeX / 2 ? FColor::Red : FColor::Green;
	}
	if (!TestTrue(TEXT("Create two-color PNG"), WriteImage(TEXT("rojo-verde.png"), Source)) || !Load(TEXT("rojo-verde.png"), Reference))
	{
		return false;
	}
	const FCoherenciaVisualAnalysis Split = CoherenciaVisualImage::Analyze(Reference);
	const FCoherenciaVisualAnalysis Repeat = CoherenciaVisualImage::Analyze(Reference);
	if (TestEqual(TEXT("B/G: second file produces two groups"), Split.Palette.Num(), 2)
		&& TestEqual(TEXT("B: same image produces same group count"), Repeat.Palette.Num(), 2))
	{
		for (int32 Index = 0; Index < 2; ++Index)
		{
			TestEqual(TEXT("B: equal regions have equal proportions"), Split.Palette[Index].Proportion, 0.5f);
			TestEqual(TEXT("B: repeated analysis preserves order and color"),
				Split.Palette[Index].Color.ToFColor(true), Repeat.Palette[Index].Color.ToFColor(true));
		}
		TestEqual(TEXT("B: first group is green"), Split.Palette[0].Color.ToFColor(true), FColor::Green);
		TestEqual(TEXT("B: second group is red"), Split.Palette[1].Color.ToFColor(true), FColor::Red);
	}
	TestEqual(TEXT("B: luminance repeats exactly"), Split.MeanLuminance, Repeat.MeanLuminance);
	TestEqual(TEXT("B: saturation repeats exactly"), Split.MeanSaturation, Repeat.MeanSaturation);

	for (FColor& Pixel : Source.AsBGRA8())
	{
		Pixel = FColor(20, 20, 20);
	}
	if (!TestTrue(TEXT("Create dark JPG"), WriteImage(TEXT("oscura.jpg"), Source, EImageFormat::JPEG)) || !Load(TEXT("oscura.jpg"), Reference))
	{
		return false;
	}
	const float Dark = CoherenciaVisualImage::Analyze(Reference).MeanLuminance;
	for (FColor& Pixel : Source.AsBGRA8())
	{
		Pixel = FColor(220, 220, 220);
	}
	if (!TestTrue(TEXT("Create bright JPEG"), WriteImage(TEXT("clara.jpeg"), Source, EImageFormat::JPEG)) || !Load(TEXT("clara.jpeg"), Reference))
	{
		return false;
	}
	const float Bright = CoherenciaVisualImage::Analyze(Reference).MeanLuminance;
	TestTrue(TEXT("C: dark JPEG is darker than bright JPEG"), Dark < 0.02f && Bright > 0.65f);

	const TCHAR* Invalid[] = {TEXT("corrupta.png"), TEXT("incompatible.txt")};
	for (const TCHAR* Name : Invalid)
	{
		TestTrue(TEXT("Create invalid local file"), FFileHelper::SaveStringToFile(TEXT("archivo deliberadamente inválido"), *(Directory / Name)));
		FText Error;
		TestFalse(TEXT("D: reject invalid file"), CoherenciaVisualImage::LoadFile(Directory / Name, Reference, Error));
		TestFalse(TEXT("D: report reason"), Error.IsEmpty());
		TestEqual(TEXT("D: prior image remains valid"), CoherenciaVisualImage::Analyze(Reference).MeanLuminance, Bright);
	}

	FCoherenciaVisualProfile Profile;
	Profile.Primary = FLinearColor::Yellow;
	Profile.LightingIntensity = 2.3f;
	Profile.VfxIntensity = 3.0f;
	Profile.SetVfxColor(FLinearColor::Red);
	const FCoherenciaVisualAnalysis Proposal = CoherenciaVisualImage::Analyze(Reference);
	TestEqual(TEXT("E: analyzing preserves manual primary"), Profile.Primary, FLinearColor::Yellow);
	TestEqual(TEXT("E: analyzing preserves manual intensity"), Profile.LightingIntensity, 2.3f);
	Proposal.ApplyTo(Profile);
	TestTrue(TEXT("E: explicit application changes primary"), Profile.Primary != FLinearColor::Yellow);
	TestTrue(TEXT("E: intensity equals four times luminance"), FMath::IsNearlyEqual(Profile.LightingIntensity, 4.0f * Bright));
	TestEqual(TEXT("F: independent VFX color stays red"), Profile.GetVfxColor(), FLinearColor::Red);
	Profile.bLinkVfxColor = true;
	Split.ApplyTo(Profile);
	TestEqual(TEXT("F: linked VFX follows primary"), Profile.GetVfxColor(), Profile.Primary);
	TestEqual(TEXT("F: VFX intensity survives application"), Profile.VfxIntensity, 3.0f);
	Profile.bLinkVfxColor = false;
	TestEqual(TEXT("F: unlinking restores independent choice"), Profile.GetVfxColor(), FLinearColor::Red);

	Profile = {};
	TestEqual(TEXT("H: resetting profile restores intensity"), Profile.LightingIntensity, 1.0f);
	TestFalse(TEXT("H: resetting profile restores link"), Profile.bLinkVfxColor);
	TestEqual(TEXT("H: resetting profile retains reference data"), CoherenciaVisualImage::Analyze(Reference).MeanLuminance, Bright);
	Reference = {};
	TestTrue(TEXT("H: clearing reference clears its analysis input"), CoherenciaVisualImage::Analyze(Reference).Palette.IsEmpty());
	TestEqual(TEXT("H: clearing reference preserves profile intensity"), Profile.LightingIntensity, 1.0f);

	for (FColor& Pixel : Source.AsBGRA8())
	{
		Pixel = FColor(255, 0, 0, 0);
	}
	TestTrue(TEXT("Transparent pixels contribute no palette"), CoherenciaVisualImage::Analyze(Source).Palette.IsEmpty());
	Source.AsBGRA8()[0] = FColor(0, 0, 255, 128);
	Source.AsBGRA8()[1] = FColor(0, 255, 0, 255);
	const FCoherenciaVisualAnalysis Alpha = CoherenciaVisualImage::Analyze(Source);
	if (TestEqual(TEXT("Partial alpha produces two visible groups"), Alpha.Palette.Num(), 2))
	{
		TestTrue(TEXT("Partial alpha contributes proportionally"), FMath::IsNearlyEqual(Alpha.Palette[0].Proportion, 255.0f / 383.0f));
	}

	FImage Oversized(4097, 1, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	for (FColor& Pixel : Oversized.AsBGRA8())
	{
		Pixel = FColor::White;
	}
	TestTrue(TEXT("Create an image that exceeds the dimension limit"), WriteImage(TEXT("demasiado-ancha.png"), Oversized));
	FText LimitError;
	TestFalse(TEXT("Reject large dimensions before decoding"), CoherenciaVisualImage::LoadFile(Directory / TEXT("demasiado-ancha.png"), Reference, LimitError));
	TestTrue(TEXT("Dimension error explains the limit"), LimitError.ToString().Contains(TEXT("4096")));

	FImage Large(4096, 4096, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	for (FColor& Pixel : Large.AsBGRA8())
	{
		Pixel = FColor::Blue;
	}
	if (!TestTrue(TEXT("Create maximum-size local PNG"), WriteImage(TEXT("azul-4096.png"), Large)))
	{
		return false;
	}
	Large = {};

	// Exercise the same widget actions as the buttons, starting after the native file dialog.
	const TSharedRef<SCoherenciaVisualPanel> Panel = SNew(SCoherenciaVisualPanel);
	Panel->Profile.Primary = FLinearColor::Yellow;
	Panel->Profile.VfxIntensity = 3.0f;
	Panel->SetLinked(ECheckBoxState::Checked);
	const double LoadStart = FPlatformTime::Seconds();
	Panel->LoadReference(Directory / TEXT("azul-4096.png"));
	const double LoadMs = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
	if (!TestTrue(TEXT("G: create preview texture"), Panel->PreviewTexture.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("G: GPU preview is bounded"), Panel->PreviewTexture->GetSizeX(), 512);
	const double AnalysisStart = FPlatformTime::Seconds();
	Panel->AnalyzeReference();
	const double AnalysisMs = (FPlatformTime::Seconds() - AnalysisStart) * 1000.0;
	TestEqual(TEXT("A: sampled 4096 image still has one color"), Panel->Analysis.Palette.Num(), 1);
	TestEqual(TEXT("E: panel retains manual primary after analyzing"), Panel->Profile.Primary, FLinearColor::Yellow);
	Panel->ApplyAnalysis();
	TestEqual(TEXT("E: panel applies blue on request"), Panel->Profile.Primary, FLinearColor::Blue);
	TestEqual(TEXT("F: panel VFX follows accepted primary"), Panel->Profile.GetVfxColor(), FLinearColor::Blue);
	TestEqual(TEXT("F: panel retains artist VFX intensity"), Panel->Profile.VfxIntensity, 3.0f);

	const UTexture2D* OldTexture = Panel->PreviewTexture.Get();
	Panel->LoadReference(Directory / TEXT("corrupta.png"));
	TestTrue(TEXT("D: panel reports invalid file and keeps prior preview"),
		!Panel->ReferenceError.IsEmpty() && Panel->PreviewTexture.Get() == OldTexture);
	// Match the path returned by DesktopPlatformWindows after the user clicks Open.
	const FString DialogPath = IFileManager::Get().ConvertToRelativePath(*(Directory / TEXT("rojo-verde.png")));
	TestTrue(TEXT("G: native dialog path is relative"), FPaths::IsRelative(DialogPath));
	Panel->LoadReference(DialogPath);
	TestEqual(TEXT("G: native dialog path updates the displayed name"), Panel->ReferenceName, FString(TEXT("rojo-verde.png")));
	TestTrue(TEXT("G: native dialog path leaves no load error"), Panel->ReferenceError.IsEmpty());
	TestTrue(TEXT("G: replacement brush uses the new texture"),
		Panel->PreviewTexture.IsValid() && Panel->PreviewTexture.Get() != OldTexture
		&& Panel->PreviewBrush.GetResourceObject() == Panel->PreviewTexture.Get());
	TestTrue(TEXT("G: replacement clears the previous analysis"), Panel->Analysis.Palette.IsEmpty());
	Panel->AnalyzeReference();
	TestEqual(TEXT("G: replacement analyzes the new pixels"), Panel->Analysis.Palette.Num(), 2);
	Panel->ResetProfile();
	TestTrue(TEXT("H: panel reset leaves preview and analysis intact"),
		Panel->Profile.LightingIntensity == 1.0f && Panel->Analysis.Palette.Num() == 2 && Panel->PreviewTexture.IsValid());
	Panel->Profile.LightingIntensity = 2.0f;
	Panel->ClearReference();
	TestTrue(TEXT("H: clearing releases the preview and analysis"),
		!Panel->PreviewTexture.IsValid() && !Panel->PreviewBrush.GetResourceObject() && Panel->Analysis.Palette.IsEmpty());
	TestEqual(TEXT("H: clearing preserves the panel profile"), Panel->Profile.LightingIntensity, 2.0f);

	AddInfo(FString::Printf(TEXT("Local fixture luminance: blue=%.4f, dark JPEG=%.4f, bright JPEG=%.4f"), Blue.MeanLuminance, Dark, Bright));
	AddInfo(FString::Printf(TEXT("4096 PNG: load and preview %.1f ms, analysis %.1f ms"), LoadMs, AnalysisMs));
	return true;
}

#endif
