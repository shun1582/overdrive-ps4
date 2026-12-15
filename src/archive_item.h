#pragma once
#include "source_store.h"
#define JSMN_STATIC
#define JSMN_STRICT
#include "../vendor/jsmn.h"

namespace feeds::archive {
static bool safe(unsigned char c){
 return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.';
}
static bool identifier(const char* url,char (&id)[129]){
 if(strncmp(url,"https://archive.org/",20))return false;
 const char* p=url+20;
 if(!strncmp(p,"download/",9)||!strncmp(p,"metadata/",9))p+=9;
 else if(!strncmp(p,"details/",8))p+=8;
 else return false;
 size_t n=strcspn(p,"/?");
 if(!n || n>=sizeof(id) || p[0]=='.')return false;
 const char* tail=p+n;
 if(*tail=='/')++tail;
 if(*tail && *tail!='?')return false;
 for(size_t i=0;i<n;++i)if(!safe(p[i]))return false;
 memcpy(id,p,n);id[n]=0;return true;
}
static bool titleKey(const char* p,char (&out)[256]){
 int n=0;
 for(;*p && strncmp(p," - [",4);++p){
  if(p[0]=='T' && p[1]=='M' && (!p[2] || p[2]==' ' || p[2]==':')){++p;continue;}
  char c=*p;
  if(c>='A'&&c<='Z')c+='a'-'A';
  if((c>='a'&&c<='z')||(c>='0'&&c<='9')){
   if(n==255)return false;
   out[n++]=c;
  }
 }
 out[n]=0;return n>0;
}
static int match(const char* name,uint64_t size){
 const char* code=strstr(name,"CUSA");
 if(code && strspn(code+4,"0123456789")!=5)return -1;
 const char* region=strstr(name,"[US]")?"USA":strstr(name,"[EU]")?"EUR":strstr(name,"[JP]")?"JAP":nullptr;
 char wanted[256],key[256];
 if(!code && !titleKey(name,wanted))return -1;
 int found=-1;
 for(int i=0;i<GAME_COUNT;i++){
  const Game& g=GAMES[i];
  if(region && strcmp(region,g.region))continue;
  if(code){if(strncmp(code,g.id,9))continue;}
  else{
   if(g.size!=size || !titleKey(g.title,key) || strncmp(key,wanted,strlen(wanted)))continue;
   const char* suffix=key+strlen(wanted);
   if(*suffix && strcmp(suffix,"remastered") && strcmp(suffix,"deluxeedition") && strcmp(suffix,"premiumedition"))continue;
  }
  if(found>=0)return -1;
  found=i;
 }
 return found;
}
// Worker-only scratch. Keep token storage and output off the console thread stack.
static jsmntok_t tokens[65536];
static char normalized[cap+1];
struct Metadata {
 const char* data;
 int count;
 int next(int i)const{
  int end=tokens[i++].end;
  while(i<count && tokens[i].start<end)++i;
  return i;
 }
 int field(int obj,const char* key)const{
  if(obj<0 || tokens[obj].type!=JSMN_OBJECT)return -1;
  for(int i=obj+1;i+1<count && tokens[i+1].start<tokens[obj].end;i=next(i+1)){
   if(tokens[i].type==JSMN_STRING && size_t(tokens[i].end-tokens[i].start)==strlen(key)
      && !memcmp(data+tokens[i].start,key,strlen(key)))return i+1;
  }
  return -1;
 }
 template<size_t N>bool read(int i,char (&dst)[N])const{
  if(i<0 || (tokens[i].type!=JSMN_STRING && tokens[i].type!=JSMN_PRIMITIVE))return false;
  size_t n=tokens[i].end-tokens[i].start;
  if(!n || n>=N)return false;
  memcpy(dst,data+tokens[i].start,n);dst[n]=0;return true;
 }
};
static Metadata parse(Store& store){
 jsmn_parser parser;jsmn_init(&parser);
 Metadata m{store.raw,jsmn_parse(&parser,store.raw,store.bytes,tokens,65536)};
 if(m.count<1 || m.next(0)!=m.count)m.count=0;
 return m;
}
static bool append(Metadata m,const char* id,size_t& n,bool* seen){
 if(!m.count)return false;
 int files=m.field(0,"files");
 if(files<0 || tokens[files].type!=JSMN_ARRAY)return false;
 static int chosen[GAME_COUNT];
 memset(chosen,0,sizeof(chosen));
 for(int i=files+1;i<m.count && tokens[i].start<tokens[files].end;i=m.next(i)){
  char name[512],bytes[16];
  if(!m.read(m.field(i,"name"),name)||!m.read(m.field(i,"size"),bytes))continue;
  const char* ext=strrchr(name,'.');
  if(!ext || (strcmp(ext,".pkg") && strcmp(ext,".PKG")) || strpbrk(name,"/\\") || name[0]=='.')continue;
  if(bytes[0]=='0'||strspn(bytes,"0123456789")!=strlen(bytes))continue;
  uint64_t size=0;for(char* p=bytes;*p;p++)size=size*10+(*p-'0');
  if(size<96 || size>(1ULL<<40))continue;
  int game=match(name,size);
  if(game>=0)chosen[game]=chosen[game]?-1:i;
 }

 for(int g=0;g<GAME_COUNT;g++)if(chosen[g]>0 && !seen[g]){
  char name[512],bytes[16],url[512];
  if(!m.read(m.field(chosen[g],"name"),name)||!m.read(m.field(chosen[g],"size"),bytes))return false;
  size_t pos=snprintf(url,sizeof(url),"https://archive.org/download/%s/",id);
  const char* hex="0123456789ABCDEF";
  for(const char* p=name;*p;p++){
   unsigned char c=*p;
   if(pos+(safe(c)?1:3)>=sizeof(url)){pos=sizeof(url);break;}
   if(safe(c))url[pos++]=c;
   else{url[pos++]='%';url[pos++]=hex[c>>4];url[pos++]=hex[c&15];}
  }
  if(pos>=sizeof(url))continue;
  url[pos]=0;
  int len=snprintf(normalized+n,cap-n,"%s\"%s\":{\"url\":\"%s\",\"size\":%s}",n==1?"":",",GAMES[g].id,url,bytes);
  if(len<=0 || size_t(len)>=cap-n)return false;
  n+=len;seen[g]=true;
 }
 return true;
}
// Enumerate direct members only. A failed fetch leaves the saved source untouched.
static const char* ingest(Store& store,const char* id,const char* (*fetch)(const char*)){
 static bool seen[GAME_COUNT];memset(seen,0,sizeof(seen));
 size_t n=1;normalized[0]='{';
 Metadata m=parse(store);
 if(!m.count)return "Invalid Archive.org metadata.";
 char type[32];
 if(m.read(m.field(m.field(0,"metadata"),"mediatype"),type) && !strcmp(type,"collection")){
  constexpr int limit=24;
  static char members[limit][129];
  char url[320];
  snprintf(url,sizeof(url),"https://archive.org/advancedsearch.php?q=collection%%3A%%22%s%%22%%20AND%%20mediatype%%3Asoftware&fl%%5B%%5D=identifier&sort%%5B%%5D=identifier%%20asc&rows=%d&output=json",id,limit+1);
  if(const char* error=fetch(url))return error;
  m=parse(store);
  int resp=m.count?m.field(0,"response"):-1;
  int docs=m.field(resp,"docs");
  if(docs<0 || tokens[docs].type!=JSMN_ARRAY)return "Archive.org collection lookup failed.";
  int count=0;
  for(int i=docs+1;i<m.count && tokens[i].start<tokens[docs].end;i=m.next(i)){
   if(count==limit)return "Over 24 software items. Add individual Archive.org item URLs instead.";
   if(!m.read(m.field(i,"identifier"),members[count]) || members[count][0]=='.')return "Invalid item identifier.";
   for(char* c=members[count];*c;c++)if(!safe(*c))return "Unsupported item identifier.";
   ++count;
  }
  for(int i=0;i<count;++i){
   snprintf(url,sizeof(url),"https://archive.org/metadata/%s",members[i]);
   if(const char* error=fetch(url))return error;
   if(!append(parse(store),members[i],n,seen))return "Cannot read a collection member. Previous source kept.";
  }
 }else if(!append(m,id,n,seen))return "Cannot read the Archive.org file list.";
 if(n==1)return "No matching PKGs in this Archive.org source.";
 normalized[n++]='}';normalized[n]=0;
 memcpy(store.raw,normalized,n+1);store.bytes=n;return nullptr;
}
}
