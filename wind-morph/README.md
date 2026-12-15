# Wind Morph

A VST3 instrument that plays physically modeled wind instruments and morphs between them.

## Live

N/A: it's a VST3 plugin, not a web page.

## What it does

A VST3 instrument that plays wind instruments by physically modeling them,
from the dizi, xiao and duduk to the flute, clarinet and trumpet. It can
morph smoothly from one instrument to another while a note is held.

![Creamsicle skin](docs/editor-creamsicle.png)

### How it makes sound

Nothing is sampled. Every wind instrument is a tube (the **bore**) driven by
something that turns steady breath into vibration (the **exciter**). Wind
Morph simulates both: a delay line the length of one trip down the tube and
back, closed by the exciter's physics (the waveguide approach of Julius
Smith and Perry Cook). There are three exciters:

| Exciter | What vibrates | Instruments |
| --- | --- | --- |
| Jet | a jet of air flipping either side of an edge | dizi, xiao, shakuhachi, bansuri, ney, flute, recorder |
| Reed | a reed opening and closing with the pressure | duduk, hulusi, suona, shehnai, clarinet, oboe, sax |
| Lips | the player's lips, a tuned mass on a spring | trumpet, horn, trombone |

Around the waveguide sit the things that make a real player sound real:
breath noise and the chiff at the start of a note, the dizi's buzzing
**membrane** (dimo), a **body** resonance, vibrato that fades in after the
note starts, notes that **scoop** up into pitch (the duduk and shakuhachi
ornament), a slow pitch drift, and legato slurs that change the note without
a new attack.

Because these are real oscillating systems, they behave like instruments:
blow a jet very hard and it jumps to the octave; slur and the tube carries the
breath into the next note. Two things a player does by ear are built in:

- **Intonation.** A physical model's pitch shifts with breath, embouchure and
  register, just like a real flute's. Each voice measures the pitch its model
  is actually playing and trims the tube length until it matches the note. It
  remembers each note's correction, so the next time that note starts in
  tune.
- **Cracked notes.** If a note jumps to a higher mode (the fundamental
  disappears), the voice darkens the tube until it falls back, as a player
  would ease the embouchure.

### Morphing

Pick an instrument for **A** and for **B**, then move **Morph**. Every
setting blends continuously (pitches, times and resonances on a log scale, so
halfway sounds halfway).

- **Same exciter** (dizi to xiao, oboe to clarinet): the single physical
  model changes shape as you move. For reeds the **Bore** knob is itself a
  continuous morph between a conical bore (every harmonic: oboe, sax, suona)
  and a cylindrical one (odd harmonics, hollow: clarinet, duduk). The
  fundamental stays fixed while the even harmonics fade in or out.
- **Different exciters** (duduk to trumpet): both models play at once and
  crossfade. Their fundamentals are phase-locked so the blend never thins
  out or cancels, and their shared character (vibrato, noise, body) crossfades
  with them.

Morph is automatable and the mod wheel can move it (**Mod Wheel**, in the
Performance row: how far, and in which direction).

### Instruments and patches

Built-in instruments, each with its usual range shown when selected:

- **Eastern**: Dizi, Xiao, Shakuhachi, Bansuri, Ney, Duduk, Hulusi, Bawu,
  Sheng, Suona, Shehnai, Hichiriki.
- **Western**: Flute, Piccolo, Recorder, Pan Flute, Clarinet, Oboe,
  Bassoon, Alto Sax, Trumpet, French Horn, Trombone.

Choosing an instrument in A or B loads it into that slot; every knob can then
be changed (the slot shows "edited").

The **patch** menu in the header has 33 factory patches: one per instrument
(each with a related instrument on B, so Morph always has somewhere to go)
and ten **Morphs** set halfway between two instruments, such as Dizi to Xiao,
Duduk to Clarinet and Suona to Trumpet. Hosts also list them as programs.
**<** and **>** step through factory patches and then your own.

**Save Patch...** writes everything (both instruments, the morph and the
performance settings) to a `.wmpatch` file. Patches go in a
`Wind Morph Patches` folder in your Documents folder by default and appear
under **Your patches** in the patch menu. **Load Patch...** opens one, or
drag a `.wmpatch` file onto the window. The file is plain XML, with each
setting in its own units. The DAW project remembers the patch name.

### Skins

The default **creamsicle** skin is orange and cream with black text and
controls. **Dark mode** (top right) switches to a warm near-black skin with
the same orange. The choice is saved with the project, and new instances open
in the last skin you picked. The window can be resized; it keeps its shape.

![Dark skin](docs/editor-dark.png)

### Versions

Each new version is a separate plugin with its own name and IDs, so a project
that uses an older one keeps loading it and sounding the same.

| Version | Plugin | What it adds |
| --- | --- | --- |
| 1 | Wind Morph | Two instruments, morph, 33 factory patches, saved patches, two skins |
| 2 | Wind Morph 2 | Switch either instrument off; reference recordings of real instruments, blended with or instead of the model; more realistic breath, pitch and body |

Wind Morph 2 plays alongside version 1: both can be installed at once. Patches
saved in version 1 open in version 2 (both instruments switched on); a version 2
patch opens in version 1 with the new settings ignored.

#### Wind Morph 2

**Instrument on.** Each instrument card has an *Instrument on* switch. Turn B
off and you hear A alone, whatever the morph slider says (and the other way
round). The unused instrument's controls dim and the morph slider is disabled.
At least one instrument always stays on. This is the way to hear a dizi, xiao or
duduk at full fidelity: the single model, with no second instrument or crossfade
anywhere in the path.

**Reference recordings.** Wind Morph 2 can play recordings of real instruments
next to the model, as a reference or as part of the sound:

- Put recordings in `Documents/Wind Morph Samples/<Instrument>/`. The plugin
  makes these folders, one per instrument (`Dizi`, `Duduk`, `Xiao`, ...), the
  first time it runs, with a `READ ME.txt`.
- One steady note per file (WAV, AIFF, FLAC or OGG). Put the note at the end of
  the file name (`Dizi_C5.wav`, `Duduk A#3.wav`; C4 is middle C). A file without
  a note in its name has its pitch measured. Files with a note name are also
  checked against the audio, so a slightly out-of-tune recording still plays in
  tune.
- Choosing an instrument loads its folder. *Samples...* picks a different folder,
  reloads after you add files, or opens the folder.
- *Reference* switches the recordings on or off for that instrument; *Ref Mix*
  blends from the model (left) to the recordings (right). Halfway you hear both.
  With Reference off, or no recordings found, you hear the model alone.
- Each note plays the nearest recording, from its real attack, then loops its
  steady part seamlessly (a whole number of periods, with a cross-fade at the
  join) and is re-pitched to the note played. More notes across the range sound
  more natural, as each recording is shifted less.
- The recordings follow your playing like the model does: breath level from
  velocity or a breath controller, release, pitch bend, glide and legato. Vibrato
  in the instrument settings is applied to them as well, so lower it if the
  recording has vibrato of its own.
- Levels are matched to the model when a folder loads, so the blend doesn't jump
  in volume. When blended, the recording is kept in step with the model's
  fundamental so the two never cancel.

**More realistic breath, pitch and body.** In Wind Morph 2 the breath wavers a
little the way a person's does; blowing harder sharpens the pitch (most on jet
instruments); each note starts with a slight pitch overshoot and level
difference; moving between notes in a slur dips the air briefly with a touch of
noise; and each instrument family gains the resonances a bare tube lacks (the
flute's singing band, the reed's nasal pair, the horn's bell). These were tuned
by ear and by measurement against the model's own behaviour (tuning, level and
smooth morphs are tested), not against real recordings. Reference recordings
are the way to hold the model up to the real thing and judge it.

## How to use

Load the plugin in your DAW (see Getting the plugin under Deploy to download a build), then use the controls described below.

### Controls

Each instrument (A and B) has:

- **Exciter**: Jet, Reed or Lips.
- **Breath**: how hard it's blown.
- **Bore**: tube shape (see above). For jets it balances the edge against
  the open end; for lips it's the bell.
- **Embouchure**: jet length (jets), how firmly the reed is held (reeds), lip
  tension (lips).
- **Brightness** and **Damping**: how the tube loses energy, especially in
  the high harmonics.
- **Noise**, **Chiff**, **Buzz**: breath noise, attack burst, membrane buzz.
- **Body Freq**, **Body**: the body resonance.
- **Level**: to balance A against B.
- **Vibrato**, **Vib Rate**, **Scoop**, **Attack**, **Release**.

Performance:

- **Play Mode**: Mono (legato, like a real wind instrument) or Poly (for
  chords, such as on the sheng).
- **Breath Source**: velocity, a breath controller (CC2), expression (CC11)
  or aftertouch. A breath controller is the most expressive way to play.
- **Velocity**, **Glide** (legato slide time), **Bend** range, **Mod
  Wheel** (to morph), **Reverb**, **Room**, **Gain**.

The **on-screen keyboard** plays too. Hover over any control for an
explanation (the **Tooltips** switch turns these off).

## Run locally

N/A: it's a plugin, so there's nothing to open in a browser. To build it, see Building under How it's built.

## How it's built

### Building

Needs CMake 3.22+ and a C++17 compiler (Visual Studio 2022, Xcode, or
GCC/Clang). JUCE 8 is downloaded during configuration.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

This builds every version (`WindMorph`, `WindMorph2`). Add `--target
WindMorph2_VST3` to build just the newest. The plugin ends up in
`build/WindMorph2_artefacts/Release/VST3` (on macOS an
AU is built too). Linux also needs the development packages for ALSA, X11
(Xext, Xrandr, Xinerama, Xcursor, Xcomposite), FreeType and Fontconfig.

#### Tests

    build/WindMorph2RenderTest_artefacts/Release/WindMorph2RenderTest [output-dir]
    build/WindMorph2HostCheck_artefacts/Release/WindMorph2HostCheck "build/WindMorph2_artefacts/Release/VST3/Wind Morph 2.vst3"

The render test plays every instrument across its range and checks its pitch
(within 12 cents) and level. It also sweeps every Morphs patch from A to B
and back during a held note, checking for dips (under 9 dB overall) and
jumps (under 3 dB per 40 ms). It plays every factory patch through the
plugin, checks headroom, legato and the mod wheel, saves and reloads a patch
and the project state, checks Wind Morph 2's instrument switches and reference
recordings (a made-up recording is loaded, played at other pitches, blended and
checked for level and tuning), and draws both skins. Given an output directory it
writes demo recordings and screenshots there. The host check loads the built
VST3 through a VST3 host and plays a note.

#### Known limits

The lowest note or two of the conical reeds (alto sax, bassoon, suona,
shehnai) can start out of tune or briefly jump to a higher mode in the first
tenth of a second, much as on the real instruments. They settle within a few
cents. Pitch memory makes later attacks start much closer, but an occasional
cracked attack can still happen.

### Layout

- `Source/PluginConfig.h`: which version the sources build (`WM_VARIANT`)
- `Source/WindModel.*`: the physical models, voices, intonation, morph and the
  reference-recording player (no JUCE, so it can be tested on its own)
- `Source/Instruments.*`: the instrument library and factory patches
- `Source/PluginProcessor.*`: parameters, MIDI, reverb, patches, state
- `Source/PluginEditor.*`: the interface and the two skins

### Licence note

The plugin is built on [JUCE](https://juce.com), which is dual-licensed:
AGPLv3 or a commercial JUCE licence. Distributing binaries means complying
with one of those.

## Deploy

### Getting the plugin

Every push that changes this folder builds Wind Morph for Windows: open the
latest **Wind Morph** run under the repository's **Actions** tab and download
`WindMorph2-Windows` (the newest version only; earlier builds stay available in
older runs). It contains `Wind Morph 2.vst3`, the standalone
`Wind Morph 2.exe`, and a `Demos` folder with recordings of the instruments and
morphs made by the test run. Copy the `.vst3` to:

`C:\Program Files\Common Files\VST3`, then rescan plugins in your DAW. The
build isn't signed with a developer certificate, so Windows may ask before
running the standalone app the first time.
