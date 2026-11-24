# Disk space and installing things

Detail split out of CLAUDE.md. The short rule (keep in mind every time) is in CLAUDE.md; this is the full
budget and the keep-downloads-small notes.

The developer wants to be able to uninstall and clean up anything once it's no longer needed.

**Rule: before downloading or installing anything** (programs, SDKs, engine versions, plugins, packages,
libraries, models, sample assets), tell the user, and wait for a yes:
1. what it is and why it's needed
2. **download size and installed size** (check the current number; if unknown, say so and give an estimate)
3. **exact download and install location** (full path), plus any caches or extra folders it creates
4. how to uninstall it and clean up its leftovers

After installing, add an entry to `docs/INSTALLED.md` (name, version, date, size, location, uninstall steps).
Prefer installing into known, easy-to-delete locations; avoid scattering files. Never delete anything from
the list without asking either.

**Approximate storage budget** (estimates; check current sizes before installing):

| Item | Approx. size | Usual location (Windows) | Needed when |
|---|---|---|---|
| Git + Git LFS | ~0.5 GB | `C:\Program Files\Git` | now |
| CMake | ~0.1 GB | `C:\Program Files\CMake` | now (SimCore) |
| Python + jsonschema | ~0.2 GB | `%LOCALAPPDATA%\Programs\Python` | now (module validator) |
| Claude Code (+ Node.js if required) | ~0.3 GB | `%USERPROFILE%\.claude`, `C:\Program Files\nodejs` | now |
| Visual Studio 2022 Community, "Desktop development with C++" (+ "Game development with C++" for Unreal) | ~10-45 GB | `C:\Program Files\Microsoft Visual Studio` + shared cache in `C:\ProgramData\Microsoft\VisualStudio\Packages` | now (C++), more for Unreal |
| Epic Games Launcher | ~1-2 GB | `C:\Program Files\Epic Games\Launcher` | Unreal phase |
| Unreal Engine 5.8 (Windows only, no extra target platforms, no debug symbols) | ~40-70 GB | `C:\Program Files\Epic Games\UE_5.8` (can be another drive) | Unreal phase |
| Unreal engine shared cache (DerivedDataCache) | grows to 10-50 GB | `%LOCALAPPDATA%\UnrealEngine\Common\DerivedDataCache` | Unreal phase |
| Project: Unreal `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` | 5-30 GB, regenerable | inside the project folder | Unreal phase |
| Project source + modules (git repo) | <1 GB now; art grows it | project folder | always |
| SimCore build folder | ~0.01 GB, regenerable | `SimCore/build/` | now |

Plan for **~150 GB free** on a fast SSD for the Unreal phase; ~20-50 GB is enough until then.
Everything marked "regenerable" can be deleted any time to reclaim space; it gets rebuilt when needed.

## Keeping downloads small

**Engine install (developer PC):** Epic Launcher → Options: Windows target only, no "Editor symbols for
debugging" (tens of GB), no starter content/templates/feature packs; keep Engine Source. Mac/Linux builds of the
game come later (Linux: Epic cross-compile toolchain, a few GB; Mac: needs a Mac).

**Game package:**
- Disable every Unreal plugin we don't use (in the `.uproject`), e.g. VR/OpenXR, mobile/AR, online services we
  haven't chosen, MetaHuman, Groom/hair, Chaos Vehicles, Unreal's Water plugin (we write our own). Disabled plugins
  are not packaged and the editor starts faster. **Ask before enabling any plugin**, saying what it adds and roughly
  how much size.
- Shipping configuration; cook only the maps in use; no starter/test content; no debug files in player builds.
- Compressed pak files (Oodle).
- Textures dominate game size: asset budgets (docs/rendering.md) are the main size control.
- Optional content ships as separate modules (folder/zip loaded at runtime), not in the base download.
