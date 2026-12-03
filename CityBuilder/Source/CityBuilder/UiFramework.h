#pragma once

#include "CoreMinimal.h"

// Core UI framework (CLAUDE.md 6b): named value bindings (read) and named commands (send). Widgets only
// ever read values and fire commands by name (e.g. "Core.sim.population", "Core.time.setSpeed"); they own
// no game data. The game, modules and SimCore (via the bridge) register what they expose here. Modules
// will register through their manifests later; for now Core registers in code.
// A build tool shown in the toolbar. Modules register these; the core draws them in one consistent bar
// (the UnifiedUI lesson from docs/research/ui.md). ZoneValue > 0 marks a zoning paint tool.
struct FUiTool
{
	FName Id;
	FText Label;
	FName Category;                                          // NAME_None = ungrouped (e.g. Select)
	FLinearColor Accent = FLinearColor(0.45f, 0.45f, 0.5f);  // highlight colour when active
	int32 ZoneValue = 0;                                     // >0: paints this zone-grid value
	FString IconPath;                                        // repo-relative PNG (module convention); empty = placeholder
};

// A data-map overlay (info view). Category(cell) returns 0 (no tile) or 1..Palette.Num(); the renderer
// draws a tile in Palette[category-1]. An empty palette means "no overlay" (e.g. the None entry).
struct FUiOverlay
{
	FName Id;
	FText Label;
	TArray<FLinearColor> Palette;
	TFunction<int32(int32 CellX, int32 CellY)> Category;
	FString IconPath;                                        // repo-relative PNG (module convention); empty = placeholder
};

// One section of the building inspector. Build() fills Title/Body for the current selection and returns
// true if the section applies (false to skip). Modules register one per behavior they contribute.
struct FInspectorSection
{
	FName Id;
	TFunction<bool(FText& OutTitle, FText& OutBody)> Build;
};

class FUiFramework
{
public:
	using FValueFn = TFunction<FText()>;
	using FCommandFn = TFunction<void(const FString& Arg)>;

	void BindValue(FName Name, FValueFn Fn) { Values.Add(Name, MoveTemp(Fn)); }
	void BindCommand(FName Name, FCommandFn Fn) { Commands.Add(Name, MoveTemp(Fn)); }

	// Current value of a binding, or empty text if unknown.
	FText Read(FName Name) const
	{
		if (const FValueFn* Fn = Values.Find(Name))
		{
			return (*Fn)();
		}
		return FText::GetEmpty();
	}

	// Run a command with an optional string argument. Returns false if no such command.
	bool Run(FName Name, const FString& Arg = FString()) const
	{
		if (const FCommandFn* Fn = Commands.Find(Name))
		{
			(*Fn)(Arg);
			return true;
		}
		return false;
	}

	// Tool registry (toolbar is built from this).
	void RegisterTool(const FUiTool& Tool) { ToolList.Add(Tool); }
	const TArray<FUiTool>& Tools() const { return ToolList; }
	const FUiTool* FindTool(FName Id) const
	{
		for (const FUiTool& T : ToolList) { if (T.Id == Id) { return &T; } }
		return nullptr;
	}

	// Inspector sections (one per behavior/module), composed top-to-bottom for a selection.
	void RegisterInspectorSection(FName Id, TFunction<bool(FText&, FText&)> Fn) { Sections.Add({ Id, MoveTemp(Fn) }); }
	const TArray<FInspectorSection>& InspectorSections() const { return Sections; }

	// Data-map overlays (info views).
	void RegisterOverlay(const FUiOverlay& Overlay) { OverlayList.Add(Overlay); }
	const TArray<FUiOverlay>& Overlays() const { return OverlayList; }
	const FUiOverlay* FindOverlay(FName Id) const
	{
		for (const FUiOverlay& O : OverlayList) { if (O.Id == Id) { return &O; } }
		return nullptr;
	}

private:
	TMap<FName, FValueFn> Values;
	TMap<FName, FCommandFn> Commands;
	TArray<FUiTool> ToolList;
	TArray<FInspectorSection> Sections;
	TArray<FUiOverlay> OverlayList;
};
