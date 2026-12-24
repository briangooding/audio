"""Timbre features of one sustained note, the same for a recording and the model.

harm   dB of harmonics 1..K (K*f0 < 10 kHz), relative to their total energy
cent   spectral centroid of the harmonics, in multiples of f0
oddev  energy of odd harmonics over even harmonics, dB (clarinet ~ +10, others ~ 0)
noise  energy between the harmonics over energy on them, dB (breathiness)
attack ms from 10% to 90% of the sustained level
"""
import numpy as np

SR = 48000

def midi_hz(n): return 440.0 * 2 ** ((n - 69) / 12)

def envelope(x, sr, ms=5):
    h = max(1, int(sr * ms / 1000))
    n = len(x) // h
    return np.sqrt(np.mean(x[: n * h].reshape(n, h) ** 2, axis=1)), h

def onset_and_steady(x, sr):
    env, hop = envelope(x, sr)
    peak = np.percentile(env, 98)
    on = int(np.argmax(env > 0.02 * peak))
    return on * hop, env, hop

def features(x, sr, note, steady_start=None, steady_len=0.5):
    x = np.asarray(x, dtype=np.float64)
    on, env, hop = onset_and_steady(x, sr)
    if steady_start is None:
        steady_start = on / sr + 0.35
    a = int(steady_start * sr)
    b = min(len(x), a + int(steady_len * sr))
    seg = x[a:b]
    if len(seg) < sr * 0.2:
        return None
    level = np.sqrt(np.mean(seg ** 2))
    # attack: from onset, first crossing of 10% and 90% of the steady level
    e = env[on // hop:]
    i10 = np.argmax(e > 0.1 * level); i90 = np.argmax(e > 0.9 * level)
    attack = max(0, (i90 - i10)) * hop / sr * 1000

    w = np.hanning(len(seg))
    spec = np.abs(np.fft.rfft(seg * w)) ** 2
    freqs = np.fft.rfftfreq(len(seg), 1 / sr)
    f0 = midi_hz(note)
    # refine f0 from the strongest of the first harmonics
    band = (freqs > f0 * 0.94) & (freqs < f0 * 1.06)
    if band.any():
        f0 = freqs[band][np.argmax(spec[band])]
    K = int(10000 // f0)
    harm = []
    on_mask = np.zeros_like(freqs, dtype=bool)
    for k in range(1, K + 1):
        m = (freqs > k * f0 - 0.25 * f0) & (freqs < k * f0 + 0.25 * f0)
        core = (freqs > k * f0 - 0.08 * f0 - 6) & (freqs < k * f0 + 0.08 * f0 + 6)
        on_mask |= core
        harm.append(spec[m].max() if m.any() else 1e-20)
    harm = np.array(harm)
    total = harm.sum()
    harm_db = 10 * np.log10(harm / total + 1e-12)
    ks = np.arange(1, K + 1)
    cent = float((harm * ks).sum() / total)
    odd = harm[0::2].sum(); even = harm[1::2].sum() + 1e-20
    rng = (freqs > 0.5 * f0) & (freqs < 10000)
    noise = 10 * np.log10(spec[rng & ~on_mask].sum() / (spec[rng & on_mask].sum() + 1e-20) + 1e-12)
    return dict(harm=harm_db, cent=cent, oddev=10 * np.log10(odd / even), noise=noise, attack=attack, f0=f0, level=level)

def distance(fr, fm):
    """How different the model note fm is from the real note fr (lower is closer)."""
    K = min(len(fr["harm"]), len(fm["harm"]))
    r, m = fr["harm"][:K], fm["harm"][:K]
    wt = (r > -45).astype(float) + 0.25          # harmonics that matter in the real note count most
    spec = np.sqrt(np.sum(wt * (np.maximum(r, -60) - np.maximum(m, -60)) ** 2) / wt.sum())
    return spec + 0.5 * abs(fr["noise"] - fm["noise"]) + 4.0 * abs(np.log2(fm["cent"] / fr["cent"]))
