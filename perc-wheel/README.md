# Perc Wheel
Morph between modeled Eastern and Western percussion on one wheel, for music made in a DAW

## Live
N/A: a VST3 plugin, and there is no build yet.

## What it does
Version 0.1.0 is the sound engine only, for judging the sound before the plugin is built.

| Western | Eastern |
| --- | --- |
| Timpani | Taiko |
| Snare | Tabla |
| Marimba | Ranat ek (Thai wooden xylophone) |
| Vibraphone | Saron (Indonesian metallophone) |
| Xylophone | T'rung (Vietnamese bamboo xylophone) |
| Woodblock | Mokugyo (Japanese wooden slit drum) |

- Each instrument is a set of ringing modes struck by a short pulse.
- Morphing blends the modes, so you hear one new instrument, not a crossfade.
- The values come from general acoustics and were set by hand. None was measured from a recording.

## How to use
N/A until the plugin is built. Planned: a wheel of instruments around one morph knob, played by MIDI.

## Run locally
From `perc-wheel/`: `g++ -O2 -std=c++17 tools/demo.cpp -o demo && ./demo .` writes three raw
32-bit float, 48 kHz, mono files (`western.f32`, `eastern.f32`, `morph.f32`).

## How it's built
C++17 with no framework code in the engine (`Source/PercEngine.h`), so the plugin can use it unchanged.

## Deploy
N/A until the plugin is built (then a Windows `.vst3` from GitHub Actions).
