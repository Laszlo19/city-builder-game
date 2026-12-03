# Decisions log

Detail split out of CLAUDE.md. The locked-in choices and why, so they aren't re-litigated.

| Decision | Choice | Why |
|---|---|---|
| Engine | Unreal Engine 5.8 | rendering, instancing, tooling; MCP plugin available |
| Core language | C++ (C++20), standalone | same language as Unreal, no FFI bridge; Rust considered and rejected for added complexity |
| Scale target | 1M first, scale towards 10M | 1M real citizens already exceeds current city builders |
| Population model | every citizen real; LOD changes update cost only | SimCity 2013 lesson |
| Traffic | road graph + zone-pair route cache + congestion costs | flow fields don't fit many-destination commutes |
| Modding | modules = official content format; JSON + Lua + glTF/PNG | easy for us = easy for modders |
| Module packaging | folder in dev, `.zip` for distribution, read identically | like Factorio |
| Missing content | core placeholders preserving original data | saves never break |
| Cross-module content | allowed (additions), per-building `requires` | Mountain, themed packs add to other modules |
| Moving things | one core logistics + one dispatch service | waste, mail, goods, hearses, fire trucks are the same problem |
| Tourists | real visitor entities | consistent with "no fake population" |
| Platforms | Windows, macOS, Linux; no consoles | solo dev; certification, devkits, controller UI |
| Online | offline-first; every online feature optional and graceful | SimCity 2013 always-online lesson (see docs/future-design.md) |
| Regions | periodic async exchange, real cross-city commuters, AI fallback | SimCity 2013 regions without its flaws (see docs/future-design.md) |
| Military | late module; temporary damage; snapshot attacks | fun without destroying others' work (see docs/future-design.md) |
| Version control | git + LFS on GitHub (free tier) | backups, safe AI-driven changes |
| UI | first-class focus; one framework, every module (incl SimCore) hooks in via named bindings/commands; panels are data; UMG/Common UI player + ImGui debug; debug is a module | learn from CS2's weak, unmoddable launch UI |
| Research | study Cities: Skylines (and peers) before designing any system | learn from their wins and mistakes |
| Hardware targets | min i5-8400/16 GB, rec i9-10850K/32 GB (GPUs TBD) | the developer's own two PCs |
| Asset budgets | per-category limits, checked by the validator | rendering, not simulation, is the main risk |
| Repo layout | Unreal project nested in `CityBuilder/`, not at repo root | keep engine-agnostic SimCore and Modules clearly separate from the engine project |
