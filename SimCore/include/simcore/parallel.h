#pragma once
#include <algorithm>
#include <cstddef>
#include <thread>
#include <vector>

namespace sim {

inline unsigned resolveThreads(unsigned requested) {
    if (requested) return requested;
    unsigned hw = std::thread::hardware_concurrency();
    return hw ? hw : 1;
}

// Splits [0,n) into `threads` contiguous chunks; f(begin, end, threadIndex).
// Chunk boundaries depend only on n and threads, so per-thread results can be merged in order.
template <class F>
void parallelFor(size_t n, unsigned threads, F&& f) {
    threads = std::max(1u, std::min<unsigned>(threads, unsigned(std::max<size_t>(n, 1))));
    if (threads == 1) { f(size_t(0), n, 0u); return; }
    std::vector<std::thread> pool;
    pool.reserve(threads);
    for (unsigned t = 0; t < threads; ++t) {
        size_t b = n * t / threads, e = n * (t + 1) / threads;
        pool.emplace_back([&f, b, e, t] { f(b, e, t); });
    }
    for (auto& th : pool) th.join();
}

}  // namespace sim
