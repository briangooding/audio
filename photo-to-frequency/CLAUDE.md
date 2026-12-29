# Working on this repository

The root `CLAUDE.md` holds the main rules. Its "plugin updates never break a project that uses the
plugin" rule applies here.

- Photo Freq still uses numbered plugins (Photo Freq 2, 3, 4, ...). Move it to the 1.x.x scheme **the
  next time it changes**, keeping the existing numbered plugins frozen so projects that use them keep
  loading.
- Do not add new numbered plugins.
- A sound change is a new minor version with a new sound version saved in each project. A fix that never
  changes the sound is a patch version.
- Only test the current plugin locally. No need to build or check the frozen ones.
- CI builds, tests and ships only the current plugin, Windows only. `.github/workflows/build.yml` in this
  folder does not run from a subfolder; it needs a workflow in the repository's root `.github/workflows`.
- Document each minor version in its own section of `README.md`.
