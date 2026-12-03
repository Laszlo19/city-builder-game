#include "CityRenderer.h"

#include "CitySimSubsystem.h"
#include "CityWorldScale.h"
#include "SimBridge.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float DotSizeM = 8.f;
	constexpr float DotZUU = 400.f;

	UStaticMesh* LoadCube()
	{
		return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}

	// A dynamic instance of the basic shape material tinted to Color (if it has a "Color" param).
	void TintComponent(UMeshComponent* Comp, const FLinearColor& Color, UObject* Outer)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer))
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				Comp->SetMaterial(0, MID);
			}
		}
	}

	void SetupInstances(UInstancedStaticMeshComponent* Comp)
	{
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
	}
}

ACityRenderer::ACityRenderer()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BuildingsRes = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("BuildingsRes"));
	BuildingsRes->SetupAttachment(Root);
	SetupInstances(BuildingsRes);

	BuildingsWork = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("BuildingsWork"));
	BuildingsWork->SetupAttachment(Root);
	SetupInstances(BuildingsWork);

	Citizens = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Citizens"));
	Citizens->SetupAttachment(Root);
	SetupInstances(Citizens);

	Roads = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Roads"));
	Roads->SetupAttachment(Root);
	SetupInstances(Roads);

	Overlay0 = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Overlay0"));
	Overlay0->SetupAttachment(Root);
	SetupInstances(Overlay0);
	Overlay1 = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Overlay1"));
	Overlay1->SetupAttachment(Root);
	SetupInstances(Overlay1);
	Overlay2 = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Overlay2"));
	Overlay2->SetupAttachment(Root);
	SetupInstances(Overlay2);
}

void ACityRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* W = GetWorld();
	UCitySimSubsystem* Sub = W ? W->GetSubsystem<UCitySimSubsystem>() : nullptr;
	if (!Sub)
	{
		return;
	}

	if (!Sub->IsReady())
	{
		// City went away (back to menu): drop everything so a new city starts clean.
		if (bBuilt)
		{
			ClearCity();
			bBuilt = false;
		}
		return;
	}

	if (!bBuilt)
	{
		BuildCity(Sub);
		RefreshCitizens(Sub);
		bBuilt = true;
		return;
	}

	if (Sub->ConsumeZonesDirty())
	{
		RebuildOverlay(Sub);
	}
	if (Sub->ConsumeRoadsDirty())
	{
		RebuildRoads(Sub);
	}

	RefreshTimer += DeltaSeconds;
	if (RefreshTimer >= RefreshInterval)
	{
		RefreshTimer = 0.f;
		RefreshCitizens(Sub);
	}

	if (Sub->GetSpeed() != ESimSpeed::Paused)
	{
		UpdateCitizenPositions(Sub);
	}
}

void ACityRenderer::ClearCity()
{
	BuildingsRes->ClearInstances();
	BuildingsWork->ClearInstances();
	Citizens->ClearInstances();
	Roads->ClearInstances();
	Overlay0->ClearInstances();
	Overlay1->ClearInstances();
	Overlay2->ClearInstances();
}

void ACityRenderer::RebuildRoads(UCitySimSubsystem* Sub)
{
	Roads->ClearInstances();
	if (!Sub)
	{
		return;
	}
	const int32 N = Sub->RoadSegmentCount();
	const float WidthM = 8.f;
	const float ThickM = 0.4f;
	TArray<FTransform> Xf;
	Xf.Reserve(N);
	for (int32 i = 0; i < N; ++i)
	{
		FVector2D A, B;
		if (!Sub->GetRoadSegment(i, A, B))
		{
			continue;
		}
		const FVector2D WA = CityWorld::ToWorldXY(A.X, A.Y);
		const FVector2D WB = CityWorld::ToWorldXY(B.X, B.Y);
		const FVector2D Mid = (WA + WB) * 0.5f;
		const FVector2D D = WB - WA;
		const float LenM = D.Size() / CityWorld::MetersToUU;
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));

		FTransform T;
		T.SetRotation(FRotator(0.f, Yaw, 0.f).Quaternion());
		T.SetScale3D(FVector(LenM, WidthM, ThickM));   // cube is 1 m: X=length, Y=width, Z=thickness (metres)
		T.SetLocation(FVector(Mid.X, Mid.Y, 20.f));    // just above the ground, over zone tiles
		Xf.Add(T);
	}
	if (Xf.Num() > 0)
	{
		Roads->AddInstances(Xf, false);
	}
}

void ACityRenderer::RebuildOverlay(UCitySimSubsystem* Sub)
{
	UInstancedStaticMeshComponent* Tiles[3] = { Overlay0, Overlay1, Overlay2 };
	for (UInstancedStaticMeshComponent* T : Tiles) { T->ClearInstances(); }
	if (!Sub)
	{
		return;
	}

	// Draw the active overlay: colour each cell by its category (1..N) using the overlay's palette.
	const FUiOverlay* O = Sub->UI().FindOverlay(Sub->GetOverlayId());
	if (!O || O->Palette.Num() == 0 || !O->Category)
	{
		return;   // "none" or no data
	}
	const int32 NColors = FMath::Min(O->Palette.Num(), 3);
	for (int32 i = 0; i < NColors; ++i)
	{
		TintComponent(Tiles[i], O->Palette[i], this);
	}

	const int32 Side = UCitySimSubsystem::ZoneSide;
	const float CellM = UCitySimSubsystem::ZoneCellMeters();
	TArray<FTransform> Buckets[3];
	for (int32 cy = 0; cy < Side; ++cy)
	{
		for (int32 cx = 0; cx < Side; ++cx)
		{
			const int32 Cat = O->Category(cx, cy);
			if (Cat < 1 || Cat > NColors)
			{
				continue;
			}
			const FVector2D P = CityWorld::ToWorldXY((cx + 0.5f) * CellM, (cy + 0.5f) * CellM);
			FTransform T;
			T.SetScale3D(FVector(CellM, CellM, 1.f));    // engine plane is 1 m -> scale = cell size in metres
			T.SetLocation(FVector(P.X, P.Y, 12.f));      // just above the ground
			Buckets[Cat - 1].Add(T);
		}
	}
	for (int32 i = 0; i < 3; ++i)
	{
		if (Buckets[i].Num() > 0) { Tiles[i]->AddInstances(Buckets[i], false); }
	}
}

FVector2D ACityRenderer::CameraSimCenter() const
{
	FVector Cam = FVector::ZeroVector;
	if (UWorld* W = GetWorld())
	{
		if (APlayerController* PC = W->GetFirstPlayerController())
		{
			if (PC->PlayerCameraManager)
			{
				Cam = PC->PlayerCameraManager->GetCameraLocation();
			}
			else if (APawn* P = PC->GetPawn())
			{
				Cam = P->GetActorLocation();
			}
		}
	}
	return CityWorld::ToSimMeters(Cam.X, Cam.Y);
}

void ACityRenderer::FillNearTransforms(FSimBridge* Sim, TArray<FTransform>& Out) const
{
	const int32 N = Sim ? static_cast<int32>(Sim->NearCount()) : 0;
	Out.Reset();
	Out.SetNum(N);
	if (N <= 0)
	{
		return;
	}

	TArray<float> XY;
	XY.SetNumUninitialized(N * 2);
	Sim->FillNearPositions(XY.GetData());

	for (int32 i = 0; i < N; ++i)
	{
		const FVector2D P = CityWorld::ToWorldXY(XY[2 * i], XY[2 * i + 1]);
		FTransform& T = Out[i];
		T.SetRotation(FQuat::Identity);
		T.SetScale3D(FVector(DotSizeM));
		T.SetLocation(FVector(P.X, P.Y, DotZUU));
	}
}

void ACityRenderer::RefreshCitizens(UCitySimSubsystem* Sub)
{
	FSimBridge* Sim = Sub ? Sub->GetSim() : nullptr;
	if (!Sim)
	{
		return;
	}

	const FVector2D Center = CameraSimCenter();
	Sim->RefreshNear(Center.X, Center.Y, NearRadiusM, static_cast<size_t>(MaxNear));

	TArray<FTransform> Xf;
	FillNearTransforms(Sim, Xf);

	Citizens->ClearInstances();
	if (Xf.Num() > 0)
	{
		Citizens->AddInstances(Xf, /*bShouldReturnIndices=*/false);
	}
}

void ACityRenderer::UpdateCitizenPositions(UCitySimSubsystem* Sub)
{
	FSimBridge* Sim = Sub ? Sub->GetSim() : nullptr;
	if (!Sim || Sim->NearCount() == 0)
	{
		return;
	}
	TArray<FTransform> Xf;
	FillNearTransforms(Sim, Xf);
	if (Xf.Num() == Citizens->GetInstanceCount())
	{
		Citizens->BatchUpdateInstancesTransforms(0, Xf, /*bWorldSpace=*/false, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
	}
}

void ACityRenderer::BuildCity(UCitySimSubsystem* Sub)
{
	FSimBridge* Sim = Sub ? Sub->GetSim() : nullptr;
	if (!Sim)
	{
		return;
	}

	// Buildings, split and tinted by type: residential (green) vs workplace (blue).
	if (UStaticMesh* Cube = LoadCube())
	{
		BuildingsRes->SetStaticMesh(Cube);
		BuildingsWork->SetStaticMesh(Cube);
	}
	TintComponent(BuildingsRes, FLinearColor(0.22f, 0.5f, 0.28f), this);    // residential: green
	TintComponent(BuildingsWork, FLinearColor(0.26f, 0.42f, 0.68f), this);  // workplace: blue

	const int64 BuildingN = static_cast<int64>(Sim->BuildingCount());
	TArray<FTransform> ResXf, WorkXf;
	ResXf.Reserve(BuildingN / 2);
	WorkXf.Reserve(BuildingN / 2);

	for (int64 i = 0; i < BuildingN; ++i)
	{
		const FSimBridge::FBuildingView B = Sim->GetBuilding(static_cast<size_t>(i));
		const FVector2D P = CityWorld::ToWorldXY(B.X, B.Y);
		const float WidthM = 18.f;
		const float HeightM = FMath::Clamp(8.f + FMath::Min<float>(static_cast<float>(B.Capacity), 200.f) * 0.18f, 8.f, 44.f);

		FTransform T;
		T.SetScale3D(FVector(WidthM, WidthM, HeightM));
		T.SetLocation(FVector(P.X, P.Y, HeightM * 0.5f * CityWorld::MetersToUU));

		// Kind 0 = Residential, 1 = Workplace (see SimCore BuildingKind).
		(B.Kind == 0 ? ResXf : WorkXf).Add(T);
	}
	if (ResXf.Num() > 0)  { BuildingsRes->AddInstances(ResXf, /*bShouldReturnIndices=*/false); }
	if (WorkXf.Num() > 0) { BuildingsWork->AddInstances(WorkXf, /*bShouldReturnIndices=*/false); }

	// Citizen dots: cheap cube, bright orange, distance-culled (near ones only render anyway).
	if (UStaticMesh* Cube = LoadCube())
	{
		Citizens->SetStaticMesh(Cube);
	}
	TintComponent(Citizens, FLinearColor(1.f, 0.45f, 0.05f), this);
	Citizens->SetCullDistances(/*Start=*/160000, /*End=*/230000);

	// Roads: dark grey boxes stretched along each drawn segment.
	if (UStaticMesh* Cube = LoadCube())
	{
		Roads->SetStaticMesh(Cube);
	}
	TintComponent(Roads, FLinearColor(0.09f, 0.09f, 0.1f), this);

	// Overlay tiles: flat planes; colour is set per active overlay in RebuildOverlay().
	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		Overlay0->SetStaticMesh(Plane);
		Overlay1->SetStaticMesh(Plane);
		Overlay2->SetStaticMesh(Plane);
	}

	UE_LOG(LogTemp, Display, TEXT("CityRenderer: %d residential + %d workplace boxes"), ResXf.Num(), WorkXf.Num());
}
