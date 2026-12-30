# Working on this repository

The root `CLAUDE.md` holds the main rules. Its "plugin updates never break a project that uses the
plugin" rule applies here.

- Photo Freq 3 is on the 1.x.x scheme (since 1.0.0) and is updated in place. Its name, plugin code `Ptf5`,
  bundle ID and state type `PhotoFreq3` stay for good. Its version is the last argument of its
  `ptf_add_plugin` line in `CMakeLists.txt`.
- The download (`PhotoFreq3-<version>-Windows`) carries the version and holds only the `.vst3`; CI reads the version
  from `CMakeLists.txt`. The `.vst3` file name never changes, so a new build replaces the installed one.
- Do not add new numbered plugins. The four older ones are frozen but share these sources, so put any new
  behavior behind `PluginConfig::isFreq3`.
- Projects and patches save `soundVersion` (1 today; missing also means 1).
- Notes start with random phases, so two renders never match. To compare builds sample for sample, give
  `SynthEngine::random` the same fixed seed in both.
- A sound change is a new minor version with a new sound version saved in each project. A fix that never
  changes the sound is a patch version.
- Only test the current plugin locally. No need to build or check the frozen ones.
- CI (`.github/workflows/photo-freq.yml` at the repository root) builds, tests and ships only the current
  plugin, Windows only.
- Document each minor version in its own section of `README.md`.
