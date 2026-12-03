# Roadmap

Detail split out of CLAUDE.md. CLAUDE.md keeps the current-status summary; this is the full plan. See also
`docs/unreal-prototype-plan.md` for the phased Unreal build order.

Build in **thin vertical slices**: each feature goes through every layer (SimCore service, module data, Unreal
visuals, basic UI) and the game stays runnable after every step. Never write large amounts of code that can't be run.

1. **Setup:** Unreal 5.8 C++ project, git + LFS, Unreal `.gitignore`, folder layout. **Done.**
2. **Headless SimCore + benchmark.** **Done** — core, benchmark, C++ module loader, binary save/load and the
   near-camera spatial index (see `SimCore/README.md`). Remaining next step: parallel decision pass.
3. **Unreal bridge, ugly on purpose:** a subsystem ticking SimCore, a flat plane map, city-builder camera, grey
   boxes for buildings, dots for citizens. **Done** (plus Phase 1 app flow, UI framework, zoning, road draw).
   Then the **rendering stress test** (docs/rendering.md) on both PCs. Detailed order: `docs/unreal-prototype-plan.md`.
4. **Vertical slices, in order:** Roads (commutes on the network) → Zoning/housing growth → Power and Water →
   **save/load** (early, before many systems exist) → Economy and Districts → logistics + Industry/Waste (first users
   of the logistics service) → dispatch + services (Fire, Police, Health, Deathcare, Education) → Day/Night, Weather →
   Tourism and visitors → Politics → Capital transition, events, megaprojects (Monuments, Space). The rest of the
   catalog slots in once the core service it needs exists.
5. **Map:** flat generated grid first; later 16-bit heightmap terrain and water. The map editor comes late, built on
   the same tool framework as the road tool.
6. **Later:** runtime glTF loading when modules need real meshes, real UI (debug panels until then), asset editor,
   Lua API, localization auto-fill tool, mod packaging tool.

**Ideas parked for later (not commitments)**, each with its hook from docs/simcore.md:
- modular buildings with typed snap nodes; add-on parts add behaviors (hospital + maternity wing), also cross-module
- construction phases with generic footprint-scaled scaffolding; optionally materials delivered via logistics
- far-distance impostors (only if Nanite + instancing profiling says so; generate during the asset cache step,
  night-window variant) — matters most for runtime-loaded glTF assets
- coarse height-based grid water simulation at sim speed: rivers, sea level, floods, dams, sewage pollution downstream
- "follow a citizen" camera first, then free first-person; challenges are visual (props, animation, close-up assets)
- mega-buildings/arcologies
