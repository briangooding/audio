from ibg import *
bad=[];n=0
for g in G:
    x=g['x'].astype(float); x=x/np.abs(x).max()*.4; f=hz(g['note'])
    if len(x)<1.5*SR: continue
    n+=1; y,fl=go(x[:int(1.5*SR)],2); v=fl[(fl[:,0]>.25)&(fl[:,0]<1.4)&(fl[:,1]>0),1]; c=1200*np.log2(np.median(v)/f) if len(v) else 9999
    if abs(c)>60: r=harm(x,f,.15,.6,6); s=harm(x,f*.5,.15,.6,6); bad.append((g['string'],g['note'],round(c),(r-r.max()).round().astype(int).tolist()))
print(n,'notes, wrong',len(bad)); [print(b) for b in bad]
