# SOP: Photo Freq 3

SOP version 1.0.0 (December 29, 2026). Covers the Photo Freq 3 plugin for Windows.

## Purpose

Turn a picture into a playable sound, save it so you can get it back, and install a new build safely.

## Workflow

![Photo Freq 3 workflow: add the plugin, load a picture, choose a part, set it up, play, adjust, save a patch](docs/photo-freq-sop.drawio.svg)

The diagram file opens in [draw.io](https://app.diagrams.net), where you can edit it.

## Before you start

1. Download `PhotoFreq3-Windows` from the latest **Photo Freq** run under the repository's **Actions** tab, and unzip it. **Why:** that is the build that passed the tests.

2. Close your DAW, then copy `Photo Freq 3.vst3` to `C:\Program Files\Common Files\VST3`. **Why:** a DAW can lock a plugin that is loaded.

3. Open the DAW and rescan plugins.

4. Have a JPG, PNG or GIF ready. **Why:** other formats, such as HEIC or WebP, are ignored without a message.

## Make a sound

1. Add **Photo Freq 3** to an instrument track.

2. Click **Load Image...**, or drag the picture onto the picture panel.

3. To use only part of the picture, drag an **edge or corner** of the box inward first. **Why:** while the box covers the whole picture, dragging in the middle does nothing. Once it is smaller, you can drag inside it to move it or outside it to draw a new one. Double-click selects the whole picture again.

4. Choose **Tuning**. **Harmonic** gives one pitched tone; **Chromatic**, **Major**, **Minor** and **Pentatonic** play notes of a scale; **Free** spreads the rows evenly. **Why:** this changes the sound most, so set it before fine-tuning. **Range** has no effect in **Harmonic**.

5. Set **Scan Time** and **Scan Mode** (**Loop**, **Ping-Pong** or **One-Shot**).

6. Click **Play** to hold a C3, and **Stop** to end it. **Why:** you can listen without a keyboard. After a **One-Shot** scan the button still reads **Stop**, so click twice to play again.

## Shape the sound

1. If it sounds like a wash, raise **Contrast**, then **Threshold**. **Why:** photos are bright almost everywhere, so most rows play at once.

2. If it is harsh, raise **Tilt**, or lower **Cutoff** under **FILTER**. **Why:** both quiet the higher partials.

3. To hear **Stereo Width** on a black-and-white picture, set **Stereo Source** to **Alternate** or **Pitch**. **Why:** **Colour** places sound by red and blue only.

4. For bass, switch **On** under **SUB OSC** and set **Level**. **Follow** makes the picture control the sub's volume.

5. If chords distort, lower **Gain**.

## Save and reuse

1. Click **Save Patch...**. **Why:** the `.pfpatch` file holds the settings, the picture and the selected part.

2. To get it back, click **Load Patch...**, or drag the `.pfpatch` file onto the picture.

3. Play the track from MIDI. Each note starts its own scan, up to 8 at once.

## Release a new build

1. Read the folder's `CLAUDE.md` first. **Why:** a plugin change must not break projects that already use it.

2. Change the plugin, then push to `main`. The **Photo Freq** workflow builds and tests it.

3. Update this SOP and its diagram if a step or control name changed.

## Troubleshooting

| Problem | What to do |
|---|---|
| The plugin is not listed | Check the `.vst3` is in the VST3 folder, then rescan. |
| Nothing happens when a picture is dropped | Convert it to JPG, PNG or GIF. |
| No sound | Lower **Threshold**, check **Osc On** is ticked and raise **Gain**. |
| The box will not move | Drag an edge or corner inward first. |
| The window is taller than the screen | Drag the resize corner; the size resets when a picture or patch loads. |
