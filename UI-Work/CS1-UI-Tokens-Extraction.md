# CS1 UI — extracting the non-image data (padding, sizes, 9-slice, colors)

Companion to `CS1-UI-Unreal-Recreation.md`. You already extracted the **images** (icons/sprites). This covers the **layout & styling data** you still need, where it lives, and how to pull it.

## The important fact

CS1's UI panels are authored as **Unity prefabs**, not built in code. I verified this in the decompiled source: `autoLayoutPadding` is set in C# in exactly **one** place across the whole game. So **padding, sizes, anchors, colors, spacing, and text scale are NOT in the decompiled code** — they're baked into the serialized **prefab / MonoBehaviour** data.

That means: images alone aren't enough, and the code won't give you the numbers. You need to read the **UIComponent serialized fields** out of the ripped assets. The field names below are the exact keys to look for.

## What you still need (beyond images)

1. **Atlas metadata — 9-slice borders (and sprite regions).**
   Each sprite has a `border` (RectOffset) and a normalized `region` (Rect) on `UITextureAtlas.SpriteInfo` (`...\ColossalManaged\ColossalFramework.UI\UITextureAtlas.cs:32,68`). If you exported *individual* sprite PNGs, the regions are implicit, but the **9-slice borders are not in the PNG** — you still need them, or panels/buttons will stretch wrong. Get them from the atlas asset (AssetStudio/AssetRipper exports the atlas `SpriteInfo` list).

2. **Prefab layout data — the actual token values.**
   The per-widget `padding / size / position / anchor / color / spacing / text scale / sprite names`. These are MonoBehaviour fields on each prefab's `UIComponent`s. You likely did **not** get these when you exported textures — re-export MonoBehaviours/prefabs (AssetRipper produces a full Unity project with `.prefab` YAML; AssetStudio can dump MonoBehaviours to JSON).

3. **Fonts.** CS1 uses an OpenSans-like font. For anything you distribute, use an open equivalent (don't ship CO's font asset). You only need the metrics/sizes as tokens; the sizes come from `m_TextScale` on labels.

## Serialized field → design token map

These are the exact field names in the ripped prefab YAML / MonoBehaviour dump (from the decompiled `UIComponent` and subclasses). Grep your extracted assets for them.

### UIComponent (base — on every widget)
| Field | Token | Notes |
|---|---|---|
| `m_Size` | widget width/height (Vector2) | the box size |
| `m_CachedPosition` / relativePosition | position relative to parent | |
| `m_Anchor` | anchor flags | Top/Bottom/Left/Right/Center/Proportional (`UIAnchorStyle.cs`) |
| `m_Pivot` / `m_ArbitraryPivotOffset` | pivot | |
| `m_MinSize` / `m_MaxSize` | size constraints | |
| `m_Color` | tint color (Color32) | |
| `m_DisabledColor` | disabled tint | |
| `m_IsVisible` / `m_IsEnabled` / `m_IsInteractive` | state defaults | |
| `m_ZIndex` / `m_RenderOrder` | draw order | |
| `m_Tooltip` / `m_TooltipLocaleID` | tooltip text/key | |
| `m_ClipChildren` | clipping | |

### UIPanel (containers — this is where padding lives)
| Field | Token |
|---|---|
| `m_Atlas` | which atlas the panel uses |
| `m_BackgroundSprite` | panel background sprite name (9-slice) |
| `m_Padding` | inner padding (RectOffset: L/R/T/B) |
| `m_AutoLayout` | is autolayout on |
| `m_AutoLayoutDirection` | Horizontal / Vertical |
| `m_AutoLayoutStart` | TopLeft / BottomRight |
| `m_AutoLayoutPadding` | gap/padding between laid-out children (RectOffset) |
| `m_VerticalSpacing` | row spacing |
| `m_AutoFitChildrenHorizontally/Vertically` | auto-size to children |
| `m_WrapLayout` | wrap |

### UILabel (text)
| Field | Token |
|---|---|
| `m_TextScale` | font size multiplier |
| `m_TextColor` | text color |
| `m_Padding` | text inset |
| `m_Align` / `m_VertAlign` | horizontal / vertical alignment |
| `m_AutoSize` / `m_AutoHeight` / `m_WordWrap` | sizing behavior |
| `m_Atlas` / `m_BackgroundSprite` | label background (if any) |

### UISprite (images from atlas)
| Field | Token |
|---|---|
| `m_SpriteName` | which atlas sprite |
| `m_FillAmount` / `m_FillDirection` / `m_InvertFill` | progress/radial fill |
| `m_Flip` | flip H/V |

### UIButton (interactive)
| Field | Token |
|---|---|
| `m_SpriteName` (+ `normalBgSprite` etc.) | per-state background sprites |
| `m_PressedBgSprite` / `m_PressedFgSprite` | pressed sprites |
| `m_HoveredColor` / `m_PressedColor` / `m_FocusedColor` | state tints |
| `m_HoveredTextColor` / `m_PressedTextColor` / `m_FocusedTextColor` / `m_DisabledBottomColor` | state text colors |
| `m_TextPadding` | text inset (RectOffset) |
| `m_TextHorizontalAlign` / `m_TextVerticalAlign` | text alignment |
| `m_State` / `m_Group` / `m_Tabstrip` | button grouping |

## How to extract (recipe)

**If your dump already has `.prefab` / `.asset` YAML or MonoBehaviour JSON:**
Point me at that folder (or grep it yourself) for the fields above. For each UI prefab, record `m_BackgroundSprite`, `m_Padding`, `m_AutoLayoutPadding`, `m_VerticalSpacing`, `m_Size`, `m_Color`, and children's `m_TextScale`/`m_TextColor`/`m_SpriteName`. Those become your `UCsUITheme` tokens and per-panel layouts.

**If you only have textures (no prefabs/MonoBehaviours):**
Re-run the ripper to export them:
- **AssetRipper** → exports a reconstructable Unity project; UI prefabs come out as `.prefab` YAML with all the `m_*` fields.
- **AssetStudio** → "Export → Dump" on the MonoBehaviour/GameObject assets → JSON with the same fields; and export the `UITextureAtlas` to get each sprite's `region` + `border`.

**9-slice borders specifically:**
From the `UITextureAtlas` asset, each `SpriteInfo` gives `name`, `region` (normalized rect) and `border` (RectOffset in pixels). Border → Unreal `FSlateBrush.Margin` (as fractions of the sprite). Without this, buttons/panels will scale their corners.

## What the code CAN give you (and what it can't)

- **Can:** the field names above (the schema), component **default** values, the enum meanings (anchors, layout direction, fill direction), and the handful of panels whose values are set in C# (~33 files set `textScale`/`size`/`spriteName`/`color` in code — I can extract those specific ones on request).
- **Can't:** the real per-panel `padding`/`size`/`color` numbers for the prefab-authored UI — those only exist in the serialized assets you extract.

## Next step

If you give me the path to your extracted asset dump (anything with `.prefab`, `.asset`, or MonoBehaviour JSON), I'll parse the `m_*` fields into a concrete token table + per-panel layout list you can feed straight into the `UCsUITheme`/`UCsUIAtlas` data assets from the recreation brief.
