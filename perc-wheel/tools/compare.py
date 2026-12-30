"""Compares old and new renders with the recordings. Run in tools/ after building render.cpp.
Usage: compare.py <recordings folder>"""
import sys,glob,subprocess,numpy as np; sys.path.insert(0,'.')
from fit import *
import os
SEED=[0]
def render(kind,ev):
    SEED[0]+=1; os.environ['SEED']=str(SEED[0])
    open('ev.txt','w').write('\n'.join('%s %g %g %g'%e for e in ev)); subprocess.run(['./render',kind,'ev.txt','o.f32'],check=True,stderr=subprocess.DEVNULL)
    return np.fromfile('o.f32','f4').reshape(-1,2)
def spec(x):
    # loudness in third-octave-like bands over time, dB, level-matched
    x=np.r_[np.zeros(480),x,np.zeros(SR*2)][:int(SR*1.5)]; o=[]
    f,t,S=signal.stft(x,SR,nperseg=1024,noverlap=1024-240); P=abs(S)**2
    e=np.r_[60*2**(np.arange(0,8.01,1/3))]; B=np.array([P[(f>=a)&(f<max(b,a+47))].sum(0) for a,b in zip(e,e[1:])])
    return 10*np.log10(B+1e-12)
def dist(x,y):
    A,B=spec(x),spec(y); A-=A.max();B-=B.max(); w=(A>-55)|(B>-55); d=np.maximum(A,-65)-np.maximum(B,-65); return np.sqrt((d[w]**2).mean())
if __name__=='__main__':
  import struct
  root=sys.argv[1]
  hdr=open('../Source/Measured.h').read(); import re
  for n,c in CFG.items():
    hz=[float(v) for v in re.findall(r'\{ ([\d.e+]+)f?, \d+, '+n,hdr)]
    for li,(lay,vel) in enumerate(zip(c['layers'],[.2,.55,1.])):
      o,w,rr=[],[],[]
      for zi,(z,) in enumerate(c['zones']):
        xs=[load(p) for p in sorted(glob.glob(f"{root}/{c['files'].format(z=z,v=lay)}"))]
        h=hz[zi]
        a=load_=render('old',[(n,h if n!='Snare' else 0,vel,.01)])[:,0]; bs=[render('new',[(n,h if n!='Snare' else 0,vel,.01)]).mean(1) for _ in range(6)]
        al=lambda x:x[max(0,np.argmax(abs(x)>abs(x).max()*.02)-24):]
        for x in xs: o.append(dist(x,al(a))); w.append(np.mean([dist(x,al(b)) for b in bs]))
        if len(xs)>1: rr.append(dist(xs[0],xs[1]))
      print('%-8s %-5s old %.1f  new %.1f  two real takes %s'%(n,lay,np.mean(o),np.mean(w),'%.1f'%np.mean(rr) if rr else 'n/a'))
