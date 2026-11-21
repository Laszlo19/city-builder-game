#include "CityCameraPawn.h"

#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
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
	SpringArm->SetRelativeRotation(FRotator(PitchDeg, 0.f, 0.f));
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 10.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
}

void ACityCameraPawn::BeginPlay()
{
	Super::BeginPlay();

	// Start over the centre of the 20 km map (1 m = 100 uu -> 10 km = 1,000,000 uu).
	SetActorLocation(FVector(1000000.f, 1000000.f, 0.f));
	CurrentArm = TargetArm;
	SpringArm->TargetArmLength = CurrentArm;
}

void ACityCameraPawn::SetupPlayerInputComponent(UInputComponent* InInputComponent)
{
	Super::SetupPlayerInputComponent(InInputComponent);
	if (InInputComponent)
	{
		InInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACityCameraPawn::ZoomIn);
		InInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACityCameraPawn::ZoomOut);
	}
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

	// Free the cursor once so it can reach the screen edges for edge-scrolling.
	if (!bInputReady)
	{
		PC->bShowMouseCursor = true;
		PC->SetInputMode(FInputModeGameAndUI());
		bInputReady = true;
	}

	float Fwd = 0.f, Right = 0.f;
	if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up))    Fwd += 1.f;
	if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down))  Fwd -= 1.f;
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) Right += 1.f;
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))  Right -= 1.f;

	// Screen-edge scroll.
	float MouseX = 0.f, MouseY = 0.f;
	if (PC->GetMousePosition(MouseX, MouseY))
	{
		int32 ViewX = 0, ViewY = 0;
		PC->GetViewportSize(ViewX, ViewY);
		const float Edge = 18.f;
		if (ViewX > 0 && ViewY > 0)
		{
			if (MouseX <= Edge)               Right -= 1.f;
			else if (MouseX >= ViewX - Edge)  Right += 1.f;
			if (MouseY <= Edge)               Fwd += 1.f;
			else if (MouseY >= ViewY - Edge)  Fwd -= 1.f;
		}
	}

	// Rotate around the focus.
	if (PC->IsInputKeyDown(EKeys::Q)) CameraYaw -= RotSpeedDeg * DeltaSeconds;
	if (PC->IsInputKeyDown(EKeys::E)) CameraYaw += RotSpeedDeg * DeltaSeconds;
	Root->SetRelativeRotation(FRotator(0.f, CameraYaw, 0.f));

	// Pan in the camera's yaw-relative plane; speed scales with zoom distance.
	FVector2D In(Fwd, Right);
	if (!In.IsNearlyZero())
	{
		In = In.GetSafeNormal();
		const FRotator Yaw(0.f, CameraYaw, 0.f);
		const FVector F = Yaw.RotateVector(FVector::ForwardVector);
		const FVector R = Yaw.RotateVector(FVector::RightVector);
		FVector Delta = (F * In.X + R * In.Y);
		Delta.Z = 0.f;
		const float Speed = CurrentArm * PanScreensPerSec;
		AddActorWorldOffset(Delta * Speed * DeltaSeconds, false);
	}

	// Smooth the zoom toward its target.
	CurrentArm = FMath::FInterpTo(CurrentArm, TargetArm, DeltaSeconds, 12.f);
	SpringArm->TargetArmLength = CurrentArm;
}
