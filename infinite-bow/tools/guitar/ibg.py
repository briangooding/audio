import os,pickle,numpy as np,sys
os.environ['IB']='./ibr12'
from ib import run
from scipy.signal import fftconvolve
SR=48000; hz=lambda n:440*2**((n-69)/12); G=pickle.load(open('/home/claude/iowa/gwork/g.pkl','rb'))
def go(x,s,**k): os.environ['SND']=str(s); return run(np.asarray(x,float),SR,**k)
def harm(y,f,a,b,K=10):
    s=y[int(a*SR):int(b*SR)]; S=np.abs(np.fft.rfft(s*np.hanning(len(s)),1<<19)); F=np.fft.rfftfreq(1<<19,1/SR); return np.array([20*np.log10(S[(F>k*f*.98)&(F<k*f*1.025)].max()+1e-9) for k in range(1,K+1)])
def wob(y,f,a,b,k):
    s=y[int(a*SR):int(b*SR)]; w=np.hanning(int(.05*SR)); z=fftconvolve(s*np.exp(-2j*np.pi*k*f*np.arange(len(s))/SR),w/w.sum(),'valid')[::480]; return np.std(20*np.log10(abs(z)+1e-9))
if __name__=='__main__':
    q=[g for g in G if len(g['x'])>4.5*SR][::6]; E={1:[],2:[]}; Q={1:[],2:[]};W={1:[],2:[]}
    for g in q:
        x=g['x'].astype(float); x=x/np.abs(x).max()*.4; f=hz(g['note']); r=harm(x,f,.15,.6); 
        for s in(1,2):
            y,fl=go(x,s); c=1200*np.log2(np.median(fl[(fl[:,0]>1)&(fl[:,0]<2)&(fl[:,1]>0),1])/f) if (fl[:,1]>0).any() else 9999; h=harm(y,f,.8,1.4); h2=harm(y,f,2.6,3.8)
            e=np.abs((h-h.max())-(r-r.max()))[r>r.max()-45].mean(); W[s].append([wob(y,f,1.5,3.8,k) for k in(1,2,3,5)] if np.sqrt(np.mean(y[int(3.6*SR):int(3.8*SR)]**2))>.03 else [np.nan]*4); Q[s].append(h2-h2[0]); E[s].append(e)
            print(g['string'],g['note'],'snd',s,'cents %.0f'%c,'tone diff early %.1f'%e,'late',(h2-h2.max()).round().astype(int).tolist()[:8],'peak %.2f'%np.abs(y).max(),'rms %.3f'%np.sqrt(np.mean(y[SR:2*SR]**2)))
    for s in(1,2): print(s,'diff',np.mean(E[s]).round(1),'spread',np.std(Q[s],0).round(1),'wob',np.nanmedian(W[s],0).round(2))
