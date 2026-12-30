from phr import *; import wave,subprocess,os
O='/home/claude/new/demos12'; os.makedirs(O,exist_ok=True)
def out(name,x):
    r=[]
    for s in(1,2): y,_=go(x,s); r.append(.85*y+.15*x)
    nr=lambda v:v/np.sqrt(np.mean(v[np.abs(v)>1e-3]**2))*.13
    L=[nr(x),np.zeros(38400),nr(r[0]),np.zeros(38400),nr(r[1])]; z=np.concatenate(L); z=z/max(1,np.abs(z).max()/.95); t=np.cumsum([0]+[len(q)/SR for q in L])
    p=f'{O}/{name}.wav'; w=wave.open(p,'wb'); w.setparams((1,2,SR,0,'NONE','')); w.writeframes((z*32767).astype('<i2').tobytes()); w.close(); subprocess.run(['ffmpeg','-v','error','-y','-i',p,'-b:a','256k',p[:-3]+'mp3']); print(name,'guitar 0, 1.1 at %.0f, 1.2 at %.0f, end %.0f'%(t[2],t[4],t[5]))
out('infinite-bow-held-notes-1.1-vs-1.2',phrase([45,52,60,64],2.6))
out('infinite-bow-melody-1.1-vs-1.2',phrase([57,60,64,62,60,59,57],1.0))
out('infinite-bow-chords-1.1-vs-1.2',sum(np.pad(phrase(a,2.2),(0,0)) for a in([48,53,55,48],[52,60,62,55]))*.6)
out('infinite-bow-soft-to-loud-1.1-vs-1.2',phrase([62,64,65,67,65],1.1,[.12,.3,.6,1,.2]))
