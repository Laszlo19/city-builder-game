#include <algorithm>
#include <chrono>
#include <cmath>

#include "simcore/parallel.h"
#include "simcore/simcore.h"

namespace sim {

// ============================================================================================
// Containers
// ============================================================================================
uint32_t Buildings::add(float px, float py, uint16_t z, BuildingKind k, uint32_t cap, uint8_t edu) {
    x.push_back(px); y.push_back(py); zone.push_back(z); kind.push_back(k);
    capacity.push_back(cap); occupied.push_back(0); minEducation.push_back(edu);
    return uint32_t(x.size() - 1);
}
size_t Buildings::bytes() const {
    return x.capacity() * 4 + y.capacity() * 4 + zone.capacity() * 2 + kind.capacity() +
           capacity.capacity() * 4 + occupied.capacity() * 4 + minEducation.capacity();
}

void Citizens::resize(size_t n) {
    ageDays.assign(n, 0); generation.assign(n, 0); home.assign(n, kNone); job.assign(n, kNone);
    depart.assign(n, 0); commute.assign(n, 0); workLen.assign(n, 0);
}
size_t Citizens::bytes() const {
    return (ageDays.capacity() + generation.capacity() + depart.capacity() + commute.capacity() +
            workLen.capacity()) * 2 + (home.capacity() + job.capacity()) * 4;
}

int Columns::find(const std::string& name) const {
    for (size_t i = 0; i < names.size(); ++i) if (names[i] == name) return int(i);
    return -1;
}
int Columns::addU8(const std::string& name, size_t count, uint8_t def) {
    if (int i = find(name); i >= 0) return i;
    names.push_back(name); data.emplace_back(count, def); defaults.push_back(def);
    return int(names.size() - 1);
}
size_t Columns::bytes() const {
    size_t b = 0;
    for (auto& d : data) b += d.capacity();
    return b;
}

// ============================================================================================
// Helpers
// ============================================================================================
namespace {
constexpr uint32_t kAdultDays = 18 * 365;
constexpr uint32_t kRetireDays = 67 * 365;
constexpr int kSearchRadius = 16;  // zones (~10 km)

// Ring of cells at Chebyshev distance r around a centre; k in [0, 8r).
inline void ringCell(int r, int k, int& dx, int& dy) {
    if (r == 0) { dx = dy = 0; return; }
    int s = 2 * r;
    if (k < s)          { dx = -r + k;           dy = -r; }
    else if (k < 2 * s) { dx = r;                dy = -r + (k - s); }
    else if (k < 3 * s) { dx = r - (k - 2 * s);  dy = r; }
    else                { dx = -r;               dy = r - (k - 3 * s); }
}

// Portable deterministic shuffle (std::shuffle differs between standard libraries).
template <class T>
void shuffle(std::vector<T>& v, uint64_t seed) {
    for (size_t i = v.size(); i > 1; --i) {
        size_t j = size_t(hash(seed, i) % i);
        std::swap(v[i - 1], v[j]);
    }
}

// Population density over the map, u,v in [0,1]: one big centre, four sub-centres, low base.
float density(float u, float v) {
    auto blob = [](float u, float v, float cu, float cv, float s, float a) {
        float d2 = (u - cu) * (u - cu) + (v - cv) * (v - cv);
        return a * std::exp(-d2 / (2 * s * s));
    };
    return 0.02f + blob(u, v, 0.5f, 0.5f, 0.12f, 1.0f) + blob(u, v, 0.25f, 0.3f, 0.06f, 0.45f) +
           blob(u, v, 0.75f, 0.25f, 0.05f, 0.35f) + blob(u, v, 0.7f, 0.75f, 0.07f, 0.4f) +
           blob(u, v, 0.28f, 0.72f, 0.05f, 0.3f);
}

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point t) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
}
}  // namespace

// ============================================================================================
// Generation
// ============================================================================================
Simulation::Simulation(const Config& cfg) : cfg_(cfg), threads_(resolveThreads(cfg.threads)) {}

uint16_t Simulation::zoneOf(float x, float y) const {
    int s = cfg_.zonesPerSide;
    int zx = std::clamp(int(x / cfg_.zoneSizeM), 0, s - 1);
    int zy = std::clamp(int(y / cfg_.zoneSizeM), 0, s - 1);
    return uint16_t(zy * s + zx);
}

void Simulation::generate() {
    traffic_.build(cfg_.zonesPerSide, cfg_.zoneSizeM);
    generatePopulation();  // ages
    generateCity();        // buildings sized to the population
    // Homes: fill residential buildings in a shuffled order.
    std::vector<uint32_t> res;
    for (uint32_t b = 0; b < bld_.size(); ++b) if (bld_.kind[b] == BuildingKind::Residential) res.push_back(b);
    shuffle(res, hash(cfg_.seed, 2));
    size_t bi = 0;
    for (uint32_t c = 0; c < cit_.size(); ++c) {
        while (bld_.occupied[res[bi]] >= bld_.capacity[res[bi]]) ++bi;
        uint32_t b = res[bi];
        cit_.home[c] = b;
        bld_.occupied[b]++;
        freeHomes_[bld_.zone[b]]--;
    }
    // Module systems fill their columns (education, wealth...).
    for (auto& s : systems_) s->onGenerate(*this);
    eduCol_ = cols_.find("education");
    // Jobs: working-age citizens look for work in a shuffled order.
    std::vector<uint32_t> order(cit_.size());
    for (uint32_t c = 0; c < order.size(); ++c) order[c] = c;
    shuffle(order, hash(cfg_.seed, 3));
    for (uint32_t c : order) {
        if (cit_.ageDays[c] >= kAdultDays && cit_.ageDays[c] < kRetireDays)
            seekJob(c, hash(cfg_.seed, 4, c));
    }
    // Let traffic settle: assign, re-plan, repeat.
    for (int i = 0; i < 4; ++i) {
        for (uint32_t c = 0; c < cit_.size(); ++c) recomputeSchedule(c);
        updateTraffic();
    }
    for (uint32_t c = 0; c < cit_.size(); ++c) recomputeSchedule(c);
}

void Simulation::generatePopulation() {
    cit_.resize(cfg_.citizens);
    for (uint32_t c = 0; c < cfg_.citizens; ++c) {
        double u = unit(hash(cfg_.seed, 1, c));
        double years = 88.0 * std::pow(u, 1.15);
        cit_.ageDays[c] = uint16_t(std::min(65000.0, years * 365.0));
    }
}

void Simulation::generateCity() {
    const int s = cfg_.zonesPerSide, nz = s * s;
    resByZone_.assign(nz, {});
    workByZone_.assign(nz, {});
    freeHomes_.assign(nz, 0);
    freeJobs_.assign(nz, 0);

    uint64_t working = 0;
    for (uint32_t c = 0; c < cit_.size(); ++c)
        if (cit_.ageDays[c] >= kAdultDays && cit_.ageDays[c] < kRetireDays) ++working;

    std::vector<double> dRes(nz), dJob(nz);
    double sumRes = 0, sumJob = 0, maxD = 0;
    for (int z = 0; z < nz; ++z) {
        float u = ((z % s) + 0.5f) / s, v = ((z / s) + 0.5f) / s;
        double d = density(u, v);
        maxD = std::max(maxD, d);
        dRes[z] = d;
        dJob[z] = std::pow(d, 2.2);  // jobs are more concentrated in centres than homes
        sumRes += dRes[z];
        sumJob += dJob[z];
    }
    const double totalHomes = cit_.size() * 1.04;  // a few % vacancy so people can move
    const double totalJobs = working * 0.97;

    auto makeBuildings = [&](int z, double total, BuildingKind kind, double avgSmall, double avgBig) {
        double dn = dRes[z] / maxD;  // 0..1 local density
        double avg = avgSmall + dn * dn * avgBig;
        uint32_t remaining = uint32_t(std::llround(total));
        uint32_t k = 0;
        while (remaining > 0) {
            uint64_t h = hash(cfg_.seed, 10 + int(kind), z, k++);
            uint32_t cap = uint32_t(std::max(2.0, avg * (0.5 + unit(h))));
            cap = std::min(cap, remaining);
            float px = ((z % s) + float(unit(hash(h, 1)))) * cfg_.zoneSizeM;
            float py = ((z / s) + float(unit(hash(h, 2)))) * cfg_.zoneSizeM;
            uint8_t edu = 0;
            if (kind == BuildingKind::Workplace) {
                double e = unit(hash(h, 3));
                edu = e < 0.30 ? 0 : e < 0.60 ? 1 : e < 0.85 ? 2 : 3;
            }
            uint32_t b = bld_.add(px, py, uint16_t(z), kind, cap, edu);
            if (kind == BuildingKind::Residential) { resByZone_[z].push_back(b); freeHomes_[z] += cap; }
            else                                   { workByZone_[z].push_back(b); freeJobs_[z] += cap; }
            remaining -= cap;
        }
    };
    for (int z = 0; z < nz; ++z) {
        makeBuildings(z, totalHomes * dRes[z] / sumRes, BuildingKind::Residential, 6, 400);
        makeBuildings(z, totalJobs * dJob[z] / sumJob, BuildingKind::Workplace, 8, 500);
    }
}

// ============================================================================================
// Decisions
// ============================================================================================
bool Simulation::seekJob(uint32_t c, uint64_t rnd) {
    const int s = cfg_.zonesPerSide;
    const uint16_t hz = bld_.zone[cit_.home[c]];
    const int hx = hz % s, hy = hz / s;
    const uint8_t edu = education(c);
    // Start at a random preferred distance, then widen, then try closer rings.
    const int r0 = int(rnd % 11);  // people accept 0-7 km commutes, not just the nearest job
    for (int pass = 0; pass <= kSearchRadius; ++pass) {
        int r = pass <= kSearchRadius - r0 ? r0 + pass : kSearchRadius - pass;
        if (r < 0) break;
        int cells = r == 0 ? 1 : 8 * r;
        int kStart = int(hash(rnd, r) % cells);
        for (int i = 0; i < cells; ++i) {
            int dx, dy;
            ringCell(r, (kStart + i) % cells, dx, dy);
            int x = hx + dx, y = hy + dy;
            if (x < 0 || y < 0 || x >= s || y >= s) continue;
            int z = y * s + x;
            if (!freeJobs_[z]) continue;
            const auto& list = workByZone_[z];
            size_t start = hash(rnd, z) % list.size();
            for (size_t j = 0; j < list.size(); ++j) {
                uint32_t b = list[(start + j) % list.size()];
                if (bld_.occupied[b] >= bld_.capacity[b] || bld_.minEducation[b] > edu) continue;
                bld_.occupied[b]++;
                freeJobs_[z]--;
                cit_.job[c] = b;
                return true;
            }
        }
    }
    return false;
}

bool Simulation::seekHome(uint32_t c, uint16_t nearZone, uint64_t rnd) {
    const int s = cfg_.zonesPerSide;
    const int hx = nearZone % s, hy = nearZone / s;
    const uint32_t old = cit_.home[c];
    for (int r = 0; r <= kSearchRadius; ++r) {
        int cells = r == 0 ? 1 : 8 * r;
        int kStart = int(hash(rnd, r) % cells);
        for (int i = 0; i < cells; ++i) {
            int dx, dy;
            ringCell(r, (kStart + i) % cells, dx, dy);
            int x = hx + dx, y = hy + dy;
            if (x < 0 || y < 0 || x >= s || y >= s) continue;
            int z = y * s + x;
            if (!freeHomes_[z]) continue;
            const auto& list = resByZone_[z];
            size_t start = hash(rnd, z) % list.size();
            for (size_t j = 0; j < list.size(); ++j) {
                uint32_t b = list[(start + j) % list.size()];
                if (b == old || bld_.occupied[b] >= bld_.capacity[b]) continue;
                bld_.occupied[old]--;
                freeHomes_[bld_.zone[old]]++;
                bld_.occupied[b]++;
                freeHomes_[z]--;
                cit_.home[c] = b;
                return true;
            }
        }
    }
    return false;
}

void Simulation::releaseJob(uint32_t c) {
    uint32_t b = cit_.job[c];
    if (b == kNone) return;
    bld_.occupied[b]--;
    freeJobs_[bld_.zone[b]]++;
    cit_.job[c] = kNone;
}

void Simulation::recomputeSchedule(uint32_t c) {
    uint32_t j = cit_.job[c];
    if (j == kNone) { cit_.depart[c] = cit_.commute[c] = cit_.workLen[c] = 0; return; }
    uint16_t commute = traffic_.travel(bld_.zone[cit_.home[c]], bld_.zone[j]);
    uint64_t h = hash(cfg_.seed, 20, c, (uint64_t(cit_.generation[c]) << 32) | j);  // stable per person+job
    int workStart = 420 + int(h % 180);                    // 07:00 - 10:00
    int workLen = unit(hash(h, 1)) < 0.15 ? 240 : 480;     // some part-time
    cit_.commute[c] = commute;
    cit_.workLen[c] = uint16_t(workLen);
    cit_.depart[c] = uint16_t((workStart - commute + kMinutesPerDay) % kMinutesPerDay);
}

void Simulation::dailyDecision(uint32_t c) {
    const uint64_t r = hash(cfg_.seed, 7, c, (uint64_t(cit_.generation[c]) << 32) | day_);
    const uint32_t age = cit_.ageDays[c];
    // Life cycle: death, and the slot is reused for a newborn in the same home (stable population
    // for now; real births/household logic comes with Zoning/Housing).
    double years = age / 365.0;
    double yearly = std::min(0.5, 0.00005 * std::exp(0.09 * years));
    if (unit(r) < yearly / 365.0) {
        releaseJob(c);
        cit_.generation[c]++;
        cit_.ageDays[c] = 0;
        for (size_t i = 0; i < cols_.data.size(); ++i) cols_.data[i][c] = cols_.defaults[i];
        recomputeSchedule(c);
        today_.deaths++;
        today_.births++;
        return;
    }
    if (age >= kRetireDays && cit_.job[c] != kNone) { releaseJob(c); today_.retired++; }
    if (age >= kAdultDays && age < kRetireDays) {
        if (cit_.job[c] == kNone) {
            if (seekJob(c, hash(r, 1))) today_.hired++; else today_.failedJobSearch++;
        } else if (unit(hash(r, 2)) < 1.0 / (3 * 365)) {  // changes job every ~3 years
            releaseJob(c);
            today_.jobChanges++;
            if (!seekJob(c, hash(r, 3))) today_.failedJobSearch++;
        }
    }
    if (age >= kAdultDays && unit(hash(r, 4)) < 1.0 / (8 * 365)) {  // moves every ~8 years
        uint16_t near = cit_.job[c] != kNone ? bld_.zone[cit_.job[c]] : bld_.zone[cit_.home[c]];
        if (seekHome(c, near, hash(r, 5))) today_.moves++;
    }
    recomputeSchedule(c);  // also re-routes this slice of commuters on today's traffic
}

void Simulation::ageEveryone() {
    auto& a = cit_.ageDays;
    parallelFor(a.size(), threads_, [&](size_t b, size_t e, unsigned) {
        for (size_t i = b; i < e; ++i) if (a[i] < 65535) a[i]++;
    });
}

void Simulation::updateTraffic() {
    auto t0 = Clock::now();
    const size_t nz = size_t(traffic_.zones());
    std::vector<std::vector<uint32_t>> parts(threads_, std::vector<uint32_t>(nz * nz, 0));
    parallelFor(cit_.size(), threads_, [&](size_t b, size_t e, unsigned t) {
        auto& od = parts[t];
        for (size_t c = b; c < e; ++c) {
            uint32_t j = cit_.job[c];
            if (j != kNone) od[size_t(bld_.zone[cit_.home[c]]) * nz + bld_.zone[j]]++;
        }
    });
    for (unsigned t = 1; t < threads_; ++t)
        for (size_t i = 0; i < nz * nz; ++i) parts[0][i] += parts[t][i];
    traffic_.update(parts[0], threads_);
    lastTrafficMs_ = msSince(t0);
}

void Simulation::stepHour() {
    if (hour_ == 0) {
        ageEveryone();
        for (auto& s : systems_) s->onDay(*this);
    }
    if (hour_ == 3) updateTraffic();  // nightly: yesterday's trips -> today's road costs
    const size_t n = cit_.size();
    const size_t b = n * hour_ / 24, e = n * (hour_ + 1) / 24;
    for (size_t c = b; c < e; ++c) dailyDecision(uint32_t(c));
    if (++hour_ == 24) {
        hour_ = 0;
        ++day_;
        lastDay_ = today_;
        today_ = {};
    }
}

// ============================================================================================
// Queries
// ============================================================================================
Simulation::Pos Simulation::positionAt(uint32_t c, uint16_t minute) const {
    const uint32_t h = cit_.home[c], j = cit_.job[c];
    if (j == kNone) return {bld_.x[h], bld_.y[h], 0};
    const int d = cit_.depart[c], cm = std::max<int>(1, cit_.commute[c]), w = cit_.workLen[c];
    const int t = (minute - d + kMinutesPerDay) % kMinutesPerDay;
    auto lerp = [&](uint32_t a, uint32_t b, float f) {
        return Pos{bld_.x[a] + (bld_.x[b] - bld_.x[a]) * f, bld_.y[a] + (bld_.y[b] - bld_.y[a]) * f, 0};
    };
    if (t < cm) { Pos p = lerp(h, j, float(t) / cm); p.phase = 1; return p; }
    if (t < cm + w) return {bld_.x[j], bld_.y[j], 2};
    if (t < 2 * cm + w) { Pos p = lerp(j, h, float(t - cm - w) / cm); p.phase = 3; return p; }
    return {bld_.x[h], bld_.y[h], 0};
}

size_t Simulation::queryNear(float x, float y, float r, uint16_t minute, std::vector<uint32_t>* out) const {
    const float r2 = r * r;
    std::vector<std::vector<uint32_t>> parts(threads_);
    std::vector<size_t> counts(threads_, 0);
    parallelFor(cit_.size(), threads_, [&](size_t b, size_t e, unsigned t) {
        for (size_t c = b; c < e; ++c) {
            Pos p = positionAt(uint32_t(c), minute);
            float dx = p.x - x, dy = p.y - y;
            if (dx * dx + dy * dy <= r2) {
                counts[t]++;
                if (out) parts[t].push_back(uint32_t(c));
            }
        }
    });
    size_t total = 0;
    for (unsigned t = 0; t < threads_; ++t) {
        total += counts[t];
        if (out) out->insert(out->end(), parts[t].begin(), parts[t].end());
    }
    return total;
}

uint64_t Simulation::stateHash() const {
    uint64_t h = hash(day_, hour_);
    for (size_t c = 0; c < cit_.size(); ++c) {
        h = hash(h, cit_.home[c], cit_.job[c],
                 (uint64_t(cit_.ageDays[c]) << 48) | (uint64_t(cit_.generation[c]) << 32) |
                     (uint64_t(cit_.depart[c]) << 16) | cit_.commute[c]);
    }
    for (auto& col : cols_.data)
        for (uint8_t v : col) h = hash(h, v);
    return h;
}

Snapshot Simulation::snapshot() const {
    Snapshot s;
    s.population = uint32_t(cit_.size());
    double commuteSum = 0;
    for (size_t c = 0; c < cit_.size(); ++c) {
        if (cit_.ageDays[c] >= kAdultDays && cit_.ageDays[c] < kRetireDays) s.workingAge++;
        if (cit_.job[c] != kNone) { s.employed++; commuteSum += cit_.commute[c]; }
    }
    s.avgCommuteMin = s.employed ? commuteSum / s.employed : 0;
    for (auto v : freeHomes_) s.homesFree += v;
    for (auto v : freeJobs_) s.jobsFree += v;
    return s;
}

bool Simulation::checkInvariants(std::string* why) const {
    auto fail = [&](const std::string& m) { if (why) *why = m; return false; };
    std::vector<uint32_t> occ(bld_.size(), 0);
    for (size_t c = 0; c < cit_.size(); ++c) {
        uint32_t h = cit_.home[c], j = cit_.job[c];
        if (h >= bld_.size() || bld_.kind[h] != BuildingKind::Residential) return fail("citizen without valid home");
        occ[h]++;
        if (j != kNone) {
            if (j >= bld_.size() || bld_.kind[j] != BuildingKind::Workplace) return fail("invalid job");
            if (eduCol_ >= 0 && bld_.minEducation[j] > cols_.data[eduCol_][c]) return fail("education requirement violated");
            occ[j]++;
        }
        if (2 * cit_.commute[c] + cit_.workLen[c] >= kMinutesPerDay) return fail("schedule longer than a day");
    }
    std::vector<uint32_t> fh(freeHomes_.size(), 0), fj(freeJobs_.size(), 0);
    for (size_t b = 0; b < bld_.size(); ++b) {
        if (occ[b] != bld_.occupied[b]) return fail("occupancy counter mismatch");
        if (occ[b] > bld_.capacity[b]) return fail("building over capacity");
        uint32_t free = bld_.capacity[b] - bld_.occupied[b];
        (bld_.kind[b] == BuildingKind::Residential ? fh : fj)[bld_.zone[b]] += free;
    }
    if (fh != freeHomes_ || fj != freeJobs_) return fail("per-zone free counters mismatch");
    return true;
}

}  // namespace sim
