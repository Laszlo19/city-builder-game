# Cities: Skylines 1 — implementation study (for inspiration)

**Purpose.** Learn *what* systems CS1 has and *how* they are shaped, as inspiration for our own
independent implementation. This records **ideas, mechanisms and data layouts** (facts, not copyrightable),
in our own words.

**Clean-room note.** No CS1 source is copied into this repo, and SimCore stays an independent implementation.
Copyright protects CS1's actual code (expression); it does not protect ideas, algorithms, data-layout facts or
"what features exist". We take the latter only. Field/class names below are referenced as facts to point at a
mechanism, never as copied code. Studying CS1 is fine; our code must not reproduce theirs.

**Source.** `Assembly-CSharp.dll` (6.4 MB, the game logic) from a local install, decompiled read-only with
`ilspycmd` into a scratch folder. 1,164 types. Not redistributed; not in the repo.

---

## TL;DR — what maps to our design

| CS1 mechanism | Our equivalent | Verdict |
|---|---|---|
| 1,048,576-citizen hard cap, array-of-structs, ~25 B each | SimCore SoA, ~18 B, 1M→10M | We already match/exceed their ceiling |
| Bucketed simulation step (256 citizens/frame) | Our time-slicing (1/24 pop per sim-hour) | Same idea; validates the approach |
| Only *travelling* citizens get a moving agent (≤65,536) | Near-camera full agents + anchors/retained | Theirs is activity-gated, ours camera-gated — **combine both** |
| `NetInfo` = lanes[] with per-lane speed/dir/type; mesh tiled every 64 u | `segment.schema.json` (lanes, speed, width, mesh.profile) | Validates our schema; richer per-lane detail is a future step |
| Lane-based A* + compact ref-counted `PathUnit` chains | Zone-pair route cache | Different trade-off; borrow "shareable compact paths" |
| Coverage = "immaterial resource" grid fields | `Coverage` behavior + data-map overlays | Same concept; **we make the types modular, they hardcode them** |
| `ItemClass` (service/subService/level), 182 hardcoded classes | Modular behaviors/resources/coverageTypes | Our moddability differentiator — they need Harmony to extend |
| One cash pool + tax rate per ItemClass × district policy | Treasury (balance+log) + Economy module | Keep tax in a module, not the core |
| ~281 `*AI` classes, one per building/vehicle kind | Core dispatch + behaviors; content in modules | We generalize what they duplicated |

---

## 1. Citizen data model

A `Citizen` is a **struct in a flat array** (array-of-structs), roughly 24–26 bytes:

- `m_flags` (32 bits) packs a lot: wealth (2b), current location (2b), unemployment duration (3b),
  health status, and boolean states (Sick, Dead, Student, Criminal, Arrested, Evacuating, NeedGoods,
  NoWater/NoSewage/NoElectricity, education levels 1–3…).
- `ushort` references to **home / work / visit / hotel** buildings, current **vehicle**, **parked vehicle**,
  and the active moving **instance**; `m_age` (ushort), plus bytes for health, wellbeing, family, job title,
  tourist type.

Enums worth stealing as a taxonomy: `Education {Uneducated, OneSchool, TwoSchools, ThreeSchools}`,
`Wealth {Low,Medium,High}`, `AgeGroup {Child,Teen,Young,Adult,Senior}` (14 finer "age phases"),
`Health` (6 levels), `Wellbeing`/`Happiness` (5 levels), `Location {Home,Work,Visit,Moving,Hotel}`.

**Takeaway.** Confirms our "every citizen is real data, tiny footprint" pillar. The `ushort` building refs are
why CS1 is capped at ~65k buildings — we should use wider handles if we want more. Our SoA (one array per field)
is better than their AoS for cache locality on systems that touch one field; keep it.

## 2. Time-slicing: the bucketed simulation step

The famous trick. Each simulation frame processes a *slice*, not everyone:

- **Citizens:** `bucket = frameIndex & 0xFFF` (0–4095); process citizens `[bucket*256 .. bucket*256+255]`.
  So **256 citizens per frame**, and the whole population (4096 × 256 = **1,048,576**) gets one "daily"
  decision pass every 4096 frames. That 2²⁰ is exactly the citizen cap.
- **CitizenUnits** (household/workplace slots, ≤5 citizens each, linked lists inside buildings): 128/frame,
  full sweep every 4096 frames (524,288 units).
- **Moving instances:** `bucket = frameIndex & 0xF` (0–15); 4096 per frame, full sweep every **16 frames** —
  i.e. active travellers are updated ~256× more often than idle citizens. Cap 16 × 4096 = **65,536** concurrent
  movers.
- Day clock: `DAYTIME_FRAMES = 65536` frames per in-game day; other cadences `SIMULATION_WEEK_FRAMES = 4096`,
  `SIMULATION_DAY_FRAMES = 585`.

**Takeaway.** This is the same engine idea as our time-slicing, with concrete numbers. Two things to adopt:
(1) a fixed **per-frame citizen budget** with round-robin buckets is simpler than our "1/24 per sim-hour" and
worth considering for the Unreal tick; (2) **idle vs active split** — idle citizens are cheap state, only
travellers pay for movement. Our LOD is camera-based; theirs is activity-based. **Do both:** a citizen is a
full agent if it is *either* near the camera *or* actively travelling.

## 3. Active-agent / LOD model

A citizen's `Location` is one of Home/Work/Visit/Moving/Hotel. Only **Moving** citizens get a
`CitizenInstance` (a position, a path, physics LOD). Idle citizens have **no position at all** — they are
"inside building X". When a trip starts, an instance is spawned and a path requested; when it ends, the
instance is released.

**Takeaway.** Exactly our "position computed from schedule, agents spawned only when needed" principle. CS1
never stores a position for someone sitting at home — neither should we. Our anchor + retained-list design is
the camera-driven version of the same thing; CS1's instance cap (65,536) is a useful sanity number for how many
moving agents a frame can afford.

## 4. Network / lane model — validates `segment.schema.json`

A road *type* is a `NetInfo` with:

- `m_halfWidth` (road width), `m_segmentLength = 64` (**geometry is tiled every 64 units along the spline** —
  our "mesh.profile tiled along the curve"), `m_averageVehicleLaneSpeed`, `m_maxTurnAngle`, `m_hasPedestrianLanes`.
- `m_lanes[]` — an array of **per-lane** specs, each with: `m_position` (offset across the width), `m_width`,
  `m_verticalOffset`, `m_speedLimit`, `m_direction` (Forward/Backward/Both/Avoid), `m_laneType`
  (Vehicle / Pedestrian / Parking / Stop / …), `m_vehicleType` (Car/Tram/Train/Metro/Ship/Plane/Bicycle…),
  and `m_similarLaneIndex/Count` to group parallel lanes.

**Takeaway.** Our v1 segment schema (aggregate `lanes` + `speedLimit` + `capacityPerLane` + `carries`) is a sound
simplification of this. CS1 shows the natural **future direction**: a `lanes[]` array where each lane has its own
direction, speed, type and vehicle class — that is how you get bus lanes, bike lanes, parking, tram tracks and
sidewalks on one road. Also note **CS1 has no explicit capacity field**: capacity is emergent from simulating
individual vehicles. We chose an explicit `capacityPerLane` because our traffic is a zone-level BPR flow model,
not per-vehicle. Keep that difference deliberate and documented.

## 5. Pathfinding and path storage

- **Lane-based A\*** over the lane graph, constrained by vehicle type and lane type, run on worker threads via a
  request queue with flags (Queued/Calculating/Ready/Failed).
- A finished route is stored as a chain of **`PathUnit`** structs: each holds up to **12 positions**
  (segment + lane + offset, a few bytes each) and a `m_nextPathUnit` link; `m_referenceCount` lets identical
  paths be **shared** between agents.

**Takeaway.** Compact, ref-counted, shareable path storage is a good pattern if we ever store per-agent routes.
Our current plan (cache routes per origin/destination **zone pair**, not per agent) is coarser and cheaper and
fits 1M+ better — keep it, but borrow the "compact + shared" idea for the near-camera agents that do need real
lane-level paths.

## 6. Coverage = "immaterial resources" (grid fields)

Services don't query buildings directly; they write into **grid fields** that decay over distance, and buildings
read the field at their cell. The field set (one enum): HealthCare, FireDepartment, PoliceDepartment,
Education (Elementary/HighSchool/University/Library), DeathCare, PublicTransport, NoisePollution, CrimeRate,
Health, Wellbeing, Density, Entertainment, LandValue, Attractiveness, FireHazard, Abandonment, PostService,
ChildCare, ElderCare, RadioCoverage, DisasterCoverage, TourCoverage, TaxBonus, Shopping/Business/Sightseeing/Nature.

**Takeaway.** This *is* our `Coverage` behavior + data-map overlays: a propagated field a building emits and
another consumes. The difference is the key one for us — **CS1 hardcodes every field in one enum; we make
coverage types modular** (`provides.coverageTypes`), so a mod can add a new one without touching the core. The
enum above is also a ready-made **catalog of coverage layers** for our Data Maps panel.

## 7. The `ItemClass` taxonomy — what we deliberately *don't* copy

CS1's central abstraction is **`ItemClass` = (service, subService, level)**. Every building, citizen, vehicle and
lane carries one, and economy/zoning/coverage all switch on it. There are **182 hardcoded classes**
(140 private + 42 public).

**Takeaway.** This monolithic enum is the single biggest moddability limiter in CS1 — adding a new industry or
service means patching core enums (the modding scene does this with Harmony runtime patches). Our module format
is the deliberate opposite: **behaviors, resources, coverage types, network types and citizen columns are all
registered by modules.** This is our headline differentiator; the study reinforces that we should never grow a
central hardcoded "type of everything" enum in the core.

## 8. Economy

- A single city cash pool (`m_cashAmount`, 64-bit), up to **3 loans**, bailouts.
- **Tax rate is per `ItemClass` (service/subService/level), modified by per-district Taxation policies.**
- Internal accounting uses an income/expense resource ledger (`AddResource`/`FetchResource`).

**Takeaway.** Matches our split: the **core treasury is just a balance + transaction log**; the *rules* (tax
rates, demand, budgets) live in the **Economy module**. Per-building-class, per-district tax is a good model to
reproduce in that module. Loans/bailouts are cheap features to add later.

## 9. Districts & policies

Policies are grouped: **industry specializations** (Forest/Farming/Oil/Ore), **commercial** (Leisure/Tourist/
Organic), **zoning styles** (self-sufficient, hi-tech, wall-to-wall), and a long **services** list of toggles
(PowerSaving, Recycling, SmokingBan, PetBan, EducationBoost, FreeTransport, SmokeDetectors, ExtraInsulation,
HelicopterPriority, ParkMaintenanceBoost, FreeWifi…), plus **taxation** policies. Applied city-wide or per
district.

**Takeaway.** Direct inspiration for our **Districts** module (policies/administration/politics per district).
The policy list is a feature menu to draw from.

## 10. Dispatch & services

Service buildings answer building "problems" by dispatching vehicles: fire → fire truck/copter, crime → police
car/copter, sick → ambulance/copter, dead → hearse, garbage → garbage truck, mail → post van, etc. CS1
implements these as **~281 separate `*AI` classes** (one per building and vehicle kind).

**Takeaway.** Strong validation of our plan to have **one core logistics + one core dispatch service** instead of
N bespoke systems — "a building raises a request, a service answers with a vehicle" is the same problem for fire
trucks, ambulances, hearses, garbage trucks and mail. CS1's 281 AI classes are a lot of duplicated code we avoid
by generalizing; modules supply the *content* (what moves, who answers), the core supplies the mechanism.

---

## 11. Feature catalog (breadth reference for our module roadmap)

From the building/vehicle AI set (base game + DLCs), the shipped feature surface:

- **Transport modes:** car/truck, bus, trolleybus, tram, metro, train, monorail, cable car, ferry/ship, taxi,
  bicycle, aircraft (passenger & cargo), blimp, helicopter.
- **Cargo/logistics:** cargo truck/train/ship/plane, cargo harbors/stations, warehouses, international trade.
- **City services:** healthcare (+ hospitals, child/elder care), deathcare/cemetery, fire (+ watch towers, forest
  fire), police (+ prisons), education (elementary→university, library, campus), garbage/landfill/recycling,
  water/sewage/water treatment, power (coal/oil/solar/wind/hydro dam/fusion), post.
- **Economy/industry:** zoned residential/commercial/office/industrial; specialized industries
  (forest/farming/oil/ore) with production chains and a main-building + extractors + processing model.
- **Leisure/tourism:** parks (park gates/areas/maintenance), tourism, monuments, unique buildings, campus/academic.
- **World systems:** districts & policies, disasters (+ response buildings/vehicles, shelters, radio/warning),
  day/night, weather, water simulation.

Our `Modules/` catalog already mirrors most of this. Gaps worth noting as future modules: **airports/aviation,
cargo logistics depth, campus/academic, park areas/gates, cable car/ferry micro-transport.**

---

## 12. Pitfalls to avoid (CS1 and the CS2 post-mortems)

- **Hardcoded central enums** (`ItemClass`, the coverage enum, vehicle types) → modders need runtime patching.
  Our module registries exist precisely to avoid this; don't regress toward a core "type of everything".
- **16-bit handles** cap buildings at ~65k and citizens at ~1M. If we want headroom, size our handles up front.
- **CS2's over-detailed citizens** (full per-citizen detail even at distance) tanked GPU performance. This is
  already called out in CLAUDE.md §4a — our LOD/impostor/VAT plan is the fix. The activity-based split in §2–3
  above is how CS1 kept the *simulation* cheap; the *rendering* is the separate risk.
- **One-AI-class-per-thing** is a maintenance sink; prefer composition (behaviors) + one dispatch/logistics core.

---

## 13. Concrete next-step ideas this study surfaced (not commitments)

1. **Activity-based LOD tier** in SimCore alongside camera-based: a travelling citizen is a full agent even when
   off-screen; an idle citizen never has a position. (Hooks into our anchor/retained design.)
2. **Per-lane segment detail (v2):** evolve `segment.schema.json` toward a `lanes[]` array (position, direction,
   speed, laneType, vehicleType) to express bus/bike/tram/parking/sidewalk lanes. v1 aggregate stays the default.
3. **Coverage as decaying grid fields** when we build the Coverage service — with the CS1 field list as the
   starting catalog for Data Maps overlays, but each layer provided by a module.
4. **Per-class × per-district taxation** in the Economy module; **treasury stays balance+log** in core.
5. **Generalized dispatch** proven worthwhile: resist per-vehicle bespoke systems.
6. **Round-robin per-frame citizen budget** as the Unreal-side scheduling model (256/frame style), measured
   against our current "1/24 per sim-hour".

---

# Deep dive (session 2): traffic, transfers, zoning

## 14. Pathfinding & traffic — and CS1's central flaw

**Routing.** An A\* over the **lane graph** (`PathFind`), run on worker threads via a flagged request queue
(Queued → Calculating → Ready/Failed). Each explored edge carries a `m_comparisonValue` (the A\* priority,
≈ time normalized by the longest possible path) and a separate `m_duration` (real travel time). The step cost is
roughly `segmentLength / laneSpeed`, filtered by vehicle type and lane type, with a **small per-lane random
multiplier** so not every car picks the identical route (CS1's version of spreading load).

**The flaw worth not copying.** `CalculateLaneSpeed` returns the lane's **static `m_speedLimit`** (plus a fixed
penalty for "avoid" directions). It does **not** read live congestion. Segments *do* track traffic
(`m_trafficBuffer` accumulates as cars pass, smoothed into `m_trafficDensity`), but that density only feeds the
info-view colouring and spawn logic — **never the routing cost.** So congestion is purely *emergent* from cars
physically queuing on lanes (they can't overtake), and **cars never reroute around a jam**. This is the root of
CS1's gridlock and why the community's #1 mod is a traffic manager (TM:PE).

**Takeaway — we already decided the fix.** CLAUDE.md §4 says routes are cached per zone-pair and *"road costs
periodically updated from congestion so traffic spills to alternatives, rerouting only a slice of commuters per
update."* That is exactly what CS1 lacks. SimCore's BPR curve makes travel time rise with volume/capacity and
feeds it back into routing — keep this; it is our answer to the single most-criticised part of CS1. Borrow from
CS1: the **tiny routing randomization** to avoid herd routes, and the **separate "comparison cost" vs "real
duration"** so the schedule reads true travel time while A\* optimises a normalized cost.

## 15. TransferManager — one matcher for *everything* (validates our logistics+dispatch core)

CS1's hidden backbone. A single system matches **offers** against **requests**:

- A **`TransferOffer`** = { an object (building/vehicle/citizen), a **Priority 0–7**, an **Amount**, a world
  position, flags (Active/Exclude/Unlimited) }.
- There are **124 `TransferReason` codes** in one enum. The *same* matcher handles, among others: Fire, Crime,
  Sick, Dead, Garbage, Collapsed, Snow, RoadMaintenance (service dispatch); Oil, Ore, Logs, Grain, Coal, Lumber,
  Goods, Food, Petrol (raw-material & goods logistics); Worker0–3, Student1–3 (labour supply by education);
  Family/Single/Partner (citizens seeking **homes**); Shopping, Entertainment (citizens seeking **destinations**);
  Bus, Tram, Metro, PassengerTrain/Ship/Plane, Taxi (transit demand); LeaveCity (emigration); and `*Move`
  variants for facility-to-facility hauling.
- **Matching** keeps, per reason, **8 priority buckets** of incoming and outgoing offers; it pairs them
  preferring higher priority and **nearer distance**. A fire station (outgoing *Fire*) answers a burning building
  (incoming *Fire*); a warehouse (outgoing *Goods*) answers a shop; an unemployed citizen (incoming *Worker2*)
  is matched to an office with a vacancy (outgoing *Worker2*).

**Takeaway.** This is overwhelming validation of our decision: *"one core logistics + one dispatch service — waste,
mail, goods, hearses, fire trucks are the same problem."* CS1 generalises even further than we planned — it runs
**job-matching, housing, shopping and transit demand through the same offer/request primitive.** Consider making
our core matching that general: a building/citizen **emits an offer or a request of some type, with a priority and
amount; the core matches by type + priority + travel time.** Our existing service registry (coverage, resources,
travel time) is adjacent; an offer/request matcher is the cleaner unifying mechanism under it.
**But keep the reason/type modular** — CS1's 124-value enum is the same rigidity as `ItemClass`; a mod can't add a
transfer reason without patching. In our version the transfer *type* should be a module-provided resource/service,
so Mail comes with the Communications module, Goods with Industry, etc., and the core matcher stays content-free.

## 16. Zoning, growth & demand

**Demand (the RCI bars).** `ZoneManager` holds three city-wide scalars — `m_residentialDemand`,
`m_commercialDemand`, `m_workplaceDemand` (0–100, start at 50) — plus smoothed "actual" versions. These drive
which empty zone cells spawn buildings. The inputs (unfilled jobs, vacant homes, unsold goods, education
mismatch, taxes) are folded into those three numbers.

**Growth & level-up.** Zoned buildings (`PrivateBuildingAI` → Residential/Commercial/Industrial/Office) have a
**level 1–5** (`m_level`) and a packed `m_levelUpProgress`. A building levels up when local conditions are good:
**land value**, resident/worker **happiness**, and **coverage** of services and (for commercial/office)
**average education** of nearby residents. Higher level ⇒ more homes/jobs (`CalculateHomeCount` scales with
level) and wealthier occupants; per-building consumption (power/water) and accumulation (sewage/garbage/mail/
income — the `Citizen.BehaviourData` counters) scale too. Growth is gated by **district policies**
(e.g. HighriseBan caps level 5). Each building feeds aggregated stats up to its **district**.

**Land value** is itself one of the coverage-grid fields (§6) — so zoning, services and the data-map overlays are
the same system: services raise land value, land value levels up buildings, which raise demand.

**Takeaway.** The model to adopt: **three smoothed RCI demand scalars**, **building levels 1–5** driven by a
**land-value field** + coverage + happiness, **district aggregation** of per-building data, growth gated by
**policies**. It maps cleanly onto our Zoning + Economy + Districts modules and the `Housing`/`Workplace`
behaviors (which should scale their counts with level). **One deliberate divergence:** CS1's demand is an opaque
number players distrust — our pillar #4 (transparent economy, an inspector that explains cause and effect) means
we must expose *why* demand is what it is (so-many unfilled jobs, so-many vacant homes, this tax, this education
gap), not just show a bar.
