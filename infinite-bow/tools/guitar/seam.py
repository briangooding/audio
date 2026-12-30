exec(open('/home/claude/dsp-build/m/eldemo.py').read().split("out('electric-held")[0])
if __name__=='__main__':
    ns=[57,60,64,67,66,64,60,57]; d=[1.2,.6,1.2,1.8,.6,.6,1.2,2.]; st=np.r_[0,np.cumsum(d)]; x=ph(ns,d)
    P=lambda v,t,n,w=.05:(lambda s:20*np.log10(abs((s*np.hanning(len(s))*np.exp(-2j*np.pi*hz(n)*np.arange(len(s))/SR)).sum())/len(s)*4+1e-6))(v[int(t*SR):int((t+w)*SR)])
    for s in(1,2):
        y,fl=go(x,s); print('sound',s,'old note minus new note, dB, 20-70 ms after each pick',[round(P(y,st[i]+.02,ns[i-1])-P(y,st[i]+.02,ns[i])) for i in range(1,8)],'guitar',[round(P(x,st[i]+.02,ns[i-1])-P(x,st[i]+.02,ns[i])) for i in range(1,8)])
        print('   level every 50 ms round 2nd..4th note',[int(round(20*np.log10(np.sqrt(np.mean(y[int(t*SR):int((t+.05)*SR)]**2))+1e-5))) for t in np.arange(1.0,4.2,.05)])
    x=ph([57,60,64,69],2.2,[1,2,3,4]); y,fl=go(x,2)
    for t in(.0,2.2,4.4,6.6): print('pick',round(np.abs(x[int(t*SR):int((t+.1)*SR)]).max(),2),'held',round(np.sqrt(np.mean(y[int((t+1.7)*SR):int((t+2.1)*SR)]**2)),3))
