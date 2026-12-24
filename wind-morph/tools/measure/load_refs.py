import sys, os, numpy as np, soundfile as sf
from scipy.signal import resample_poly
def load(path):
    x, sr = sf.read(path, always_2d=True)
    x = x.mean(axis=1)
    if sr != 48000:
        from math import gcd
        g = gcd(int(sr), 48000); x = resample_poly(x, 48000 // g, int(sr) // g)
    return x
