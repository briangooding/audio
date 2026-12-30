"""Fits the open-pipe Eastern flutes of sound 1.10: how hard the jet is driven and how far off the edge it sits,
then a filter, each judged on notes it wasn't fitted to. The filter is dropped where it doesn't help.
Usage: python3 fetch_freesound.py; python3 fit_open.py [Ney ...]   (the renderer must be built, see the README)
The dizi is compared below 4 kHz only, where its membrane adds nothing; the membrane's constants in
WindModel.cpp were then set against the energy of its 4 to 11 kHz buzz and the noise between the harmonics."""
import glob, itertools, os, subprocess, sys, tempfile, warnings
import numpy as np
from scipy.optimize import least_squares
from scipy.signal import sosfreqz
from features import SR
from fit_biquads import chain
from load_refs import load
from segments import held_notes

warnings.filterwarnings("ignore")
HERE = os.path.dirname(os.path.abspath(__file__))
RANGE = {"Dizi": (67, 93), "Bansuri": (57, 86), "Ney": (55, 86), "Shakuhachi": (62, 86), "Xiao": (55, 81)}
FLAT = [20, .5, 500, 0, 1, 1500, 0, 1, 4000, 0, 1, 18000, .7]
LOW = [20, .5, 200, -9, .5, 700, -9, .5, 2200, -9, .5, 3500, .5]
HIGH = [60, 1, 800, 9, 1.5, 2200, 9, 1.5, 8000, 9, 1.5, 18000, .9]
START = [40, .6, 400, 0, .9, 1300, 0, .9, 4000, 0, .9, 9000, .6]


def harmonics(x, n):
    """Pitch, and each harmonic's share of the energy in dB."""
    X = abs(np.fft.rfft(x * np.blackman(len(x)))) ** 2
    fr = np.fft.rfftfreq(len(x), 1 / SR)
    f = 440 * 2 ** ((n - 69) / 12)
    near = (fr > f * .94) & (fr < f * 1.06)
    f = fr[near][np.argmax(X[near])]
    e = np.array([X[abs(fr - k * f) < .06 * f + 5].sum() for k in range(1, min(int(12000 / f), 20) + 1)])
    return f, 10 * np.log10(e / e.sum() + 1e-9)


def recorded(inst):
    lo, hi = RANGE[inst]
    found = {}
    for path in glob.glob(f"{HERE}/refs/fs/{inst}/*.mp3"):
        for n, _, s in held_notes(load(path), SR, lo - 5, hi, max_per_note=3, take=1.5):
            if len(s) >= .4 * SR:
                h = harmonics(s, n)[1]
                if h[0] > -6: found.setdefault(n, []).append(h)
    for path in glob.glob(f"{HERE}/../../reference-samples/{inst}/*.wav"):
        name = os.path.basename(path)[:-4].split("_")[-1]
        n = 12 * (int(name[-1]) + 1) + ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"].index(name[:-1].replace("s", "#"))
        x = load(path)
        if len(x) >= .5 * SR: found.setdefault(n, []).append(harmonics(x[960:-960], n)[1])
    return {n: np.median([h[:min(map(len, v))] for h in v], 0) for n, v in sorted(found.items())}


def played(inst, notes, drive, offset):
    env = dict(os.environ, WM_OPEN="1", WM_JET=f"{drive},{offset}", WM_RAD=",".join(map(str, FLAT + [0, -200])))
    fd, path = tempfile.mkstemp(".f32"); os.close(fd)
    subprocess.run([f"{HERE}/wmrender", inst, "0.8", "1.6", path, *map(str, notes), "vibDepth=0", "buzz=0"], check=True, env=env)
    x = np.fromfile(path, np.float32).reshape(len(notes), -1).astype(float); os.remove(path)
    return {n: harmonics(x[i][int(.6 * SR):int(1.15 * SR)], n) for i, n in enumerate(notes)}


def errors(p, model, target, notes, top):
    r = []
    for n in notes:
        f, h = model[n]
        k = np.arange(1, min(len(h), len(target[n])) + 1); k = k[k * f < top]
        g = h[k - 1] + 20 * np.log10(abs(sosfreqz(chain(p), worN=k * f, fs=SR)[1]) + 1e-9)
        t = target[n][k - 1]
        r.append(np.where(t > -45, 1, .3) * (np.maximum(g - 10 * np.log10(np.sum(10 ** (g / 10))), -55) - np.maximum(t, -55)) / np.sqrt(len(k)))
    return np.concatenate(r)


def fit(*a):
    return least_squares(lambda p: np.r_[errors(p, *a), .06 * p[[3, 6, 9]]], START, bounds=(LOW, HIGH),
                         x_scale=np.maximum(np.abs(START), 1), max_nfev=30).x


def rms(p, model, target, notes, top):
    return np.sqrt(np.sum(errors(p, model, target, notes, top) ** 2) / len(notes))


if __name__ == "__main__":
    for inst in sys.argv[1:] or RANGE:
        target, top = recorded(inst), 4000 if inst == "Dizi" else 1e9
        notes, tries = list(target), []
        for jet in itertools.product((1.12, 1.25, 1.5, 1.9), (.3, .6, .9)):
            model = played(inst, notes, *jet)
            half = notes[::2], notes[1::2]
            held = np.mean([rms(fit(model, target, a, top), model, target, b, top) for a, b in (half, half[::-1])])
            tries.append((rms(FLAT, model, target, notes, top), held, jet, model))
        flat, best = min(tries, key=lambda t: t[0]), min(tries, key=lambda t: t[1])
        print(f"{inst}: {len(notes)} notes. No filter {flat[0]:.1f} dB with jet {flat[2]}; filtered, on held-out notes, {best[1]:.1f} dB with jet {best[2]}")
        if best[1] < flat[0] - 1: print("   filter", np.round(fit(best[3], target, notes, top), 2).tolist())
        else: print("   the filter doesn't help: leave it flat")
