# Wind Morph measuring tools
Compare Wind Morph's model with recordings of real instruments, and fit the measured radiation filters used by Wind Morph 5
## Live
N/A: offline tools, nothing is published.
## What it does
- `fetch_iowa.py refs/iowa`: downloads 7 or 8 single notes per instrument from the University of Iowa
  Electronic Music Studios' Musical Instrument Samples (free for any use) into `refs/` (ignored by git).
- `wmrender.cpp`: renders notes from the model, dry, at 48 kHz (`WM_MEASURED=1` turns on Wind Morph 5's filter).
- `features.py`: the measurements, the same for a recording and the model: harmonic balance,
  brightness (centroid), odd/even balance, breath noise, attack time, and a combined distance.
- `compare.py` / `summary.py`: the model against every recording, note by note / as one number per instrument.
- `fit_eq.py`: fits one gain curve per instrument (checked on held-out notes), `fit_biquads.py` turns it
  into the real-time filter chain, `trim.py` measures the loudness trim. `levels.py` checks loudness per note.
## How to use
Build the renderer, fetch the recordings, then compare and fit (each script prints its results):

    g++ -O2 -std=c++17 -I../../Source wmrender.cpp ../../Source/WindModel.cpp ../../Source/Instruments.cpp -o wmrender
    python3 fetch_iowa.py refs/iowa
    python3 compare.py
    python3 fit_eq.py && python3 fit_biquads.py && WM_MEASURED=1 python3 trim.py

Copy the printed numbers into `findRadiation` in `Source/Instruments.cpp` (a sound change: a new numbered version).
## Run locally
As above. Needs Python 3 with numpy, scipy and soundfile, and a C++17 compiler.
## How it's built
Plain Python and one small C++ file linked against the plugin's own engine (no JUCE).
## Deploy
N/A: not shipped with the plugin.
