# Sampler

Installable web app (PWA) for iPhone: record audio, trim it with draggable handles, export MP3 or WAV.
No build step. MP3 encoding runs on-device via [lamejs](https://github.com/zhuker/lamejs) (LGPL, in `vendor/`).

## Run
Mic access needs HTTPS (or `localhost`). Easiest: GitHub Pages. In repo Settings > Pages set Source to
"GitHub Actions"; pushes to `main` deploy via `.github/workflows/pages.yml`.
Locally: `python3 -m http.server 8000` and open `http://localhost:8000`.

On iPhone: open the HTTPS URL in Safari > Share > Add to Home Screen.

## iOS limits
Web apps can't capture other apps' system audio, so recording uses the microphone (it hears your speaker).
iOS may pause mic capture when the page is backgrounded; the app reports any gap.
For a clean digital copy: Screen Recording (mic off), then use **Import audio** to trim and export.
