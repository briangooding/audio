import sys, os, tempfile, subprocess, numpy as np
H = os.path.dirname(os.path.abspath(__file__))
R = {"Oboe":(58,93),"Bassoon":(34,76),"Alto Sax":(49,80),"French Horn":(35,77),"Trumpet":(52,82),"Trombone":(40,77),
     "Dizi":(67,93),"Bansuri":(57,86),"Duduk":(54,71),"Ney":(55,86),"Shakuhachi":(62,86)}
def levels(inst, notes, measured):
    e = dict(os.environ); e.pop("WM_MEASURED", None)
    if measured: e["WM_MEASURED"] = "1"
    subprocess.run([os.path.join(H,"wmrender"), inst, "0.8", "2.0", os.path.join(tempfile.gettempdir(), "wm-levels.f32")]+[str(n) for n in notes], env=e, check=True)
    y = np.fromfile(os.path.join(tempfile.gettempdir(), "wm-levels.f32"), dtype=np.float32); L = 96000
    return np.array([np.sqrt(np.mean(y[i*L+60000:i*L+84000]**2)) for i in range(len(notes))])
for inst,(lo,hi) in ((k, R[k]) for k in (sys.argv[1:] or R)):
    nodes = [min(hi, lo + 6*i) for i in range(8)]
    # average a little around each node so one odd note doesn't set the curve
    trims = []
    for n in nodes:
        ns = [x for x in (n-1, n, n+1) if lo <= x <= hi]
        trims.append(float(np.median(20*np.log10(levels(inst, ns, False) / levels(inst, ns, True)))))
    print(f'"{inst}": low {lo}, trim {{ ' + ", ".join(f"{t:.1f}f" for t in trims) + " }")
