import pickle,numpy as np
from scipy.signal import butter,sosfiltfilt
from ref import hz
N=pickle.load(open('/home/claude/iowa/notes.pkl','rb'))
def vb(x,sr,n):
    # H1 (or strongest of H1-3) demod: pitch and level, plus level of the high band, at 3-8.5 Hz
    f=hz(n); L=len(x); s=x[int(.25*L):int(.8*L)]
    if len(s)<.9*sr: return None
    t=np.arange(len(s))/sr; D=[]
    for k in(1,2,3,4,5,6):
        if k*f>.4*sr: break
        z=s*np.exp(-2j*np.pi*k*f*t); so=butter(3,min(25,.3*f),fs=sr,output='sos'); z=sosfiltfilt(so,z.real)+1j*sosfiltfilt(so,z.imag); D.append(z[::int(sr/200)])
    a=np.array([np.mean(abs(z)) for z in D]); b=int(np.argmax(a)); z=D[b]; ph=np.unwrap(np.angle(z)); cents=1200/np.log(2)*np.gradient(ph)*200/2/np.pi/((b+1)*f)
    tot=20*np.log10(np.sqrt(sum(abs(q)**2 for q in D))+1e-9); h1=20*np.log10(abs(D[0])+1e-9); up=20*np.log10(np.sqrt(sum(abs(q)**2 for q in D[2:]))+1e-9) if len(D)>2 else h1
    def comp(v):
        v=v[20:-20]; m=len(v); q=np.arange(m); v=v-np.polyval(np.polyfit(q,v,2),q); S=np.fft.rfft(v*np.hanning(m),8192)/m*4; F=np.fft.rfftfreq(8192,1/200); return S,F
    if len(cents)<120: return None
    C,F=comp(cents); A,_=comp(tot); U,_=comp(up); H,_=comp(h1); w=(F>3.5)&(F<8); j=np.where(w)[0][np.argmax((np.abs(C[w])/10)+np.abs(A[w]))]
    return F[j],2*abs(C[j]),2*abs(A[j]),2*abs(H[j]),2*abs(U[j]),np.degrees(np.angle(A[j]/C[j]))
if __name__=='__main__':
    print('inst dyn: rate Hz | pitch p-p cents | level p-p dB | H1 | upper harmonics | phase level-pitch')
    for i in('Flute','Alto Sax','Trumpet','Oboe','Bassoon'):
        for v in(True,False):
            for d in('pp','mf','ff'):
                R=[r for q in N if q['inst']==i and q['dyn']==d and q['vib']==v for r in[vb(q['x'].astype(float),q['sr'],q['note'])] if r]
                if len(R)>4: 
                    M=np.array(R); ph=np.degrees(np.angle(np.mean(np.exp(1j*np.radians(M[:,5]))))); print(f"{i:9s} vib={v!s:5} {d} n={len(R):2d}",' '.join('%.1f'%x for x in np.median(M[:,:5],0)),'phase %.0f R%.2f'%(ph,abs(np.mean(np.exp(1j*np.radians(M[:,5]))))),'| 25-75% cents',np.percentile(M[:,1],[25,75]).round(),'dB',np.percentile(M[:,2],[25,75]).round(1))
