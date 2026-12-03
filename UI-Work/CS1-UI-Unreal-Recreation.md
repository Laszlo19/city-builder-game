# Recreating the Cities: Skylines 1 UI in Unreal Engine (C++)

**Audience:** a Claude Code (or human) agent implementing this from scratch.
**Status:** implementation brief / spec. Not started.
**Date:** 2026-11-29.

---

## 0. How to use this document

This is an executable brief. Work **phase by phase** (Section 11); each phase has acceptance criteria. Treat Section 3 (how CS1's UI actually works) as the behavioural spec, and Section 5 (concept mapping) + the widget sheets (Section 12) as the "build this in Unreal" instructions. Design values (colours, spacing, sprites) come from the **design source of truth** (Section 7) — which may be a Figma file *or* assets extracted from the game; the brief does not depend on Figma existing.

Reference source: the decompiled CS1 framework lives at
`C:\Projects\CS1_Mods\CS1 Source Code\ColossalManaged\ColossalFramework.UI\` (114 classes). File:line refs below point there.

---

## 1. Goal

Recreate the **look, structure, and behaviour** of the Cities: Skylines 1 in-game UI as a reusable **Unreal UMG/Slate (C++) widget layer**, so panels like the bottom toolbar, info views, and world-info panels can be rebuilt natively in Unreal.

This is a **reimplementation, not a port.** CS1's UI is C# tied to Unity (MonoBehaviour lifecycle, Unity Mesh/Material/Camera/Texture2D, Unity fonts, Unity asset serialization, and the game's data-binding into `Assembly-CSharp`). None of that code transfers to Unreal C++. We rebuild equivalent widgets on Unreal's native UI stack.

## 2. Scope & non-goals

**In scope**
- A ColossalUI-style widget toolkit in Unreal C++ (base widget, panel/autolayout, button, label, sprite/9-slice, dropdown, scrollbar, text field, drag handle, tooltip).
- A theming/design-token system that reproduces the CS1 look (dark translucent panels, atlas sprites, icon buttons).
- A data-binding/MVVM pattern so widgets reflect and drive app state.
- A couple of signature panels as reference implementations (bottom toolbar + one info panel).

**Out of scope**
- The game simulation itself (the UI is just the front end; it needs *something* to bind to — provide a stub/mock model).
- Redistribution of Colossal Order's proprietary art/fonts/assets (see Section 13 — legal).
- A 1:1 clone of *every* CS1 panel (hundreds of them). Build the framework + exemplars; the rest is repetition.

## 3. How CS1's UI actually works (behavioural spec)

CS1 uses a **bespoke retained-mode UI toolkit** on top of Unity — not uGUI, not IMGUI. Often called "ColossalUI."

- **Every widget is a `UIComponent : MonoBehaviour`** (`UIComponent.cs:12`). Concrete types: `UIPanel`, `UIButton`, `UILabel`, `UISprite`, `UIDropDown`, `UIScrollbar`, `UITextField`, `UIDragHandle`, etc. The UI is a GameObject tree authored as Unity prefabs.
- **Rendering = generated meshes.** Each component emits a pooled `UIRenderData` (`UIRenderData.cs:7`) with raw `vertices / uvs / normals / tangents / triangles / colors(Color32)`, a material/shader, and a TRS matrix (`UIComponent.OnRebuildRenderData`, `UIComponent.cs:3027`). A button is triangles, not a "quad widget."
- **`UIView` is the root** (`UIView.cs:13`): a `MonoBehaviour` requiring `MeshRenderer`+`MeshFilter`, owning its own **orthographic UI camera**, compositing all components into **double-buffered meshes** (`m_RenderMesh[2]`), and scaling resolution-independently off a fixed reference height (`fixedHeight / pixelHeight`).
- **Sprites** come from **`UITextureAtlas`**. Each `SpriteInfo` has a normalized `region` (Rect), a `texture`, a `name`, and a `border` (RectOffset) for **9-slice** scaling (`UITextureAtlas.cs:12,32,56,68`).
- **`UISprite`** references a sprite by `m_SpriteName`, supports `flip`, and `fillAmount`/`fillDirection` for progress/radial fills (`UISprite.cs`).
- **Text** is dynamic font rendering via Unity's TextMesh generator (the `TextMeshGenerator` from the in-game console warnings).
- **Layout**: anchors via `UIAnchorStyle` (`Top/Bottom/Left/Right/All/CenterHorizontal/CenterVertical/Proportional`, `UIAnchorStyle.cs`) **plus** `UIPanel` autolayout (`autoLayout`, `autoLayoutDirection`, `autoLayoutStart`, `autoLayoutPadding` RectOffset — i.e. a vertical/horizontal stack with padding) (`UIPanel.cs`).
- **Input/events**: `UIInput` + a mouse handler raycasts component bounds and fires C# events (`OnClick`, `OnTooltipHover`, …).
- **Data binding**: a separate `ColossalFramework.DataBinding` layer (`BindPropertyByKey`, `TooltipHelper`) connects widgets to game data.

**Takeaway for Unreal:** we need the same building blocks — base widget, atlas-backed 9-slice sprite, autolayout panel, anchors, text, standard controls, pointer events, and a binding layer. Unreal's Slate already does the mesh batching + UI camera for us, so that layer is *free*.

## 4. Target stack: Unreal UMG + Slate (C++)

- **UMG** = Unreal Motion Graphics, the designer-facing retained-mode widget system; **Slate** = the underlying C++ widget framework. UMG `UWidget`s wrap Slate `SWidget`s.
- Build the toolkit in **C++** as `UWidget` subclasses (so they're usable in both C++ and the UMG designer) backed by custom `SWidget`s where we need custom painting (e.g., 9-slice fill, radial fill).
- Slate's retained renderer (RHI) handles vertex batching and compositing — we do **not** reimplement `UIView`'s mesh/camera layer.
- Unreal font rendering (Slate fonts / `FSlateFontInfo`) replaces the TextMesh generator.

## 5. Concept mapping (ColossalUI → Unreal)

| ColossalUI | Unreal UMG / Slate | Notes |
|---|---|---|
| `UIComponent` (base) | `UWidget` / `SWidget` | our `UCsBaseWidget` subclass |
| `UIView` (root, camera, mesh) | `UGameViewportSubsystem` / a root `UUserWidget` added to viewport | Slate handles batching + scaling |
| `UIPanel` + autolayout | `UVerticalBox` / `UHorizontalBox` / `UGridPanel` + custom autolayout panel | padding = slot padding |
| anchors (`UIAnchorStyle`) | `UCanvasPanelSlot` anchors / `SConstraintCanvas` | map flags → anchor min/max |
| `UISprite` + `UITextureAtlas` 9-slice | `UImage` with `FSlateBrush` (Box/Border draw = 9-slice via `Margin`) or Paper2D atlas | normalized region → UV; `border` → brush `Margin` |
| `UISprite.fillAmount` | custom `SImage` (progress/radial) or material | needs a small custom Slate widget |
| `UILabel` | `UTextBlock` / `STextBlock` | `FSlateFontInfo` |
| `UIButton` (states/sprites) | `UButton` with per-state `FSlateBrush` | normal/hover/pressed/disabled/focused |
| `UIDropDown` | `UComboBoxString` / custom | |
| `UIScrollbar` + scroll view | `UScrollBox` / `UScrollBar` | |
| `UITextField` | `UEditableText` / `UEditableTextBox` | |
| `UIDragHandle` (movable panels) | Slate `OnMouseMove` + `SetPositionInViewport` | |
| tooltip + `TooltipHelper` | UMG `SetToolTip` / `IToolTip` | |
| `BindPropertyByKey` data binding | UMG **MVVM (ViewModel) plugin** or delegate bindings | |
| resolution-independent scale (fixed height) | `DPI Scaling` curve in UMG project settings | set reference resolution |

## 6. Architecture to build (the "CsUI" widget layer)

Create an Unreal **module** `CsUI` (runtime). Suggested classes:

```
CsUI/ (module)
  CsUITypes.h            // enums: anchors, layout dir, fill dir; FCsSpriteInfo; FCsTheme token structs
  CsUIAtlas.h/.cpp       // UCsUIAtlas : UDataAsset  -> named sprites: texture + region + 9-slice margin
  CsUITheme.h/.cpp       // UCsUITheme : UDataAsset  -> design tokens (colors, spacing, fonts, brush names)
  Widgets/
    CsBaseWidget.h/.cpp  // UCsBaseWidget : UUserWidget  -> common: anchors, tooltip, theme ref, bind hooks
    CsPanel.h/.cpp       // autolayout container (vertical/horizontal/none + padding + start)
    CsSprite.h/.cpp      // 9-slice + fill; SImage-backed
    CsLabel.h/.cpp
    CsButton.h/.cpp      // icon/text button with per-state brushes from atlas
    CsDropDown.h/.cpp
    CsScrollView.h/.cpp
    CsTextField.h/.cpp
    CsDragHandle.h/.cpp  // makes a parent panel draggable
    CsTooltip.h/.cpp
  Slate/
    SCsFillImage.h/.cpp  // custom Slate widget for progress/radial fill (if needed)
  MVVM/
    CsViewModelBase.h    // or use the official UMG ViewModel plugin
  CsUI.Build.cs          // deps: UMG, Slate, SlateCore, (ModelViewViewModel), Paper2D(optional)
```

Key design rules:
- **Theme-driven:** widgets never hardcode colours/sizes; they read from `UCsUITheme` (a `UDataAsset`). Swapping the asset reskins everything. This is where Figma tokens (or game-extracted tokens) land.
- **Atlas-driven sprites:** `UCsUIAtlas` holds named `FCsSpriteInfo { UTexture2D*; FBox2D region; FMargin nineSliceBorder; }`. `CsSprite`/`CsButton` reference sprites **by name** (same as CS1's `m_SpriteName`).
- **Data binding:** prefer the official **UMG MVVM (Model-View-ViewModel)** plugin. Fallback: expose `BindText`/`BindVisibility` delegate setters on widgets.

## 7. Design source of truth (Figma OR game extraction) — tokens

Everything visual is a **token**. Fill this table from Figma *or* from the game; the implementation only consumes the table/`UCsUITheme` asset, so it doesn't care which.

**Do you need Figma?**
- **No, if** you want a faithful CS1 clone: the game is the reference; rip the atlas/icons/fonts and read 9-slice borders from `UITextureAtlas.SpriteInfo.border`. Capture tokens below from the game.
- **Yes (worth it), if** you're redesigning, want component variants + a shared spec, or want a coding agent to pull tokens/assets programmatically. Then the Figma file *is* this table, plus exported assets.

**Token groups to define** (→ become fields on `UCsUITheme`):
- **Colors:** panel background (dark translucent, ~`#1E1E1E` @ ~85% in CS1), panel border, text primary/secondary/disabled, accent/positive/negative, button normal/hover/pressed/disabled tints.
- **Spacing:** panel padding, item gap, control heights (button, row, slider), icon sizes.
- **Typography:** font family/asset, sizes (title/body/caption), weights. (CS1 uses OpenSans-like.)
- **Radii / borders:** 9-slice border thickness per panel/button sprite.
- **Sprites:** the named sprite list (see atlas pipeline). Each: source rect + 9-slice margin + intended use.

**Figma → tokens convention (if using Figma):**
- Use Figma **Variables/Styles** for colours, spacing, typography → export as JSON (design tokens) → import into a generated `UCsUITheme`.
- Name components `Cs/Button/Primary`, `Cs/Panel/InfoView`, etc., matching the widget classes so the agent can map 1:1.
- Mark 9-slice sprites with a frame + an inner "safe area" rectangle so borders are unambiguous; export as PNG.

## 8. Asset pipeline (sprites, 9-slice, fonts)

**Option A — extract from the game (faithful clone):**
1. Use a Unity asset extractor (e.g. AssetStudio / AssetRipper) on `C:\Games\Cities - Skylines\Cities_Data\` to pull the UI atlas textures and sprite tables.
2. For each sprite, record `region` (pixels) and `border` (9-slice) — these exist on `UITextureAtlas.SpriteInfo` (`UITextureAtlas.cs:32,68`).
3. Import PNGs into Unreal; build `UCsUIAtlas` entries: `region → FBox2D` (normalized UVs), `border → FMargin`.
4. Fonts: import an equivalent TTF (do **not** redistribute CO's font; use an open equivalent like Open Sans).

**Option B — from Figma (redesign):** export each component/sprite as PNG with a defined 9-slice margin; same `UCsUIAtlas` entries.

**9-slice in Unreal:** `FSlateBrush.DrawAs = ESlateBrushDrawType::Box` (or `Border`) with `Margin` = the 9-slice border as fractions of the image. This reproduces CS1's `SpriteInfo.border` stretching.

## 9. Layout mapping

- **Anchors:** map `UIAnchorStyle` flags to `UCanvasPanelSlot` anchor min/max.
  - `Top|Left` → anchor (0,0); `All` → anchor min(0,0) max(1,1) (stretch); `CenterHorizontal` → anchor x .5; `Proportional` → proportional anchors.
- **Autolayout:** `CsPanel` with `LayoutDirection { None, Horizontal, Vertical }`, `Padding (FMargin)`, `Start { TopLeft, BottomRight }`. Vertical/Horizontal delegate to `SVerticalBox`/`SHorizontalBox`; `None` = free (canvas) positioning like CS1 absolute mode.
- **DPI scaling:** in Project Settings → User Interface, set a DPI curve referencing the design height (CS1 scales off a fixed height; pick e.g. 1080 and scale by height) to reproduce resolution independence.

## 10. Data binding / MVVM

CS1 binds widgets to data via `BindPropertyByKey`. In Unreal:
- Use the **UMG ViewModel (MVVM)** plugin: define `UCsViewModel` classes with `FieldNotify` properties; bind widget text/visibility/enabled to them. The model pushes changes; widgets update.
- For the recreation's demo, provide a **mock model** (e.g. `UCityStatsViewModel` with population, money, demand) so panels show live-updating values without the full simulation.

## 11. Implementation phases (with acceptance criteria)

**Phase 0 — Project setup**
- New UE5 C++ project (or plugin). Create `CsUI` runtime module; enable UMG, Slate, SlateCore, ModelViewViewModel.
- ✅ Done when the empty module compiles and a blank `UCsBaseWidget` can be added to the viewport.

**Phase 1 — Theme + Atlas data assets**
- Implement `FCsSpriteInfo`, `UCsUIAtlas`, `UCsUITheme`. Import 3–5 placeholder sprites (panel bg, button bg, one icon) with 9-slice margins.
- ✅ A test widget shows a 9-slice panel + icon from the atlas, tinted from the theme; resizing keeps borders crisp.

**Phase 2 — Core widgets**
- `CsSprite` (9-slice + fill), `CsLabel`, `CsButton` (normal/hover/pressed/disabled from atlas), `CsPanel` (autolayout + padding), anchors on `CsBaseWidget`.
- ✅ Can assemble a small panel in C++ *and* in the UMG designer; button states swap sprites; autolayout stacks children with padding.

**Phase 3 — Complex controls**
- `CsScrollView`, `CsDropDown`, `CsTextField`, `CsDragHandle`, `CsTooltip`.
- ✅ A draggable panel with a scrollable list, a dropdown, a text field, and hover tooltips, all themed.

**Phase 4 — Binding**
- MVVM wired; a mock `UCityStatsViewModel` drives labels/bars.
- ✅ Changing the view model at runtime updates the UI with no manual widget code.

**Phase 5 — Signature panels (reference impls)**
- Rebuild the **bottom toolbar** (icon-button row with flyout groups) and **one info/world-info panel**.
- ✅ Visually close to CS1 (from tokens), responsive, data-bound to the mock model.

**Phase 6 — Polish**
- DPI scaling curve, focus/keyboard nav, enter/exit animations, sound hooks (optional).
- ✅ UI scales across resolutions; keyboard navigation works; matches the design tokens.

## 12. Widget spec sheets

For each: CS1 behaviour → Unreal implementation.

- **CsBaseWidget** — common base. Holds `Theme`, `Atlas`, anchor settings, tooltip text, bind hooks. Unreal: `UUserWidget` subclass; apply anchors to its canvas slot on construct.
- **CsPanel** — CS1 `UIPanel` background + autolayout. Unreal: 9-slice `UImage` bg (theme panel brush) + a box container; expose `LayoutDirection/Padding/Start`.
- **CsSprite** — CS1 `UISprite`. Unreal: `UImage` + `FSlateBrush` from atlas by name; `bNineSlice` sets brush `Box` draw + `Margin`; optional fill via `SCsFillImage`.
- **CsLabel** — CS1 `UILabel`. Unreal: `UTextBlock`, font/size/colour from theme; support rich text later.
- **CsButton** — CS1 `UIButton` (sprite per state + text/icon). Unreal: `UButton` with per-state `FSlateBrush` from atlas; child `CsSprite`(icon)+`CsLabel`; `OnClicked` delegate.
- **CsDropDown** — CS1 `UIDropDown`. Unreal: `UComboBoxString` styled, or custom popup list of `CsButton`s.
- **CsScrollView** — CS1 scroll panel + `UIScrollbar`. Unreal: `UScrollBox` with themed `UScrollBar`.
- **CsTextField** — CS1 `UITextField`. Unreal: `UEditableTextBox`, themed, with placeholder + submit delegate.
- **CsDragHandle** — CS1 `UIDragHandle`. Unreal: handle widget captures mouse, moves owning panel via `SetPositionInViewport` / canvas slot.
- **CsTooltip** — CS1 tooltip/`TooltipHelper`. Unreal: `SetToolTip` with a themed `CsPanel`+`CsLabel`; support key:value rows.

## 13. Risks, caveats, legal

- **Legal:** recreating the *framework and concepts* is fine. **Do not** redistribute Colossal Order's proprietary sprites, icons, fonts, or exact assets in a shipped product. Extracting them for personal study is one thing; shipping them is a copyright issue. Prefer original or open-licensed art + fonts for anything you distribute.
- **Scale:** the full CS1 UI is hundreds of panels. This brief builds the *toolkit + exemplars*; cloning every panel is repetitive follow-on work.
- **No simulation:** the UI needs a model to be meaningful. The mock view models are placeholders; a real app/game must supply real data.
- **Custom painting:** most widgets map to stock UMG; only progress/radial fill (`UISprite.fillAmount`) and any exotic effects need a custom `SWidget`.
- **Context:** Cities: Skylines **II** did *not* reuse ColossalUI or move to Unreal — CO rebuilt its UI on HTML/CSS/React (Coherent Gameface). Mentioned so expectations are set: even the sequel treated this as a from-scratch UI, not a port.

## 14. Reference index (decompiled CS1)

All under `C:\Projects\CS1_Mods\CS1 Source Code\ColossalManaged\ColossalFramework.UI\`:
- `UIComponent.cs:12` (base), `:3027` (`OnRebuildRenderData`)
- `UIView.cs:13` (root), `:335` (UI camera), `:355` (double-buffered meshes)
- `UIRenderData.cs:7` (mesh data: vertices/uvs/triangles/colors/material)
- `UITextureAtlas.cs:12` (`SpriteInfo`), `:32` (region), `:68` (9-slice border)
- `UISprite.cs` (`m_SpriteName`, `fillAmount`, `flip`)
- `UIPanel.cs` (`autoLayout`, `autoLayoutDirection`, `autoLayoutPadding`)
- `UIAnchorStyle.cs` (anchor flags)
- Data binding: `..\ColossalFramework.DataBinding\TooltipHelper.cs`, `BindPropertyByKey`

---

### TL;DR
Can't port the code (Unity/C# bound). **Can** recreate it in Unreal UMG/Slate (C++): build a theme+atlas-driven widget layer (`CsUI` module), reproduce 9-slice sprites, autolayout, anchors, and the standard controls, bind via MVVM, and rebuild a couple of signature panels as references. Figma is **optional** — a redesign/tooling convenience, not a requirement; a faithful clone can source all tokens/assets from the game itself.
