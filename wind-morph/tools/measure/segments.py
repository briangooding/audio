"""Finds the steady, held notes inside a recording of a melody or a scale, so
they can be measured like single-note recordings.

A held note is a stretch of at least MIN_SECS where the pitch stays within
CENTS of its median and the level stays near its loudest. Each one is returned
as (sounding MIDI note, the middle of the stretch as audio), longest first per
note. Pitch is found with a YIN-style difference function every 10 ms.
"""
import numpy as np

MIN_SECS = 0.4
CENTS = 35.0


def yin_track(x, sr, fmin, fmax, hop=0.01, win=0.04):
    H, W = int(hop * sr), int(win * sr)
    tmin, tmax = max(2, int(sr / fmax)), min(int(sr / fmin), W - 2)
    nfft = 1 << int(np.ceil(np.log2(3 * W)))
    f0s, aper, lev = [], [], []
    for start in range(0, len(x) - 2 * W, H):
        frame = x[start:start + 2 * W]
        a = frame[:W]
        lev.append(np.sqrt(np.mean(a ** 2)))
        # d(tau) = sum a^2 + sum frame[tau:tau+W]^2 - 2 sum a*frame[tau:], via the FFT
        r = np.fft.irfft(np.fft.rfft(frame, nfft) * np.conj(np.fft.rfft(a, nfft)), nfft)[:tmax + 1]
        c = np.concatenate([[0.0], np.cumsum(frame ** 2)])
        e = c[np.arange(tmax + 1) + W] - c[np.arange(tmax + 1)]
        d = np.maximum(np.sum(a ** 2) + e - 2 * r, 0.0)
        cm = np.ones_like(d)
        cm[1:] = d[1:] / (np.cumsum(d[1:]) / np.arange(1, len(d)) + 1e-20)
        cand = np.where(cm[tmin:tmax] < 0.15)[0]
        if len(cand):
            t = cand[0] + tmin
            while t + 1 < tmax and cm[t + 1] < cm[t]:
                t += 1
        else:
            t = int(np.argmin(cm[tmin:tmax])) + tmin
        ap = float(cm[t])
        a1, b1, c1 = cm[t - 1], cm[t], cm[t + 1]
        den = a1 - 2 * b1 + c1
        t = t + (float(np.clip(0.5 * (a1 - c1) / den, -1, 1)) if den > 0 else 0.0)
        f0s.append(sr / t)
        aper.append(ap)
    return np.array(f0s), np.array(aper), np.array(lev), H


def held_notes(x, sr, low_note, high_note, max_per_note=2, take=0.5):
    fmin = 440 * 2 ** ((low_note - 1 - 69) / 12)
    fmax = 440 * 2 ** ((high_note + 1 - 69) / 12)
    f0, ap, lev, H = yin_track(x, sr, fmin, fmax)
    if len(f0) == 0:
        return []
    loud = np.percentile(lev, 99)
    voiced = (ap < 0.25) & (lev > loud * 10 ** (-24 / 20))
    cents = 1200 * np.log2(f0 / 440.0) + 6900
    runs, i, n = [], 0, len(f0)
    while i < n:
        if not voiced[i]:
            i += 1
            continue
        j = i
        while j + 1 < n and voiced[j + 1] and abs(cents[j + 1] - np.median(cents[i:j + 1])) < CENTS:
            j += 1
        if (j - i + 1) * H / sr >= MIN_SECS:
            runs.append((i, j))
        i = j + 1
    found = {}
    for i, j in runs:
        note = int(round(np.median(cents[i:j + 1]) / 100))
        if not low_note <= note <= high_note:
            continue
        # the middle of the stretch, at most `take` seconds, away from the attack and release
        mid = (i + j) // 2 * H
        half = int(min(take, (j - i) * H / sr * 0.6) * sr / 2)
        seg = x[max(0, mid - half):mid + half]
        if len(seg) >= 0.2 * sr:
            found.setdefault(note, []).append((len(seg), float(np.median(cents[i:j + 1]) - 100 * note), seg))
    out = []
    for note, segs in found.items():
        segs.sort(key=lambda s: -s[0])
        for length, detune, seg in segs[:max_per_note]:
            out.append((note, detune, seg))
    return sorted(out, key=lambda s: s[0])
