"""Fetches the Eastern instrument recordings used for sounds 1.5 and 1.10 from Freesound
(previews, 128 kbps MP3: an API key is needed for the originals) into
refs/fs/<Instrument>/<id>.mp3, with refs/fs/manifest.json listing user,
license and page. Only CC0 and CC BY recordings of plain, dry playing.
Usage: python3 fetch_freesound.py [refs dir]"""
import json, os, re, subprocess, sys, time

SOUNDS = [  # instrument, Freesound user, sound id, license
    ('Dizi', 'Hypnotriod', '384956', 'CC0'),
    ('Dizi', 'Hypnotriod', '384954', 'CC0'),
    ('Dizi', 'Hypnotriod', '384960', 'CC0'),
    ('Dizi', 'Hypnotriod', '384958', 'CC0'),
    ('Dizi', 'Hypnotriod', '384957', 'CC0'),
    ('Dizi', 'Hypnotriod', '384961', 'CC0'),
    ('Dizi', 'Hypnotriod', '384951', 'CC0'),
    ('Dizi', 'Hypnotriod', '384952', 'CC0'),
    ('DiziC', 'CarlosCarty', '339341', 'CC0'),   # a second player, whose dimo is heard: sound 1.10
    ('DiziC', 'CarlosCarty', '427849', 'CC BY 4.0'),
    ('DiziC', 'CarlosCarty', '429050', 'CC BY 4.0'),
    ('DiziC', 'CarlosCarty', '429053', 'CC BY 4.0'),
    ('Bansuri', 'sankalp', '179693', 'CC BY 4.0'),
    ('Bansuri', 'sankalp', '179694', 'CC BY 4.0'),
    ('Bansuri', 'sankalp', '179696', 'CC BY 4.0'),
    ('Bansuri', 'sankalp', '179697', 'CC BY 4.0'),
    ('Bansuri', 'sankalp', '179698', 'CC BY 4.0'),
    ('Duduk', 'juskiddink', '180004', 'CC BY 4.0'),
    ('Duduk', 'juskiddink', '183454', 'CC BY 4.0'),
    ('Duduk', 'juskiddink', '184267', 'CC BY 4.0'),
    ('Duduk', 'ethnictune', '352572', 'CC0'),
    ('Ney', 'avnonsen', '440815', 'CC0'),
    ('Ney', 'avnonsen', '440816', 'CC0'),
    ('Ney', 'avnonsen', '440817', 'CC0'),
    ('Shakuhachi', 'makenoisemusic', '470651', 'CC0'),
    ('Hulusi', 'iluppai', '180239', 'CC0'),   # fetched and measured, but too short and unsteady to fit to
]

def page(url):
    return subprocess.run(["curl", "-s", "-L", "-m", "60", "-A", "Mozilla/5.0", url], capture_output=True, text=True).stdout

if __name__ == "__main__":
    out = os.path.join(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "refs"), "fs")
    manifest = {}
    for inst, user, sid, lic in SOUNDS:
        url = f"https://freesound.org/people/{user}/sounds/{sid}/"
        d = os.path.join(out, inst); os.makedirs(d, exist_ok=True)
        dest = os.path.join(d, sid + ".mp3")
        if not os.path.exists(dest):
            mp3 = re.search(r'data-mp3="([^"]+)"', page(url))
            if not mp3: print("no preview:", url); continue
            subprocess.run(["curl", "-s", "-L", "-m", "120", "-A", "Mozilla/5.0", "-o", dest, mp3.group(1).replace("-lq.", "-hq.")], check=True)
            time.sleep(1.5)
        manifest[f"{inst}/{sid}"] = dict(user=user, license=lic, url=url)
        print(inst, sid, user, lic)
    json.dump(manifest, open(os.path.join(out, "manifest.json"), "w"), indent=1)
