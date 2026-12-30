# Infinite Bow

A VST3 effect for Windows that makes a guitar sustain like a magnetic string sustainer.

## Live

N/A: it's a VST3 plugin, not a web page.

## What it does

A VST3 effect for Windows that makes a guitar sound as if it is being played
with a hand-held magnetic string sustainer (the kind of device you hold over
the strings with your picking hand). Notes fade in instead of starting with a
pick attack, then sustain for as long as the string keeps sounding, and the tone
changes as you move the bow between bridge and neck.

It is built for virtual guitar instruments as well as real guitars: put it
straight after the guitar instrument (or the DI track) and before any amp or
other effects.

### How it works

A real magnetic bow is a feedback loop: a pickup coil hears the string, an
amplifier boosts it, and a driver coil pushes it back into the same string, so
the string never stops. The plugin copies that loop:

1. It listens to your guitar and finds the note (one note at a time).
2. It keeps a digital string tuned to that note vibrating, feeding back a little
   more energy than the string loses, with a limiter that holds the level
   steady, just as the real device's amplifier does. Your guitar's own sound
   is fed into the string lightly, so the note starts from your tone.
3. It takes the sound from a point along the string set by **Placement**. Each
   point on a string misses the harmonics that have a still point (a node) there,
   which is why the real device sounds bright near the bridge and soft over the
   neck.
4. A swell envelope fades each note in, and the note ends when you mute the
   strings.

### Versions

Infinite Bow is one plugin, numbered 1.x.x, that updates in place. Every project saves the **sound version** it was made with and keeps
it; the **Sound** menu in the header can move it to another. **Why:** an update then never changes a finished song.

#### Infinite Bow 1.1.0

Sound 1.1, for new instances. Projects made before it have no sound version saved and play sound 1.0, exactly as they did.

- **Chords.** With two or more strings ringing it now bows a note that is really being played: the current one if it is
  still there, otherwise usually the lowest. Sound 1.0 often found a pitch between them, or nothing. **Why:** two notes together repeat at a
  period of their own, which belongs to neither, so each result is now checked against the spectrum. On 125 two-note chords (thirds to sixths, uneven
  and slightly out of tune), sound 1.0 held a chord note on 1 and sound 1.1 on 117. A new chord takes about 0.2 s to be sorted out, and notes
  a semitone or, low down, a tone apart can still give a pitch between them.
- **Soft notes stay soft.** Each pick sets the level the bow holds. Sound 1.0 held the loudest note's level for about a minute. A softer
  pick of the *same* note with no gap at all is not noticed.
- **Glide is the whole slide.** The default 30 ms now takes 30 ms; it used to be a time constant, several times longer. With it, a new
  note is in tune after about 80 ms instead of 110, and runs of eight to ten notes a second land on every note.

#### Infinite Bow 1.0 (shipped as 0.1.0)

The original.

## How to use

Load the plugin in your DAW (see Getting the plugin under Deploy to download a build), then use the controls described below.

### Controls

The switch in the header:

- **Strings: Steel / Nylon**
  - *Steel* (default): a magnetic bow on steel strings, as on electric and
    steel-string acoustic guitars.
  - *Nylon*: for classical guitars. A magnetic bow can't move nylon, so the
    same effect comes from an acoustic driver instead: a small transducer that
    shakes the guitar's body and feeds the sound back into the strings. The
    sound is darker and softer (nylon strings lose their treble faster and the
    driver pushes them more gently). It takes on the body's resonances (the air
    resonance near 100 Hz and top-plate modes near 200 and 400 Hz), and its
    level breathes slightly, because acoustic feedback is never perfectly
    steady. Switching during a note crossfades without a click.

The sliders (double-click any slider to reset it):

| Group | Slider | What it does |
| --- | --- | --- |
| Bow | **Placement** | Where the bow sits along the string, from *Bridge* (bright, thin, edgy) to *Neck* (warm and round, close to a flute or cello). The picture above the sliders shows the position. |
| Bow | **Intensity** | How hard the bow drives the string. Higher is louder, richer and slightly grittier. |
| Bow | **Harmonic** | Blends towards the string's octave harmonic, like the harmonic mode of a magnetic bow. 100% plays only the octave. |
| Note | **Swell** | How long each note takes to fade in (10 ms - 3 s). |
| Note | **Glide** | How long the pitch takes to slide to a new note (0 = jump). |
| Note | **Sensitivity** | How quiet the guitar can get before the note stops. Lower keeps notes going longer as the strings ring out; raise it if noise or hum keeps notes alive. |
| Note | **Release** | How long the note fades out after you mute the strings. |
| Level | **Output** | Level after the mix. |
| Level | **Wet/Dry** | 0% is the guitar untouched, 100% is the bowed string alone. The default, 85%, hides the pick attack the way the real device does. |

Hover over any control for an explanation; the **Tooltips** switch turns
those off. Every setting, including Strings, can be automated and is saved
with the project.

#### Playing tips

- Play **single notes**. Like the real device it bows one string; on chords it
  bows one of the notes (on sound 1.0, often a wrong pitch).
- To stop a note, mute the strings (or stop the virtual instrument's note).
  With a virtual guitar the note fades out when the instrument's own note has
  faded below **Sensitivity**.
- Legato playing (hammer-ons, slides) keeps the bow going and the pitch follows;
  set **Glide** to taste.
- The pitch is found from about 45 ms of sound, so runs faster than about ten notes a second will smear.
  This matches the instrument: a magnetic bow is played slowly.

## Run locally

N/A: it's a plugin, so there's nothing to open in a browser. To build it, see Building under How it's built.

## How it's built

### Building

Needs CMake 3.22+ and a C++17 compiler (Visual Studio 2022 on Windows). JUCE 8
is downloaded during configuration.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target InfiniteBow_VST3

The plugin ends up in `build/InfiniteBow_artefacts/Release/VST3`.

Linux (used for the headless tests) also needs the development packages for
ALSA, X11 (Xext, Xrandr, Xinerama, Xcursor, Xcomposite), FreeType and Fontconfig.

#### Tests

    build/InfiniteBowRenderTest_artefacts/Release/InfiniteBowRenderTest [output-dir]
    build/InfiniteBowRenderTest_artefacts/Release/InfiniteBowRenderTest my-guitar.wav output-dir
    build/InfiniteBowHostCheck_artefacts/Release/InfiniteBowHostCheck "build/InfiniteBow_artefacts/Release/VST3/Infinite Bow.vst3"
    build/InfiniteBowCompatCheck_artefacts/Release/InfiniteBowCompatCheck "old/Infinite Bow.vst3" "build/InfiniteBow_artefacts/Release/VST3/Infinite Bow.vst3"

The render test plays synthetic plucked notes (low E to high E, at 44.1, 48 and
96 kHz) through the plugin and checks that it sustains them in tune and that
Swell, Placement, Intensity, Harmonic, Strings, Release, Wet/Dry, note changes
and saved state behave. Given an output folder it also writes `dry.wav`,
`bowed-neck.wav`, `bowed-bridge.wav`, `bowed-nylon.wav` and screenshots of the
editor; given a WAV of your own playing it writes `processed.wav` too. The
host check loads the built VST3 the way a DAW would and plays a note through it.
The compatibility check moves an earlier build's saved projects into the new one and requires
identical samples; run it before each release, against every earlier one (the original: commit `f85d3b1`).

### Layout

- `Source/PluginConfig.h` - the sound versions
- `Source/PitchTracker.*` - finds the note being played (YIN method)
- `Source/BowEngine.*` - the sustained string, Placement, swell, nylon body
- `Source/PluginProcessor.*` - parameters, mixing, saved state
- `Source/PluginEditor.*` - the interface

### Licence note

The plugin is built on [JUCE](https://juce.com), which is dual-licensed: AGPLv3
or a commercial JUCE licence. Distributing binaries means complying with one of
those.

## Deploy

### Getting the plugin

Every push that changes `infinite-bow/` builds the plugin for Windows. Open the
latest **Infinite Bow** run under the repository's **Actions** tab
and download `InfiniteBow-<version>-Windows`. It contains `Infinite Bow.vst3` and the
standalone `Infinite Bow <version>.exe`. Copy the `.vst3` to

`C:\Program Files\Common Files\VST3`

then rescan plugins in your DAW. It shows up as an effect from "Infinite Bow".
The build isn't signed with a developer certificate, so Windows may ask before
running the standalone app the first time.

The `.vst3` has no version in its name on purpose, so a new build replaces the old
one instead of installing beside it (projects keep their sound).
