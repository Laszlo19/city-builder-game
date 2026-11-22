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
	constexpr float DotSizeM = 8.f;    // citizen marker size
	constexpr float DotZUU = 400.f;    // half the marker height above the ground
}

ACityRenderer::ACityRenderer()
{
	PrimaryActorTick.bCanEverTick = true;

	// Buildings: static -> hierarchical ISM (good for lots of never-moving instances).
	Buildings = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Buildings"));
	SetRootComponent(Buildings);
	Buildings->SetMobility(EComponentMobility::Movable);
	Buildings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Buildings->SetCastShadow(false);

	// Citizens: the near set is rebuilt/moved frequently -> plain ISM.
	Citizens = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Citizens"));
	Citizens->SetupAttachment(Buildings);
	Citizens->SetMobility(EComponentMobility::Movable);
	Citizens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Citizens->SetCastShadow(false);
}

void ACityRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* W = GetWorld();
	UCitySimSubsystem* Sub = W ? W->GetSubsystem<UCitySimSubsystem>() : nullptr;
	if (!Sub || !Sub->IsReady())
	{
		return;
	}

	if (!bBuilt)
	{
		BuildBuildings(Sub);
		RefreshCitizens(Sub);
		bBuilt = true;
		return;
	}

	// Re-pick the near set as the camera moves (at a low rate); this works even while paused.
	RefreshTimer += DeltaSeconds;
	if (RefreshTimer >= RefreshInterval)
	{
		RefreshTimer = 0.f;
		RefreshCitizens(Sub);
	}

	// Move the current near set each frame (positions are static while paused).
	if (Sub->GetSpeed() != ESimSpeed::Paused)
	{
		UpdateCitizenPositions(Sub);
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

void ACityRenderer::BuildBuildings(UCitySimSubsystem* Sub)
{
	FSimBridge* Sim = Sub ? Sub->GetSim() : nullptr;
	if (!Sim)
	{
		return;
	}

	// Buildings: all of them, static grey boxes.
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		Buildings->SetStaticMesh(Cube);
	}

	const int64 BuildingN = static_cast<int64>(Sim->BuildingCount());
	TArray<FTransform> BoxXf;
	BoxXf.Reserve(BuildingN);
	for (int64 i = 0; i < BuildingN; ++i)
	{
		const FSimBridge::FBuildingView B = Sim->GetBuilding(static_cast<size_t>(i));
		const FVector2D P = CityWorld::ToWorldXY(B.X, B.Y);
		const float WidthM = 18.f;
		const float HeightM = FMath::Clamp(8.f + FMath::Min<float>(static_cast<float>(B.Capacity), 200.f) * 0.18f, 8.f, 44.f);

		FTransform T;
		T.SetScale3D(FVector(WidthM, WidthM, HeightM));
		T.SetLocation(FVector(P.X, P.Y, HeightM * 0.5f * CityWorld::MetersToUU));
		BoxXf.Add(T);
	}
	if (BoxXf.Num() > 0)
	{
		Buildings->AddInstances(BoxXf, /*bShouldReturnIndices=*/false);
	}

	// Citizen dots: cheap cube mesh, bright orange, cull with distance (only near ones render anyway).
	if (UStaticMesh* DotMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		Citizens->SetStaticMesh(DotMesh);
	}
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.45f, 0.05f));
			Citizens->SetMaterial(0, MID);
		}
	}
	Citizens->SetCullDistances(/*Start=*/160000, /*End=*/230000);   // ~1.6 km fade to ~2.3 km

	UE_LOG(LogTemp, Display, TEXT("CityRenderer: %d building boxes; citizens rendered near-camera only"), BoxXf.Num());
}
