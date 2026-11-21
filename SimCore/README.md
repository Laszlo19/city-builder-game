# SimCore

Headless city simulation core: plain C++20, no Unreal, no module-specific concepts. Unreal will later
compile this same code through a thin bridge module and act as the renderer.

## Build and run

Needs CMake 3.20+ and a C++20 compiler (Visual Studio 2022, GCC 11+ or Clang 14+).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build/simcore_tests                     # Windows (Visual Studio): build\Release\simcore_tests.exe
build/simcore_bench --citizens 1000000 --days 7
build/simcore_bench --citizens 10000000 --days 2
build/simcore_bench --core-only         # no module columns
build/simcore_bench --threads 1         # compare scaling
```

Always benchmark a **Release** build. Debug builds are 10-50x slower and the numbers mean nothing.

## What is simulated

Every citizen is real: persistent home, job, schedule and identity (index + generation).

- **City:** a 20x20 km map, 32x32 zones, homes and workplaces generated from a density map
  (one big centre, four sub-centres). Building counts scale with the population.
- **Citizens** (structure of arrays, 18 bytes each): age, generation, home, job, departure time,
  commute minutes, work length. Names cost 0 bytes; they can be generated from id + seed.
- **Module columns:** stand-ins for the Education module (`education`) and Economy (`wealth`),
  1 byte each, registered through the same `System` interface real modules will use.
- **Schedules instead of ticking:** a citizen's position at any minute is computed from
  home/job/departure/commute (`positionAt`). Nobody is updated just because time passes.
- **Daily decisions, time-sliced:** each simulated hour, 1/24 of the population gets its daily pass:
  life cycle (death; the slot is reused by a newborn with a new generation), retirement, job search
  for the unemployed, job changes (~every 3 years), moving house (~every 8 years, near the job),
  and re-routing on current traffic.
- **Job matching:** ring search outwards from home over zones that have free jobs, respecting the
  education requirement if the education column exists.
- **Traffic:** zone-level road graph (arterials + faster highway rows/columns), shortest paths from
  every zone, all commutes assigned to roads each night, BPR congestion curve with smoothing, results
  cached as a zone-to-zone travel-time table that schedules read.
- **Determinism:** same seed produces the same state regardless of thread count (tested).

## Modules and saving

- **Module loader** (`modules.h`): the runtime counterpart of `tools/validate.py`, in plain C++20. It
  discovers modules (folder or in-memory source; `.zip` later), resolves dependencies the way the game
  loads them (cascade-disable on missing deps, Core required, topological order with cycle detection),
  registers what each module `provides`, and loads buildings/segments with the same graceful degradation
  the validator checks (content needing a missing module is kept as a placeholder, unknown resources/coverage
  are ignored). A test loads the real `Modules/` folder and checks it produces the same load order and counts
  as the validator. It reads JSON through a small hand-rolled parser (`json.h`), so SimCore stays dependency-free.
- **Save / load** (`Simulation::save`/`load`, `saveToFile`/`loadFromFile`): binary, little-endian, PC-only.
  Only authoritative state is written — config, clock, buildings, citizens, module columns and the traffic
  congestion state; everything derivable (per-zone lists, free-slot counters, the education column index) is
  rebuilt on load. A loaded sim continues bit-identically to the original (tested by stepping both forward and
  comparing state hashes). Modules re-bind to restored columns in `System::onLoad`. *Next:* per-module binary
  save sections with length framing, so a missing module's section is skipped (per-citizen module data already
  persists generically through the Columns section).

## First results (cloud VM: 2 vCPUs of a 2.1 GHz Intel Xeon, 7 GB RAM)

| Citizens | Memory | Generation | Simulated hour (avg) | Nightly traffic | Near-camera query |
|---:|---:|---:|---:|---:|---:|
| 1M | 22 MB | 0.9 s | 5.3 ms | 71 ms | 6 ms |
| 2.5M | 52 MB | 2.1 s | 12.5 ms | 76 ms | 21 ms |
| 5M | 102 MB | 4.4 s | 27 ms | 105 ms | 52 ms |
| 10M | 203 MB | 9.8 s | 56 ms | 135 ms | 73 ms |

At 1M, running at fast speed (1 simulated hour per real second) costs about 8 ms of CPU per real
second, under 1% of one core. Even 10M fits comfortably. A desktop CPU should be faster.
Re-run on your own PC for real numbers.

The traffic results at 2.5M+ show gridlock (trips 3-5x slower). That's the test city, not the code:
the road network doesn't grow with the population. In the game, players build roads.

## Known limitations / next steps

- The daily decision pass runs on one thread (it changes shared occupancy). Next: "decide in parallel,
  apply in one pass", or partition by district.
- The near-camera query has a spatial index (`NearIndex`): a uniform grid that buckets citizens by their
  position at a chosen minute, so a small-radius query touches only nearby cells. Exact for the build
  minute; the caller rebuilds it at the background "who is near" rate. Full scan stays as the reference.
- Commuting positions interpolate in a straight line between buildings. Real routes come with the
  Roads module and full agents use anchors (see CLAUDE.md).
- The hour's decision work should be spread over the frames of that hour inside the game (e.g. 1M at
  60 fps and 1 sim-hour per second is under 0.1 ms per frame).
- Births only replace deaths (stable population); households, migration and growth come with Zoning.
- Traffic is car-only and zone-level; public transport and road-level detail come later.
