#pragma once
#include <orbis/NetCtl.h>
#include "pair_http.h"
#include "../build/phone.h"
#include "../vendor/qr/qrcodegen.h"
namespace companion {
static int fd=-1;
static uint64_t expiry=0;
static char secret[21];
static PairHttp input;
static int client=-1,sent=0,total=0;
static char reply[sizeof(phonePage)+512];
static uint64_t deadline=0;
static bool accepted=false;
static void disconnect(){
 if(client>=0)sceNetSocketClose(client);
 client=-1;input.used=sent=total=0;accepted=false;
}
static void closePair(){
 disconnect();
 if(fd>=0)sceNetSocketClose(fd);
 fd=-1;crypto_wipe(secret,sizeof(secret));
}
static bool openPair(App& a){
 static int (*randomBytes)(void*,size_t)=nullptr;
 if(!randomBytes){
  sceSysmoduleLoadModule(ORBIS_SYSMODULE_RANDOM);
  if(!video::resolve(randomBytes,"sceRandomGetRandomNumber"))return false;
 }
 uint8_t bytes[20]={};
 if(randomBytes(bytes,sizeof(bytes))!=0)return false;
 for(int i=0;i<20;i++)secret[i]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[bytes[i]&31];
 crypto_wipe(bytes,sizeof(bytes));
 static bool ready=false;
 if(!ready){sceNetCtlInit();ready=true;}
 OrbisNetCtlInfo info={};
 if(sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS,&info)<0 || !strcmp(info.ip_address,"0.0.0.0"))return false;
 OrbisNetSockaddr addr={};addr.len=sizeof(addr);addr.sa_family=ORBIS_NET_AF_INET;
 auto port=sceNetHtons(9842);memcpy(addr.sa_data,&port,2);
 if(sceNetInetPton(ORBIS_NET_AF_INET,info.ip_address,addr.sa_data+2)!=1)return false;
 fd=sceNetSocket("od-pair",ORBIS_NET_AF_INET,ORBIS_NET_SOCK_STREAM,0);
 int on=1;
 if(fd>=0)sceNetSetsockopt(fd,0xffff,4,&on,sizeof(on));
 if(fd<0 || sceNetSetsockopt(fd,0xffff,0x1200,&on,sizeof(on))<0 || sceNetBind(fd,&addr,sizeof(addr))<0 || sceNetListen(fd,4)<0)return false;
 snprintf(a.pairAddress,sizeof(a.pairAddress),"%s:9842",info.ip_address);
 snprintf(a.pairCode,sizeof(a.pairCode),"%.5s  %.5s  %.5s  %.5s",secret,secret+5,secret+10,secret+15);
 char url[96];snprintf(url,sizeof(url),"http://%s/#%s",a.pairAddress,secret);
 uint8_t temp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
 static_assert(sizeof(a.pairQr)>=sizeof(temp),"QR buffer");
 bool ok=qrcodegen_encodeText(url,temp,a.pairQr,qrcodegen_Ecc_MEDIUM,1,6,qrcodegen_Mask_AUTO,true);
 crypto_wipe(url,sizeof(url));crypto_wipe(temp,sizeof(temp));
 if(!ok)return false;
 expiry=sceKernelGetProcessTime()+180000000;
 return true;
}
static void tick(App& a){
 if(a.accountMode!=10){
  closePair();a.pairAddress[0]=0;crypto_wipe(a.pairCode,sizeof(a.pairCode));crypto_wipe(a.pairQr,sizeof(a.pairQr));return;
 }
 if(fd<0 && *a.pairAddress)return;
 if(fd<0 && !openPair(a)){
  closePair();strcpy(a.pairAddress,"Unavailable");return;
 }
 uint64_t now=sceKernelGetProcessTime();
 if(now>=expiry){
  closePair();crypto_wipe(a.pairCode,sizeof(a.pairCode));crypto_wipe(a.pairQr,sizeof(a.pairQr));strcpy(a.pairAddress,"Expired");return;
 }
 a.pairSeconds=(expiry-now+999999)/1000000;
 if(client<0){
  OrbisNetSockaddr peer={};OrbisNetSocklen_t size=sizeof(peer);
  client=sceNetAccept(fd,&peer,&size);
  if(client<0)return;
  int on=1;
  if(sceNetSetsockopt(client,0xffff,0x1200,&on,sizeof(on))<0){disconnect();return;}
  deadline=now+3000000;
 }
 if(!total){
  int n=sceNetRecv(client,input.data+input.used,6144-input.used,0);
  if(!n || now>=deadline){disconnect();return;}
  if(n<0)return;
  input.used+=n;
  auto result=input.parse(a.pairAddress,secret,a.email,a.password);
  if(result==PairHttp::More)return;
  accepted=result==PairHttp::Accepted;
  bool page=result==PairHttp::Page;
  total=snprintf(reply,sizeof(reply),"HTTP/1.1 %s\r\nConnection: close\r\nCache-Control: no-store\r\n"
   "Content-Security-Policy: default-src 'none'; connect-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; frame-ancestors 'none'; form-action 'none'; base-uri 'none'\r\n"
   "Referrer-Policy: no-referrer\r\nContent-Type: text/html; charset=utf-8\r\n\r\n",
   page?"200 OK":accepted?"204 No Content":"403 Forbidden");
  if(page){memcpy(reply+total,phonePage,sizeof(phonePage)-1);total+=sizeof(phonePage)-1;}
 }
 int n=sceNetSend(client,reply+sent,total-sent,0);
 if(n>0)sent+=n;
 if(sent<total && now<deadline && !accepted)return;
 if(!accepted){disconnect();return;}
 closePair();crypto_wipe(a.pairCode,sizeof(a.pairCode));crypto_wipe(a.pairQr,sizeof(a.pairQr));a.pairAddress[0]=0;
 a.accountMode=0;a.submitLogin=true;
}
}
