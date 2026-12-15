# Sampler

**Open the app:** https://briangooding.github.io/audio-sampling/  
**Project folder:** https://github.com/briangooding/audio/tree/main/audio-sampling

Installable web app (PWA) for iPhone: record audio, trim it with draggable handles, export MP3 or WAV.
No build step. MP3 encoding runs on-device via [lamejs](https://github.com/zhuker/lamejs) (LGPL, in `vendor/`).

## Run
Mic access needs HTTPS (or `localhost`). Easiest: GitHub Pages. In repo Settings > Pages set Source to
"GitHub Actions"; pushes to `main` deploy via `.github/workflows/pages.yml`.
Locally: `python3 -m http.server 8000` and open `http://localhost:8000`.

On iPhone: open the HTTPS URL in Safari > Share > Add to Home Screen.

## Long recordings
Very long clips are imported in pieces (the app asks which minute to start from). Each cut keeps 1.5 s of overlap
with its neighbour; **Merge pieces** lines them up exactly and joins them into one MP3, one piece at a time,
so memory stays low.

## iOS limits
Web apps can't capture other apps' system audio, so recording uses the microphone (it hears your speaker).
iOS may pause mic capture when the page is backgrounded; the app reports any gap.
For a clean digital copy: Screen Recording (mic off), then use **Import audio** to trim and export.
