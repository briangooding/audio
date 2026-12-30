# Infinite Bow

A VST3 effect for Windows that makes a guitar sustain like a magnetic string sustainer.

## Live

N/A: it's a VST3 plugin, not a web page.

## What it does

A VST3 effect for Windows that makes a guitar sound as if it is being played
with a hand-held magnetic string sustainer (the kind of device you hold over
the strings with your picking hand). Notes start with your own pick, then swell and hold instead of dying away, and the tone
changes as you move the bow between bridge and neck.

It is built for virtual guitar instruments as well as real guitars: put it
straight after the guitar instrument (or the DI track) and before any amp or
other effects.

### How it works

A real magnetic bow is a feedback loop: a pickup coil hears the string, an
amplifier boosts it, and a driver coil pushes it back into the same string, so
the string never stops. The plugin copies that loop (this is sound 1.2; older sounds use a simulated string instead):

1. It listens to your guitar and finds the note (one note at a time).
2. You hear your own pick. While it rings, the plugin measures the harmonics of that note and its
   exact pitch, then keeps those harmonics going as the string fades, so the held note has
   your guitar's tone.
3. The held note blooms: a little more energy comes back on every trip, so it gets louder and
   brighter over a second or so, then levels off, as the real device's amplifier does.
4. **Placement** colors the tone by where the bow sits on the string. Each
   point on a string misses the harmonics that have a still point (a node) there,
   which is why the real device sounds bright near the bridge and soft over the
   neck.
5. The note ends when you mute the strings. If the string simply fades away, the held note goes on
   for up to about 8 seconds more.

### Versions

Infinite Bow is one plugin, numbered 1.x.x, that updates in place. Every project saves the **sound version** it was made with and keeps
it; the **Sound** menu in the header can move it to another. **Why:** an update then never changes a finished song.

#### Infinite Bow 1.2.0

Sound 1.2, for new instances. Projects on sound 1.0 or 1.1 play exactly as before; choose 1.2 in the **Sound** menu to move one to it.

- **Your guitar's own tone.** The held note keeps the harmonics of the note you picked. **Why:** older sounds played a simulated string at your pitch, so
  every guitar came out the same, and synthetic.
- **Bloom.** From silence, a held note grows about 12 dB in its first 1.5 seconds and gets brighter, then holds. In a phrase, connected notes grow less. **Intensity**
  sets how much and how fast.
- **The pick is yours.** Each pick lets the old note go at once, and the guitar's own attack is heard until the bow takes over in tune. **Why:** older
  sounds went on playing the old note for about 80 ms after a new pick and then slid to it, like a harmonizer. Notes you change without picking still slide (**Glide**).
- **No wobble.** On 12 held notes of an electric guitar the pitch drifts by about 0.07 cents (sound 1.1: 1.26; the guitar itself: 0.15).
- **Fewer wrong notes.** A fading string's octave no longer passes for a new note. Time spent on a wrong pitch: on 68 electric notes 0% (sound 1.1: 13.3%), on 110
  acoustic notes 2.0% (18.6%).
- **Fading strings keep singing**, for up to about 8 seconds after they drop under **Sensitivity**. Muting still stops the note.

It was checked on real guitars: the University of Iowa's acoustic guitar and Karoryfer's Shinyguitar (an electric's direct pickup signal). The amount of
bloom and brightness was set by ear and by hand, not measured from a real sustainer.

Known limits: one note at a time on chords; runs faster than about six notes a second are mostly the plain guitar; about 3% of picks in a random test were missed, which lets a
moment of the old note through; the lowest strings still move a few cents at the attack.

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
| Bow | **Intensity** | How hard the bow drives the string. Higher is louder, richer and slightly grittier, and on sound 1.2 blooms more and sooner. |
| Bow | **Harmonic** | Blends towards the string's octave harmonic, like the harmonic mode of a magnetic bow. 100% plays only the octave. |
| Note | **Swell** | How long the bow takes to come in (10 ms - 3 s). On sound 1.2 your pick is heard first; on older sounds the whole note fades in. |
| Note | **Glide** | How long the pitch takes to slide to a new note (0 = jump). |
| Note | **Sensitivity** | How quiet the guitar can get before the note stops. Lower keeps notes going longer as the strings ring out; raise it if noise or hum keeps notes alive. |
| Note | **Release** | How long the note fades out after you mute the strings. |
| Level | **Output** | Level after the mix. |
| Level | **Wet/Dry** | 0% is the guitar untouched, 100% is the bowed string alone. The default is 85%. On older sounds that hides the pick; on sound 1.2 the pick is part of the bowed sound. |

Hover over any control for an explanation; the **Tooltips** switch turns
those off. Every setting, including Strings, can be automated and is saved
with the project.

#### Playing tips

- Play **single notes**. Like the real device it bows one string; on chords it
  bows one of the notes (on sound 1.0, often a wrong pitch).
- To stop a note, mute the strings (or stop the virtual instrument's note).
  With a virtual guitar the note ends when the instrument's own note has
  faded below **Sensitivity** (on sound 1.2, up to about 8 seconds after that).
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
and download `InfiniteBow-<version>-Windows`. It contains only
`Infinite Bow.vst3`. Copy it to

`C:\Program Files\Common Files\VST3`

then rescan plugins in your DAW. It shows up as an effect from "Infinite Bow".
The build isn't signed with a developer certificate, so Windows may warn
about the download.

The `.vst3` has no version in its name on purpose, so a new build replaces the old
one instead of installing beside it (projects keep their sound).
