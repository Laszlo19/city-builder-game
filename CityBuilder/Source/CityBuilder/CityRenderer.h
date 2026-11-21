#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityRenderer.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UCitySimSubsystem;

// Render bridge v0: draws SimCore's buildings as instanced grey boxes once the simulation is ready.
// Citizens (dot-cloud) come in a later slice. Positions use the shared CityWorld scale so everything
// lines up with the camera and ground.
UCLASS()
class CITYBUILDER_API ACityRenderer : public AActor
{
	GENERATED_BODY()

public:
	ACityRenderer();
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere) UHierarchicalInstancedStaticMeshComponent* Buildings = nullptr;

	bool bBuilt = false;
	void BuildBuildings(UCitySimSubsystem* Sub);
};
