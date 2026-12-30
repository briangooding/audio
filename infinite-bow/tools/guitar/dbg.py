exec(open('/home/claude/dsp-build/m/eldemo.py').read().split("out('electric-held")[0])
import subprocess
def d(x): x.astype('<f4').tofile('/tmp/i.f32'); return subprocess.run(['./ibdbg','48000','/tmp/i.f32','/tmp/o.f32','.65','.6','300','0','30','-50','600','0'],env={**os.environ,'SND':'2'},capture_output=True,text=True).stderr.split('\n')
for nm,S_ in(('electric',Eg),('acoustic',G)):
    p=n=0
    for g in S_:
        x=g['x'].astype(float)[:4*SR]; q=[float(r.split()[1]) for r in d(x/np.abs(x).max()*.4) if r[:4] in('pick','clic')]; k=sum(t>.3 for t in q); p+=k; n+=k>0
    print(nm,len(S_),'notes; false picks after .3 s:',p,'on',n,'notes')
r=d(ph([57,60,64,69],2.2,[1,2,3,4])); print('\n'.join(q for q in r if q[:4] in('pick','clic') or q[:5] in('T 0.4','T 1.8','T 2.4','T 2.6','T 4.0','T 4.8','T 6.2','T 7.0','T 8.4')))
