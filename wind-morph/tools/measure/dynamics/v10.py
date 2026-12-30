from wm import *
from c1 import rn
import sys
rng={'Dizi':(67,93),'Xiao':(55,86),'Shakuhachi':(62,86),'Bansuri':(57,88),'Ney':(55,86),'Duduk':(54,77),'Hulusi':(60,79),'Bawu':(60,81),'Sheng':(55,88),'Suona':(65,88),'Shehnai':(57,84),'Hichiriki':(65,81),'Flute':(60,96),'Piccolo':(74,104),'Recorder':(65,91),'Pan Flute':(67,91),'Clarinet':(50,89),'Oboe':(58,91),'Bassoon':(34,75),'Alto Sax':(49,80),'Trumpet':(52,82),'French Horn':(35,77),'Trombone':(40,72)}
r=lambda x,a,b,sr:np.sqrt(np.mean(x[int(a*sr):int(b*sr)]**2))
def bad(x,n,sr):
    L=r(x,1.2,1.9,sr); e=env(x,sr,midi_hz(n)); blare=20*np.log10(e[:int(.8*sr)].max()/L); c,_=pitch(x,sr,midi_hz(n),1.2,1.9,.55); return abs(c)>12,blare>6,c
for sr in (48000,44100,96000):
  tot={9:[0,0,0],10:[0,0,0]}
  for i,(a,b) in ((k,v) for k,v in rng.items() if k in('Flute','Oboe','Clarinet','Bassoon','Alto Sax','Trumpet','French Horn','Trombone')):
    ns=list(range(a,b+1,1 if sr==48000 else 3)); row=[]
    for s in(9,10):
        lv={}
        for v in(.1,.5,.8,1.):
            o=rn('./w8',i,ns,s,v,sr); q=[bad(x,n,sr) for x,n in zip(o,ns)]; lv[v]=np.array([20*np.log10(r(x,1.2,1.9,sr)) for x in o])
            tot[s][0]+=len(ns); tot[s][1]+=sum(k[0] for k in q); tot[s][2]+=sum(k[1] for k in q)
            if s==10 and sr==48000:
                off=[(n,round(k[2])) for n,k in zip(ns,q) if k[0]]; bl=[n for n,k in zip(ns,q) if k[1]]
                if off or bl: row.append(f'v{v} off{off} blare{bl}')
        row.append(f'{s}: range p-f {np.median(lv[1.]-lv[.1]):.1f} ({(lv[1.]-lv[.1]).min():.1f}..{(lv[1.]-lv[.1]).max():.1f}) L.8 {np.mean(lv[.8]):.1f} L1 {np.mean(lv[1.]):.1f}')
        K=lv
        if s==9: base=lv[.8]
        else: row.append(f'vs1.9 at .8: {(lv[.8]-base).min():+.1f}..{(lv[.8]-base).max():+.1f}')
    if sr==48000: print(i,' | '.join(row),flush=True)
  print(sr,'notes, off pitch, blare:',tot,flush=True)
