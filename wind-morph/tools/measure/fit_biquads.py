"""Turn each measured curve G(f) into a real-time chain: two equal high-pass
biquads, three peaks and a low-pass (RBJ cookbook, as in WindModel.cpp), then
check the chain on the model's real output and find the make-up gain."""
import sys, os, tempfile, json, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scipy.optimize import least_squares
from scipy.signal import sosfreqz, sosfilt
from compare import real, SECS, HERE
from features import features, distance
import subprocess
SR = 48000
from fit_eq import NODES as nodes
INSTS = ["Oboe", "Bassoon", "Alto Sax", "French Horn", "Trumpet", "Trombone"]

def rbj(kind, f, q, g=0.0):
    w = 2 * np.pi * min(f, 0.45 * SR) / SR; c = np.cos(w); al = np.sin(w) / (2 * q); A = 10 ** (g / 40)
    if kind == "hp": b = [(1 + c) / 2, -(1 + c), (1 + c) / 2]; a = [1 + al, -2 * c, 1 - al]
    if kind == "lp": b = [(1 - c) / 2, 1 - c, (1 - c) / 2]; a = [1 + al, -2 * c, 1 - al]
    if kind == "pk": b = [1 + al * A, -2 * c, 1 - al * A]; a = [1 + al / A, -2 * c, 1 - al / A]
    b = np.array(b) / a[0]; a = np.array(a) / a[0]
    return np.concatenate([b, a])

def chain(p):
    hpf, hpq, f1, g1, q1, f2, g2, q2, f3, g3, q3, lpf, lpq = p
    return np.array([rbj("hp", hpf, hpq), rbj("hp", hpf, hpq), rbj("pk", f1, q1, g1), rbj("pk", f2, q2, g2), rbj("pk", f3, q3, g3), rbj("lp", lpf, lpq)])

grid = np.geomspace(70, 11000, 120)
def interpG(G): return np.interp(np.log(grid), np.log(nodes), G)
def resp_db(p):
    _, h = sosfreqz(chain(p), worN=grid, fs=SR)
    return 20 * np.log10(np.abs(h) + 1e-12)

lo = [40, 0.5, 150, -18, 0.4, 500, -18, 0.4, 1500, -18, 0.4, 3000, 0.5]
hi = [1200, 1.5, 1200, 18, 4.0, 3000, 18, 4.0, 9000, 18, 4.0, 20000, 1.2]
x0 = [300, 0.8, 500, 3, 1.0, 1500, 3, 1.0, 4000, 0, 1.0, 12000, 0.7]

if __name__ == "__main__":
    fit = json.load(open(os.path.join(HERE, "eq_fit.json")))
    results = {}
    for inst in INSTS:
        target = interpG(np.array(fit["gains"][inst]))
        def res(p):
            r = resp_db(p) - target
            return r - r.mean()
        best = None
        for start_hp in (150, 300, 600):
            s = list(x0); s[0] = start_hp
            sol = least_squares(res, s, bounds=(lo, hi))
            if best is None or sol.cost < best.cost: best = sol
        p = best.x
        err = np.sqrt(np.mean(res(p) ** 2))
        # check on real renders, and find the make-up gain that keeps the loudness
        R = real(inst); notes = sorted(R); tmp = os.path.join(tempfile.gettempdir(), "wm-model.f32")
        subprocess.run([os.path.join(HERE, "wmrender"), inst, "1.0", str(SECS), tmp] + [str(n) for n in notes], check=True)
        y = np.fromfile(tmp, dtype=np.float32).astype(float); L = int(SECS * SR)
        sos = chain(p); before = []; after = []; ratios = []
        for i, n in enumerate(notes):
            x = y[i * L:(i + 1) * L]; z = sosfilt(sos, x)
            fb = features(x, SR, n, 1.3); fa = features(z, SR, n, 1.3)
            before.append(distance(R[n], fb)); after.append(distance(R[n], fa))
            ratios.append(fb["level"] / (fa["level"] + 1e-12))
        makeup = 20 * np.log10(np.median(ratios))
        print(f"{inst:12s} curve fit {err:4.1f} dB rms   distance {np.mean(before):5.1f} -> {np.mean(after):5.1f}   make-up {makeup:+.1f} dB")
        print("             hp %.0f Hz q%.2f | pk %.0f %+.1f q%.2f | pk %.0f %+.1f q%.2f | pk %.0f %+.1f q%.2f | lp %.0f q%.2f" % tuple(p))
        results[inst] = dict(params=[float(v) for v in p], makeup=float(makeup), before=float(np.mean(before)), after=float(np.mean(after)))
    json.dump(results, open(os.path.join(HERE, "biquad_fit.json"), "w"), indent=1)
