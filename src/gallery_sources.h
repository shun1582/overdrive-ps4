#pragma once
#include <string.h>
#include <stdio.h>

// Keep all images and preserve the order within each provider.
inline const char* gallerySource(const char* const* row,int index){
 for(int pass=0;pass<2;++pass)
  for(int j=0;j<10 && row[j];++j){
   bool steam=strstr(row[j],"/steam/apps/")!=nullptr;
   if(steam==(pass==0) && index--==0)return row[j];
  }
 return "";
}

// Retry the same still at other sizes. Never substitute another scene.
template<class Fetch>
static bool loadStill(const char* src,bool full,Fetch fetch,bool banner=false){
 if(*src=='/')return fetch(src);
 char tmp[2048];
 auto attempt=[&](const char* prefix,int n,const char* suffix){
  int len=snprintf(tmp,sizeof(tmp),"%.*s%s",n,prefix,suffix);
  return len>0 && len<(int)sizeof(tmp) && strcmp(tmp,src) && fetch(tmp);
 };
 if(strstr(src,"image.api.playstation.com/")){
  int n=(int)strcspn(src,"?");
  bool originalFirst=banner && !strcmp(src+n,"?w=1920&thumb=false");
  if(banner && (originalFirst?fetch(src):attempt(src,n,"?w=1920&thumb=false")))return true;
  if(attempt(src,n,full?"?w=1280&thumb=false":"?w=384&thumb=false"))return true;
  if(attempt(src,n,"?w=960&thumb=false"))return true;
  return (!originalFirst && fetch(src)) || attempt(src,n,"");
 }
 if(const char* tag=strstr(src,"/t_1080p/")){
  const char* path=tag+strlen("/t_1080p/");
  for(int i=0;i<2;++i){
   const char* variant=(i==0)==full?"/t_720p/":"/t_screenshot_big/";
   int len=snprintf(tmp,sizeof(tmp),"%.*s%s%s",(int)(tag-src),src,variant,path);
   if(len>0 && len<(int)sizeof(tmp) && fetch(tmp))return true;
  }
  return fetch(src);
 }
 if(const char* steam=strstr(src,"/steam/apps/")){
  const char* hd=strstr(src,".1920x1080.jpg");
  if(!full && hd && attempt(src,(int)(hd-src),".600x338.jpg"))return true;
  if(fetch(src))return true;
  if(hd && attempt(src,(int)(hd-src),".jpg"))return true;
  if(full && hd && attempt(src,(int)(hd-src),".600x338.jpg"))return true;
  const char* cdn="https://cdn.cloudflare.steamstatic.com";
  return attempt(cdn,(int)strlen(cdn),steam);
 }
 return fetch(src);
}
