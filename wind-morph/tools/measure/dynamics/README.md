# Scripts used to fit sound 1.10

Working copies with paths from the session that made them; adjust the paths before running. Recordings: University of Iowa Electronic Music Studios (free to use for any project), pp, mf and ff scales. Order: get, notes, ref, fit10, tab10, trim10, then the checks (cmpd, vb10, atk, hn, v10).

How much louder a hard note is than a soft one, against the recordings (used for the horn of sound 1.11): run `get_span.py` (downloads the pp and ff scales to `raw/`), build `wv.cpp` with `Source/WindModel.cpp` and `Source/Instruments.cpp`, then `span.py ./wv`.
