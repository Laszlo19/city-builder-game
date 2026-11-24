# Research: UI — Cities: Skylines 1 & 2

How CS builds and mods its UI, what to copy and avoid, and what it means for our UI framework
(CLAUDE.md §6b). Learn ideas only — no code or assets taken, no decompiling. Sources at the bottom are
mostly community/modder docs, so treat specifics as "best available", not official.

## Cities: Skylines 1

- Built on Unity UI via **ColossalFramework.UI**: one root `UIView`, and everything is a `UIComponent`
  (`UIPanel`, `UILabel`, `UIButton`, …) added under it. Modders get the view (`UIView.GetAView()`) and
  `AddUIComponent<T>()` — UI modding is C# against the **same component library the game itself uses**.
  Result: a massive, long-lived mod ecosystem.
- **No standard place for mod buttons/tools.** Every mod put its button wherever it liked → clutter and
  conflicts. The community fixed it with **UnifiedUI (UUI)**: a shared activation bar/dock that mods
  register buttons into. *Lesson: ship a tool/button registry and a standard toolbar from day one.*
- Core patterns worth copying: a bottom **toolbar with category tabs** (the build menu), **info views**
  (data overlays: traffic, pollution, education, land value…), a **selected-object info panel** (building
  inspector), **budget/policy panels**, and **notifications**.

## Cities: Skylines 2

- UI is **HTML/CSS/JS** rendered through **Coherent** (a Chromium-like embedded browser); the vanilla UI
  is React. Game data reaches the UI through a **binding** system — the UI subscribes to named values from
  C# and sends actions back (community frameworks receive data via React hooks bound to C# mods).
- **No official UI modding at launch.** The community reverse-engineered injection frameworks to add UI:
  **HookUI** (swaps in a UI that exposes hooks for mod components), **Gooee** (a Bootstrap-like React
  component framework), **EUIS / ExtraUIScreens** (extra React screens). Paradox added modding support only
  later, and the studio head publicly called the lack of mod support at launch their **"biggest regret."**
- Takeaways: the **binding model** (UI reads named data, sends commands) is the right idea and matches our
  plan. The **web stack** bought flexible styling but a heavy, opaque pipeline and real modding friction —
  we avoid it with native UMG/Common UI + **data-driven panels** so modders describe UI as data, not a web
  app.

## What went wrong (avoid)

- **CS2:** a UI modders couldn't extend → "biggest regret." → **Ours is modular from day one; modules hook
  in through the manifest, never by replacing the core UI.**
- **CS1:** no standard home for mod tools/buttons → clutter, needed UUI. → **We ship a tool/button registry
  and a standard toolbar from the start.**
- **Both:** a city builder lives or dies on readable, info-dense panels; mystery ("why is this failing?")
  is the enemy. → **Inspector = one section per behavior, in plain language (pillar #4).**

## Takeaways for our framework (CLAUDE.md §6b)

1. **One core UI framework.** Modules — SimCore included, via the bridge — declare UI in the manifest
   (`tabs`/`tools`, `panels`, `overlays`, `notifications`).
2. **Named bindings (read) + commands (send).** CS2's binding idea, but engine-native. The UI owns no game
   data; the same commands serve saves and future co-op.
3. **Panels are data** (a fixed widget set the core draws consistently) → no engine/web code for ordinary UI.
4. **Standard toolbar + tool registry** from the start (the UUI lesson): tools from any module appear in one
   consistent bar, active tool highlighted.
5. **Info views / data-map overlays** as a first-class, module-provided layer.
6. **Inspector = behavior sections**, each module explaining its own part.
7. **Debug UI is just another module** (`Modules/Debug`, Dear ImGui) hooking the same framework — nothing
   special, and stripped from player builds (`validate.py --player-build`).

## Main menu, bottom bar & round icons (what to copy for the look)

- **CS1/CS2 main menu:** a dark panel/strip with a short list of actions (New game, Load, Quit,
  Options). No deep nesting at the top level. → Ours: a full-width **black strip** across the vertical
  middle, title + New City / Load City / Quit in a row. Load hides when there is no save.
- **CS bottom toolbar:** a dark bar; tools are compact **round/square icon buttons** grouped by
  category, the active one highlighted, hover shows a tooltip. Info views are a parallel set of icon
  toggles. → Ours: a **black bottom bar**, round icon buttons built from the tool/overlay registry,
  active button tinted with the module's accent, tooltips from the label (so placeholder icons are
  still usable). Speed and save/menu are round icons too, for one consistent language.
- **Icons as data, not cooked assets:** CS loads toolbar/building thumbnails from files named in the
  asset/mod, so modders swap art by dropping files in. → Ours: icons are PNGs loaded **at runtime by
  path** (the manifest's `icon` field), with a generated placeholder when the file is absent — modders
  (and we) change art with no rebuild. **Learn-ideas rule:** copy the layout and the data-driven icon
  idea, never their sprite files (copyrighted).

## Sources

- CS1 ColossalFramework.UI (UIView / AddUIComponent): https://skylines-modding-docs.readthedocs.io/en/master/modding/Development/How-to-Use-ColossalFramework.UI.html
- CS1 UI Framework (wiki): https://wiki.biligame.com/csl/UI_Framework
- CS2 HookUI (UI hook framework): https://github.com/Captain-Of-Coit/hookui-framework
- CS2 Gooee (React component framework): https://thunderstore.io/c/cities-skylines-ii/p/Cities2Modding/Gooee
- CS2 code-modding dev diary: https://www.paradoxinteractive.com/games/cities-skylines-ii/modding/dev-diary-3-code-modding
- "Biggest regret" (mod support at launch): https://www.pcgamer.com/cities-skylines-2-boss-says-lack-of-mod-support-is-the-biggest-regret-we-have
- CS2 modding guide (community): https://github.com/BrokeAssSoftware/cs2-modding-guide
