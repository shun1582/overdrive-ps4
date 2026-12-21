#pragma once
#include "landscape.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
extern "C" unsigned char* stbi_load_from_memory(const unsigned char*,int,int*,int*,int*,int);
extern "C" void stbi_image_free(void*);
extern "C" int stbi_info_from_memory(const unsigned char*,int,int*,int*,int*);
static bool decodeArt(unsigned char* data,int size,bool banner,uint32_t* pixels,bool shot=false,int anchor=50){
 constexpr int limit=12*1024*1024;
 int w=0,h=0,c=0;
 unsigned char* image=nullptr;
 if(size>0 && size<limit && stbi_info_from_memory(data,size,&w,&h,&c) &&
    w>0 && h>0 && (uint64_t)w*h<=16000000 && (!banner || (w>=480 && w*5>=h*6)))
  image=stbi_load_from_memory(data,size,&w,&h,&c,4);

 if(!image)return false;
 if(shot){
  int dw=WIDTH,dh=WIDTH*h/w;
  if(dh>HEIGHT){dh=HEIGHT;dw=HEIGHT*w/h;}
  memset(pixels,0,WIDTH*HEIGHT*4);
  for(int y=0;y<dh;++y)for(int x=0;x<dw;++x){
   auto q=image+4*((y*h/dh)*w+x*w/dw);
   pixels[((HEIGHT-dh)/2+y)*WIDTH+(WIDTH-dw)/2+x]=0xff000000u|(q[0]<<16)|(q[1]<<8)|q[2];
  }
 }else if(banner)landscape(pixels,image,w,h,anchor);
 else for(int y=0;y<COVER_H;++y)for(int x=0;x<COVER_W;++x){
  const unsigned char* src=image+4*((y*h/COVER_H)*w+x*w/COVER_W);
  pixels[y*COVER_W+x]=0xff000000u|(src[0]<<16)|(src[1]<<8)|src[2];
 }
 stbi_image_free(image);
 return true;
}

static bool bundled(const char* id,bool wide,uint32_t* pixels){
 char path[128];
#ifdef __PS4__
 const char* base="/app0";
#else
 const char* base="assets/discover";
#endif
 snprintf(path,sizeof(path),"%s/%s%s.jpg",base,id,wide?"-wide":"");
 FILE* f=fopen(path,"rb");if(!f)return false;
 constexpr int cap=4*1024*1024;
 auto data=(unsigned char*)malloc(cap);
 int n=data?(int)fread(data,1,cap,f):0;fclose(f);
 int anchor=!strcmp(id,"CUSA13285")?15:!strcmp(id,"CUSA03041")?100:50;
 bool ok=n>0 && n<cap && decodeArt(data,n,wide,pixels,false,anchor);
 free(data);return ok;
}
static void thumbnail(uint32_t* dst,const uint32_t* src){
 for(int y=0;y<App::th;++y)for(int x=0;x<App::tw;++x)
  dst[y*App::tw+x]=src[(y*HEIGHT/App::th)*WIDTH+x*WIDTH/App::tw];
}
