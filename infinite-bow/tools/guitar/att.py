exec(open('/home/claude/dsp-build/m/eldemo.py').read().split("out('electric-held")[0])
def tr(y,f,k,a,b,bw=.03):
    s=y[int(a*SR):int(b*SR)]; w=np.hanning(int(bw*SR)); z=fftconvolve(s*np.exp(-2j*np.pi*k*f*np.arange(len(s))/SR),w/w.sum(),'same')[::480]; return 20*np.log10(abs(z)+1e-6),np.unwrap(np.angle(z))
def rough(v): # up-down movement beyond the net rise/fall, dB
    d=np.diff(v); return np.sum(np.abs(d))-abs(v[-1]-v[0])
if __name__=='__main__':
    x=ph([45,57,64],4.0); st=[0,4,8]; y=go(x,2)[0]
    for i,n in enumerate((45,57,64)):
        r0,_=tr(x,hz(n),1,st[i],st[i]+.9); f=hz(n)
        for nm,v in(('guitar',x),('1.2',y)):
            e=[20*np.log10(np.sqrt(np.mean(v[int((st[i]+t)*SR):int((st[i]+t+.03)*SR)]**2))+1e-6) for t in np.arange(0,.9,.03)]
            L=[tr(v,f,k,st[i],st[i]+.9) for k in(1,2,3,4)]; print(n,nm,'level/30ms',np.round(e).astype(int).tolist()); print('     H1',np.round(L[0][0][4:86:5]).astype(int).tolist(),'H2',np.round(L[1][0][4:86:5]).astype(int).tolist(),'H3',np.round(L[2][0][4:86:5]).astype(int).tolist()); print('     pitch cents H1',np.round(np.gradient(L[0][1])[8:86:6]*100/2/np.pi/f*1731).astype(int).tolist())
