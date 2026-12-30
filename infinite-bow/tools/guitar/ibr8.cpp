// ibr sr in out placement intensity swell harmonic glide sens release nylon [freqlog]
#include "BowEngine.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
int main(int c,char**a){double sr=atof(a[1]);std::vector<float>x;FILE*f=fopen(a[2],"rb");float v;while(fread(&v,4,1,f)==1)x.push_back(v);fclose(f);
 BowSettings s;s.placement=atof(a[4]);s.intensity=atof(a[5]);s.swellMs=atof(a[6]);s.harmonic=atof(a[7]);s.glideMs=atof(a[8]);s.sensitivityDb=atof(a[9]);s.releaseMs=atof(a[10]);s.nylon=atoi(a[11]);
 if(getenv("SND"))s.sound=atoi(getenv("SND"));static BowEngine e;e.setSettings(s);e.prepare(sr,64);FILE*g=c>12?fopen(a[12],"w"):nullptr;
 for(size_t i=0;i<x.size();i+=64){int n=(int)std::min<size_t>(64,x.size()-i);e.process(x.data()+i,x.data()+i,n);if(g)fprintf(g,"%f %f\n",(double)(i+n)/sr,(double)e.getDisplayFrequency());}
 f=fopen(a[3],"wb");fwrite(x.data(),4,x.size(),f);fclose(f);if(g)fclose(g);}
