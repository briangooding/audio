# Ear Trainer

Learn frequencies by ear with a live spectrum, tone generator, quiz and sound level meter on your phone

## Live
https://briangooding.github.io/audio/ear-trainer/ (microphone needs https).

## What it does
- **Analyzer:** live spectrum (log frequency axis) plus a scrolling spectrogram, and a readout of the loudest frequency in Hz, nearest note, cents off and tonal band (bass, mids, presence...). Tap the spectrum to read any frequency.
- **Freeze:** holds the spectrum and drops an orange dot on the captured peak. Drag it (or touch anywhere on the spectrum) to play that frequency and match it to what you heard; "Play tone" holds it, "Back to captured peak" snaps back.
- **Tone:** play any 20 Hz–16 kHz tone (sine, triangle, square, saw) by slider, number, semitone/octave steps, or by tapping the spectrum. Landmark chips jump to useful frequencies.
- **Level:** sound level meter in dBA (A-weighted, how ears hear) or dBZ (flat), Fast or Slow response, with average (Leq), max, min, a 30-second history and a NIOSH safe-exposure estimate above 80 dBA. Phone mics are uncalibrated, so type in a reference meter's reading to calibrate; the offset is saved on the device. A small level readout also shows under the analyzer while the mic is on.
- **Quiz:** *Learn* mode plays a frequency per button; *Test* mode plays a hidden tone and you name it (octave or ⅓-octave levels). Spectrum is hidden until you answer. After answering, tap any frequency to compare it. Test skips 125 and 160 Hz until you tick **I’m using headphones**. Leaving a question unanswered ends the streak. Opens in Learn until you have a score. Score and streak are saved on the device.

## How to use
Current version: 1.0.1. Step-by-step practice, calibration and deploy instructions: [SOP.md](SOP.md).

Open the Live link and allow the microphone. On iPhone, tap Share, then **Add to Home Screen**.

## Run locally
Serve the folder (the microphone needs https or `localhost`):

```bash
python3 -m http.server 8000
```

Then open http://localhost:8000.

## How it's built
Single file, no dependencies. The mic is opened with echo cancellation, noise suppression and auto-gain off so tones aren't filtered. Peak frequency uses a 16384-point FFT with parabolic interpolation (about ±1 Hz).

## Deploy
This folder is the app's only home; the original `ear-trainer` repository was deleted. Edit it here. GitHub Pages serves it from this repo's `main` branch, root folder, at the Live address above.
