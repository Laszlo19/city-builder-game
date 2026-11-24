# UI framework

Detail split out of CLAUDE.md. Research behind it: `docs/research/ui.md`. Built so far (Unreal prototype):
`FUiFramework` (named bindings/commands, tool registry, inspector sections, overlays) + Slate HUD, menu,
inspector; see `CityBuilder/Source/CityBuilder/UiFramework.h`.

**UI is a first-class focus of this project, not an afterthought** — design and polish it as much as the
simulation. Research how **Cities: Skylines 1 and 2** build their UI (toolbars, info views, the building
inspector, notifications, the road tool) before designing ours; note findings in `docs/research/ui.md`.

Two UIs, one framework:
- **Player UI: UMG + Common UI** (both ship with Unreal) — toolbars, panels, inspector, menus.
- **Debug UI: Dear ImGui** (a free Unreal ImGui plugin in `Plugins/`; state size and location before
  installing, see docs/disk-and-install.md). Never shipped in player builds.

The UI framework is **core**, and every module — **SimCore included** — hooks into it:
- **The UI owns no game data.** Widgets read **named bindings** (`Module.path`, e.g. `Core.sim.population`,
  `Core.time.day`, `Economy.treasury.balance`) and send **named commands** (`Core.time.setSpeed`,
  `Roads.tool.activate`). SimCore's data and actions are surfaced as bindings/commands through the bridge,
  so the UI reads and drives the simulation generically (the same commands saves and future co-op use).
- **Modules declare their UI in the manifest** (`provides`): `tabs`/`tools` (build menu), `panels` (windows,
  inspector sections, HUD widgets), `overlays` (data-map layers), `notifications`. A module adds UI without
  the core knowing about it, and never by replacing the core UI (the CS2-at-launch lesson).
- **Panels are data** (`schemas/panel.schema.json`): a fixed set of widgets (text, stat, bar, graph, list,
  table, toggle, slider, button, tool-grid) the core draws consistently; Lua only for unusual cases.
- **Look (Cities: Skylines style).** The main menu is a full-width **black strip** across the middle
  (title + New / Load / Quit); the in-game HUD is a **black bottom bar**. Every tool, info view and
  control is a **round icon button**. Icons are **drop-in PNGs loaded at runtime by name** — a module
  names its icon in the manifest (`provides.tools[].icon`, e.g. `ui/tool_road.png`), and dropping that
  file in makes it appear with no rebuild; a missing file falls back to a generated placeholder so the
  game always runs. Prototype: `CityIcons.*` (loader), `SCityHud`/`SCityMenu`; names in
  `Modules/Core/ui/README.md`.
- **Inspector = one section per behavior.** Selecting a building shows a section from each behavior/module it
  has; each module explains its own part in plain language (the "transparent economy" pillar).

**Debug tools are a module** (`Modules/Debug`, `debugOnly: true`) that hooks into the main game UI like any
other module: sim stats, time controls, citizen inspector + follow, module list, cheats. The current
prototype's hand-written HUD/stat/speed/inspector widgets are to move here, driven by the framework.
`validate.py --player-build` checks the game loads without it.

Text always goes through localization keys (see docs/module-format.md).
