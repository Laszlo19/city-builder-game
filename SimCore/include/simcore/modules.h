// Module loader for SimCore. Plain C++20, no Unreal, no module-specific concepts.
//
// This is the runtime counterpart of tools/validate.py: it discovers modules, resolves
// dependencies the way the game loads them (cascade-disable on missing deps, Core required,
// topological load order with cycle detection), registers what each module `provides`, and
// loads buildings/segments with graceful degradation (content whose `requires` module is not
// loaded is skipped and left for a placeholder; unknown resources/coverage are ignored).
//
// The loader is source-agnostic: a module is a folder today, a .zip later, or an in-memory
// map in tests. It produces data only (a LoadedWorld) and never touches the simulation; a
// caller maps the registry onto a Simulation (e.g. creating citizen columns) separately.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "simcore/json.h"

namespace sim {

// --------------------------------------------------------------------------------------------
// Reporting (mirrors validate.py's error / warn / note split)
// --------------------------------------------------------------------------------------------
struct ModuleReport {
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    std::vector<std::string> notes;

    void error(const std::string& where, const std::string& msg) {
        errors.push_back("ERROR  " + where + ": " + msg);
    }
    void warn(const std::string& where, const std::string& msg) {
        warnings.push_back("WARN   " + where + ": " + msg);
    }
    void note(const std::string& where, const std::string& msg) {
        notes.push_back("NOTE   " + where + ": " + msg);
    }
    bool ok() const { return errors.empty(); }
};

// --------------------------------------------------------------------------------------------
// Sources: a folder, a zip (later) and an in-memory map all look the same.
// --------------------------------------------------------------------------------------------
class ModuleSource {
public:
    virtual ~ModuleSource() = default;
    virtual std::string label() const = 0;
    virtual bool exists(const std::string& rel) const = 0;
    virtual bool readText(const std::string& rel, std::string& out) const = 0;
    // Files directly under `rel` (e.g. "buildings"), as "rel/name", sorted. Dirs excluded.
    virtual std::vector<std::string> listDir(const std::string& rel) const = 0;
};

// A real module folder on disk.
class FolderSource : public ModuleSource {
public:
    explicit FolderSource(std::string path, std::string label);
    std::string label() const override { return label_; }
    bool exists(const std::string& rel) const override;
    bool readText(const std::string& rel, std::string& out) const override;
    std::vector<std::string> listDir(const std::string& rel) const override;

private:
    std::string path_;
    std::string label_;
};

// An in-memory module (tests, generated content). Keys are relative paths.
class MemorySource : public ModuleSource {
public:
    MemorySource(std::string label, std::map<std::string, std::string> files)
        : label_(std::move(label)), files_(std::move(files)) {}
    std::string label() const override { return label_; }
    bool exists(const std::string& rel) const override { return files_.count(rel) != 0; }
    bool readText(const std::string& rel, std::string& out) const override;
    std::vector<std::string> listDir(const std::string& rel) const override;

private:
    std::string label_;
    std::map<std::string, std::string> files_;
};

// --------------------------------------------------------------------------------------------
// Parsed manifest
// --------------------------------------------------------------------------------------------
struct NetworkType {
    std::string id;
    std::string kind;       // "transport" | "distribution"
    std::string resource;   // distribution only
};

struct ColumnSpec {
    std::string name;
    std::string type;                 // u8/u16/u32/i32/f32/enum
    std::vector<std::string> values;  // enum only, in order
    bool hasDefault = false;
    json::Value defaultValue;
    std::string module;               // which module added it
};

struct Manifest {
    std::string id;
    std::string version;
    std::string nameKey;         // "name" in the file
    std::string descriptionKey;  // "description" in the file
    std::map<std::string, std::string> dependencies;          // dep id -> ">=x.y.z"
    std::map<std::string, std::string> optionalDependencies;  // dep id -> ">=x.y.z"
    // provides
    std::map<std::string, std::string> behaviors;  // name -> schema rel
    std::vector<std::string> coverageTypes;
    std::vector<std::string> resources;
    std::vector<NetworkType> networks;
    std::vector<ColumnSpec> columns;
    std::vector<std::string> scripts;  // logic.scripts
    json::Value raw;                   // the whole manifest, for anything not extracted
};

struct Module {
    Manifest manifest;
    std::shared_ptr<ModuleSource> source;
    bool enabled = true;
    std::string whyDisabled;
    const std::string& id() const { return manifest.id; }
};

// --------------------------------------------------------------------------------------------
// What the loaded modules collectively provide
// --------------------------------------------------------------------------------------------
struct Registry {
    std::map<std::string, std::string> behaviors;      // name -> module
    std::map<std::string, std::string> coverageTypes;  // type -> module
    std::map<std::string, std::string> resources;      // resource -> module
    std::map<std::string, NetworkType> networks;       // id -> definition
    std::map<std::string, std::string> networkModule;  // id -> module
    std::vector<ColumnSpec> columns;                   // in load order
    std::map<std::string, std::string> citizenColumns; // column -> module (for duplicate detection)
    std::map<std::string, std::string> tabs;           // tab id -> module
    std::map<std::string, std::string> buildingIds;    // id -> where
    std::map<std::string, std::string> segmentIds;     // id -> where
    std::map<std::string, std::string> english;        // merged en strings

    const ColumnSpec* findColumn(const std::string& name) const;
};

// A building/segment as loaded. `placeholder` means its `requires` module was absent, so it
// is kept as a core placeholder (original id/data preserved) instead of fully loaded.
struct ContentDef {
    std::string id;
    std::string module;
    std::string where;         // "Module/buildings/foo.json", for messages
    bool placeholder = false;  // skipped because a required module is missing
    json::Value data;          // the parsed definition
};

// --------------------------------------------------------------------------------------------
// Result
// --------------------------------------------------------------------------------------------
struct LoadedWorld {
    std::vector<Module> order;            // enabled modules, in load order
    std::vector<std::string> notLoaded;   // disabled module ids
    Registry registry;
    std::vector<ContentDef> buildings;
    std::vector<ContentDef> segments;
    ModuleReport report;

    std::string loadOrderString() const;  // "Core 0.1.0 -> Roads 0.1.0 -> ..."
};

// --------------------------------------------------------------------------------------------
// Entry points
// --------------------------------------------------------------------------------------------
// Load from already-discovered sources (tests build these directly). `disabled` forces modules
// off (as if uninstalled); `coreOnly` disables everything but Core (the zero-module boot test).
LoadedWorld loadModules(std::vector<std::shared_ptr<ModuleSource>> sources,
                        const std::vector<std::string>& disabled = {}, bool coreOnly = false);

// Discover module folders under `modulesDir` (each with a manifest.json), then load them.
LoadedWorld loadModulesFromDir(const std::string& modulesDir,
                               const std::vector<std::string>& disabled = {},
                               bool coreOnly = false);

}  // namespace sim
