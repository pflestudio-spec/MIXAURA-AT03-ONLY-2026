#include "../Source/DSP/TuneEngine.h"
#include <vector>
#include <fstream>
#include <iostream>
#include <cstdint>
#include <string>
#include <algorithm>
using namespace aura;
static uint16_t u16(const std::vector<uint8_t>&b,size_t p){return b[p]|(uint16_t(b[p+1])<<8);}
static uint32_t u32(const std::vector<uint8_t>&b,size_t p){return b[p]|(uint32_t(b[p+1])<<8)|(uint32_t(b[p+2])<<16)|(uint32_t(b[p+3])<<24);}
int main(int argc,char**argv){
 for(int a=1;a<argc;++a){
  std::ifstream f(argv[a],std::ios::binary); std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});
  int fmt=0,ch=0,sr=0,bits=0; size_t off=0,sz=0;
  for(size_t p=12;p+8<=b.size();){std::string id((char*)&b[p],4); auto n=u32(b,p+4); size_t c=p+8;
   if(id=="fmt "){fmt=u16(b,c);ch=u16(b,c+2);sr=(int)u32(b,c+4);bits=u16(b,c+14);}
   if(id=="data"){off=c;sz=n;} p=c+n+(n&1);}
  if(fmt!=1||bits!=16||ch<1||ch>2||!off){std::cout<<argv[a]<<" unsupported\n";continue;}
  TuneEngine e; e.prepare(sr,1); TuneSettings set; set.bypass=true; set.scale=ScaleQuantizer::Chromatic; e.setSettings(set);
  size_t frames=sz/(2*ch), pos=0;
  while(pos<frames){int n=(int)std::min<size_t>(512,frames-pos);std::vector<float>x(n);
   for(int i=0;i<n;++i){float v=0;for(int c=0;c<ch;++c){size_t q=off+((pos+i)*ch+c)*2; int16_t s=(int16_t)u16(b,q);v+=s/32768.0f;}x[i]=v/ch;}
   float* ptr[1]={x.data()};e.process(ptr,1,n);pos+=n;}
  auto r=TuneEngine::estimateKey(e.getNoteHistogram());
  const char*notes[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
  std::cout<<argv[a]<<" duration="<<(double)frames/sr<<" key="<<notes[r.key]<<" "<<(r.scale==1?"Major":"Minor")
   <<" confidence="<<r.confidence<<" reliable="<<r.reliable<<" evidence="<<r.seconds<<"s monophony="<<e.getMonophonyRatio()<<"\n";
 }
}