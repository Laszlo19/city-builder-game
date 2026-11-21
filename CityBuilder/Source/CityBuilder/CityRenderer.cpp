#include "CityRenderer.h"

#include "CitySimSubsystem.h"
#include "CityWorldScale.h"
#include "SimBridge.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

ACityRenderer::ACityRenderer()
{
	PrimaryActorTick.bCanEverTick = true;

	Buildings = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Buildings"));
	SetRootComponent(Buildings);
	Buildings->SetMobility(EComponentMobility::Movable);
	Buildings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Buildings->SetCastShadow(false);   // cheap for thousands of boxes; revisit with real art
}

void ACityRenderer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bBuilt)
	{
		return;
	}
	if (UWorld* W = GetWorld())
	{
		if (UCitySimSubsystem* Sub = W->GetSubsystem<UCitySimSubsystem>())
		{
			if (Sub->IsReady())
			{
				BuildBuildings(Sub);
				bBuilt = true;
			}
		}
	}
}

void ACityRenderer::BuildBuildings(UCitySimSubsystem* Sub)
{
	FSimBridge* Sim = Sub ? Sub->GetSim() : nullptr;
	if (!Sim)
	{
		return;
	}

	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		Buildings->SetStaticMesh(Cube);
	}

	const int64 N = static_cast<int64>(Sim->BuildingCount());
	TArray<FTransform> Transforms;
	Transforms.Reserve(N);

	for (int64 i = 0; i < N; ++i)
	{
		const FSimBridge::FBuildingView B = Sim->GetBuilding(static_cast<size_t>(i));
		const FVector2D P = CityWorld::ToWorldXY(B.X, B.Y);

		// Box footprint ~12 m; height grows a little with capacity. Engine cube is 1 m (100 uu), so
		// a scale of S metres gives an S-metre box; lift it so the base sits on the ground (z = 0).
		const float WidthM = 12.f;
		const float HeightM = FMath::Clamp(10.f + FMath::Min<float>(static_cast<float>(B.Capacity), 200.f) * 0.4f, 10.f, 100.f);

		FTransform T;
		T.SetScale3D(FVector(WidthM, WidthM, HeightM));
		T.SetLocation(FVector(P.X, P.Y, HeightM * 0.5f * CityWorld::MetersToUU));
		Transforms.Add(T);
	}

	if (Transforms.Num() > 0)
	{
		Buildings->AddInstances(Transforms, /*bShouldReturnIndices=*/false);
	}

	UE_LOG(LogTemp, Display, TEXT("CityRenderer: placed %d building boxes"), Transforms.Num());
}
