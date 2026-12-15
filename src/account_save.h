#pragma once
#include <orbis/SaveData.h>
#include <orbis/UserService.h>
#include "session_file.h"

// Resolve the optional save service at runtime so an unavailable module
// cannot prevent the storefront from launching.
struct AccountSave {
 decltype(&sceSaveDataMount2) mountSave=nullptr;
 decltype(&sceSaveDataUmount) unmountSave=nullptr;
 int32_t user=-1;
 bool init(){
  if(sceUserServiceGetInitialUser(&user)<0 || user<0)return false;
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SAVE_DATA);
  static OrbisKernelModule modules[256];size_t count=0;
  if(sceKernelGetModuleList(modules,256,&count)==0){
   for(size_t i=0;i<count && i<256;++i)if(bind(modules[i]))return true;
  }
  int handle=sceKernelLoadStartModule("/system/common/lib/libSceSaveData.sprx",0,nullptr,0,nullptr,nullptr);
  return handle>=0 && bind(handle);
 }
 bool bind(int handle){
  decltype(&sceSaveDataInitialize3) initialize=nullptr;
  return sceKernelDlsym(handle,"sceSaveDataInitialize3",(void**)&initialize)==0 && initialize &&
         sceKernelDlsym(handle,"sceSaveDataMount2",(void**)&mountSave)==0 && mountSave &&
         sceKernelDlsym(handle,"sceSaveDataUmount",(void**)&unmountSave)==0 && unmountSave &&
         initialize(0)>=0;
 }
 enum Op { Read, Write, Erase };
 int run(Op op,const char* value=nullptr,char* dest=archiveSession){
  OrbisSaveDataDirName name={"OverdriveAccount"};
  OrbisSaveDataMount2 args={};args.userId=user;args.dirName=&name;
  args.blocks=ORBIS_SAVE_DATA_BLOCKS_MIN2;
  args.mountMode=ORBIS_SAVE_DATA_MOUNT_MODE_RDWR;
  alignas(8) OrbisSaveDataMountResult result={};
  int rc=mountSave(&args,&result);
  // Missing data is expected on the first run. Create only when saving.
  if((uint32_t)rc==0x809f0008u){
   if(op!=Write)return op==Read?0:1;
   args.mountMode|=ORBIS_SAVE_DATA_MOUNT_MODE_CREATE;
   result={};rc=mountSave(&args,&result);
   if((uint32_t)rc==0x809f0007u){
    args.mountMode=ORBIS_SAVE_DATA_MOUNT_MODE_RDWR;
    result={};rc=mountSave(&args,&result);
   }
   traceStage("Account create",rc);
  }
  if(rc<0){traceStage("Account save mount",rc);return op==Write?-3:-2;}
  OrbisSaveDataMountPoint point={};
  memcpy(point.data,result.mountPathName,sizeof(point.data));
  int status=-2;
  if(point.data[0]=='/' && memchr(point.data,0,sizeof(point.data))){
   SessionFile file(point.data);
   if(op==Read)status=file.read(dest,sizeof(archiveSession),sessionInput,sizeof(sessionInput));
   else status=(op==Write?file.save(value):file.erase())?1:-1;
  }
  rc=unmountSave(&point);
  if(rc<0){traceStage("Account save unmount",rc);return -2;}
  return status;
 }
};
static AccountSave accountSave;
static bool saveAvailable=false,savePresent=false,accountReady=false;

// Only the account worker uses this scratch space. Never overwrite the
// active download's archiveSession while verifying a new sign-in.
static char verified[4096],profileDir[96];
static bool localPresent=false,localPending=false,offerLocal=false;
static bool verifySession(const char* value,bool local){
 int rc=local?SessionFile(profileDir).read(verified,sizeof(verified),sessionInput,sizeof(sessionInput)):
              accountSave.run(AccountSave::Read,nullptr,verified);
 bool same=rc==1 && !strcmp(value,verified);
 clearSecret(verified,sizeof(verified));
 traceStage(local?"Local session verification":"Profile session verification",same?0:-1);
 return same;
}
