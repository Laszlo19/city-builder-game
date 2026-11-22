#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityRenderer.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UCitySimSubsystem;
class FSimBridge;

// Render bridge v0: draws SimCore's buildings as static instanced grey boxes, and a moving cloud of
// citizen dots whose positions come from positionAt each frame. The dot cloud is a capped subset for
// now (a full 1M GPU crowd via Niagara comes later); buildings are all of them.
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
	int32 NumDots = 0;
	static constexpr int32 MaxDots = 30000;

	void BuildScene(UCitySimSubsystem* Sub);
	void FillCitizenTransforms(FSimBridge* Sim, TArray<FTransform>& Out) const;
};
