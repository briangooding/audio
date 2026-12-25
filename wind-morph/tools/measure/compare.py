import sys, os, tempfile, glob, subprocess, json, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from load_refs import load
from features import features, distance
HERE = os.path.dirname(os.path.abspath(__file__))
REFS = os.path.join(HERE, "refs", "iowa")
RANGES = {"Flute":(60,96),"Oboe":(58,93),"Clarinet":(50,94),"Bassoon":(34,76),"Alto Sax":(49,80),"French Horn":(35,77),"Trumpet":(52,82),"Trombone":(40,77),
          # Eastern: held notes found in Freesound recordings (fetch_freesound.py), measured the same way
          "Dizi":(67,93),"Bansuri":(57,86),"Duduk":(54,71),"Ney":(55,86),"Shakuhachi":(62,86),"Hulusi":(60,74)}
FREESOUND = os.path.join(HERE, "refs", "fs")
SECS = 2.4

_cache = {}
def held(inst):
    """Notes measured from the held notes of melodies and scales (averaged where a note is held more than once)."""
    from segments import held_notes
    lo, hi = RANGES[inst]
    per = {}
    for p in sorted(glob.glob(os.path.join(FREESOUND, inst, "*.*"))):
        if p.endswith(".json"): continue
        for note, detune, seg in held_notes(load(p), 48000, lo, hi):
            f = features(seg, 48000, note, steady_start=0.0, steady_len=len(seg) / 48000)
            if f: per.setdefault(note, []).append(f)
    out = {}
    for n, fs in per.items():
        K = min(len(f["harm"]) for f in fs)
        lin = np.mean([10 ** (f["harm"][:K] / 10) for f in fs], axis=0)
        f = dict(fs[0]); f["harm"] = 10 * np.log10(lin / lin.sum() + 1e-12)
        f["cent"] = float((lin * np.arange(1, K + 1)).sum() / lin.sum())
        f["noise"] = float(np.mean([g["noise"] for g in fs])); f["oddev"] = float(np.mean([g["oddev"] for g in fs]))
        out[n] = f
    return out

def real(inst):
    if inst not in _cache and os.path.isdir(os.path.join(FREESOUND, inst)) and not os.path.isdir(os.path.join(REFS, inst.replace(" ", "_"))):
        _cache[inst] = held(inst)
    if inst not in _cache:
        out = {}
        lo, hi = RANGES[inst]
        for p in sorted(glob.glob(os.path.join(REFS, inst.replace(" ", "_"), "*.aif"))):
            n = int(os.path.basename(p)[:-4])
            if lo <= n <= hi:
                f = features(load(p), 48000, n)
                if f: out[n] = f
        _cache[inst] = out
    return _cache[inst]

def model(inst, notes, overrides=None, tmp=os.path.join(tempfile.gettempdir(), "wm-model.f32"), env=None):
    args = [os.path.join(HERE, "wmrender"), inst, "1.0", str(SECS), tmp] + [str(n) for n in notes]
    args += [f"{k}={v}" for k, v in (overrides or {}).items()]
    subprocess.run(args, check=True, env=dict(os.environ, **(env or {})))
    y = np.fromfile(tmp, dtype=np.float32).astype(np.float64)
    L = int(SECS * 48000)
    res = {}
    for i, n in enumerate(notes):
        x = y[i * L:(i + 1) * L]
        f = features(x, 48000, n, steady_start=1.3, steady_len=0.5)   # settled (low notes are slow to speak)
        if f is None or not np.isfinite(f["level"]) or f["level"] < 1e-3:
            res[n] = None; continue
        # attack from the start of the note
        f2 = features(x, 48000, n)
        f["attack"] = f2["attack"] if f2 else 9999
        res[n] = f
    return res

def score(inst, overrides=None, verbose=False, env=None, notes=None):
    R = real(inst); notes = notes or sorted(R)
    M = model(inst, notes, overrides, env=env)
    ds = []; rows = []
    for n in notes:
        if M[n] is None:
            ds.append(30.0); rows.append((n, None)); continue
        # pitch check: the model must stay on the note
        cents = 1200 * np.log2(M[n]["f0"] / (440 * 2 ** ((n - 69) / 12)))
        d = distance(R[n], M[n]) + (20.0 if abs(cents) > 40 else 0.0)
        ds.append(d); rows.append((n, d))
    if verbose:
        for n in notes:
            r, m = R[n], M[n]
            if m is None: print(f"   {n:3d}  model silent"); continue
            print(f"   {n:3d}  dist {distance(r,m):5.1f}   centroid {r['cent']:4.1f}/{m['cent']:4.1f}   noise {r['noise']:6.1f}/{m['noise']:6.1f}"
                  f"   odd-even {r['oddev']:5.1f}/{m['oddev']:5.1f}   attack {r['attack']:5.0f}/{m['attack']:5.0f} ms")
    return float(np.mean(ds))

if __name__ == "__main__":
    for inst in (sys.argv[1:] or RANGES):
        print(f"{inst}: mean distance {score(inst, verbose=True):.2f}   (real/model)")
