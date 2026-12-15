# Working on Wind Morph

Standing rule (see the root `CLAUDE.md`): every requested modification is a **new numbered variant**
(Wind Morph 2, Wind Morph 3, ...), never an in-place edit of the shipped one, so projects that already
use an older version keep working.

Shipped versions (never change a shipped version's name, plugin code, bundle ID, parameter IDs, patch
format, saved-state type or sound):
- **Wind Morph** (`WM_VARIANT 0`): `Wind Morph`, plugin code `Wmp1`, bundle ID `com.windmorph.plugin`, state type `WindMorph`.
- **Wind Morph 2** (`WM_VARIANT 1`): `Wind Morph 2`, `Wmp2`, `com.windmorph.plugin2`, state type `WindMorph2`.
  Adds instrument on/off, reference recordings and the realism upgrades. Its extras are behind
  `#if WM_VARIANT >= 1` and `PerformanceParams::enhanced`; with them off the engine's
  output was checked to be bit-identical to version 1 when this was added (keep it that way).

The next change is **Wind Morph 3** (`WM_VARIANT 2`, `Wmp3`, `com.windmorph.plugin3`, state type `WindMorph3`).

To add variant N:
- Give it its own product name ("Wind Morph N"), plugin code (`WmpN`), bundle ID
  (`com.windmorph.pluginN`), and saved-state type so hosts treat it as a separate plugin.
- Select it with `WM_VARIANT` in `Source/PluginConfig.h` and add a `wm_add_plugin(...)` line in
  `CMakeLists.txt`, building on the previous variant and gating new code with `#if WM_VARIANT >= N` (or a
  runtime flag) so older variants stay unchanged.
- Keep `.wmpatch` files loadable by newer variants.
- Test only the newest variant locally (`WindMorphNRenderTest`, `WindMorphNHostCheck`). CI
  (`.github/workflows/wind-morph.yml`) ships only the newest, Windows only; update the three `env:` lines.
- Add a section for the new version in `README.md`.
