#include "psd_composite.h"
#include <cstdio>
#include <fstream>
#include <iterator>
struct Mem : PsdByteSource { std::vector<uint8_t> d;
  bool ReadAt(uint64_t o, void* p, size_t n) override { if (o+n>d.size()) return false; memcpy(p,&d[o],n); return true; } };
int main(int argc,char**argv){
  std::ifstream f(argv[1],std::ios::binary); Mem m; m.d.assign(std::istreambuf_iterator<char>(f),{});
  PsdBitmap b; bool ok=PsdDecodeComposite(m, atoi(argv[2]), b);
  printf("%s ok=%d %ux%u src=%ux%u\n",argv[1],ok,b.width,b.height,b.srcWidth,b.srcHeight);
  if(ok){ // print px(1,1) and px(last)
    auto P=[&](unsigned x,unsigned y){const uint8_t*p=&b.bgra[(y*b.width+x)*4];printf(" px(%u,%u)=R%u G%u B%u\n",x,y,p[2],p[1],p[0]);};
    P(0,0);P(1,1);P(b.width-1,b.height-1);}
  return ok?0:1;}
