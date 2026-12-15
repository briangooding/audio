# audio

One folder per project (`ear-trainer/`, `audio-sampling/`, `photo-to-frequency/`, `wind-morph/`,
`infinite-bow/`). Add new audio projects as new folders and list them in `README.md`.

## Standing rule: every change to a plugin ships as a new numbered version

Plugins get used inside the user's music projects. Changing one in place can break those projects
(a different plugin ID, renamed parameters or a changed saved-state format makes the host fail to load
or silently reset them). So when the user asks for a modification to a plugin:

- Do **not** edit the shipped version. Add the **next numbered variant** (Wind Morph 3, Infinite Bow 2,
  Photo Freq 4, ...), building on the previous one, unless the user says otherwise.
- Each variant has its own product name, plugin code, bundle ID and saved-state type, so the host sees it
  as a separate plugin and every older version keeps loading and sounding exactly as before.
- Older variants stay in the sources unchanged. Only test the newest one locally.
- CI builds, tests and ships only the newest variant, Windows only.
- Document each version in its own section of that plugin's `README.md`.

Each plugin's folder has a `CLAUDE.md` with the details.

## Known gap

Each folder's `.github/workflows` files (Pages, plugin builds) do not run from a subfolder. GitHub only runs
workflows from the repo's root `.github/workflows`. The `wind-morph` and `infinite-bow` build workflows were
removed from the `apps` repo; their last versions are in that repo's git history.

## README standard (all repos)

Every README in every repo uses these headings, in this order. A section that doesn't apply says `N/A`
(with a short reason if useful); never delete a heading. Use "Live" (not "Open") for any label that
links to a published page.

```
# <Name>
<One sentence: what it is and who it's for.>
## Live            <- the published URL, or "N/A: <why>"
## What it does    <- short bullets; for multi-project repos a table: Project | What it is | Live | Folder
## How to use
## Run locally     <- exact command, or "N/A"
## How it's built
## Deploy          <- e.g. GitHub Pages from `main`, or the Actions build
```

Every app folder gets its own README in this format. Put this same rule in each repo's `CLAUDE.md`.
