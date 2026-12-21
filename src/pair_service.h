#pragma once
#include <orbis/NetCtl.h>
#include "pair_packet.h"
namespace companion {
static int fd=-1;
static uint64_t expiry=0;
static char secret[21];
static void closePair(){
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
 fd=sceNetSocket("od-pair",ORBIS_NET_AF_INET,ORBIS_NET_SOCK_DGRAM,0);
 int on=1;
 if(fd<0 || sceNetSetsockopt(fd,0xffff,0x1200,&on,sizeof(on))<0 || sceNetBind(fd,&addr,sizeof(addr))<0)return false;
 snprintf(a.pairAddress,sizeof(a.pairAddress),"%s:9842",info.ip_address);
 snprintf(a.pairCode,sizeof(a.pairCode),"%.5s  %.5s  %.5s  %.5s",secret,secret+5,secret+10,secret+15);
 expiry=sceKernelGetProcessTime()+180000000;
 return true;
}
static void tick(App& a){
 if(a.accountMode!=10){
  closePair();a.pairAddress[0]=0;crypto_wipe(a.pairCode,sizeof(a.pairCode));return;
 }
 if(fd<0 && *a.pairAddress)return;
 if(fd<0 && !openPair(a)){
  closePair();strcpy(a.pairAddress,"Unavailable");return;
 }
 uint64_t now=sceKernelGetProcessTime();
 if(now>=expiry){
  closePair();crypto_wipe(a.pairCode,sizeof(a.pairCode));strcpy(a.pairAddress,"Expired");return;
 }
 a.pairSeconds=(expiry-now+999999)/1000000;
 unsigned char data[sizeof(PairPacket)+1];
 int n=sceNetRecv(fd,data,sizeof(data),0);
 if(n!=sizeof(PairPacket))return;
 PairPacket msg;memcpy(&msg,data,sizeof(msg));
 if(!msg.unpack(secret,a.email,a.password))return;
 closePair();crypto_wipe(a.pairCode,sizeof(a.pairCode));a.pairAddress[0]=0;
 a.accountMode=0;a.submitLogin=true;
}
}
