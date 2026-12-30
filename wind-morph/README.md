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

Wind Morph is one plugin, numbered 1.x.x, that updates in place: install a new
version over the old one and every project that already uses it keeps loading
and keeps its sound.

- **Minor** (1.5.0, 1.6.0): a sound change. Each adds a **sound version**.
- **Patch** (1.5.1): fixes that never change the sound.

**How old projects keep their sound.** Every project saves the sound version it
was made with, and plays with it when it is opened again, even in a newer Wind
Morph. A new instance starts on the newest sound. The **Sound** menu in the
header shows the project's sound version and can move it to another. Settings
that an older sound doesn't have are greyed out on it.

| Sound | Release | What it adds |
| --- | --- | --- |
| 1.0 | Wind Morph | Two instruments, morph, 33 factory patches, saved patches, two skins |
| 1.1 | Wind Morph 2 | Switch either instrument off; reference recordings of real instruments, blended with or instead of the model; more realistic breath, pitch and body |
| 1.2 | Wind Morph 3 | Eastern playing: natural scales with veiled half-holed notes, grace notes, enbai, meend and yuri, each instrument's own body, free reeds, the dimo and the hulusi's drone, optional traditional intonation |
| 1.3 | Wind Morph 4 | Traditional ranges: each instrument plays only the notes the real one can, and the keyboard greys out the rest and marks where the range ends |
| 1.4 | Wind Morph 5 | Measured radiation: oboe, bassoon, alto sax, horn, trumpet and trombone filtered to match recordings of the real instruments |
| 1.5 | Wind Morph 1.5.0 | Measured Eastern instruments: dizi, bansuri, duduk, ney and shakuhachi matched to recordings |
| 1.6 | Wind Morph 1.6.0 | Living Eastern playing: half-holes, slides, yuri, the dimo and breath noise that answer to the phrase and the breath; voiced bodies for the other seven Eastern instruments; Model attacks for recordings |
| 1.7 | Wind Morph 1.7.0 | Quicker attacks on every instrument, most on low notes, and far fewer that blare or crack |
| 1.8 | Wind Morph 1.8.0 | Steadier starts: no click on re-tongued notes, repeated low notes in tune, smoother slow attacks, fuller morphs |
| 1.9 | Wind Morph 1.9.0 | Breath you can hear: playing harder is louder and brighter on every instrument, flutes most of all; fuller sax, oboe, bassoon, suona and shehnai; a less sterile clarinet |
| 1.10 | Wind Morph 1.10.0 | Flute, oboe, clarinet, bassoon, alto sax, trumpet, horn and trombone fitted to recordings from soft to loud: darker soft notes, a fuller flute, vibrato that moves the breath |
| 1.11 | Wind Morph 1.11.0 | Dizi, xiao, shakuhachi, bansuri and ney rebuilt as open pipes; a dizi membrane (dimo) that is driven by the air in the tube, with a tension knob; the horn's high notes follow the breath more |

**Before 1.5.0** each version was a separate plugin (Wind Morph, Wind Morph 2
to 5). Projects made with those keep working:

- Projects made with the original **Wind Morph** open in Wind Morph 1.5.0 or newer (it is
  the same plugin, with the same ID) and play on sound 1.0, exactly as before.
  This was checked sample by sample on every factory patch and on random
  settings, before and after saving the project again.
- **Wind Morph 2 to 5** stay installable as they were, so projects that use them
  keep loading.

Patches (`.wmpatch`) from any version open in any newer one. A patch holds the
settings but not the sound version: it plays on whatever the **Sound** menu says,
and a new instance says the newest. To hear a patch as it sounded where you saved
it, choose that version's sound in the menu (the table above shows which is which,
for example 1.3 for a patch from Wind Morph 4).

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
- **Ready-made samples** are in the repository, not in the download, in
  [`reference-samples/`](reference-samples/): held notes for the dizi, xiao, shakuhachi, bansuri,
  duduk, ney, hulusi and bawu. Copy the instrument folders into
  `Documents/Wind Morph Samples`, press *Samples...* and reload, then turn on
  *Reference* (it starts off) and *Model attacks* (these files have their attacks
  trimmed off, so the model has to play them).
- Choosing an instrument loads its folder. *Samples...* picks a different folder,
  reloads after you add files, or opens the folder.
- *Reference* switches the recordings on or off for that instrument; *Ref Mix*
  blends from the model (left) to the recordings (right). Halfway you hear both.
  With Reference off, or no recordings found, you hear the model alone.
- Each note plays the nearest recording from its start (its real attack, if the
  file has one), then loops its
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

#### Wind Morph 3

Wind Morph 2 played every instrument of a family the same way: a dizi and a xiao
differed only in their knob settings, with the same generic flute resonance, the
same plain vibrato and no idea which notes are natural on the instrument. Real
Eastern playing lives in exactly those details, so Wind Morph 3 gives each Eastern
instrument its **tradition**: how it is built and how it is traditionally played.
It follows the instrument loaded in each slot (A and B) and blends with the morph.
Western instruments sound exactly as in Wind Morph 2 (checked bit for bit).

- **Natural scale and half-holed notes.** Each instrument knows its key and which
  notes are open fingerings (the shakuhachi's D F G A C, the duduk's A minor, the
  bansuri's Sa on D, ...). Other notes must be half-holed or cross-fingered, which
  on the real instrument makes them veiled: darker, breathier and a little softer.
  The shakuhachi's meri notes are the strongest example (about 3 dB softer and a
  quarter darker); open notes are untouched. They stay in tune.
- **Ornaments.** Grace notes that flick up to the next open note before landing
  (the duduk, the dizi's die yin, the bansuri's and shehnai's kan), not on every
  note; slow slides between slurred notes (meend, bansuri and shehnai); the
  hichiriki's **enbai**, where a slur swings below the new note and rises into it;
  and the shakuhachi's **yuri**, a vibrato that starts slow and shallow and
  quickens. Ney, xiao and others put part of their vibrato in the breath rather
  than the pitch.
- **Each instrument's own body.** Two resonances per instrument replace the
  family's generic ones: the duduk's dark, wide reed, the suona's blaring bell,
  the shehnai's narrow nasal peaks, the xiao's soft top.
- **Physics specific to the instrument.** On the end- and rim-blown flutes
  (shakuhachi, ney, xiao) the breath noise pulses with the jet's swing instead of
  hissing steadily. The dizi's dimo membrane barely buzzes when played softly and
  rattles when pushed. Hulusi, bawu and sheng are free reeds: the reed sets the
  pitch, so blowing harder hardly bends it (0.3 cents from soft to loud, against
  2.3 cents for a beating reed). The hulusi's **drone pipe** sounds the key note
  under the melody (Mono mode).

The **Eastern playing** row under Performance controls it:

- **Tradition**: how much ornament and half-hole colour you hear. 0% plays the
  instrument plainly; the instrument's body and physics stay.
- **Drone**: the hulusi's drone level.
- **Tuning**: *Equal* (default, in tune with other instruments) or *Traditional*,
  which moves each scale degree to its tradition's intonation, measured from the
  tonic: Chinese pure fifths (fa a little sharp, ti a little flat), Hindustani just
  intonation (bansuri, shehnai), makam Rast with neutral 3rd and 7th (ney, about
  30 cents low), softer neutral intervals for the duduk, Japanese and gagaku
  tunings. These are approximations of each tradition, not one exact system.
- **Tonic**: the home note of the music. It decides which notes count as open,
  where traditional intonation is measured from, and the drone's pitch.
  *Instrument's key* uses each instrument's own.

The line beside them summarizes the tradition of the instruments in A and B. The
traditions were set from how the instruments are built and played, and tested
against the model's own behavior (tuning, level, smooth morphs and that each
effect happens), not against recordings; reference recordings remain the way to
compare with the real thing.

#### Wind Morph 4

Earlier versions played any key on any instrument: a bassoon would happily play
C6, a xiao C1. Wind Morph 4 gives every instrument its **traditional range** and
leaves out notes beyond it, so a part written for the instrument sounds the way
the real one could play it.

- **A note outside the range is silent.** Its note-off is ignored too, so letting
  go of a greyed key never stops the note that is sounding.
- **The keyboard shows the range.** It now runs from A1 to C8 so every range
  fits. Keys outside the range are greyed out, and an orange bar with the note's
  name marks the lowest and highest playable notes.
- **Morphing moves the range.** With both instruments on, the low and high ends
  move from A's range to B's as the morph moves (Duduk to Clarinet halfway plays
  E3 to B5). With one instrument off, it's the other's own range. The range in
  effect when a key goes down decides whether it sounds; a note already sounding
  keeps playing while the morph moves.
- **Range: Traditional / Any note.** The new menu beside the keyboard turns the
  limit off, for when you want a xiao in the bass anyway. The line beside it
  says what is playable and why.

Ranges are at sounding pitch with middle C as C4 (MIDI 60), the same note names
as the keyboard. Western instruments use the standard professional range in
orchestration references (not the extreme notes a few players reach). Eastern
instruments come in many sizes, so each uses the size whose key matches its
tradition in Wind Morph 3, with the lowest note being all holes closed:

| Instrument | Range | Size or key |
| --- | --- | --- |
| Dizi | G4 to A6 | qudi in C |
| Xiao | G3 to A5 | xiao in C, about two octaves |
| Shakuhachi | D4 to D6 | 1.8 shaku (ro on D) |
| Bansuri | A3 to D6 | Sa on D, low Pa to upper octave, about two and a half octaves |
| Ney | G3 to D6 | rast on G, three registers |
| Duduk | F#3 to B4 | duduk in A, an octave and a fourth |
| Hulusi | C4 to D5 | hulusi in F, an octave and a second |
| Bawu | C4 to D5 | bawu in F, the traditional ninth |
| Sheng | G3 to F#6 | 36-reed soprano sheng |
| Suona | F4 to Bb5 | traditional unkeyed suona |
| Shehnai | A3 to A5 | two octaves |
| Hichiriki | F4 to A5 | gagaku |
| Flute | C4 to C7 | concert flute |
| Piccolo | D5 to C8 | sounds an octave above written |
| Recorder | F4 to G6 | alto recorder in F |
| Pan Flute | G4 to E7 | 20-pipe Romanian nai |
| Clarinet | D3 to Bb6 | Bb clarinet (written E3 to C7) |
| Oboe | Bb3 to A6 | |
| Bassoon | Bb1 to E5 | |
| Alto Sax | Db3 to Ab5 | written Bb3 to F6 |
| Trumpet | E3 to Bb5 | Bb trumpet (written F#3 to C6) |
| French Horn | B1 to F5 | horn in F (written F#2 to C6) |
| Trombone | E2 to F5 | tenor trombone, pedal notes left out |

Each instrument's card shows its range beside the exciter. The sound of every
note that does play is exactly as in Wind Morph 3.

#### Wind Morph 5

Wind Morph 5 compares the model with recordings of real instruments and corrects
it where the recordings show it is wrong.

**What the comparison found.** Played loud, a real trumpet, trombone or bassoon
puts much of its energy into its upper harmonics: their brightness (the
harmonics' centre of gravity) sits 3 to 11 harmonics up in the low register.
The model sat at 1.0 to 1.3 on almost every note, close to a pure tone, and
its oboe and bassoon had almost no even harmonics, so they sounded like
clarinets. The instrument knobs couldn't fix this: turned all the way, they
barely moved the spectrum, and pushing them further made notes jump to an
overtone.

**What changed.** What a real instrument sounds like depends a lot on fixed
resonances in its bell and body: the bassoon's around 500 Hz, the brass's
broad peak higher up. Those also explain why low notes sound brighter than
high ones. Wind Morph 5 fits one such filter per instrument to the recordings
and runs it on the model's output. It follows the morph (A's filter blending
into B's), and each note is brought back to its Wind Morph 4 loudness, so
the tone changes but not the balance between low and high notes. Reference
recordings aren't filtered. The card shows "measured" on instruments that have
the filter.

How close each instrument is to the recordings: a combined distance over
harmonic balance, brightness and breath noise, averaged over 7 or 8 notes
spanning the range (lower is closer; 0 would be identical):

| Instrument | Wind Morph 4 | Wind Morph 5 |
| --- | --- | --- |
| Trumpet | 27.3 | 8.9 |
| Trombone | 46.2 | 14.7 |
| French Horn | 27.4 | 11.5 |
| Alto Sax | 32.4 | 18.4 |
| Bassoon | 33.1 | 21.3 |
| Oboe | 34.1 | 22.5 |
| Clarinet | 27.4 | 27.4 (unchanged) |
| Flute | 15.7 | 15.7 (unchanged) |

Breath noise between the harmonics now matches the real instruments' level too
(it was 10 to 25 dB too clean). Each filter was also checked on notes it was not
fitted to, with the same improvement, so it describes the instrument rather than
the particular notes.

**Left as they were:** the flute (already the closest, and the filter made it
worse), the clarinet (what's wrong is its odd/even harmonic balance, which a
filter can't create), piccolo, recorder and pan flute (no recordings), and the
Eastern instruments (measured in 1.5.0, below). YouTube was not used: copying
its audio breaks its terms of service and the performances are copyrighted.
Their Wind Morph 4 sound is unchanged (checked bit for bit).

**Not yet matched:** attacks (real notes speak in 10 to 100 ms at the low end
where the model takes 100 to 600 ms; shortened in 1.7.0 and 1.8.0, below), the clarinet's harmonic balance, and soft
dynamics (the recordings are all ff). Sound 1.9 improves the last two by hand, and sound 1.10 fits them to soft, medium and loud recordings.

The source recordings are the University of Iowa Electronic Music Studios'
Musical Instrument Samples (free for any use). They are not part of this
repository; only the fitted numbers are. `tools/measure/` has the scripts that
download them, measure both and fit the filters, so the comparison can be run
again or extended to more instruments.

#### Wind Morph 1.5.0

The first release numbered 1.x.x (see Versions): one plugin that updates in
place, with the **Sound** menu. Its new sound, 1.5, does for the Eastern
instruments what 1.4 did for the western ones.

**Where the recordings came from.** There is no library of single Eastern notes
like Iowa's, so 1.5 uses recordings of scales and melodies from
[Freesound](https://freesound.org), only those under CC0 or CC BY and only
plain, dry playing (no reverb, filtering or stretching). A pitch tracker finds
each note held steadily for at least 0.4 s, and its middle part is measured
the same way as an Iowa note.

**What the comparison found.** The real instruments have strong even
harmonics, which the model's tubes almost never make: on the duduk, the odd
harmonics were 45 to 57 dB above the even ones where the recordings show 5 to 20.
On a real end-blown flute or double reed, even harmonics come from the
lopsided way the air jet or the reed opens and closes. Most also have more
breath in the tone.

**What changed.** For these instruments, sound 1.5 adds even harmonics the way a
lopsided jet or reed makes them (in proportion to the tone, so soft and loud
notes keep the same balance), breath noise mixed with the tone, and the
measured filter on top of both. Both were fitted on half the notes and checked
on the other half. Every note keeps its 1.4 loudness, and the pitch is
unchanged.

| Instrument | Notes measured | Sound 1.4 | Sound 1.5 |
| --- | --- | --- | --- |
| Duduk | 15 | 26.7 | 11.1 |
| Shakuhachi | 7 | 20.3 | 11.8 |
| Bansuri | 12 | 17.8 | 12.9 |
| Dizi | 8 | 19.0 | 13.7 |
| Ney | 18 | 13.3 | 7.3 |

On the duduk the filter on top didn't help any further on notes it wasn't fitted
to, so it gets the even harmonics and breath only. The shakuhachi is the least
certain: one recording, of one player.

**Left as they were:** the xiao, hulusi, bawu, sheng, suona, shehnai and
hichiriki. No clean held notes of them could be found under a free license. The
one hulusi clip was too short and unsteady, and the others were missing, played
with other instruments, or had reverb added. The western instruments are
unchanged too. All of these are bit-identical to sound 1.4 (tested).

**Recordings used** (not part of this repository; `tools/measure/fetch_freesound.py` fetches them):

1. Dizi: [Hypnotriod](https://freesound.org/people/Hypnotriod/sounds/384956/), 8 natural notes, CC0
2. Bansuri: [sankalp](https://freesound.org/people/sankalp/sounds/179693/), 5 recordings, CC BY 4.0
3. Duduk: [juskiddink](https://freesound.org/people/juskiddink/sounds/180004/), 3 recordings, CC BY 4.0
4. Duduk: [ethnictune](https://freesound.org/people/ethnictune/sounds/352572/), 1 recording, CC0
5. Ney: [avnonsen](https://freesound.org/people/avnonsen/sounds/440815/), 3 recordings, CC0
6. Shakuhachi: [makenoisemusic](https://freesound.org/people/makenoisemusic/sounds/470651/) (Todd Barton), CC0

#### Wind Morph 1.6.0

Sound 1.5 plays an Eastern note well, but plays it the same way every time: a
half-holed note switches on, every slide has the same shape, the yuri keeps to a
clock. Sound 1.6 makes the playing depend on what is being played. Western
instruments are bit-identical to sound 1.5, and projects on older sounds don't
change. An older project moves to it by choosing 1.6 in the **Sound** menu.

**Half-holes that move with the finger.** The veil of a half-holed or
cross-fingered note now follows the slide between the two notes instead of
switching. It leaks and darkens the bore, raises the breath noise and lowers its
pitch (from 5.2 kHz down to about 3 kHz), and holds the pitch more loosely.
Crossing between an open and a half-holed note gives a short swell of air on the
way. Bending down on the shakuhachi, ney or xiao shades the note too, like meri.

**Ornaments that listen.**

1. *Meend* and *enbai*: wider intervals slide a little slower, harder slurs
   faster. A meend leaves slowly and eases onto its note.
2. *Yuri*: blowing harder, or pressing the key (aftertouch, whatever the Breath
   Source), makes it start sooner, quicken sooner and swing wider.
3. *Kan*, *die yin* and other grace notes: shorter when played hard or in a run.
4. Grace notes, scoops and slides vary slightly from note to note (up to about
   14%). The variation depends only on the notes played since the plugin was
   started, so rendering the same song the same way gives the same result.

**The dimo and the breath.** The dizi's membrane is now its own sound source: it
barely stirs on soft low notes, blooms in the middle register and rattles
unevenly on a struck or overblown note. On the shakuhachi, ney and xiao, a fast
attack throws a burst of loose air that settles into step with the tone.

**Seven more bodies: voiced, not measured.** The suona, shehnai, hichiriki, xiao,
hulusi, bawu and sheng still have no clean, freely licensed recordings of held
notes to fit. Sound 1.6 gives them the same kind of filter as the measured
instruments, but *set by hand from how each is built*, so their cards say
"voiced" where the others say "measured". They are not fitted to
recordings. What is checked: tuning, and each note within 3.5 dB of its 1.5
loudness. With unusual knob settings a voiced body is held to 3 dB above the bare
model, so it can't jump out of the mix.

| Instrument | Brightness, sound 1.5 | Sound 1.6 | Set from |
| --- | --- | --- | --- |
| Suona | 1.2 to 2.0 | 3.0 to 5.7 | conical bore, small end, flared bell |
| Shehnai | 1.0 to 1.5 | 1.5 to 3.3 | the same, with narrower nasal peaks |
| Hichiriki | 1.2 to 1.5 | 2.4 to 4.6 | very wide reed on a short cylinder |
| Sheng | 1.0 to 1.4 | 1.2 to 3.6 | free reed pulses in open metal and bamboo pipes |
| Bawu | 1.1 to 1.3 | 1.5 to 2.0 | free reed pulses in a closed pipe |
| Hulusi | 1.0 to 1.2 | 1.2 to 1.5 | the same, softened by the gourd |
| Xiao | 1.0 to 1.7 | 1.0 to 1.9 | long narrow bore: full low body, soft top |

(Brightness is the harmonics' center of gravity, in harmonics, across the range.)

After the release, five of them were compared with recordings that were *not* used
to set them. All five are closer to the real instrument than sound 1.5 (timbre
distance, lower is closer). For scale, the dizi, which was fitted to recordings, scores 14.9 on
sound 1.5 and 15.9 on 1.6 over 12 notes:

| Instrument | Sound 1.5 | Sound 1.6 | Notes compared | Recording |
| --- | --- | --- | --- | --- |
| Xiao | 16.2 | 11.9 | 8 | solo |
| Hulusi | 32.6 | 21.3 | 5 | solo |
| Bawu | 27.4 | 14.7 | 1 | solo |
| Hichiriki | 43.0 | 22.3 | 3 | outdoors, with a shō: rough guide only |
| Shehnai | 39.8 | 27.1 | 1 | temple, with tabla: rough guide only |

The dizi, bansuri, duduk, ney and shakuhachi keep the filters fitted to
recordings in 1.5. On those, held notes stay close to 1.5, except on the dizi,
where moving the membrane changes the balance a little.
On beating double reeds, easing off fills out the low resonance and pushing brings
up the upper one.

**Model attacks.** Beside *Reference* on each card. With it on, the model plays
the attacks, slurs and slides and the recording comes in on held notes, so a
re-pitched recording doesn't smear a meend or enbai. It is off by default, and off
in every older project and patch.

**Tuning.** Blowing harder pulls the pitch by at most 9 cents, more on
half-holed notes; the hulusi, bawu and sheng stay within about 0.4 cents. The
automatic intonation now steps back during a slide, so it neither fights it nor
overshoots its end, and *Traditional* intervals are kept.

#### Wind Morph 1.6.1

Fixes only; every sound version plays exactly as before.

- A key outside the instrument's range now says so beside the keyboard.
- The window fits the screen when it opens and remembers the size you choose.
- Switched-off controls are easier to read.
- The `READ ME.txt` in the samples folder is up to date (an edited one is left alone).

#### Wind Morph 1.6.2

A sleeker window: a flat header, fine borders, slimmer knobs and sliders, and
on/off switches in place of check boxes. The layout, both skins' colors and every
sound version are as before.

#### Wind Morph 1.7.0

Low notes used to speak late: a real one takes 10 to 100 ms, the model up to a second.
Sound 1.7 starts every tongued note sooner, on every instrument. Slurs, held notes and all the settings
work as before, and projects on older sounds don't change. An older project moves to it by choosing 1.7 in the
**Sound** menu.

**Why it was slow.** The model's tone grew out of breath noise, by a fixed factor on each trip along the
tube. A low note's trips are long, so it took many tenths of a second, and sometimes a wrong mode got there
first: the bassoon, oboe and alto sax could blare up to 28 dB over the note for as long as a second.

**What changed.** A player doesn't wait for that: the lips already buzz, or the tongue sets the reed or the air
jet moving, at the note they want. Sound 1.7 moves the exciter at the note's pitch while the breath arrives, eases
off as the tube fills, and hands over to it within 4 to 6 periods. The **Attack** knob still sets how fast the breath
arrives, so it now decides the attack instead of the tube.

Time from the key to 90% of the settled level, in ms, dry at 48 kHz with vibrato and scoop off ("lowest octave": 7
notes at 3 velocities):

| Instrument | Lowest note, 1.6 | 1.7 | Lowest octave on average, 1.6 | 1.7 | Slowest, 1.7 |
| --- | --- | --- | --- | --- | --- |
| French Horn (B1) | 868 | 90 | 704 | 98 | 175 |
| Trombone (E2) | 616 | 179 | 495 | 149 | 187 |
| Bassoon (Bb1) | 499 | 85 | 497 | 110 | 146 |
| Trumpet (E3) | 288 | 113 | 257 | 99 | 114 |
| Alto Sax (C#3) | 270 | 182 | 236 | 137 | 194 |
| Oboe (Bb3) | 186 | 96 | 178 | 93 | 109 |
| Clarinet (D3) | 339 | 107 | 287 | 99 | 110 |
| Flute (C4) | 156 | 94 | 139 | 89 | 100 |
| Piccolo (D5) | 81 | 56 | 75 | 54 | 61 |
| Recorder (F4) | 113 | 62 | 92 | 55 | 67 |
| Pan Flute (G4) | 138 | 97 | 120 | 92 | 101 |
| Duduk (F#3) | 409 | 219 | 364 | 192 | 264 |
| Ney (G3) | 275 | 118 | 290 | 108 | 126 |
| Xiao (G3) | 325 | 179 | 259 | 155 | 205 |
| Bansuri (A3) | 230 | 139 | 209 | 125 | 139 |
| Shakuhachi (D4) | 154 | 107 | 140 | 103 | 130 |
| Dizi (G4) | 107 | 68 | 94 | 61 | 73 |
| Hulusi (C4) | 274 | 98 | 247 | 104 | 123 |
| Bawu (C4) | 254 | 113 | 237 | 119 | 143 |
| Sheng (G3) | 302 | 106 | 261 | 94 | 121 |
| Shehnai (A3) | 234 | 106 | 189 | 97 | 120 |
| Hichiriki (F4) | 168 | 108 | 154 | 97 | 125 |
| Suona (F4) | 136 | 73 | 115 | 71 | 81 |

44.1 and 96 kHz give much the same. Over those 21 notes per instrument, sound 1.6 had 33 of 483 that blared more than
6 dB over their settled level at 48 kHz; 1.7 has none. Short notes gain most: 100 ms on the lowest clarinet, hulusi or duduk
note used to reach a thirtieth of its level or less, and now comes within 4 dB of it.

**What stays slower than a real instrument.** The duduk and xiao (about 0.2 s on their lowest notes) have a soft
Attack setting of 80 to 90 ms, which was left alone; turn Attack down for a harder start. The trombone and alto sax
take about 0.18 s on their lowest notes: pushing them harder made them overshoot. The real 10 to 100 ms was measured
from 10% to 90% of the level on western instruments, so it compares only roughly with these times from the key.
The new attacks were tuned on the model's own behavior, **not** fitted to recordings.

**Also different.** Some notes, mostly on the flute's lowest octave, can settle in one of two tones, and breath noise picks which.
That is true of 1.6 as well: over several takes, both usually settle in the same tone. (This section first said
that 1.7 made them plainer. That came from comparing single takes.)
On brass, tonguing a new pitch less than about 0.1 s after a sounding note can give a short peak. Sound 1.6 did this too,
but on 1.7 it is up to about 3 dB higher on average. Fixed in 1.8.0.

#### Wind Morph 1.8.0

Sound 1.8 finishes what 1.7 began: low notes speak a little sooner still, and starts are steadier. An older
project moves to it by choosing 1.8 in the **Sound** menu; projects on older sounds don't change.

- **No click on re-tongued notes.** Tonguing a new pitch while the last note still sounded changed the tube's length
  in one sample. That made a click, which echoed along the tube: up to 20 dB over the note on brass, more on reeds, in every
  earlier sound. The length now moves over 8 ms. A note tongued 40 to 90 ms after another now peaks 1.3 dB over its held
  level on brass on average (1.6: 3.9, 1.7: 4.6) and 0.1 dB on reeds (1.6: 1.6).
- **Repeated low notes start in tune.** A bore needs less tuning correction while it is quiet, but the remembered correction
  was used in full from the first moment, so repeated low bassoon notes started 60 to 110 cents flat. It now comes
  in as the note fills.
- **Attacks shaped for each kind of exciter.** Clarinet-like reeds are helped until they can sound by themselves; cones
  are let go of sooner, so they don't roar; the lips move further. The tone starts above a certain breath, as on a real
  instrument, then comes up faster than the breath, so most rise times are as short as on 1.6 again (not on the duduk, hichiriki, shehnai, bawu and piccolo). The breath is calmer while
  the player starts the note, which removes the extra air 1.7 had on the ney and xiao.
- **Slow Attack settings rise smoothly.** On 1.7 a one-second attack could drop back by up to 16 dB on the way (hulusi); now by at most
  about 4 dB.
- **No more sound than the breath can make.** The most each bore can put out now follows the breath. Settled notes never
  reach that limit; roars and extreme settings do.
- **Fuller morphs.** Halfway between two kinds of instrument, their bores could stay stuck out of step and thin the sound.
  They now fall into step: *Xiao to French Horn* used to vary by up to 12 dB through a morph, and now varies by 3.

Time from the key to 90% of the settled level, and rise (10% to 90%), in ms, on sounds 1.6 / 1.7 / 1.8, dry at 48 kHz:

| Instrument | Lowest note | Lowest octave, average | Rise, average |
| --- | --- | --- | --- |
| French Horn (B1) | 868 / 90 / 68 | 705 / 98 / 66 | 584 / 86 / 55 |
| Trombone (E2) | 616 / 182 / 110 | 496 / 150 / 69 | 487 / 142 / 59 |
| Bassoon (Bb1) | 477 / 85 / 77 | 492 / 110 / 78 | 430 / 89 / 49 |
| Trumpet (E3) | 288 / 113 / 44 | 257 / 99 / 55 | 198 / 88 / 45 |
| Alto Sax (C#3) | 270 / 182 / 130 | 236 / 137 / 92 | 199 / 118 / 70 |
| Oboe (Bb3) | 186 / 96 / 56 | 178 / 93 / 82 | 90 / 55 / 56 |
| Clarinet (D3) | 341 / 108 / 65 | 288 / 99 / 68 | 104 / 87 / 55 |
| Flute (C4) | 156 / 94 / 94 | 138 / 89 / 87 | 56 / 72 / 53 |
| Piccolo (D5) | 81 / 56 / 55 | 75 / 54 / 51 | 25 / 44 / 34 |
| Recorder (F4) | 113 / 62 / 62 | 92 / 55 / 54 | 77 / 45 / 40 |
| Pan Flute (G4) | 138 / 98 / 94 | 120 / 92 / 86 | 49 / 78 / 54 |
| Duduk (F#3) | 409 / 219 / 156 | 364 / 193 / 137 | 86 / 178 / 112 |
| Ney (G3) | 275 / 116 / 113 | 290 / 108 / 107 | 138 / 59 / 16 |
| Xiao (G3) | 325 / 171 / 171 | 258 / 154 / 147 | 88 / 111 / 68 |
| Bansuri (A3) | 230 / 139 / 139 | 209 / 125 / 122 | 72 / 92 / 58 |
| Shakuhachi (D4) | 154 / 107 / 104 | 140 / 103 / 91 | 54 / 66 / 39 |
| Dizi (G4) | 107 / 68 / 67 | 94 / 61 / 59 | 36 / 41 / 26 |
| Hulusi (C4) | 274 / 98 / 60 | 247 / 105 / 66 | 60 / 95 / 53 |
| Bawu (C4) | 254 / 113 / 79 | 237 / 120 / 94 | 69 / 108 / 80 |
| Sheng (G3) | 302 / 106 / 70 | 261 / 95 / 72 | 88 / 84 / 60 |
| Shehnai (A3) | 235 / 106 / 97 | 189 / 97 / 94 | 59 / 65 / 74 |
| Hichiriki (F4) | 168 / 108 / 94 | 154 / 97 / 91 | 48 / 76 / 75 |
| Suona (F4) | 133 / 73 / 76 | 115 / 71 / 68 | 48 / 39 / 50 |

44.1 and 96 kHz give much the same.

**What is still slow, and why.** On the xiao, bansuri, duduk and ney, the **Attack** setting is what is left: at their 70 to 110 ms
the breath itself takes 160 to 250 ms to reach 90%, and the note already gets there sooner. Turn Attack down for a harder start.
The alto sax (0.13 s on its lowest note) and trombone (0.11 s) are still a little slower than their breath.

**Not perfect.** A brass note tongued on a new pitch within 90 ms of the last can still peak by 10 to 14 dB in rare
cases (1.6: up to 21). The bassoon's first low note, before its tuning is learned, still wavers by about 16 cents on average in its first 0.3
seconds. With Attack at one second, trumpet and trombone notes come in more suddenly than on 1.7 (but less than on 1.6).

As for 1.7, the settings were chosen by measuring the model's own behavior, **not** fitted to recordings.

#### Wind Morph 1.9.0

Sound 1.9 answers to how hard you play, and gives the reeds the harmonics their bores should have. Projects on
older sounds don't change; choose 1.9 in the **Sound** menu to move one to it. There are no new settings.

**Dynamics.** Playing harder barely changed the level: on the flutes, by 0 to 1 dB from the softest to the hardest key.
**Why:** a waveguide settles at nearly the same swing however hard it is blown, the jet most of all. Now the breath
(velocity, breath controller, expression or aftertouch) also sets the loudness and the brightness.
A velocity of 0.8 at the default Velocity Sens is as loud as before, so a project moved to 1.9 keeps its balance, but
soft notes get softer. For the old, even level, turn **Velocity Sens** down.

| Softest to hardest key | Sound 1.8 | Sound 1.9 |
| --- | --- | --- |
| Flutes (nine instruments) | -1.0 to 0.2 dB | 9.5 to 10.8 dB |
| Clarinet, oboe, bassoon, alto sax, duduk | 0.7 to 2.0 dB | 9.9 to 12.4 dB |
| Suona, shehnai, hichiriki | 2.5 to 3.2 dB | 11.8 to 13.3 dB |
| Hulusi, bawu, sheng (free reeds, which hardly follow the breath) | 1.7 to 1.8 dB | 5.4 to 5.9 dB |
| Trumpet, horn, trombone | 2.7 to 3.2 dB | 12.6 to 13.8 dB |

(Median over each instrument's whole range, dry, at 48 kHz.)

**Conical reeds.** A real sax or oboe sounds even and odd harmonics alike; the model's even ones were 15 to 30 dB
too weak, so it leaned towards a clarinet. **Why:** it read the tube at half its length and at its full length and
mixed the two equally, and at even harmonics the two cancel. Sound 1.9 reads a cone (almost) only at its full length.

The bassoon's lowest four notes also start in tune the first time they are played: in the first 0.3 s they could be over 80 cents
off, and are now within 10. **Why:** a filter in the bore that removes very low frequencies sat too close to those notes. A
cone read this way fills more slowly, so the reed is pushed harder at the start: the lowest bassoon notes speak about as soon as on 1.8 (up to
about 30 ms later), alto sax and oboe sooner.

**Clarinet.** It keeps its hollow tone, but its even harmonics were 45 dB or more under the odd ones, far cleaner than a real
clarinet. **Why it needs its own fix:** a perfect cylinder cancels them, and a real clarinet's open tone holes don't
let it be perfect, mostly high up. Sound 1.9 adds them there, 10 to 19 dB under the odd ones.

The loudness, brightness and clarinet settings were set by hand, **not** fitted to recordings, so the clarinet's card
says "voiced". The oboe, bassoon and sax keep the filters fitted to recordings in Wind Morph 5, which were fitted to the model's
old harmonics; only their loudness was trimmed again.

#### Wind Morph 1.10.0

Sound 1.10 makes eight Western instruments sound closer to real ones at every loudness, and the plugin gets a new window.
Projects on older sounds don't change; choose 1.10 in the **Sound** menu to move one to it.

**The new window.** The **Play** page is one large surface: drag the puck left and right to morph from A to B, up to blow harder
(louder and brighter) and down to blow softer. The middle is normal breath; double-click to go back to it. It works on every sound version
and can be automated as **Breath (Play page)**. The knobs for A and B are on the **Shape A and B** page.

**Fitted from soft to loud.** The filters of 1.4 came from loud (ff) notes only. Sound 1.10 is fitted to the University of Iowa's soft, medium and
loud (pp, mf, ff) scales, on every second note, and checked on the notes in between:

- **Darker soft notes.** A soft real note loses far more of its upper harmonics than of its fundamental. The tone now follows the breath the same
  way, and a brass note starts dark and opens as the breath fills it.
- **A fuller flute.** The model's flute had almost no even harmonics: its second was about 33 dB too weak, which made it hollow.
- **Vibrato of its own.** A flute's vibrato pulses the breath as well as the pitch. A sax brightens as its pitch dips. A trumpet's moves the pitch alone.
  The other five had no vibrato recordings and keep a light pulse in the breath.

Distance from the recordings, in dB per harmonic (lower is closer), sound 1.9 -> 1.10:

| Instrument | Soft | Medium | Loud |
| --- | --- | --- | --- |
| Flute | 17 -> 6 | 18 -> 6 | 16 -> 6 |
| Oboe | 15 -> 6 | 11 -> 7 | 10 -> 6 |
| Clarinet | 16 -> 9 | 10 -> 7 | 9 -> 6 |
| Bassoon | 10 -> 6 | 10 -> 7 | 10 -> 9 |
| Alto Sax | 16 -> 8 | 9 -> 7 | 8 -> 7 |
| Trumpet | 14 -> 5 | 7 -> 3 | 6 -> 4 |
| French Horn | 14 -> 5 | 11 -> 5 | 7 -> 5 |
| Trombone | 17 -> 6 | 10 -> 5 | 7 -> 6 |

A velocity of 0.8 is about as loud as on 1.9 (within 2 dB). Piccolo, recorder, pan flute and the Eastern instruments are identical to 1.9: these recordings
don't include them. The lowest French horn notes can still start up to about 6 dB louder than they settle.

#### Wind Morph 1.11.0

The Eastern flutes sound less artificial, the dizi most of all. Projects on older sounds don't change; choose 1.11 in the **Sound**
menu to move one to it. Every instrument other than these five flutes and the horn is bit-identical to 1.10.

**Open pipes.** The dizi, xiao, shakuhachi, bansuri and ney are rebuilt. **Why:** the old model was a tube closed at one end, which
sounds mostly odd harmonics, like a clarinet, and filters covered it up. A real flute is open at both ends and sounds them all. The
sound now goes round the tube once per cycle, and the jet of air lags behind it as a real one does.

| Harmonic balance, average difference from the recordings | Sound 1.10 | Sound 1.11 |
| --- | --- | --- |
| Dizi, first player | 10.3 dB | 9.1 dB |
| Dizi, second player (its dimo is heard) | 15.4 dB | 8.2 dB |
| Bansuri | 5.9 dB | 3.6 dB |
| Ney | 4.9 dB | 3.3 dB |
| Shakuhachi | 7.1 dB | 4.4 dB |
| Xiao | 5.6 dB | 3.6 dB |

(Lower is closer. These are the notes the model was fitted to. Bansuri, shakuhachi and xiao use no correcting filter now: on notes it
wasn't fitted to, a filter was no better than the pipe alone. The first dizi player's recordings hardly buzz, so the two can't both be matched.)

**A living dimo.** The membrane is now a small, slack skin over a hole in the tube: the air inside pushes it, it stiffens as it
stretches, and it pushes back. **Why:** the old one was a buzz added on top, the same on every note. The new one depends on the note and
the breath. **Dimo** (Play and Shape pages) sets its tension: looser buzzes more, tighter is cleaner and sweeter, and 50% is the
setting matched to the recordings. The **Buzz** knob still sets how much of it you hear. Its constants were adjusted against the second player's recordings.

**Breath.** The hiss is darker and follows the tube, near the noise level of the bansuri, shakuhachi and xiao recordings. The dizi is still a
little cleaner than its recordings, and the ney a little less breathy. Blown far too hard, the flutes jump to a true octave.

**The horn's high notes.** On sound 1.10 a hard high note was only 5 dB louder than a soft one. In the recordings it is 8 to 9 dB. Sound 1.11
corrects that: over all its notes the horn is now 1.8 dB from the recordings on average (5.6 dB on 1.10). Its tone and its level at velocity 0.8 stay.

**Smoother morphs.** Each instrument's filter also delays its lowest harmonic a little, so two of them could partly cancel halfway through a
morph. When one of the flutes above or one of the eight instruments of 1.10 is in the morph, the plugin now lines the two up where that helps.
A slow morph from trumpet to dizi can still dip by up to about 10 dB on the way.

**Recordings used** (as well as those listed under Wind Morph 1.5.0; `tools/measure/fetch_freesound.py` fetches them):

1. Dizi: [CarlosCarty](https://freesound.org/people/CarlosCarty/sounds/339341/), CC0
2. Dizi: CarlosCarty, sounds [427849](https://freesound.org/people/CarlosCarty/sounds/427849/), [429050](https://freesound.org/people/CarlosCarty/sounds/429050/) and [429053](https://freesound.org/people/CarlosCarty/sounds/429053/), CC BY 4.0
3. Xiao: the plugin's own `reference-samples/Xiao` (see its `CREDITS.md`)
4. French horn: [University of Iowa Electronic Music Studios](https://theremin.music.uiowa.edu/MIS.html), free to use for any project

## How to use

### Install and make your first sound

The download is for Windows only; on macOS or Linux, build it (see Building).

1. Sign in to GitHub (it only gives build downloads to signed-in users).
2. Open the latest **Wind Morph** run under
   [Actions](https://github.com/briangooding/audio/actions/workflows/wind-morph.yml)
   and download `WindMorph-<version>-Windows`.
3. Right-click the zip and choose **Extract All**, because a DAW can't load a plugin from inside a zip.
4. Close your DAW, so the old plugin isn't in use.
5. Copy the whole `Wind Morph.vst3` folder (not just a file inside it) to
   `C:\Program Files\Common Files\VST3`, and allow the administrator prompt.
6. Open the DAW and rescan plugins, then add Wind Morph to an instrument track.
7. Play between **G4 and A6** (C4 is middle C). A new instance is a dizi, which
   like the real flute has no lower notes. To play any key, set **Range** (beside
   the keyboard at the bottom) to **Any note**.

The window opens small enough for your screen and remembers the size you drag it to.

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
- **Dimo** (from sound 1.11, with a dizi): how tightly its membrane is stretched.
- **Range** (beside the keyboard): *Traditional* plays only the instrument's
  real range; *Any note* plays every key.
- **Reference** (on each instrument, off to start): plays recordings of the real
  instrument, blended by **Ref Mix**.
- **Model attacks** (beside Reference, from sound 1.6): the model plays attacks,
  slurs and slides; the recording fills the held notes.
- **Sound** (in the header): the sound version this project plays with (see
  Versions). New instances use the newest; older projects keep theirs.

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

This builds Wind Morph and the frozen Wind Morph 2 to 5. Add `--target
WindMorph_VST3` to build just Wind Morph. The plugin ends up in
`build/WindMorph_artefacts/Release/VST3` (on macOS an
AU is built too). Linux also needs the development packages for ALSA, X11
(Xext, Xrandr, Xinerama, Xcursor, Xcomposite), FreeType and Fontconfig.

#### Tests

    build/WindMorphRenderTest_artefacts/Release/WindMorphRenderTest [output-dir]
    build/WindMorphHostCheck_artefacts/Release/WindMorphHostCheck "build/WindMorph_artefacts/Release/VST3/Wind Morph.vst3"
    build/WindMorphCompatCheck_artefacts/Release/WindMorphCompatCheck old.vst3 "build/WindMorph_artefacts/Release/VST3/Wind Morph.vst3" [random-runs]

The render test plays every instrument across its range and checks its pitch
(within 12 cents) and level. It also sweeps every Morphs patch from A to B
and back during a held note, checking for dips (under 9 dB overall) and
jumps (under 3 dB per 40 ms). It plays every factory patch through the
plugin, checks headroom, legato and the mod wheel, saves and reloads a patch
and the project state, checks Wind Morph 2's instrument switches and reference
recordings (a made-up recording is loaded, played at other pitches, blended and
checked for level and tuning), and draws both skins. For Wind Morph 3 it plays
every instrument and morph again with Eastern playing on, checks western
instruments are bit-identical to Wind Morph 2, and checks each tradition effect:
veiled meri notes, the ney's traditional neutral third, duduk grace notes (some,
not all, landing in tune), the hichiriki's enbai, free-reed pitch, and the drone
following the tonic. For Wind Morph 4 it plays every instrument across its whole
traditional range (top and bottom notes included) and checks each settles in tune,
checks a bassoon leaves out C6, F5 and A1 but plays E5 and Bb1, a xiao leaves out
C1, a silent key's note-off doesn't stop the sounding note, Any note plays
everything, the range follows the morph and a switched-off instrument, and the
ranges come back with the project. For Wind Morph 5 it checks the filter is
bit-identical to Wind Morph 4 when off and on instruments without one, that
trumpet, trombone, bassoon and horn get brighter like the real ones, that
every measured instrument stays in tune across its range with each note within
3.5 dB of its Wind Morph 4 loudness, and that morphing between two measured
instruments stays smooth. For 1.5.0 it checks that each project keeps its sound
version, that old states (which have none) get theirs from the plugin that made
them, that sound 1.0 to 1.2 ignore ranges, that only the five measured Eastern
instruments change on sound 1.5, that they gain real even harmonics, stay in
tune with each note within 3.5 dB of its 1.4 loudness, and morph smoothly.
For 1.6.0 it plays every instrument and morph again on sound 1.6 and checks: every
western instrument is bit-identical to 1.5; open and half-holed notes are in tune
and as loud as before; free reeds hold their pitch; the swell on crossing to a
half-holed note; slides, yuri, grace notes, dimo and breath responding as described;
that slides land true; Model attacks; random playing at extreme settings; and that
older patches and projects load with the new setting off.
For 1.7.0 it plays every instrument and morph again on sound 1.7 and checks, at 44.1, 48 and 96 kHz, that low notes
speak sooner than on 1.6 on every instrument, none starts with a blare, and held notes keep their level and
tuning; that the Attack knob still sets the pace; that random playing at extreme settings stays finite, dies
away and peaks about as high as on 1.6; and
that a project on sound 1.6 stays there.
For 1.8.0 it does the same on sound 1.8, with tighter limits, and checks that re-tongued notes don't click, a repeated
low bassoon note starts in tune, a one-second attack never drops back by more than 4 dB, held notes are as loud as on 1.6 (the middle of
five takes with different noise), and extreme playing peaks no higher than on 1.6.
For 1.9.0 it plays every instrument and morph again on sound 1.9 and checks, at 44.1, 48 and 96 kHz, that a hard
note is at least 7 dB louder than a soft one (4 on free reeds), that velocity 0.8 is as loud as on 1.8, and that both are in tune;
that a breath controller swell is smooth; the reeds' even harmonics; and random playing at extreme settings.
For 1.11.0 it plays every instrument and morph again on sound 1.11 and checks that the five flutes gain second harmonic against the third;
that they are in tune, soft to hard, and keep about their 1.10 level, at 44.1, 48 and 96 kHz; the horn's soft-to-loud range; that every other
instrument is bit-identical to 1.10; the dimo and its tension; that a held note morphing into a flute, or a slow breath swell, makes it speak;
full breath; and random playing at extreme settings.
Given an output directory it
writes demo recordings and screenshots there. The host check loads the built
VST3 through a VST3 host and plays a note. The compatibility check loads an
earlier release's VST3 (for example Wind Morph 1 or Wind Morph 5, built from
an older commit) beside the new one. For every factory patch and some random
settings, it moves the old one's saved state into the new one, saves and
reopens it again, and requires all three to play a phrase with identical samples.
Run it against every earlier release before each new version.

#### Known limits

These describe sounds 1.0 to 1.6. On sounds 1.7 to 1.11 low notes speak in about 0.05 to 0.26 seconds and none tested
blares at the start, though the lowest bassoon notes can still waver in pitch for the first 0.3 seconds (not on 1.9).

The lowest note or two of the conical reeds (alto sax, bassoon, suona,
shehnai) can start out of tune or briefly jump to a higher mode in the first
tenth of a second, much as on the real instruments. They settle within a few
cents. Pitch memory makes later attacks start much closer, but an occasional
cracked attack can still happen.

Wind Morph 4's traditional ranges reach lower than the old ones, and the model's
lowest notes are slow to speak: bassoon and horn notes below about E2 take 0.6 to
0.8 seconds to reach full level (the old range already did this at its bottom),
and the bassoon's Bb1 can crack after about a second before settling. Higher
notes speak within about 0.2 seconds.

### Layout

- `Source/PluginConfig.h`: which build the sources make (`WM_VARIANT`: 5 for
  Wind Morph 1.x, 1 to 4 for the frozen Wind Morph 2 to 5) and the sound versions
- `Source/WindModel.*`: the physical models, voices, intonation, morph, the
  reference-recording player, Wind Morph 3's Eastern playing, sound 1.6's living
  playing (`WindVoice::livingBlock`) and the attacks of sounds 1.7 and 1.8 (`WindVoice::startTongue`, `poiseTongue`), and sound 1.9's dynamics (`PerformanceParams::dynamics`), and sound 1.11's open pipes and dimo (`WindVoice::tickOpen`, `tickMembrane`) and sound 1.10's breath-following tone (`Radiation::darkHz`; no JUCE, so it can be tested on its own)
- `Source/Instruments.*`: the instrument library, factory patches, the
  Eastern instruments' traditions, Wind Morph 4's traditional ranges and
  the measured radiation (western from sound 1.4, Eastern from 1.5; seven more
  Eastern ones voiced by hand from 1.6)
- `tools/measure/`: scripts that compare the model with recordings and fit
  the measured radiation (see its README)
- `Source/PluginProcessor.*`: parameters, MIDI, reverb, patches, state
- `Source/PluginEditor.*`: the interface and the two skins

### Licence note

The plugin is built on [JUCE](https://juce.com), which is dual-licensed:
AGPLv3 or a commercial JUCE licence. Distributing binaries means complying
with one of those.

## Deploy

### Getting the plugin

Every push that changes this folder builds Wind Morph for Windows
(`.github/workflows/wind-morph.yml` at the repository root; it can also be run
by hand from the **Actions** tab). The download holds only `Wind Morph.vst3`. To install it, follow **Install and
make your first sound** under How to use. GitHub deletes old build downloads after
a while; run the workflow again if none is left.

The `.vst3` has no version in its name on purpose, so a new build replaces the old
one instead of installing beside it (projects keep their sound). The build isn't
signed with a developer certificate, so Windows may warn about the download.
