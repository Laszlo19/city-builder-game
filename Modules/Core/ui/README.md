# Core UI icons — drop-in convention

The in-game UI (the Cities-Skylines-style bottom bar) draws every tool, info view and control as a
**round icon button**. Each button loads its image from a PNG **by name**: drop the file in at the
path below and the game shows it on the next launch; if the file is missing, the UI draws a generated
placeholder (a coloured circle with the first letter of the label) so the game always runs.

This is the same rule the module format already uses: a module names its icon in its manifest
(`"icon": "ui/tool_road.png"`, relative to the module root). To add or change an icon, you only drop
in a file — no code, no rebuild, no cooking.

## Format

- **PNG**, square (e.g. 64×64 or 128×128), transparent background. Drawn ~26 px inside a 46 px circle.
- Light, single-colour / flat art reads best on the dark bar. The circle behind it is tinted by the
  module when the tool is active.

## Files the core prototype looks for (in `Modules/Core/ui/`)

| File                          | Button              |
|-------------------------------|---------------------|
| `tool_select.png`             | Select              |
| `tool_road.png`               | Road                |
| `tool_zone_residential.png`   | Residential zone    |
| `tool_zone_commercial.png`    | Commercial zone     |
| `tool_zone_industrial.png`    | Industrial zone     |
| `view_none.png`               | Clear info view     |
| `view_zones.png`              | Zones info view     |
| `app_save.png`                | Save                |
| `app_menu.png`                | Main menu           |
| `time_pause.png`              | Pause               |
| `time_play.png`               | 1× speed            |
| `time_fast.png`               | Fast speed          |

Other modules put their own icons under `Modules/<Module>/ui/` and name them in their manifest's
`provides.tools[].icon`. The loader resolves every path relative to the repo root.

> **Do not drop in art ripped from another game** (Cities: Skylines, etc.). It is copyrighted and
> cannot be committed or shipped. Use original or properly-licensed art. See CLAUDE.md.
