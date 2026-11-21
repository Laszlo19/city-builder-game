#include "CityFlyPawn.h"

#include "CitySimSubsystem.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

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
	}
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

void ACityFlyPawn::ScrollIn()  { Dolly(+1.f); }
void ACityFlyPawn::ScrollOut() { Dolly(-1.f); }

void ACityFlyPawn::Dolly(float Sign)
{
	// Move along the view direction. Step scales with height so one notch covers a sensible distance
	// whether you're near the ground or kilometres up over the 20 km map.
	const float Step = FMath::Max(5000.f, FMath::Abs(GetActorLocation().Z) * 0.2f);
	const FVector Dir = GetControlRotation().Vector();
	AddActorWorldOffset(Dir * (Sign * Step), false);
}
