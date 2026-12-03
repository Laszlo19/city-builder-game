# Handoff — paused 2026-12-03

Development is paused. **Everything is committed and pushed to GitHub**, so nothing here is needed to resume —
a fresh clone rebuilds. This note says where things stand and how to pick it back up.

Repo: https://github.com/Laszlo19/city-builder-game

## Where the work is (branches)

**Resume from `ui-cities-skylines-look`** — it is the most complete branch; it contains every commit below
linearly. All branches are pushed and in sync with origin.

| Branch | What it holds | Merged to `main`? |
|---|---|---|
| **`ui-cities-skylines-look`** ← **latest, resume here** | everything + CLAUDE.md sliced into `docs/`, CS-style UI (black menu strip + bottom bar, round icon buttons), UMG menu scaffolding (`WBP_CityMenu`), Figma UI guide | no |
| `unreal-simcore-bridge` | the Unreal prototype through the first CS-look UI commit | no (1 commit behind the branch above) |
| `unreal-project-setup` | the nested UE 5.8 C++ project skeleton | yes |
| `simcore-spatial-index` | SimCore near-camera spatial index | yes |
| `claude-md-late-game-design` | late-game design notes merged into docs | yes |
| `main` | everything through merged PR #8 (bridge). Local copy is a stale tracking ref; **origin/main is the source of truth** | — |

Note: local `main` shows "behind 31" — that's only because the local copy wasn't fast-forwarded; origin/main
is complete. To refresh it later: `git checkout main && git pull`.

## State of the project (what works)

- **SimCore** (`SimCore/`, headless C++20): core, benchmark, C++ module loader, binary save/load, near-camera
  spatial index. 1M citizens ≈ 22 MB, ~5 ms/simulated hour (2-vCPU cloud box); 10M runs. See `SimCore/README.md`.
- **Unreal prototype** (`CityBuilder/`, UE 5.8): SimCore bridge + ticking subsystem, Cities:Skylines-style camera,
  grey-box buildings + citizen dots (near-camera LOD, Lumen/RT off for fps), Phase 1 app flow (menu + save/load),
  inspector-by-behavior, zoning paint, road draw + render, UI framework slices 1–4, CS-look HUD + UMG menu scaffold.
- **Modules / validator** (`Modules/`, `tools/validate.py`): module format v1, validator passing.

## In flight / next steps (where to continue)

1. **Road tool** — SimCore road graph (nodes/segments), then route commutes on the drawn network (replacing the
   zone-grid placeholder). Then curves/intersections/elevation/lanes + a road inspector section.
2. **UI slice 5 — Debug module** (`Modules/Debug`, `debugOnly`): move the hand-written HUD/stat/speed/inspector
   widgets into it, driven by the framework. Needs the Dear ImGui plugin — **ask before installing** (see
   `docs/disk-and-install.md`).
3. **Niagara 2D citizen sprites** for the far/crowd LOD.
4. **SimCore:** parallel decision pass (the one remaining milestone-2 item).

## How to resume later

1. `git clone https://github.com/Laszlo19/city-builder-game.git` (or `git pull` in place).
2. `git checkout ui-cities-skylines-look`.
3. **SimCore:** from `SimCore/` run the CMake build + `simcore_tests` (see CLAUDE.md § Commands).
4. **Modules:** `python tools/validate.py` to confirm the data side.
5. **Unreal:** open `CityBuilder/CityBuilder.uproject`. The editor regenerates `Binaries/`, `Intermediate/`,
   `Saved/`, `DerivedDataCache/` and the `.vs/` cache on first open/build — this is normal and may take a while.
6. Read `CLAUDE.md` (lean guide) and the `docs/` it links, especially `docs/unreal-prototype-plan.md`.

## Cleanup done at pause

Deleted the regenerable Unreal build caches from `CityBuilder/` to free disk (~3.7 GB): `Binaries/`,
`Intermediate/`, `Saved/`, `DerivedDataCache/`, `.vs/`. All are gitignored and rebuild automatically on next
open — see step 5 above. The Unreal Engine itself and the source in git are untouched.
