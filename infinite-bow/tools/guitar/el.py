from phr import *
import phr,ibg
Eg=pickle.load(open('/home/claude/iowa/ework/e.pkl','rb')); El={g['note']:g for g in Eg if g['vl']==3}
def am(y,f,a,b,K=6):
    # AM of each harmonic at 1-12 Hz, slow bloom removed (dB rms), and overall
    s=y[int(a*SR):int(b*SR)]; r=[]
    F=np.abs(np.fft.rfft(s*np.hanning(len(s)),1<<19)); q=np.fft.rfftfreq(1<<19,1/SR); b_=(q>f*.98)&(q<f*1.02); f=q[b_][F[b_].argmax()]
    def d(e): t=np.arange(len(e)); return np.std(e-np.polyval(np.polyfit(t,e,3),t))
    for k in range(1,K+1):
        w=np.hanning(int(.06*SR)); z=fftconvolve(s*np.exp(-2j*np.pi*k*f*np.arange(len(s))/SR),w/w.sum(),'valid')[::480]; r.append(d(20*np.log10(abs(z)+1e-7)))
        if k==1: ph=np.unwrap(np.angle(z)); c=np.gradient(ph)*100/2/np.pi/f*1731; pc=np.std(c-np.convolve(np.pad(c,30,'edge'),np.ones(61)/61,'valid'))
    e=[20*np.log10(np.sqrt(np.mean(s[k:k+2880]**2))+1e-7) for k in range(0,len(s)-2880,480)]; return [d(np.array(e))]+r+[pc]
if __name__=='__main__':
    os.environ['IB']='./ibr12'
    for name,mk in(('guitar',lambda x:x),('1.1 wet',lambda x:go(x,1)[0]),('1.2 wet',lambda x:go(x,2)[0]),('1.2 mix',lambda x:.85*go(x,2)[0]+.15*x)):
        R=[]
        for n in sorted(El):
            if n>70: continue
            x=El[n]['x'].astype(float); x=x/np.abs(x).max()*.4
            if len(x)<3.6*SR: continue
            R.append(am(mk(x),hz(n),1.,3.5))
        print(name,len(R),'overall, H1-6 dB, pitch cents',np.median(R,0).round(2).tolist(),'worst overall %.2f'%np.max(np.array(R)[:,0]))
    w=t=0
    for s in(1,2):
        w=t=0
        for g in Eg:
            x=g['x'].astype(float); x=x/np.abs(x).max()*.4; y,fl=go(x,s); v=fl[(fl[:,0]>.15)&(fl[:,1]>0),1]; c=abs(1200*np.log2(v/hz(g['note']))); w+=(c>60).sum(); t+=len(c)
        print('sound',s,'wrong pitch %.1f%%'%(100*w/t))
    # bloom + brightness on electric
    C=lambda s,f:(lambda P,q:(P*q).sum()/P.sum()/f)(np.abs(np.fft.rfft(s*np.hanning(len(s))))**2*((np.fft.rfftfreq(len(s),1/SR)>50)),np.fft.rfftfreq(len(s),1/SR))
    for s in(0,1,2):
        L=[];B=[]
        for n in sorted(El):
            if n>70: continue
            x=El[n]['x'].astype(float); x=x/np.abs(x).max()*.4; y=x if s==0 else go(x,s)[0]; L.append([20*np.log10(np.sqrt(np.mean(y[int(t*SR):int((t+.1)*SR)]**2))+1e-9) for t in(.1,.3,.5,1,1.5,2,3,4)]); B.append([C(y[int(t*SR):int((t+.4)*SR)],hz(n)) for t in(.05,.5,1.2,2.5)])
        print(['guitar','1.1','1.2'][s],'level .1 .3 .5 1 1.5 2 3 4s',np.median(L,0).round(1).tolist(),'brightness .05 .5 1.2 2.5s',np.median(B,0).round(2).tolist())
