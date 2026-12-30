import soundfile as sf,numpy as np,glob,re,pickle
from scipy.signal import resample_poly
from gnotes_n import N
hz=lambda n:440*2**((n-69)/12)
def score(s,n):  # harmonic energy share at note n
    S=np.abs(np.fft.rfft(s*np.hanning(len(s)),1<<17))**2; F=np.fft.rfftfreq(1<<17,1/48000); f=hz(n); t=S[(F>60)&(F<5000)].sum(); return sum(S[(F>k*f*2**(-.4/12))&(F<k*f*2**(.4/12))].sum() for k in range(1,9))/t
out=[]
for f in sorted(glob.glob('Guitar_mf/*.aif')):
    x,sr=sf.read(f); x=x if x.ndim==1 else x.mean(1); x=resample_poly(x,1,2) if sr==96000 else x
    m=re.search(r'(sul_?[A-Z])\.([A-G]b?)(\d)(?:([A-G]b?)(\d))?',f); lo=12*(int(m[3])+1)+N[m[2]]; hi=12*(int(m[5])+1)+N[m[4]] if m[4] else lo
    h=480; e=20*np.log10(np.sqrt(np.mean(x[:len(x)//h*h].reshape(-1,h)**2,1))+1e-9); st=[]
    for i in range(6,len(e)-60):
        if e[i:i+5].max()-e[i-5:i].max()>6 and e[i:i+5].max()>e.max()-30 and (not st or i-st[-1]>40): st.append(i)
    seq=[]; 
    for i in st:
        s=x[(i+8)*h:(i+58)*h]; sc={n:score(s,n) for n in range(lo-1,hi+2)}; f0s={n:(np.abs(np.dot(s*np.hanning(len(s)),np.exp(-2j*np.pi*hz(n)*np.arange(len(s))/48000)))) for n in sc}
        n=max(sc,key=lambda n:sc[n]); seq.append((i,n,sc[n],e[i:i+10].max()))
    got={}
    for i,n,s,l in seq:
        if s>.6 and lo<=n<=hi and (n not in got or l>got[n][1]+3): got[n]=(i,l)
    it=sorted(got.items()); ends=sorted(v[0] for v in got.values())+[len(e)]
    for n,(i,l) in it:
        nx=min(q for q in ends if q>i); out.append(dict(string=m[1],note=n,x=x[max(0,(i-3))*h:(nx-8)*h].astype('f4')))
    print(f.split('/')[-1],hi-lo+1,len(it),[(n,round((min(q for q in ends if q>v[0])-v[0])/100,1)) for n,v in it])
pickle.dump(out,open('gwork/g.pkl','wb')); print(len(out))
