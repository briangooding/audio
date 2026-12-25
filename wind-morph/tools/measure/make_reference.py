"""Cuts the held notes out of openly licensed recordings (CC0 and CC BY only) into
reference samples for the plugin: ../../reference-samples/<Instrument>/<Instrument>_<Note>.wav,
48 kHz mono, steady part only, one per note, with CREDITS.md beside them.
Freesound's API needs a key: set FREESOUND_KEY, or run where a proxy adds it.
The files are cut from the 128 kbps previews (originals need a signed-in user).
Usage: python3 make_reference.py [download dir]"""
import json, os, subprocess, sys, numpy as np, soundfile as sf
from concurrent.futures import ThreadPoolExecutor, ProcessPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from load_refs import load
from segments import held_notes
from features import features

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "reference-samples")
SOURCES = {  # instrument: Freesound ids. Solo, dry playing whose license allows sharing.
    "Dizi": [384951, 384952, 384953, 384954, 384955, 384956, 384957, 384958, 384959, 384960, 384961, 384962],
    "Xiao": [161911, 161912],
    "Shakuhachi": [470651, 84870],
    "Bansuri": [179693, 179694, 179695, 179696, 179697],
    "Duduk": [180004, 183454, 184267, 352572],
    "Ney": [440815, 440816, 440817, 328744],
    "Hulusi": [180239],
    "Bawu": [723979],
}
RANGES = {"Dizi": (67, 93), "Xiao": (55, 81), "Shakuhachi": (50, 86), "Bansuri": (50, 86), "Duduk": (54, 74), "Ney": (52, 88), "Hulusi": (60, 80), "Bawu": (60, 74)}
NAMES = "C Cs D Ds E F Fs G Gs A As B".split()   # "s" is sharp: "#" breaks web links. The plugin reads both.
MIN_SECS, MAX_NOISE = 0.6, -18.0

def fetch(job):
    inst, sid, root = job
    d = os.path.join(root, inst); os.makedirs(d, exist_ok=True)
    meta, mp3 = os.path.join(d, f"{sid}.json"), os.path.join(d, f"{sid}.mp3")
    if not os.path.exists(meta) or not os.path.exists(mp3):
        auth = ["-H", "Authorization: Token " + os.environ["FREESOUND_KEY"]] if "FREESOUND_KEY" in os.environ else []
        url = f"https://freesound.org/apiv2/sounds/{sid}/?fields=id,name,username,license,url,previews"
        info = json.loads(subprocess.run(["curl", "-sSf", "-m", "40", *auth, url], capture_output=True, check=True).stdout)
        subprocess.run(["curl", "-sSf", "-m", "90", "-o", mp3, info["previews"]["preview-hq-mp3"]], check=True)
        json.dump(info, open(meta, "w"))
    info = json.load(open(meta))
    lic = info["license"]
    if "zero" not in lic and "/by/" not in lic:
        raise SystemExit(f"{inst} {sid}: {lic} does not allow sharing")
    return inst, info, mp3

def try_fetch(job):
    try: return fetch(job)
    except subprocess.CalledProcessError as e: print("NOT FETCHED", job[0], job[1], e.stderr.decode().strip()); return None

def cut(job):
    inst, info, mp3 = job
    lo, hi = RANGES[inst]
    out = []
    for note, cents, seg in held_notes(load(mp3), 48000, lo, hi, max_per_note=3, take=4.0):
        secs = len(seg) / 48000
        f = features(seg, 48000, note, steady_start=0.0, steady_len=secs)
        if secs >= MIN_SECS and f and f["noise"] < MAX_NOISE and f["oddev"] > -6:   # odd harmonics missing: an octave error
            out.append((inst, note, secs, f["noise"], cents, seg, info))
    return out

if __name__ == "__main__":
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "refs", "api")
    with ThreadPoolExecutor(2) as ex: got = list(ex.map(try_fetch, [(i, s, root) for i, ids in SOURCES.items() for s in ids]))
    best = {}
    with ProcessPoolExecutor(4) as ex:
        for cuts in ex.map(cut, [g for g in got if g]):
            for c in cuts:
                k = c[:2]
                if k not in best or min(c[2], 2.0) - c[3] / 20 > min(best[k][2], 2.0) - best[k][3] / 20: best[k] = c   # long, then clean
    credits = ["# Credits", "", "Cut from these Freesound recordings. Changes: held notes only, mixed to mono, resampled to 48 kHz, leveled, short fades.", "",
               "| File | Seconds | Tuning | Recording | By | License |", "| --- | --- | --- | --- | --- | --- |"]
    for (inst, note), (_, _, secs, noise, cents, seg, info) in sorted(best.items()):
        fade = int(0.01 * 48000); seg = seg - seg.mean(); ramp = np.linspace(0, 1, fade)
        seg[:fade] *= ramp; seg[-fade:] *= ramp[::-1]
        seg *= min(0.1 / np.sqrt(np.mean(seg ** 2)), 0.9 / np.abs(seg).max())
        name = f"{inst}_{NAMES[note % 12]}{note // 12 - 1}.wav"
        os.makedirs(os.path.join(OUT, inst), exist_ok=True)
        sf.write(os.path.join(OUT, inst, name), seg, 48000, subtype="PCM_16")
        lic = info["license"]; short = "CC0" if "zero" in lic else "CC BY " + lic.rstrip("/").split("/")[-1]
        credits.append(f"| {name} | {secs:.1f} | {cents:+.0f} cents | [{info['name']}]({info['url']}) | {info['username']} | [{short}]({lic}) |")
        print(f"{name:22s} {secs:4.1f} s  noise {noise:4.0f} dB  {cents:+4.0f} cents  {info['id']} {short}")
    open(os.path.join(OUT, "CREDITS.md"), "w").write("\n".join(credits) + "\n")
