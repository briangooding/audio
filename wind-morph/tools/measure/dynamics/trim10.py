import subprocess,numpy as np
from c1 import rn
top={'Flute':(60,96),'Oboe':(58,91),'Clarinet':(50,94),'Bassoon':(34,75),'Alto Sax':(49,80),'Trumpet':(52,86),'French Horn':(35,77),'Trombone':(40,72)}
T={k:np.array(v) for k,v in eval(open('trim10.txt').read()).items()}; L=lambda x:20*np.log10(np.sqrt((x[:,48000:96000]**2).mean(1)))
ref={i:L(rn('./w8',i,list(range(a,b+1)),9)) for i,(a,b) in top.items()}
for it in range(5):
    open('trim10.txt','w').write(repr({k:v.tolist() for k,v in T.items()})); subprocess.run('python3 tab10.py 1 && sh bld.sh',shell=True,check=True)
    for i,(a,b) in top.items():
        ns=np.arange(a,b+1); d=L(rn('./w8',i,ns.tolist(),10))-ref[i]
        if it==4: print(i,'left over dB: max',np.abs(d).max().round(1),'rms',np.sqrt((d**2).mean()).round(2)); continue
        A=np.maximum(0,1-np.abs((ns[:,None]-a)/6-np.arange(8)[None])); 
        if True: A[ns>a+42,7]=1
        use=A.sum(0)>.3; x=np.linalg.lstsq(np.vstack([A[:,use],.15*np.eye(use.sum())]),np.r_[d,np.zeros(use.sum())],rcond=None)[0]; f=np.zeros(8); f[use]=x; f[~use]=x[-1]; T[i]-=f
print({k:v.round(1).tolist() for k,v in T.items()})
