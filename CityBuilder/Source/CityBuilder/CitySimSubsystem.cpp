#include "CitySimSubsystem.h"

#include "SimBridge.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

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
	Bridge.Reset();
	Super::Deinitialize();
}

TStatId UCitySimSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCitySimSubsystem, STATGROUP_Tickables);
}

void UCitySimSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Bridge)
	{
		return;
	}

	// Generate on the first tick (not during world init) so startup stays responsive, then skip
	// advancing the frame we spent generating.
	if (!bGenerated)
	{
		const double Start = FPlatformTime::Seconds();
		Bridge->Generate(static_cast<uint32_t>(NumCitizens));
		bGenerated = true;
		UE_LOG(LogTemp, Display, TEXT("CitySim: generated %u citizens, %llu buildings in %.2f s"),
			Bridge->Population(), static_cast<unsigned long long>(Bridge->BuildingCount()),
			FPlatformTime::Seconds() - Start);
		return;
	}

	// Clamp the step so a hitch or breakpoint can't make the sim leap hundreds of hours.
	const double AdvanceMin = FMath::Min(DeltaTime, 0.1f) * SimMinutesPerRealSecond;
	Bridge->AdvanceMinutes(AdvanceMin);

	const int Minute = Bridge->MinuteOfDay();
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Green, FString::Printf(
			TEXT("CitySim  |  pop %u  |  day %u  %02d:%02d  |  %llu citizens  %llu buildings  |  avg commute %.1f min  |  %.0f fps"),
			Bridge->Population(), Bridge->Day(), Minute / 60, Minute % 60,
			static_cast<unsigned long long>(Bridge->CitizenCount()),
			static_cast<unsigned long long>(Bridge->BuildingCount()),
			Bridge->AvgCommuteMin(), DeltaTime > 0.f ? 1.f / DeltaTime : 0.f));
	}
}
