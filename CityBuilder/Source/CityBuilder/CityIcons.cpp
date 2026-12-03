#include "CityIcons.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

FString FCityIconCache::RepoRoot()
{
	// The .uproject lives in CityBuilder/; Modules/ sits one level up at the repo root.
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT(".."));
}

const FSlateBrush* FCityIconCache::Get(const FString& RepoRelPath)
{
	if (RepoRelPath.IsEmpty())
	{
		return nullptr;
	}
	if (const TSharedPtr<FSlateBrush>* Found = Brushes.Find(RepoRelPath))
	{
		return Found->Get();
	}
	if (Missing.Contains(RepoRelPath))
	{
		return nullptr;
	}

	const FString Abs = FPaths::ConvertRelativePathToFull(FPaths::Combine(RepoRoot(), RepoRelPath));
	if (!FPaths::FileExists(Abs))
	{
		Missing.Add(RepoRelPath);
		return nullptr;
	}

	UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(Abs);
	if (!Texture)
	{
		UE_LOG(LogTemp, Warning, TEXT("CityIcons: could not decode %s"), *Abs);
		Missing.Add(RepoRelPath);
		return nullptr;
	}
	Texture->SRGB = true;
	Textures.Add(TStrongObjectPtr<UTexture2D>(Texture));

	TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
	Brush->SetResourceObject(Texture);
	Brush->ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
	Brush->DrawAs = ESlateBrushDrawType::Image;
	Brushes.Add(RepoRelPath, Brush);
	return Brush.Get();
}

const FSlateBrush* CityCircleBrush()
{
	// White so the owning border's BorderBackgroundColor sets the actual colour. 23 = half of 46,
	// so the rounded box is a full circle at the 46x46 icon-button size.
	static FSlateRoundedBoxBrush Brush(FLinearColor::White, 23.f, FVector2D(46.f, 46.f));
	return &Brush;
}

const FSlateBrush* CityPillBrush()
{
	// White, modest corner radius; the owning border tints it (dark) and stretches it to size.
	static FSlateRoundedBoxBrush Brush(FLinearColor::White, 7.f, FVector2D(120.f, 30.f));
	return &Brush;
}
