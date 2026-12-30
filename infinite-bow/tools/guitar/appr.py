import numpy as np
exec(open('/home/claude/dsp-build/m/eldemo2.py').read().split("out('electric-held")[0])
D={'held':ph([45,57,64],4.0),'melody':ph([57,60,64,67,66,64,60,57],[1.2,.6,1.2,1.8,.6,.6,1.2,2.]),'soft':ph([57,60,64,69],2.2,[1,2,3,4]),'chords':.6*sum(ph(a,3.) for a in([45,48,43],[52,55,50],[57,60,55]))}
for n,x in D.items():
    o=[]
    for e in('./ibr12','./ibr13'): os.environ['IB']=e; o.append(go(x,2)[0])
    a=[np.array([20*np.log10(np.sqrt(np.mean(y[k:k+4800]**2))+1e-6) for k in range(0,len(y)-4800,4800)]) for y in o]; print(n,'same as approved:',np.array_equal(*o),'largest level change %.2f dB'%np.abs(a[0]-a[1]).max())
