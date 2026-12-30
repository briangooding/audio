from phr import *
def st(exe,s):
    os.environ['IB']=exe; W=[];P=[];L=[];B=[]
    for n in sorted(A):
        if n>64: continue
        x=A[n]['x'][:int(4*SR)].astype(float); x=x/np.abs(x).max()*.4; y,fl=go(x,s,sens=-70); f=np.median(fl[(fl[:,0]>.6)&(fl[:,0]<3),1])
        if f<=0 or abs(1200*np.log2(f/hz(n)))>60: continue
        z=fftconvolve(y*np.exp(-2j*np.pi*f*np.arange(len(y))/SR),np.hanning(2400)/1200,'same')[::480]; ph=np.unwrap(np.angle(z))[80:340]; c=np.gradient(ph)*100/2/np.pi/f*1731; P.append(np.std(c-np.convolve(c,np.ones(60)/60,'same')))
        e=np.array([20*np.log10(np.sqrt(np.mean(y[k:k+2400]**2))+1e-9) for k in range(0,int(3.9*SR),2400)]); L.append(e[[4,8,12,20,30,40,50,60,70]]-e[8])
        t=np.arange(40); q=e[34:74]; W.append(np.std(q-np.polyval(np.polyfit(t,q,2),t)))
        cen=lambda a,b:(lambda s:(np.abs(np.fft.rfft(s))**2*np.fft.rfftfreq(len(s),1/SR)/f).sum()/(np.abs(np.fft.rfft(s))**2).sum())(y[int(a*SR):int(b*SR)]); B.append([cen(.3,.6),cen(1,1.5),cen(2,3)])
    print(exe,s,len(W),'loudness wobble dB %.2f'%np.median(W),'pitch wobble cents %.2f'%np.median(P),'level at .2 .4 .6 1 1.5 2 2.5 3 3.5s',np.median(L,0).round(1).tolist(),'brightness early/1s/2.5s',np.median(B,0).round(2).tolist())
if __name__=='__main__': st('./ibr12a',1); st('./ibr12a',2); st('./ibr12',2)
