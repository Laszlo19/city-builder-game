#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CityCameraPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;

// Cities-Skylines-style camera: a focus point on the ground with a spring-arm camera above it. The
// cursor stays visible, so left-click selects/interacts (and the HUD is clickable). Pan with WASD /
// arrows or by dragging the middle mouse (grab-pan), rotate + tilt by dragging the right mouse (Q/E
// also rotate), zoom with the wheel. 1 m = 100 uu and the focus starts at the map centre (world origin).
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

	// Input handlers.
	void ZoomIn();
	void ZoomOut();
	void OnLeftPressed();
	bool GroundHitSim(FVector2D& OutSim) const;   // cursor -> ground plane -> SimCore metres
	void SpeedPaused();
	void SpeedNormal();
	void SpeedFast();
	void SaveGame();
	void BackToMenu();
	void OnRotatePressed();
	void OnRotateReleased();
	void OnPanPressed();
	void OnPanReleased();
	void RestoreCursorIfIdle();

	// Camera state.
	float CameraYaw = 0.f;
	float CameraPitch = -50.f;
	float TargetArm = 150000.f;   // 1.5 km
	float CurrentArm = 150000.f;
	float MinArm = 15000.f;       // 150 m
	float MaxArm = 1200000.f;     // 12 km
	float MinPitch = -82.f;
	float MaxPitch = -12.f;
	float RotSpeedDeg = 90.f;
	float PanScreensPerSec = 1.3f;

	bool bDragRotate = false;
	bool bDragPan = false;
	bool bPainting = false;
	bool bInputReady = false;
};
