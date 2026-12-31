// Renders a list of hits: render <old|new> <events.txt> <out.f32>  (line: instrument hz velocity time)
// Names have no spaces or apostrophes, e.g. Ranatek, Trung. hz 0 is the instrument's own pitch.
// Build: g++ -O3 -std=c++17 render.cpp -o render
#include "../Source/PercEngine.h"
#include "../Source/StruckVoice.h"
#include <cstdio>
#include <string>
#include <cstring>
#include <chrono>
#include <cstdlib>
int main(int c,char**a){ bool neu=!strcmp(a[1],"new"); FILE*f=fopen(a[2],"r"); char in[32]; float hz,v,t; const double sr=48000;
 std::vector<float> L(sr*2),R; std::vector<float> old; pw::Random rng; if(getenv("SEED")) { rng.s+=7919u*atoi(getenv("SEED")); for(int q=0;q<9;++q) rng.next(); } struct Ev{std::string i;float hz,v;size_t t;}; std::vector<Ev> e; size_t end=0;
 while(fscanf(f,"%31s %f %f %f",in,&hz,&v,&t)==4){e.push_back({in,hz,v,(size_t)(t*sr)});end=std::max(end,(size_t)(t*sr));}
 end+=sr*3; L.assign(end,0);R.assign(end,0);
 if(!neu){ for(auto&x:e) for(auto&i:pw::library()) if([&]{std::string nm; for(char ch:std::string(i.name)) if(ch!=' '&&ch!=39) nm+=ch; return nm==x.i;}()) pw::strike(old,x.t,sr,i,x.hz>0?x.hz:440*std::pow(2.,(i.note-69)/12.),x.v); old.resize(end,0); L=R=old; }
 else { std::vector<pw::StruckVoice> vs(e.size()); auto t0=std::chrono::steady_clock::now(); size_t k=0; std::vector<int> on;
  for(size_t p=0;p<end;p+=32){ while(k<e.size()&&e[k].t<p+32){const pw::Entry*en=nullptr; for(auto&q:pw::instruments()){std::string nm; for(char ch:std::string(q.name)) if(ch!=' '&&ch!=39) nm+=ch; if(nm==e[k].i) en=&q;} if(!en){fprintf(stderr,"unknown %s\n",e[k].i.c_str());return 1;} auto&m=en->model;
     for(int o:on) if(e[o].i==e[k].i&&e[o].hz==e[k].hz) vs[o].damp(e[k].i=="Snare"?.5f:1.0f);
     vs[k].start(m,sr,e[k].hz,e[k].v,rng); on.push_back(k++);}
   int n=std::min<size_t>(32,end-p); for(int o:on) vs[o].add(&L[p],&R[p],n);}
  double s=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count(); fprintf(stderr,"render %.2fs for %.1fs, %zu notes\n",s,end/sr,e.size()); }
 FILE*o=fopen(a[3],"wb"); for(size_t i=0;i<end;i++){fwrite(&L[i],4,1,o);fwrite(&R[i],4,1,o);} fclose(o);}
