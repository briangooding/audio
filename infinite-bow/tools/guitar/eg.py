import soundfile as sf,numpy as np,glob,re,pickle
from scipy.signal import resample_poly
from gnotes_n import N
out=[]
for f in sorted(glob.glob('/home/claude/sfzinstruments/karoryfer.shinyguitar/Samples/electric/*.wav')):
    m=re.search(r'/([a-g]b?)(\d)_vl(\d)_rr1_2',f); x,sr=sf.read(f); x=x if x.ndim==1 else x.mean(1); x=resample_poly(x,160,147) if sr==44100 else x
    n=12*(int(m[2])+1)+N[m[1][0].upper()+m[1][1:]]; out.append(dict(string='el',vl=int(m[3]),note=n,x=x.astype('f4')))
pickle.dump(out,open('ework/e.pkl','wb')); print(sr,sorted({(o['note']) for o in out}),{v:round(float(np.median([np.abs(o['x']).max() for o in out if o['vl']==v])),3) for v in(1,2,3,4)},'sec',round(np.median([len(o['x']) for o in out])/48000,1))
