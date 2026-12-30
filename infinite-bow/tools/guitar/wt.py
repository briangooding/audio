from el import *; from att import tr
import sys
os.environ['IB']='./ibr12'
def bend(x,c): p=np.cumsum(2**(c/1200)); p-=p[0]; return np.interp(p,np.arange(len(x)),x)
t=np.arange(int(3*SR))/SR; o=[]
for n in(45,60,69):
    x=El[n]['x'].astype(float); x=x/np.abs(x).max()*.4
    for A_ in(12,30):
        q=bend(x,A_*np.sin(2*np.pi*5*t)*(t>1)); r=[]
        for v in(q,go(q,2)[0]):
            L,p=tr(v,hz(n),1,1.2,2.6,.05); g=np.gradient(p)[5:-5]*100/2/np.pi/hz(n)*1731; r.append(np.percentile(g,97)-np.percentile(g,3))
        o.append('%d: %.0f->%.0f'%(n,*r))
R=[];W=[]
for g in Eg:
    n=g['note']; f=hz(n)
    if n>76: continue
    x=g['x'].astype(float)[:3*SR]; x=x/np.abs(x).max()*.4; y=go(x,2)[0]; F=[]
    for k in(1,2,3):
        w=np.hanning(2400); z=fftconvolve(y*np.exp(-2j*np.pi*k*f*np.arange(len(y))/SR),w/w.sum(),'same')[::480]; F.append((np.mean(abs(z[30:90])),np.gradient(np.unwrap(np.angle(z)))*100/2/np.pi/f/k*1731))
    p=max(F,key=lambda q:q[0])[1]; a=p[22:90]; R.append(a.max()-a.min()); W.append(np.std(p[120:280]))
print(sys.argv[1:],'vibrato',o,'attack swing med %.1f 90%% %.1f'%(np.median(R),np.percentile(R,90)),'held wobble c med %.2f 90%% %.2f'%(np.median(W),np.percentile(W,90)),flush=True)
