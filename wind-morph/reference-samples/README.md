# Reference Samples
Hear real Eastern wind instruments beside Wind Morph's model of them, for judging and blending the sound
## Live
N/A: files used by the plugin
## What it does
- Held notes for eight instruments: dizi, xiao, shakuhachi, bansuri, duduk, ney, hulusi and bawu.
- One steady note per file, 48 kHz mono WAV, attacks and breaths trimmed off. `s` in a name means sharp (`Dizi_Fs5` is F#5).
- Missing: sheng, suona, shehnai and hichiriki. No clean solo recordings with a license that allows sharing were found.
## How to use
1. Copy the instrument folders into `Documents/Wind Morph Samples`.
2. In the plugin, choose the instrument, press *Samples...* and reload.
3. Turn on *Reference*. Turn on *Model attacks* too: these files have no attacks of their own.
## Run locally
N/A
## How it's built
Cut by [`tools/measure/make_reference.py`](../tools/measure/make_reference.py) from CC0 and CC BY recordings on Freesound (from
128 kbps previews). See [CREDITS.md](CREDITS.md): anyone sharing the CC BY files must keep the credit.
## Deploy
Not in the Windows download: get them from this folder.
