# Working on this plugin

The root `CLAUDE.md` holds the main rules. Its "plugin updates never break a project that uses the
plugin" rule applies here.

- Infinite Bow is on the 1.x.x scheme since 1.1.0: one plugin, updated in place, keeping the name `Infinite Bow`,
  plugin code `Ibw1`, bundle ID `com.infinitebow.plugin` and state type `InfiniteBow` for good.
- Do not add new numbered plugins (Infinite Bow 2, ...).
- A sound change is a new minor version. Add a sound version (`soundNames` and `latestSound` in `Source/PluginConfig.h`),
  gate the new behavior with `BowSettings::sound >= N`, and keep every older sound bit-identical.
- Projects save `soundVersion`. One without it is from before 1.1.0 and plays sound 1.0 (index 0).
- Sound 1.1 (index 1): `PitchTracker::setChordAware`, and `expressive` in `BowEngine::process` (pick level, Glide as a total time).
- Sound 1.2 (index 2): `natural` in `BowEngine::process` and `BowEngine::naturalString` (`struct Harmonics`): each harmonic of the guitar is measured, then held by an
  oscillator; `bloom` grows it; `handedOver`/`hold`/`directGain` pass a note from the guitar's own pick to the bow; `fine`/`leader` tune it before it is heard.
  `PitchTracker::setOctaveAware`. Placement and Strings color it around their defaults (`color`, `homePlacement`), which leave the approved tone alone.
  The user approved it by ear on `tools/guitar/` demos: bloom and brightness are set by hand, never call them measured. Test sound changes on **real** guitar
  recordings: simulated plucks hid the octave jumps, the wobble and the harmonizer effect. In audio for the user, don't mix old and new versions in one file without saying so clearly.
- A fix that never changes the sound is a patch version. The version is in `CMakeLists.txt`.
- The download (`InfiniteBow-<version>-Windows`) carries the version and holds only the `.vst3`; CI reads the version
  from `CMakeLists.txt`. The `.vst3` file name never changes, so a new build replaces the installed one.
- Before each release run `InfiniteBowCompatCheck` against every earlier release: all must be identical.
- CI (`.github/workflows/infinite-bow.yml` at the repository root) builds, tests and ships only the
  current plugin, Windows only.
- Document each minor version in its own section of `README.md`.
