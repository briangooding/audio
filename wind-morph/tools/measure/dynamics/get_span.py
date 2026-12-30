import re,subprocess,urllib.parse,os,sys
from concurrent.futures import ThreadPoolExecutor
B="https://theremin.music.uiowa.edu/"
P={'Flute':['MISflute'],'Oboe':['MISoboe'],'Clarinet':['MISBbclarinet'],'Bassoon':['MISbassoon'],'Alto Sax':['MISaltosaxophone','MISEbaltosaxophone','MISEbAltoSaxophone','MISaltosax'],'Trumpet':['MISBbtrumpet'],'French Horn':['MISFrenchhorn'],'Trombone':['MIStenortrombone','MISTenorTrombone','MIStrombone']}
J=[]
for i,Q in P.items():
    for q in Q:
        h=subprocess.run(['curl','-s','-m','40',B+q+'.html'],capture_output=True).stdout.decode('latin1')
        L=[l for l in dict.fromkeys(re.findall(r'href="([^"]+\.aiff?)"',h,re.I)) if re.search(r'\.(pp|ff)\.',l)]
        if L: break
    if i=='Flute' or i=='Alto Sax' or i=='Trumpet': L=[l for l in L if 'novib' in l.lower()] or L
    print(i,len(L)); J+=[(i,l) for l in L]
def g(a):
    i,l=a; l=urllib.parse.unquote(l); f='raw/'+i.replace(' ','_')+'__'+l.split('/')[-1]
    if not os.path.exists(f): subprocess.run(['curl','-s','-f','-m','100','-o',f,urllib.parse.urljoin(B,urllib.parse.quote(l))])
with ThreadPoolExecutor(3) as e: list(e.map(g,J))
