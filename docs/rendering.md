# Rendering performance and asset budgets

Detail split out of CLAUDE.md. See also `docs/assets-and-memory.md` (asset compatibility, install-size,
streaming/RAM) and `docs/simcore.md` ("hooks to design in now", incl. the render-bridge LOD hook).

The simulation is cheap (see SimCore results); **rendering is the bigger risk**, as Cities: Skylines 2 showed
(over-detailed citizens, too little simplification at distance). Rendering cost depends on what the camera sees,
not on population.

- **Hardware targets** (developer's own PCs; GPUs still to be filled in):
  - *Minimum spec:* Intel i5-8400 (6 cores), 16 GB RAM, GPU: TBD. Target 30+ fps at 1080p on low/medium.
  - *Recommended / dev machine:* Intel i9-10850K (10 cores / 20 threads), 32 GB RAM, GPU: TBD. Target 60 fps at
    1080p on high.
  Every asset, effect and system is judged against the minimum spec, not the dev machine.
- **Asset budgets** live in `Modules/Core/asset_budgets.json` (triangles at LOD0, minimum LOD count, max texture
  size per category: building, landmark, prop, citizen, vehicle). Buildings declare `assetCategory` and `lods`;
  `tools/validate.py` reads the glTF/GLB files and warns on violations. Keep official content within budget;
  raise a budget only with stress-test numbers.
- **Techniques:** instancing for repeated buildings/props; Nanite where it works (check runtime-loaded glTF);
  LODs always; impostors only if profiling demands. Citizens: animation is the cost; use baked vertex-animation
  textures / shared animation for crowds, full skeletal animation only for the closest few dozen. Night lighting
  via emissive material tricks, never thousands of real lights. Shadows and lights are profiled early.
- **Rendering stress test** (on the developer's PCs, early in the Unreal phase, before real art): thousands of
  placeholder buildings at budget, a few thousand animated citizens, traffic, day/night; measure fps on both PCs.

## Prototype rendering notes (as built)

- Lumen GI + hardware ray tracing crush framerate on mid GPUs with tens of thousands of movable instances;
  the prototype disables them at startup (no Lumen GI, SSR reflections, no volumetric clouds/fog). See the
  `ApplyLiteRenderingProfile` in the Unreal game module.
- Citizens render only near the camera (SimCore `queryNear`) as cheap cube dots, distance-culled; a full GPU
  crowd (Niagara 2D sprites) is the planned replacement (memory: citizen-rendering-lod).
