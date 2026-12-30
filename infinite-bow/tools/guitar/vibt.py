from att import *
# vibrato & bend passes; pitch swing at attack over all electric notes
def bend(x,c): # c cents curve per sample
    p=np.cumsum(2**(c/1200)); p-=p[0]; return np.interp(p,np.arange(len(x)),x)
x=El[60]['x'].astype(float); x=x/np.abs(x).max()*.4; t=np.arange(int(3*SR))/SR
for nm,c in(('vibrato +-30c 5Hz',30*np.sin(2*np.pi*5*t)*(t>1)),('vibrato +-12c',12*np.sin(2*np.pi*5*t)*(t>1)),('bend up 2 semis',200*np.clip((t-1)/.3,0,1))):
    q=bend(x,c); y=go(q,2)[0]
    for l,v in(('guitar',q),('1.2',y)):
        L,p=tr(v,hz(60),1,1.2,2.8,.05); g=np.gradient(p)[5:-5]*100/2/np.pi/hz(60)*1731; print(nm,l,'range cents',round(np.percentile(g,3)),round(np.percentile(g,97)))
R=[];D=[]
for g in Eg:
    n=g['note']; 
    if n>76: continue
    x=g['x'].astype(float)[:2*SR]; x=x/np.abs(x).max()*.4; y=go(x,2)[0]; P=lambda v:np.gradient(tr(v,hz(n),1,.0,1.6,.05)[1])[8:-8]*100/2/np.pi/hz(n)*1731
    a,b=P(x),P(y); R.append(np.abs(b-b[-20:].mean())[4:100].max()); D.append(abs(b[-40:].mean()-a[-40:].mean()))
print('attack pitch swing, cents: median %.1f worst %.1f; settled away from the guitar: median %.1f worst %.1f'%(np.median(R),max(R),np.median(D),max(D)))
S_=[(round(a,1),g['note'],g['vl']) for a,g in zip(R,[g for g in Eg if g['note']<=76])]; print('worst',sorted(S_)[-8:])
