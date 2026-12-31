# Perc Wheel
Morph between modeled Eastern and Western percussion on one wheel, for music made in a DAW

## Live
N/A: a VST3 plugin, and there is no build yet.

## What it does
Version 0.3.0 is the sound engine only, for judging the sound before the plugin is built. All twelve
instruments now use the new engine.

| Western | Eastern |
| --- | --- |
| Timpani | Taiko |
| Snare | Tabla |
| Marimba | Ranat ek (Thai wooden xylophone) |
| Vibraphone | Saron (Indonesian metallophone) |
| Xylophone | T'rung (Vietnamese bamboo xylophone) |
| Woodblock | Mokugyo (Japanese wooden slit drum) |

- Morphing blends two instruments into one new instrument, not a crossfade (0.1.0 engine only so far).

### 0.3.0: all twelve instruments, better soft snare
- Eight instruments are measured from recordings: timpani, snare, marimba, vibraphone, xylophone,
  woodblock, saron and tabla (high and low drum, with the low drum's falling pitch).
- **Not measured:** taiko, ranat ek, t'rung and mokugyo. No suitable recordings were found, so their modes
  follow published acoustics, and their levels and decays are judged. The mokugyo's two close peaks (ratio
  1.15) come from Sunohara et al., JASA 2005; the taiko's paired heads from Suzuki and Hwang, AST 2008.
- Snare: five loudness levels and two takes each (was three, averaged), and soft hits keep their wire tail.
- Marimba and timpani sound as in 0.2.0.
- Saron has one recorded loudness, so its softer hits are estimated. So are the tabla's softest ones.

Average difference from the recordings on loud hits in dB, lower is closer. The recordings compared are the
ones the engine was fitted to.

| | 0.1.0 | 0.3.0 | Two real takes |
| --- | --- | --- | --- |
| Marimba | 17.0 | 6.3 | N/A |
| Timpani | 21.2 | 8.0 | 6.5 |
| Snare | 17.1 | 5.5 | 2.5 |
| Vibraphone | 16.6 | 4.9 | N/A |
| Xylophone | 22.7 | 5.9 | N/A |
| Woodblock | 22.9 | 8.9 | N/A |
| Saron | 19.1 | 10.3 | N/A |
| Tabla | 19.3 | 6.4 | N/A |

### 0.2.0: measured marimba, timpani and snare
- Up to 56 ringing modes per note (was 3 to 8), with pitch, level and decay measured from recordings
  at soft, medium and loud.
- The strike, snare wires, air and room are twelve noise bands that follow the recordings over time.
- Every hit differs slightly, and repeated hits add to what is still ringing.

## How to use
N/A until the plugin is built. Planned: a wheel of instruments around one morph knob, played by MIDI.

## Run locally
In `perc-wheel/tools/`:

- `g++ -O3 -std=c++17 render.cpp -o render` renders a list of hits with the old or new engine.
- `python3 fit.py <recordings> ../Source/Measured.h` measures the recordings again.
- `python3 compare.py <recordings>` scores both engines against them.

## How it's built
C++17 with no framework code in the engine (`Source/StruckVoice.h`), so the plugin can use it unchanged. `Source/PercEngine.h` is the 0.1.0 engine.
The measurements come from the [Versilian Community Sample Library](https://github.com/sgossner/VCSL) (CC0),
[Sonic Pi's tabla samples](https://github.com/sonic-pi-net/sonic-pi/tree/main/etc/samples) (CC0) and the
[CDM gamelan library](https://github.com/Digitopia/CDM-GAMELAN-SAMPLE-LIBRARY) (Artistic License 2.0, saron only).
No recorded audio is included.

## Deploy
N/A until the plugin is built (then a Windows `.vst3` from GitHub Actions).
