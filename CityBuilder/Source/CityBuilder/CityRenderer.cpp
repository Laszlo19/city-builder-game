#include "CityRenderer.h"

#include "CitySimSubsystem.h"
#include "CityWorldScale.h"
#include "SimBridge.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float DotSizeM = 14.f;   // citizen marker size (visible from altitude)
	constexpr float DotZUU = 700.f;    // sphere radius above the ground so it sits on it
}

ACityRenderer::ACityRenderer()
{
	PrimaryActorTick.bCanEverTick = true;

	// Buildings: static, so a hierarchical ISM (good for lots of never-moving instances).
	Buildings = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Buildings"));
	SetRootComponent(Buildings);
	Buildings->SetMobility(EComponentMobility::Movable);
	Buildings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Buildings->SetCastShadow(false);

	// Citizens: moved every frame, so a plain ISM (HISM would rebuild its tree on each update).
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
		BuildScene(Sub);
		bBuilt = true;
		return;
	}

	// Positions don't change while paused, so don't re-upload the dot buffer.
	if (Sub->GetSpeed() == ESimSpeed::Paused)
	{
		return;
	}

	// Move the citizen dots to their current positions.
	if (FSimBridge* Sim = Sub->GetSim())
	{
		TArray<FTransform> Xf;
		FillCitizenTransforms(Sim, Xf);
		if (Xf.Num() > 0)
		{
			Citizens->BatchUpdateInstancesTransforms(0, Xf, /*bWorldSpace=*/false, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
		}
	}
}

void ACityRenderer::FillCitizenTransforms(FSimBridge* Sim, TArray<FTransform>& Out) const
{
	Out.Reset();
	if (!Sim || NumDots <= 0)
	{
		return;
	}

	TArray<float> XY;
	XY.SetNumUninitialized(NumDots * 2);
	Sim->FillPositions(0, static_cast<uint32_t>(NumDots), XY.GetData());

	Out.SetNum(NumDots);
	for (int32 i = 0; i < NumDots; ++i)
	{
		const FVector2D P = CityWorld::ToWorldXY(XY[2 * i], XY[2 * i + 1]);
		FTransform& T = Out[i];
		T.SetRotation(FQuat::Identity);
		T.SetScale3D(FVector(DotSizeM));
		T.SetLocation(FVector(P.X, P.Y, DotZUU));
	}
}

void ACityRenderer::BuildScene(UCitySimSubsystem* Sub)
{
	FSimBridge* Sim = Sub ? Sub->GetSim() : nullptr;
	if (!Sim)
	{
		return;
	}

	// --- Buildings (all of them, static grey boxes) ---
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
		const float WidthM = 18.f;   // chunkier footprint (was thin-slab)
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

	// --- Citizens (capped subset of moving dots) ---
	// A cube, not a sphere: a sphere is hundreds of triangles each, and with tens of thousands of
	// them that is a lot of geometry for a dot that is a few pixels on screen.
	if (UStaticMesh* DotMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		Citizens->SetStaticMesh(DotMesh);
	}
	// Citizen dots fade out with distance and are invisible far away (only near-camera people
	// matter visually). The full version is camera-facing 2D sprites via Niagara later.
	Citizens->SetCullDistances(/*Start=*/280000, /*End=*/420000);   // ~2.8 km fade to ~4.2 km
	// Bright orange so the citizen dots stand out against the grey buildings and ground.
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.45f, 0.05f));
			Citizens->SetMaterial(0, MID);
		}
	}

	NumDots = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Sim->CitizenCount()), MaxDots));
	TArray<FTransform> DotXf;
	FillCitizenTransforms(Sim, DotXf);
	if (DotXf.Num() > 0)
	{
		Citizens->AddInstances(DotXf, /*bShouldReturnIndices=*/false);
	}

	UE_LOG(LogTemp, Display, TEXT("CityRenderer: %d building boxes, %d citizen dots (of %lld)"),
		BoxXf.Num(), NumDots, static_cast<int64>(Sim->CitizenCount()));
}
