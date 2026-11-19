// SimCore: headless city simulation core. Plain C++20, no Unreal, no module-specific concepts.
//
// Design rules (see CLAUDE.md):
//  - Citizens are real: every one has a persistent home, job, schedule and identity.
//  - Data-oriented: one array per field (structure of arrays).
//  - Schedules instead of ticking: position is computed from the clock, work happens only at decisions.
//  - Decisions are time-sliced: each citizen gets one "daily" decision pass per simulated day.
//  - Deterministic: same seed + same inputs -> same state, regardless of thread count.
#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace sim {

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr int kMinutesPerDay = 1440;

struct Config {
    uint32_t citizens = 1'000'000;
    uint64_t seed = 12345;
    int zonesPerSide = 32;      // route-cache zones (zonesPerSide^2 of them)
    float zoneSizeM = 625.f;    // 32 * 625 m = 20 km map
    unsigned threads = 0;       // 0 = all hardware threads
};

// --------------------------------------------------------------------------------------------
// Deterministic hashing / RNG (stateless: same inputs -> same number)
// --------------------------------------------------------------------------------------------
inline uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
inline uint64_t hash(uint64_t a, uint64_t b = 0, uint64_t c = 0, uint64_t d = 0) {
    return mix(a ^ mix(b ^ mix(c ^ mix(d))));
}
inline double unit(uint64_t h) { return double(h >> 11) * (1.0 / 9007199254740992.0); }  // [0,1)

// --------------------------------------------------------------------------------------------
// Data
// --------------------------------------------------------------------------------------------
enum class BuildingKind : uint8_t { Residential, Workplace };

// Buildings come from modules in the real game; SimCore only sees behaviors (Housing, Workplace).
struct Buildings {
    std::vector<float> x, y;
    std::vector<uint16_t> zone;
    std::vector<BuildingKind> kind;
    std::vector<uint32_t> capacity;   // residents or jobs
    std::vector<uint32_t> occupied;
    std::vector<uint8_t> minEducation;  // Workplace "education" param; ignored without the column
    size_t size() const { return x.size(); }
    uint32_t add(float px, float py, uint16_t z, BuildingKind k, uint32_t cap, uint8_t edu);
    size_t bytes() const;
};

// Core citizen data. Everything else (education, wealth, opinions...) is a module column.
struct Citizens {
    std::vector<uint16_t> ageDays;     // 65535 days ~ 179 years
    std::vector<uint16_t> generation;  // (index, generation) = persistent identity; bumps when a slot is reused
    std::vector<uint32_t> home;        // building index
    std::vector<uint32_t> job;         // building index or kNone
    std::vector<uint16_t> depart;      // minute of day leaving home
    std::vector<uint16_t> commute;     // minutes, one way
    std::vector<uint16_t> workLen;     // minutes at work
    size_t size() const { return home.size(); }
    void resize(size_t n);
    size_t bytes() const;
};

// Per-citizen columns added by modules (manifest "citizenColumns"). u8 only for now.
struct Columns {
    std::vector<std::string> names;
    std::vector<std::vector<uint8_t>> data;
    std::vector<uint8_t> defaults;   // value a newborn gets
    int find(const std::string& name) const;
    int addU8(const std::string& name, size_t count, uint8_t def);
    size_t bytes() const;
};

// --------------------------------------------------------------------------------------------
// Traffic: zone-level road graph, cached zone-to-zone travel times, congestion feedback.
// Stand-in for the generic network system + Roads module (graph is a grid of arterials with
// faster "highway" rows/columns).
// --------------------------------------------------------------------------------------------
class Traffic {
public:
    void build(int side, float zoneSizeM);
    uint16_t travel(uint16_t from, uint16_t to) const { return cache_[size_t(from) * n_ + to]; }
    // od: n*n trips (from*n + to). Assigns trips on current shortest paths, updates congestion
    // costs (smoothed), refreshes the travel-time cache.
    void update(const std::vector<uint32_t>& od, unsigned threads);
    int zones() const { return n_; }
    double congestionIndex() const { return congestion_; }  // trip-weighted cost / free-flow cost
    double busiestRoadLoad() const { return maxRatio_; }     // trips / capacity on the busiest edge
    size_t bytes() const;

    // Serialization (the congestion state must survive a save so commutes stay identical).
    void save(std::ostream& os) const;
    bool load(std::istream& is);

private:
    struct Edge { uint16_t from, to; float freeMin; float capPerDay; float costMin; };
    int side_ = 0, n_ = 0;
    std::vector<uint32_t> first_;  // CSR: edges of node i are first_[i]..first_[i+1]
    std::vector<Edge> edges_;
    std::vector<uint16_t> cache_;
    double congestion_ = 1.0;
    double maxRatio_ = 0;
};

// --------------------------------------------------------------------------------------------
// Simulation
// --------------------------------------------------------------------------------------------
struct DayStats {
    uint32_t deaths = 0, births = 0, jobChanges = 0, moves = 0, hired = 0, failedJobSearch = 0, retired = 0;
};

struct Snapshot {
    uint32_t population = 0, workingAge = 0, employed = 0;
    double avgCommuteMin = 0;
    uint32_t homesFree = 0, jobsFree = 0;
};

class Simulation;

// A module's simulation system. Called in bulk (once per day / at generation), never per citizen,
// so modules can't add per-citizen virtual calls to the hot path.
class System {
public:
    virtual ~System() = default;
    virtual const char* name() const = 0;
    virtual void onGenerate(Simulation&) {}  // population exists; register/fill columns here
    virtual void onDay(Simulation&) {}       // once per simulated day, at 00:00
    // After a load, state (incl. module columns) is already restored; onGenerate did NOT run.
    // Re-bind to it here (e.g. cache the index of a column this module owns). Never fill data.
    virtual void onLoad(Simulation&) {}
};

class Simulation {
public:
    explicit Simulation(const Config& cfg);

    void addSystem(std::unique_ptr<System> s) { systems_.push_back(std::move(s)); }
    void generate();   // city + population + homes + jobs + initial traffic
    void stepHour();   // advance one simulated hour

    // Save/load the full authoritative state (binary, little-endian; PC platforms only). Load
    // overwrites everything, rebuilds the derived indexes, and calls System::onLoad on attached
    // systems so modules can re-bind. Returns false on a bad magic, version or truncated stream.
    bool save(std::ostream& os) const;
    bool load(std::istream& is);
    bool saveToFile(const std::string& path) const;
    bool loadFromFile(const std::string& path);

    uint32_t day() const { return day_; }
    uint32_t hour() const { return hour_; }

    struct Pos { float x, y; uint8_t phase; };  // phase: 0 home, 1 to work, 2 at work, 3 to home
    Pos positionAt(uint32_t citizen, uint16_t minuteOfDay) const;

    // All citizens within r metres of (x,y) at a minute of the day ("who needs a full agent?").
    size_t queryNear(float x, float y, float r, uint16_t minute, std::vector<uint32_t>* out) const;

    uint64_t stateHash() const;
    Snapshot snapshot() const;
    const DayStats& lastDay() const { return lastDay_; }
    double lastTrafficMs() const { return lastTrafficMs_; }

    const Citizens& citizens() const { return cit_; }
    const Buildings& buildings() const { return bld_; }
    const Columns& columns() const { return cols_; }
    Columns& columns() { return cols_; }
    const Traffic& traffic() const { return traffic_; }
    unsigned threads() const { return threads_; }
    float mapSizeM() const { return cfg_.zoneSizeM * cfg_.zonesPerSide; }

    // Invariant check for tests: occupancy counters match actual assignments.
    bool checkInvariants(std::string* why) const;

private:
    void generateCity();
    void generatePopulation();
    void rebuildIndices();  // reconstruct per-zone lists / free counters / eduCol_ from buildings
    void dailyDecision(uint32_t c);
    void ageEveryone();
    void updateTraffic();
    void recomputeSchedule(uint32_t c);
    bool seekJob(uint32_t c, uint64_t rnd);
    bool seekHome(uint32_t c, uint16_t nearZone, uint64_t rnd);
    void releaseJob(uint32_t c);
    uint16_t zoneOf(float x, float y) const;
    uint8_t education(uint32_t c) const { return eduCol_ < 0 ? 255 : cols_.data[eduCol_][c]; }

    Config cfg_;
    unsigned threads_;
    Buildings bld_;
    Citizens cit_;
    Columns cols_;
    Traffic traffic_;
    std::vector<std::vector<uint32_t>> resByZone_, workByZone_;
    std::vector<uint32_t> freeHomes_, freeJobs_;  // per zone
    std::vector<std::unique_ptr<System>> systems_;
    int eduCol_ = -1;
    uint32_t day_ = 0, hour_ = 0;
    DayStats today_, lastDay_;
    double lastTrafficMs_ = 0;
};

// --------------------------------------------------------------------------------------------
// Near-camera spatial index
// --------------------------------------------------------------------------------------------
// A rebuildable uniform grid that buckets every citizen by its position at a chosen minute, so a
// small-radius "who is near P?" query touches only nearby citizens instead of scanning all of them.
// Exact for the minute it was built at; rebuild at the background "who is near" rate (CLAUDE.md) as
// positions drift. The caller (the renderer) owns it, so the base simulation's memory is unaffected.
class NearIndex {
public:
    // Bucket all citizens by positionAt(minute). cellM = grid cell size in metres.
    void build(const Simulation& sim, uint16_t minute, float cellM = 256.f);
    // Citizens within r metres of (x, y) at the index's minute. Exact; appends ids to *out if given.
    size_t query(const Simulation& sim, float x, float y, float r, std::vector<uint32_t>* out) const;
    uint16_t minute() const { return minute_; }
    int side() const { return side_; }
    size_t bytes() const;

private:
    float cellM_ = 256.f;
    int side_ = 0;
    uint16_t minute_ = 0;
    std::vector<uint32_t> cellStart_;  // CSR offsets into items_, size side_*side_ + 1
    std::vector<uint32_t> items_;      // citizen ids grouped by cell
};

}  // namespace sim
