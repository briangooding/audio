# Working on Wind Morph

Versioning (since 1.5.0, see the root `CLAUDE.md`): Wind Morph is **one plugin, numbered 1.x.x, that
updates in place** without breaking projects that already use it. It keeps the original's name
`Wind Morph`, plugin code `Wmp1`, bundle ID `com.windmorph.plugin` and state type `WindMorph`: never change them.

- The version is `project(WindMorph VERSION ...)` in `CMakeLists.txt`.
- The download (`WindMorph-<version>-Windows`) carries that version and holds only the `.vst3`; CI reads
  the version from `CMakeLists.txt`. The `.vst3` file name never changes, so a new build replaces the installed one.
- **Minor** (1.6.0, ...): any change to the sound. Add a new **sound version** (`soundNames` in
  `Source/PluginConfig.h`; bump `WM_VARIANT` only if code must be compiled out of the old builds, normally
  not) and gate the new behavior with `getSoundVersion() >= N` (processor) or a runtime flag/table entry
  (`findRadiation`'s `since`). Every older sound version must stay bit-identical. Add its line to the Sound
  menu in `PluginEditor.cpp`.
- **Patch** (1.5.1, ...): fixes that don't change the sound of any sound version.
- **Major** (2.0.0): only for a change that can't keep old projects working, and then as a new plugin
  (new name, code, bundle ID, state type). Avoid it.
- Every project saves `soundVersion`; one without it infers it from its state type (`WindMorph` = 1.0,
  `WindMorphN` = sound N-1). New instances get the newest.
- Never remove or rename a parameter ID or change a parameter's range or choices; only add parameters
  (`loadState` fills in missing ones with defaults). Keep every old state type and `.wmpatch` loadable.
- Before each release run `WindMorphCompatCheck` against every earlier release's VST3 (build them from
  their commits, e.g. in a git worktree): all must report "identical".
- Test locally with `WindMorphRenderTest`, `WindMorphHostCheck`. CI ships only `WindMorph` (Windows).
- Add a "Wind Morph 1.x.0" section to `README.md` and a row to its Sound table.

**Frozen legacy builds.** Before 1.5.0 each change was a separate plugin. These stay in the sources so
projects that use them keep loading. Never change their `wm_add_plugin` lines or their sound; the code
they compile must keep behaving the same (`getSoundVersion()` returns `WM_VARIANT` in them).

Shipped versions (sound versions 1.0 to 1.4; never change their name, plugin code, bundle ID, parameter IDs,
patch format, saved-state type or sound):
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
- **Wind Morph 1.5.0** (`WM_VARIANT 5`, the `WindMorph` target): the original plugin's IDs, updating in place,
  with the Sound menu. Sound 1.5 adds measured Eastern instruments (dizi, bansuri, duduk, ney, shakuhachi:
  `Radiation::even`/`breathDb` plus a filter, `since = 5` in `findRadiation`), fitted with
  `tools/measure/fit_east.py` to Freesound recordings. Older sounds and other instruments are bit-identical.
- **Wind Morph 1.6.0** (still `WM_VARIANT 5`; everything is chosen at run time): sound 1.6, behind
  `PerformanceParams::living` (`WindVoice::livingBlock`, `struct Living`; needs `eastern`). Half-holes that follow
  the slide, shaped meend, yuri on its own breath-driven clock, per-note jitter from a hash (`WindVoice::jitter`),
  the dizi's membrane added after the radiation, attack air, `Intonation::setTrust` during slides. It has its own
  RNG (`liveRng`), so older sounds' noise never changes. Adds the bool parameters `a_refAttack`/`b_refAttack`
  ("Model attacks", default off, last in the layout). Suona, shehnai, hichiriki, xiao, hulusi, bawu and sheng get
  `Radiation::voiced` entries (`since = 6`): set by hand, **not** fitted to recordings, and labeled "voiced" in the
  interface. Never call them measured; once there are clean recordings, fit them as a new sound version.
  `tools/measure/voicing.py` compares sounds 1.5 and 1.6 note by note.
- **Wind Morph 1.7.0** (still `WM_VARIANT 5`): sound 1.7, behind `PerformanceParams::tongued` (`WindVoice::startTongue`, all
  instruments). A tongued note starts with the jet, reed or lips moved at the note's pitch until the breath has arrived,
  then hands over to the bore; slurs, and notes re-tongued while the last one still sounds, don't use it. The movement is only
  added inside `if (tongueLeft > 0)`, so older sounds run the same arithmetic. No new parameters. The constants at the top of
  `WindModel.cpp` were tuned on the model's own attack time, overshoot and cracks, **not** fitted to recordings. Never call them measured.
- **Wind Morph 1.8.0** (still `WM_VARIANT 5`): sound 1.8, behind `PerformanceParams::poised` (needs `tongued`). Attack settings per
  exciter (`WindVoice::poiseTongue`), the tube's length crossfaded on a re-tongued note (`readTube`), the remembered tuning eased in
  (`easeTuningIn`), a ceiling on each bore's level (`holdLevel`), a faster-falling radiation gain, and a morph's two bores really pulled into
  step (the `setTarget` after `alignPhases`' nudge). No new parameters. Its constants were searched on the model's own behavior,
  **not** fitted to recordings. Never call them measured. Compare settled tones by the median of several takes with
  different noise: many notes have two settled tones, so single takes mislead.
- **Wind Morph 1.9.0** (still `WM_VARIANT 5`): sound 1.9, behind `PerformanceParams::dynamics`. The breath sets loudness and brightness
  after the waveguides (`breathLoudness`, `breathShine`; velocity 0.8 keeps 1.8's level). Cones read the bore at its full length
  (`reedFullGain`), with a lower low cut (`reedDC`) and a firmer start (`reedTongue`). `Radiation::evenHigh` gives the clarinet high even harmonics. `findRadiation` has `since = 9` entries (the same filters,
  new trims) **before** the older ones: the first match wins. All set by hand; never call them measured. No new parameters.
- **Wind Morph 1.10.0** (still `WM_VARIANT 5`): sound 1.10, behind `PerformanceParams::openPipe` and `Radiation::openBore`. Dizi, xiao, shakuhachi,
  bansuri and ney run a fourth waveguide (`WindVoice::tickOpen`, `openModel`): a non-inverting loop one period long, a tanh jet with an offset, and two
  one-pole lags in the jet (without them the even harmonics vanish). The dimo (`tickMembrane`) is a stiffening oscillator coupled to the bore; new
  parameter `dimoTension` ("Dimo Tension", default 0.5, last in the layout). `findRadiation` has `since = 10` entries first. Every other instrument is
  bit-identical to 1.9. An open pipe does not start by itself: the tongue starts it, and `wake` does when a held note morphs into it or the breath rises slowly. The jets and the dizi's and ney's filters were fitted to recordings (`tools/measure/fit_open.py`); the membrane, tonguing, noise and overblow constants were set by hand
  against measurements. Keep `skinDamping` above about 0.12: below it the membrane turns to noise. The window is the Stage layout (Play and Shape pages);
  its pad moves the morph and both instruments' `breath`.
- **`reference-samples/`** are in the repository only, not in the download or the plugin. Only CC0 or CC BY recordings, with credit in
  `CREDITS.md` (written by `make_reference.py`). Never Pianobook samples: its license forbids sharing or re-synthesis.

**Two sounds were written for 1.10 at the same time (2026-12-30); ask the user before releasing or merging either into `main`:**

- The Eastern open pipes above (branch `br/dreamy-edison-5606st`): asked for by the user, finished and tested, with the Stage window.
- **Eight western instruments** fitted to the Iowa pp, mf and ff scales (branch `br/wind-morph-1.10-sound`, engine only): waiting for the user to
  approve the before/after audio. It also uses `since = 10`. If the Eastern flutes are released first, it becomes sound 1.11 (Wind Morph 1.11.0); its engine changes
  need merging with the ones above, plus the plugin wiring, tests, README and CompatCheck.
- Offered to the user, not yet agreed: suggestions 3 to 5 of the Eastern list.
- A push that changes `wind-morph/` starts a build, so put `[skip ci]` in the message of a commit that only changes notes.
