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
- A fix that never changes the sound is a patch version. The version is in `CMakeLists.txt`.
- The download (`InfiniteBow-<version>-Windows`) carries the version and holds only the `.vst3`; CI reads the version
  from `CMakeLists.txt`. The `.vst3` file name never changes, so a new build replaces the installed one.
- Before each release run `InfiniteBowCompatCheck` against every earlier release: all must be identical.
- CI (`.github/workflows/infinite-bow.yml` at the repository root) builds, tests and ships only the
  current plugin, Windows only.
- Document each minor version in its own section of `README.md`.
