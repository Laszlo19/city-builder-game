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
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// A lightweight rendering profile for the prototype. The default UE5 project + lit template level
	// enable Lumen GI, Lumen reflections, hardware ray tracing and volumetric clouds/fog, which tank
	// framerate on mid-range GPUs (and are well above our min-spec target). Turn them down at startup.
	void ApplyLiteRenderingProfile()
	{
		// SetByConsole priority so these override the project/scalability settings (SetByGameSetting
		// is too low and gets ignored).
		auto SetI = [](const TCHAR* Name, int32 Value)
		{
			if (IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(Name))
			{
				CV->Set(Value, ECVF_SetByConsole);
			}
		};
		// Lumen rebuilds its lighting scene for every movable instance each frame; with tens of
		// thousands of building/citizen instances that is the dominant cost. Turn it off.
		SetI(TEXT("r.DynamicGlobalIlluminationMethod"), 0);   // no Lumen GI
		SetI(TEXT("r.Lumen.DiffuseIndirect.Allow"), 0);
		SetI(TEXT("r.Lumen.Reflections.Allow"), 0);
		SetI(TEXT("r.ReflectionMethod"), 2);                  // screen-space reflections, not Lumen
		SetI(TEXT("r.Lumen.HardwareRayTracing"), 0);
		SetI(TEXT("r.VolumetricCloud"), 0);                   // volumetric clouds are expensive
		SetI(TEXT("r.VolumetricFog"), 0);
	}
}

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

	ApplyLiteRenderingProfile();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Sun, but only if the level doesn't already have a directional light (a lit template level
	// does, and a second one triggers the "multiple directional lights competing" warning).
	bool bHasSun = false;
	for (TActorIterator<ADirectionalLight> It(World); It; ++It) { bHasSun = true; break; }
	if (!bHasSun)
	{
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>())
		{
			if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				LightComp->SetMobility(EComponentMobility::Movable);
				LightComp->SetIntensity(6.f);
			}
			Sun->SetActorRotation(FRotator(-48.f, -40.f, 0.f));
		}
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
			// Cheap solid ground (muted green) instead of the tiled grid/virtual-texture material,
			// which shimmers and is costly across a 20 km plane.
			if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
			{
				if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Ground))
				{
					MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.16f, 0.24f, 0.14f));
					MeshComp->SetMaterial(0, MID);
				}
				else
				{
					MeshComp->SetMaterial(0, Base);
				}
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
