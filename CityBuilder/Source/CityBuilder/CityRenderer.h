#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityRenderer.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UCitySimSubsystem;
class FSimBridge;

// Render bridge v0: all buildings as static instanced boxes, and only the citizens near the camera
// as moving dots (sim-LOD: the "who is near" set is refreshed at a low background rate from SimCore's
// queryNear, then their positions update each frame). Far citizens aren't rendered at all.
UCLASS()
class CITYBUILDER_API ACityRenderer : public AActor
{
	GENERATED_BODY()

public:
	ACityRenderer();
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere) UHierarchicalInstancedStaticMeshComponent* Buildings = nullptr;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Citizens = nullptr;

	bool bBuilt = false;
	float RefreshTimer = 0.f;

	static constexpr float RefreshInterval = 0.2f;   // re-pick the near set 5x/second
	static constexpr float NearRadiusM = 1500.f;     // render citizens within ~1.5 km of the camera
	static constexpr int32 MaxNear = 40000;          // safety cap for dense areas

	void BuildBuildings(UCitySimSubsystem* Sub);
	void RefreshCitizens(UCitySimSubsystem* Sub);     // re-pick the near set + rebuild instances
	void UpdateCitizenPositions(UCitySimSubsystem* Sub); // move the current near set each frame
	void FillNearTransforms(FSimBridge* Sim, TArray<FTransform>& Out) const;
	FVector2D CameraSimCenter() const;                // camera XY in SimCore metres
};
