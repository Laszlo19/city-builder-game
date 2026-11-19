# Assets, install size and memory

**Purpose.** Decide, before the Unreal phase starts, how we (1) make and import assets in a
Cities: Skylines-shaped workflow, (2) stop the install size from exploding as the building library
grows, and (3) avoid Cities: Skylines 1's "load everything into RAM at startup" mistake. These are
cheap decisions now and expensive to retrofit once art and tooling exist.

See also `cs1-inspiration.md` (systems study) and `CLAUDE.md` §4a/§4b/§5 (asset budgets, hooks, module format).

---

## TL;DR

| Concern | Decision |
|---|---|
| CS asset compatibility | **Source-workflow compatible, not binary.** Our authoring = CS-shaped (mesh + known texture channels + footprint metadata). No `.crp` loading. |
| Why CS-shaped at all | So the *same* workflow makes our assets, lets CS creators onboard fast, and lets people bring **their own source assets**. A standalone `.crp` converter is personal-use, way later — not shipped, not a priority. |
| Install size | GPU-compressed/supercompressed cache + shared master materials + per-category budgets + parametric variation + separable content packs. |
| RAM | Sim and render assets are separate pools; render assets **stream by visibility within a fixed, evictable budget**. RAM scales with the viewport, not the city or the library. |
| Lock in now | Master-material channel layout as a CS-superset; shared-material-first workflow; budgeted/evictable asset pool with an LOD-only render bridge. |

---

## 1. Cities: Skylines asset compatibility

Two very different meanings; we pick the useful one.

**Binary compatibility (loading `.crp`) — rejected.** CS1/CS2 are Unity. A `.crp` (Colossal Raw
Package) is a Unity-serialized bundle tied to their shaders and Unity version. Loading it in Unreal
means reverse-engineering Unity's bundle format *and* reproducing CS shader semantics — fragile,
version-locked, and legally gray (their format; Workshop assets are not ours to redistribute).

**Source-workflow compatibility — adopted, and it is also just *our* workflow.** What a CS creator
actually authors is portable and standard:

- a **main mesh + a LOD mesh** (FBX/OBJ; we use glTF/GLB),
- a **known set of texture maps** — diffuse/albedo, normal, specular, illumination (night mask),
  alpha, and a color-variation mask,
- **metadata**: footprint, sub-meshes/props, LODs.

That is essentially our module building format already (glTF/GLB + PNG, fixed master materials,
`assetCategory`/`lods`/footprint in the building JSON). So:

- **We author our own assets this way.** The "CS importer" is not a special path — it is the normal
  asset pipeline. A creator who knows CS asset-making already knows ~90% of ours.
- **People can bring their own source assets** (ones they made/own) through the same pipeline.
- A **standalone converter** that reads CS packages and emits our format is a **personal-use,
  way-later maybe** — explicitly not a shipped feature and not on the critical path.

**Lock in now (retrofit-expensive):** design the **master-material channel layout and building
metadata as a superset of what a CS texture/asset set carries**. If our
albedo/normal/specular/illumination/alpha/color-mask channels can hold everything a CS set holds,
then importing a source asset (ours or a creator's) is a channel remap, not a redesign. Costs nothing
today; it is the whole point of being "CS-shaped."

**Honest limits.** "Compatible" means *our tools import source assets the creator owns or made.* We do
not bundle Colossal content, and bulk-converting Steam Workshop assets to redistribute is not OK. A
personal converter a user runs on their own files is fine.

## 2. Keeping install size from exploding

Buildings are the bulk. Most of the win is in **not storing unique textures per building**.

1. **GPU-compressed, supercompressed cache.** Source stays glTF+PNG; the first-load binary cache (see
   §5 of CLAUDE.md) stores textures as **BCn / KTX2 with Basis Universal supercompression** and
   **meshopt-compressed geometry**. Roughly 4–8× smaller on disk than raw PNG/FBX. Biggest single lever.
2. **Shared master materials + trim sheets + color variation — the default, not the exception.** Most
   buildings are brick/concrete/glass/trim with a tint. CS1's color-variation trick (one texture,
   per-instance tint + small mask) lets hundreds of buildings share a handful of textures. Our
   "modders plug into fixed master materials, no custom shaders" decision already points here; make the
   shared/atlas path the default and bespoke per-building textures the opt-in exception.
3. **Per-category texture budgets** — already in `Modules/Core/asset_budgets.json`, validator-enforced.
   A row house does not get 2K maps; landmarks can. Raise a budget only with stress-test numbers.
4. **Parametric variation over unique files.** Generate variety (color, scale, swappable parts — the
   "buildings are lists of parts" hook, §4b.1) from a few base meshes instead of thousands of unique
   ones. Many buildings, few assets.
5. **Content packs are separable.** The module system means the base game ships a lean official set;
   extra content is opt-in packs, not install bloat.

## 3. Memory — not repeating the CS1 startup load

CS1 loaded **every subscribed asset into RAM at startup**: minutes-long loads and 16–32 GB+ RAM for
heavy subscribers. Our architecture is built to avoid this; the point here is to *commit* to it.

- **Sim state and render assets are separate pools.** SimCore city state is tiny (22 MB for 1M
  citizens). Meshes/textures are a *separate*, streamed pool. **Asset RAM scales with what the camera
  sees, not with city size or library size.** A 500-asset and a 5000-asset library use nearly the same
  RAM.
- **Residency by visibility + LOD.** The render bridge speaks only in "show building X at LOD n." The
  asset streamer loads a building's GPU resources when near/visible, drops to shared LOD
  meshes/impostors/instanced boxes when far, and **evicts under memory pressure (LRU) within a fixed
  budget** we set (e.g. "N GB for building assets"). Never "preload everything."
- **Catalog resident, payload streamed.** All building *definitions* (small JSON) stay loaded; only
  their heavy GPU resources stream.
- **UE5 gives us the rest:** Virtual Texturing (only visible texels resident), Nanite (geometry streamed
  by visible detail), instancing (one RAM copy of repeated props).

**Lock in now:** the asset streamer owns a **budgeted, evictable** pool, and the render bridge only ever
requests **LODs** — never a shortcut to "load all at startup." The Phase 4 stress test (see
`unreal-prototype-plan.md`) measures memory, not just fps, to prove the budget holds.

---

## Decisions

| Decision | Choice | Why |
|---|---|---|
| CS binary (`.crp`) loading | No | Unity-serialized, shader/version-locked, legally gray |
| CS compatibility | Source-workflow; = our own authoring pipeline | Familiar to CS creators; lets people bring own source assets |
| `.crp`→our-format converter | Personal-use, way later; not shipped | Not on the critical path; our format is already CS-shaped |
| Master-material channels | Superset of a CS texture set, decided now | Makes any later import a remap, not a redesign |
| Texture strategy | Shared master materials + color variation by default | Cuts texture count/size the most |
| On-disk asset cache | BCn/KTX2 + Basis supercompression, meshopt geometry | 4–8× smaller than raw source |
| Asset memory model | Separate streamed pool, residency by visibility, fixed evictable budget | RAM follows the viewport, not the library — avoids the CS1 mistake |
