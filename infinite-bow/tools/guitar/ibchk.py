from phr import *; import time
for st in(.13,.2,.3):
    ns=[57,60,62,64,67,69,67,64,62,60]; x=phrase(ns,st)
    for s in(1,2):
        y,fl=go(x,s); hit=0
        for i,m in enumerate(ns):
            q=fl[(fl[:,0]>i*st+.05)&(fl[:,0]<(i+1)*st+.09),1]; hit+=bool((abs(1200*np.log2(np.maximum(q,1)/hz(m)))<40).any())
        print('run',st,'sound',s,'notes reached',hit,'of 10')
W={1:[],2:[]};P={1:[],2:[]};SP={1:[],2:[]};C={1:[],2:[]};ED={1:[],2:[]}
for n in sorted(A):
    if n>66: continue
    x=A[n]['x'][:int(3*SR)].astype(float); x=x/np.abs(x).max()*.4; r=harm(x,hz(n),.15,.6)
    for s in(1,2):
        y,fl=go(x,s); f=np.median(fl[(fl[:,0]>.6)&(fl[:,0]<2),1])
        if f<=0 or abs(1200*np.log2(f/hz(n)))>60 or np.sqrt(np.mean(y[int(2*SR):int(2.3*SR)]**2))<.01: continue
        W[s].append([wob(y,f,.9,2.2,k) for k in(1,2,3,4,5)]); h=harm(y,f,1.2,2.2); SP[s].append(h-h.max()); h=harm(y,f,.5,.9); ED[s].append(np.abs((h-h.max())-(r-r.max()))[r>r.max()-40].mean())
        P[s].append(np.abs(y).max()/.4); d=np.abs(np.diff(y,2)); C[s].append(d[SR:2*SR].max()/np.sqrt(np.mean(d[SR:2*SR]**2)))
for s in(1,2): print('sound',s,len(W[s]),'wobble dB H1-5',np.median(W[s],0).round(2),'spread between notes',np.std(SP[s],0).round(0),'tone diff from guitar %.1f'%np.mean(ED[s]),'peak/in %.2f max %.2f'%(np.median(P[s]),np.max(P[s])),'click ratio max %.1f'%np.max(C[s]))
x=np.tile(phrase([57,60,64],1.),6)
for s in(1,2): t=time.time(); go(x,s); print('sound',s,'cpu %.1f%% of real time'%(100*(time.time()-t)/(len(x)/SR)))
