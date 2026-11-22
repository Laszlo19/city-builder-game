#include "SimBridge.h"

#include "simcore/simcore.h"

// Private state: the real simulation plus the sub-hour render clock and a cached snapshot.
struct FSimBridgeImpl
{
	std::unique_ptr<sim::Simulation> Sim;
	double FracMin = 0.0;   // [0,60): minutes into the current simulated hour
	sim::Snapshot Snap;     // refreshed on each hour tick, read cheaply by the HUD
	std::vector<uint32_t> NearIds;   // citizens near the camera, from the last RefreshNear
};

FSimBridge::FSimBridge() : Impl(std::make_unique<FSimBridgeImpl>()) {}
FSimBridge::~FSimBridge() = default;

void FSimBridge::Generate(uint32_t Citizens, uint64_t Seed, unsigned Threads)
{
	sim::Config Cfg;
	Cfg.citizens = Citizens;
	Cfg.seed = Seed;
	Cfg.threads = Threads;
	Impl->Sim = std::make_unique<sim::Simulation>(Cfg);
	Impl->Sim->generate();
	Impl->FracMin = 0.0;
	Impl->Snap = Impl->Sim->snapshot();
}

bool FSimBridge::IsReady() const { return Impl->Sim != nullptr; }

bool FSimBridge::SaveToFile(const std::string& Path) const
{
	return Impl->Sim ? Impl->Sim->saveToFile(Path) : false;
}

bool FSimBridge::LoadFromFile(const std::string& Path)
{
	auto Loaded = std::make_unique<sim::Simulation>(sim::Config{});
	if (!Loaded->loadFromFile(Path))
	{
		return false;
	}
	Impl->Sim = std::move(Loaded);
	Impl->FracMin = 0.0;
	Impl->Snap = Impl->Sim->snapshot();
	return true;
}

void FSimBridge::AdvanceMinutes(double Minutes)
{
	if (!Impl->Sim) return;
	Impl->FracMin += Minutes;
	bool bStepped = false;
	while (Impl->FracMin >= 60.0)
	{
		Impl->Sim->stepHour();
		Impl->FracMin -= 60.0;
		bStepped = true;
	}
	if (bStepped)
	{
		Impl->Snap = Impl->Sim->snapshot();
	}
}

uint32_t FSimBridge::Day() const { return Impl->Sim ? Impl->Sim->day() : 0; }
uint32_t FSimBridge::Hour() const { return Impl->Sim ? Impl->Sim->hour() : 0; }

int FSimBridge::MinuteOfDay() const
{
	if (!Impl->Sim) return 0;
	const int M = int(Impl->Sim->hour()) * 60 + int(Impl->FracMin);
	return M % sim::kMinutesPerDay;
}

uint32_t FSimBridge::Population() const { return Impl->Sim ? Impl->Snap.population : 0; }
uint32_t FSimBridge::WorkingAge() const { return Impl->Sim ? Impl->Snap.workingAge : 0; }
uint32_t FSimBridge::Employed() const { return Impl->Sim ? Impl->Snap.employed : 0; }
double FSimBridge::AvgCommuteMin() const { return Impl->Sim ? Impl->Snap.avgCommuteMin : 0.0; }
float FSimBridge::MapSizeM() const { return Impl->Sim ? Impl->Sim->mapSizeM() : 0.f; }

size_t FSimBridge::BuildingCount() const { return Impl->Sim ? Impl->Sim->buildings().size() : 0; }

FSimBridge::FBuildingView FSimBridge::GetBuilding(size_t Index) const
{
	FBuildingView V{ 0.f, 0.f, 0, 0u, 0u };
	if (!Impl->Sim) return V;
	const sim::Buildings& B = Impl->Sim->buildings();
	if (Index >= B.size()) return V;
	V.X = B.x[Index];
	V.Y = B.y[Index];
	V.Kind = int(B.kind[Index]);
	V.Capacity = B.capacity[Index];
	V.Occupied = B.occupied[Index];
	V.Zone = int(B.zone[Index]);
	return V;
}

int64_t FSimBridge::PickBuilding(float XMeters, float YMeters, float MaxDistMeters) const
{
	if (!Impl->Sim)
	{
		return -1;
	}
	const sim::Buildings& B = Impl->Sim->buildings();
	int64_t Best = -1;
	float BestD2 = MaxDistMeters * MaxDistMeters;
	for (size_t i = 0; i < B.size(); ++i)
	{
		const float dx = B.x[i] - XMeters;
		const float dy = B.y[i] - YMeters;
		const float d2 = dx * dx + dy * dy;
		if (d2 < BestD2)
		{
			BestD2 = d2;
			Best = int64_t(i);
		}
	}
	return Best;
}

size_t FSimBridge::CitizenCount() const { return Impl->Sim ? Impl->Sim->citizens().size() : 0; }

void FSimBridge::FillPositions(uint32_t First, uint32_t Count, float* OutXY) const
{
	if (!Impl->Sim || !OutXY) return;
	const uint16_t Minute = uint16_t(MinuteOfDay());
	const size_t N = Impl->Sim->citizens().size();
	for (uint32_t i = 0; i < Count; ++i)
	{
		const uint32_t c = First + i;
		if (c >= N)
		{
			OutXY[2 * i] = 0.f;
			OutXY[2 * i + 1] = 0.f;
			continue;
		}
		const sim::Simulation::Pos P = Impl->Sim->positionAt(c, Minute);
		OutXY[2 * i] = P.x;
		OutXY[2 * i + 1] = P.y;
	}
}

void FSimBridge::RefreshNear(float CenterXMeters, float CenterYMeters, float RadiusMeters, size_t MaxCount)
{
	Impl->NearIds.clear();
	if (!Impl->Sim)
	{
		return;
	}
	const uint16_t Minute = uint16_t(MinuteOfDay());
	Impl->Sim->queryNear(CenterXMeters, CenterYMeters, RadiusMeters, Minute, &Impl->NearIds);
	if (Impl->NearIds.size() > MaxCount)
	{
		Impl->NearIds.resize(MaxCount);
	}
}

size_t FSimBridge::NearCount() const { return Impl->NearIds.size(); }

void FSimBridge::FillNearPositions(float* OutXY) const
{
	if (!Impl->Sim || !OutXY)
	{
		return;
	}
	const uint16_t Minute = uint16_t(MinuteOfDay());
	for (size_t i = 0; i < Impl->NearIds.size(); ++i)
	{
		const sim::Simulation::Pos P = Impl->Sim->positionAt(Impl->NearIds[i], Minute);
		OutXY[2 * i] = P.x;
		OutXY[2 * i + 1] = P.y;
	}
}
