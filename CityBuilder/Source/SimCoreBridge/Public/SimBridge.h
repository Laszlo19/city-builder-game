#pragma once

#include "CoreMinimal.h"   // defines the DLLEXPORT/DLLIMPORT behind SIMCOREBRIDGE_API

#include <cstdint>
#include <memory>
#include <string>

// Plain-C++ facade over sim::Simulation. Deliberately free of both Unreal types and SimCore
// headers (the simulation is hidden behind a pimpl), so the game module can drive the real
// simulation without seeing its internals and without pulling SimCore's include path.
class SIMCOREBRIDGE_API FSimBridge
{
public:
	FSimBridge();
	~FSimBridge();
	FSimBridge(const FSimBridge&) = delete;
	FSimBridge& operator=(const FSimBridge&) = delete;

	// Create and populate a city. Blocks (~1 s at 1M). Threads 0 = all hardware threads.
	void Generate(uint32_t Citizens, uint64_t Seed = 12345, unsigned Threads = 0);
	bool IsReady() const;

	// Binary save/load of the full authoritative state (SimCore guarantees a deterministic round
	// trip). Load replaces the current city. Both do file I/O; call them off the game thread.
	bool SaveToFile(const std::string& Path) const;
	bool LoadFromFile(const std::string& Path);

	// Advance simulated time. Runs the core one hour at a time as whole hours accrue; the
	// fractional minute is used only to compute render positions between hourly decision passes.
	void AdvanceMinutes(double Minutes);

	// Clock
	uint32_t Day() const;
	uint32_t Hour() const;
	int MinuteOfDay() const;   // 0..1439, including the fractional-hour part

	// Stats (cached; refreshed when a simulated hour ticks, not every frame)
	uint32_t Population() const;
	uint32_t WorkingAge() const;
	uint32_t Employed() const;
	double AvgCommuteMin() const;
	float MapSizeM() const;

	// Buildings (static after Generate)
	size_t BuildingCount() const;
	struct FBuildingView { float X, Y; int Kind; uint32_t Capacity, Occupied; int Zone; };
	FBuildingView GetBuilding(size_t Index) const;
	// Index of the building nearest to (x,y) within MaxDistMeters, or -1. For click-to-inspect.
	int64_t PickBuilding(float XMeters, float YMeters, float MaxDistMeters) const;

	// Citizens
	size_t CitizenCount() const;
	// Fill OutXY (length 2*Count) with the (x,y) of citizens [First, First+Count) at the current
	// minute of day. Out-of-range ids are written as (0,0).
	void FillPositions(uint32_t First, uint32_t Count, float* OutXY) const;

	// Near-camera LOD: pick the citizens within RadiusMeters of a point (in SimCore metres) at the
	// current minute, up to MaxCount, and remember them. Call at a low background rate as the camera
	// moves; then read NearCount() and FillNearPositions() each frame (cheap) to draw just those.
	void RefreshNear(float CenterXMeters, float CenterYMeters, float RadiusMeters, size_t MaxCount);
	size_t NearCount() const;
	void FillNearPositions(float* OutXY) const;   // length 2*NearCount(), at the current minute

private:
	std::unique_ptr<struct FSimBridgeImpl> Impl;
};
