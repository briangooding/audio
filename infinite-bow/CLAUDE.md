# Working on this plugin

The root `CLAUDE.md` holds the main rules. Its "plugin updates never break a project that uses the
plugin" rule applies here.

- Infinite Bow has not yet moved to the 1.x.x scheme. Move it **the next time it changes**: one plugin,
  updated in place, keeping the name `Infinite Bow`, plugin code `Ibw1`, bundle ID
  `com.infinitebow.plugin` and state type `InfiniteBow`.
- Do not add new numbered plugins (Infinite Bow 2, ...).
- A sound change is a new minor version with a new sound version saved in each project. Projects saved
  before the move have none and play today's sound, bit for bit.
- A fix that never changes the sound is a patch version.
- Before the first change to the engine, add a compatibility check against the current build (state in,
  identical sound out).
- CI (`.github/workflows/infinite-bow.yml` at the repository root) builds, tests and ships only the
  current plugin, Windows only.
- Document each minor version in its own section of `README.md`.
