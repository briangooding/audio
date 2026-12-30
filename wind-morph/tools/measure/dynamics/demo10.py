import subprocess,numpy as np,wave,pickle
from scipy.signal import resample_poly
N=pickle.load(open('/home/claude/iowa/notes.pkl','rb')); SR=48000
def fade(x):
    n=480; x=x.copy(); x[:n]*=np.linspace(0,1,n); m=min(len(x)//3,4800); x[-m:]*=np.linspace(1,0,m); return x
def syn(s,i,seq):
    subprocess.run(['./demo10',str(s),i,'/tmp/d.f32']+[str(v) for n in seq for v in n],check=True); return np.fromfile('/tmp/d.f32','<f4').astype(float)
def real(i,d,n,v,secs):
    c=[q for q in N if q['inst']==i and q['dyn']==d and q['vib']==v]; q=min(c,key=lambda q:(abs(q['note']-n),-len(q['x']))); x=resample_poly(q['x'].astype(float),160,147) if q['sr']==44100 else q['x'].astype(float); return fade(x[:int(secs*SR)]),q['note']
nrm=lambda x:x/np.abs(x).max()*.7
gap=lambda s:np.zeros(int(s*SR))
for i,n,ph in(('Flute',74,[72,74,76,79,81,79,76,72]),('Oboe',70,[67,70,72,74,77,74,72,67]),('Clarinet',62,[53,57,60,65,69,65,60,53]),('Bassoon',48,[41,45,48,53,55,53,48,41]),('Alto Sax',63,[58,61,63,65,68,65,63,58]),('Trumpet',67,[60,64,67,70,72,70,67,60]),('French Horn',58,[50,53,58,60,62,60,58,50]),('Trombone',53,[46,50,53,58,60,58,53,46])):
    v=i in('Flute','Alto Sax','Trumpet'); R=[];K=n
    for d in('pp','ff'):
        x,K=real(i,d,n,v,1.8); R+=[x,gap(.25)]
    real_=np.concatenate(R); parts=[]
    seq=lambda k:[(0,1.8,k,.1),(2.05,1.8,k,1.0)]
    P=[(j*.42,.4 if j<7 else 1.3,a,b) for j,(a,b) in enumerate(zip(ph,[.1,.25,.45,.75,1,.6,.3,.1]))]
    a,b=syn(9,i,seq(K)),syn(10,i,seq(K)); c,e=syn(9,i,P),syn(10,i,P)
    L=[nrm(real_),gap(.7),nrm(a),gap(.7),nrm(b),gap(1.2),nrm(c),gap(.7),nrm(e)]; t=np.cumsum([0]+[len(q)/SR for q in L]); x=np.concatenate(L)
    f=f"demos10/{i.replace(' ','-').lower()}-1.9-vs-1.10.wav"; w=wave.open(f,'wb'); w.setparams((1,2,SR,0,'NONE','')); w.writeframes((np.clip(x,-1,1)*32767).astype('<i2').tobytes()); w.close()
    print(i,'note',K,'real 0:00, 1.9 %.1f, 1.10 %.1f, phrase 1.9 %.1f, phrase 1.10 %.1f, end %.1f'%(t[2],t[4],t[6],t[8],t[9]))
