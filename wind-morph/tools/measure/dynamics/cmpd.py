import pickle,numpy as np,sys
sys.path.insert(0,'/home/claude/iowa')
from c1 import rn
from ref import harm,hz,db
T=pickle.load(open('/home/claude/iowa/ref.pkl','rb')); V={'pp':.1,'mf':.7,'ff':1.}
def model(b,i,ns,snd,v):
    o=rn(b,i,ns,snd,v,48000,2.2); R={}
    for n,x in zip(ns,o):
        H,r,f=harm(x[int(.6*48000):int(1.7*48000)],48000,n); R[n]=(db(r),(H**2*np.arange(1,len(H)+1)).sum()/(H**2).sum(),db(H/np.sqrt((H**2).sum())))
    return R
def dist(a,b):
    K=min(len(a),len(b),20); a,b=a[:K],b[:K]; w=(a>-45)+.15; return np.sqrt((w*(np.maximum(a,-60)-np.maximum(b,-60))**2).sum()/w.sum())
def table(b,snd,insts=('Flute','Oboe','Clarinet','Bassoon','Alto Sax','Trumpet','French Horn','Trombone'),step=3):
    for i in insts:
        line=[];LV={}
        for d in('pp','mf','ff'):
            ns=sorted(k[3] for k in T if k[:3]==(i,d,False))[::step]; M=model(b,i,ns,snd,V[d]); LV[d]=M
            line.append(f"{d}: dist {np.mean([dist(T[(i,d,False,n)][2],M[n][2]) for n in ns]):.1f} cent real {np.median([T[(i,d,False,n)][1] for n in ns]):.2f} model {np.median([M[n][1] for n in ns]):.2f}")
        print(f'{i:12s}',' | '.join(line),flush=True)
if __name__=='__main__': table('./w8',9)
