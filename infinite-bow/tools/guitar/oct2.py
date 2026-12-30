from ibg import *
for s in(1,2):
    w=t=0
    for g in G:
        x=g['x'].astype(float)[:4*SR]; x=x/np.abs(x).max()*.4; y,fl=go(x,s); v=fl[(fl[:,0]>.15)&(fl[:,1]>0),1]; c=np.abs(1200*np.log2(v/hz(g['note']))); w+=(c>60).sum(); t+=len(c)
    print('sound',s,'time on a wrong note %.1f%%'%(100*w/t))
# chords: held note is one of those played
import itertools
A={(g['note']):g for g in G}; ok={1:0,2:0};n=0
rng=np.random.default_rng(3); ks=sorted(k for k in A if k<70)
for a,b in [(x,x+d) for x in ks for d in(3,4,5,7,8,9,12) if x+d in ks][::3]:
    x=sum(A[k]['x'][:int(1.6*SR)].astype(float)/np.abs(A[k]['x']).max()*.25 for k in(a,b)); n+=1
    for s in(1,2):
        y,fl=go(x,s); v=np.median(fl[(fl[:,0]>.8)&(fl[:,0]<1.5),1]); ok[s]+=v>0 and min(abs(1200*np.log2(v/hz(k))) for k in(a,b))<60
print('two-note chords of real notes',n,ok)
