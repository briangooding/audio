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
- **Wind Morph 3** (`WM_VARIANT 2`): `Wind Morph 3`, `Wmp3`, `com.windmorph.plugin3`, state type `WindMorph3`.
  Adds Eastern playing (`wm::Tradition` per Eastern instrument, in `Instruments.cpp`; parameters
  `tradition`, `tuning`, `tonic`, `drone`). Behind `#if WM_VARIANT >= 2` and `PerformanceParams::eastern`;
  the Wind Morph 2 build's output was checked to be bit-identical to before (keep it that way), and western instruments are bit-identical with it on
  (both tested; ornament randomness uses its own RNG so the sound's noise sequence never changes).
- **Wind Morph 4** (`WM_VARIANT 3`): `Wind Morph 4`, `Wmp4`, `com.windmorph.plugin4`, state type `WindMorph4`.
  Adds traditional ranges (`wm::traditionalRange` and `wm::heardRange` in `Instruments.cpp`; parameter
  `range`, Traditional / Any note). Notes outside the range are dropped in `handleMidi` (with their
  note-offs); the engine and the sound of every note that plays are unchanged from Wind Morph 3. The
  keyboard (`RangeKeyboard`, A1 to C8) greys out silent keys and marks the ends. `InstrumentDef::lowNote/highNote`
  are left as they were for the older versions' interface and tests.
- **Wind Morph 5** (`WM_VARIANT 4`): `Wind Morph 5`, `Wmp5`, `com.windmorph.plugin5`, state type `WindMorph5`.
  Adds measured radiation (`wm::Radiation`, `findRadiation` in `Instruments.cpp`, fitted with
  `tools/measure/` to the University of Iowa recordings): a filter chain per instrument on the model's
  output, blended by the morph, with each note brought back to its Wind Morph 4 loudness. Behind
  `PerformanceParams::measured`; off, and for instruments without one, the output is bit-identical to
  Wind Morph 4 (tested). No new parameters.

The next change is **Wind Morph 6** (`WM_VARIANT 5`, `Wmp6`, `com.windmorph.plugin6`, state type `WindMorph6`).

To add variant N:
- Give it its own product name ("Wind Morph N"), plugin code (`WmpN`), bundle ID
  (`com.windmorph.pluginN`), and saved-state type so hosts treat it as a separate plugin.
- Select it with `WM_VARIANT` in `Source/PluginConfig.h` and add a `wm_add_plugin(...)` line in
  `CMakeLists.txt`, building on the previous variant and gating new code with `#if WM_VARIANT >= N` (or a
  runtime flag) so older variants stay unchanged.
- Keep `.wmpatch` files loadable by newer variants.
- Test only the newest variant locally (`WindMorphNRenderTest`, `WindMorphNHostCheck`). CI
  (`.github/workflows/wind-morph.yml` at the repository root) ships only the newest, Windows only; update the three `env:` lines.
- Add a section for the new version in `README.md`.
