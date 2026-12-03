#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class UTexture2D;

// Runtime icon loader for the UI (CS-style round module icons). Modules name an icon in their
// manifest (e.g. "ui/tool_road.png", relative to the module root); drop that PNG in and the game
// loads it on next launch, otherwise the UI draws a generated placeholder. No cooked assets: files
// are read straight off disk, so modders (and we) can swap art without rebuilding.
//
// Paths are resolved relative to the repo root (the folder that holds Modules/, one level above the
// .uproject). Loaded textures are kept alive here for the cache's lifetime; brushes point at them.
class FCityIconCache
{
public:
	// Brush for the icon at RepoRelPath (e.g. "Modules/Core/ui/tool_road.png"), or nullptr if the
	// file is absent or cannot be decoded (the caller then draws a placeholder). Cached per path.
	const FSlateBrush* Get(const FString& RepoRelPath);

	// The folder that holds Modules/ — the base for every icon path.
	static FString RepoRoot();

private:
	TMap<FString, TSharedPtr<FSlateBrush>> Brushes;   // path -> loaded brush
	TArray<TStrongObjectPtr<UTexture2D>> Textures;    // keep the textures from being GC'd
	TSet<FString> Missing;                            // negative cache (don't retry a missing file)
};

// A shared white circle brush (a rounded box with a radius of half its size). Tint it per button via
// the owning border's BorderBackgroundColor to get CS-style round icon buttons.
const FSlateBrush* CityCircleBrush();

// A shared white rounded-pill brush (small corner radius). Tint via BorderBackgroundColor for the
// CS-style dark readout pills (population, buildings, city name, ...) on the bottom bar.
const FSlateBrush* CityPillBrush();
