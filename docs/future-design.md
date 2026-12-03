# Future design: online, regions & military, maps

Detail split out of CLAUDE.md. None of this is scheduled; it all comes after the core game works. Kept here
so the hooks that enable it aren't designed away.

## Online features

**Principle: offline-first. No feature may ever require being online to play** (the SimCity 2013 lesson:
always-online killed it). Online features are optional extras that fail gracefully, live behind the storefront
abstraction (see CLAUDE.md platforms), and are each a module or a thin core service where possible. Opt-in for
anything that sends data. No own servers until there's a real reason (cost, maintenance, privacy); prefer free
store services.

Candidates, roughly by value/cost:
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

## Regions and military (late game)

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

## Maps: hand-made and procedural

- **One map format** for both: height, water, terrain tags (coast, mountain, rock), underground resource deposits
  (for Mining/Oil). A generated map can be edited in the map editor afterwards.
- **Seeded generation** like Minecraft: same seed + settings + generator version → same map; seeds are shareable.
  Settings: mountains, water, resources, size.
- Technique: layered noise for terrain, erosion simulation, rivers following flow downhill, coastlines, deposits.
- **Generators are modules** (core provides the map framework and a generator interface), so modders can add
  islands, deserts, archipelagos…
- **Saves store the generated map data, not only the seed**, so improving a generator never changes existing saves.
- Maps are bounded (large, but with edges); region maps can be generated too.
