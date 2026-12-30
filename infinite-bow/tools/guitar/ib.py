import numpy as np,subprocess
def pl(sr,f,dur,amp=.5,noise=0,dec=1.1,maxf=.45,rng=np.random.default_rng(1)):
    t=np.arange(int(sr*dur))/sr; v=sum(np.sin(2*np.pi*k*f*t+.3*k)/k*np.exp(-t*(dec+.35*k)) for k in range(1,15) if k*f<min(sr,48000)*maxf)
    v=v+noise*(rng.uniform(-1,1,len(t)))*np.exp(-300*t); fade=np.clip((dur-t)/.01,0,1); return v*.6*amp*fade
def run(x,sr,place=.65,inten=.6,swell=300,harm=0,glide=30,sens=-50,rel=600,ny=0):
    np.asarray(x,'<f4').tofile('/tmp/i.f32'); subprocess.run([__import__('os').environ.get('IB','./ibr')]+[str(q) for q in(sr,'/tmp/i.f32','/tmp/io.f32',place,inten,swell,harm,glide,sens,rel,ny,'/tmp/fl.txt')],check=True)
    return np.fromfile('/tmp/io.f32','<f4').astype(float),np.loadtxt('/tmp/fl.txt')
db=lambda r:20*np.log10(max(r,1e-12))
def inharm(y,sr,f,t0,t1):
    s=y[int(t0*sr):int(t1*sr)]; N=1<<20; w=np.blackman(len(s)); S=np.abs(np.fft.rfft(s*w,N))**2; fr=np.fft.rfftfreq(N,1/sr)
    b=(fr>f*.97)&(fr<f*1.03); f0=fr[b][np.argmax(S[b])]; k=np.round(fr/f0); d=np.abs(fr-k*f0); on=(d<np.maximum(12,.0025*fr))&(k>=1); a=(fr>.5*f0)&(fr<20000)
    j=S*(a&~on); return 10*np.log10(j.sum()/S[a&on].sum()), 10*np.log10(j.max()/S.max()), fr[np.argmax(j)], f0
