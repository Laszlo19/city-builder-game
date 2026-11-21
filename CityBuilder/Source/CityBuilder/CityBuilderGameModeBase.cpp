// Fill out your copyright notice in the Description page of Project Settings.

#include "CityBuilderGameModeBase.h"

#include "GameFramework/DefaultPawn.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

ACityBuilderGameModeBase::ACityBuilderGameModeBase()
{
	// Unreal's default free-fly spectator (WASD + mouse-look + wheel speed): best for exploring the
	// city during the prototype. A dedicated city-builder camera (ACityCameraPawn exists as a start,
	// but needs to clearly beat free-fly before it becomes the default) is parked for later.
	DefaultPawnClass = ADefaultPawn::StaticClass();
}

void ACityBuilderGameModeBase::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Sun.
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>())
	{
		if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			LightComp->SetMobility(EComponentMobility::Movable);
			LightComp->SetIntensity(6.f);
		}
		Sun->SetActorRotation(FRotator(-48.f, -40.f, 0.f));
	}

	// 20 km grid floor centred on the map (SimCore default map = 20 km; 1 m = 100 uu).
	const float MapMeters = 20000.f;
	const float MetersToUU = 100.f;
	const float HalfUU = 0.5f * MapMeters * MetersToUU;   // 1,000,000 uu

	if (AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>())
	{
		if (UStaticMeshComponent* MeshComp = Ground->GetStaticMeshComponent())
		{
			MeshComp->SetMobility(EComponentMobility::Movable);
			if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
			{
				MeshComp->SetStaticMesh(Plane);
			}
			if (UMaterialInterface* Grid = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial")))
			{
				MeshComp->SetMaterial(0, Grid);
			}
			// Engine plane mesh is 100x100 uu; scale it to span the whole map.
			const float Scale = (MapMeters * MetersToUU) / 100.f;   // 20000
			Ground->SetActorScale3D(FVector(Scale, Scale, 1.f));
			Ground->SetActorLocation(FVector(HalfUU, HalfUU, 0.f));
		}
	}
}
