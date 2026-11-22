#include "CityCameraPawn.h"

#include "CitySimSubsystem.h"
#include "CityWorldScale.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

ACityCameraPawn::ACityCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Root);
	SpringArm->TargetArmLength = CurrentArm;
	SpringArm->bDoCollisionTest = false;
	SpringArm->SetRelativeRotation(FRotator(CameraPitch, 0.f, 0.f));
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 12.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
}

void ACityCameraPawn::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocation(FVector::ZeroVector);   // focus over the map centre (world origin)
	CurrentArm = TargetArm;
	SpringArm->TargetArmLength = CurrentArm;
}

void ACityCameraPawn::SetupPlayerInputComponent(UInputComponent* InInputComponent)
{
	Super::SetupPlayerInputComponent(InInputComponent);
	if (!InInputComponent)
	{
		return;
	}
	InInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACityCameraPawn::ZoomIn);
	InInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACityCameraPawn::ZoomOut);
	InInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ACityCameraPawn::SelectUnderCursor);
	InInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACityCameraPawn::SpeedPaused);
	InInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACityCameraPawn::SpeedNormal);
	InInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ACityCameraPawn::SpeedFast);
	InInputComponent->BindKey(EKeys::F5, IE_Pressed, this, &ACityCameraPawn::SaveGame);
	InInputComponent->BindKey(EKeys::M, IE_Pressed, this, &ACityCameraPawn::BackToMenu);
	InInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ACityCameraPawn::BackToMenu);
}

void ACityCameraPawn::ZoomIn()  { TargetArm = FMath::Clamp(TargetArm * 0.85f, MinArm, MaxArm); }
void ACityCameraPawn::ZoomOut() { TargetArm = FMath::Clamp(TargetArm / 0.85f, MinArm, MaxArm); }

void ACityCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	// Rotate + tilt by dragging the middle mouse (uses cursor movement, since the cursor is free).
	float MouseX = 0.f, MouseY = 0.f;
	const bool bHaveMouse = PC->GetMousePosition(MouseX, MouseY);
	const FVector2D Mouse(MouseX, MouseY);
	if (PC->IsInputKeyDown(EKeys::MiddleMouseButton) && bHaveMouse)
	{
		if (bRotating)
		{
			const FVector2D Delta = Mouse - LastMouse;
			CameraYaw += Delta.X * 0.4f;
			CameraPitch = FMath::Clamp(CameraPitch - Delta.Y * 0.3f, MinPitch, MaxPitch);
		}
		bRotating = true;
	}
	else
	{
		bRotating = false;
	}
	LastMouse = Mouse;

	// Keyboard rotate.
	if (PC->IsInputKeyDown(EKeys::Q)) { CameraYaw -= RotSpeedDeg * DeltaSeconds; }
	if (PC->IsInputKeyDown(EKeys::E)) { CameraYaw += RotSpeedDeg * DeltaSeconds; }

	Root->SetRelativeRotation(FRotator(0.f, CameraYaw, 0.f));
	SpringArm->SetRelativeRotation(FRotator(CameraPitch, 0.f, 0.f));

	// Pan with WASD / arrows in the camera's yaw-relative plane; speed scales with zoom.
	float Fwd = 0.f, Right = 0.f;
	if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up))    { Fwd += 1.f; }
	if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down))  { Fwd -= 1.f; }
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) { Right += 1.f; }
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))  { Right -= 1.f; }

	FVector2D In(Fwd, Right);
	if (!In.IsNearlyZero())
	{
		In = In.GetSafeNormal();
		const FRotator Yaw(0.f, CameraYaw, 0.f);
		const FVector F = Yaw.RotateVector(FVector::ForwardVector);
		const FVector R = Yaw.RotateVector(FVector::RightVector);
		FVector Delta = (F * In.X + R * In.Y);
		Delta.Z = 0.f;
		AddActorWorldOffset(Delta * (CurrentArm * PanScreensPerSec) * DeltaSeconds, false);
	}

	// Smooth zoom.
	CurrentArm = FMath::FInterpTo(CurrentArm, TargetArm, DeltaSeconds, 12.f);
	SpringArm->TargetArmLength = CurrentArm;
}

void ACityCameraPawn::SelectUnderCursor()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	UWorld* W = GetWorld();
	UCitySimSubsystem* S = W ? W->GetSubsystem<UCitySimSubsystem>() : nullptr;
	if (!PC || !S)
	{
		return;
	}
	// Pick the building under the cursor: project to the ground plane (z = 0).
	FVector Origin, Dir;
	if (PC->DeprojectMousePositionToWorld(Origin, Dir) && FMath::Abs(Dir.Z) > KINDA_SMALL_NUMBER)
	{
		const float T = -Origin.Z / Dir.Z;
		if (T > 0.f)
		{
			const FVector Hit = Origin + Dir * T;
			const FVector2D SimXY = CityWorld::ToSimMeters(Hit.X, Hit.Y);
			S->SelectBuildingAt(SimXY.X, SimXY.Y);
		}
	}
}

void ACityCameraPawn::SpeedPaused()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SetSpeed(ESimSpeed::Paused); } }
}

void ACityCameraPawn::SpeedNormal()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SetSpeed(ESimSpeed::Normal); } }
}

void ACityCameraPawn::SpeedFast()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SetSpeed(ESimSpeed::Fast); } }
}

void ACityCameraPawn::SaveGame()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SaveCity(); } }
}

void ACityCameraPawn::BackToMenu()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->ReturnToMenu(); } }
}
