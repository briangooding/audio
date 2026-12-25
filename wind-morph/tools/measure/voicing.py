"""Sound 1.6: where the model lands, sound 1.5 against 1.6, note by note, for the
instruments with a voiced radiation (no recordings to fit) and the measured ones.

  python3 voicing.py [instrument...]          needs ./wmrender (or WMRENDER=path)

Prints per note: centroid (harmonics), odd/even dB, noise dB, level change dB and
the tuning error, then the loudness trim to put in findRadiation. For a measured
instrument the last column is the timbre distance between the two sounds: small
means 1.6 keeps the balance 1.5 was fitted to."""
import os, sys, subprocess, tempfile, numpy as np
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from features import features, distance
EXE = os.environ.get("WMRENDER", os.path.join(os.path.dirname(os.path.abspath(__file__)), "wmrender"))
RANGES = {"Suona": (65, 82), "Shehnai": (57, 81), "Hichiriki": (65, 81), "Xiao": (55, 81), "Hulusi": (60, 74), "Bawu": (60, 74), "Sheng": (55, 90),
          "Dizi": (67, 93), "Bansuri": (57, 86), "Duduk": (54, 71), "Ney": (55, 86), "Shakuhachi": (62, 86)}

def render(inst, notes, sound, vel="0.8"):
    env = dict(os.environ, WM_MEASURED="1", WM_SOUND=str(sound))
    if sound >= 6: env["WM_LIVING"] = "1"
    fd, tmp = tempfile.mkstemp(); os.close(fd)
    subprocess.run([EXE, inst, vel, "2.4", tmp] + [str(n) for n in notes] + ["vibDepth=0", "scoop=0"], check=True, env=env)
    y = np.fromfile(tmp, dtype=np.float32).astype(float); os.remove(tmp)
    return [features(y[i * 115200:(i + 1) * 115200], 48000, n, steady_start=1.3, steady_len=0.6) for i, n in enumerate(notes)]

def report(inst):
    lo, hi = RANGES[inst]
    notes = list(range(lo, hi + 1, 2))
    vel = os.environ.get("VEL", "0.8")
    old, new = render(inst, notes, 5, vel), render(inst, notes, 6, vel)
    out = [f"{inst}  (sound 1.5 -> 1.6)"]
    change = []
    for n, a, b in zip(notes, old, new):
        d = 20 * np.log10(b["level"] / a["level"]); change.append(d)
        cents = 1200 * np.log2(b["f0"] / (440 * 2 ** ((n - 69) / 12)))
        out.append(f"  {n:3d}  centroid {a['cent']:4.1f} -> {b['cent']:4.1f}   odd/even {a['oddev']:5.1f} -> {b['oddev']:5.1f}   noise {a['noise']:6.1f} -> {b['noise']:6.1f}"
                   f"   level {d:+5.1f}   {cents:+4.0f} c   distance {distance(a, b):5.1f}")
    trims = [-np.interp(min(hi, lo + 6 * i), notes, np.convolve(np.pad(change, 1, mode='edge'), [.25, .5, .25], 'valid')) for i in range(8)]
    out.append("  add to trim: { " + ", ".join(f"{t:.1f}f" for t in trims) + " }")
    return "\n".join(out)

if __name__ == "__main__":
    with ThreadPoolExecutor(4) as ex:
        for text in ex.map(report, sys.argv[1:] or RANGES): print(text, flush=True)
