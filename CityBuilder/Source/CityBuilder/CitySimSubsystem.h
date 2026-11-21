#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SimBridge.h"   // complete type: TUniquePtr<FSimBridge> needs it for the UHT-generated ctor/dtor
#include "CitySimSubsystem.generated.h"

// Owns the single authoritative SimCore simulation for a game world and ticks it at a controllable
// speed. Phase 0: generates the city on the first tick and prints live stats on screen. Rendering
// (camera, buildings, citizen dots) comes in the next slice.
UCLASS()
class CITYBUILDER_API UCitySimSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// USubsystem
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject (via UTickableWorldSubsystem)
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	FSimBridge* GetSim() const { return Bridge.Get(); }

private:
	TUniquePtr<FSimBridge> Bridge;
	bool bGenerated = false;

	// How many citizens to simulate (the 1M milestone) and how fast time runs.
	int32 NumCitizens = 1000000;   // the 1M milestone (UHT-parsed header: no digit separators)
	double SimMinutesPerRealSecond = 60.0;   // 1 simulated hour per real second
};
