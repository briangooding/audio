import os,numpy as np,pickle,sys,subprocess
from scipy.optimize import least_squares
from multiprocessing import Pool
from cmpd import T,V,hz,db
os.environ['RAW']='1'; SR=48000
PU=dict(zip(('pp','mf','ff'),eval(os.environ['PU'])))
def ch(x,n):
    f=hz(n); 
    s=x[int(.7*SR):int(1.7*SR)]; w=np.blackman(len(s)); S=np.abs(np.fft.rfft(s*w,1<<18)); F=np.fft.rfftfreq(1<<18,1/SR); b=(F>f*.97)&(F<f*1.03); f=F[b][np.argmax(S[b])]
    L=int(round(8*SR/f)); t=np.arange(L)/SR; P=[]
    K=min(40,int(20000/f)); E=np.exp(-2j*np.pi*f*np.outer(np.arange(1,K+1),t))
    # average over several positions, phase-aligned to H1
    for a in range(0,len(s)-L,len(s)//12):
        c=2/L*(E@(s[a:a+L]*1)); ph=np.angle(c[0]); P.append(c*np.exp(-1j*ph*np.arange(1,K+1)))
    return f,np.mean(P,0)*0+np.sqrt(np.mean(np.abs(P)**2,0))*np.exp(1j*np.angle(np.mean(P,0)))
def biq(kind,f,q,g,F):
    w0=2*np.pi*f/SR;al=np.sin(w0)/2/q;c=np.cos(w0)
    if kind=='hp': b=[(1+c)/2,-(1+c),(1+c)/2];a=[1+al,-2*c,1-al]
    elif kind=='lp': b=[(1-c)/2,1-c,(1-c)/2];a=[1+al,-2*c,1-al]
    else: A=10**(g/40);b=[1+al*A,-2*c,1-al*A];a=[1+al/A,-2*c,1-al/A]
    z=np.exp(-2j*np.pi*F/SR); return (b[0]+b[1]*z+b[2]*z*z)/(a[0]+a[1]*z+a[2]*z*z)
def onep(fc,F):
    p=np.exp(-2*np.pi*fc/SR); return (1-p)/(1-p*np.exp(-2j*np.pi*F/SR))
Nper=256; th=2*np.pi*np.arange(Nper)/Nper
def apply(P,f,c,push):
    # P: even,evenHigh,hpHz,(f,g,q)x3,lpHz,lpQ,C,alpha,s
    ev,evh,hp=P[0],P[1],P[2]; K=len(c); k=np.arange(1,K+1); F=k*f
    y=np.real(np.exp(1j*np.outer(th,k))@c); a=np.mean(np.abs(y))*1.5708
    h=biq('hp',max(800,1.8*f),.6,0,F)*c; yh=np.real(np.exp(1j*np.outer(th,k))@h)
    z=y+ev*y*y/a+evh*y*yh/a; Z=np.fft.fft(z)[1:K+1]/Nper*2
    H=biq('hp',hp,.5,0,F)**2
    for i in range(3): H=H*biq('pk',P[3+3*i],P[5+3*i],P[4+3*i],F)
    H=H*biq('lp',min(P[12],20000),P[13],0,F)
    fc=np.clip(P[14]*(f/440)**P[15]*np.exp(P[16]*push),60,20000); H=H*onep(fc,F)**2
    return np.abs(Z*H)
def unpack(x):
    e=np.exp; return [x[0],x[1],e(x[2]),e(x[3]),x[4],e(x[5]),e(x[6]),x[7],e(x[8]),e(x[9]),x[10],e(x[11]),e(x[12]),e(x[13]),e(x[14]),x[15],x[16]]
def data(i):
    D=[]
    for d in V:
        ns=sorted(k[3] for k in T if k[:3]==(i,d,False)); 
        subprocess.run(['./wraw','9','48000',str(V[d]),'2.2','.4','1','1',f'/tmp/r{i[:5]}.f32'.replace(' ','_'),i]+[str(n) for n in ns],check=True)
        o=np.fromfile(f'/tmp/r{i[:5]}.f32'.replace(' ','_'),'<f4').astype(float).reshape(len(ns),-1)
        for n,x in zip(ns,o): f,c=ch(x,n); D.append((d,n,f,c,T[(i,d,False,n)][2]))
    return D
def sm(D,i):  # real target smoothed over neighbouring notes: median of note-1..+1 per harmonic
    return D
def err(P,D,vec=True):
    r=[]
    for d,n,f,c,real in D:
        m=apply(P,f,c,PU[d]); K=min(len(real),len(m),20); q=db(m/np.sqrt((m**2).sum()))[:K]; a=real[:K]; w=(a>-45)+.15
        e=np.maximum(a,-60)-np.maximum(q,-60)
        r.append(e*np.sqrt(w/w.sum()) if vec else (d,n,np.sqrt((w*e*e).sum()/w.sum())))
    return np.concatenate(r) if vec else r
lg=np.log
lo=[0,0,lg(20),lg(150),-18,lg(.4),lg(500),-18,lg(.4),lg(1500),-18,lg(.4),lg(3000),lg(.5),lg(300),-.2,0]
hi=[2.5,2.5,lg(250),lg(1200),18,lg(3),lg(3000),18,lg(3),lg(8000),18,lg(3),lg(16000),lg(1.2),lg(18000),1.2,4]
def fit(i):
    D=data(i); tr=[q for j,q in enumerate(D) if q[1]%2==0]; te=[q for q in D if q[1]%2]
    best=None
    for s in range(5):
        rng=np.random.default_rng(s); x0=np.array([.5,.3,lg(50),lg(400),0,0,lg(1300),0,0,lg(3500),0,0,lg(12000),lg(.7),lg(3000),.6,1.])+rng.normal(0,.25*(s>0),17); x0=np.clip(x0,np.array(lo)+1e-3,np.array(hi)-1e-3)
        reg=lambda x:np.concatenate([err(unpack(x),tr),.03*x[[4,7,10]]*np.sqrt(len(tr))/3])
        R=least_squares(reg,x0,bounds=(lo,hi),loss='soft_l1',f_scale=2.,max_nfev=60)
        if best is None or R.cost<best[0]: best=(R.cost,R.x)
    P=unpack(best[1]); E=err(P,te,False)
    return i,P,{d:round(float(np.mean([e for dd,n,e in E if dd==d])),1) for d in V}
if __name__=='__main__':
    ins=sys.argv[1:] or ['Flute','Oboe','Clarinet','Bassoon','Alto Sax','Trumpet','French Horn','Trombone']; O={}
    with Pool(2) as p:
        for i,P,E in p.imap_unordered(fit,ins): O[i]=P; print(i,E,[float('%.3g'%v) for v in P],flush=True)
    pickle.dump(O,open('fit10.pkl','wb'))
