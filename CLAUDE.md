# CLAUDE.md — Modular City Builder

A solo-developed, PC-only city builder in **Unreal Engine 5.8** with a **headless C++ simulation core**.
Every citizen is real data (home, job, commute, life). Visuals are drawn on top only near the camera.
Everything except the core is a **module**, and official content uses the same format as mods.

Status: early prototype. The module data format (v1) and its validator exist. `SimCore/` has a first
working headless core and benchmark (1M citizens: 22 MB, ~5 ms per simulated hour on a 2-vCPU cloud
machine; 10M runs too). The Unreal project does not exist yet. Read "Current milestone" before starting any task.

---

## 1. Vision and design pillars

The game exists to fix what players hate about current city builders:

1. **Performance and scale.** Big cities must stay smooth on mid-range PCs. Target: **1M real citizens** as
   the first goal, with an architecture that can scale towards 10M. Never trade realism for scale by faking people.
2. **No fake population (the SimCity 2013 lesson).** Every citizen has a persistent home, job, schedule and data.
   Simplification is allowed in *how often/how detailed* a citizen updates, never in *whether they exist* or
   *what they are*. The zoomed-out simulation never lies to the zoomed-in one.
3. **Traffic that makes sense.** Congestion spills over to alternate routes; no city-wide gridlock from dumb lane choices.
4. **Transparent economy.** Every failure is explainable: an inspector shows cause and effect in plain language
   ("this store is failing because the nearest warehouse is 12 cells away and traffic is slow"). No mystery death waves.
5. **Less micromanagement.** Smart districts with policies; utilities spread through networks/propagation instead of
   pixel-perfect pipe drawing (micro-detail stays optional).
6. **A city that stays alive.** Citizen data feeds factions, politics and emergent events (protests, petitions,
   migration). Mid-game milestone: the city can become the **national capital**, unlocking a parliament complex,
   national laws and hosted events (summits, expos, parades).
7. **Modular and moddable to the core.** Any module can be removed and the game still runs.

## 2. Platforms and distribution

- **PC only: Windows, macOS, Linux** from one codebase. **No consoles** (decided).
- Mouse and keyboard UI first; no gamepad compromises.
- Storefronts: Steam first, Microsoft Store possible. All store features (achievements, cloud saves) go through an
  abstraction interface; game code never calls Steamworks or the GDK directly.
- Post-launch ideas, out of scope now: cross-store ownership via account linking, Crowdin.

## 3. Architecture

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

### Core vs modules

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

### Module catalog (planned, not all at once)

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
- **Late game:** Regions (see 8e), Military (see 8e; depends on Regions or AI cities)
- **Map generators** (see 8f): procedural map generators are modules too

**The zero-module test:** the game must boot with only Core into an empty map with a working camera and editor.
If it doesn't, something in the core secretly depends on a module. Never break this.

## 4. Simulation principles (SimCore)

- **Data-oriented design.** Citizens and other bulk entities live in contiguous arrays, preferably one array per field
  (structure of arrays) so systems touch only the data they use. No per-citizen objects, no per-citizen virtual calls.
- **Schedules instead of ticking.** A citizen has a daily schedule; their location is *computed from the clock* when
  needed. Work happens only at decision points (job change, moving house, a commute that got slower).
- **Time-slicing.** Daily decisions are spread over many frames; slow processes (education, careers, ageing) run on a
  monthly cadence.
- **Simulation LOD.** Near the camera: full agents (walking, pathfinding, animation), spawned exactly where schedules
  say they are. Far away: timetables and aggregated flows *fed by real trips*. Tiers change update cost, never identity.
- **Multithreading** by partitioning (e.g. by district) or "decide in parallel, apply in one pass". No shared mutable
  state between threads without a clear owner.
- **Traffic:** pathfinding on the road network graph (not grid flow fields; those suit few destinations, commuters have
  many), routes cached per origin/destination *zone pair*, road costs periodically updated from congestion so traffic
  spills to alternatives, rerouting only a slice of commuters per update to avoid oscillation.
- **Utilities:** propagation over the generic network system; no pipe physics.
- **Determinism:** given the same save and inputs, the simulation should produce the same results (seeded RNG owned
  by SimCore). This makes bugs reproducible, and keeps shared challenges and lockstep co-op possible (section 8d).
  Never introduce unordered iteration, thread-count-dependent results or unseeded randomness in SimCore.
- **Agent spawning near points of interest: anchors + retained list.** When a citizen spawns as a full agent, it gets
  an *anchor* from the timetable simulation (where its schedule says it should be), projected onto the pedestrian/road
  graph if travelling or into its actual building if at home/work. Agents navigate to anchors (local navmesh for short
  distances, network graph for long). Agents still close to a point of interest stay *retained* even if their anchor
  moves away, so nobody pops out of existence on screen. The "who is near" query runs on a background thread at a
  lower rate, not every frame. (Prior art: Vuntra City devlog, 1M persistent NPCs in UE5.)
- **GPU is for drawing, not deciding.** The authoritative simulation stays on the CPU (decisions need the data; GPU
  readback is slow). Zoomed out, citizen positions can be uploaded each frame and drawn as dots/density with Niagara.
- **Memory budget:** roughly 100–200 bytes per citizen at 1M citizens. Track it in the benchmark.

## 4a. Rendering performance and asset budgets

The simulation is cheap (see SimCore results); **rendering is the bigger risk**, as Cities: Skylines 2 showed
(over-detailed citizens, too little simplification at distance). Rendering cost depends on what the camera sees,
not on population. See `docs/assets-and-memory.md` for the asset-compatibility, install-size and streaming/RAM plan.

- **Hardware targets** (developer's own PCs; GPUs still to be filled in):
  - *Minimum spec:* Intel i5-8400 (6 cores), 16 GB RAM, GPU: TBD. Target 30+ fps at 1080p on low/medium.
  - *Recommended / dev machine:* Intel i9-10850K (10 cores / 20 threads), 32 GB RAM, GPU: TBD. Target 60 fps at
    1080p on high.
  Every asset, effect and system is judged against the minimum spec, not the dev machine.
- **Asset budgets** live in `Modules/Core/asset_budgets.json` (triangles at LOD0, minimum LOD count, max texture
  size per category: building, landmark, prop, citizen, vehicle). Buildings declare `assetCategory` and `lods`;
  `tools/validate.py` reads the glTF/GLB files and warns on violations. Keep official content within budget;
  raise a budget only with stress-test numbers.
- **Techniques:** instancing for repeated buildings/props; Nanite where it works (check runtime-loaded glTF);
  LODs always; impostors only if profiling demands. Citizens: animation is the cost; use baked vertex-animation
  textures / shared animation for crowds, full skeletal animation only for the closest few dozen. Night lighting
  via emissive material tricks, never thousands of real lights. Shadows and lights are profiled early.
- **Rendering stress test** (on the developer's PCs, early in the Unreal phase, before real art): thousands of
  placeholder buildings at budget, a few thousand animated citizens, traffic, day/night; measure fps on both PCs.

## 4b. Hooks to design in now (cheap now, expensive to retrofit)

These enable late features (section 9, "parked") without building them yet:
1. **Buildings are lists of parts** (one part for now) whose behaviors sum → modular buildings with snap nodes later.
2. **Building state machine** (planned → under construction phases → operational → damaged/abandoned) → construction
   phases, disasters, fire.
3. **Render bridge speaks in detail levels** ("show building X at LOD n"), never hardcodes how it is drawn → Nanite,
   instancing or impostors can be swapped in after profiling.
4. **Simulation LOD centres on points of interest**, not camera height → main camera, followed citizen and a future
   first-person camera all request full detail the same way.
5. **Map format reserves water layers** (water height, pollution) → coarse grid water simulation later.

## 5. Module format (v1, implemented)

Defined in `schemas/`, checked by `tools/validate.py`. See `README.md` for the full reference.

```
Modules/<Id>/
  manifest.json      id, version, dependencies, optionalDependencies, provides, logic
  buildings/*.json   one building per file
  ui/tabs.json       build-menu tabs; ui/*.png icons
  meshes/*.glb       glTF models (Blender), loaded at runtime
  localization/      en.json (source of truth) + other languages
  logic/*.lua        optional sandboxed scripts
```

Rules:
- All content ids are namespaced: everything in module `Police` starts with `Police.`
- `provides` may declare: `behaviors`, `coverageTypes`, `resources`, `networkTypes` (transport/distribution),
  `citizenColumns`, `tools`.
- Buildings are **compositions of behaviors** (e.g. Coverage + Workplace + Consumes); most mods need no code.
- **Cross-module content:** a module may add content *into* another module (e.g. `Mountain.PolicePost` appears in
  the Police tab and provides safety coverage). It keeps its own namespace, lists the target module in
  `optionalDependencies`, and marks the building `"requires": ["Police"]`. If Police is missing, only that building is
  skipped (in saves: placeholder). Additions only for now; patching/overriding another module's existing content is a
  later feature (limited merge patches with conflict reporting and load order), not arbitrary edits.
- **Placement rules** (optional) per building: `placement` with min/max slope, min/max elevation and required terrain
  tags (`coast`, `rock`…), only for buildings that genuinely need them (dam, beach bar, cable car). Themes such as
  Mountain are categories and tags, not placement rules.
- Graceful degradation, always:
  - missing required dependency → that module is disabled with a warning (cascades: no Crime → no Police)
  - resource/coverage/column nobody provides → that part is ignored, the building still works
  - content from a missing module in a save → replaced by a **core placeholder** (generic building box sized to the
    footprint, generic road, generic track…) that **keeps the original id and data**, keeps footprint and network
    connections, keeps housing and jobs, loses special behaviour, and is restored if the module comes back
- Logic tiers: SimCore systems (C++), heavy official systems (C++ packaged as modules), modder logic (**Lua**, sandboxed).
  Native code in downloaded mods is not allowed.
- Assets: **glTF/GLB + PNG loaded at runtime** (no Unreal Editor needed to mod), converted to an optimized binary cache
  on first load. Modders plug textures into a fixed set of core master materials; no custom shaders.
- Road/track/pipe segment schema exists: `schemas/segment.schema.json`, content in a module's `segments/`
  folder (speed, capacity, cross-section mesh tiled along the curve; kind-checked against the network type).
  Transport lanes come in two forms: an aggregate `lanes` count, or a per-lane `laneLayout` array (CS1-style:
  per-lane type/position/direction/vehicle class, for bus/bike/tram/parking/sidewalk lanes).
  Not designed yet: intersection/junction pieces, runtime spline-meshing, per-module save sections, the Lua API.

## 6. Localization

- Strings are keys. Each module's `localization/en.json` is the source of truth.
- Format: `{ "LanguageCode", "LanguageName", "Author", "Translations": { key: text } }` with **ICU MessageFormat**
  named placeholders and plurals: `{jobs, plural, one{# officer} other{# officers}}`.
- If a player creates `ro.json` (or it's missing keys after an update), the game fills in missing keys with the English
  text **without touching existing translations**. Untranslated keys fall back to English.
- Hot reload of language files while the game runs.
- No hardcoded user-facing text anywhere in code.

## 7. Repository layout (target)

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

## 8. Commands

```
pip install jsonschema
python tools/validate.py                  # validate all modules
python tools/validate.py --core-only      # zero-module boot test (data side)
python tools/validate.py --disable Crime  # simulate removing a module
python tools/validate.py --skip-assets    # while meshes/icons don't exist yet
python tools/validate.py --strict         # warnings fail too
```

SimCore (run from `SimCore/`, always Release for benchmarks):
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build/simcore_tests                               # must pass before claiming anything works
build/simcore_bench --citizens 1000000 --days 7   # report before/after numbers for hot-path changes
```
Unreal build commands: TBD.

## 8b. Disk space and installing things

The developer wants to be able to uninstall and clean up anything once it's no longer needed.

**Rule: before downloading or installing anything** (programs, SDKs, engine versions, plugins, packages,
libraries, models, sample assets), tell the user, and wait for a yes:
1. what it is and why it's needed
2. **download size and installed size** (check the current number; if unknown, say so and give an estimate)
3. **exact download and install location** (full path), plus any caches or extra folders it creates
4. how to uninstall it and clean up its leftovers

After installing, add an entry to `docs/INSTALLED.md` (name, version, date, size, location, uninstall steps).
Prefer installing into known, easy-to-delete locations; avoid scattering files. Never delete anything from
the list without asking either.

**Approximate storage budget** (estimates; check current sizes before installing):

| Item | Approx. size | Usual location (Windows) | Needed when |
|---|---|---|---|
| Git + Git LFS | ~0.5 GB | `C:\Program Files\Git` | now |
| CMake | ~0.1 GB | `C:\Program Files\CMake` | now (SimCore) |
| Python + jsonschema | ~0.2 GB | `%LOCALAPPDATA%\Programs\Python` | now (module validator) |
| Claude Code (+ Node.js if required) | ~0.3 GB | `%USERPROFILE%\.claude`, `C:\Program Files\nodejs` | now |
| Visual Studio 2022 Community, "Desktop development with C++" (+ "Game development with C++" for Unreal) | ~10-45 GB | `C:\Program Files\Microsoft Visual Studio` + shared cache in `C:\ProgramData\Microsoft\VisualStudio\Packages` | now (C++), more for Unreal |
| Epic Games Launcher | ~1-2 GB | `C:\Program Files\Epic Games\Launcher` | Unreal phase |
| Unreal Engine 5.8 (Windows only, no extra target platforms, no debug symbols) | ~40-70 GB | `C:\Program Files\Epic Games\UE_5.8` (can be another drive) | Unreal phase |
| Unreal engine shared cache (DerivedDataCache) | grows to 10-50 GB | `%LOCALAPPDATA%\UnrealEngine\Common\DerivedDataCache` | Unreal phase |
| Project: Unreal `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` | 5-30 GB, regenerable | inside the project folder | Unreal phase |
| Project source + modules (git repo) | <1 GB now; art grows it | project folder | always |
| SimCore build folder | ~0.01 GB, regenerable | `SimCore/build/` | now |

Plan for **~150 GB free** on a fast SSD for the Unreal phase; ~20-50 GB is enough until then.
Everything marked "regenerable" can be deleted any time to reclaim space; it gets rebuilt when needed.

## 8c. Keeping downloads small

**Engine install (developer PC):** Epic Launcher → Options: Windows target only, no "Editor symbols for
debugging" (tens of GB), no starter content/templates/feature packs; keep Engine Source. Mac/Linux builds of the
game come later (Linux: Epic cross-compile toolchain, a few GB; Mac: needs a Mac).

**Game package:**
- Disable every Unreal plugin we don't use (in the `.uproject`), e.g. VR/OpenXR, mobile/AR, online services we
  haven't chosen, MetaHuman, Groom/hair, Chaos Vehicles, Unreal's Water plugin (we write our own). Disabled plugins
  are not packaged and the editor starts faster. **Ask before enabling any plugin**, saying what it adds and roughly
  how much size.
- Shipping configuration; cook only the maps in use; no starter/test content; no debug files in player builds.
- Compressed pak files (Oodle).
- Textures dominate game size: asset budgets (section 4a) are the main size control.
- Optional content ships as separate modules (folder/zip loaded at runtime), not in the base download.

## 8d. Online features

**Principle: offline-first. No feature may ever require being online to play** (the SimCity 2013 lesson:
always-online killed it). Online features are optional extras that fail gracefully, live behind the storefront
abstraction (section 2), and are each a module or a thin core service where possible. Opt-in for anything that
sends data. No own servers until there's a real reason (cost, maintenance, privacy); prefer free store services.

Candidates, roughly by value/cost (none are scheduled yet; all come after the core game works):
1. **Mod sharing**: Steam Workshop first; mod.io if cross-store is needed. Modules are already folders/zips with
   manifests, so publishing = upload the zip. Dependencies from the manifest drive auto-download.
2. **Cloud saves and achievements** via the store (Steam Cloud/achievements are free). Saves must stay portable files.
3. **Shared challenges**: the simulation is deterministic, so a weekly challenge is just a seed + rules + goal;
   scores can go on store leaderboards. Players' results are comparable because everyone runs the same city.
4. **City sharing**: upload a save or postcard (screenshot + stats) to Workshop for others to download and visit.
5. **Asynchronous regions/trade** (later, optional): neighbouring cities exchange goods, workers and tourists
   through periodic small data exchanges, never real-time. Works offline with AI neighbours as the fallback.
6. **Co-op multiplayer** (much later, big): **deterministic lockstep**: players only send their commands
   ("build road here at tick N"), every PC runs the same simulation. Feasible because SimCore is deterministic;
   needs fixed-point or carefully controlled floating point across machines, desync detection via state hashes
   (already exist), and a relay (Steam networking is free). Keep determinism tests passing so this stays possible.
7. **Opt-in crash reports and anonymous performance stats** (helps tune budgets on real hardware).

## 8e. Regions and military (late game)

**Regions** (SimCity 2013-style, done better): a region map holds several city plots. Each city runs its own
SimCore; cities exchange data **periodically**, never in real time:
- trade (goods, raw materials, power, water), people (cross-city commuters, tourists, students), help (money,
  lending service vehicles in disasters), joint region megaprojects (e.g. Spaceport)
- **cross-city commuters stay real**: the same identified person with a schedule appears in the other city as a
  visitor-type entity, never an anonymous number
- a neighbour's last known state keeps running in simplified form, so nobody depends on others being online;
  offline, AI-run cities or the player's own other cities fill the slots
- order: single-player regions (player owns all cities) first, online regions later (needs a small backend to store
  exchange data; cost/privacy decision at that time)
- **hook now:** SimCore exposes a city-exchange interface: a city's exports/imports and cross-border people as
  periodic, serializable exchange records. Start with no neighbours (empty exchange).

**Military** (late-game module, after Regions): bases/defences are buildings with behaviors, defence is a coverage
type, units reuse vehicle dispatch. Attacks never permanently wreck a player's work (temporary, repairable damage, or
win resources/points). Attacks target a saved snapshot of the defender's city (defender needn't be online); results
are verified by deterministic replay (anti-cheat). AI cities offline. Open decision: tone (stylized "club wars" vs
realistic), which affects art, age rating and the Politics module tie-in.

## 8f. Maps: hand-made and procedural

- **One map format** for both: height, water, terrain tags (coast, mountain, rock), underground resource deposits
  (for Mining/Oil). A generated map can be edited in the map editor afterwards.
- **Seeded generation** like Minecraft: same seed + settings + generator version → same map; seeds are shareable.
  Settings: mountains, water, resources, size.
- Technique: layered noise for terrain, erosion simulation, rivers following flow downhill, coastlines, deposits.
- **Generators are modules** (core provides the map framework and a generator interface), so modders can add
  islands, deserts, archipelagos…
- **Saves store the generated map data, not only the seed**, so improving a generator never changes existing saves.
- Maps are bounded (large, but with edges); region maps can be generated too.

## 9. Roadmap

Build in **thin vertical slices**: each feature goes through every layer (SimCore service, module data, Unreal
visuals, basic UI) and the game stays runnable after every step. Never write large amounts of code that can't be run.

1. **Setup:** Unreal 5.8 C++ project, git + LFS, Unreal `.gitignore`, folder layout above.
2. **Headless SimCore + benchmark** ← *current milestone* (core, benchmark, C++ module loader, binary
   save/load and the near-camera spatial index all done — see `SimCore/README.md`; remaining next step:
   parallel decision pass)
   - clock, grid, citizens (SoA), homes/jobs assignment, schedules, service registry, module loader (C++ port of the
     manifest/behavior rules the validator already enforces — done, with parity tests against `tools/validate.py`)
   - save/load of the full authoritative state (done): binary, deterministic round-trip; derived indexes rebuilt
     on load; modules re-bind via `System::onLoad`
   - benchmark: create 1M citizens, run simulated days with commutes, job changes and moving house; report memory and
     milliseconds per simulated hour. Then try 10M to find the ceiling.
3. **Unreal bridge, ugly on purpose:** a subsystem ticking SimCore, a flat plane map, city-builder camera, grey boxes
   for buildings, dots for citizens. Then the **rendering stress test** (section 4a) on both PCs.
   Detailed phased build order in `docs/unreal-prototype-plan.md`.
4. **Vertical slices, in order:** Roads (commutes on the network) → Zoning/housing growth → Power and Water →
   **save/load** (early, before many systems exist) → Economy and Districts → logistics + Industry/Waste (first users
   of the logistics service) → dispatch + services (Fire, Police, Health, Deathcare, Education) → Day/Night, Weather →
   Tourism and visitors → Politics → Capital transition, events, megaprojects (Monuments, Space). The rest of the
   catalog slots in once the core service it needs exists.
5. **Map:** flat generated grid first; later 16-bit heightmap terrain and water. The map editor comes late, built on
   the same tool framework as the road tool.
6. **Later:** runtime glTF loading when modules need real meshes, real UI (debug panels until then), asset editor,
   Lua API, localization auto-fill tool, mod packaging tool.

**Ideas parked for later (not commitments)**, each with its hook from 4b:
- modular buildings with typed snap nodes; add-on parts add behaviors (hospital + maternity wing), also cross-module
- construction phases with generic footprint-scaled scaffolding; optionally materials delivered via logistics
- far-distance impostors (only if Nanite + instancing profiling says so; generate during the asset cache step,
  night-window variant) — matters most for runtime-loaded glTF assets
- coarse height-based grid water simulation at sim speed: rivers, sea level, floods, dams, sewage pollution downstream
- "follow a citizen" camera first, then free first-person; challenges are visual (props, animation, close-up assets)
- mega-buildings/arcologies

## 10. Working rules for Claude

- **Keep SimCore free of module concepts.** If you're about to write "police", "power" or "tax" in SimCore, stop:
  it belongs in a module, exposed through a generic service. If a module seems to need a new core service, propose it
  and explain why it is generic before adding it.
- **No Unreal types or includes in SimCore.** Use standard C++ (C++20). The bridge converts.
- **Performance is a feature.** Any change to SimCore hot paths: run the benchmark before and after and report the
  numbers. No allocations in per-tick hot loops. No per-citizen virtual calls.
- **Never fake citizens** to hit a performance number. Find another optimization or report the limit honestly.
- **Tests:** SimCore logic gets unit tests (save/load round trips, localization diffing, dependency resolution,
  scheduling). Run them before saying something works.
- **Module data:** after changing anything in `Modules/` or `schemas/`, run `python tools/validate.py` (and
  `--core-only`). Keep the validator in sync with any format change and bump `formatVersion` for breaking changes.
- **No hardcoded strings** shown to players; add keys to the right module's `en.json`.
- **Small steps:** one slice at a time, game runnable after each. Commit often with clear messages
  (e.g. `Roads: citizens commute along road network`). Don't commit Unreal's `Binaries/`, `Intermediate/`, `Saved/`,
  `DerivedDataCache/`.
- **Be honest about limits:** don't claim performance or capabilities that haven't been measured.
- **When using the Unreal MCP plugin** (experimental, UE 5.8): make sure work is committed before editor-driving
  changes; prefer code and data files over editor-only changes when either would work.
- **Ask before:** downloading or installing anything (state size and location first, see 8b), adding a dependency/library, changing the module format, moving something between core and modules,
  or any large refactor.

## 11. Decisions log

| Decision | Choice | Why |
|---|---|---|
| Engine | Unreal Engine 5.8 | rendering, instancing, tooling; MCP plugin available |
| Core language | C++ (C++20), standalone | same language as Unreal, no FFI bridge; Rust considered and rejected for added complexity |
| Scale target | 1M first, scale towards 10M | 1M real citizens already exceeds current city builders |
| Population model | every citizen real; LOD changes update cost only | SimCity 2013 lesson |
| Traffic | road graph + zone-pair route cache + congestion costs | flow fields don't fit many-destination commutes |
| Modding | modules = official content format; JSON + Lua + glTF/PNG | easy for us = easy for modders |
| Module packaging | folder in dev, `.zip` for distribution, read identically | like Factorio |
| Missing content | core placeholders preserving original data | saves never break |
| Cross-module content | allowed (additions), per-building `requires` | Mountain, themed packs add to other modules |
| Moving things | one core logistics + one dispatch service | waste, mail, goods, hearses, fire trucks are the same problem |
| Tourists | real visitor entities | consistent with "no fake population" |
| Platforms | Windows, macOS, Linux; no consoles | solo dev; certification, devkits, controller UI |
| Version control | git + LFS on GitHub (free tier) | backups, safe AI-driven changes |
| Regions | periodic async exchange, real cross-city commuters, AI fallback | SimCity 2013 regions without its flaws |
| Military | late module; temporary damage; snapshot attacks | fun without destroying others' work |
| Maps | one format; seeded procedural generators as modules; saves store map data | hand-made + Minecraft-style seeds |
| Online | offline-first, all online features optional | SimCity 2013 always-online backlash |
| Hardware targets | min i5-8400/16 GB, rec i9-10850K/32 GB (GPUs TBD) | the developer's own two PCs |
| Asset budgets | per-category limits, checked by the validator | rendering, not simulation, is the main risk |
