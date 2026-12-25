import sys, os, tempfile, subprocess, numpy as np
H = os.path.dirname(os.path.abspath(__file__))
R = {"Oboe":(58,93),"Bassoon":(34,76),"Alto Sax":(49,80),"French Horn":(35,77),"Trumpet":(52,82),"Trombone":(40,77),
     "Dizi":(67,93),"Bansuri":(57,86),"Duduk":(54,71),"Ney":(55,86),"Shakuhachi":(62,86)}
for inst,(lo,hi) in ((k, R[k]) for k in (sys.argv[1:] or R)):
    notes = list(range(lo+1, hi+1, 3))
    out = []
    for env in (None, "1"):
        e = dict(os.environ); e.pop("WM_MEASURED", None)
        if env: e["WM_MEASURED"] = "1"
        subprocess.run([os.path.join(H,"wmrender"), inst, "0.8", "2.0", os.path.join(tempfile.gettempdir(), "wm-levels.f32")]+[str(n) for n in notes], env=e, check=True)
        y = np.fromfile(os.path.join(tempfile.gettempdir(), "wm-levels.f32"), dtype=np.float32); L = 96000
        out.append([np.sqrt(np.mean(y[i*L+60000:i*L+84000]**2)) for i in range(len(notes))])
    d = 20*np.log10(np.array(out[1])/np.array(out[0]))
    print(f"{inst:12s} level change dB: " + " ".join(f"{x:+.0f}" for x in d))
