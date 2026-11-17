// Save / load for SimCore. Binary, little-endian; PC platforms only (all little-endian).
//
// Only authoritative state is written: config, clock, per-day stats, buildings, citizens,
// module columns and the traffic congestion state. Everything derivable (per-zone building
// lists, free-slot counters, the education column index) is rebuilt on load, so it can never
// drift out of sync with the data it summarizes.
//
// Module per-citizen data rides along generically in the Columns section, so the stand-in
// modules need no save code. (Per-module *non-column* save sections, with length framing so a
// missing module's section is skipped, are the next extension; see SimCore/README.md.)
#include <fstream>
#include <istream>
#include <ostream>
#include <string>
#include <vector>

#include "simcore/parallel.h"
#include "simcore/simcore.h"

namespace sim {
namespace {

constexpr char kMagic[8] = {'S', 'I', 'M', 'C', 'O', 'R', 'E', '1'};
constexpr uint32_t kFormatVersion = 1;
constexpr uint64_t kMaxCount = 2'000'000'000ull;  // sanity bound against corrupt lengths

template <class T>
void wpod(std::ostream& os, const T& v) {
    os.write(reinterpret_cast<const char*>(&v), sizeof(T));
}
template <class T>
bool rpod(std::istream& is, T& v) {
    return bool(is.read(reinterpret_cast<char*>(&v), sizeof(T)));
}

void wstr(std::ostream& os, const std::string& s) {
    uint64_t n = s.size();
    wpod(os, n);
    if (n) os.write(s.data(), std::streamsize(n));
}
bool rstr(std::istream& is, std::string& s) {
    uint64_t n = 0;
    if (!rpod(is, n) || n > kMaxCount) return false;
    s.resize(size_t(n));
    return n == 0 || bool(is.read(s.data(), std::streamsize(n)));
}

template <class V>
void wvec(std::ostream& os, const std::vector<V>& v) {
    uint64_t n = v.size();
    wpod(os, n);
    if (n) os.write(reinterpret_cast<const char*>(v.data()), std::streamsize(n * sizeof(V)));
}
template <class V>
bool rvec(std::istream& is, std::vector<V>& v) {
    uint64_t n = 0;
    if (!rpod(is, n) || n > kMaxCount) return false;
    v.resize(size_t(n));
    return n == 0 || bool(is.read(reinterpret_cast<char*>(v.data()), std::streamsize(n * sizeof(V))));
}

}  // namespace

// --------------------------------------------------------------------------------------------
// Traffic
// --------------------------------------------------------------------------------------------
void Traffic::save(std::ostream& os) const {
    wpod(os, side_);
    wpod(os, n_);
    wvec(os, first_);
    wvec(os, edges_);
    wvec(os, cache_);
    wpod(os, congestion_);
    wpod(os, maxRatio_);
}

bool Traffic::load(std::istream& is) {
    bool ok = rpod(is, side_) && rpod(is, n_) && rvec(is, first_) && rvec(is, edges_) &&
              rvec(is, cache_) && rpod(is, congestion_) && rpod(is, maxRatio_);
    return ok;
}

// --------------------------------------------------------------------------------------------
// Simulation
// --------------------------------------------------------------------------------------------
void Simulation::rebuildIndices() {
    const int nz = cfg_.zonesPerSide * cfg_.zonesPerSide;
    resByZone_.assign(nz, {});
    workByZone_.assign(nz, {});
    freeHomes_.assign(nz, 0);
    freeJobs_.assign(nz, 0);
    for (uint32_t b = 0; b < bld_.size(); ++b) {
        uint16_t z = bld_.zone[b];
        uint32_t free = bld_.capacity[b] - bld_.occupied[b];
        if (bld_.kind[b] == BuildingKind::Residential) {
            resByZone_[z].push_back(b);
            freeHomes_[z] += free;
        } else {
            workByZone_[z].push_back(b);
            freeJobs_[z] += free;
        }
    }
    eduCol_ = cols_.find("education");
}

bool Simulation::save(std::ostream& os) const {
    os.write(kMagic, sizeof(kMagic));
    wpod(os, kFormatVersion);

    wpod(os, cfg_);
    wpod(os, day_);
    wpod(os, hour_);
    wpod(os, today_);
    wpod(os, lastDay_);

    // Buildings (SoA).
    wvec(os, bld_.x);
    wvec(os, bld_.y);
    wvec(os, bld_.zone);
    wvec(os, bld_.kind);
    wvec(os, bld_.capacity);
    wvec(os, bld_.occupied);
    wvec(os, bld_.minEducation);

    // Citizens (SoA).
    wvec(os, cit_.ageDays);
    wvec(os, cit_.generation);
    wvec(os, cit_.home);
    wvec(os, cit_.job);
    wvec(os, cit_.depart);
    wvec(os, cit_.commute);
    wvec(os, cit_.workLen);

    // Module columns.
    uint32_t ncols = uint32_t(cols_.names.size());
    wpod(os, ncols);
    for (uint32_t i = 0; i < ncols; ++i) {
        wstr(os, cols_.names[i]);
        wpod(os, cols_.defaults[i]);
        wvec(os, cols_.data[i]);
    }

    traffic_.save(os);
    return bool(os);
}

bool Simulation::load(std::istream& is) {
    char magic[8];
    if (!is.read(magic, sizeof(magic))) return false;
    for (int i = 0; i < 8; ++i)
        if (magic[i] != kMagic[i]) return false;
    uint32_t version = 0;
    if (!rpod(is, version) || version != kFormatVersion) return false;

    if (!rpod(is, cfg_) || !rpod(is, day_) || !rpod(is, hour_) || !rpod(is, today_) ||
        !rpod(is, lastDay_))
        return false;
    threads_ = resolveThreads(cfg_.threads);

    bool ok = rvec(is, bld_.x) && rvec(is, bld_.y) && rvec(is, bld_.zone) && rvec(is, bld_.kind) &&
              rvec(is, bld_.capacity) && rvec(is, bld_.occupied) && rvec(is, bld_.minEducation);
    ok = ok && rvec(is, cit_.ageDays) && rvec(is, cit_.generation) && rvec(is, cit_.home) &&
         rvec(is, cit_.job) && rvec(is, cit_.depart) && rvec(is, cit_.commute) &&
         rvec(is, cit_.workLen);
    if (!ok) return false;

    uint32_t ncols = 0;
    if (!rpod(is, ncols) || ncols > kMaxCount) return false;
    cols_.names.clear();
    cols_.defaults.clear();
    cols_.data.clear();
    for (uint32_t i = 0; i < ncols; ++i) {
        std::string name;
        uint8_t def = 0;
        std::vector<uint8_t> data;
        if (!rstr(is, name) || !rpod(is, def) || !rvec(is, data)) return false;
        cols_.names.push_back(std::move(name));
        cols_.defaults.push_back(def);
        cols_.data.push_back(std::move(data));
    }

    if (!traffic_.load(is)) return false;

    rebuildIndices();
    for (auto& s : systems_) s->onLoad(*this);
    lastTrafficMs_ = 0;
    return true;
}

bool Simulation::saveToFile(const std::string& path) const {
    std::ofstream f(path, std::ios::binary);
    return f && save(f);
}

bool Simulation::loadFromFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return f && load(f);
}

}  // namespace sim
