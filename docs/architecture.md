# Architecture (core vs modules, catalog, repo layout)

Detail split out of CLAUDE.md. CLAUDE.md keeps the summary; this is the full version.

```
 Modules (data + Lua + optional official C++)      <- content: roads, power, police, economy...
        │ register behaviors, services, networks, columns, tools
 SimCore (plain C++, no Unreal)                    <- mechanisms: simulation engine, citizens, networks
        │ read-only state snapshots / change lists
 Unreal layer (UE5 C++)                            <- "dumb renderer": visuals, camera, input, UI
```

- **SimCore** is a standalone C++ library with **zero Unreal includes**. It builds on its own (CMake) for tests and
  benchmarks, and is compiled into the Unreal project through a thin bridge module.
- **The Unreal layer owns no game state.** It reads from SimCore, spawns and pools visuals near the camera, and sends
  player commands back as commands (never by writing simulation data directly).
- **Modules never call each other.** They talk only through what SimCore and other modules *provide*
  (services, behaviors, coverage types, resources, networks, citizen columns, events).

## Core vs modules

Rule of thumb: **the core provides mechanisms, modules provide content.** If several modules need it and it isn't
specific to one theme, it is core infrastructure.

**Core (always present):**
- module loader and virtual file system (a module is a folder or a `.zip`, read identically)
- map loading/saving; each module owns its own save section
- map editor and asset editor *frameworks*, and the tool framework (modules bring the actual tools)
- entity spawning, rendering bridge, camera, UI framework, localization
- simulation engine: tick loop, scheduler, event bus, service registry (coverage, resources, travel time)
- citizen basics: id, age, home, job, schedule, life cycle (birth, ageing, death)
- clock and calendar (schedules need time; lighting does not)
- generic network system: graphs, connectivity, pathfinding, flow/propagation
- treasury: a balance and a transaction log, nothing more
- base behaviors: `Coverage`, `Workplace`, `Housing`, `Consumes`, `Produces`
- placeholders for missing content
- **logistics:** things created in one building and carried by vehicle to another (goods, ore, oil, waste, mail,
  bodies, trade cargo): pickup, storage, delivery over transport networks. Modules define *what* moves, the core moves it.
- **vehicle dispatch:** buildings raise requests (fire, crime, sick citizen, full bin), service buildings answer with
  vehicles. One service for fire trucks, ambulances, police cars, hearses, garbage trucks
- **visitors:** non-resident people with temporary stays (tourists, event guests), simulated like citizens, never faked
- **data map overlays:** the framework only; each module supplies its own layers (Power → coverage, Police → crime)
- **terrain layers** modules can read: elevation, slope, terrain tags (coast, mountain, rock), underground deposits
- **building condition:** generic damaged/operational state any module can change (disasters, fire, age)
- **milestones, unlocks and megaprojects:** conditions that unlock content, and multi-stage projects that consume
  goods/money over time (Spaceport, Monuments, Capital transition all use it)

**Modules:** see the catalog below. Economy is a module (taxes, budgets, demand); without it the game runs as a sandbox
with unlimited money.

## Module catalog (planned, not all at once)

- **Foundation:** Zoning (residential/commercial/industrial growth), Economy, Districts (early: policies,
  administration, politics and data maps all work per district)
- **Infrastructure:** Roads, Public Transport, Power, Water, Sewage, Waste Management,
  Communications (postal service, signal towers, data centers)
- **Economy and production:** Industry (custom production chains) with sub-modules Mining, Oil Drilling, Electronics
  (each just adds chains to Industry's system); Trading (warehouses, resource trade; needs goods); Banks (needs Economy)
- **City services:** Healthcare, Deathcare, Fire, Police (+ Crime), Disaster Response (needs Disasters), Education,
  City Administration/Government
- **Leisure and tourism:** Tourism, with Hotels, Entertainment, Gambling, Beach on top (all need Tourism);
  Parks, Landscaping, Unique Buildings, Monuments
- **World and systems:** Data Maps (the panel; layers come from each module), Disasters, Mountain (a *theme category*
  — tab + tags — of mountain-style buildings: its own unique ones plus mountain versions of other modules' buildings;
  not a terrain rule),
  Space (spaceport/launch site as a late-game megaproject), Day/Night, Weather, Politics, Capital/Events
- **Late game:** Regions, Military (see docs/future-design.md)
- **Map generators** (see docs/future-design.md): procedural map generators are modules too

**The zero-module test:** the game must boot with only Core into an empty map with a working camera and editor.
If it doesn't, something in the core secretly depends on a module. Never break this.

## Repository layout (target)

```
CLAUDE.md, README.md
CityBuilder/                                  Unreal project (nested, self-contained)
  CityBuilder.uproject
  Source/CityBuilder/                         game module: camera, UI, gameplay
  Source/SimCoreBridge/                       thin Unreal module that compiles/wraps SimCore
  Content/  Config/
SimCore/                                      plain C++ library, CMake (no Unreal)
  include/  src/  tests/  bench/
Modules/                                      game modules (data format above)
schemas/                                      JSON Schemas for module files
tools/validate.py                             module validator
docs/                                         design notes
```

The Unreal project lives in `CityBuilder/`, not at the repo root, keeping the engine-agnostic
`SimCore/` library and the `Modules/` content clearly separate from the engine project. `SimCoreBridge`
reaches SimCore by relative path (`../../../SimCore`).

Terminology: in this project **"module" means a game content module** in `Modules/`. Unreal's C++ build units are
called **"Unreal modules"** to avoid confusion.
