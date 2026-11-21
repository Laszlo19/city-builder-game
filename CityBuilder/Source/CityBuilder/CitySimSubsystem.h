#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Widgets/SWidget.h"   // complete type for the TSharedPtr<SWidget> HUD member
#include "SimBridge.h"         // complete type: TUniquePtr<FSimBridge> needs it
#include "CitySimSubsystem.generated.h"

// Simulation speed selected from the HUD.
enum class ESimSpeed : uint8
{
	Paused,
	Normal,   // 1 simulated hour per real second
	Fast      // 6 simulated hours per real second
};

// Owns the single authoritative SimCore simulation for a game world, ticks it at the chosen speed,
// and shows an in-game HUD (population, clock, fps + speed buttons). Rendering of buildings and
// citizens comes in a later slice.
UCLASS()
class CITYBUILDER_API UCitySimSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	FSimBridge* GetSim() const { return Bridge.Get(); }

	// Speed control (HUD buttons).
	void SetSpeed(ESimSpeed InSpeed) { Speed = InSpeed; }
	ESimSpeed GetSpeed() const { return Speed; }

	// Read-only stats for the HUD.
	bool IsReady() const { return bGenerated; }
	int64 Population() const { return Bridge ? (int64)Bridge->Population() : 0; }
	uint32 Day() const { return Bridge ? Bridge->Day() : 0; }
	int MinuteOfDay() const { return Bridge ? Bridge->MinuteOfDay() : 0; }
	double AvgCommuteMin() const { return Bridge ? Bridge->AvgCommuteMin() : 0.0; }
	int64 CitizenCount() const { return Bridge ? (int64)Bridge->CitizenCount() : 0; }
	int64 BuildingCount() const { return Bridge ? (int64)Bridge->BuildingCount() : 0; }
	float Fps() const { return SmoothedFps; }

private:
	double SpeedToMinutesPerSecond() const;

	TUniquePtr<FSimBridge> Bridge;
	TSharedPtr<SWidget> Hud;
	bool bGenerated = false;
	ESimSpeed Speed = ESimSpeed::Normal;
	float SmoothedFps = 0.f;

	int32 NumCitizens = 1000000;   // the 1M milestone
};
