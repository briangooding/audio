import re, sys, subprocess, urllib.parse, os, collections
base = "https://theremin.music.uiowa.edu/MIS-Pitches-2012/"
pages = { "Flute":"MISFlute2012", "Oboe":"MISOboe2012", "Clarinet":"MISBbClarinet2012", "Bassoon":"MISBassoon2012",
          "Alto Sax":"MISEbAltoSaxophone2012", "French Horn":"MISHorn2012", "Trumpet":"MISBbTrumpet2012", "Trombone":"MISTenorTrombone2012" }
names = {"C":0,"Db":1,"D":2,"Eb":3,"E":4,"F":5,"Gb":6,"G":7,"Ab":8,"A":9,"Bb":10,"B":11,"C#":1,"D#":3,"F#":6,"G#":8,"A#":10}
out = sys.argv[1]
for inst, page in pages.items():
    html = subprocess.run(["curl","-s","-m","30",base+page+".html"],capture_output=True,text=True).stdout
    links = re.findall(r'href="([^"]+\.aiff?)"', html, re.I)
    byNote = collections.defaultdict(list)
    for l in links:
        f = l.split("/")[-1]
        m = re.search(r'\.([A-G][b#]?)(\d)\.', f)
        if not m: continue
        midi = 12*(int(m.group(2))+1) + names[m.group(1)]
        byNote[midi].append(l)
    def score(l):
        f=l.lower(); s=0
        if ".mf." in f: s+=4
        elif ".ff." in f: s+=2
        if ".vib." in f: s+=1
        if "stereo" in f: s+=0
        return s
    notes = sorted(byNote)
    if not notes: print(inst, "no links"); continue
    pick = notes[::max(1,len(notes)//7)][:8]
    d = os.path.join(out, inst.replace(" ","_")); os.makedirs(d, exist_ok=True)
    for n in pick:
        l = max(byNote[n], key=score)
        url = urllib.parse.urljoin(base+page+".html", l).replace(" ","%20")
        dest = os.path.join(d, f"{n}.aif")
        if not os.path.exists(dest):
            subprocess.run(["curl","-s","-m","120","-o",dest,url])
        print(inst, n, l.split("/")[-1], os.path.getsize(dest) if os.path.exists(dest) else 0)
