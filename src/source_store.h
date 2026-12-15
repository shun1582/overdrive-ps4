#pragma once
#include "catalog_select.h"
#include <stdio.h>
#include <string.h>
namespace feeds {
constexpr int cap=1024*1024;
constexpr int slots=4;
struct Entry { char url[512],version[12];uint64_t size; };
struct Feed { char address[256];bool enabled;int count;Entry rows[GAME_COUNT]; };
inline bool valid(const char* url){
 if(strncmp(url,"https://",8))return false;
 const char* host=url+8;size_t len=strcspn(host,"/?");
 if(!len || len>253 || host[0]=='.' || host[len-1]=='.')return false;
 for(size_t i=0;i<len;i++){
  char c=host[i];
  if(!(c>='0' && c<='9') && !(c>='a' && c<='z') && !(c>='A' && c<='Z') && c!='-' && c!='.')return false;
 }
 for(const char* p=host+len;*p;++p)if(*p<=32 || *p>=127 || *p=='#' || *p=='\\' || *p=='"')return false;
 return true;
}
// Strict bounded subset: an object keyed by CUSA ID with flat package records.
struct Reader {
 const char* p;
 void ws(){while(*p && (*p==' ' || *p=='\r' || *p=='\n' || *p=='\t'))++p;}
 bool take(char c){ws();if(*p!=c)return false;++p;return true;}
 template<size_t N>bool str(char (&buf)[N]){
  if(!take('"'))return false;
  size_t n=0;
  while(*p!='"'){
   if(*p=='\\'){++p;if(*p!='/')return false;}
   if(*p<32 || *p>=127 || n>=N-1)return false;
   buf[n++]=*p++;
  }
  ++p;buf[n]=0;return true;
 }
 bool item(Entry& e){
  if(!take('{'))return false;
  unsigned seen=0;
  do{
   char k[16];if(!str(k)||!take(':'))return false;
   if(!strcmp(k,"url") && !(seen&1)){if(!str(e.url)||!valid(e.url))return false;seen|=1;}
   else if(!strcmp(k,"size") && !(seen&2)){
    ws();if(*p<'1'||*p>'9')return false;
    while(*p>='0' && *p<='9'){e.size=e.size*10+(*p++-'0');if(e.size>(1ULL<<40))return false;}
    if(e.size<96)return false;
    seen|=2;
   }else if(!strcmp(k,"version") && !(seen&4)){
    if(!str(e.version)||!*e.version || strspn(e.version,"0123456789.")!=strlen(e.version))return false;
    seen|=4;
   }else return false;
  }while(take(','));
  return take('}') && (seen&3)==3;
 }
 bool parse(Feed& feed){
  if(!take('{'))return false;
  do{
   char id[10];Entry e={};
   if(!str(id)||strncmp(id,"CUSA",4)||strlen(id)!=9 || strspn(id+4,"0123456789")!=5 || !take(':')||!item(e))return false;
   for(int i=0;i<GAME_COUNT;++i)if(!strcmp(GAMES[i].id,id)){
    if(feed.rows[i].size)return false;
    feed.rows[i]=e;++feed.count;break;
   }
  }while(take(','));
  if(!take('}'))return false;
  ws();return !*p && feed.count>0;
 }
};
struct Store {
 Feed saved[slots],pending;
 char raw[cap+2],root[192];
 int bytes;
 void file(char* path,int slot,const char* suffix)const{snprintf(path,256,"%s/catalog-%d.%s",root,slot,suffix);}
 bool read(FILE* f){
  bytes=(int)fread(raw,1,cap+1,f);
  bool ok=bytes>0 && bytes<=cap && !ferror(f) && !memchr(raw,0,bytes);
  raw[bytes]=0;return ok;
 }
 bool decode(const char* address,bool on){
  memset(&pending,0,sizeof(pending));
  if(strlen(address)>=sizeof(pending.address) || (*address && !valid(address)))return false;
  strcpy(pending.address,address);pending.enabled=on;
  Reader r{raw};return r.parse(pending);
 }
 bool load(int slot){
  char path[256],line[264];file(path,slot,"cache");
  FILE* f=fopen(path,"rb");if(!f)return false;
  bool ok=fgets(line,sizeof(line),f) && strlen(line)>=3 && line[1]==' ' &&
    (line[0]=='0'||line[0]=='1') && strchr(line,'\n') && read(f);
  fclose(f);if(!ok)return false;
  line[strcspn(line,"\r\n")]=0;
  return decode(line+2,line[0]=='1');
 }
 bool save(int slot){
  char path[256],tmp[256];file(path,slot,"cache");file(tmp,slot,"tmp");
  FILE* f=fopen(tmp,"wb");if(!f)return false;
  bool ok=fprintf(f,"%d %s\n",pending.enabled?1:0,pending.address)>0 && fwrite(raw,1,bytes,f)==(size_t)bytes;
  if(fclose(f)!=0)ok=false;
  if(ok && rename(tmp,path)==0)return true;
  remove(tmp);return false;
 }
 const Entry* lookup(int game,int change=-1)const{
  for(int i=0;i<slots;i++){
   const auto& feed=i==change?pending:saved[i];
   if(feed.enabled && feed.rows[game].size)return &feed.rows[game];
  }
  return nullptr;
 }
};
}
