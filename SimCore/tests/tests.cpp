// Minimal test runner (no framework dependency). Exit code 0 = all passed.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "../bench/standin_modules.h"
#include "simcore/modules.h"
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

// --------------------------------------------------------------------------------------------
// Module loader tests (in-memory modules, so they are hermetic and fast)
// --------------------------------------------------------------------------------------------
using Files = std::map<std::string, std::string>;
using ModPtr = std::shared_ptr<sim::ModuleSource>;

static ModPtr mem(const std::string& label, Files f) {
    return std::make_shared<sim::MemorySource>(label, std::move(f));
}

// Core with the five base behaviors and the required placeholder building.
static ModPtr coreModule() {
    return mem("Core", {
        {"manifest.json",
         R"({"formatVersion":1,"id":"Core","name":"Core.Name","version":"0.1.0","provides":{"behaviors":{)"
         R"("Coverage":"c","Workplace":"w","Housing":"h","Consumes":"r","Produces":"r"}}})"},
        {"buildings/placeholder.json", R"({"id":"Core.Placeholder.Building"})"},
        {"localization/en.json", R"({"Translations":{}})"},
    });
}

static bool anyText(const std::vector<std::string>& lines, const std::string& sub) {
    for (const auto& l : lines)
        if (l.find(sub) != std::string::npos) return true;
    return false;
}

static bool hasBuilding(const sim::LoadedWorld& w, const std::string& id, bool placeholder) {
    for (const auto& b : w.buildings)
        if (b.id == id && b.placeholder == placeholder) return true;
    return false;
}

static void testModLoadOrder() {
    std::puts("modules load in dependency order and removals cascade");
    Files crime = {{"manifest.json",
                    R"({"formatVersion":1,"id":"Crime","version":"0.1.0","dependencies":{"Core":">=0.1.0"},)"
                    R"("provides":{"coverageTypes":["safety"]}})"}};
    Files police = {{"manifest.json",
                     R"({"formatVersion":1,"id":"Police","version":"0.1.0",)"
                     R"("dependencies":{"Core":">=0.1.0","Crime":">=0.1.0"}})"}};

    auto all = [&] { return std::vector<ModPtr>{coreModule(), mem("Crime", crime), mem("Police", police)}; };

    auto w = sim::loadModules(all());
    CHECK(w.report.ok(), "clean set should have no errors");
    CHECK(w.order.size() == 3, "all three modules load");
    CHECK(w.order.size() == 3 && w.order[0].id() == "Core", "Core loads first");
    CHECK(w.order.size() == 3 && w.order[1].id() == "Crime" && w.order[2].id() == "Police",
          "Crime before Police (its dependent)");

    // Remove Crime -> Police cascades off.
    auto w2 = sim::loadModules(all(), {"Crime"});
    CHECK(w2.order.size() == 1 && w2.order[0].id() == "Core", "only Core remains after disabling Crime");
    CHECK(anyText(w2.notLoaded, "Police") && anyText(w2.notLoaded, "Crime"), "both marked not loaded");
    CHECK(anyText(w2.report.warnings, "Police"), "a warning explains Police went with Crime");
}

static void testModCoreMissing() {
    std::puts("without Core, nothing loads");
    Files crime = {{"manifest.json",
                    R"({"formatVersion":1,"id":"Crime","version":"0.1.0","dependencies":{"Core":">=0.1.0"}})"}};
    auto w = sim::loadModules({mem("Crime", crime)});
    CHECK(!w.report.ok(), "missing Core is an error");
    CHECK(w.order.empty(), "nothing loads without Core");
    CHECK(anyText(w.report.errors, "Core"), "the error names Core");
}

static void testModDuplicateProvider() {
    std::puts("two modules providing the same resource is an error");
    auto mk = [](const char* id) {
        return mem(id, {{"manifest.json", std::string(R"({"formatVersion":1,"id":")") + id +
                                              R"(","version":"0.1.0","dependencies":{"Core":">=0.1.0"},)" +
                                              R"("provides":{"resources":["power"]}})"}});
    };
    auto w = sim::loadModules({coreModule(), mk("Alpha"), mk("Beta")});
    CHECK(!w.report.ok(), "duplicate resource provider should error");
    CHECK(anyText(w.report.errors, "power"), "the error names the resource");
}

static void testModRequiresSkip() {
    std::puts("content needing a missing module is skipped and kept as a placeholder");
    Files m = {
        {"manifest.json",
         R"({"formatVersion":1,"id":"M","version":"0.1.0","dependencies":{"Core":">=0.1.0"},)"
         R"("optionalDependencies":{"Extra":">=0.1.0"}})"},
        {"buildings/thing.json", R"({"id":"M.Thing","requires":["Extra"]})"},
    };
    auto w = sim::loadModules({coreModule(), mem("M", m)});
    CHECK(w.report.ok(), "a cleanly skipped building is a note, not an error");
    CHECK(hasBuilding(w, "M.Thing", true), "M.Thing is kept as a placeholder");
    CHECK(w.registry.buildingIds.count("M.Thing") == 0, "a placeholder does not claim the id as loaded");
    CHECK(anyText(w.report.notes, "M.Thing"), "a note explains the skip");
}

static void testModRequiresUndeclared() {
    std::puts("requiring a module the manifest never declares is an error");
    Files m = {
        {"manifest.json", R"({"formatVersion":1,"id":"M","version":"0.1.0","dependencies":{"Core":">=0.1.0"}})"},
        {"buildings/thing.json", R"({"id":"M.Thing","requires":["Extra"]})"},
    };
    auto w = sim::loadModules({coreModule(), mem("M", m)});
    CHECK(!w.report.ok(), "undeclared requires should error");
    CHECK(anyText(w.report.errors, "dependencies"), "the error points at the manifest declaration");
}

static void testModNamespaceAndDup() {
    std::puts("building ids must be namespaced and unique");
    Files m = {
        {"manifest.json", R"({"formatVersion":1,"id":"M","version":"0.1.0","dependencies":{"Core":">=0.1.0"}})"},
        {"buildings/bad.json", R"({"id":"X.Wrong"})"},
        {"buildings/one.json", R"({"id":"M.Dup"})"},
        {"buildings/two.json", R"({"id":"M.Dup"})"},
    };
    auto w = sim::loadModules({coreModule(), mem("M", m)});
    CHECK(anyText(w.report.errors, "must start with 'M.'"), "namespace violation is caught");
    CHECK(anyText(w.report.errors, "already used"), "duplicate id is caught");
}

static void testModSegments() {
    std::puts("segment network-kind rules and lane forms are enforced");
    Files net = {{"manifest.json",
                  R"({"formatVersion":1,"id":"Net","version":"0.1.0","dependencies":{"Core":">=0.1.0"},)"
                  R"("provides":{"resources":["power"],"networkTypes":[)"
                  R"({"id":"road","kind":"transport"},{"id":"wire","kind":"distribution","resource":"power"}]}})"},
                 // transport network but a distribution block
                 {"segments/bad.json", R"({"id":"Net.Bad","network":"road","distribution":{"capacity":1}})"},
                 // both lane forms at once
                 {"segments/both.json",
                  R"({"id":"Net.Both","network":"road","transport":{"lanes":2,"laneLayout":)"
                  R"([{"type":"vehicle","position":0}]}})"},
                 // layout with no travel lane
                 {"segments/notravel.json",
                  R"({"id":"Net.NoTravel","network":"road","transport":{"laneLayout":)"
                  R"([{"type":"pedestrian","position":0}]}})"}};
    auto w = sim::loadModules({coreModule(), mem("Net", net)});
    CHECK(anyText(w.report.errors, "needs a 'transport' block"), "wrong block kind is caught");
    CHECK(anyText(w.report.errors, "remove the 'distribution' block"), "stray block is caught");
    CHECK(anyText(w.report.errors, "both 'lanes' and 'laneLayout'"), "both lane forms is caught");
    CHECK(anyText(w.report.warnings, "no travel lane"), "a layout nothing can drive on warns");
}

static void testModGracefulDegradation() {
    std::puts("unknown resources/coverage degrade to notes/warnings, the building still loads");
    Files m = {
        {"manifest.json", R"({"formatVersion":1,"id":"M","version":"0.1.0","dependencies":{"Core":">=0.1.0"}})"},
        {"buildings/plant.json",
         R"({"id":"M.Plant","behaviors":{"Consumes":{"water":5},"Coverage":{"provides":"safety"}}})"},
    };
    auto w = sim::loadModules({coreModule(), mem("M", m)});
    CHECK(w.report.ok(), "degradation produces no errors");
    CHECK(w.registry.buildingIds.count("M.Plant") == 1, "the building still loads");
    CHECK(anyText(w.report.notes, "water"), "the unknown resource is noted as ignored");
    CHECK(anyText(w.report.warnings, "safety"), "the unprovided coverage type warns");
}

static void testModCoreOnly() {
    std::puts("core-only boot test disables every other module");
    Files crime = {{"manifest.json",
                    R"({"formatVersion":1,"id":"Crime","version":"0.1.0","dependencies":{"Core":">=0.1.0"}})"}};
    auto w = sim::loadModules({coreModule(), mem("Crime", crime)}, {}, /*coreOnly=*/true);
    CHECK(w.order.size() == 1 && w.order[0].id() == "Core", "only Core loads in core-only mode");
}

static void testModRealDir() {
    std::puts("the real Modules/ folder loads the way the validator expects");
    namespace fs = std::filesystem;
    const char* candidates[] = {"Modules", "../Modules", "../../Modules", "../../../Modules"};
    std::string dir;
    for (const char* c : candidates) {
        if (fs::is_directory(fs::path(c) / "Core")) { dir = c; break; }
    }
    if (dir.empty()) {
        std::puts("  (skipped: Modules/ not found from the test's working directory)");
        return;
    }
    auto w = sim::loadModulesFromDir(dir);
    for (const auto& e : w.report.errors) std::printf("  %s\n", e.c_str());
    CHECK(w.report.errors.empty(), "the shipped modules load without errors");
    CHECK(!w.order.empty() && w.order[0].id() == "Core", "Core loads first");
    CHECK(!w.buildings.empty(), "buildings are loaded");
    CHECK(!w.segments.empty(), "segments are loaded");
    std::printf("  load order: %s\n", w.loadOrderString().c_str());
    std::printf("  %zu buildings, %zu segments loaded\n", w.registry.buildingIds.size(),
                w.registry.segmentIds.size());
}

// A Simulation with the stand-in systems attached but NOT generated: ready to load into.
static sim::Simulation makeForLoad(bool modules) {
    sim::Config cfg;
    cfg.citizens = 1;
    cfg.threads = 2;
    sim::Simulation s(cfg);
    if (modules) {
        s.addSystem(std::make_unique<standin::Education>());
        s.addSystem(std::make_unique<standin::Wealth>());
    }
    return s;
}

static void testSaveLoadRoundTrip() {
    std::puts("save -> load reproduces the exact state (hash, invariants, snapshot)");
    auto a = make(20000, 11, 2, true);
    runDays(a, 3);
    std::stringstream buf(std::ios::in | std::ios::out | std::ios::binary);
    CHECK(a.save(buf), "save succeeds");

    auto b = makeForLoad(true);
    CHECK(b.load(buf), "load succeeds");
    CHECK(b.stateHash() == a.stateHash(), "loaded state hash matches the saved one");
    std::string why;
    CHECK(b.checkInvariants(&why), why.c_str());
    auto sa = a.snapshot(), sb = b.snapshot();
    CHECK(sa.population == sb.population && sa.employed == sb.employed && sa.homesFree == sb.homesFree,
          "snapshot (incl. rebuilt free-slot counters) matches");
}

static void testSaveLoadContinuation() {
    std::puts("a loaded sim keeps simulating identically (traffic state survived too)");
    auto a = make(20000, 12, 2, true);
    runDays(a, 4);
    std::stringstream buf(std::ios::in | std::ios::out | std::ios::binary);
    a.save(buf);
    auto b = makeForLoad(true);
    b.load(buf);
    // Step both forward: identical only if every input to decisions was restored, traffic included.
    runDays(a, 3);
    runDays(b, 3);
    CHECK(a.stateHash() == b.stateHash(), "diverges after loading if any state was missed");
}

static void testSaveLoadCoreOnly() {
    std::puts("save/load works with zero modules");
    auto a = make(20000, 13, 2, false);
    runDays(a, 2);
    std::stringstream buf(std::ios::in | std::ios::out | std::ios::binary);
    a.save(buf);
    auto b = makeForLoad(false);
    CHECK(b.load(buf), "core-only load succeeds");
    CHECK(b.columns().find("education") < 0, "no module means no columns restored");
    CHECK(b.stateHash() == a.stateHash(), "core-only hash matches");
}

static void testSaveLoadToFile() {
    std::puts("save/load through a file round-trips");
    namespace fs = std::filesystem;
    fs::path path = fs::temp_directory_path() / "simcore_savetest.bin";
    auto a = make(15000, 14, 2, true);
    runDays(a, 2);
    CHECK(a.saveToFile(path.string()), "write file");
    auto b = makeForLoad(true);
    CHECK(b.loadFromFile(path.string()), "read file");
    CHECK(b.stateHash() == a.stateHash(), "file round-trip hash matches");
    std::error_code ec;
    fs::remove(path, ec);
}

static void testSaveLoadRejectsGarbage() {
    std::puts("loading a bad stream fails cleanly instead of corrupting a sim");
    auto b = makeForLoad(true);
    std::stringstream empty(std::ios::in | std::ios::out | std::ios::binary);
    CHECK(!b.load(empty), "empty stream rejected");
    std::stringstream junk("not a simcore save file", std::ios::in | std::ios::out | std::ios::binary);
    CHECK(!b.load(junk), "wrong magic rejected");
}

static void sortedIds(std::vector<uint32_t>& v) { std::sort(v.begin(), v.end()); }

static void testNearIndex() {
    std::puts("spatial index returns exactly what the full-scan near query does");
    auto s = make(40000, 21, 2, true);
    runDays(s, 2);
    const uint16_t minute = 8 * 60 + 30;
    sim::NearIndex idx;
    idx.build(s, minute, 256.f);

    const float m = s.mapSizeM();
    struct Q { float x, y, r; };
    Q points[] = {{m / 2, m / 2, 300.f},   {m / 4, m / 3, 600.f}, {m * 0.7f, m * 0.25f, 150.f},
                  {0.f, 0.f, 400.f},        {m, m, 1000.f},        {m / 2, m / 2, 50.f}};
    for (auto q : points) {
        std::vector<uint32_t> a, b;
        size_t na = s.queryNear(q.x, q.y, q.r, minute, &a);
        size_t nb = idx.query(s, q.x, q.y, q.r, &b);
        CHECK(na == nb && a.size() == b.size(), "index and full scan agree on count");
        sortedIds(a);
        sortedIds(b);
        CHECK(a == b, "index and full scan return the exact same citizens");
    }
    // Huge radius: everyone.
    CHECK(idx.query(s, 0, 0, 1e7f, nullptr) == s.citizens().size(), "huge radius finds everyone");
}

int main() {
    testInvariants();
    testDeterminism();
    testCoreOnly();
    testSchedule();
    testQuery();
    testNearIndex();
    testLifeCycle();
    testSaveLoadRoundTrip();
    testSaveLoadContinuation();
    testSaveLoadCoreOnly();
    testSaveLoadToFile();
    testSaveLoadRejectsGarbage();
    testModLoadOrder();
    testModCoreMissing();
    testModDuplicateProvider();
    testModRequiresSkip();
    testModRequiresUndeclared();
    testModNamespaceAndDup();
    testModSegments();
    testModGracefulDegradation();
    testModCoreOnly();
    testModRealDir();
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
