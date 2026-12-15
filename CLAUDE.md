# Working on Wind Morph

Standing rule (see the root `CLAUDE.md`): every requested modification is a **new numbered variant**
(Wind Morph 2, Wind Morph 3, ...), never an in-place edit of the shipped one, so projects that already
use an older version keep working.

Current shipped version: **Wind Morph** (variant 1): product name `Wind Morph`, plugin code `Wmp1`,
bundle ID `com.windmorph.plugin`. Do not change these or the parameter IDs, patch format or saved state
of variant 1.

To add variant N:
- Give it its own product name ("Wind Morph N"), plugin code (`WmpN`), bundle ID
  (`com.windmorph.pluginN`), and saved-state type so hosts treat it as a separate plugin.
- Select it with a `WM_VARIANT` setting in `Source/PluginConfig.h` and `CMakeLists.txt`, building on the
  previous variant and leaving the older code paths unchanged (mirror how `infinite-bow/` does it).
- Keep `.wmpatch` files loadable by newer variants.
- Test only the newest variant locally. CI (`.github/workflows/wind-morph.yml`) ships only the newest,
  Windows only; update its target names and the HostCheck dependency.
- Add a section for the new version in `README.md`.
