# Perc Wheel
Morph between modeled Eastern and Western percussion on one wheel, for music made in a DAW

## Live
N/A: a VST3 plugin, and there is no build yet.

## What it does
Version 0.2.0 is the sound engine only, for judging the sound before the plugin is built.
Marimba, timpani and snare use the new measured engine. The other nine still use the 0.1.0 sound.

| Western | Eastern |
| --- | --- |
| Timpani | Taiko |
| Snare | Tabla |
| Marimba | Ranat ek (Thai wooden xylophone) |
| Vibraphone | Saron (Indonesian metallophone) |
| Xylophone | T'rung (Vietnamese bamboo xylophone) |
| Woodblock | Mokugyo (Japanese wooden slit drum) |

- Morphing blends two instruments into one new instrument, not a crossfade (0.1.0 engine only so far).

### 0.2.0: measured marimba, timpani and snare
- Up to 56 ringing modes per note (was 3 to 8), with pitch, level and decay measured from recordings
  at soft, medium and loud.
- The strike, snare wires, air and room are twelve noise bands that follow the recordings over time.
- Every hit differs slightly, and repeated hits add to what is still ringing.
- Average difference from the recordings on loud hits (lower is closer; 0.1.0, then 0.2.0, then two real
  takes of the same hit): marimba 17.0, 6.2, not available; timpani 21.2, 8.0, 6.5; snare 17.1, 5.3, 2.5 dB.
  The recordings compared are the ones the engine was fitted to.

### Not measured
No suitable recordings were found for taiko, ranat ek, t'rung and mokugyo. They will be modeled from
published acoustics and stay marked as unmeasured.

## How to use
N/A until the plugin is built. Planned: a wheel of instruments around one morph knob, played by MIDI.

## Run locally
In `perc-wheel/tools/`:

- `g++ -O3 -std=c++17 render.cpp -o render` renders a list of hits with the old or new engine.
- `python3 fit.py <recordings> ../Source/Measured.h` measures the recordings again.
- `python3 compare.py <recordings>` scores both engines against them.

## How it's built
C++17 with no framework code in the engine (`Source/StruckVoice.h`), so the plugin can use it unchanged. `Source/PercEngine.h` is the 0.1.0 engine.
The measurements come from the CC0 [Versilian Community Sample Library](https://github.com/sgossner/VCSL).
No recorded audio is included.

## Deploy
N/A until the plugin is built (then a Windows `.vst3` from GitHub Actions).
