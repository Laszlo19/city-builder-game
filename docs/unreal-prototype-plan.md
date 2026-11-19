# Unreal prototype plan

**Purpose.** The build order for the first Unreal project: a runnable prototype plus a rendering
stress test. Scope is exactly what CLAUDE.md §9.3 ("Unreal bridge, ugly on purpose") plus the start of
§9.4 (first vertical slices) call for — main menu, loading, save/load, a blank map, basic road and
zoning tools with placeholders, a very basic economy. Each step keeps the game runnable.

See also `assets-and-memory.md` (streaming/LOD decisions this plan depends on) and CLAUDE.md §3
(architecture), §4a (stress test), §4b (hooks to design in now).

---

## Ground rules

- **SimCore stays the authoritative state.** The Unreal layer owns no game state: it reads snapshots,
  spawns/pools visuals near the camera, and sends player actions back as commands. No Unreal includes
  leak into SimCore; the `SimCoreBridge` Unreal module compiles SimCore and converts at the boundary.
- **Already built in SimCore — plumbing, not new logic:**
  - **save/load** (binary, deterministic round-trip) → the Unreal save screen is wiring, not new code.
  - **C++ module loader** (parity with `tools/validate.py`) → the bridge loads modules and their
    buildings/segments the way the game will ship.
- **Placeholders are first-class.** Grey boxes, generic spline meshes and dots stand in for art the
  whole way through the prototype. Real art comes only after the stress test passes on both PCs.
- **Honor the §4b hooks from day one:** buildings are lists of parts; building state machine
  (planned → building → operational → damaged); render bridge speaks in LODs; sim-LOD centres on
  points of interest, not camera height; map format reserves water layers.

## Phase 0 — Bridge + camera (the "ugly" core)

Goal: watch the real 1M-citizen simulation move, in engine.

- `SimCoreBridge` Unreal module compiling SimCore; a subsystem owning one `sim::Simulation`, ticking
  `stepHour` at **pause / 1× / fast**, exposing read-only snapshots to the game thread.
- Flat 20 km plane map; city-builder **camera** (pan, zoom, rotate, edge-scroll).
- **Render bridge v0:** `HISM` (hierarchical instanced static mesh) grey boxes for buildings; instanced
  points / Niagara for citizen dots, positions from `positionAt` / `queryNear`.
- **Debug HUD:** population, clock (day/hour), fps, sim ms/hour.

*Done when:* the camera flies over a flat map with grey-box buildings and a moving dot-cloud of real
citizens, at controllable speed. First real milestone.

## Phase 1 — App flow + loading + save/load

Goal: a complete loop from menu to city and back.

- **Main menu** (New City / Load City / Quit; Settings stub). Minimal UMG.
- **Game states** MainMenu → Loading → InGame, with generate/load running **async off the game thread**
  so the UI never freezes (1M generation is ~1 s; 10M is ~10 s).
- **Save/load** wired to SimCore's blob + a small Unreal-side view-state (camera). Save slots; a saves
  folder. (SimCore already guarantees the deterministic round-trip.)

*Done when:* New City → play → Save → Quit to menu → Load restores the exact city and camera.

## Phase 2 — Asset streaming foundation (before the real stress test)

Goal: prove the memory story while assets are still placeholders.

- The **budgeted, evictable asset pool** + **residency by visibility** + **LOD switching** +
  **instancing**, even though "assets" are budget-sized placeholder boxes/textures (see
  `assets-and-memory.md` §3).
- Render bridge upgraded to request **LOD n** per building and to add/evict GPU resources as the camera
  moves, under a fixed memory budget.

*Done when:* flying across a large placeholder city holds a flat memory budget (LRU eviction visible in
stats), not a climbing one. This is the architectural gate; do it before stress testing or the test
just reproduces the CS1 preload mistake.

## Phase 3 — Minimal gameplay slice

Goal: it becomes a tiny city builder.

- **Road tool** — draw grid-snapped segments with a generic cross-section spline mesh; feed SimCore's
  network (Roads module) so commutes run on the drawn graph. Procedural intersections come later.
- **Zoning tool** — paint R/C/I; the Zoning module grows housing/jobs over time into placeholder
  buildings (building state machine: planned → building → operational).
- **Very basic economy** — treasury balance, build/upkeep costs, a trickle of tax income; enough to see
  money move (Economy module). Sandbox/unlimited-money still works with the module absent.
- **Basic UI** — build menu with **tabs sourced from modules**, a money readout, and a click-a-building
  **inspector** (pillar #4 transparency: show a building's data and why it is or isn't working). Start
  the inspector early — it is cheap and sets the design tone.

*Done when:* you can draw roads, zone land, watch placeholder buildings grow and citizens commute on
your roads, with money moving and a working inspector.

## Phase 4 — Rendering stress test (CLAUDE.md §4a)

Goal: find the real rendering ceiling on the developer's two PCs **before** any art investment.

- Thousands of placeholder buildings **at budget**, a few thousand **animated** citizens (vertex-
  animation-texture crowd; full skeletal only for the nearest few dozen), traffic visualization, a
  day/night cycle.
- Measure **fps and memory** on both PCs (min spec i5-8400/16 GB, dev i9-10850K/32 GB). Confirm the
  streaming budget holds and LOD/instancing/Nanite behave with runtime-loaded glTF.

*Done when:* both PCs hit their fps targets (30+ min / 60 dev at 1080p) at a realistic placeholder scale
**and** memory stays inside the asset budget. Only then do real art and the deeper §9.4 slices begin.

---

## Order logic

Phases 0–2 are the architecture that cannot be retrofitted (bridge, streaming, LOD). Phase 3 makes it a
game. The stress test is Phase 4, *after* streaming + LOD exist — testing fps/memory with everything
preloaded would reproduce the CS1 mistake and teach us nothing.

## Decisions / open

| Item | Decision |
|---|---|
| Bridge pattern | `SimCoreBridge` Unreal module compiles SimCore; subsystem ticks it; convert at the boundary |
| Save/load | Reuse SimCore's binary save; Unreal adds only view-state |
| Placeholders | Grey boxes / spline meshes / dots until the stress test passes |
| Stress test timing | After streaming + LOD (Phase 2), before real art |
| Open | Exact Phase 3 scope tweaks; whether day/night lands in Phase 3 or 4 |
