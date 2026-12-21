#pragma once
#include "pair_packet.h"
#include <stdio.h>
#include <strings.h>
// One HTTP request per connection. Never treat query strings as pairing data.
struct PairHttp {
 char data[6145];
 int used;
 enum Result {More,Page,Accepted,Reject};
 Result parse(const char* address,const char* secret,char* email,char* password){
  data[used]=0;
  char* end=strstr(data,"\r\n\r\n");
  if(!end)return used>=6144?Reject:More;
  bool get=!strncmp(data,"GET / HTTP/1.1\r\n",16);
  if(!get && strncmp(data,"POST /pair HTTP/1.1\r\n",21))return Reject;
  bool host=false,origin=false,length=false;
  for(char* line=strstr(data,"\r\n")+2;line<end;){
   char* next=strstr(line,"\r\n");
   if(!next)return Reject;
   auto equals=[&](const char* field,const char* value){
    size_t len=strlen(field);
    return size_t(next-line)==len+strlen(value) && !strncasecmp(line,field,len) && !memcmp(line+len,value,strlen(value));
   };
   if(!strncasecmp(line,"Host:",5)){
    if(host || !equals("Host: ",address))return Reject;
    host=true;
   }else if(!strncasecmp(line,"Origin:",7)){
    if(origin || !equals("Origin: http://",address))return Reject;
    origin=true;
   }else if(!strncasecmp(line,"Content-Length:",15)){
    if(length || !equals("Content-Length: ","552"))return Reject;
    length=true;
   }else if(!strncasecmp(line,"Transfer-Encoding:",18))return Reject;
   line=next+2;
  }
  if(!host)return Reject;
  if(get)return Page;
  if(!origin || !length)return Reject;
  size_t bytes=used-(end+4-data);
  if(bytes<sizeof(PairPacket))return used>=6144?Reject:More;
  if(bytes!=sizeof(PairPacket))return Reject;
  PairPacket packet;memcpy(&packet,end+4,sizeof(packet));
  return packet.unpack(secret,email,password)?Accepted:Reject;
 }
};
