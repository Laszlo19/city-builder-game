# Module format (v1) + localization

Detail split out of CLAUDE.md. Defined in `schemas/`, checked by `tools/validate.py`. See `README.md` for the
full reference.

```
Modules/<Id>/
  manifest.json      id, version, dependencies, optionalDependencies, provides, logic
  buildings/*.json   one building per file
  ui/tabs.json       build-menu tabs; ui/*.png icons
  meshes/*.glb       glTF models (Blender), loaded at runtime
  localization/      en.json (source of truth) + other languages
  logic/*.lua        optional sandboxed scripts
```

Rules:
- All content ids are namespaced: everything in module `Police` starts with `Police.`
- `provides` may declare: `behaviors`, `coverageTypes`, `resources`, `networkTypes` (transport/distribution),
  `citizenColumns`, `tools`.
- Buildings are **compositions of behaviors** (e.g. Coverage + Workplace + Consumes); most mods need no code.
- **Cross-module content:** a module may add content *into* another module (e.g. `Mountain.PolicePost` appears in
  the Police tab and provides safety coverage). It keeps its own namespace, lists the target module in
  `optionalDependencies`, and marks the building `"requires": ["Police"]`. If Police is missing, only that building is
  skipped (in saves: placeholder). Additions only for now; patching/overriding another module's existing content is a
  later feature (limited merge patches with conflict reporting and load order), not arbitrary edits.
- **Placement rules** (optional) per building: `placement` with min/max slope, min/max elevation and required terrain
  tags (`coast`, `rock`…), only for buildings that genuinely need them (dam, beach bar, cable car). Themes such as
  Mountain are categories and tags, not placement rules.
- Graceful degradation, always:
  - missing required dependency → that module is disabled with a warning (cascades: no Crime → no Police)
  - resource/coverage/column nobody provides → that part is ignored, the building still works
  - content from a missing module in a save → replaced by a **core placeholder** (generic building box sized to the
    footprint, generic road, generic track…) that **keeps the original id and data**, keeps footprint and network
    connections, keeps housing and jobs, loses special behaviour, and is restored if the module comes back
- Logic tiers: SimCore systems (C++), heavy official systems (C++ packaged as modules), modder logic (**Lua**, sandboxed).
  Native code in downloaded mods is not allowed.
- Assets: **glTF/GLB + PNG loaded at runtime** (no Unreal Editor needed to mod), converted to an optimized binary cache
  on first load. Modders plug textures into a fixed set of core master materials; no custom shaders.
- Road/track/pipe segment schema exists: `schemas/segment.schema.json`, content in a module's `segments/`
  folder (speed, capacity, cross-section mesh tiled along the curve; kind-checked against the network type).
  Transport lanes come in two forms: an aggregate `lanes` count, or a per-lane `laneLayout` array (CS1-style:
  per-lane type/position/direction/vehicle class, for bus/bike/tram/parking/sidewalk lanes).
  Not designed yet: intersection/junction pieces, runtime spline-meshing, per-module save sections, the Lua API.

## Localization

- Strings are keys. Each module's `localization/en.json` is the source of truth.
- Format: `{ "LanguageCode", "LanguageName", "Author", "Translations": { key: text } }` with **ICU MessageFormat**
  named placeholders and plurals: `{jobs, plural, one{# officer} other{# officers}}`.
- If a player creates `ro.json` (or it's missing keys after an update), the game fills in missing keys with the English
  text **without touching existing translations**. Untranslated keys fall back to English.
- Hot reload of language files while the game runs.
- No hardcoded user-facing text anywhere in code.
