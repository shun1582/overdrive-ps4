#include "../src/stream_window.h"
#include <cassert>
static StreamWindow window;
static unsigned char output[800000];
int main(){
 window.length=130ull*1024*1024;
 int reads=0;
 auto read=[&](uint64_t pos,unsigned char* buf,unsigned n){
  ++reads;
  if(n>8191)n=8191;
  for(unsigned i=0;i<n;++i)buf[i]=(pos+i)%251;
  return int(n);
 };
 auto check=[&](uint64_t pos,int size){
  assert(window.read(output,pos,size,read)==size);
  for(int i=0;i<size;++i)assert(output[i]==(pos+i)%251);
 };
 check(0,12);check(1,10);assert(reads==1);
 check(60*1024*1024,800000);check(window.length-24,24);
 assert(window.read(output,window.length,32,read)==0);
 check(0,16384);
 assert(window.read(output,999999,1,[](uint64_t,unsigned char*,unsigned){return -1;})==-1);
}
