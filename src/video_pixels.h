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
 // Native 720p needs neither resampling nor per-pixel chroma lookups.
 // Convert each NV12 group together and reuse the three chroma terms.
 if(w==1280 && h==720){
  for(int y=0;y<h;y+=2){
   auto chroma=uv+(y/2)*pitch;
   for(int x=0;x<w;x+=2){
    int u=chroma[x]-128,v=chroma[x+1]-128;
    int r=(full?359:409)*v+128,g=128-(full?88:100)*u-(full?183:208)*v,b=(full?454:516)*u+128;
    for(int j=0;j<2;j++)for(int k=0;k<2;k++){
     int l=data[(y+j)*pitch+x+k];
     l=full?256*l:298*(l-16);
     out[(y+j)*1280+x+k]=0xff000000u|(clipColor((l+r)>>8)<<16)|
                         (clipColor((l+g)>>8)<<8)|clipColor((l+b)>>8);
    }
   }
  }
  return true;
 }
 // Center the sampling grid and interpolate luma for non-native sources.
 // Precompute horizontal weights so the inner loop has no divisions.
 static int xmap[1280],weight[1280];
 for(int x=0;x<dw;x++){
  int u=((2*x+1)*w*128/dw)-128;
  if(u<0)u=0;
  if(u>(w-1)*256)u=(w-1)*256;
  xmap[x]=u>>8;weight[x]=u&255;
 }
 static unsigned char line[1921],colors[1920];
 int prior=-1;
 for(int y=0;y<dh;++y){
  int vpos=(2*y+1)*h*128/dh-128;
  if(vpos<0)vpos=0;
  if(vpos>(h-1)*256)vpos=(h-1)*256;
  int sy=vpos>>8,wy=vpos&255;

  auto dst=out+(y+(720-dh)/2)*1280+(1280-dw)/2;
  auto row=data+pitch*sy;
  if(!wy)memcpy(line,row,w);
  else for(int i=0;i<w;i++)line[i]=(row[i]*(256-wy)+row[pitch+i]*wy+128)>>8;
  line[w]=line[w-1];
  if(prior<0 || sy/2!=prior/2)memcpy(colors,uv+pitch*(sy/2),w);
  prior=sy;
  for(int x=0;x<dw;++x){
   int sx=xmap[x],u=colors[sx&~1]-128,v=colors[sx|1]-128;
   int y8=(line[sx]*(256-weight[x])+line[sx+1]*weight[x]+128)>>8;
   int l=full?256*y8:298*(y8-16);
   int r=clipColor((l+(full?359:409)*v+128)>>8);
   int g=clipColor((l-(full?88:100)*u-(full?183:208)*v+128)>>8);
   int b=clipColor((l+(full?454:516)*u+128)>>8);
   dst[x]=0xff000000u|(r<<16)|(g<<8)|b;
  }
 }
 return true;
}
