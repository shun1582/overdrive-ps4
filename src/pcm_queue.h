#pragma once
#include <stdint.h>
#include <string.h>

// Single producer, single consumer. Caller holds the service mutex. Reserve
// enough slots for 65536 bytes of stereo PCM expanded from 44.1 to 48 kHz
// plus a partially assembled block, so no packet has to be discarded.
struct PcmQueue {
 static constexpr int capacity=24,packetBlocks=18;
 int16_t blocks[capacity][2048];
 int head=0,count=0;
 bool primed=false;
 void reset(){head=count=0;primed=false;}
 bool room()const{return count<=capacity-packetBlocks;}
 void push(const int16_t* pcm){
  memcpy(blocks[(head+count)%capacity],pcm,sizeof(blocks[0]));
  ++count;
 }
 bool pop(int16_t* out,bool muted,bool finishing){
  if(!count){primed=false;return false;}
  if(!primed && count<3 && !finishing)return false;
  primed=true;
  if(muted)memset(out,0,sizeof(blocks[0]));
  else memcpy(out,blocks[head],sizeof(blocks[0]));
  head=(head+1)%capacity;--count;
  return true;
 }
};
