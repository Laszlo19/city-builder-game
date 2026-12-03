# CS1 UI — exact per-panel widget trees

One JSON per CS1 UI panel (**140 panels**), extracted from the AssetRipper Unity-Project export. Each file is the panel's **full widget hierarchy with every serialized field** — enough to rebuild the panel exactly in Unreal UMG/Slate. One panel ≈ one feature module.

- `_index.json` — all panels sorted by node count (complexity).
- `<PanelName>.json` — that panel's tree.
- `_fileid_classmap.json` — ColossalManaged script fileID → exact class (how classes were resolved).
- `_class_distribution.json` — count of every exact class across all panels.
- Companion aggregates (one level up): `../CS1-UI-design-tokens.md`, `../CS1-UI-atlas-sprites.csv`.

**All component classes are exact** (0 unknowns). ColossalManaged widgets were resolved by computing Unity's script fileID hash (MD4 of `"s\0\0\0"+namespace+classname`), which matched all 25 observed IDs. Game-specific classes resolve via their Assembly-CSharp GUID. Components in the `ColossalFramework.DataBinding` namespace carry an `ns` field.

## JSON schema

```
{ "panel": "OptionsPanel",
  "roots": [ Node, ... ] }

Node = {
  "name": "<GameObject name, often empty>",
  "components": [ Component, ... ],   // UI components on this GameObject
  "children": [ Node, ... ]           // child GameObjects, in order
}

Component = {
  "class": "UIPanel" | "UIButton" | "UILabel" | "UISprite" | "UISlider"
          | "UICheckBox" | "<SpecificPanelClass>" | "UIComponent?",
  "script": { "guid": "...", "fileID": N },   // raw ref; resolve if class is "UIComponent?"
  "fields": { ... }                            // all serialized fields (noise stripped)
}
```

### Exact classes you'll see (→ Unreal)

| CS1 class | Count | Unreal UMG |
|---|---|---|
| `UIPanel` | 1548 | container (canvas/box) + optional 9-slice bg |
| `UISlicedSprite` | 223 | `UImage`, 9-slice `FSlateBrush` (panel/button backgrounds) |
| `UISprite` | 194 | `UImage` (plain sprite) |
| `UITextureSprite` / `UITiledSprite` | 13 / 2 | `UImage` (raw texture / tiled) |
| `UICheckBox` | 136 | `UCheckBox` |
| `UIScrollbar` | 87 | `UScrollBar` |
| `UISlider` | 72 | `USlider` |
| `UIProgressBar` | 11 | `UProgressBar` |
| `UITabstrip` / `UITabContainer` | 53 / 50 | tab bar + switcher (`UWidgetSwitcher`) |
| `UIScrollablePanel` | 52 | `UScrollBox` |
| `UILabel` | 51 | `UTextBlock` |
| `UITemplate` | 51 | a list-item **template** (reusable sub-widget / `UUserWidget`) |
| `UIButton` | 31 | `UButton` |
| `UIListBox` / `UIDropDown` | 18 / 5 | `UListView` / `UComboBoxString` |
| `UITextField` | 3 | `UEditableTextBox` |
| `UIColorField` / `UIColorPicker` | 10 / 1 | color swatch + picker popup |
| `UIRadialChart` | 19 | custom (pie/radial `SWidget`) |
| `BindProperty` / `BindEvent` / `BindPropertyByKey` | 36 | **not visual** — `ColossalFramework.DataBinding` helpers that wire a widget to data (map to your MVVM binding; `ns` field marks them) |
| `<game>WorldInfoPanel`, `LoadPanel`, `PackageEntry`, … | — | game-specific panel classes (Assembly-CSharp) |

`class` is the exact class (short name); `script.fileID`/`guid` are the raw refs. There are **no** `UIComponent?` entries.

## Key fields → what they mean

| Field | Meaning (for Unreal) |
|---|---|
| `m_Size: {x,y}` | widget size in **px** (CS1 authors at a reference resolution; scale via DPI) |
| `m_Pivot` | pivot/alignment enum (0=TopLeft … 6=MiddleCenter, 8=BottomRight region) |
| `m_Layout.m_AnchorStyle` | anchor flags: 1=Top 2=Bottom 4=Left 8=Right 0x40=CenterH 0x80=CenterV |
| `m_Layout.m_Margins: {left,top,right,bottom}` | distances from the anchored parent edges (the actual position) |
| `m_Color` / `m_DisabledColor` | decoded `#RRGGBBAA` (mostly white tints; real colors like `#3A5868FF` appear) |
| `m_Atlas` | resolved **atlas name** (look sprite up in `../CS1-UI-atlas-sprites.csv`) |
| `m_BackgroundSprite` | panel/button background sprite name (9-slice in CS1, but see note) |
| `m_SpriteName` | the sprite a UISprite/UIButton shows |
| `m_AutoLayout`,`m_AutoLayoutDirection`,`m_AutoLayoutStart`,`m_AutoLayoutPadding`,`m_VerticalSpacing`,`m_Padding` | container autolayout (→ UMG box + slot padding) |
| `m_TextScale`,`m_TextColor`,`m_Text`,`*Align` | label text (m_Text is often a **localization key**, null when set at runtime) |
| `m_PressedBgSprite`,`m_HoveredColor`,`m_PressedColor`,`m_FocusedColor`,`m_TextPadding` | UIButton per-state visuals |
| `m_RawValue`,`m_MinValue`,`m_MaxValue`,`m_StepSize` | UISlider |
| `m_IsChecked` | UICheckBox |

## Important notes

- **9-slice borders are NOT in the data** (every atlas border is 0). Set `FSlateBrush` 9-slice margins by eye from the sprite art for `*Bg*`/`*Back*`/bubble sprites.
- **Colors are mostly white/near-white tints** because CS1 tints sprites; the real palette is in the sprite PNGs. Non-white values (text greys, panel blues like `#3A5868`) are genuine.
- **Positions** come from `m_Layout.m_AnchorStyle` + `m_Margins` + `m_Pivot`, not a simple x/y. Map anchor flags → UMG anchors, margins → offsets.
- `name` is usually empty (CS1 UI GameObjects are unnamed); the panel filename is the identity. Identify children by class + sprite/text + size.

## Using it (module per feature)

For each feature module in your Unreal game, open the matching `<Panel>.json`, walk `roots`→`children`, and build the UMG tree: each `UIPanel` → a container (box/canvas) with its autolayout/padding; each `UISprite` → `UImage` with the named brush from the atlas; `UILabel` → `UTextBlock` (scale/color); `UIButton` → `UButton` with per-state brushes. Sizes/margins give exact placement. See `../CS1-UI-Unreal-Recreation.md` for the ColossalUI→UMG mapping and the `CsUITheme`/`CsUIAtlas` data-asset design.

Parser: `scratchpad/parse_prefabs.py` (dependency-free; re-run with `python -I parse_prefabs.py <Assets> <outdir> ALL`).
