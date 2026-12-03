#include "CitySimSubsystem.h"

#include "SimBridge.h"
#include "SCityHud.h"
#include "SCityMenu.h"
#include "SCityInspector.h"
#include "CityMenuWidget.h"
#include "Blueprint/UserWidget.h"
#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"

#include <string>

bool UCitySimSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->IsGameWorld();
	}
	return false;
}

void UCitySimSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Ui = MakeUnique<FUiFramework>();
	IconCache = MakeUnique<FCityIconCache>();
	RegisterCoreUI();
}

void UCitySimSubsystem::RegisterCoreUI()
{
	// Value bindings (read by the UI). Safe before a city exists: they return 0/empty until InGame.
	Ui->BindValue(TEXT("Core.sim.population"), [this] { return FText::AsNumber(Population()); });
	Ui->BindValue(TEXT("Core.sim.clock"), [this]
	{
		const int M = MinuteOfDay();
		return FText::FromString(FString::Printf(TEXT("Day %u  %02d:%02d"), Day(), M / 60, M % 60));
	});
	Ui->BindValue(TEXT("Core.sim.avgCommute"), [this] { return FText::FromString(FString::Printf(TEXT("%.1f min"), AvgCommuteMin())); });
	Ui->BindValue(TEXT("Core.sim.buildings"), [this] { return FText::AsNumber(BuildingCount()); });
	Ui->BindValue(TEXT("Core.sim.fps"), [this] { return FText::FromString(FString::Printf(TEXT("%.0f"), Fps())); });
	Ui->BindValue(TEXT("Core.time.speedLabel"), [this]
	{
		return FText::FromString(GetSpeed() == ESimSpeed::Paused ? TEXT("Paused") : GetSpeed() == ESimSpeed::Fast ? TEXT("Fast") : TEXT("1x"));
	});
	Ui->BindValue(TEXT("Core.time.speedId"), [this]
	{
		return FText::FromString(GetSpeed() == ESimSpeed::Paused ? TEXT("paused") : GetSpeed() == ESimSpeed::Fast ? TEXT("fast") : TEXT("normal"));
	});
	Ui->BindValue(TEXT("Core.tool.currentId"), [this] { return FText::FromName(CurrentToolId); });
	Ui->BindValue(TEXT("Core.city.name"), [this] { return FText::FromString(TEXT("New City")); });   // placeholder until named cities exist

	// Register Core's tools; the toolbar is built from this list. The IconPath is a repo-relative PNG
	// following the module convention: drop that file in and the round button shows it, else a
	// placeholder (see Modules/Core/ui/README.md).
	Ui->RegisterTool({ TEXT("select"), FText::FromString(TEXT("Select")), NAME_None, FLinearColor(0.45f, 0.45f, 0.5f), 0, TEXT("Modules/Core/ui/tool_select.png") });
	Ui->RegisterTool({ TEXT("road"), FText::FromString(TEXT("Road")), TEXT("Build"), FLinearColor(0.55f, 0.55f, 0.6f), 0, TEXT("Modules/Core/ui/tool_road.png") });
	Ui->RegisterTool({ TEXT("zoneR"), FText::FromString(TEXT("Residential")), TEXT("Zones"), FLinearColor(0.22f, 0.6f, 0.28f), 1, TEXT("Modules/Core/ui/tool_zone_residential.png") });
	Ui->RegisterTool({ TEXT("zoneC"), FText::FromString(TEXT("Commercial")),  TEXT("Zones"), FLinearColor(0.22f, 0.4f, 0.78f), 2, TEXT("Modules/Core/ui/tool_zone_commercial.png") });
	Ui->RegisterTool({ TEXT("zoneI"), FText::FromString(TEXT("Industrial")),  TEXT("Zones"), FLinearColor(0.78f, 0.68f, 0.15f), 3, TEXT("Modules/Core/ui/tool_zone_industrial.png") });

	// Commands (sent by the UI). Argument is a small string id where one is needed.
	Ui->BindCommand(TEXT("Core.time.setSpeed"), [this](const FString& A)
	{
		SetSpeed(A == TEXT("paused") ? ESimSpeed::Paused : A == TEXT("fast") ? ESimSpeed::Fast : ESimSpeed::Normal);
	});
	Ui->BindCommand(TEXT("Core.tool.set"), [this](const FString& A) { SetToolId(FName(*A)); });
	Ui->BindCommand(TEXT("Core.app.save"),    [this](const FString&) { SaveCity(); });
	Ui->BindCommand(TEXT("Core.app.menu"),    [this](const FString&) { ReturnToMenu(); });
	Ui->BindCommand(TEXT("Core.app.newCity"), [this](const FString&) { NewCity(); });
	Ui->BindCommand(TEXT("Core.app.loadCity"),[this](const FString&) { LoadCity(); });
	Ui->BindCommand(TEXT("Core.app.quit"),    [this](const FString&) { QuitGame(); });

	// Inspector sections (one per concern; modules add more later). Both read the selected building.
	Ui->RegisterInspectorSection(TEXT("Core.building"), [this](FText& Title, FText& Body) -> bool
	{
		const int32 Index = GetSelectedBuilding();
		FSimBridge* B = GetSim();
		if (Index < 0 || !B || static_cast<size_t>(Index) >= B->BuildingCount())
		{
			return false;
		}
		const FSimBridge::FBuildingView V = B->GetBuilding(static_cast<size_t>(Index));
		const bool bRes = (V.Kind == 0);
		const uint32 Occ = V.Occupied, Cap = V.Capacity;
		const float Pct = Cap > 0 ? 100.f * float(Occ) / float(Cap) : 0.f;
		const uint32 Free = Cap > Occ ? Cap - Occ : 0u;
		const FString Status = bRes
			? (Free > 0 ? FString::Printf(TEXT("%u homes vacant"), Free) : TEXT("Fully occupied"))
			: (Free > 0 ? FString::Printf(TEXT("%u jobs open"), Free) : TEXT("Fully staffed"));
		Title = FText::FromString(bRes ? TEXT("Residential") : TEXT("Workplace"));
		Body = FText::FromString(FString::Printf(TEXT("%s: %u / %u  (%.0f%%)\n%s"),
			bRes ? TEXT("Residents") : TEXT("Jobs filled"), Occ, Cap, Pct, *Status));
		return true;
	});
	Ui->RegisterInspectorSection(TEXT("Core.zoning"), [this](FText& Title, FText& Body) -> bool
	{
		const int32 Index = GetSelectedBuilding();
		FSimBridge* B = GetSim();
		if (Index < 0 || !B || static_cast<size_t>(Index) >= B->BuildingCount())
		{
			return false;
		}
		const FSimBridge::FBuildingView V = B->GetBuilding(static_cast<size_t>(Index));
		const float Cell = ZoneCellMeters();
		const uint8 Z = ZoneAt(FMath::FloorToInt(V.X / Cell), FMath::FloorToInt(V.Y / Cell));
		const TCHAR* Name = Z == 1 ? TEXT("Residential") : Z == 2 ? TEXT("Commercial") : Z == 3 ? TEXT("Industrial") : TEXT("Unzoned");
		Title = FText::FromString(TEXT("Zoning"));
		Body = FText::FromString(FString::Printf(TEXT("Painted zone here: %s"), Name));
		return true;
	});

	// Data-map overlays (info views). None draws nothing; Zones colours each cell by its painted zone.
	Ui->RegisterOverlay({ TEXT("none"), FText::FromString(TEXT("Clear view")), {}, [](int32, int32) { return 0; },
		TEXT("Modules/Core/ui/view_none.png") });
	Ui->RegisterOverlay({ TEXT("zones"), FText::FromString(TEXT("Zones")),
		{ FLinearColor(0.22f, 0.6f, 0.28f), FLinearColor(0.22f, 0.4f, 0.78f), FLinearColor(0.78f, 0.68f, 0.15f) },
		[this](int32 CellX, int32 CellY) { return static_cast<int32>(ZoneAt(CellX, CellY)); },
		TEXT("Modules/Core/ui/view_zones.png") });

	Ui->BindValue(TEXT("Core.overlay.currentId"), [this] { return FText::FromName(CurrentOverlayId); });
	Ui->BindCommand(TEXT("Core.overlay.set"), [this](const FString& A) { SetOverlayId(FName(*A)); });
}

void UCitySimSubsystem::Deinitialize()
{
	if (GEngine && GEngine->GameViewport)
	{
		if (Hud.IsValid())       { GEngine->GameViewport->RemoveViewportWidgetContent(Hud.ToSharedRef()); }
		if (Menu.IsValid())      { GEngine->GameViewport->RemoveViewportWidgetContent(Menu.ToSharedRef()); }
		if (Inspector.IsValid()) { GEngine->GameViewport->RemoveViewportWidgetContent(Inspector.ToSharedRef()); }
	}
	if (MenuWidget)
	{
		MenuWidget->RemoveFromParent();
		MenuWidget = nullptr;
	}
	Hud.Reset();
	Menu.Reset();
	Inspector.Reset();
	Bridge.Reset();
	Super::Deinitialize();
}

TStatId UCitySimSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCitySimSubsystem, STATGROUP_Tickables);
}

double UCitySimSubsystem::SpeedToMinutesPerSecond() const
{
	switch (Speed)
	{
	case ESimSpeed::Paused: return 0.0;
	case ESimSpeed::Fast:   return 360.0;
	case ESimSpeed::Normal:
	default:                return 60.0;
	}
}

FString UCitySimSubsystem::SavePath() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Cities"), TEXT("city.simcity"));
}

bool UCitySimSubsystem::HasSave() const
{
	return IFileManager::Get().FileExists(*SavePath());
}

void UCitySimSubsystem::EnsureWidgets()
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}
	if (!Hud.IsValid())
	{
		TSharedRef<SCityHud> W = SNew(SCityHud).Sim(this);
		GEngine->GameViewport->AddViewportWidgetContent(W, 10);
		Hud = W;
	}
	// Prefer the UMG menu (a Widget Blueprint designed in-editor); fall back to the Slate menu when
	// the Blueprint doesn't exist yet, so the game always has a working menu.
	if (!MenuWidget && !Menu.IsValid() && !bTriedUmgMenu)
	{
		bTriedUmgMenu = true;
		TSoftClassPtr<UCityMenuWidget> MenuClass(FSoftObjectPath(TEXT("/Game/UI/WBP_CityMenu.WBP_CityMenu_C")));
		if (UClass* Cls = MenuClass.LoadSynchronous())
		{
			if (UCityMenuWidget* W = CreateWidget<UCityMenuWidget>(GetWorld(), Cls))
			{
				W->SetSim(this);
				W->AddToViewport(20);
				MenuWidget = W;
			}
		}
	}
	if (!MenuWidget && !Menu.IsValid())
	{
		TSharedRef<SCityMenu> M = SNew(SCityMenu).Sim(this);
		GEngine->GameViewport->AddViewportWidgetContent(M, 20);
		Menu = M;
	}
	if (!Inspector.IsValid())
	{
		TSharedRef<SCityInspector> I = SNew(SCityInspector).Sim(this);
		GEngine->GameViewport->AddViewportWidgetContent(I, 15);
		Inspector = I;
	}
}

void UCitySimSubsystem::ApplyInputMode()
{
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	// Cursor stays visible everywhere: the city camera is cursor-driven (not mouse-look), so the
	// pointer is needed in game to select/interact and to use the HUD, as well as in the menu.
	PC->bShowMouseCursor = true;
	PC->SetInputMode(FInputModeGameAndUI());
}

void UCitySimSubsystem::EnterInGame()
{
	Speed = ESimSpeed::Normal;
	SelectedBuilding = -1;
	CurrentToolId = FName(TEXT("select"));
	CurrentOverlayId = FName(TEXT("none"));
	ZoneGrid.Reset();
	bZonesDirty = true;
	RoadSegments.Reset();
	bHasPendingRoad = false;
	bRoadsDirty = true;
	State = EAppState::InGame;
}

bool UCitySimSubsystem::CurrentToolPaints() const
{
	const FUiTool* Tool = Ui ? Ui->FindTool(CurrentToolId) : nullptr;
	return Tool && Tool->ZoneValue > 0;
}

void UCitySimSubsystem::ToolClickAt(float XMeters, float YMeters)
{
	if (!IsReady())
	{
		return;
	}
	if (CurrentToolId == FName(TEXT("road")))
	{
		RoadClickAt(XMeters, YMeters);
	}
	else if (CurrentToolPaints())
	{
		PaintZoneAt(XMeters, YMeters);
	}
	else
	{
		SelectBuildingAt(XMeters, YMeters);
	}
}

void UCitySimSubsystem::RoadClickAt(float XMeters, float YMeters)
{
	// Snap to a coarse grid so chained segments share endpoints and connect.
	constexpr float SnapM = 40.f;
	const FVector2D P(FMath::Clamp(FMath::RoundToFloat(XMeters / SnapM) * SnapM, 0.f, 20000.f),
	                  FMath::Clamp(FMath::RoundToFloat(YMeters / SnapM) * SnapM, 0.f, 20000.f));
	if (!bHasPendingRoad)
	{
		PendingRoadStart = P;
		bHasPendingRoad = true;
		return;
	}
	if (!P.Equals(PendingRoadStart))
	{
		RoadSegments.Add({ PendingRoadStart, P });
		bRoadsDirty = true;
	}
	PendingRoadStart = P;   // chain from the last node
}

bool UCitySimSubsystem::GetRoadSegment(int32 Index, FVector2D& OutA, FVector2D& OutB) const
{
	if (!RoadSegments.IsValidIndex(Index))
	{
		return false;
	}
	OutA = RoadSegments[Index].A;
	OutB = RoadSegments[Index].B;
	return true;
}

void UCitySimSubsystem::PaintZoneAt(float XMeters, float YMeters)
{
	const FUiTool* Tool = Ui ? Ui->FindTool(CurrentToolId) : nullptr;
	const uint8 Value = (Tool && Tool->ZoneValue > 0) ? static_cast<uint8>(Tool->ZoneValue) : 0;
	if (State != EAppState::InGame || Value == 0)
	{
		return;
	}
	if (ZoneGrid.Num() != ZoneSide * ZoneSide)
	{
		ZoneGrid.SetNumZeroed(ZoneSide * ZoneSide);
	}
	const float Cell = ZoneCellMeters();
	const int32 CellX = FMath::FloorToInt(XMeters / Cell);
	const int32 CellY = FMath::FloorToInt(YMeters / Cell);
	if (CellX < 0 || CellY < 0 || CellX >= ZoneSide || CellY >= ZoneSide)
	{
		return;
	}
	const int32 Index = CellY * ZoneSide + CellX;
	if (ZoneGrid[Index] != Value)
	{
		ZoneGrid[Index] = Value;
		bZonesDirty = true;
	}
}

uint8 UCitySimSubsystem::ZoneAt(int32 CellX, int32 CellY) const
{
	if (ZoneGrid.Num() != ZoneSide * ZoneSide || CellX < 0 || CellY < 0 || CellX >= ZoneSide || CellY >= ZoneSide)
	{
		return 0;
	}
	return ZoneGrid[CellY * ZoneSide + CellX];
}

void UCitySimSubsystem::SelectBuildingAt(float XMeters, float YMeters)
{
	if (!IsReady() || !Bridge)
	{
		SelectedBuilding = -1;
		return;
	}
	SelectedBuilding = static_cast<int32>(Bridge->PickBuilding(XMeters, YMeters, /*MaxDistMeters=*/45.f));
}

void UCitySimSubsystem::NewCity()
{
	if (State != EAppState::Menu)
	{
		return;
	}
	State = EAppState::Loading;

	TWeakObjectPtr<UCitySimSubsystem> WeakThis(this);
	const int32 Count = NumCitizens;
	Async(EAsyncExecution::Thread, [WeakThis, Count]()
	{
		FSimBridge* Raw = new FSimBridge();
		Raw->Generate(static_cast<uint32_t>(Count));
		AsyncTask(ENamedThreads::GameThread, [WeakThis, Raw]()
		{
			if (UCitySimSubsystem* S = WeakThis.Get())
			{
				S->Bridge = TUniquePtr<FSimBridge>(Raw);
				S->EnterInGame();
			}
			else
			{
				delete Raw;
			}
		});
	});
}

void UCitySimSubsystem::LoadCity()
{
	if (State != EAppState::Menu || !HasSave())
	{
		return;
	}
	State = EAppState::Loading;

	const std::string Path(TCHAR_TO_UTF8(*SavePath()));
	TWeakObjectPtr<UCitySimSubsystem> WeakThis(this);
	Async(EAsyncExecution::Thread, [WeakThis, Path]()
	{
		FSimBridge* Raw = new FSimBridge();
		const bool bOk = Raw->LoadFromFile(Path);
		AsyncTask(ENamedThreads::GameThread, [WeakThis, Raw, bOk]()
		{
			if (UCitySimSubsystem* S = WeakThis.Get())
			{
				if (bOk)
				{
					S->Bridge = TUniquePtr<FSimBridge>(Raw);
					S->EnterInGame();
				}
				else
				{
					delete Raw;
					S->State = EAppState::Menu;
					UE_LOG(LogTemp, Warning, TEXT("CitySim: load failed"));
				}
			}
			else
			{
				delete Raw;
			}
		});
	});
}

void UCitySimSubsystem::SaveCity()
{
	if (!IsReady() || !Bridge)
	{
		return;
	}
	const FString Path = SavePath();
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree=*/true);
	const bool bOk = Bridge->SaveToFile(std::string(TCHAR_TO_UTF8(*Path)));
	UE_LOG(LogTemp, Display, TEXT("CitySim: save %s -> %s"), bOk ? TEXT("ok") : TEXT("FAILED"), *Path);
}

void UCitySimSubsystem::QuitGame()
{
	if (UWorld* W = GetWorld())
	{
		UKismetSystemLibrary::QuitGame(W, W->GetFirstPlayerController(), EQuitPreference::Quit, false);
	}
}

void UCitySimSubsystem::ReturnToMenu()
{
	if (State != EAppState::InGame)
	{
		return;
	}
	// Drop the city; the renderer clears itself when the sim is no longer ready.
	Bridge.Reset();
	Speed = ESimSpeed::Normal;
	SelectedBuilding = -1;
	CurrentToolId = FName(TEXT("select"));
	CurrentOverlayId = FName(TEXT("none"));
	ZoneGrid.Reset();
	bZonesDirty = true;
	RoadSegments.Reset();
	bHasPendingRoad = false;
	bRoadsDirty = true;
	State = EAppState::Menu;
}

void UCitySimSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	EnsureWidgets();

	// Toggle menu vs HUD by state (UMG menu if present, else the Slate fallback).
	if (MenuWidget)
	{
		MenuWidget->SetVisibility(State == EAppState::InGame ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	else if (Menu.IsValid())
	{
		Menu->SetVisibility(State == EAppState::InGame ? EVisibility::Collapsed : EVisibility::Visible);
	}
	if (Hud.IsValid())
	{
		Hud->SetVisibility(State == EAppState::InGame ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed);
	}
	if (Inspector.IsValid())
	{
		const bool bShowInspector = (State == EAppState::InGame) && (SelectedBuilding >= 0);
		// HitTestInvisible: a display-only panel that never eats the click used to pick buildings.
		Inspector->SetVisibility(bShowInspector ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
	}

	// Cursor / input mode follows the state.
	if (State != LastAppliedState)
	{
		ApplyInputMode();
		LastAppliedState = State;
	}

	if (State != EAppState::InGame || !Bridge)
	{
		return;
	}

	SmoothedFps = FMath::FInterpTo(SmoothedFps, DeltaTime > 0.f ? 1.f / DeltaTime : 0.f, DeltaTime, 4.f);

	const double AdvanceMin = FMath::Min(DeltaTime, 0.1f) * SpeedToMinutesPerSecond();
	Bridge->AdvanceMinutes(AdvanceMin);
}
