import os,sys,numpy as np
sys.path.insert(0,'/home/claude/iowa')
from vib import vb
from c1 import rn
for i,ns,d in(('Flute',[62,67,72,77,82,88],.3),('Alto Sax',[52,57,62,67,72,77],.17),('Trumpet',[55,60,65,70,75,80],.11),('Oboe',[60,67,74,81],.18),('Clarinet',[55,62,70,80],.2),('Bassoon',[40,47,55,62],.12)):
    for snd in(9,10):
        for v in(.1,.7,1.):
            os.environ['VD']=str(d); o=rn('./wv',i,ns,snd,v,48000,5.0); M=np.array([r for n,x in zip(ns,o) for r in[vb(x[48000:int(4.5*48000)],48000,n)] if r])
            ph=np.angle(np.mean(np.exp(1j*np.radians(M[:,5]))),deg=True); print(i,'sound',snd,'vel',v,' '.join('%.1f'%z for z in np.median(M[:,:5],0)),'phase %.0f'%ph,flush=True)
