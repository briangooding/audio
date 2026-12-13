# Project instructions

## Branching
- `main` is the source of truth. Always create and commit work on `main`.
- At the start of every session, fetch and update to the latest `origin/main` before changing anything.
- Push changes straight to `main` (fast-forward only, never force-push), so `main` always holds the latest work.
- Do not leave work only on a side branch. If a tool or session forces a working branch, bring it up to date
  with `main` first, and also push each change to `main` afterwards.
- Do not open pull requests unless asked. Ask before deleting any branch.

## App notes
- Static PWA, no build step: `index.html`, `app.js`, `styles.css`, `sw.js`, `vendor/lame.min.js`.
- Bump `VERSION` in `sw.js` whenever cached files change, or phones keep serving the old copy.
