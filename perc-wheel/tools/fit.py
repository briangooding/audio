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
def noise_env(res):
    P=np.zeros((12,len(T)))
    for j,s in enumerate(SOS):
        y=signal.sosfilt(s,np.r_[res,np.zeros(SR//10)])**2
        for i,t in enumerate(T):
            w=max(.0015,t*.25,1/FC[j]); a=int(max(0,t-w/2)*SR); b=int((t+w/2)*SR)+1
            P[j,i]=y[a:b].mean() if b<len(res) else 0
        q=y[max(0,len(res)-SR//5):len(res)-SR//20]; P[j]=np.maximum(P[j]-2*q.mean(),0)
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
 'Snare':dict(zones=[('',)],files='snare/*HitSN_{v}_*.wav',layers=['v3','v6','v9'],
   lo=80,hi=3500,bw=80,skip=.002,len=.6,tmax=1.2,max=40,ramp=.001,f0=[0]),
}
def run(root,verbose=True):
    out={}
    for name,c in CFG.items():
        zs=[]
        for zi,(z,) in enumerate(c['zones']):
            L=[[load(p) for p in sorted(glob.glob(f"{root}/{c['files'].format(z=z,v=v)}"))] for v in c['layers']]
            pk=[np.mean([np.abs(x).max() for x in l]) for l in L]
            m=fit(L[2][0],c); n=int(c['len']*SR)
            amp=[];phase=[];env=[]
            for li,l in enumerate(L):
                As=[];E=[];ph=None
                for x in l:
                    x=x/np.abs(x).max(); k=min(n,len(x)); co,B=solve(x,m,k,c['ramp'])
                    As.append(np.hypot(co[::2],co[1::2])); full=basis(m,len(x),c['ramp'])@co if len(x)<SR*6 else np.r_[B@co,x[k:]]
                    E.append(noise_env(x-full))
                    if ph is None: ph=np.arctan2(co[1::2],co[::2])
                amp.append(np.sqrt(np.mean(np.square(As),0)))
                phase.append(ph); P=np.mean(E,0); N=unleak(P); env.append(np.sqrt(N))
            fr=np.array([q[0] for q in m]); a=amp[2]
            f0=c['f0'][zi]
            if f0: 
                s=np.abs(np.log2(fr/f0))<.03; t6=np.array([q[1] for q in m]); f0=fr[s][np.argmax((a*a*t6)[s])]
            else: f0=fr[np.argmax(a*(fr<400))]
            x=L[2][0]/np.abs(L[2][0]).max(); k=min(n,len(x)); co,B=solve(x,m,k,c['ramp'])
            if verbose: print(name,z,'f0 %.1f'%f0,'modes',len(m),'fit residual %.1f dB'%(10*np.log10(((x[:k]-B@co)**2).sum()/(x[:k]**2).sum())),'layers pk',np.round(20*np.log10(pk),1),flush=True)
            o=np.argsort(fr); zs.append(dict(f0=f0,ratio=fr[o]/f0,t60=np.array([q[1] for q in m])[o],phase=[p[o] for p in phase],amp=[v[o] for v in amp],env=env))
        out[name]=zs
    return out
def header(out,path):
    h=["// Written by tools/fit.py from CC0 recordings (github.com/sgossner/VCSL). Don't edit by hand.","#pragma once","namespace pw::measured","{"]
    F=lambda v:','.join('%.4gf'%q if '.' in '%.4g'%q or 'e' in '%.4g'%q else '%.4g.f'%q for q in v)
    D=lambda a:np.maximum(20*np.log10(np.maximum(a,1e-9)),-110)
    h+=["struct Mode { float ratio, t60, phase[3], db[3]; };  // db: soft, medium, loud",
        "struct Zone { float hz; int count; const Mode* modes; float noiseDb[3][12][12]; };  // [layer][band][time]"]
    h.append("inline constexpr float noiseTimes[12] {"+F(T)+"};"); h.append("inline constexpr float noiseHz[12] {"+F(FC)+"};")
    for n,zs in out.items():
        for i,z in enumerate(zs):
            h.append(f"inline constexpr Mode {n}Modes{i}[] {{"); 
            for k in range(len(z['ratio'])): h.append("{%s,{%s},{%s}},"%(F([z['ratio'][k],z['t60'][k]]),F([p[k] for p in z['phase']]),F(D(np.array([a[k] for a in z['amp']])))))
            h.append("};")
        h.append(f"inline constexpr Zone {n}[] {{")
        for i,z in enumerate(zs):
            h.append("{ %s, %d, %sModes%d, {"%(F([z['f0']]),len(z['ratio']),n,i)+','.join('{'+','.join('{'+F(D(b))+'}' for b in e)+'}' for e in z['env'])+"} },")
        h.append("};")
    h.append("}"); open(path,'w').write('\n'.join(h)+'\n')
if __name__=='__main__': header(run(sys.argv[1]),sys.argv[2])
