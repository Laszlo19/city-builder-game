#include "simcore/modules.h"

#include <array>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace sim {

// --------------------------------------------------------------------------------------------
// Small helpers
// --------------------------------------------------------------------------------------------
namespace {

std::vector<int> versionTuple(const std::string& v) {
    std::vector<int> out;
    std::stringstream ss(v);
    std::string part;
    while (std::getline(ss, part, '.')) {
        try {
            out.push_back(std::stoi(part));
        } catch (...) {
            out.push_back(0);
        }
    }
    return out;
}

// a < b?
bool versionLess(const std::string& a, const std::string& b) {
    auto ta = versionTuple(a), tb = versionTuple(b);
    size_t n = std::max(ta.size(), tb.size());
    ta.resize(n, 0);
    tb.resize(n, 0);
    return ta < tb;
}

std::string stripGe(const std::string& req) {
    return req.rfind(">=", 0) == 0 ? req.substr(2) : req;
}

bool startsWith(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

// Levenshtein, for "did you mean" suggestions (parity with the validator's UX).
int editDistance(const std::string& a, const std::string& b) {
    std::vector<int> prev(b.size() + 1), cur(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) prev[j] = int(j);
    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = int(i);
        for (size_t j = 1; j <= b.size(); ++j) {
            int cost = a[i - 1] == b[j - 1] ? 0 : 1;
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost});
        }
        std::swap(prev, cur);
    }
    return prev[b.size()];
}

// Closest known key (by normalized edit distance) in an associative container, for
// "did you mean 'X'?" hints matching the validator's UX.
template <typename Map>
std::string didYouMean(const std::string& word, const Map& options) {
    std::string best;
    double bestScore = 0.0;
    for (const auto& entry : options) {
        const std::string& o = entry.first;
        int d = editDistance(word, o);
        int maxLen = int(std::max(word.size(), o.size()));
        double ratio = maxLen == 0 ? 1.0 : 1.0 - double(d) / maxLen;
        if (ratio > bestScore) {
            bestScore = ratio;
            best = o;
        }
    }
    return bestScore >= 0.6 ? " Did you mean '" + best + "'?" : "";
}

}  // namespace

// --------------------------------------------------------------------------------------------
// Sources
// --------------------------------------------------------------------------------------------
FolderSource::FolderSource(std::string path, std::string label)
    : path_(std::move(path)), label_(std::move(label)) {}

bool FolderSource::exists(const std::string& rel) const {
    std::error_code ec;
    return fs::is_regular_file(fs::path(path_) / rel, ec);
}

bool FolderSource::readText(const std::string& rel, std::string& out) const {
    std::ifstream f(fs::path(path_) / rel, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

std::vector<std::string> FolderSource::listDir(const std::string& rel) const {
    std::vector<std::string> out;
    std::error_code ec;
    fs::path dir = fs::path(path_) / rel;
    if (!fs::is_directory(dir, ec)) return out;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file())
            out.push_back(rel + "/" + entry.path().filename().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool MemorySource::readText(const std::string& rel, std::string& out) const {
    auto it = files_.find(rel);
    if (it == files_.end()) return false;
    out = it->second;
    return true;
}

std::vector<std::string> MemorySource::listDir(const std::string& rel) const {
    std::vector<std::string> out;
    std::string prefix = rel + "/";
    for (const auto& [name, _] : files_) {
        if (startsWith(name, prefix) && name.find('/', prefix.size()) == std::string::npos)
            out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
}

// --------------------------------------------------------------------------------------------
// Registry / result
// --------------------------------------------------------------------------------------------
const ColumnSpec* Registry::findColumn(const std::string& name) const {
    for (const auto& c : columns)
        if (c.name == name) return &c;
    return nullptr;
}

std::string LoadedWorld::loadOrderString() const {
    std::string s;
    for (size_t i = 0; i < order.size(); ++i) {
        if (i) s += " -> ";
        s += order[i].id() + " " + order[i].manifest.version;
    }
    return s.empty() ? "(nothing)" : s;
}

// --------------------------------------------------------------------------------------------
// Manifest parsing
// --------------------------------------------------------------------------------------------
namespace {

bool parseManifest(ModuleSource& src, Manifest& out, ModuleReport& report) {
    std::string text;
    if (!src.readText("manifest.json", text)) {
        report.error(src.label(), "no manifest.json");
        return false;
    }
    std::string err;
    json::Value man = json::parse(text, err);
    std::string where = src.label() + "/manifest.json";
    if (!err.empty()) {
        report.error(where, "invalid JSON at " + err);
        return false;
    }
    out.id = man["id"].str();
    out.version = man["version"].str();
    if (out.id.empty() || out.version.empty()) {
        report.error(where, "manifest needs a string 'id' and 'version'");
        return false;
    }
    out.nameKey = man["name"].str();
    out.descriptionKey = man["description"].str();
    for (const auto& [dep, req] : man["dependencies"].members())
        out.dependencies[dep] = req.str();
    for (const auto& [dep, req] : man["optionalDependencies"].members())
        out.optionalDependencies[dep] = req.str();

    const json::Value& provides = man["provides"];
    for (const auto& [name, schema] : provides["behaviors"].members())
        out.behaviors[name] = schema.str();
    for (const auto& c : provides["coverageTypes"].elements())
        out.coverageTypes.push_back(c.str());
    for (const auto& r : provides["resources"].elements())
        out.resources.push_back(r.str());
    for (const auto& net : provides["networkTypes"].elements()) {
        NetworkType n;
        n.id = net["id"].str();
        n.kind = net["kind"].str();
        n.resource = net["resource"].str();
        out.networks.push_back(std::move(n));
    }
    for (const auto& [col, spec] : provides["citizenColumns"].members()) {
        ColumnSpec cs;
        cs.name = col;
        cs.type = spec["type"].str();
        for (const auto& v : spec["values"].elements()) cs.values.push_back(v.str());
        if (spec.has("default")) {
            cs.hasDefault = true;
            cs.defaultValue = spec["default"];
        }
        cs.module = out.id;
        out.columns.push_back(std::move(cs));
    }
    for (const auto& s : man["logic"]["scripts"].elements())
        out.scripts.push_back(s.str());
    out.raw = man;
    return true;
}

}  // namespace

// --------------------------------------------------------------------------------------------
// Resolve: cascade-disable, Core required, topological load order
// --------------------------------------------------------------------------------------------
namespace {

std::vector<Module*> resolve(std::map<std::string, Module>& mods,
                             const std::set<std::string>& disabled, ModuleReport& report) {
    for (const auto& name : disabled) {
        auto it = mods.find(name);
        if (it != mods.end()) {
            it->second.enabled = false;
            it->second.whyDisabled = "disabled on command line";
        }
    }

    // Repeat until nothing changes, so removals cascade (no Crime -> no Police).
    bool changed = true;
    while (changed) {
        changed = false;
        for (auto& [id, m] : mods) {
            if (!m.enabled) continue;
            for (const auto& [dep, req] : m.manifest.dependencies) {
                std::string need = stripGe(req);
                auto it = mods.find(dep);
                std::string problem;
                if (it == mods.end())
                    problem = "requires '" + dep + "', which is not installed";
                else if (!it->second.enabled)
                    problem = "requires '" + dep + "', which is disabled (" + it->second.whyDisabled + ")";
                else if (versionLess(it->second.manifest.version, need))
                    problem = "requires '" + dep + "' " + req + ", but " + it->second.manifest.version +
                              " is installed";
                if (!problem.empty()) {
                    m.enabled = false;
                    m.whyDisabled = problem;
                    changed = true;
                    break;
                }
            }
        }
    }

    auto core = mods.find("Core");
    if (core == mods.end() || !core->second.enabled) {
        report.error("Core", "the Core module is missing or disabled; nothing can load");
        return {};
    }

    for (auto& [id, m] : mods)
        if (!m.enabled && m.whyDisabled != "disabled on command line")
            report.warn(m.source->label(), "module disabled: " + m.whyDisabled);

    // Topological order: dependencies (required + optional, if enabled) first. Core first.
    std::vector<Module*> order;
    std::map<std::string, int> state;  // 1 visiting, 2 done

    std::function<void(const std::string&, std::vector<std::string>)> visit =
        [&](const std::string& mid, std::vector<std::string> chain) {
            if (state[mid] == 2) return;
            if (state[mid] == 1) {
                chain.push_back(mid);
                std::string cyc;
                for (size_t i = 0; i < chain.size(); ++i) {
                    if (i) cyc += " -> ";
                    cyc += chain[i];
                }
                report.error(mid, "dependency cycle: " + cyc);
                return;
            }
            state[mid] = 1;
            Manifest& man = mods[mid].manifest;
            std::vector<std::string> deps;
            for (const auto& [d, _] : man.dependencies) deps.push_back(d);
            for (const auto& [d, _] : man.optionalDependencies) deps.push_back(d);
            for (const auto& d : deps) {
                auto it = mods.find(d);
                if (it != mods.end() && it->second.enabled) {
                    auto next = chain;
                    next.push_back(mid);
                    visit(d, next);
                }
            }
            state[mid] = 2;
            order.push_back(&mods[mid]);
        };

    // Core first, then the rest by id (deterministic).
    std::vector<std::string> ids;
    for (auto& [id, m] : mods)
        if (m.enabled) ids.push_back(id);
    std::sort(ids.begin(), ids.end(), [](const std::string& a, const std::string& b) {
        if ((a != "Core") != (b != "Core")) return a == "Core";
        return a < b;
    });
    for (const auto& id : ids) visit(id, {});
    return order;
}

// --------------------------------------------------------------------------------------------
// Register what modules provide
// --------------------------------------------------------------------------------------------
void registerProvides(const std::vector<Module*>& order, Registry& reg, ModuleReport& report) {
    for (Module* m : order) {
        std::string where = m->source->label() + "/manifest.json";
        const Manifest& man = m->manifest;
        for (const auto& [name, _] : man.behaviors) {
            if (reg.behaviors.count(name))
                report.error(where, "behavior '" + name + "' is already provided by " + reg.behaviors[name]);
            else
                reg.behaviors[name] = m->id();
        }
        for (const auto& cov : man.coverageTypes) {
            if (reg.coverageTypes.count(cov))
                report.error(where, "coverageTypes '" + cov + "' already provided by " + reg.coverageTypes[cov]);
            reg.coverageTypes[cov] = m->id();
        }
        for (const auto& res : man.resources) {
            if (reg.resources.count(res))
                report.error(where, "resources '" + res + "' already provided by " + reg.resources[res]);
            reg.resources[res] = m->id();
        }
        for (const auto& net : man.networks) {
            if (reg.networks.count(net.id))
                report.error(where, "network type '" + net.id + "' already provided by " + reg.networkModule[net.id]);
            reg.networks[net.id] = net;
            reg.networkModule[net.id] = m->id();
        }
        for (const auto& col : man.columns) {
            if (reg.citizenColumns.count(col.name))
                report.error(where, "citizen column '" + col.name + "' already added by " + reg.citizenColumns[col.name]);
            reg.citizenColumns[col.name] = m->id();
            reg.columns.push_back(col);
            if (col.type == "enum" && col.hasDefault) {
                bool found = false;
                for (const auto& v : col.values)
                    if (v == col.defaultValue.str()) found = true;
                if (!found)
                    report.error(where, "citizen column '" + col.name + "': default is not one of its values");
            }
        }
        // Merge English localization.
        std::string text;
        if (m->source->readText("localization/en.json", text)) {
            std::string err;
            json::Value en = json::parse(text, err);
            if (err.empty()) {
                for (const auto& [key, val] : en["Translations"].members()) {
                    if (reg.english.count(key))
                        report.warn(m->source->label() + "/localization/en.json",
                                    "string key '" + key + "' overrides an earlier module");
                    reg.english[key] = val.str();
                }
            }
        } else {
            report.warn(m->source->label(), "no localization/en.json");
        }
    }
}

void checkKey(const std::string& key, const std::string& where, const Registry& reg, ModuleReport& report) {
    if (!key.empty() && !reg.english.count(key))
        report.error(where, "localization key '" + key + "' not found in any loaded en.json." +
                                didYouMean(key, reg.english));
}

}  // namespace

// --------------------------------------------------------------------------------------------
// Load buildings and segments (graceful degradation)
// --------------------------------------------------------------------------------------------
namespace {

std::set<std::string> loadedIds(const std::vector<Module*>& order) {
    std::set<std::string> s;
    for (Module* m : order) s.insert(m->id());
    return s;
}

// Collect requires[] of a content def as strings.
std::vector<std::string> requiresOf(const json::Value& def) {
    std::vector<std::string> out;
    for (const auto& r : def["requires"].elements()) out.push_back(r.str());
    return out;
}

// Returns true if fully loaded, false if skipped/placeholder (caller records it). `isSegment`
// toggles the few differences between a building and a segment check.
void loadContent(const std::vector<Module*>& order, Registry& reg, LoadedWorld& world,
                 bool isSegment) {
    ModuleReport& report = world.report;
    std::set<std::string> loaded = loadedIds(order);
    const char* dir = isSegment ? "segments" : "buildings";
    auto& out = isSegment ? world.segments : world.buildings;

    for (Module* m : order) {
        std::set<std::string> declared;
        for (const auto& [d, _] : m->manifest.dependencies) declared.insert(d);
        for (const auto& [d, _] : m->manifest.optionalDependencies) declared.insert(d);

        for (const auto& rel : m->source->listDir(dir)) {
            if (rel.size() < 5 || rel.substr(rel.size() - 5) != ".json") continue;
            std::string where = m->source->label() + "/" + rel;
            std::string text;
            if (!m->source->readText(rel, text)) continue;
            std::string err;
            json::Value def = json::parse(text, err);
            if (!err.empty()) {
                report.error(where, "invalid JSON at " + err);
                continue;
            }
            std::string id = def["id"].str();
            if (id.empty()) {
                report.error(where, "content needs a string 'id'");
                continue;
            }

            auto reqs = requiresOf(def);
            std::vector<std::string> undeclared, missing;
            for (const auto& r : reqs) {
                if (!declared.count(r)) undeclared.push_back(r);
                if (!loaded.count(r)) missing.push_back(r);
            }
            if (!undeclared.empty()) {
                std::string list;
                for (size_t i = 0; i < undeclared.size(); ++i) list += (i ? ", " : "") + undeclared[i];
                report.error(where, "requires [" + list +
                                        "] but the manifest doesn't list them in dependencies or "
                                        "optionalDependencies (needed for load order)");
                continue;
            }
            if (!missing.empty()) {
                std::string list;
                for (size_t i = 0; i < missing.size(); ++i) list += (i ? ", " : "") + missing[i];
                report.note(where, "'" + id + "' skipped: needs " + list + ", not loaded");
                ContentDef cd;
                cd.id = id;
                cd.module = m->id();
                cd.where = where;
                cd.placeholder = true;
                cd.data = def;
                out.push_back(std::move(cd));  // kept as a placeholder for saves
                continue;
            }

            // Placement sanity.
            const json::Value& pl = def["placement"];
            auto checkRange = [&](const char* lo, const char* hi) {
                if (pl.has(lo) && pl.has(hi) && pl[lo].number() > pl[hi].number())
                    report.error(where, std::string("placement: ") + lo + " is greater than " + hi);
            };
            if (!isSegment) checkRange("minSlope", "maxSlope");
            checkRange("minElevation", "maxElevation");

            // Namespacing + uniqueness.
            if (!startsWith(id, m->id() + "."))
                report.error(where, "id '" + id + "' must start with '" + m->id() + ".'");
            if (reg.buildingIds.count(id) || reg.segmentIds.count(id)) {
                std::string prev = reg.buildingIds.count(id) ? reg.buildingIds[id] : reg.segmentIds[id];
                report.error(where, "id '" + id + "' already used in " + prev);
            }
            if (isSegment)
                reg.segmentIds[id] = where;
            else
                reg.buildingIds[id] = where;

            // Tab.
            std::string tab = def["tab"].str();
            if (!tab.empty() && !reg.tabs.count(tab))
                report.error(where, "unknown tab '" + tab + "'." + didYouMean(tab, reg.tabs));

            checkKey(def["nameKey"].str(), where, reg, report);
            checkKey(def["descriptionKey"].str(), where, reg, report);

            if (isSegment) {
                std::string net = def["network"].str();
                auto it = reg.networks.find(net);
                if (it == reg.networks.end()) {
                    report.error(where, "unknown network '" + net + "'; no loaded module provides it." +
                                            didYouMean(net, reg.networks));
                } else {
                    const std::string& kind = it->second.kind;
                    std::string block = kind == "transport" ? "transport" : "distribution";
                    std::string other = kind == "transport" ? "distribution" : "transport";
                    if (!def.has(block))
                        report.error(where, "network '" + net + "' is a " + kind +
                                                " network, so this segment needs a '" + block + "' block");
                    if (def.has(other))
                        report.error(where, "network '" + net + "' is a " + kind +
                                                " network; remove the '" + other + "' block");
                    if (kind == "transport" && def.has("transport")) {
                        const json::Value& t = def["transport"];
                        bool hasCount = t.has("lanes"), hasLayout = t.has("laneLayout");
                        if (hasCount && hasLayout)
                            report.error(where, "transport has both 'lanes' and 'laneLayout'; use the "
                                                "aggregate count OR the per-lane layout, not both");
                        else if (!hasCount && !hasLayout)
                            report.error(where, "transport needs either 'lanes' (aggregate count) or "
                                                "'laneLayout' (per-lane layout)");
                        if (hasLayout) {
                            bool travel = false;
                            for (const auto& l : t["laneLayout"].elements()) {
                                std::string ty = l["type"].str();
                                if (ty == "vehicle" || ty == "track" || ty == "bicycle") travel = true;
                            }
                            if (!travel)
                                report.warn(where, "laneLayout has no travel lane (vehicle/track/bicycle); "
                                                   "nothing can path along this segment");
                        }
                    }
                }
            } else {
                // Behaviors + graceful degradation.
                for (const auto& [name, params] : def["behaviors"].members()) {
                    if (!reg.behaviors.count(name)) {
                        report.error(where, "unknown behavior '" + name + "'." + didYouMean(name, reg.behaviors));
                        continue;
                    }
                    if (name == "Coverage") {
                        std::string prov = params["provides"].str();
                        if (!prov.empty() && !reg.coverageTypes.count(prov))
                            report.warn(where, "coverage type '" + prov +
                                                   "' is not provided by any loaded module; this building will "
                                                   "provide nothing." + didYouMean(prov, reg.coverageTypes));
                    }
                    if (name == "Workplace") {
                        std::string edu = params["education"].str();
                        if (!edu.empty() && edu != "none" && !reg.citizenColumns.count("education"))
                            report.note(where, "education requirement ignored: no loaded module adds the "
                                               "'education' citizen column");
                    }
                    if (name == "Consumes" || name == "Produces") {
                        for (const auto& [res, _] : params.members())
                            if (!reg.resources.count(res))
                                report.note(where, name + " '" + res + "' ignored: no loaded module provides it");
                    }
                }
            }

            ContentDef cd;
            cd.id = id;
            cd.module = m->id();
            cd.where = where;
            cd.data = def;
            out.push_back(std::move(cd));
        }
    }
}

// Tabs and tools, registered before buildings/segments so content can refer to them.
void loadTabsAndTools(const std::vector<Module*>& order, Registry& reg, ModuleReport& report) {
    std::vector<std::array<std::string, 3>> pendingParents;  // where, tab id, parent
    for (Module* m : order) {
        std::string text;
        if (!m->source->readText("ui/tabs.json", text)) continue;
        std::string where = m->source->label() + "/ui/tabs.json";
        std::string err;
        json::Value data = json::parse(text, err);
        if (!err.empty()) {
            report.error(where, "invalid JSON at " + err);
            continue;
        }
        for (const auto& tab : data["tabs"].elements()) {
            std::string tid = tab["id"].str();
            if (!startsWith(tid, m->id() + "."))
                report.error(where, "tab id '" + tid + "' must start with '" + m->id() + ".'");
            if (reg.tabs.count(tid))
                report.error(where, "tab '" + tid + "' already defined by " + reg.tabs[tid]);
            reg.tabs[tid] = m->id();
            checkKey(tab["nameKey"].str(), where, reg, report);
            if (tab.has("parent"))
                pendingParents.push_back({where, tid, tab["parent"].str()});
        }
    }
    for (Module* m : order) {
        std::string where = m->source->label() + "/manifest.json";
        for (const auto& tool : m->manifest.raw["provides"]["tools"].elements()) {
            std::string tid = tool["id"].str();
            if (!startsWith(tid, m->id() + "."))
                report.error(where, "tool id '" + tid + "' must start with '" + m->id() + ".'");
            checkKey(tool["nameKey"].str(), where, reg, report);
            std::string tab = tool["tab"].str();
            if (!tab.empty() && !reg.tabs.count(tab))
                report.error(where, "tool '" + tid + "' uses unknown tab '" + tab + "'." +
                                        didYouMean(tab, reg.tabs));
        }
    }
    // Distribution networks must carry a known resource.
    for (const auto& [netId, net] : reg.networks) {
        if (net.kind == "distribution") {
            std::string where = reg.networkModule[netId] + "/manifest.json";
            if (net.resource.empty())
                report.error(where, "distribution network '" + netId + "' needs a 'resource'");
            else if (!reg.resources.count(net.resource))
                report.error(where, "network '" + netId + "' carries unknown resource '" + net.resource +
                                        "'." + didYouMean(net.resource, reg.resources));
        }
    }
    for (const auto& [where, tid, parent] : pendingParents) {
        if (!reg.tabs.count(parent))
            report.error(where, "tab '" + tid + "' has unknown parent '" + parent + "'." +
                                    didYouMean(parent, reg.tabs));
    }
}

}  // namespace

// --------------------------------------------------------------------------------------------
// Entry points
// --------------------------------------------------------------------------------------------
LoadedWorld loadModules(std::vector<std::shared_ptr<ModuleSource>> sources,
                        const std::vector<std::string>& disabled, bool coreOnly) {
    LoadedWorld world;
    ModuleReport& report = world.report;

    // Discover: parse manifests.
    std::map<std::string, Module> mods;
    for (auto& src : sources) {
        Manifest man;
        if (!parseManifest(*src, man, report)) continue;
        if (mods.count(man.id)) {
            report.error(src->label(), "duplicate module id '" + man.id + "' (also in " +
                                           mods[man.id].source->label() + ")");
            continue;
        }
        Module m;
        m.manifest = std::move(man);
        m.source = src;
        mods[m.manifest.id] = std::move(m);
    }

    std::set<std::string> off(disabled.begin(), disabled.end());
    if (coreOnly)
        for (const auto& [id, _] : mods)
            if (id != "Core") off.insert(id);

    std::vector<Module*> order = resolve(mods, off, report);

    // Record who didn't load.
    for (const auto& [id, m] : mods)
        if (!m.enabled) world.notLoaded.push_back(id);

    if (order.empty()) return world;

    Registry& reg = world.registry;
    registerProvides(order, reg, report);
    loadTabsAndTools(order, reg, report);
    loadContent(order, reg, world, /*isSegment=*/false);
    loadContent(order, reg, world, /*isSegment=*/true);

    if (!reg.buildingIds.count("Core.Placeholder.Building"))
        report.error("Core", "Core.Placeholder.Building is missing; saves with missing modules cannot load");

    // Logic scripts referenced in manifests must exist.
    for (Module* m : order)
        for (const auto& script : m->manifest.scripts)
            if (!m->source->exists(script))
                report.error(m->source->label() + "/manifest.json", "script not found: " + script);

    // Move modules into the result, preserving load order.
    for (Module* m : order) world.order.push_back(std::move(*m));
    return world;
}

LoadedWorld loadModulesFromDir(const std::string& modulesDir,
                               const std::vector<std::string>& disabled, bool coreOnly) {
    std::vector<std::shared_ptr<ModuleSource>> sources;
    std::error_code ec;
    std::vector<fs::path> entries;
    for (const auto& e : fs::directory_iterator(modulesDir, ec)) entries.push_back(e.path());
    std::sort(entries.begin(), entries.end());
    for (const auto& p : entries) {
        if (fs::is_directory(p, ec) && fs::is_regular_file(p / "manifest.json", ec))
            sources.push_back(std::make_shared<FolderSource>(p.string(), p.filename().string()));
    }
    return loadModules(std::move(sources), disabled, coreOnly);
}

}  // namespace sim
