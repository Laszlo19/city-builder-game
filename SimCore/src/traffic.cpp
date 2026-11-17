#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

#include "simcore/parallel.h"
#include "simcore/simcore.h"

namespace sim {

namespace {
constexpr float kAccessMin = 4.f;       // walking to/from the car, parking, local streets
constexpr float kArterialKmh = 25.f;  // average incl. junctions and lights
constexpr float kHighwayKmh = 70.f;
constexpr float kArterialCapPerDay = 9000.f;   // daily commuter trips a zone-edge corridor absorbs
constexpr float kHighwayCapPerDay = 30000.f;   //   before it starts to slow down
constexpr int kHighwayEvery = 8;
}  // namespace

void Traffic::build(int side, float zoneSizeM) {
    side_ = side;
    n_ = side * side;
    first_.assign(n_ + 1, 0);
    edges_.clear();
    const float km = zoneSizeM / 1000.f;
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            first_[y * side + x] = uint32_t(edges_.size());
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; ++k) {
                int nx = x + dx[k], ny = y + dy[k];
                if (nx < 0 || ny < 0 || nx >= side || ny >= side) continue;
                bool horizontal = dy[k] == 0;
                bool highway = horizontal ? (y % kHighwayEvery == kHighwayEvery / 2)
                                          : (x % kHighwayEvery == kHighwayEvery / 2);
                float speed = highway ? kHighwayKmh : kArterialKmh;
                Edge e;
                e.from = uint16_t(y * side + x);
                e.to = uint16_t(ny * side + nx);
                e.freeMin = km / speed * 60.f;
                e.capPerDay = highway ? kHighwayCapPerDay : kArterialCapPerDay;
                e.costMin = e.freeMin;
                edges_.push_back(e);
            }
        }
    }
    first_[n_] = uint32_t(edges_.size());
    cache_.assign(size_t(n_) * n_, 0);
    update(std::vector<uint32_t>(size_t(n_) * n_, 0), 1);  // free-flow cache
}

void Traffic::update(const std::vector<uint32_t>& od, unsigned threads) {
    std::vector<std::vector<uint64_t>> flows(threads, std::vector<uint64_t>(edges_.size(), 0));
    parallelFor(size_t(n_), threads, [&](size_t b, size_t e, unsigned t) {
        std::vector<float> dist(n_);
        std::vector<uint32_t> pred(n_);
        using Item = std::pair<float, uint16_t>;
        for (size_t o = b; o < e; ++o) {
            std::fill(dist.begin(), dist.end(), std::numeric_limits<float>::infinity());
            std::fill(pred.begin(), pred.end(), kNone);
            std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
            dist[o] = 0;
            pq.push({0.f, uint16_t(o)});
            while (!pq.empty()) {
                auto [d, u] = pq.top();
                pq.pop();
                if (d > dist[u]) continue;
                for (uint32_t ei = first_[u]; ei < first_[u + 1]; ++ei) {
                    float nd = d + edges_[ei].costMin;
                    uint16_t v = edges_[ei].to;
                    if (nd < dist[v]) { dist[v] = nd; pred[v] = ei; pq.push({nd, v}); }
                }
            }
            // Cache row: travel time on the costs that produced today's routes.
            uint16_t* row = &cache_[o * n_];
            for (int dz = 0; dz < n_; ++dz)
                row[dz] = uint16_t(std::min(240.f, std::ceil(dist[dz] + kAccessMin)));
            // Assign today's trips from this origin along the shortest-path tree.
            const uint32_t* odRow = &od[o * n_];
            auto& fl = flows[t];
            for (int dz = 0; dz < n_; ++dz) {
                uint32_t trips = odRow[dz];
                if (!trips) continue;
                for (int v = dz; v != int(o);) {
                    uint32_t ei = pred[v];
                    fl[ei] += trips;
                    v = edges_[ei].from;
                }
            }
        }
    });
    // Congestion: BPR curve, smoothed (half old, half new) so routes don't flip back and forth.
    maxRatio_ = 0;
    double sumCost = 0, sumFree = 0;  // weighted by trips: how much slower the average trip is
    for (size_t ei = 0; ei < edges_.size(); ++ei) {
        uint64_t v = 0;
        for (auto& f : flows) v += f[ei];
        Edge& e = edges_[ei];
        double ratio = double(v) / e.capPerDay;
        double bpr = e.freeMin * (1.0 + 0.15 * ratio * ratio * ratio * ratio);
        bpr = std::min(bpr, double(e.freeMin) * 8.0);
        e.costMin = float(0.5 * e.costMin + 0.5 * bpr);
        sumCost += double(v) * e.costMin;
        sumFree += double(v) * e.freeMin;
        maxRatio_ = std::max(maxRatio_, ratio);
    }
    congestion_ = sumFree > 0 ? sumCost / sumFree : 1.0;
}

size_t Traffic::bytes() const {
    return first_.capacity() * sizeof(uint32_t) + edges_.capacity() * sizeof(Edge) +
           cache_.capacity() * sizeof(uint16_t);
}

}  // namespace sim
