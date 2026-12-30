import soundfile as sf,numpy as np,os,re,pickle,sys
from scipy.signal import resample_poly
N={'C':0,'Db':1,'D':2,'Eb':3,'E':4,'F':5,'Gb':6,'G':7,'Ab':8,'A':9,'Bb':10,'B':11}
hz=lambda n:440*2**((n-69)/12)
def f0(x,sr,lo=45,hi=2600):
    n=4096*2; m=len(x)//2; s=x[max(0,m-n//2):m+n//2]; s=s-s.mean()
    if len(s)<2048: return 0
    F=np.fft.rfft(s,4*len(s)); r=np.fft.irfft(np.abs(F)**2)[:len(s)]; e=np.cumsum(s[::-1]**2)[::-1]; r=r/np.sqrt(e*e[0]+1e-20)[:len(r)] if 0 else r/(r[0]*(1-np.arange(len(r))/len(r))+1e-20)
    a,b=int(sr/hi),min(int(sr/lo),len(r)*2//3); seg=r[a:b]; top=seg.max(); k=a+next(i for i in range(1,len(seg)-1) if seg[i]>.93*top and seg[i]>=seg[i-1] and seg[i]>=seg[i+1]) if top>0 and seg.argmax() not in (0,len(seg)-1) else 0
    if not k: return 0
    d=r[k-1]-2*r[k]+r[k+1]; return sr/(k+.5*(r[k-1]-r[k+1])/d)
out=[]
for inst in sorted(d for d in os.listdir('.') if os.path.isdir(d)):
    cnt={}
    for f in sorted(os.listdir(inst)):
        dyn=re.search(r'\.(pp|mf|ff)\.',f)[1]; vib='novib' not in f.lower() and 'nonvib' not in f.lower() and '.vib' in f.lower()
        m=re.search(r'\.([A-G]b?)(\d)(?:([A-G]b?)(\d))?\.aif',f)
        try: x,sr=sf.read(os.path.join(inst,f))
        except Exception as ex: print('bad',f,ex); continue
        if x.ndim>1: x=x.mean(1)
        if m: lo=12*(int(m[2])+1)+N[m[1]]; hi=12*(int(m[4])+1)+N[m[3]] if m[3] else lo
        else: lo,hi=34,90
        h=int(sr*.01); e=np.sqrt(np.mean(x[:len(x)//h*h].reshape(-1,h)**2,1)); noise=np.percentile(e,5); top=np.percentile(e,97)
        on=e>max(noise*3,top*.03); seg=[];i=0
        while i<len(on):
            if on[i]:
                j=i
                while j<len(on) and on[j:j+12].any(): j+=1
                if j-i>30: seg.append((i,j))
                i=j
            i+=1
        got=0
        for a,b in seg:
            s=x[a*h:b*h]; f_=f0(s,sr)
            if f_<=0: continue
            n=69+12*np.log2(f_/440); k=round(n)
            if abs(n-k)>.45 or not(lo-1<=k<=hi+1): continue
            got+=1; out.append(dict(inst=inst.replace('_',' '),dyn=dyn,vib=vib,note=k,cents=100*(n-k),x=s.astype('f4'),sr=sr,noise=noise))
        cnt[f]=(got,hi-lo+1)
    print(inst,sum(v[0] for v in cnt.values()),'of',sum(v[1] for v in cnt.values()),{k:v for k,v in cnt.items() if v[0]<v[1]-1},flush=True)
pickle.dump(out,open('notes.pkl','wb')); print(len(out))
