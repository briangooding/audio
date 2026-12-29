# audio

One folder per project (`ear-trainer/`, `audio-sampling/`, `photo-to-frequency/`, `wind-morph/`,
`infinite-bow/`). Add new audio projects as new folders and list them in `README.md`.

## Standing rule: plugin updates never break a project that uses the plugin

Plugins get used inside the user's music projects. Changing one carelessly can break those projects
(a different plugin ID, renamed parameters or a changed saved-state format makes the host fail to load
or silently reset them, and a changed sound changes a finished mix). The user wants plugins numbered
**1.x.x** and updated in place, without breaking anything:

- A plugin keeps one name, plugin code, bundle ID and saved-state type for good.
- **Minor** version (1.6.0): any change to the sound. The plugin saves a **sound version** in every
  project and plays each project with the sound it was made with. New instances use the newest sound,
  and every older sound stays bit-identical. Gate new sound behind it.
- **Patch** version (1.5.1): fixes that never change the sound.
- **Major** (2.0.0) only when old projects can't be kept working, and then as a separate plugin with new IDs.
- Never remove or rename a parameter ID; only add parameters. Keep every old saved state and patch loadable.
- Before each release, check the new build against the previous releases (state in, identical sound out).
- CI builds, tests and ships only the current plugin, Windows only.
- Document each minor version in its own section of that plugin's `README.md`.

Wind Morph has moved to this scheme (1.5.0). Infinite Bow and Photo Freq still use the older one
(each change a new numbered plugin: Infinite Bow 2, Photo Freq 4, ...). Move each to this scheme
the next time it changes, keeping its existing numbered plugins frozen so projects that use them keep loading.

Each plugin's folder has a `CLAUDE.md` with the details. This file holds the main rules: if a folder's
file disagrees, follow this one and fix that file.

## Link to the output when it is ready (all projects)

Whenever something the user can download or open is ready (a CI build, a release, a published page,
a generated file), give the user a direct link to it in the reply. Don't just say where to find it.

- **Actions builds:** once the run for the pushed commit has finished successfully, link straight to the
  artifact's download:
  `https://github.com/<owner>/<repo>/actions/runs/<run_id>/artifacts/<artifact_id>`
  (the ids come from `gh api repos/<owner>/<repo>/actions/runs?head_sha=<sha>` and
  `.../actions/runs/<run_id>/artifacts`). Name the file and its size, and link the run too.
  If the run is still going, say so and give the run link. If it failed, say so and why.
- **Pages / published sites:** the live URL, once the deploy has finished.
- **Files in the repo:** a link to the file on GitHub (`.../blob/main/<path>`), or the raw link for a download.

## Known gap

Each folder's `.github/workflows` files (Pages, plugin builds) do not run from a subfolder. GitHub only runs
workflows from the repo's root `.github/workflows`. Wind Morph's Windows build is there
(`.github/workflows/wind-morph.yml`, filtered to `wind-morph/**`), and so is Infinite Bow's
(`.github/workflows/infinite-bow.yml`). `photo-to-frequency/.github/workflows/build.yml` still doesn't run
from this repo; give it a root workflow the same way.

## Repo blurb (all repos)

Every repo gets a one-line GitHub description (the "About" text) in the style of quiet-water-finder:
*"Find public land beside ponds, streams and springs in the US, ranked for photographing aquatic insects"*.

- Start with a verb (Find, Track, Build, Turn...), then say what it does, then for whom or for what.
- One sentence, plain words, under about 120 characters, no trailing period, no repo name, no marketing fluff.
- The README's one-sentence line under the title is the same text, so the two never drift apart.
- When creating or changing a repo or app, write the blurb first, put it in the README, and tell the user
  the exact text to paste into the repo's About box (Claude's GitHub access cannot edit repo settings).

## README standard (all repos)

Every README in every repo uses these headings, in this order. A section that doesn't apply says `N/A`
(with a short reason if useful); never delete a heading. Use "Live" (not "Open") for any label that
links to a published page.

```
# <Name>
<One-sentence blurb, same text as the GitHub description (see "Repo blurb"): verb first, what it does, who or what it's for.>
## Live            <- the published URL, or "N/A: <why>"
## What it does    <- short bullets; for multi-project repos a table: Project | What it is | Live | Folder
## How to use
## Run locally     <- exact command, or "N/A"
## How it's built
## Deploy          <- e.g. GitHub Pages from `main`, or the Actions build
```

Every app folder gets its own README in this format. Put this same rule in each repo's `CLAUDE.md`.
