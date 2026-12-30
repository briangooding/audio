import re,subprocess,os,urllib.parse,sys
B="https://theremin.music.uiowa.edu/"
P={'Flute':'MISflute','Oboe':'MISoboe','Clarinet':'MISBbclarinet','Bassoon':'MISbassoon','Alto_Sax':'MISaltosaxophone','Trumpet':'MISBbtrumpet','French_Horn':'MISFrenchhorn','Trombone':'MIStenortrombone'}
alts={'Alto_Sax':['MISEbaltosaxophone','MISEbAltoSaxophone','MISaltosax','MISEbaltosax'],'French_Horn':['MISFrenchHorn','MIShorn','MISfrenchhorn'],'Trombone':['MISTenorTrombone','MIStrombone','MIStenorTrombone']}
g=lambda u:subprocess.run(['curl','-s','-m','40',u],capture_output=True).stdout.decode('latin1')
tot=0
for i,p in P.items():
    L=[]
    for q in [p]+alts.get(i,[]):
        L=[l for l in re.findall(r'href="([^"]+\.aiff?)"',g(B+q+'.html'),re.I) if 'ambient' not in l]
        if L: break
    os.makedirs(i,exist_ok=True); n=0
    for l in dict.fromkeys(L):
        f=os.path.join(i,urllib.parse.unquote(l).split('/')[-1])
        if not re.search(r'\.(pp|mf|ff)\.',f): continue
        if not os.path.exists(f): subprocess.run(['curl','-s','-f','-m','200','-o',f,urllib.parse.urljoin(B,urllib.parse.quote(urllib.parse.unquote(l)))])
        if os.path.exists(f): n+=os.path.getsize(f)
    tot+=n; print(i,q,len(L),'links',len(os.listdir(i)),'files',round(n/1e6),'MB',flush=True)
print(round(tot/1e6),'MB')
