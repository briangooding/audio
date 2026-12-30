from ibg import *
A={}
for g in G: A.setdefault(g['note'],g)
def phrase(ns,step,amp=None,ov=.08):
    n=int((len(ns)*step+1.2)*SR); y=np.zeros(n)
    for i,m in enumerate(ns):
        a=int(i*step*SR); d=int((step+ov if i<len(ns)-1 else step+1.1)*SR); q=A[m]['x'][:d].astype(float); q=q/np.abs(A[m]['x']).max()*.4*(amp[i] if amp else 1); w=np.ones(len(q)); k=int(ov*SR); w[-k:]=np.linspace(1,0,k); y[a:a+len(q)]+=(q*w)[:n-a]
    return y
if __name__=='__main__':
    for name,ns,st in(('slow',[57,60,64,62,60,57],.7),('run',[57,60,62,64,67,69,67,64,62,60],.13),('repeat',[62]*8,.2),('octaves',[50,62,50,62,64],.5)):
        x=phrase(ns,st)
        for s in(1,2):
            y,fl=go(x,s); hit=0
            for i,m in enumerate(ns):
                q=fl[(fl[:,0]>(i+.6)*st)&(fl[:,0]<(i+1)*st),1]; hit+=len(q)>0 and abs(1200*np.log2(max(np.median(q),1)/hz(m)))<60
            print(name,'sound',s,'right notes',hit,'of',len(ns))
