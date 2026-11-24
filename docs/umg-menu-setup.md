# Building the main menu visually (UMG)

The code side is done. The game now looks for a **Widget Blueprint** called `WBP_CityMenu` and, if it
exists, shows it as the main menu. Until you create it, the old Slate menu still shows — so nothing
breaks while you work.

This is the visual, drag-and-drop workflow. You won't write code — the one scripting step is clicking
to connect a button to a ready-made action.

## One-time setup

1. **Open the project** in Unreal Editor (double-click `CityBuilder.uproject`). It's already built, so
   it should open without a compile prompt.
2. In the **Content Browser** (bottom panel), make a folder named `UI` under `Content`
   (right-click → New Folder). The final path must be `Content/UI`.
3. Inside `UI`, **right-click → User Interface → Widget Blueprint**.
   - If it asks for a **parent class**, pick `CityMenuWidget` (search it under "All Classes").
   - If it doesn't ask, it creates a plain one — then open it and do **File → Reparent Blueprint →
     `CityMenuWidget`**.
4. **Name it exactly `WBP_CityMenu`** (so its path is `Content/UI/WBP_CityMenu`). If you name or place
   it differently, tell me and I'll update the one path line in `CitySimSubsystem.cpp`.

## Design it (the fun part)

5. Double-click `WBP_CityMenu` to open the **Designer**.
6. From the **Palette** (left), drag widgets onto the canvas: a `Vertical Box` to stack things, then
   `Button`s, `Text` blocks, an `Image` for a background/logo. Drag to position; set colors, fonts and
   sizes in the **Details** panel (right). It updates live — no compiling.
7. Give each button its action:
   - Select a button → in **Details**, scroll to **Events** → click the **+** next to **On Clicked**.
   - That drops you in the **Graph** with an "On Clicked" node. Drag off its right-hand pin, type the
     action name, and pick it: **New City** for the New button, **Load City** for Load, **Quit Game**
     for Quit. Connect the white arrows. That's the whole "code" step.
8. (Optional, nice-to-have)
   - Select the Load button → **Details → Behavior → Is Visible** → **Bind** → `Has Save`, so Load
     only shows when there's a save (like the Slate menu did).
   - Add a Text block for the loading message → bind its **Text** to `Get Status Text` and its
     visibility to `Is Busy`.
9. **Compile** (top-left) and **Save**.

## See it

10. Press **Play** (or run the game). The menu you designed appears automatically; the Slate fallback
    steps aside. Change the design anytime — just edit `WBP_CityMenu` and save; no rebuild needed.

## How it's wired (for reference)

- `UCityMenuWidget` (C++, `CityMenuWidget.h/.cpp`) is the base class. It exposes `NewCity`, `LoadCity`,
  `QuitGame` (callable from the designer) and `HasSave` / `IsBusy` / `GetStatusText` (for bindings). It
  holds no game state — it just calls the simulation subsystem, exactly like the Slate menu did.
- `CitySimSubsystem` loads `/Game/UI/WBP_CityMenu` on start; if absent, it uses the Slate `SCityMenu`.
- Next step once you're happy: do the same for the HUD (a `WBP_CityHud`), and optionally enable the
  **Common UI** plugin for input/focus polish (see docs/ui.md).
