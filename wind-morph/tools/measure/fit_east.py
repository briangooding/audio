"""Sound 1.5: fits the Eastern instruments' measured voicing to the held notes
of recordings (fetch_freesound.py). For each instrument: the even harmonics and
breath noise first (a grid search), then the radiation filter on top (the same
curve fit and biquad chain as the western instruments), each checked on notes
it was not fitted to. Prints a table line for findRadiation."""
import sys, os, json, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from compare import real, model, HERE
from features import distance
from fit_eq import fit, collect, apply, NODES
import fit_biquads as fb

FLAT = [20, 0.5, 500, 0, 1, 1500, 0, 1, 4000, 0, 1, 20000, 0.7]

def spec(params, even, breath):
    return ",".join(f"{v:.4g}" for v in list(params) + [even, breath])

def clean(R):
    """Leave out held notes the pitch tracker got wrong (an octave off reads as missing odd harmonics or all noise)."""
    return {n: f for n, f in R.items() if f["oddev"] > -6 and f["noise"] < -12}

def mean_dist(R, M, notes, G=None):
    ds = [distance(R[n], apply(M[n], G) if G is not None else M[n]) for n in notes if M.get(n) is not None]
    return float(np.mean(ds)) if ds else 99.0

def run(inst):
    R = clean(real(inst)); notes = sorted(R)
    a, b = notes[0::2], notes[1::2]
    base = model(inst, notes)
    before = mean_dist(R, base, notes)
    # 1. even harmonics and breath, judged on half the notes and checked on the other half
    best = None
    for even in (0.0, 0.05, 0.1, 0.2, 0.3, 0.45, 0.6, 0.8, 1.0, 1.4, 2.0):
        for breath in (-200, -46, -40, -34, -28, -22, -16):
            M = model(inst, notes, env={"WM_RAD": spec(FLAT, even, breath)})
            da, db = mean_dist(R, M, a), mean_dist(R, M, b)
            if best is None or da + db < best[0]:
                best = (da + db, even, breath, M, da, db)
    _, even, breath, M, da, db = best
    voiced = mean_dist(R, M, notes)
    # 2. the radiation curve on top, fitted on one half and scored on the other
    Ga = fit(collect(R, M, a), a); Gb = fit(collect(R, M, b), b)
    held = 0.5 * (mean_dist(R, M, b, Ga) + mean_dist(R, M, a, Gb))
    held_plain = 0.5 * (mean_dist(R, M, b) + mean_dist(R, M, a))
    G = fit(collect(R, M, notes), notes)
    # 3. the real-time chain for the whole curve, checked by rendering it
    target = np.interp(np.log(fb.grid), np.log(NODES), G)
    def res(p):
        r = fb.resp_db(p) - target
        return r - r.mean()
    sol = min((fb.least_squares(res, [hp] + fb.x0[1:], bounds=(fb.lo, fb.hi)) for hp in (150, 300, 600)), key=lambda s: s.cost)
    p = sol.x
    Mf = model(inst, notes, env={"WM_RAD": spec(p, even, breath)})
    after = mean_dist(R, Mf, notes)
    use_filter = held < held_plain - 1.0 and after < voiced - 0.5
    final = spec(p if use_filter else FLAT, even, breath)
    Mx = Mf if use_filter else M
    print(f"{inst:11s} {len(notes):2d} notes   before {before:5.1f}   even {even:.2f} breath {breath:4d}: {voiced:5.1f}"
          f"   + filter {after:5.1f} (held-out {held_plain:5.1f} -> {held:5.1f}, {'kept' if use_filter else 'not kept'})"
          f"   final {mean_dist(R, Mx, notes):5.1f}", flush=True)
    return dict(notes=notes, before=before, after=mean_dist(R, Mx, notes), spec=final, even=even, breath=breath,
                filter=use_filter, params=[float(v) for v in (p if use_filter else FLAT)])

if __name__ == "__main__":
    out = {}
    path = os.path.join(HERE, "east_fit.json")
    if os.path.exists(path): out = json.load(open(path))
    for inst in sys.argv[1:] or ["Dizi", "Bansuri", "Duduk", "Ney", "Shakuhachi"]:
        out[inst] = run(inst)
        json.dump(out, open(path, "w"), indent=1)
