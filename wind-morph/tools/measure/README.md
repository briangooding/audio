# Wind Morph measuring tools
Compare Wind Morph's model with recordings of real instruments, and fit the measured radiation it uses from sound 1.4 (western) and 1.5 (Eastern)
## Live
N/A: offline tools, nothing is published.
## What it does
- `fetch_iowa.py refs/iowa`: downloads 7 or 8 single notes per instrument from the University of Iowa
  Electronic Music Studios' Musical Instrument Samples (free for any use) into `refs/` (ignored by git).
- `fetch_freesound.py`: downloads the Eastern recordings (CC0 and CC BY scales and melodies of dizi,
  bansuri, duduk, ney, shakuhachi and hulusi) from Freesound into `refs/fs/`, with a manifest of each one's
  user, license and page. The README's Wind Morph 1.5.0 section credits them.
- `segments.py`: finds the notes held steadily for at least 0.4 s in a phrase (a YIN pitch tracker), so a
  melody can be measured like single notes.
- `wmrender.cpp`: renders notes from the model, dry, at 48 kHz. `WM_MEASURED=1` turns on the measured
  radiation (`WM_SOUND=4` for sound 1.4's); `WM_LIVING=1` adds sound 1.6's playing; `WM_TONGUED=1` adds sound 1.7's quicker attacks (with `WM_POISED=1`, sound 1.8's); `WM_DYNAMICS=1` as well (with `WM_SOUND=9`) adds sound 1.9's dynamics and reeds; `WM_OPEN=1` turns on everything up to sound 1.10's open pipes (`WM_JET=drive,offset` tries a jet, `WM_TENSION=0..1` the dimo); `WM_RAD=...` tries a radiation before it goes in the table.
- `features.py`: the measurements, the same for a recording and the model: harmonic balance,
  brightness (centroid), odd/even balance, breath noise, attack time, and a combined distance.
- `compare.py` / `summary.py`: the model against every recording, note by note / as one number per instrument.
- `fit_eq.py`: fits one gain curve per instrument (checked on held-out notes), `fit_biquads.py` turns it
  into the real-time filter chain, `trim.py` measures the loudness trim. `levels.py` checks loudness per note.
- `voicing.py`: sound 1.5 against 1.6 note by note (brightness, odd/even, noise, loudness, tuning), for the
  instruments voiced by hand and to check the measured ones stay put. Needs only the renderer, no recordings.
- `make_reference.py`: cuts the plugin's `reference-samples/` out of openly licensed recordings, with their credits.
  Needs a Freesound API key. Never add Pianobook samples: its license forbids sharing or re-synthesizing them.
- `fit_east.py`: the Eastern instruments in one go: even harmonics and breath (grid search), then the filter,
  each judged on notes it wasn't fitted to; the filter is dropped where it doesn't help.
- `fit_open.py`: sound 1.10's open-pipe flutes: the jet's two settings, then a filter, judged on held-out notes.
## How to use
Build the renderer, fetch the recordings, then compare and fit (each script prints its results):

    g++ -O2 -std=c++17 -I../../Source wmrender.cpp ../../Source/WindModel.cpp ../../Source/Instruments.cpp -o wmrender
    python3 fetch_iowa.py refs/iowa
    python3 compare.py
    python3 fit_eq.py && python3 fit_biquads.py && WM_MEASURED=1 python3 trim.py

    python3 fetch_freesound.py
    python3 fit_east.py                      # writes east_fit.json
    WM_MEASURED=1 python3 trim.py Dizi Ney   # after copying the fit into the table
    python3 fit_open.py                      # sound 1.10's flutes

Copy the printed numbers into `findRadiation` in `Source/Instruments.cpp` (a sound change: a new sound version, gated with `since`).
## Run locally
As above. Needs Python 3 with numpy, scipy and soundfile, and a C++17 compiler.
## How it's built
Plain Python and one small C++ file linked against the plugin's own engine (no JUCE).
## Deploy
N/A: not shipped with the plugin.
