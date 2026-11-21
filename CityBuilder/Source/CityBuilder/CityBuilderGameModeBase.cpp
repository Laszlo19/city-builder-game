// Fill out your copyright notice in the Description page of Project Settings.

#include "CityBuilderGameModeBase.h"

#include "CityFlyPawn.h"
#include "CityRenderer.h"
#include "CityWorldScale.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

ACityBuilderGameModeBase::ACityBuilderGameModeBase()
{
	// Free-fly spectator (ADefaultPawn: WASD + mouse-look) plus mouse-wheel zoom, best for exploring
	// the city during the prototype. A dedicated city-builder camera (ACityCameraPawn exists as a
	// start, but needs to clearly beat free-fly before it becomes the default) is parked for later.
	DefaultPawnClass = ACityFlyPawn::StaticClass();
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

	// 20 km grid floor centred on the world origin (the map centre), collisionless so the camera
	// can get right down to it.
	if (AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>())
	{
		if (UStaticMeshComponent* MeshComp = Ground->GetStaticMeshComponent())
		{
			MeshComp->SetMobility(EComponentMobility::Movable);
			MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
			{
				MeshComp->SetStaticMesh(Plane);
			}
			if (UMaterialInterface* Grid = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial")))
			{
				MeshComp->SetMaterial(0, Grid);
			}
			// Engine plane mesh is 100x100 uu; scale it to span the whole map.
			const float Scale = (CityWorld::MapMeters * CityWorld::MetersToUU) / 100.f;   // 20000
			Ground->SetActorScale3D(FVector(Scale, Scale, 1.f));
			Ground->SetActorLocation(FVector::ZeroVector);
		}
	}

	// The render bridge: draws SimCore's buildings (and later citizens) once the sim is ready.
	World->SpawnActor<ACityRenderer>();
}
