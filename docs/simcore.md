# Simulation principles (SimCore)

Detail split out of CLAUDE.md. See also `SimCore/README.md` for results and status.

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
  by SimCore). This makes bugs reproducible.
- **Agent spawning near points of interest: anchors + retained list.** When a citizen spawns as a full agent, it gets
  an *anchor* from the timetable simulation (where its schedule says it should be), projected onto the pedestrian/road
  graph if travelling or into its actual building if at home/work. Agents navigate to anchors (local navmesh for short
  distances, network graph for long). Agents still close to a point of interest stay *retained* even if their anchor
  moves away, so nobody pops out of existence on screen. The "who is near" query runs on a background thread at a
  lower rate, not every frame. (Prior art: Vuntra City devlog, 1M persistent NPCs in UE5.)
- **GPU is for drawing, not deciding.** The authoritative simulation stays on the CPU (decisions need the data; GPU
  readback is slow). Zoomed out, citizen positions can be uploaded each frame and drawn as dots/density with Niagara.
- **Memory budget:** roughly 100–200 bytes per citizen at 1M citizens. Track it in the benchmark.

## Hooks to design in now (cheap now, expensive to retrofit)

These enable late features (see docs/roadmap.md "parked") without building them yet:
1. **Buildings are lists of parts** (one part for now) whose behaviors sum → modular buildings with snap nodes later.
2. **Building state machine** (planned → under construction phases → operational → damaged/abandoned) → construction
   phases, disasters, fire.
3. **Render bridge speaks in detail levels** ("show building X at LOD n"), never hardcodes how it is drawn → Nanite,
   instancing or impostors can be swapped in after profiling.
4. **Simulation LOD centres on points of interest**, not camera height → main camera, followed citizen and a future
   first-person camera all request full detail the same way.
5. **Map format reserves water layers** (water height, pollution) → coarse grid water simulation later.
