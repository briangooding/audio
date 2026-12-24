"""Fit, per instrument, one gain curve G(f) over absolute frequency so that
model harmonics + G(f) match the real harmonics (each note may differ by a
constant). G is piecewise linear in log frequency, smoothed. Cross-checked by
fitting on half the notes and scoring on the other half."""
import sys, os, json, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from compare import real, model, RANGES
from features import distance

NODES = np.geomspace(60, 12000, 22)

def basis(f):
    lf = np.log(np.clip(f, NODES[0], NODES[-1])); ln = np.log(NODES)
    B = np.zeros((len(f), len(NODES)))
    idx = np.clip(np.searchsorted(ln, lf) - 1, 0, len(NODES) - 2)
    t = (lf - ln[idx]) / (ln[idx + 1] - ln[idx])
    B[np.arange(len(f)), idx] = 1 - t; B[np.arange(len(f)), idx + 1] = t
    return B

def collect(R, M, notes):
    rows = []
    for n in notes:
        r, m = R[n], M[n]
        if m is None: continue
        K = min(len(r["harm"]), len(m["harm"]))
        for k in range(K):
            if r["harm"][k] > -50:
                rows.append((n, (k + 1) * m["f0"], r["harm"][k] - m["harm"][k]))
    return rows

def fit(rows, notes, lam=3.0, maxgain=36.0):
    ni = {n: i for i, n in enumerate(notes)}
    F = np.array([f for _, f, _ in rows]); D = np.array([d for *_, d in rows])
    B = basis(F)
    C = np.zeros((len(rows), len(notes)))
    for j, (n, _, _) in enumerate(rows): C[j, ni[n]] = 1
    A = np.hstack([B, C])
    # smoothness on second differences of G, and keep G near 0 where unseen
    S = np.zeros((len(NODES) - 2, A.shape[1]))
    for i in range(len(NODES) - 2): S[i, i:i + 3] = [1, -2, 1]
    Z = np.zeros((len(NODES), A.shape[1])); Z[:, :len(NODES)] = 0.05 * np.eye(len(NODES))
    X = np.vstack([A, lam * S, Z]); y = np.concatenate([D, np.zeros(len(S) + len(Z))])
    sol = np.linalg.lstsq(X, y, rcond=None)[0]
    G = sol[:len(NODES)]
    G = G - G.max()           # only relative shape matters; never boost above 0 dB overall
    return np.maximum(G, -maxgain)

def apply(m, G):
    """The model note's features as they would be after the filter."""
    m = dict(m)
    K = len(m["harm"])
    f = (np.arange(K) + 1) * m["f0"]
    lin = 10 ** ((m["harm"] + basis(f) @ G) / 10)
    tot = lin.sum()
    m["harm"] = 10 * np.log10(lin / tot + 1e-12)
    m["cent"] = float((lin * (np.arange(K) + 1)).sum() / tot)
    return m

if __name__ == "__main__":
    out = {}
    for inst in (sys.argv[1:] or RANGES):
        R = real(inst); notes = sorted(R); M = model(inst, notes)
        good = [n for n in notes if M[n] is not None]
        a, b = good[0::2], good[1::2]
        def mean_d(ns, G=None):
            return np.mean([distance(R[n], apply(M[n], G) if G is not None else M[n]) for n in ns])
        Ga = fit(collect(R, M, a), a); Gb = fit(collect(R, M, b), b)
        held = 0.5 * (mean_d(b, Ga) + mean_d(a, Gb))
        G = fit(collect(R, M, good), good)
        print(f"{inst:12s} before {mean_d(good):5.1f}   held-out after {held:5.1f}   fitted after {mean_d(good, G):5.1f}")
        print("             G(dB) @", " ".join(f"{int(f)}:{g:.0f}" for f, g in zip(NODES[::3], G[::3])))
        out[inst] = G.tolist()
    json.dump({"nodes": NODES.tolist(), "gains": out}, open(os.path.join(os.path.dirname(__file__), "eq_fit.json"), "w"), indent=1)
