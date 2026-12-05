#include "CoherenciaVisualImageAnalyzer.h"
#include "CoherenciaVisualProfile.h"

namespace
{
	struct FColorBin
	{
		FVector3d Sum = FVector3d::ZeroVector;
		double Weight = 0.0;
	};
}

FCoherenciaVisualAnalysis CoherenciaVisualImage::Analyze(const FImage& Image)
{
	FCoherenciaVisualAnalysis Result;
	if (Image.Format != ERawImageFormat::BGRA8 || Image.GammaSpace != EGammaSpace::sRGB || Image.NumSlices != 1)
	{
		return Result;
	}

	const TArrayView64<const FColor> Pixels = Image.AsBGRA8();
	const int64 SampleCount = FMath::Min<int64>(Pixels.Num(), 50000);
	TArray<FColorBin> Bins;
	Bins.SetNum(4096);
	double SumLuminance = 0.0;
	double SumSaturation = 0.0;
	double TotalWeight = 0.0;

	const auto Accumulate = [&](FColor Pixel)
	{
		if (Pixel.A == 0)
		{
			return;
		}

		// Quantize sRGB to 4 bits per channel, but average the actual linear RGB colors.
		const int32 BinId = ((Pixel.R >> 4) << 8) | ((Pixel.G >> 4) << 4) | (Pixel.B >> 4);
		const FLinearColor Linear(Pixel);
		const double Weight = Pixel.A / 255.0;
		FColorBin& Bin = Bins[BinId];
		Bin.Sum += FVector3d(Linear.R, Linear.G, Linear.B) * Weight;
		Bin.Weight += Weight;

		const int32 MaxChannel = FMath::Max3(Pixel.R, Pixel.G, Pixel.B);
		const int32 MinChannel = FMath::Min3(Pixel.R, Pixel.G, Pixel.B);
		const double Saturation = MaxChannel > 0 ? (MaxChannel - MinChannel) / double(MaxChannel) : 0.0;
		SumLuminance += Weight * (0.2126 * Linear.R + 0.7152 * Linear.G + 0.0722 * Linear.B);
		SumSaturation += Weight * Saturation;
		TotalWeight += Weight;
	};

	for (int64 Sample = 0; Sample < SampleCount; ++Sample)
	{
		const int64 Begin = Sample * Pixels.Num() / SampleCount;
		const int64 End = (Sample + 1) * Pixels.Num() / SampleCount;
		// A fixed integer mix avoids periodically sampling the same columns in striped images.
		uint32 Pattern = static_cast<uint32>(Sample) + 1u;
		Pattern ^= Pattern << 13;
		Pattern ^= Pattern >> 17;
		Pattern ^= Pattern << 5;
		Accumulate(Pixels[Begin + Pattern % (End - Begin)]);
	}

	// A sparse transparent image can have visible pixels outside the sample.
	// Find a visible pixel before deciding the image has no analyzable colors.
	if (TotalWeight == 0.0 && SampleCount < Pixels.Num())
	{
		for (const FColor Pixel : Pixels)
		{
			if (Pixel.A != 0)
			{
				Accumulate(Pixel);
				break;
			}
		}
	}
	if (TotalWeight == 0.0)
	{
		return Result;
	}

	TArray<int32> OccupiedBins;
	for (int32 Index = 0; Index < Bins.Num(); ++Index)
	{
		if (Bins[Index].Weight > 0.0)
		{
			OccupiedBins.Add(Index);
		}
	}
	OccupiedBins.Sort([&Bins](int32 A, int32 B)
	{
		return Bins[A].Weight == Bins[B].Weight ? A < B : Bins[A].Weight > Bins[B].Weight;
	});

	for (int32 Index = 0; Index < FMath::Min(5, OccupiedBins.Num()); ++Index)
	{
		const FColorBin& Bin = Bins[OccupiedBins[Index]];
		const FVector3d Mean = Bin.Sum / Bin.Weight;
		Result.Palette.Add({FLinearColor(Mean.X, Mean.Y, Mean.Z), float(Bin.Weight / TotalWeight)});
	}
	Result.MeanLuminance = FMath::Clamp(float(SumLuminance / TotalWeight), 0.0f, 1.0f);
	Result.MeanSaturation = FMath::Clamp(float(SumSaturation / TotalWeight), 0.0f, 1.0f);
	return Result;
}

void FCoherenciaVisualAnalysis::ApplyTo(FCoherenciaVisualProfile& Profile) const
{
	if (Palette.IsEmpty())
	{
		return;
	}

	Profile.Primary = Palette[0].Color;
	if (Palette.Num() > 1)
	{
		Profile.Secondary = Palette[1].Color;
	}
	// A normalized image statistic becomes an editable 0–4 multiplier.
	Profile.LightingIntensity = FMath::Lerp(FCoherenciaVisualProfile::MinIntensity, FCoherenciaVisualProfile::MaxIntensity, MeanLuminance);
}
