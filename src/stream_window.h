#pragma once
#include <stdint.h>
#include <string.h>

// Reuse recent media bytes for interleaved audio/video and small backward reads.
// The reader owns the connection and reopens at the requested offset on a miss.
struct StreamWindow {
 static constexpr unsigned capacity=512*1024;
 unsigned char data[capacity];
 uint64_t start=0,length=0;
 unsigned used=0;
 template<class Read> int read(unsigned char* dst,uint64_t pos,unsigned count,Read fill){
  if(pos>=length || !count)return 0;
  if(!dst || count>0x7fffffff)return -1;
  if(count>length-pos)count=(unsigned)(length-pos);
  unsigned copied=0;
  while(copied<count){
   if(pos<start || pos>=start+used){
    if(pos!=start+used || used==capacity){start=pos;used=0;}
    unsigned prior=used;
    unsigned goal=length-start<capacity?(unsigned)(length-start):capacity;
    // Return promptly on a slow link. Don't wait to fill the entire window.
    while(used<goal && used-prior<count-copied){
     unsigned ask=goal-used>65536?65536:goal-used;
     int got=fill(start+used,data+used,ask);
     if(got<=0 || (unsigned)got>ask)return -1;
     used+=got;
    }
   }
   unsigned index=(unsigned)(pos-start),n=used-index;
   if(n>count-copied)n=count-copied;
   memcpy(dst+copied,data+index,n);copied+=n;pos+=n;
  }
  return (int)copied;
 }
};
