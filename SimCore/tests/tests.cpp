// Minimal test runner (no framework dependency). Exit code 0 = all passed.
#include <cstdio>
#include <string>

#include "../bench/standin_modules.h"
#include "simcore/simcore.h"

static int failures = 0;
#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) { std::printf("  FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
    } while (0)

static sim::Simulation make(uint32_t n, uint64_t seed, unsigned threads, bool modules) {
    sim::Config cfg;
    cfg.citizens = n;
    cfg.seed = seed;
    cfg.threads = threads;
    sim::Simulation s(cfg);
    if (modules) {
        s.addSystem(std::make_unique<standin::Education>());
        s.addSystem(std::make_unique<standin::Wealth>());
    }
    s.generate();
    return s;
}

static void runDays(sim::Simulation& s, int days) {
    for (int i = 0; i < days * 24; ++i) s.stepHour();
}

static void testInvariants() {
    std::puts("invariants hold after generation and while simulating");
    auto s = make(20000, 1, 2, true);
    std::string why;
    CHECK(s.checkInvariants(&why), why.c_str());
    for (int d = 0; d < 5; ++d) {
        runDays(s, 1);
        CHECK(s.checkInvariants(&why), why.c_str());
    }
    auto snap = s.snapshot();
    CHECK(snap.employed > snap.workingAge * 0.8, "most working-age citizens should be employed");
}

static void testDeterminism() {
    std::puts("same seed -> same state, regardless of thread count");
    auto a = make(20000, 7, 1, true);
    auto b = make(20000, 7, 2, true);
    CHECK(a.stateHash() == b.stateHash(), "hash differs right after generation");
    runDays(a, 3);
    runDays(b, 3);
    CHECK(a.stateHash() == b.stateHash(), "hash differs after 3 days");
    auto c = make(20000, 8, 2, true);
    runDays(c, 3);
    CHECK(a.stateHash() != c.stateHash(), "different seeds should give different cities");
}

static void testCoreOnly() {
    std::puts("core runs with zero modules (no education column)");
    auto s = make(20000, 3, 2, false);
    CHECK(s.columns().find("education") < 0, "no module should mean no education column");
    runDays(s, 2);
    std::string why;
    CHECK(s.checkInvariants(&why), why.c_str());
}

static void testSchedule() {
    std::puts("positions follow the schedule (home -> commute -> work -> commute -> home)");
    auto s = make(20000, 4, 2, true);
    const auto& cit = s.citizens();
    const auto& b = s.buildings();
    int checked = 0;
    for (uint32_t c = 0; c < cit.size() && checked < 500; ++c) {
        if (cit.job[c] == sim::kNone || cit.commute[c] < 2) continue;
        ++checked;
        uint16_t d = cit.depart[c];
        auto p0 = s.positionAt(c, d);
        CHECK(p0.phase == 1 && p0.x == b.x[cit.home[c]] && p0.y == b.y[cit.home[c]], "leaves from home");
        auto p1 = s.positionAt(c, uint16_t((d + cit.commute[c] + 1) % 1440));
        CHECK(p1.phase == 2 && p1.x == b.x[cit.job[c]], "arrives at work");
        auto p2 = s.positionAt(c, uint16_t((d + 2 * cit.commute[c] + cit.workLen[c] + 1) % 1440));
        CHECK(p2.phase == 0 && p2.x == b.x[cit.home[c]], "back home");
    }
    CHECK(checked > 100, "enough employed citizens to check");
}

static void testQuery() {
    std::puts("near-camera query finds everyone with a huge radius");
    auto s = make(20000, 5, 2, true);
    CHECK(s.queryNear(0, 0, 1e7f, 8 * 60, nullptr) == s.citizens().size(), "everyone within huge radius");
    std::vector<uint32_t> ids;
    size_t n = s.queryNear(s.mapSizeM() / 2, s.mapSizeM() / 2, 500, 12 * 60, &ids);
    CHECK(n == ids.size(), "count matches returned ids");
}

static void testLifeCycle() {
    std::puts("deaths reuse slots with a new generation (persistent identities)");
    auto s = make(20000, 6, 2, true);
    runDays(s, 30);
    uint32_t reused = 0;
    for (auto g : s.citizens().generation) reused += g > 0;
    CHECK(reused > 0, "someone should have died and been replaced in a month");
    std::string why;
    CHECK(s.checkInvariants(&why), why.c_str());
}

int main() {
    testInvariants();
    testDeterminism();
    testCoreOnly();
    testSchedule();
    testQuery();
    testLifeCycle();
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
