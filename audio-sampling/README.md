# Sampler

Record audio on your iPhone, trim it with draggable handles and export MP3 or WAV

## Live
https://briangooding.github.io/audio/audio-sampling/

## What it does
- Record audio, trim it with draggable handles, export MP3 or WAV
- **Long recordings:** very long clips are imported in pieces (the app asks which minute to start from). Each cut keeps 1.5 s of overlap with its neighbour; **Merge pieces** lines them up exactly and joins them into one MP3, one piece at a time, so memory stays low.

## How to use
On iPhone: open the Live link in Safari > Share > Add to Home Screen.

**iOS limits:** web apps can't capture other apps' system audio, so recording uses the microphone (it hears your speaker). iOS may pause mic capture when the page is backgrounded; the app reports any gap. For a clean digital copy: Screen Recording (mic off), then use **Import audio** to trim and export.

## Run locally
Mic access needs HTTPS (or `localhost`):

```bash
python3 -m http.server 8000
```

Then open `http://localhost:8000`.

## How it's built
No build step. MP3 encoding runs on-device via [lamejs](https://github.com/zhuker/lamejs) (LGPL, in `vendor/`).

## Deploy
This folder is served by the `audio` repo's GitHub Pages (deploy from `main`, root folder), so pushes to `main` publish it. The `.github/workflows/pages.yml` in this folder is unused: GitHub only runs workflows from the repo root. After a change to cached files, bump `VERSION` in `sw.js` so phones fetch the new copy.
