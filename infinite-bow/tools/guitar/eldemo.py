from el import *; import wave,subprocess
os.environ['IB']='./ibr12'; O='/home/claude/new/demos12/electric'; os.makedirs(O,exist_ok=True)
from scipy.signal import resample
V={(g['note'],g['vl']):g['x'].astype(float) for g in Eg}
def note(n,vl):
    b=min((m for m,v in V if v==vl),key=lambda m:abs(m-n)); x=V[(b,vl)]; return x if b==n else resample(x,int(len(x)*2**(-(n-b)/12)))
def ph(ns,step,vl=3,ov=.03,tail=1.6):
    vl=vl if hasattr(vl,'__len__') else [vl]*len(ns); st=np.concatenate([[0],np.cumsum(step if hasattr(step,'__len__') else [step]*len(ns))]); y=np.zeros(int((st[-1]+tail)*SR))
    for i,(m,v) in enumerate(zip(ns,vl)):
        a=int(st[i]*SR); d=int((st[i+1]-st[i]+(ov if i<len(ns)-1 else tail))*SR); q=note(m,v)[:d].copy(); k=int(ov*SR); q[-k:]*=np.linspace(1,0,k); q=q[:len(y)-a]; y[a:a+len(q)]+=q*.55
    return y
def out(name,x,mix=.85):
    r=[x]+[mix*go(x,s)[0]+(1-mix)*x for s in(1,2)]; nr=lambda v:v/np.sqrt(np.mean(v[np.abs(v)>1e-3]**2))*.12
    L=[]; 
    for v in r: L+=[nr(v),np.zeros(38400)]
    z=np.concatenate(L[:-1]); z=z/max(1,np.abs(z).max()/.95); t=np.cumsum([0]+[len(q)/SR for q in L]); p=f'{O}/{name}.wav'
    w=wave.open(p,'wb'); w.setparams((1,2,SR,0,'NONE','')); w.writeframes((z*32767).astype('<i2').tobytes()); w.close(); subprocess.run(['ffmpeg','-v','error','-y','-i',p,'-b:a','256k',p[:-3]+'mp3']); print(name,'1.1 at %.0f, 1.2 at %.0f, end %.0f'%(t[2],t[4],t[5]))
out('electric-held-notes-1.1-vs-1.2',ph([45,57,64],4.0))
out('electric-melody-1.1-vs-1.2',ph([57,60,64,67,66,64,60,57],[1.2,.6,1.2,1.8,.6,.6,1.2,2.]))
out('electric-soft-to-loud-1.1-vs-1.2',ph([57,60,64,69],2.2,[1,2,3,4]))
out('electric-chords-1.1-vs-1.2',.6*sum(ph(a,3.) for a in([45,48,43],[52,55,50],[57,60,55])))
