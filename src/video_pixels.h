#pragma once
#include <stdint.h>
#include <string.h>
static inline int clipColor(int c){return c<0?0:c>255?255:c;}
// AVPlayer NV12, 8 bit limited/full range. Honor decoder line padding.
static bool videoPixels(uint32_t* out,const unsigned char* data,int w,int h,int pitch,bool full){
 if(!data || w<2 || h<2 || w>1920 || h>1088 || (w&1) || (h&1) || pitch<w || pitch>4096)return false;
 const unsigned char* uv=data+pitch*h;
 int dw=1280,dh=dw*h/w;
 if(dh>720){dh=720;dw=720*w/h;}
 if(dw<1 || dh<1)return false;
 if(dw!=1280 || dh!=720)memset(out,0,1280*720*4);
 static int xmap[1280];for(int x=0;x<dw;++x)xmap[x]=x*w/dw;
 static unsigned char line[1920],colors[1920];
 int prior=-1;
 for(int y=0;y<dh;++y){
  int sy=y*h/dh;

  auto dst=out+(y+(720-dh)/2)*1280+(1280-dw)/2;
  if(sy==prior){memcpy(dst,dst-1280,dw*4);continue;}
  memcpy(line,data+pitch*sy,w);
  if(prior<0 || sy/2!=prior/2)memcpy(colors,uv+pitch*(sy/2),w);
  prior=sy;
  for(int x=0;x<dw;++x){
   int sx=xmap[x],u=colors[sx&~1]-128,v=colors[sx|1]-128;
   int l=full?256*line[sx]:298*(line[sx]-16);
   int r=clipColor((l+(full?359:409)*v+128)>>8);
   int g=clipColor((l-(full?88:100)*u-(full?183:208)*v+128)>>8);
   int b=clipColor((l+(full?454:516)*u+128)>>8);
   dst[x]=0xff000000u|(r<<16)|(g<<8)|b;
  }
 }
 return true;
}
