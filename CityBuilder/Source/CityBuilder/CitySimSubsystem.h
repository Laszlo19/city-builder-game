#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Widgets/SWidget.h"
#include "SimBridge.h"
#include "UiFramework.h"
#include "CityIcons.h"
#include "CitySimSubsystem.generated.h"

class UUserWidget;

// Simulation speed selected from the HUD.
enum class ESimSpeed : uint8
{
	Paused,
	Normal,   // 1 simulated hour per real second
	Fast      // 6 simulated hours per real second
};

// Top-level app flow.
enum class EAppState : uint8
{
	Menu,      // main menu, no city
	Loading,   // generating or loading a city (off the game thread)
	InGame
};

// A drawn road segment (endpoints in SimCore metres). Nodes are segment endpoints for now; the SimCore
// graph hookup (commutes on roads) is a later slice.
struct FRoadSegment
{
	FVector2D A;
	FVector2D B;
};

// Owns the single authoritative SimCore simulation for a game world and drives the app flow:
// main menu -> (New City / Load City) -> running city. Generation and load run off the game thread
// so the UI never freezes. Shows the main menu and the in-game HUD.
UCLASS()
class CITYBUILDER_API UCitySimSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	FSimBridge* GetSim() const { return Bridge.Get(); }

	// The UI framework registry (named bindings + commands). Widgets read/send through this.
	FUiFramework& UI() const { return *Ui; }

	// Runtime icon loader (round module icons). Widgets ask for a tool/overlay icon by its path.
	FCityIconCache& Icons() const { return *IconCache; }

	// App flow (driven by the menu / keys).
	EAppState GetAppState() const { return State; }
	void NewCity();
	void LoadCity();
	void SaveCity();
	void QuitGame();
	void ReturnToMenu();
	bool HasSave() const;

	// Building inspector: select the building nearest a world point (SimCore metres), or deselect.
	void SelectBuildingAt(float XMeters, float YMeters);
	int32 GetSelectedBuilding() const { return SelectedBuilding; }

	// Tools + zoning. Tools are registered in the UI framework; the active one is a string id.
	FName GetToolId() const { return CurrentToolId; }
	void SetToolId(FName Id) { CurrentToolId = Id; bHasPendingRoad = false; if (CurrentToolPaints()) { SetOverlayId(FName(TEXT("zones"))); } }
	bool CurrentToolPaints() const;                     // true if the active tool paints a zone
	void PaintZoneAt(float XMeters, float YMeters);     // sets the cell under the point to the tool's zone

	// Dispatch a left-click at a world point (SimCore metres) to the active tool.
	void ToolClickAt(float XMeters, float YMeters);

	// Drawn roads (render-only for now; SimCore graph + commutes come in later slices).
	int32 RoadSegmentCount() const { return RoadSegments.Num(); }
	bool GetRoadSegment(int32 Index, FVector2D& OutA, FVector2D& OutB) const;
	bool ConsumeRoadsDirty() { const bool b = bRoadsDirty; bRoadsDirty = false; return b; }
	static constexpr int32 ZoneSide = 200;              // 200 cells across the 20 km map -> 100 m cells
	static float ZoneCellMeters() { return 20000.f / float(ZoneSide); }
	uint8 ZoneAt(int32 CellX, int32 CellY) const;

	// Data-map overlay (info view) currently shown. Renders via the renderer; see RegisterCoreUI.
	FName GetOverlayId() const { return CurrentOverlayId; }
	void SetOverlayId(FName Id) { CurrentOverlayId = Id; bZonesDirty = true; }
	bool ConsumeZonesDirty() { const bool b = bZonesDirty; bZonesDirty = false; return b; }

	// Speed control (HUD buttons / keys).
	void SetSpeed(ESimSpeed InSpeed) { Speed = InSpeed; }
	ESimSpeed GetSpeed() const { return Speed; }

	// Read-only stats for the HUD.
	bool IsReady() const { return State == EAppState::InGame && Bridge.IsValid(); }
	int64 Population() const { return Bridge ? (int64)Bridge->Population() : 0; }
	uint32 Day() const { return Bridge ? Bridge->Day() : 0; }
	int MinuteOfDay() const { return Bridge ? Bridge->MinuteOfDay() : 0; }
	double AvgCommuteMin() const { return Bridge ? Bridge->AvgCommuteMin() : 0.0; }
	int64 CitizenCount() const { return Bridge ? (int64)Bridge->CitizenCount() : 0; }
	int64 BuildingCount() const { return Bridge ? (int64)Bridge->BuildingCount() : 0; }
	float Fps() const { return SmoothedFps; }

private:
	double SpeedToMinutesPerSecond() const;
	void RegisterCoreUI();
	void EnsureWidgets();
	void ApplyInputMode();
	void EnterInGame();
	FString SavePath() const;

	TUniquePtr<FSimBridge> Bridge;
	TUniquePtr<FUiFramework> Ui;
	TUniquePtr<FCityIconCache> IconCache;
	TSharedPtr<SWidget> Hud;
	TSharedPtr<SWidget> Menu;              // Slate fallback menu (used until WBP_CityMenu exists)
	TSharedPtr<SWidget> Inspector;

	// UMG main menu (preferred): a Widget Blueprint deriving from UCityMenuWidget at
	// /Game/UI/WBP_CityMenu. Loaded if present; otherwise the Slate Menu above is used.
	UPROPERTY()
	TObjectPtr<UUserWidget> MenuWidget = nullptr;
	bool bTriedUmgMenu = false;
	int32 SelectedBuilding = -1;

	void RoadClickAt(float XMeters, float YMeters);

	FName CurrentToolId = FName(TEXT("select"));
	FName CurrentOverlayId = FName(TEXT("none"));
	TArray<uint8> ZoneGrid;        // ZoneSide*ZoneSide, 0 = unzoned, else the tool's ZoneValue
	bool bZonesDirty = false;      // overlay/zone data changed -> renderer rebuilds overlay tiles

	TArray<FRoadSegment> RoadSegments;
	FVector2D PendingRoadStart = FVector2D::ZeroVector;
	bool bHasPendingRoad = false;
	bool bRoadsDirty = false;

	EAppState State = EAppState::Menu;
	EAppState LastAppliedState = EAppState::Loading;   // force the first ApplyInputMode
	ESimSpeed Speed = ESimSpeed::Normal;
	float SmoothedFps = 0.f;

	int32 NumCitizens = 1000000;   // the 1M milestone
};
