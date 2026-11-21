// Near-camera spatial index: a uniform grid bucketing citizens by their position at one minute.
// A small-radius query then visits only the cells overlapping the query disk. Results are exact for
// the build minute (the same deterministic positionAt is used to bucket and to test), so a query
// returns precisely what the full-scan Simulation::queryNear would at that minute.
#include <algorithm>

#include "simcore/simcore.h"

namespace sim {

void NearIndex::build(const Simulation& sim, uint16_t minute, float cellM) {
    minute_ = minute;
    cellM_ = cellM > 1.f ? cellM : 1.f;
    const float mapM = sim.mapSizeM();
    side_ = std::max(1, int(mapM / cellM_) + 1);
    const int nc = side_ * side_;
    const size_t n = sim.citizens().size();

    // First pass: which cell each citizen falls in, and the per-cell counts.
    std::vector<uint32_t> cellOf(n);
    cellStart_.assign(size_t(nc) + 1, 0);
    for (size_t c = 0; c < n; ++c) {
        Simulation::Pos p = sim.positionAt(uint32_t(c), minute_);
        int cx = std::clamp(int(p.x / cellM_), 0, side_ - 1);
        int cy = std::clamp(int(p.y / cellM_), 0, side_ - 1);
        uint32_t cell = uint32_t(cy) * uint32_t(side_) + uint32_t(cx);
        cellOf[c] = cell;
        cellStart_[cell + 1]++;
    }
    // Prefix sum -> start offset of each cell.
    for (int i = 0; i < nc; ++i) cellStart_[i + 1] += cellStart_[i];

    // Second pass: scatter citizen ids into their cell's slot (counting sort).
    items_.resize(n);
    std::vector<uint32_t> cursor(cellStart_.begin(), cellStart_.begin() + nc);
    for (size_t c = 0; c < n; ++c) items_[cursor[cellOf[c]]++] = uint32_t(c);
}

size_t NearIndex::query(const Simulation& sim, float x, float y, float r,
                        std::vector<uint32_t>* out) const {
    if (side_ == 0) return 0;
    const float r2 = r * r;
    const int cxlo = std::clamp(int((x - r) / cellM_), 0, side_ - 1);
    const int cxhi = std::clamp(int((x + r) / cellM_), 0, side_ - 1);
    const int cylo = std::clamp(int((y - r) / cellM_), 0, side_ - 1);
    const int cyhi = std::clamp(int((y + r) / cellM_), 0, side_ - 1);

    size_t count = 0;
    for (int cy = cylo; cy <= cyhi; ++cy) {
        for (int cx = cxlo; cx <= cxhi; ++cx) {
            uint32_t cell = uint32_t(cy) * uint32_t(side_) + uint32_t(cx);
            for (uint32_t k = cellStart_[cell]; k < cellStart_[cell + 1]; ++k) {
                uint32_t c = items_[k];
                Simulation::Pos p = sim.positionAt(c, minute_);
                float dx = p.x - x, dy = p.y - y;
                if (dx * dx + dy * dy <= r2) {
                    ++count;
                    if (out) out->push_back(c);
                }
            }
        }
    }
    return count;
}

size_t NearIndex::bytes() const {
    return cellStart_.capacity() * sizeof(uint32_t) + items_.capacity() * sizeof(uint32_t);
}

}  // namespace sim
