# CLAUDE.md — Modular City Builder

A solo-developed, PC-only city builder in **Unreal Engine 5.8** with a **headless C++20 simulation core**.
Every citizen is real data (home, job, commute, life). Visuals are drawn on top only near the camera.
Everything except the core is a **module**, and official content uses the same format as mods.

This file is the lean operating guide: the pillars, the architecture in brief, the working rules, and the
commands. **Detail lives in `docs/`** — read the linked doc before designing or touching that area.

## Current status

- **SimCore** (headless C++ lib): working. Core, benchmark, C++ module loader, binary save/load, near-camera
  spatial index all done (1M citizens: 22 MB, ~5 ms/simulated hour on a 2-vCPU cloud box; 10M runs too).
  Remaining next step: parallel decision pass. See `SimCore/README.md`.
- **Unreal prototype** (`CityBuilder/`): bridge + ticking subsystem, Cities:Skylines-style camera, grey-box
  buildings + citizen dots (near-camera LOD, Lumen/RT off for fps), Phase 1 app flow (menu + save/load),
  inspector-by-behavior, zoning paint, road draw + render, and UI framework slices 1–4
  (named bindings/commands, tool registry, inspector sections, data-map overlays). See `docs/unreal-prototype-plan.md`.
- **In flight:** road tool → SimCore road graph + commutes on the drawn network; UI slice 5 = Debug module
  (Dear ImGui, needs install approval); Niagara 2D citizen sprites.

## Design pillars (the point of the game)

Fix what players hate about current city builders:

1. **Performance and scale.** Smooth on mid-range PCs. **1M real citizens** first, architecture scaling toward 10M.
   Never trade realism for scale by faking people.
2. **No fake population (the SimCity 2013 lesson).** Every citizen has a persistent home, job, schedule, data.
   Simplify *how often/how detailed* a citizen updates, never *whether they exist*. Zoomed-out never lies to zoomed-in.
3. **Traffic that makes sense.** Congestion spills to alternate routes; no city-wide gridlock from dumb lane choices.
4. **Transparent economy.** Every failure explainable in plain language via an inspector. No mystery death waves.
5. **Less micromanagement.** Smart districts with policies; utilities via network propagation, not pixel-perfect pipes.
6. **A city that stays alive.** Citizen data feeds factions, politics, emergent events; mid-game the city can become
   the **national capital** (parliament, national laws, hosted events).
7. **Modular and moddable to the core.** Any module can be removed and the game still runs.

## Architecture in brief

```
 Modules (data + Lua + optional official C++)   <- content: roads, power, police, economy...
        │ register behaviors, services, networks, columns, tools
 SimCore (plain C++, no Unreal)                 <- mechanisms: engine, citizens, networks
        │ read-only state snapshots / change lists
 Unreal layer (UE5 C++)                          <- "dumb renderer": visuals, camera, input, UI
```

Three rules that must never break:
- **SimCore has zero Unreal includes.** Standard C++20; the bridge converts. The core provides *mechanisms*, modules
  provide *content* — if you're about to write "police"/"power"/"tax" in SimCore, it belongs in a module.
- **The Unreal layer owns no game state.** It reads SimCore and sends commands; it never writes simulation data.
- **Modules never call each other.** They talk only through what SimCore and other modules *provide*.

**The zero-module test:** the game must boot with only Core into an empty map with a working camera and editor.
If it doesn't, the core secretly depends on a module. Never break this.

Full three-layer design, the core-vs-module split, the module catalog and the repo layout: **`docs/architecture.md`**.

## UI (a first-class focus)

One framework, **core-owned**, that every module — **SimCore included** — hooks into: the UI owns no game data, it
reads **named bindings** (`Core.sim.population`) and sends **named commands** (`Core.time.setSpeed`); modules declare
UI in their manifest; panels are data; the inspector shows one section per behavior. Player UI is UMG + Common UI;
debug UI is Dear ImGui, and the debug tools are themselves a module. Full design: **`docs/ui.md`**.

## Working rules for Claude

- **Research Cities: Skylines first — before building anything.** Before you design or implement *any* feature or
  system (camera, UI, roads, zoning, traffic, economy, water, save files, notifications…), first study how
  **Cities: Skylines 1 and 2** did it (and, where useful, SimCity, Factorio, RimWorld, Workers & Resources,
  Transport Fever). Public sources only — dev diaries, wikis, modding docs, modders' write-ups, GDC talks; never
  decompile their games or copy code/assets. Write a short note in `docs/research/<system>.md` (what they do, what
  went wrong, takeaways for us, sources), then build. Learn ideas, not implementations.
- **Keep SimCore free of module concepts.** If a module seems to need a new core service, propose it and explain why
  it is generic before adding it.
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
  (e.g. `Roads: citizens commute along road network`). **Always commit on a branch, never main.** Don't commit
  Unreal's `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`.
- **Be honest about limits:** don't claim performance or capabilities that haven't been measured.
- **When using the Unreal MCP plugin** (experimental, UE 5.8): make sure work is committed before editor-driving
  changes; prefer code and data files over editor-only changes when either would work.
- **Ask before:** downloading or installing anything (state what/why, download + install size, exact full path, how
  to uninstall; wait for a yes; record in `docs/INSTALLED.md` — see `docs/disk-and-install.md`), adding a
  dependency/library, changing the module format, moving something between core and modules, or any large refactor.

## Commands

```
pip install jsonschema
python tools/validate.py                  # validate all modules
python tools/validate.py --core-only      # zero-module boot test (data side)
python tools/validate.py --disable Crime  # simulate removing a module
python tools/validate.py --skip-assets    # while meshes/icons don't exist yet
python tools/validate.py --strict         # warnings fail too
python tools/validate.py --player-build   # without debugOnly modules (Debug)
```

SimCore (run from `SimCore/`, always Release for benchmarks):
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build/simcore_tests                               # must pass before claiming anything works
build/simcore_bench --citizens 1000000 --days 7   # report before/after numbers for hot-path changes
```
Unreal build commands: TBD.

## Detailed docs

- [docs/architecture.md](docs/architecture.md) — three layers, core vs modules, module catalog, repo layout
- [docs/simcore.md](docs/simcore.md) — simulation principles (SoA, schedules, LOD, traffic, determinism) + hooks to design in now
- [docs/rendering.md](docs/rendering.md) — rendering performance, asset budgets, hardware targets, prototype notes
- [docs/module-format.md](docs/module-format.md) — module format v1 + localization
- [docs/ui.md](docs/ui.md) — the UI framework in full
- [docs/disk-and-install.md](docs/disk-and-install.md) — install rule, storage budget, keeping downloads small
- [docs/roadmap.md](docs/roadmap.md) — the full roadmap and parked ideas
- [docs/future-design.md](docs/future-design.md) — online features, regions & military, map generation (all post-core)
- [docs/decisions.md](docs/decisions.md) — the decisions log
- [docs/unreal-prototype-plan.md](docs/unreal-prototype-plan.md) — phased Unreal build order
- [docs/research/](docs/research/) — Cities: Skylines studies written before building (ui, roads, …)
- `README.md`, `SimCore/README.md` — module format reference and the SimCore core

Platforms: **PC only — Windows, macOS, Linux from one codebase; no consoles** (decided). Mouse+keyboard first.
Store features (achievements, cloud saves) go through an abstraction; game code never calls Steamworks/GDK directly.
