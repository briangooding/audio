"""Measures a struck instrument from recordings and writes Source/Measured.h.

Each hit is split into (1) ringing modes: frequency, decay, level and phase, found
with subband ESPRIT, and (2) what is left: the strike, wires, air and room, stored as
the loudness of 12 noise bands over time. Usage: fit.py <recordings folder> <out.h>
"""
import sys, glob, numpy as np, soundfile as sf
from scipy import signal, linalg
SR=48000
T=np.array([0,2,5,10,20,35,60,100,170,300,550,1000])/1000.   # envelope points
FC=np.array([55*2**(.75*k) for k in range(12)])              # noise bands
Q=1.9
def bp(fc):
    w=2*np.pi*fc/SR; a=np.sin(w)/(2*Q); a0=1+a
    s=np.array([a,0,-a,a0,-2*np.cos(w),1-a])/a0
    return np.array([s,s])
SOS=[bp(f) for f in FC]
def load(p):
    x,sr=sf.read(p,always_2d=True); x=x[:,np.argmax((x**2).sum(0))]
    x=signal.resample_poly(x,160,147) if sr==44100 else x
    p=np.abs(x); on=np.argmax(p>p.max()*.02); return x[max(0,on-24):]
def esprit(x,lo,hi,start,maxlen):
    """poles in one band"""
    fc=(lo+hi)/2; bw=hi-lo; D=max(1,int(SR/(bw*2.4)))
    n=np.arange(len(x)); y=x*np.exp(-2j*np.pi*fc*n/SR)
    h=signal.firwin(8*D+1,bw*.75,fs=SR); y=signal.fftconvolve(y,h,'same')[int(start*SR)::D]
    N=min(len(y),int(maxlen*SR/D),360)
    if N<24: return []
    y=y[:N]; L=N//2; H=linalg.hankel(y[:L],y[L-1:])
    U,s,_=linalg.svd(H,full_matrices=False)
    k=min(int((s>s[0]*.02).sum()),9,L//3)
    U=U[:,:k]; z=linalg.eigvals(linalg.pinv(U[:-1])@U[1:])
    out=[]
    for p in z:
        f=fc+np.angle(p)*SR/D/2/np.pi; r=abs(p)
        if lo<=f<hi and r<1: 
            t=-3/np.log10(r)*D/SR
            if .04<t: out.append((f,t))
    return out
def basis(modes,n,ramp):
    t=np.arange(n)/SR; r=np.where(t<ramp,.5-.5*np.cos(np.pi*t/ramp),1.)
    B=np.empty((n,2*len(modes)))
    for i,(f,t60) in enumerate(modes):
        e=r*10**(-3*t/t60); B[:,2*i]=e*np.sin(2*np.pi*f*t); B[:,2*i+1]=e*np.cos(2*np.pi*f*t)
    return B
def solve(x,modes,n,ramp,reg=3e-4):
    n=min(n,len(x)); B=basis(modes,n,ramp); G=B.T@B
    c=np.linalg.solve(G+reg*np.diag(np.diag(G)),B.T@x[:n]); return c,B
def fit(x,cfg):
    edges=[cfg['lo']]
    while edges[-1]<cfg['hi']: edges.append(edges[-1]+max(cfg['bw'],edges[-1]*.16))
    m=[]
    for a,b in zip(edges,edges[1:]): m+=esprit(x,a,b,cfg['skip'],cfg['len'])
    m=[(f,min(t,cfg['tmax'])) for f,t in m]
    n=int(cfg['len']*SR)
    while True:
        c,B=solve(x,m,n,cfg['ramp'])
        e=np.array([((B[:,2*i:2*i+2]@c[2*i:2*i+2])**2).sum() for i in range(len(m))])
        if len(m)<=cfg['max'] and e.min()>e.max()*1e-6: break
        k=max(1,(len(m)-cfg['max'])//2) if len(m)>cfg['max'] else 1
        drop=set(np.argsort(e)[:k]); m=[q for i,q in enumerate(m) if i not in drop]
    return m
def noise_env(res,tail=True):
    P=np.zeros((12,len(T)))
    for j,s in enumerate(SOS):
        y=signal.sosfilt(s,np.r_[res,np.zeros(SR//10)])**2
        for i,t in enumerate(T):
            w=max(.0015,t*.25,1/FC[j]); a=int(max(0,t-w/2)*SR); b=int((t+w/2)*SR)+1
            P[j,i]=y[a:b].mean() if b<len(res) else 0
        floor=y[max(0,len(res)-SR//5):len(res)-SR//20].mean()
        if not tail: P[j]=np.maximum(P[j]-2*floor,0); continue
        # Where a sound sinks into the recording's hiss, carry on its fade instead of cutting it.
        good=P[j]>4*floor+1e-12; k=int(good.argmin()) if not good.all() else len(T); P[j]=np.maximum(P[j]-floor,0)
        if 3<=k<len(T):
            rate=np.clip(np.log(P[j,k-1]/P[j,k-3])/(T[k-1]-T[k-3]),-80,-6)
            P[j,k:]=P[j,k-1]*np.exp(rate*(T[k:]-T[k-1]))
    P[:,-1]=0
    return P
rng=np.random.default_rng(1); W=rng.standard_normal(SR*4)
Nb=[signal.sosfilt(s,W) for s in SOS]; Nb=[v/v.std() for v in Nb]
LEAK=np.array([[ (signal.sosfilt(SOS[j],Nb[i])**2).mean() for i in range(12)] for j in range(12)])
def unleak(P):
    # Neighboring bands overlap. A few multiplicative steps undo that and stay above zero.
    P=P+1e-11; N=P.copy()
    for _ in range(8): N*=(LEAK.T@(P/np.maximum(LEAK@N,1e-30)))/LEAK.sum(0)[:,None]
    return N
CFG={
 'Marimba':dict(zones=[('F3',),('C4',),('G4',),('B4',)],files='marimba/*_{z}_{v}_*.wav',layers=['soft','med','loud'],
   lo=60,hi=9000,bw=90,skip=.004,len=2.2,tmax=6,max=36,ramp=.0012,f0=[349.2,523.3,784,987.8]),
 'Timpani':dict(zones=[('1',),('2',),('3',),('4',),('5',)],files='timpani/Timpani{z}_Hit_{v}_*.wav',layers=['v2','v3','v4'],
   lo=50,hi=2600,bw=45,skip=.006,len=2.6,tmax=6,max=56,ramp=.003,f0=[90.1,122,142.5,167.5,191]),
 'Snare':dict(zones=[('',)],files='snare/*HitSN_{v}_*.wav',layers=['v3','v5','v6','v7','v9'],vel=[.15,.35,.55,.78,1.],takes=2,
   lo=80,hi=3500,bw=80,skip=.002,len=.6,tmax=1.2,max=40,ramp=.001,f0=[0]),
 'Vibraphone':dict(zones=[('D4',),('F4',),('A4',)],files='vibraphone/Vibes_{v}_rr1_Main.wav',layers=['soft_{z}_v1','soft_{z}_v2','hard_{z}_v3'],
   lo=80,hi=9000,bw=110,skip=.004,notch=4,len=4.,tmax=14,max=36,ramp=.001,f0=[587.4,698.4,880]),
 'Xylophone':dict(zones=[('C4',),('G4',),('C5',),('G5',)],files='xylophone/Xylo_{v}_01_far.wav',layers=['Medium_{z}_pp','Medium_{z}_ff','Hard_{z}_ff'],
   lo=80,hi=13000,bw=110,skip=.002,notch=4,len=1.4,tmax=4,max=48,ramp=.0006,f0=[527,790,1056,1582.5]),
 'Woodblock':dict(zones=[('',)],files='woodblock/wood_click_{v}.wav',layers=['pp_rr*','f_rr*','ff'],poles=[0,1,2],
   lo=200,hi=9000,bw=150,skip=.001,len=.3,tmax=.6,max=56,ramp=.0005,f0=[1375]),
 'Saron':dict(zones=[(str(i),) for i in range(1,8)],files='saron/SBPL{z}.wav',layers=['']*3,tilt=[-5,-2,0],
   lo=150,hi=12000,bw=120,skip=.002,notch=4,len=3.,tmax=12,max=40,ramp=.0006,f0=[571.5,620.5,677.6,792.5,844.4,905.5,987]),
 'Tabla':dict(zones=[('low',),('high',)],files='tabla/tabla_{v}.flac',layers=[['ghe6','ghe5','ghe5'],['tun1','tun1','na_o']],poles=[1,2],tilt=[-4,0,0],bend=[4.6,0],bendT=.2,
   lo=60,hi=5000,bw=60,skip=.002,notch=4,len=1.3,tmax=5,max=56,ramp=.001,f0=[93,314]),
}

def run(root):
    out={}
    for name,c in CFG.items():
        zs=[]
        for zi,(z,) in enumerate(c['zones']):
            lay=c['layers'][zi] if isinstance(c['layers'][0],list) else c['layers']
            L=[[load(p) for p in sorted(glob.glob(f"{root}/{c['files'].format(z=z,v=v.format(z=z))}"))] for v in lay]
            assert all(L),(name,z); pk=[np.mean([np.abs(x).max() for x in l]) for l in L]
            src=[len(L)-1] if 'poles' not in c else sorted(set(c['poles']))
            m=[]
            for q in src: m+=fit(L[q][0],dict(c,max=c['max']//len(src)))
            u=[]
            for f,t in m:
                if not any(abs(f/a-1)<.004 and .6<t/b<1.7 for a,b in u) or len(src)==1: u.append((f,t))
            m=u; fr=np.array([q[0] for q in m]); o=np.argsort(fr); m=[m[i] for i in o]; fr=fr[o]; t6=np.array([q[1] for q in m])
            n=int(c['len']*SR); takes=c.get('takes',1); old=name in('Marimba','Timpani')
            R=[[None]*len(L) for _ in range(takes)]
            for li,l in enumerate(L):
                got=[]
                for x in l:
                    x=x/np.abs(x).max(); k=min(n,len(x)); co,B=solve(x,m,k,c['ramp'])
                    full=basis(m,len(x),c['ramp'])@co if len(x)<SR*6 else np.r_[B@co,x[k:]]
                    tilt=10**(c.get('tilt',[0]*9)[li]*np.maximum(np.log2(fr/fr[0]+1e-9)-1,0)/20) if 'tilt' in c else 1
                    left=x-full
                    if c.get('notch'):   # what is left of the strong tones is fitting error, not noise
                        e=np.hypot(co[::2],co[1::2])*np.sqrt(t6)
                        for i in np.argsort(e)[::-1][:c['notch']]: left=signal.filtfilt(*signal.iirnotch(fr[i],6,SR),left)
                    P=noise_env(left,not old)
                    if 'tilt' in c: P=P*10**(c['tilt'][li]*np.maximum(np.log2(FC/(c['f0'][zi]*2)),0)/10)[:,None]
                    got.append((np.hypot(co[::2],co[1::2])*tilt,np.arctan2(co[1::2],co[::2]),P))
                for t in range(takes):
                    g=got[t::takes]
                    R[t][li]=(np.sqrt(np.mean([q[0]**2 for q in g],0)),g[0][1],np.sqrt(unleak(np.mean([q[2] for q in g],0))))
            a=R[0][-1][0]; f0=c['f0'][zi]
            if f0:
                s=np.abs(np.log2(fr/f0))<.03; w=sum(R[0][i][0]**2 for i in range(len(L))) if not old else a*a; f0=fr[s][np.argmax((w*t6)[s])]
            else: f0=fr[np.argmax(a*(fr<400))]
            x=L[-1][0]/np.abs(L[-1][0]).max(); k=min(n,len(x)); co,B=solve(x,m,k,c['ramp'])
            print(name,z,'pitch %.1f'%f0,'modes',len(m),'left over %.1f dB'%(10*np.log10(((x[:k]-B@co)**2).sum()/(x[:k]**2).sum())),flush=True)
            zs.append(dict(f0=f0,ratio=fr/f0,t60=t6,R=R,vel=c.get('vel',[.2,.55,1.]),bend=c.get('bend',[0]*9)[zi],bendT=c.get('bendT',.1)))
        out[name]=zs
    return out
def header(out,path,derived=()):
    h=["// Written by tools/fit.py. Don't edit by hand.",
       "// Measured from github.com/sgossner/VCSL (CC0), Sonic Pi's tabla samples (CC0) and","// github.com/Digitopia/CDM-GAMELAN-SAMPLE-LIBRARY (Artistic License 2.0). No audio is included.",
       "// NOT measured, built from published acoustics: "+', '.join(derived)+".","#pragma once","namespace pw::measured","{"]
    g=lambda q:(lambda t:t+'f' if '.' in t or 'e' in t else t+'.f')('%.4g'%q); F=lambda v:','.join(g(q) for q in np.ravel(v))
    D=lambda a:np.maximum(20*np.log10(np.maximum(a,1e-9)),-110)
    h+=["// levels and phases: [take][layer][mode]; noise: [take][layer][band][time], all in dB",
        "struct Zone { float hz; int count, layers, takes; const float *velocity, *ratio, *t60, *db, *phase, *noiseDb; float bend, bendTime; };",
        "inline constexpr float noiseTimes[12] {"+F(T)+"};","inline constexpr float noiseHz[12] {"+F(FC)+"};"]
    for n,zs in out.items():
        rows=[]
        for i,z in enumerate(zs):
            p=f"{n}{i}"; R=z['R']; A=lambda k,v:h.append(f"inline constexpr float {p}{k}[] {{{F(v)}}};")
            A('Vel',z['vel']);A('Ratio',z['ratio']);A('T60',z['t60']);A('Db',[[D(l[0]) for l in t] for t in R]);A('Phase',[[l[1] for l in t] for t in R]);A('Noise',[[D(l[2]) for l in t] for t in R])
            rows.append("{%s,%d,%d,%d,%sVel,%sRatio,%sT60,%sDb,%sPhase,%sNoise,%s,%s}"%(g(z['f0']),len(z['ratio']),len(R[0]),len(R),p,p,p,p,p,p,g(z['bend']),g(z['bendT'])))
        h.append(f"inline constexpr Zone {n}[] {{ "+', '.join(rows)+" };")
    h.append("}"); open(path,'w').write('\n'.join(h)+'\n')

def derive(out):
    """Four instruments with no recording. Mode ratios follow published acoustics; decays and
    levels are judged; the strike noise is borrowed from the closest measured instrument."""
    r=np.random.default_rng(7)
    def make(f0,ratio,t60,loud,soft,src,li=(0,1,-1),shift=0,cut=None,gain=0,stretch=1.,bend=0,bendT=.06):
        ratio,t60,loud,soft=map(np.asarray,(ratio,t60,loud,soft)); o=np.argsort(ratio); Rr=[]
        base=out[src[0]][src[1]]['R'][0]
        for w,l in zip((0,.55,1),li):
            N=base[l][2]; D=20*np.log10(np.maximum(N,1e-9)); D=np.stack([np.interp(T/stretch,T,d) for d in D])
            k=np.arange(12)-shift/.75; D=np.stack([np.interp(k,np.arange(12),D[:,i]) for i in range(12)],1)
            if cut: D=D-cut[0]*np.maximum(np.log2(FC/cut[1]),0)[:,None]*(1.6-.6*w)
            D[:,-1]=-110
            Rr.append((10**((soft+(loud-soft)*w)[o]/20),r.uniform(-.4,.4,len(o)),10**(np.maximum(D+gain,-110)/20)))
        return dict(f0=f0,ratio=ratio[o],t60=t60[o],R=[Rr],vel=[.2,.55,1.],bend=bend,bendT=bendT)
    # Taiko (nagado-daiko): ideal membrane modes. The air inside couples two slightly unequal
    # heads, so each mode is a pair; the lowest pair is far apart (Suzuki & Hwang 2008).
    mem=np.array([1,1.593,2.136,2.295,2.653,2.917,3.155,3.5,3.598,3.652,4.06,4.154,4.23,4.6,4.832,4.903,5.13,5.412,5.55,5.65,6.15,6.4,6.8,7.3])
    ra,t,l,s=[],[],[],[]
    for i,m in enumerate(mem):
        for side,(d,lv) in enumerate(((0,0),(.42 if i==0 else .018+.02*r.random(),-7-4*r.random()))):
            ra.append(m*(1+d)); t.append((1.15 if i==0 else 1.0/(m**.9))*(1 if side==0 else .7)*r.uniform(.8,1.2))
            lv=lv-5.5*np.log2(m)-(0 if i in(0,1,2,4) else 3)+r.normal(0,2); l.append(lv-9); s.append(lv-9-5*np.log2(m))
    out['Taiko']=[make(82.,ra,t,l,s,('Timpani',0),shift=.6,gain=4,cut=(3,1500),stretch=.6,bend=.45,bendT=.05)]
    # Ranat ek: an untuned hardwood bar (free-bar bending ratios 1, 2.76, 5.40, 8.93) made a little
    # thinner in the middle, plus twisting modes, over a trough and played with hard mallets.
    zs=[]
    for f0 in (392.,587.,880.,1320.):
        b=np.array([1,2.68,5.15,8.3,12.1]); tw=np.array([2.05,4.2,6.5,9.1]); k=(f0/587)**-.75
        ra=np.r_[b,b*1.004+.003,tw]*r.normal(1,.012,14); ra[0]=1; ra[5]=1.006
        t=np.r_[.62/b**.75,.35/b**.75,.16/tw**.5]*k; t=np.maximum(t,.03)
        l=np.r_[[-3,-9,-14,-19,-25],[-15,-19,-24,-29,-33],[-24,-25,-27,-30]]+r.normal(0,1.5,14)
        zs.append(make(f0,ra,t,l,l-4*np.log2(ra),('Xylophone',1 if f0<900 else 3),stretch=.6,gain=-3))
    out['RanatEk']=zs
    # T'rung: a bamboo tube closed at one node and cut away like a tongue. The air in the tube is tuned
    # to the note, so it feeds the fundamental and shortens it; the wall rings briefly above it.
    zs=[]
    for f0 in (294.,440.,660.,990.):
        k=(f0/440)**-.7; ra=np.array([1,1.012,2.04,2.71,2.78,3.05,4.6,5.2,5.35,7.1,8.4,9.8])*r.normal(1,.01,12); ra[0]=1;ra[1]=1.014
        t=np.array([.55,.22,.10,.13,.09,.09,.06,.07,.05,.045,.04,.035])*k
        l=np.array([-4,-9,-15,-7,-10,-12,-13,-12,-16,-18,-20,-23])+r.normal(0,1.5,12)
        zs.append(make(f0,ra,t,l,l-5*np.log2(ra),('Woodblock',0),shift=-.5,gain=-4,cut=(4,2500),stretch=.7))
    out['Trung']=zs
    # Mokugyo: two close peaks with a ratio of 1.15 and a padded stick touching for 1 to 6 ms
    # (Sunohara et al. 2005), then weak wood modes above.
    ra=np.array([1,1.15,1.62,2.05,2.4,2.93,3.4,3.9,4.7,5.6]); t=np.array([.22,.17,.09,.08,.07,.06,.05,.045,.04,.035])
    l=np.array([-4,-5,-19,-17,-21,-22,-25,-27,-31,-35.])
    out['Mokugyo']=[make(320.,ra,t,l,l-6*np.log2(ra),('Woodblock',0),shift=-2.0,gain=-8,cut=(6,900),stretch=.8)]
    return ['taiko','ranat ek',"t'rung",'mokugyo']
if __name__=='__main__':
    o=run(sys.argv[1]); d=derive(o); header(o,sys.argv[2],d)
