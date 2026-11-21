#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DefaultPawn.h"
#include "CityFlyPawn.generated.h"

// Unreal's default free-fly spectator (WASD + mouse-look + wheel... nothing, by default) plus a
// mouse-wheel dolly so the scroll wheel zooms the view in and out. Everything else is ADefaultPawn.
UCLASS()
class CITYBUILDER_API ACityFlyPawn : public ADefaultPawn
{
	GENERATED_BODY()

public:
	virtual void SetupPlayerInputComponent(UInputComponent* InInputComponent) override;

protected:
	void ScrollIn();
	void ScrollOut();
	void Dolly(float Sign);

	// Keyboard speed control (usable without a mouse cursor, which free-fly captures for look).
	void SpeedPaused();
	void SpeedNormal();
	void SpeedFast();
};
