exec(open('/home/claude/dsp-build/m/dbg.py').read().split("for nm,S_")[0])
import sys
rng=np.random.default_rng(5); ac=__import__('phr')
def ev(x): return [float(r.split()[1]) for r in d(x) if r[:4] in('pick','clic')]
f={}
for nm,S_ in(('el',Eg),('ac',G)): f[nm]=sum(sum(t>.3 for t in ev((lambda x:x/np.abs(x).max()*.4)(g['x'].astype(float)[:4*SR]))) for g in S_)
m=n=0; ma=na=0
for i in range(25):
    k=8; ns=[int(q) for q in rng.integers(45,76,k)]; st=rng.uniform(.3,1.4,k); x=ph(ns,st,[int(q) for q in rng.integers(2,5,k)]); e=ev(x)
    for t in np.cumsum(st)[:-1]: n+=1; m+=not any(-.005<q-t<.04 for q in e)
    ks=sorted(A); y=ac.phrase([int(q) for q in rng.choice(ks,k)],.6); e=ev(y)
    for t in np.arange(1,k)*.6: na+=1; ma+=not any(-.03<q-t<.12 for q in e)
print(sys.argv[1:],'false',f,'missed electric %d/%d acoustic %d/%d'%(m,n,ma,na),flush=True)
