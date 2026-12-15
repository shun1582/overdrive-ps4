#pragma once
#include "archive_auth.h"
#include <stdio.h>
#define JSMN_STATIC
#define JSMN_STRICT
#include "../vendor/jsmn.h"
// Encode each UTF-8 byte. Literal plus signs must not turn into spaces.
inline bool loginForm(const char* email,const char* password,char* out,size_t cap){
 size_t n=0;
 const char* hex="0123456789ABCDEF";
 for(int i=0;i<2;++i){
  const char* tag=i?"&password=":"email=";
  if(n+strlen(tag)>=cap)return false;
  memcpy(out+n,tag,strlen(tag));n+=strlen(tag);
  const char* p=i?password:email;if(!*p)return false;
  for(;*p;++p){
   if(n+3>=cap)return false;
   unsigned char c=*p;
   out[n++]='%';out[n++]=hex[c>>4];out[n++]=hex[c&15];
  }
 }
 out[n]=0;return true;
}
struct LoginResponse {
 bool accepted;
 const char* error;
 jsmntok_t tokens[1024];
 bool matches(const char* buf,int index,const char* value)const{
  return index>=0 && index<count && (int)strlen(value)==tokens[index].end-tokens[index].start &&
   !memcmp(buf+tokens[index].start,value,strlen(value));
 }
 int count;
 int member(const char* buf,int object,const char* key){
  if(object<0 || object>=count || tokens[object].type!=JSMN_OBJECT)return -1;
  int found=-1;
  for(int i=object+1;i+1<count && tokens[i].start<tokens[object].end;){
   auto& k=tokens[i];
   if(k.type!=JSMN_STRING || k.size!=1)return -1;
   if((int)strlen(key)==k.end-k.start && !memcmp(buf+k.start,key,strlen(key))){
    if(found!=-1)return -1;
    found=i+1;
   }
   int end=tokens[i+1].end;i+=2;
   while(i<count && tokens[i].start<end)++i;
  }
  return found;
 }
 bool parse(const char* buf,size_t len,char* result,size_t capacity){
  accepted=false;
  error="Unreadable Archive.org response. Try again later.";
  if(capacity)result[0]=0;
  jsmn_parser parser;jsmn_init(&parser);
  count=jsmn_parse(&parser,buf,len,tokens,1024);
  if(count<=0 || tokens[0].end<tokens[count-1].end)return false;
  int ok=member(buf,0,"success");
  int values=member(buf,0,"values");
  if(ok<0 || tokens[ok].type!=JSMN_PRIMITIVE)return false;
  if(matches(buf,ok,"false")){
   int reason=member(buf,values,"reason");
   if(reason<0)reason=member(buf,0,"error");
   error=matches(buf,reason,"account_bad_password")?"Archive.org rejected the password. Check R1 while typing.":
    matches(buf,reason,"account_not_found")?"Archive.org could not find that email address.":
    "Archive.org declined sign-in. Check your account on Archive.org.";
   return false;
  }
  if(!matches(buf,ok,"true"))return false;
  accepted=true;
  error="Archive.org accepted sign-in but returned no usable session.";
  int cookies=member(buf,values,"cookies");
  if(cookies<0)cookies=member(buf,0,"cookies");
  const char* names[]={"logged-in-user","logged-in-sig"};
  size_t n=0;
  for(int i=0;i<2;++i){
   int k=member(buf,cookies,names[i]);
   if(k<0 || tokens[k].type!=JSMN_STRING || tokens[k].start==tokens[k].end)return false;
   if(n+strlen(names[i])+4>=capacity)return false;
   if(i){result[n++]=';';result[n++]=' ';}
   memcpy(result+n,names[i],strlen(names[i]));n+=strlen(names[i]);result[n++]='=';
   for(int pos=tokens[k].start;pos<tokens[k].end;++pos){
    unsigned char c=buf[pos];
    if(c=='\\' && pos+1<tokens[k].end && buf[pos+1]=='/'){c='/';++pos;}
    else if(c=='\\' && pos+5<tokens[k].end && buf[pos+1]=='u'){
     int value=0;
     for(int x=2;x<=5;++x){
      char d=asciiLower(buf[pos+x]);
      if(d>='0' && d<='9')value=value*16+d-'0';
      else if(d>='a' && d<='f')value=value*16+d-'a'+10;
      else return false;
     }
     if(value>=127)return false;
     c=(unsigned char)value;pos+=5;
    }
    if(c<=32 || c>=127 || c==';' || c==',' || c=='"' || c=='\\' || n+1>=capacity)return false;
    result[n++]=c;
   }
  }
  result[n]=0;error=nullptr;return true;
 }
};

// Only used on the checked HTTPS login response after explicit JSON success.
// Never copy attributes, auxiliary cookies, raw headers or S3 credentials.
inline bool loginHeaderSession(const char* h,size_t len,char* result,size_t cap,char* scratch,size_t room){
 if(!h || len>65536 || !room)return false;
 size_t n=0;
 for(size_t pos=0;pos<len;){
  size_t end=pos;while(end<len && h[end]!='\n' && h[end])++end;
  size_t next=end+1;
  if(end>pos && h[end-1]=='\r')--end;
  if(end-pos>11 && equalAscii(h+pos,"Set-Cookie:",11)){
   pos+=11;while(pos<end && (h[pos]==' ' || h[pos]=='\t'))++pos;
   size_t e=pos;while(e<end && h[e]!=';')++e;
   if((e-pos>=15 && !memcmp(h+pos,"logged-in-user=",15)) ||
      (e-pos>=14 && !memcmp(h+pos,"logged-in-sig=",14))){
    if(n+e-pos+1>=room)return false;
    memcpy(scratch+n,h+pos,e-pos);n+=e-pos;scratch[n++]=';';
   }
  }
  if(end<len && !h[end])break;
  pos=next;
 }
 return archiveCookies(scratch,n,result,cap);
}
