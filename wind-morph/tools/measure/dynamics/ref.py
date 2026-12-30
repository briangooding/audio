import pickle,numpy as np,sys
sys.path.insert(0,'/home/claude/dsp-audio/wind-morph/tools/measure')
hz=lambda n:440*2**((n-69)/12); db=lambda v:20*np.log10(np.maximum(v,1e-9))
def harm(x,sr,n,c=0,K=24):
    # steady part: middle, up to .7 s; harmonic amplitudes to 10k, noise
    f=hz(n+c/100); L=len(x); a=int(L*.25); s=x[a:a+int(min(L*.5,.7*sr))]; w=np.blackman(len(s)); S=np.abs(np.fft.rfft(s*w,1<<17))/w.sum()*2; F=np.fft.rfftfreq(1<<17,1/sr)
    b=(F>f*.97)&(F<f*1.03); f=F[b][np.argmax(S[b])]; H=[]
    for k in range(1,K+1):
        if k*f>min(10000,.45*sr): break
        m=(F>k*f*.985)&(F<k*f*1.015); H.append(S[m].max())
    return np.array(H),np.sqrt(np.mean(s**2)),f
if __name__=='__main__':
    N=pickle.load(open('/home/claude/iowa/notes.pkl','rb')); T={}
    for q in N:
        H,r,f=harm(q['x'],q['sr'],q['note'],q['cents']); cent=(H**2*np.arange(1,len(H)+1)).sum()/(H**2).sum()
        o=T.setdefault((q['inst'],q['dyn'],q['vib'],q['note']),[]); o.append((db(r),cent,db(H/np.sqrt((H**2).sum())),q['cents']))
    T={k:v[0] for k,v in T.items()}; pickle.dump(T,open('/home/claude/iowa/ref.pkl','wb'))
    for i in sorted({k[0] for k in T}):
        for vib in(False,True):
            ns=[sorted(k[3] for k in T if k[:3]==(i,d,vib)) for d in('pp','mf','ff')]
            if not ns[0]: continue
            both=sorted(set(ns[0])&set(ns[2])); mid=sorted(set(ns[1])&set(both)); g=lambda d,n,j:T[(i,d,vib,n)][j]
            d1=np.array([g('ff',n,0)-g('pp',n,0) for n in both]); d2=np.array([g('mf',n,0)-g('pp',n,0) for n in mid]); 
            print(f"{i:12s} vib={vib!s:5} notes {[len(z) for z in ns]} {both[0]}-{both[-1]} | ff-pp {np.median(d1):.1f} dB ({np.percentile(d1,10):.0f}..{np.percentile(d1,90):.0f}), mf-pp {np.median(d2):.1f} | centroid pp/mf/ff "+'/'.join(f"{np.median([g(d,n,1) for n in mid]):.2f}" for d in('pp','mf','ff')))
