#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DefaultPawn.h"
#include "CityFlyPawn.generated.h"

// Unreal's default free-fly spectator (WASD + mouse-look) tuned for a 20 km city: fast movement,
// mouse-wheel dolly zoom, no collision (so you can drop right down to the ground like in Cities:
// Skylines), and a sensible starting vantage over the map centre. Also binds 1/2/3 to sim speed.
UCLASS()
class CITYBUILDER_API ACityFlyPawn : public ADefaultPawn
{
	GENERATED_BODY()

public:
	ACityFlyPawn();

	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void SetupPlayerInputComponent(UInputComponent* InInputComponent) override;

protected:
	void ScrollIn();
	void ScrollOut();
	void Dolly(float Sign);

	void SpeedPaused();
	void SpeedNormal();
	void SpeedFast();
	void SaveGame();
	void BackToMenu();
	void SelectAtCrosshair();
};
