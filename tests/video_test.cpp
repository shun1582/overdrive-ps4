#include "../src/video_pixels.h"
#include <cassert>
#include <cstdio>
static unsigned char raw[864*480*3/2];
static uint32_t frame[1280*720];
int main(int argc,char**){
 assert(!videoPixels(frame,nullptr,4,4,4,false));
 assert(!videoPixels(frame,raw,854,480,848,false));
 memset(raw,16,864*480);memset(raw+864*480,128,864*240);
 assert(videoPixels(frame,raw,854,480,864,false));
 assert(frame[640+360*1280]==0xff000000);
 memset(raw,235,864*480);
 assert(videoPixels(frame,raw,854,480,864,false));
 assert(frame[640+360*1280]==0xffffffff);
 // An enlarged edge should have a smooth transition between its endpoints.
 unsigned char edge[]={0,255,0,255,128,128};
 assert(videoPixels(frame,edge,2,2,2,true));
 assert((frame[360*1280+640]&255)>=127 && (frame[360*1280+640]&255)<=129);
 assert(videoPixels(frame,raw,854,480,864,false));
 if(argc>1){
  assert(fread(raw,1,854*720,stdin)==854*720);
  assert(videoPixels(frame,raw,854,480,854,false));
  printf("P6\n1280 720\n255\n");
  for(auto pixel:frame){putchar((pixel>>16)&255);putchar((pixel>>8)&255);putchar(pixel&255);}
 }
}
