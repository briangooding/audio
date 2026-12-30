import pickle,numpy as np
from c1 import rn
N=pickle.load(open('/home/claude/iowa/notes.pkl','rb')); hz=lambda n:440*2**((n-69)/12)
def hnr(x,sr,n,c=0):
    L=len(x); s=x[int(.3*L):int(.3*L)+int(min(.5*L,.6*sr))]; M=1<<17; w=np.blackman(len(s)); S=np.abs(np.fft.rfft(s*w,M))**2; F=np.fft.rfftfreq(M,1/sr); f=hz(n+c/100); b=(F>f*.97)&(F<f*1.03); f=F[b][np.argmax(S[b])]
    ok=(F>60)&(F<12000); r=F/f; near=np.abs(r-np.round(r))*f<max(12,.012*F.max()*0+6*sr/len(s)*.6); nn=ok&~near; no=S[nn].mean()*ok.sum(); return 10*np.log10(S[ok&near].sum()/no)
if __name__=='__main__':
  for i in('Flute','Oboe','Clarinet','Bassoon','Alto Sax','Trumpet','French Horn','Trombone'):
    o=[]
    for d,v in(('pp',.1),('mf',.7),('ff',1.)):
        q=[(z['note'],hnr(z['x'].astype(float),z['sr'],z['note'],z['cents'])) for z in N if z['inst']==i and z['dyn']==d and not z['vib']]; ns=sorted({n for n,_ in q})[::4]
        m={s:np.median([hnr(x[24000:96000],48000,n) for n,x in zip(ns,rn('./w8',i,ns,s,v,48000,2.5))]) for s in(9,10)}
        o.append(f"{d} real {np.median([b for _,b in q]):.0f} | 1.9 {m[9]:.0f} | 1.10 {m[10]:.0f}")
    print(f'{i:12s}',' ;  '.join(o),flush=True)
  print('horn 35-45 at .1',[round(hnr(x[24000:96000],48000,n)) for n,x in zip(range(35,46),rn('./w8','French Horn',list(range(35,46)),10,.1))])
