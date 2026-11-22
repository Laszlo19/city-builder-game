#pragma once

#include "CoreMinimal.h"

// Shared SimCore-metres <-> Unreal-units convention, so the camera, ground and rendered content
// all agree. 1 m = 100 uu, and the centre of the SimCore map maps to the world origin (so the
// camera, which starts near the origin, looks straight at the city).
namespace CityWorld
{
	static constexpr float MetersToUU = 100.f;
	static constexpr float MapMeters  = 20000.f;   // SimCore default map (zoneSizeM * zonesPerSide)
	static constexpr float HalfMapUU  = 0.5f * MapMeters * MetersToUU;   // 1,000,000 uu

	FORCEINLINE FVector2D ToWorldXY(float MetersX, float MetersY)
	{
		return FVector2D((MetersX - MapMeters * 0.5f) * MetersToUU,
		                 (MetersY - MapMeters * 0.5f) * MetersToUU);
	}

	// Inverse: Unreal world XY (uu) back to SimCore metres.
	FORCEINLINE FVector2D ToSimMeters(float WorldX, float WorldY)
	{
		return FVector2D(WorldX / MetersToUU + MapMeters * 0.5f,
		                 WorldY / MetersToUU + MapMeters * 0.5f);
	}
}
