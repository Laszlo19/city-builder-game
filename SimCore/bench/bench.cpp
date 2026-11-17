// SimCore benchmark: N real citizens, simulated for D days.
//   simcore_bench [--citizens N] [--days D] [--threads T] [--seed S] [--core-only]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "simcore/simcore.h"
#include "standin_modules.h"

using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}
static double mb(size_t bytes) { return bytes / (1024.0 * 1024.0); }

int main(int argc, char** argv) {
    sim::Config cfg;
    int days = 7;
    bool modules = true;
    for (int i = 1; i < argc; ++i) {
        auto arg = [&](const char* name) { return std::strcmp(argv[i], name) == 0 && i + 1 < argc; };
        if (arg("--citizens")) cfg.citizens = uint32_t(std::strtoul(argv[++i], nullptr, 10));
        else if (arg("--days")) days = std::atoi(argv[++i]);
        else if (arg("--threads")) cfg.threads = unsigned(std::atoi(argv[++i]));
        else if (arg("--seed")) cfg.seed = std::strtoull(argv[++i], nullptr, 10);
        else if (std::strcmp(argv[i], "--core-only") == 0) modules = false;
        else { std::printf("unknown argument: %s\n", argv[i]); return 2; }
    }

    sim::Simulation s(cfg);
    if (modules) {
        s.addSystem(std::make_unique<standin::Education>());
        s.addSystem(std::make_unique<standin::Wealth>());
    }
    std::printf("SimCore benchmark: %u citizens, %d days, %u threads, seed %llu%s\n\n", cfg.citizens, days,
                s.threads(), (unsigned long long)cfg.seed, modules ? "" : ", core only");

    auto t0 = Clock::now();
    s.generate();
    auto t1 = Clock::now();

    const auto& cit = s.citizens();
    size_t citB = cit.bytes(), colB = s.columns().bytes(), bldB = s.buildings().bytes(), trB = s.traffic().bytes();
    std::printf("Generation (city, homes, jobs, traffic settling): %.0f ms\n", ms(t0, t1));
    std::printf("Buildings: %zu   Zones: %d\n", s.buildings().size(), s.traffic().zones());
    std::printf("Memory: citizens %.1f MB (%.1f B/citizen core + %.1f B module columns), buildings %.1f MB, "
                "traffic+route cache %.1f MB, total %.1f MB\n\n",
                mb(citB + colB), double(citB) / cit.size(), double(colB) / cit.size(), mb(bldB), mb(trB),
                mb(citB + colB + bldB + trB));

    auto print = [&](const char* label) {
        auto sn = s.snapshot();
        std::printf("%s employed %.1f%% of working age, avg commute %.1f min, trips slowed x%.2f (busiest road %.0f%% of capacity), "
                    "free homes %u, free jobs %u\n",
                    label, 100.0 * sn.employed / std::max(1u, sn.workingAge), sn.avgCommuteMin,
                    s.traffic().congestionIndex(), 100.0 * s.traffic().busiestRoadLoad(), sn.homesFree, sn.jobsFree);
    };
    print("Start:");

    std::vector<double> hourMs;
    std::vector<double> trafficMs;
    double worstHour = 0;
    for (int d = 0; d < days; ++d) {
        for (int h = 0; h < 24; ++h) {
            auto a = Clock::now();
            s.stepHour();
            double t = ms(a, Clock::now());
            if (h == 3) { trafficMs.push_back(t); continue; }  // reported separately
            hourMs.push_back(t);
            worstHour = std::max(worstHour, t);
        }
        const auto& ld = s.lastDay();
        char label[32];
        std::snprintf(label, sizeof label, "Day %d:", d + 1);
        std::printf("%-7s deaths/births %u, hired %u, job changes %u, moves %u, retired %u, failed searches %u\n",
                    label, ld.deaths, ld.hired, ld.jobChanges, ld.moves, ld.retired, ld.failedJobSearch);
    }
    print("End:  ");

    std::sort(hourMs.begin(), hourMs.end());
    double avg = 0;
    for (double v : hourMs) avg += v;
    avg /= std::max<size_t>(1, hourMs.size());
    double trafficAvg = 0;
    for (double v : trafficMs) trafficAvg += v;
    trafficAvg /= std::max<size_t>(1, trafficMs.size());

    // "Who needs a full agent?" query around the city centre at 08:30 (rush hour).
    std::vector<uint32_t> ids;
    auto q0 = Clock::now();
    size_t near = s.queryNear(s.mapSizeM() / 2, s.mapSizeM() / 2, 300.f, 8 * 60 + 30, &ids);
    double qms = ms(q0, Clock::now());

    std::printf("\nRESULTS\n");
    std::printf("  simulated hour (decisions for 1/24 of citizens): avg %.2f ms, median %.2f ms, worst %.2f ms\n",
                avg, hourMs[hourMs.size() / 2], worstHour);
    std::printf("  nightly traffic update (all trips -> congestion -> new routes): avg %.0f ms\n", trafficAvg);
    std::printf("  near-camera query (300 m radius, 08:30): %.2f ms, %zu citizens to spawn as agents\n", qms, near);
    std::printf("  state hash: %016llx\n", (unsigned long long)s.stateHash());
    double perSec = (avg * 23 + trafficAvg) / 24.0;  // ms of CPU per simulated hour, traffic included
    std::printf("\nAt 1 simulated hour per real second (fast speed), the simulation needs ~%.1f ms of CPU per real\n"
                "second (%.1f%% of the available time). At 1 simulated hour per 10 s (normal), ten times less.\n",
                perSec, perSec / 10.0);
    return 0;
}
