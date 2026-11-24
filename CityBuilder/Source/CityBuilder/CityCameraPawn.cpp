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
	SpringArm->bEnableCameraLag = false;   // lag made rotation jitter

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
	InInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ACityCameraPawn::OnLeftPressed);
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

	// Mouse drag: middle = grab-pan the ground, right = rotate + tilt. Cursor is free, so use its delta.
	float MouseX = 0.f, MouseY = 0.f;
	const bool bHaveMouse = PC->GetMousePosition(MouseX, MouseY);
	const FVector2D Mouse(MouseX, MouseY);
	const bool bMMB = PC->IsInputKeyDown(EKeys::MiddleMouseButton);
	const bool bRMB = PC->IsInputKeyDown(EKeys::RightMouseButton);
	if ((bMMB || bRMB) && bHaveMouse)
	{
		if (bMouseDrag)   // skip the first frame so there's no jump
		{
			const FVector2D Delta = Mouse - LastMouse;
			if (bRMB)
			{
				CameraYaw += Delta.X * 0.35f;
				CameraPitch = FMath::Clamp(CameraPitch - Delta.Y * 0.3f, MinPitch, MaxPitch);
			}
			else
			{
				const FRotator YawRot(0.f, CameraYaw, 0.f);
				const FVector F = YawRot.RotateVector(FVector::ForwardVector);
				const FVector R = YawRot.RotateVector(FVector::RightVector);
				const float K = CurrentArm * 0.0022f;   // world uu per pixel, scales with zoom
				AddActorWorldOffset(-(R * Delta.X + F * Delta.Y) * K, false);
			}
		}
		bMouseDrag = true;
	}
	else
	{
		bMouseDrag = false;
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

	// Drag-paint zones while the left button is held (only if a paint started on the map).
	if (bPainting)
	{
		if (PC->IsInputKeyDown(EKeys::LeftMouseButton))
		{
			FVector2D Sim;
			if (UCitySimSubsystem* S = GetWorld() ? GetWorld()->GetSubsystem<UCitySimSubsystem>() : nullptr)
			{
				if (GroundHitSim(Sim)) { S->PaintZoneAt(Sim.X, Sim.Y); }
			}
		}
		else
		{
			bPainting = false;
		}
	}
}

bool ACityCameraPawn::GroundHitSim(FVector2D& OutSim) const
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return false;
	}
	FVector Origin, Dir;
	if (PC->DeprojectMousePositionToWorld(Origin, Dir) && FMath::Abs(Dir.Z) > KINDA_SMALL_NUMBER)
	{
		const float T = -Origin.Z / Dir.Z;
		if (T > 0.f)
		{
			const FVector Hit = Origin + Dir * T;
			OutSim = CityWorld::ToSimMeters(Hit.X, Hit.Y);
			return true;
		}
	}
	return false;
}

void ACityCameraPawn::OnLeftPressed()
{
	UWorld* W = GetWorld();
	UCitySimSubsystem* S = W ? W->GetSubsystem<UCitySimSubsystem>() : nullptr;
	FVector2D Sim;
	if (!S || !GroundHitSim(Sim))
	{
		return;
	}
	if (S->GetTool() == ETool::Select)
	{
		S->SelectBuildingAt(Sim.X, Sim.Y);
	}
	else
	{
		S->PaintZoneAt(Sim.X, Sim.Y);
		bPainting = true;   // keep painting while dragging (see Tick)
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
