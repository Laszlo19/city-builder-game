# City builder

- `SimCore/`: headless simulation core + benchmark (C++20). See `SimCore/README.md`.
- `Modules/`, `schemas/`, `tools/`: the module format below.
- `CLAUDE.md`: the full project brief for Claude Code.

## Module format (v1)

Everything in the game, including official content, is a module. Modders use exactly the same format.

## Core vs modules

Rule of thumb: **the core provides mechanisms, modules provide content.** The game must boot with zero modules
into an empty map with a working camera and editor (`validate.py --core-only` checks the data side of that).

**Core (C++, always present):**
- module loader + virtual file system (folders and .zip)
- map loading/saving (each module owns its own save section), map editor and asset editor frameworks, tool framework
- entity spawning, rendering bridge, camera, UI framework, localization
- simulation engine: tick loop, scheduler, events, service registry (coverage, resources, travel time)
- citizen basics: id, age, home, job, schedule, life cycle; modules add the rest as columns
- clock and calendar (schedules need time; lighting does not)
- generic network system: graphs, connectivity, pathfinding, flow
- treasury: a balance and a transaction log, nothing else
- behaviors: Coverage, Workplace, Housing, Consumes, Produces
- placeholders for missing content

**Modules:** Roads, Rail, Zoning, Economy (taxes, budgets, demand; without it = sandbox money), Education,
Day/Night (lighting and night behavior), Weather, Power, Water, Sewage, Crime, Police, Fire, Health, Parks, Politics…

What a module can add (`provides` in manifest.json):

| Field | Example | Used for |
|---|---|---|
| `behaviors` | Coverage | building blocks for buildings |
| `coverageTypes` | safety | what Coverage can provide |
| `resources` | power | what Consumes/Produces can use |
| `networkTypes` | road (transport), power_line (distribution) | plugs into the core network system |
| `citizenColumns` | education (enum) | extra per-citizen data |
| `tools` | Roads.DrawTool | editor/build tools |

```
schemas/                     JSON Schemas (point VS Code at these for autocomplete + error checking)
  manifest.schema.json       manifest.json of every module
  building.schema.json       one file per building
  segment.schema.json        one file per road / track / pipe type (segments/)
  tabs.schema.json           build-menu tabs
tools/validate.py            checks all modules the way the game would load them
Modules/
  Core/                      always loaded: behaviors, base tabs, placeholders
  Roads/                     "road" transport network + draw tool + road types (segments/: street, avenue, highway)
  Education/                 adds the "education" citizen column and coverage type
  Crime/                     provides the "safety" coverage type (code module)
  Power/                     "power" resource, power-line network, line tool, coal plant
  Police/                    two stations; requires Crime, uses Power if present
  Mountain/                  mountain-themed buildings + a police post added into the Police module
```

## A module

```
MyModule/
  manifest.json      id, version, dependencies, what it provides, logic
  buildings/*.json   building definitions
  segments/*.json    road / track / pipe types drawn along a curve (optional)
  ui/tabs.json       build-menu tabs (optional)
  ui/*.png           icons
  meshes/*.glb       glTF models (from Blender etc.)
  localization/      en.json is the source; other languages fill in what they can
  logic/*.lua        optional scripts
```

A module can be a folder or a `.zip` of that folder. The game treats them the same.

## Segments (roads, tracks, pipes)

Buildings are placed on a footprint; **segments** are drawn along a curve and tiled (`segment.schema.json`,
one file per type in `segments/`). A segment names the `network` it belongs to — one a module declares in
`provides.networkTypes` — and that network's `kind` decides which detail block applies:

| Network kind | Block | Fields |
|---|---|---|
| `transport` (road, rail) | `transport` | `speedLimit` (km/h, free-flow), `capacityPerLane` (veh/h), plus the lanes in **one** of two forms (below) |
| `distribution` (power line, pipe) | `distribution` | `capacity`, `lossPerCell` |

A `transport` segment describes its lanes **one of two ways** (exactly one):
- **Aggregate** — `lanes` (count) + `oneWay` + `carries`. Simple roads.
- **Per-lane** — a `laneLayout` array, one entry per lane (`type` vehicle/track/bicycle/pedestrian/parking/stop,
  `position` across the width, `direction`, optional `width`/`speedLimit`/`carries`/`verticalOffset`). This is the
  CS1-style model for bus lanes, bike lanes, tram tracks, parking and sidewalks on one road
  (see `Roads/segments/transit_avenue.json`). When present it is authoritative and the lane count is derived.

Shared fields: `width` (cells of right-of-way), `level` (`ground`/`elevated`/`underground`), `cost` (**per cell
of length**), `mesh.profile` (the cross-section tiled along the curve, `assetCategory: segment`), `placement`.
Cross-module segments work like buildings (`requires` + `optionalDependencies`), so e.g. a Bus module can add a
bus-lane road into the Roads network and it is skipped cleanly if Roads is absent. A segment whose module is
missing from a save becomes a core placeholder segment at runtime, keeping its drawn geometry and connections.

## Rules

- **Ids are namespaced:** everything in module `Police` starts with `Police.`
- **Modules never reference each other's code.** They talk through what the core and modules *provide*:
  - **behaviors** (`Coverage`, `Workplace`, `Housing`, `Consumes`, `Produces`) are building blocks a building combines
  - **coverage types** (`safety`) and **resources** (`power`) are registered by the module that owns the system
- **Missing modules degrade gracefully:**
  - missing required dependency → that module is disabled with a warning (removal cascades: no Crime → no Police)
  - a resource nobody provides (`power` without Power) → that line is ignored and the building still works
  - data nobody provides (job education requirement without Education) → ignored, anyone can take the job
  - cross-module content (`"requires": ["Police"]` on a building) → only that building is skipped if Police is missing
- **Cross-module content:** a module can add buildings to another module's tabs and systems (see
  `Mountain/buildings/mountain_police_post.json`). List the target in `optionalDependencies` and in the building's `requires`.
- **Asset budgets:** `assetCategory` + `lods` on buildings, limits in `Core/asset_budgets.json`; the validator
  reads glTF/GLB files and warns about triangle counts, missing LODs and oversized textures.
- **Placement:** `placement` limits slope, elevation and terrain tags (optional; for buildings that really need terrain, e.g. a dam or beach bar).
  - buildings from a missing module in a save → replaced by `Core.Placeholder.Building`, keeping their original id and data so reinstalling restores them
- **Localization:** strings are keys; `en.json` is the source of truth; untranslated keys fall back to English. ICU syntax for variables and plurals: `{jobs, plural, one{# officer} other{# officers}}`.

## Validating

```
pip install jsonschema
python tools/validate.py                   # everything
python tools/validate.py --disable Crime   # what happens if Crime is removed?
python tools/validate.py --skip-assets     # while meshes/icons don't exist yet
python tools/validate.py --core-only       # zero-module boot test
python tools/validate.py --strict          # warnings fail too (for releases)
```

Typos get suggestions: `unknown behavior 'Coverge'. Did you mean 'Coverage'?`

## Not covered yet

Per-module save-file sections and the Lua API. (Road / track / pipe *segment* schemas now exist — see **Segments** above; still to come: intersection/junction pieces and the actual spline-meshing at runtime.)
