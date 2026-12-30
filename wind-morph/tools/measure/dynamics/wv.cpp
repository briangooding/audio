// wmr sound sr vel secs tail plain rounds out inst note...   (rounds: repeats of note in same engine, last kept separately all written)
#include "Instruments.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
using namespace wm;
int main(int c,char**a){int snd=atoi(a[1]);double sr=atof(a[2]);float vel=atof(a[3]);double secs=atof(a[4]),tail=atof(a[5]);int plain=atoi(a[6]),rounds=atoi(a[7]);
 const auto&d=instrumentLibrary()[(size_t)findInstrument(a[9])];InstrumentParams p=d.params;p.scoop=0;if(getenv("VD"))p.vibDepth=(float)atof(getenv("VD"));
 const Radiation*r=findRadiation(d.name,snd);FILE*f=fopen(a[8],"wb");
 for(int i=10;i<c;i++){int n=atoi(a[i]);WindEngine e;e.prepare(sr);PerformanceParams q;q.enhanced=true;q.eastern=true;q.drone=0;q.measured=true;q.living=snd>=6;q.tongued=snd>=7;q.poised=snd>=8;q.dynamics=snd>=9;q.openPipe=snd>=11;
  e.setInstruments(p,p);e.setPerformance(q);e.setTraditions(findTradition(d.name),findTradition(d.name));e.setRadiations(r,r);e.reset();
  for(int k=0;k<rounds;k++){e.noteOn(n,vel);int T=(int)(secs*sr),off=(int)((secs-tail)*sr);std::vector<float>o((size_t)T,0.f);bool done=false;
   for(int s=0;s<T;s+=64){if(!done&&s>=off){e.noteOff(n);done=true;}e.render(o.data()+s,std::min(64,T-s));}fwrite(o.data(),4,o.size(),f);}}
 fclose(f);}
