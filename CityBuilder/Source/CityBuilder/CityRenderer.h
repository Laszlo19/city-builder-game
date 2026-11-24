#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityRenderer.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UCitySimSubsystem;
class FSimBridge;

// Render bridge v0: buildings as static instanced boxes, colour-coded by type (residential vs
// workplace), and only the near-camera citizens as moving dots (sim-LOD). Clears itself when the
// city goes away (back to menu).
UCLASS()
class CITYBUILDER_API ACityRenderer : public AActor
{
	GENERATED_BODY()

public:
	ACityRenderer();
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere) USceneComponent* Root = nullptr;
	UPROPERTY(VisibleAnywhere) UHierarchicalInstancedStaticMeshComponent* BuildingsRes = nullptr;
	UPROPERTY(VisibleAnywhere) UHierarchicalInstancedStaticMeshComponent* BuildingsWork = nullptr;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Citizens = nullptr;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Roads = nullptr;
	// Up to 3 tile layers for the active data-map overlay (one per palette colour).
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Overlay0 = nullptr;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Overlay1 = nullptr;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Overlay2 = nullptr;

	bool bBuilt = false;
	float RefreshTimer = 0.f;

	static constexpr float RefreshInterval = 0.2f;
	static constexpr float NearRadiusM = 1500.f;
	static constexpr int32 MaxNear = 40000;

	void BuildCity(UCitySimSubsystem* Sub);
	void ClearCity();
	void RebuildOverlay(UCitySimSubsystem* Sub);
	void RebuildRoads(UCitySimSubsystem* Sub);
	void RefreshCitizens(UCitySimSubsystem* Sub);
	void UpdateCitizenPositions(UCitySimSubsystem* Sub);
	void FillNearTransforms(FSimBridge* Sim, TArray<FTransform>& Out) const;
	FVector2D CameraSimCenter() const;
};
