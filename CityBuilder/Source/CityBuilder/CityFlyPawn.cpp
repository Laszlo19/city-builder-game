#include "CityFlyPawn.h"

#include "CitySimSubsystem.h"
#include "CityWorldScale.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

ACityFlyPawn::ACityFlyPawn()
{
	// Fast enough to roam a 20 km map (default ADefaultPawn speed of ~12 m/s is far too slow here).
	if (UFloatingPawnMovement* Move = Cast<UFloatingPawnMovement>(GetMovementComponent()))
	{
		Move->MaxSpeed = 150000.f;        // 1.5 km/s
		Move->Acceleration = 1200000.f;
		Move->Deceleration = 4000000.f;
	}
}

void ACityFlyPawn::BeginPlay()
{
	Super::BeginPlay();

	// Ghost camera: no collision, so you can descend all the way to street level and below.
	SetActorEnableCollision(false);

	// Start on the near side of the map centre (origin), up and back, looking down at it.
	SetActorLocation(FVector(0.f, -180000.f, 180000.f));
}

void ACityFlyPawn::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (NewController)
	{
		// Look toward the map centre at a ~45 degree downward angle.
		NewController->SetControlRotation(FRotator(-45.f, 90.f, 0.f));
	}
}

void ACityFlyPawn::SetupPlayerInputComponent(UInputComponent* InInputComponent)
{
	Super::SetupPlayerInputComponent(InInputComponent);
	if (InInputComponent)
	{
		InInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACityFlyPawn::ScrollIn);
		InInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACityFlyPawn::ScrollOut);
		InInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACityFlyPawn::SpeedPaused);
		InInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACityFlyPawn::SpeedNormal);
		InInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ACityFlyPawn::SpeedFast);
		InInputComponent->BindKey(EKeys::F5, IE_Pressed, this, &ACityFlyPawn::SaveGame);
		// M returns to the menu. (Esc also does, but in the editor Esc stops Play-In-Editor first.)
		InInputComponent->BindKey(EKeys::M, IE_Pressed, this, &ACityFlyPawn::BackToMenu);
		InInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ACityFlyPawn::BackToMenu);
	}
}

void ACityFlyPawn::ScrollIn()  { Dolly(+1.f); }
void ACityFlyPawn::ScrollOut() { Dolly(-1.f); }

void ACityFlyPawn::Dolly(float Sign)
{
	// Move along the view direction; step scales with height so one notch is fine near the ground
	// and coarse when kilometres up.
	const float Step = FMath::Max(3000.f, FMath::Abs(GetActorLocation().Z) * 0.2f);
	const FVector Dir = GetControlRotation().Vector();
	AddActorWorldOffset(Dir * (Sign * Step), false);
}

void ACityFlyPawn::SpeedPaused()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SetSpeed(ESimSpeed::Paused); } }
}

void ACityFlyPawn::SpeedNormal()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SetSpeed(ESimSpeed::Normal); } }
}

void ACityFlyPawn::SpeedFast()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SetSpeed(ESimSpeed::Fast); } }
}

void ACityFlyPawn::SaveGame()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->SaveCity(); } }
}

void ACityFlyPawn::BackToMenu()
{
	if (UWorld* W = GetWorld()) { if (UCitySimSubsystem* S = W->GetSubsystem<UCitySimSubsystem>()) { S->ReturnToMenu(); } }
}
