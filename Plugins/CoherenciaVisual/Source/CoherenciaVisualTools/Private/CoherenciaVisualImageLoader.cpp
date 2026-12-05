#include "CoherenciaVisualImageLoader.h"

#include "DesktopPlatformModule.h"
#include "HAL/PlatformFileManager.h"
#include "IDesktopPlatform.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

#define LOCTEXT_NAMESPACE "CoherenciaVisualImageLoader"

bool CoherenciaVisualImage::SelectFile(const void* ParentWindow, FString& OutPath, FText& OutError)
{
	OutError = FText::GetEmpty();
	IDesktopPlatform* Desktop = FDesktopPlatformModule::Get();
	if (!Desktop)
	{
		OutError = LOCTEXT("DialogUnavailable", "El selector de archivos no está disponible.");
		return false;
	}

	TArray<FString> Files;
	if (!Desktop->OpenFileDialog(ParentWindow, LOCTEXT("DialogTitle", "Seleccionar imagen de referencia").ToString(),
		FPaths::ProjectDir(), FString(), TEXT("Imágenes (*.png;*.jpg;*.jpeg)|*.png;*.jpg;*.jpeg"), EFileDialogFlags::None, Files)
		|| Files.Num() != 1)
	{
		return false;
	}

	OutPath = MoveTemp(Files[0]);
	return true;
}

bool CoherenciaVisualImage::LoadFile(const FString& Path, FImage& OutImage, FText& OutError)
{
	constexpr int64 MaxFileBytes = 20 * 1024 * 1024;
	constexpr int64 MaxDimension = 4096;
	constexpr int64 MaxPixels = MaxDimension * MaxDimension;

	OutError = FText::GetEmpty();
	if (Path.IsEmpty())
	{
		OutError = LOCTEXT("EmptyPath", "No se recibió una ruta de imagen.");
		return false;
	}

	// DesktopPlatform on Windows returns paths relative to Unreal's executable directory.
	FString Normalized = FPaths::ConvertRelativePathToFull(Path);
	FPaths::NormalizeFilename(Normalized);
	if (FPaths::IsRelative(Normalized) || Normalized.StartsWith(TEXT("//")))
	{
		OutError = LOCTEXT("LocalPath", "Selecciona un archivo en una ruta local.");
		return false;
	}

	const FString Extension = FPaths::GetExtension(Normalized).ToLower();
	const EImageFormat Expected = Extension == TEXT("png") ? EImageFormat::PNG
		: (Extension == TEXT("jpg") || Extension == TEXT("jpeg")) ? EImageFormat::JPEG : EImageFormat::Invalid;
	if (Expected == EImageFormat::Invalid)
	{
		OutError = LOCTEXT("UnsupportedFormat", "El formato no es compatible. Selecciona PNG, JPG o JPEG.");
		return false;
	}

	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	TUniquePtr<IFileHandle> File(PlatformFile.OpenRead(*Normalized));
	const int64 Size = File ? File->Size() : -1;
	if (Size <= 0)
	{
		OutError = LOCTEXT("ReadFailed", "No se pudo leer el archivo seleccionado o está vacío.");
		return false;
	}
	if (Size > MaxFileBytes)
	{
		OutError = LOCTEXT("FileTooLarge", "El archivo supera el máximo de 20 MB.");
		return false;
	}

	TArray64<uint8> Bytes;
	Bytes.SetNumUninitialized(Size);
	if (!File->Read(Bytes.GetData(), Size))
	{
		OutError = LOCTEXT("IncompleteRead", "No se pudo leer el archivo completo.");
		return false;
	}

	IImageWrapperModule* Module = FModuleManager::LoadModulePtr<IImageWrapperModule>("ImageWrapper");
	if (!Module)
	{
		OutError = LOCTEXT("DecoderUnavailable", "El decodificador de imágenes no está disponible.");
		return false;
	}
	if (Module->DetectImageFormat(Bytes.GetData(), Size) != Expected)
	{
		OutError = LOCTEXT("FormatMismatch", "El contenido del archivo no coincide con su extensión PNG o JPEG.");
		return false;
	}

	TSharedPtr<IImageWrapper> Wrapper = Module->CreateImageWrapper(Expected);
	if (!Wrapper || !Wrapper->SetCompressed(Bytes.GetData(), Size))
	{
		OutError = LOCTEXT("InvalidHeader", "La cabecera de la imagen es inválida o está dañada.");
		return false;
	}

	const int64 Width = Wrapper->GetWidth();
	const int64 Height = Wrapper->GetHeight();
	if (Width < 1 || Height < 1 || Width > MaxDimension || Height > MaxDimension || Width * Height > MaxPixels)
	{
		OutError = LOCTEXT("Dimensions", "La imagen supera el máximo de 4096 × 4096 píxeles o sus dimensiones son inválidas.");
		return false;
	}

	// UE 5.5 exposes decoding to other modules through IImageWrapperModule.
	// Release the header wrapper's copy before decoding the same validated bytes.
	Wrapper.Reset();
	FImage Decoded;
	if (!Module->DecompressImage(Bytes.GetData(), Size, Decoded) || Decoded.SizeX != Width || Decoded.SizeY != Height || Decoded.NumSlices != 1)
	{
		OutError = LOCTEXT("DecodeFailed", "No se pudo decodificar la imagen. El archivo puede estar dañado.");
		return false;
	}

	if (Decoded.Format == ERawImageFormat::BGRA8 && Decoded.GammaSpace == EGammaSpace::sRGB)
	{
		OutImage = MoveTemp(Decoded);
	}
	else
	{
		Decoded.CopyTo(OutImage, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
