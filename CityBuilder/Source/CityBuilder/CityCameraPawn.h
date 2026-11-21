#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CityCameraPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;

// City-builder camera: a focus point on the ground with a spring-arm camera above it. Pan with
// WASD / arrows / screen-edge scroll, zoom with the mouse wheel, rotate with Q/E. Pan speed scales
// with zoom so it feels constant on screen. Input is polled from the PlayerController each tick
// (plus a direct wheel binding), so no Enhanced Input assets are needed. World scale: 1 m = 100 uu.
UCLASS()
class CITYBUILDER_API ACityCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	ACityCameraPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* InInputComponent) override;

protected:
	UPROPERTY(VisibleAnywhere) USceneComponent* Root = nullptr;
	UPROPERTY(VisibleAnywhere) USpringArmComponent* SpringArm = nullptr;
	UPROPERTY(VisibleAnywhere) UCameraComponent* Camera = nullptr;

	void ZoomIn();
	void ZoomOut();

	float CameraYaw = 0.f;          // degrees
	float TargetArm = 300000.f;     // 3 km back/up
	float CurrentArm = 300000.f;
	float MinArm = 20000.f;         // 200 m
	float MaxArm = 1600000.f;       // 16 km
	float PitchDeg = -50.f;
	float RotSpeedDeg = 90.f;
	float PanScreensPerSec = 1.2f;  // pan speed as a fraction of the zoom distance per second
	bool bInputReady = false;
};
