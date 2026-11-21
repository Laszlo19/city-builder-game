#include "CitySimSubsystem.h"

#include "SimBridge.h"
#include "SCityHud.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"

bool UCitySimSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// Only in real game worlds (PIE / standalone), never editor preview or inactive worlds.
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->IsGameWorld();
	}
	return false;
}

void UCitySimSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Bridge = MakeUnique<FSimBridge>();
}

void UCitySimSubsystem::Deinitialize()
{
	if (Hud.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Hud.ToSharedRef());
	}
	Hud.Reset();
	Bridge.Reset();
	Super::Deinitialize();
}

TStatId UCitySimSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCitySimSubsystem, STATGROUP_Tickables);
}

double UCitySimSubsystem::SpeedToMinutesPerSecond() const
{
	switch (Speed)
	{
	case ESimSpeed::Paused: return 0.0;
	case ESimSpeed::Fast:   return 360.0;   // 6 sim-hours / real-second
	case ESimSpeed::Normal:
	default:                return 60.0;    // 1 sim-hour / real-second
	}
}

void UCitySimSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Bridge)
	{
		return;
	}

	// Generate on the first tick (not during world init) so startup stays responsive.
	if (!bGenerated)
	{
		const double Start = FPlatformTime::Seconds();
		Bridge->Generate(static_cast<uint32_t>(NumCitizens));
		bGenerated = true;
		UE_LOG(LogTemp, Display, TEXT("CitySim: generated %lld citizens, %lld buildings in %.2f s"),
			Population(), BuildingCount(), FPlatformTime::Seconds() - Start);
		return;
	}

	SmoothedFps = FMath::FInterpTo(SmoothedFps, DeltaTime > 0.f ? 1.f / DeltaTime : 0.f, DeltaTime, 4.f);

	// Clamp the step so a hitch can't make the sim leap hundreds of hours.
	const double AdvanceMin = FMath::Min(DeltaTime, 0.1f) * SpeedToMinutesPerSecond();
	Bridge->AdvanceMinutes(AdvanceMin);

	// Create the HUD once the game viewport exists.
	if (!Hud.IsValid() && GEngine && GEngine->GameViewport)
	{
		TSharedRef<SCityHud> Widget = SNew(SCityHud).Sim(this);
		GEngine->GameViewport->AddViewportWidgetContent(Widget, 10);
		Hud = Widget;
	}
}
