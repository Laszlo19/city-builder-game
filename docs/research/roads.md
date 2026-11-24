# Research: Roads & traffic — Cities: Skylines 1 & 2

How CS builds roads and routes traffic, what to copy and avoid, and what it means for our road tool and
SimCore network. Learn ideas only — no code/assets, no decompiling. Sources are a mix of official dev
diaries, a Game Developer deep dive, and community/modding docs; treat specifics as "best available".

## Road data model

- Roads are a graph of **nodes + segments + lanes**. Placing a road creates **nodes**; two nodes make a
  **segment**; a long road is split into several segments because of a **max segment length** and terrain
  following. **Lanes** belong to a segment; **lane changes happen at nodes**. Nodes are intersections, road
  ends, and transitions between road types.
- CS2 claims roads "no longer use nodes", but players still see lane changes at fixed points per segment, so
  hidden nodes very likely remain. The node/segment/lane model is the practical one either way.

## Road tool (UX)

- Draw by placing nodes: **straight**, **curve** (bezier), **freeform**, and **parallel** modes (parallel
  combines with the others for highway sets).
- **Snapping** makes it usable: snap to existing nodes/roads, angle snapping, grid. CS1 needed community mods
  (Precision Engineering: angle snapping + guidelines; Node Controller; Network Multitool) — i.e. snapping and
  guides are essential, not optional.
- **Elevation:** the road guide shows a numeric **slope angle**; negative elevation makes a **cut** then a
  **tunnel**, positive makes a **bridge**. Upgrade/replace tool swaps a whole road's type.

## Traffic / pathfinding

- **CS1's big mistake:** agents chose destinations by **straight-line proximity, ignoring the road network**,
  so traffic didn't reflect what you built. Path *scoring* within the network used congestion, speed limit and
  direction.
- **CS2 fixed routing:** agents path by a **cost** factoring **travel time, travel cost and the road network**;
  they **reroute on events** (accidents, emergency vehicles), **spread across lanes**, and do late merges to
  keep flow. A clear improvement over CS1.
- Known CS2 complaints: nodes spaced too tightly and lane changes happening too close to junctions.

## What went wrong (avoid)

- **CS1 straight-line destination choice** → traffic ignored the network. **We already avoid this**: SimCore
  routes on a graph with a zone-pair route cache and BPR congestion (CLAUDE.md §4). The road tool must feed
  that graph so commutes run on the drawn roads, never straight-line.
- **Road tool with no snapping/guides** is unusable → ship grid + node snapping and a guide readout early.
- **Over-tight nodes / lane churn** → keep sane minimum segment length and node spacing.

## Takeaways for our road tool

1. **Reuse the generic network system** (CLAUDE.md §3) for the graph: a drawn road = a chain of **nodes**
   joined by **segments**; segment types come from the existing `schemas/segment.schema.json` (speed,
   capacity, lanes). The **Roads module** owns road content; SimCore owns the graph/pathfinding.
2. **Network-aware routing from day one** (the CS1 lesson). Connect each building to its nearest road
   node/segment; commutes path over the drawn graph with our existing congestion costs. Replace/augment the
   current placeholder zone-grid graph with the player-drawn one.
3. **Draw tool = a registered UI tool** (our framework, slice 2): click a start node, click an end node →
   create node(s) + a segment, **snap to grid and to existing nodes**. Straight segments first; curves,
   parallel, elevation (bridges/tunnels) later.
4. **Build in slices, runnable each step:** (a) SimCore road graph: add/query nodes & segments, connect
   buildings; (b) `Roads.draw` tool that places straight segments with snapping, rendered as spline/box
   meshes; (c) route commutes on the drawn graph (swap the zone-grid placeholder); (d) later: curves,
   intersections, elevation, lanes, upgrade tool.
5. **Keep the inspector honest** (pillar #4): a road/segment inspector section showing length, capacity, and
   load, and why a commute is slow ("this road is at 140% capacity").

## Sources

- TM:PE — Nodes, Segments, Lanes (CS1 model): https://github.com/CitiesSkylinesMods/TMPE/wiki/Nodes,-Segments,-Lanes
- Game Developer — traffic systems deep dive (CS1): https://gamedeveloper.com/design/game-design-deep-dive-traffic-systems-in-i-cities-skylines-i-
- Paradox — CS2 Traffic AI: https://paradoxinteractive.com/games/cities-skylines-ii/features/traffic-ai
- Paradox — CS2 Road tools: https://paradoxinteractive.com/games/cities-skylines-ii/features/road-tools
- Dot Esports — CS2 traffic (cost factors): https://dotesports.com/general/news/best-ways-to-manage-traffic-in-cities-skylines-2
- Precision Engineering (CS1 road-tool mod): https://github.com/Simie/PrecisionEngineering
- CS2 "no nodes" player report: https://steamcommunity.com/app/949230/discussions/0/3877095833482036050
