from wm import *
from c1 import rn
import sys
for i,ns in (('French Horn',[36,38,41,50,60,70]),('Trombone',[40,42,50,60,70]),('Trumpet',[54,64,74]),('Flute',[62,74,86]),('Oboe',[60,72,84]),('Clarinet',[52,66,80]),('Bassoon',[36,48,60]),('Alto Sax',[50,62,74])):
    for s in(9,10):
        r=[]
        for v in(.3,.8,1.):
            for x in rn('./w8',i,ns,s,v):
                e=np.array([np.sqrt(np.mean(x[k:k+1440]**2)) for k in range(0,67200,240)]); L=np.sqrt(np.mean(x[57600:91200]**2)); r.append((int(np.argmax(e>.7*L)*5),round(20*np.log10(e.max()/L),1)))
        print(i,s,'ms to -3dB / overshoot dB, v .3|.8|1:',' '.join(f'{a}/{b}' for a,b in r))
