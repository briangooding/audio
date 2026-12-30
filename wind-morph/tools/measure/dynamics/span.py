import soundfile as sf,numpy as np,os,re,subprocess,sys
from multiprocessing import Pool
hz=lambda n:440*2**((n-69)/12)
NN={'C':0,'Db':1,'D':2,'Eb':3,'E':4,'F':5,'Gb':6,'G':7,'Ab':8,'A':9,'Bb':10,'B':11}
def f0(x,sr,lo,hi):
    m=len(x)//2; s=x[max(0,m-4096):m+4096]; s=s-s.mean(); n=len(s); r=np.fft.irfft(abs(np.fft.rfft(s,4*n))**2)[:n]; r=r/(r[0]*(1-np.arange(n)/n)+1e-20)
    a,b=int(sr/hi),int(sr/lo)+2; g=r[a:b]; t=g.max(); k=a+next((i for i in range(1,len(g)-1) if g[i]>.9*t and g[i]>=g[i-1] and g[i]>=g[i+1]),int(g.argmax())); return sr/k
def one(fn):
    i,d=fn.split('__')[0].replace('_',' '),re.search(r'\.(pp|ff)\.',fn)[1]
    if '.vib' in fn: return []
    m=re.search(r'([A-G]b?)(\d)(?:([A-G]b?)(\d))?\.aif',fn); lo=12*(int(m[2])+1)+NN[m[1]]; hi=12*(int(m[4])+1)+NN[m[3]] if m[3] else lo
    x,sr=sf.read('raw/'+fn); x=x if x.ndim==1 else x.mean(1); h=int(sr*.01); e=np.sqrt((x[:len(x)//h*h].reshape(-1,h)**2).mean(1)); on=e>max(np.percentile(e,5)*3,np.percentile(e,97)*.03)
    R=[];k=0
    while k<len(on):
        if on[k]:
            j=k
            while j<len(on) and on[j:j+12].any(): j+=1
            if j-k>30:
                s=x[k*h:j*h]; n=round(69+12*np.log2(f0(s,sr,hz(lo-1.5),hz(hi+1.5))/440)); L=len(s); q=s[int(.25*L):int(.75*L)]
                if lo<=n<=hi: R.append((i,d,n,10*np.log10((q**2).mean())))
            k=j
        k+=1
    return R
if __name__=='__main__':
    D={}
    for R in Pool(3).map(one,sorted(os.listdir('raw'))):
        for i,d,n,l in R: D.setdefault((i,n),{}).setdefault(d,l)
    exe=sys.argv[1]
    def lv(i,s,v,ns):
        subprocess.run([exe,str(s),'48000',str(v),'1.9','.1','0','1','sp.f32',i]+[str(n) for n in ns],check=True); x=np.fromfile('sp.f32','<f4').reshape(len(ns),-1)[:,52800:]; return 10*np.log10((x**2).mean(1))
    for i in ('Flute','Oboe','Clarinet','Bassoon','Alto Sax','Trumpet','French Horn','Trombone'):
        ns=sorted(n for j,n in D if j==i and len(D[(j,n)])==2); r=np.array([D[(i,n)]['ff']-D[(i,n)]['pp'] for n in ns]); m={s:lv(i,s,1,ns)-lv(i,s,.1,ns) for s in(10,11)}
        print(i,len(ns),'notes; mean gap from real: 1.10 %.1f, 1.11 %.1f dB'%tuple(abs(m[s]-r).mean() for s in(10,11)))
        for c in np.array_split(np.arange(len(ns)),4): print('   %d-%d real %.1f  1.10 %.1f  1.11 %.1f'%(ns[c[0]],ns[c[-1]],r[c].mean(),m[10][c].mean(),m[11][c].mean()))
