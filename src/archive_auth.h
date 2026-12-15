#pragma once
#include <stddef.h>
#include <string.h>
inline void clearSecret(char* p,size_t n){volatile char* v=p;while(n--)*v++=0;}
inline char asciiLower(char c){return c>='A' && c<='Z'?c+('a'-'A'):c;}
inline bool equalAscii(const char* a,const char* b,size_t n){for(size_t i=0;i<n;++i)if(asciiLower(a[i])!=asciiLower(b[i]))return false;return true;}
// No userinfo, nonstandard ports, escaped hostnames, or ambiguous URL syntax.
inline bool archiveHttps(const char* url){
 size_t len=strlen(url);if(len<19 || len>=2048 || !equalAscii(url,"https://",8))return false;
 for(size_t i=0;i<len;++i)if((unsigned char)url[i]<=32 || (unsigned char)url[i]>=127 || url[i]=='\\' || url[i]=='#')return false;
 const char* host=url+8;const char* end=host+strcspn(host,"/?");
 size_t n=(size_t)(end-host);if(n>=4 && memcmp(end-4,":443",4)==0)n-=4;
 if(n<11 || n>253 || !equalAscii(host+n-11,"archive.org",11) || (n>11 && host[n-12]!='.'))return false;
 bool labelStart=true;char prev=0;
 for(size_t i=0;i<n;++i){char c=asciiLower(host[i]);
  if(c=='.'){if(labelStart || prev=='-')return false;labelStart=true;}
  else {if(!((c>='a' && c<='z') || (c>='0' && c<='9') || c=='-') || (labelStart && c=='-'))return false;labelStart=false;}prev=c;
 }
 return !labelStart && prev!='-';
}
// Accept a single Cookie header/value; retain only the two Archive login cookies.
inline bool archiveCookies(char* input,size_t n,char* output,size_t capacity){
 if(capacity)output[0]=0;
 while(n && (input[n-1]=='\r' || input[n-1]=='\n' || input[n-1]==' ' || input[n-1]=='\t'))--n;
 size_t start=0;while(start<n && (input[start]==' ' || input[start]=='\t'))++start;
 if(n-start>=7 && equalAscii(input+start,"Cookie:",7))start+=7;
 for(size_t i=start;i<n;++i)if((unsigned char)input[i]<32 || (unsigned char)input[i]>=127)return false;
 const char* values[2]={};size_t lengths[2]={};const char* names[]={"logged-in-user","logged-in-sig"};
 while(start<n){size_t end=start;while(end<n && input[end]!=';')++end;
  while(start<end && input[start]==' ')++start;size_t tail=end;while(tail>start && input[tail-1]==' ')--tail;
  size_t eq=start;while(eq<tail && input[eq]!='=')++eq;
  for(int j=0;j<2;++j)if(eq-start==strlen(names[j]) && memcmp(input+start,names[j],eq-start)==0){
   if(eq==tail || eq+1==tail || values[j])return false;
   values[j]=input+eq+1;lengths[j]=tail-eq-1;
   for(size_t k=0;k<lengths[j];++k){unsigned char c=values[j][k];if(c<=32 || c=='"' || c==',' || c=='\\')return false;}
  }
  start=end+1;
 }
 if(!values[0] || !values[1])return false;
 size_t required=strlen(names[0])+strlen(names[1])+lengths[0]+lengths[1]+4;
 if(required>=capacity)return false;
 size_t pos=0;for(int j=0;j<2;++j){if(j){output[pos++]=';';output[pos++]=' ';}size_t k=strlen(names[j]);memcpy(output+pos,names[j],k);pos+=k;output[pos++]='=';memcpy(output+pos,values[j],lengths[j]);pos+=lengths[j];}output[pos]=0;return true;
}
inline bool archiveRedirect(const char* current,const char* headers,size_t size,char* out,size_t capacity){
 if(!archiveHttps(current) || !headers || size>65536)return false;
 const char* value=nullptr;size_t length=0;
 for(size_t i=0;i<size;){size_t end=i;while(end<size && headers[end]!='\n')++end;size_t tail=end;if(tail>i && headers[tail-1]=='\r')--tail;
  if(tail-i>=9 && equalAscii(headers+i,"Location:",9)){
   if(value)return false;size_t begin=i+9;while(begin<tail && (headers[begin]==' ' || headers[begin]=='\t'))++begin;
   while(tail>begin && (headers[tail-1]==' ' || headers[tail-1]=='\t'))--tail;
   value=headers+begin;length=tail-begin;
  }i=end+1;
 }
 if(!value || !length)return false;
 size_t prefix=0;
 if(value[0]=='/' && (length==1 || value[1]!='/'))prefix=8+strcspn(current+8,"/?");
 else if(length>=2 && value[0]=='/' && value[1]=='/')prefix=6; // https:
 else if(length<8 || !equalAscii(value,"https://",8))return false;
 if(prefix+length>=capacity)return false;
 memcpy(out,current,prefix);memcpy(out+prefix,value,length);out[prefix+length]=0;
 return archiveHttps(out);
}
