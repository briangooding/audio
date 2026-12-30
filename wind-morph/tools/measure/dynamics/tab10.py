import pickle,re,sys
O=pickle.load(open('/home/claude/dsp-build/m/fit10.pkl','rb')); p='/home/claude/audio/wind-morph/Source/Instruments.cpp'; s=open(p).read()
low={'Flute':60,'Oboe':58,'Clarinet':50,'Bassoon':34,'Alto Sax':49,'Trumpet':52,'French Horn':35,'Trombone':40}
TR=eval(open('/home/claude/dsp-build/m/trim10.txt').read()) if len(sys.argv)>1 else {}
LS={'Flute':1.1,'Oboe':.58,'Clarinet':1.2,'Bassoon':.52,'Alto Sax':1.25,'Trumpet':0.05,'French Horn':0.0,'Trombone':.75}; VB={'Flute':.58,'Alto Sax':-.36,'Trumpet':0.0}
L=[]
for i in low:
    P=O[i]; f=lambda v,n=2:f'{v:.{n}f}f'
    ev=lambda v:f(v) if v>.005 else '0.0f'
    pk=', '.join(f'{round(P[3+3*j])}, {f(P[4+3*j],1)}, {f(P[5+3*j])}' for j in range(3)); t=TR.get(i,[0]*8)
    L.append(f'        {{ "{i}", make ({round(P[2])}, 0.50f, {pk}, {round(P[12])}, {f(P[13])}), {low[i]}, {{ {", ".join(f(v,1) for v in t)} }}, 10, {ev(P[0])}, -200.0f, false, {ev(P[1])},\n          {round(P[14])}, {f(P[15])}, {f(P[16])}, {f(LS.get(i,1.0))}, {f(VB.get(i,.15))} }},')
A='        // <1.10>\n'; B='        // </1.10>\n'; new=A+'\n'.join(L)+'\n'+B
if A in s: s=s[:s.index(A)]+new+s[s.index(B)+len(B):]
else:
    s=s.replace('        // Sound 1.9: the same filters, trimmed',new+'        // Sound 1.9: the same filters, trimmed',1)
    s=s.replace('float evenHigh = 0.0f; };','float evenHigh = 0.0f;\n                   float darkHz = 0.0f, darkTrack = 0.0f, darkBreath = 0.0f, loudScale = 1.0f, vibBreath = 0.15f; };',1)
    s=s.replace('            r.evenHigh = e.evenHigh;\n','            r.evenHigh = e.evenHigh;\n            r.darkHz = e.darkHz; r.darkTrack = e.darkTrack; r.darkBreath = e.darkBreath;\n            r.loudScale = e.loudScale; r.vibBreath = e.vibBreath;\n',1)
open(p,'w').write(s)
