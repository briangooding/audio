# Working on this plugin

Same conventions as the photo-to-frequency repository:

- Each new version requested is a **new plugin variant** with the next number
  in its name (Infinite Bow 2, Infinite Bow 3, ...), unless the request says
  otherwise. Add it as the next `IB_VARIANT` in `Source/PluginConfig.h` and
  `CMakeLists.txt` (new plugin code, bundle id and state type), building on the
  previous one; older variants stay in the sources unchanged.
- Only test the newest variant locally.
- CI (`/.github/workflows/infinite-bow.yml` at the repository root) builds,
  tests and ships **only the newest variant, Windows only**. Update its `env:`
  block (and the HostCheck dependency in `CMakeLists.txt`) when adding a version.
- Document each new version in its own section of `README.md`.
