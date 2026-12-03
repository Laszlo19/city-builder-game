# Structuring your Figma file so Claude can read it

This is how to lay out and name things in Figma so Claude can read the design through the Figma
connector and rebuild it 1:1 in the game's Slate UI. The workflow: **you design in Figma → Claude
reads the frame → Claude writes and compiles the Slate code → you press Play.**

## The 5 golden rules (these matter most)

1. **Name every layer meaningfully.** The connector reads layer names heavily. `New City Button`,
   `Menu Panel`, `Pop Pill` — never `Rectangle 12` / `Frame 8`. Good names = Claude maps each layer
   straight to a widget. This is the single biggest thing you can do.
2. **Use Auto Layout** for anything stacked or in a row (the menu list, the toolbar, the info row).
   Auto layout encodes direction, spacing, padding and alignment — exactly what Claude needs to build
   the matching `VerticalBox` / `HorizontalBox`. Avoid free-floating, hand-placed elements.
3. **Define colors as Variables or Styles**, with names like `Bar/Background`, `Accent/Blue`,
   `Text/Primary`. Claude reads these as named hex values and matches them exactly. Don't use one-off
   fills picked per layer.
4. **One Frame per screen**, named for the screen: `Main Menu`, `Bottom Bar`. Design at the real target
   size (e.g. 1920×1080) so proportions translate directly.
5. **Don't flatten to an image.** Keep shapes, text and groups as real layers. If a frame is exported
   /rasterized, Claude only gets a picture — no structure, colors or text to work from.

## How to hand a design to Claude

1. Have the file **open in Figma** (the connector reads what's open/selected).
2. **Select the frame** you want built (e.g. `Main Menu`).
3. Right-click → **Copy link to selection**, and paste that link in chat. Say which frame it is.
4. Claude reads it (screenshot + layout + colors), rebuilds the Slate UI, compiles, and tells you to
   run it.

## Exact structure to use

Match these layer names and Claude can wire everything with no guesswork. Names are suggestions —
what matters is that they're descriptive and consistent.

### Frame: `Main Menu`

```
Main Menu                     (Frame, 1920×1080)
├─ Background                 (image or solid fill — the scrim/backdrop)
├─ Title                      (text: "CITYBUILDER", or a logo image)
├─ Menu Panel                 (Frame, Auto Layout = vertical)
│  ├─ New City Button         (component/frame, Auto Layout)
│  │  └─ Label                (text: "New City")
│  ├─ Load City Button
│  │  └─ Label                (text: "Load City")
│  └─ Quit Button
│     └─ Label                (text: "Quit")
└─ Status Text               (text shown while a city generates — optional)
```

### Frame: `Bottom Bar`

```
Bottom Bar                    (Frame, 1920×96-ish, Auto Layout = vertical)
├─ Bar Background            (solid fill — the dark bar)
├─ Tool Row                  (Auto Layout = horizontal)
│  ├─ Tool Select            (Auto Layout) └─ Icon   (placeholder box for the icon)
│  ├─ Tool Road              └─ Icon
│  ├─ Tool Zone Residential  └─ Icon
│  ├─ Tool Zone Commercial   └─ Icon
│  ├─ Tool Zone Industrial   └─ Icon
│  ├─ View Clear             └─ Icon
│  └─ View Zones             └─ Icon
└─ Info Row                  (Auto Layout = horizontal)
   ├─ Speed Pause            └─ Icon
   ├─ Speed Play             └─ Icon
   ├─ Speed Fast             └─ Icon
   ├─ Clock                  (text: "Day 0  11:22")
   ├─ City Name Pill         (Auto Layout) └─ Label (text: "New City")
   ├─ Pop Pill               └─ Dot + Label "Pop" + Value
   ├─ Buildings Pill
   ├─ Commute Pill
   ├─ FPS Pill
   ├─ Save                   └─ Icon
   └─ Menu                   └─ Icon
```

These map to live game data Claude already exposes (so the numbers are real, not mocked):
`Pop` → population, `Buildings` → building count, `Commute` → average commute, `Clock` → in-game time.
Design the *look* of each pill; Claude fills the value.

## Icons (export these as PNGs)

Design each icon on its own small frame (square, e.g. 128×128, transparent background, flat art).
Export each as a PNG with **exactly** these names and drop them in `Modules/Core/ui/` — the game loads
them automatically, no code change:

| File name | Button |
|---|---|
| `tool_select.png` | Select |
| `tool_road.png` | Road |
| `tool_zone_residential.png` | Residential zone |
| `tool_zone_commercial.png` | Commercial zone |
| `tool_zone_industrial.png` | Industrial zone |
| `view_none.png` | Clear info view |
| `view_zones.png` | Zones info view |
| `app_save.png` | Save |
| `app_menu.png` | Main menu |
| `time_pause.png` | Pause |
| `time_play.png` | 1× speed |
| `time_fast.png` | Fast speed |

Tip: in Figma, name each icon frame the same as its file (e.g. `tool_road`) and set the export to PNG —
then "Export" gives you correctly-named files in one go.

## Colors worth defining as styles

So Claude matches them exactly: `Bar/Background`, `Menu/Panel`, `Accent/Blue` (selection & active tool),
`Text/Primary`, `Text/Muted`, and the zone colors `Zone/Residential`, `Zone/Commercial`,
`Zone/Industrial`.

## Quick checklist before sharing

- [ ] Each screen is its own Frame, clearly named.
- [ ] Layers have real names (no `Rectangle`/`Frame N`).
- [ ] Stacks/rows use Auto Layout.
- [ ] Colors are named styles/variables.
- [ ] Text layers contain the real label text.
- [ ] Nothing important is flattened to an image.
- [ ] (For icons) one square frame each, named like the file, transparent background.

> Reminder: use original or your own art. Don't paste in icons/screenshots ripped from Cities:
> Skylines or any other game — those can't be shipped (copyright). Matching the *style* is fine; using
> their *files* is not.
