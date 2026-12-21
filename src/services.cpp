// SPDX-License-Identifier: GPL-3.0-or-later
#define _POSIX_C_SOURCE 200809L
#include "services.h"
#include "art_pixels.h"
#include "../generated/alt_covers.h"
#include "library_snapshot.h"
#include "resume_check.h"
#include "gallery_sources.h"
#include "../generated/steam_art.h"
#include "job_record.h"
#include "package_check.h"
#include "file_check.h"
#include "storage_check.h"
#include "archive_auth.h"
#include "installer_auth.h"
#include "catalog_select.h"
#include <orbis/libkernel.h>
#include <orbis/Http.h>
#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Sysmodule.h>
#include <orbis/Bgft.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>
#include <initializer_list>
extern "C" unsigned char* stbi_load_from_memory(const unsigned char*,int,int*,int*,int*,int);
extern "C" void stbi_image_free(void*);
extern "C" int stbi_info_from_memory(const unsigned char*,int,int*,int*,int*);
extern "C" int httpRecvTimeout(int,uint32_t) __asm__("sceHttpSetRecvTimeOut");
extern "C" int httpRedirect(int,int) __asm__("sceHttpSetAutoRedirect");
extern "C" int sslTerm(int) __asm__("sceSslTerm");
// _fstatfs reports errno through libkernel, not the SDK libc errno slot.
extern "C" int* kernelErrno() __asm__("__error");
static OrbisPthreadMutex mutex;
static OrbisPthread thread,artThread;
static int artRequest=-1,wantedShot=-1,finishedShot=-1;
static bool shotOk=false;
static int wantedThumb=-1,finishedThumb=-1;
static bool thumbOk=false;
static uint32_t thumbPixels[App::tw*App::th];
static uint32_t shotPixels[WIDTH*HEIGHT];
static bool restored=false,queueDirty=false;
static bool diskKnown=false;static uint64_t diskFree=0,diskTotal=0;
static int appHandle=-1,bgHandle=-1;static bool appInitialized=false;
static int taskIds[MAX_GAMES]={};static bool taskRegistered[MAX_GAMES]={};
static bool started=false,stopping=false,installRequest[MAX_JOBS]={},cancel[MAX_JOBS]={},pauseJob[MAX_JOBS]={};
static Job jobs[MAX_JOBS];
static bool serviceBusy[MAX_JOBS]={};
static bool installedTitles[MAX_GAMES]={},scanDone=false,cleanupRequested=false;
static unsigned installedRevision=0;
static bool clearPartial[MAX_GAMES]={};
static int wantedCover=-1,finishedCover=-1,coverRevision=0,coverGame=-1;
static bool discoverBanner=false,finishedDiscover=false;
static int wantedBanner=-1,finishedBanner=-1,readyBanner=-1;
static uint32_t bannerPixels[App::bannerW*App::bannerH];
static bool usingSnapshot=false;
static int64_t snapshotFree=-1;
static int syncCount=0,syncMatches=0;
static bool scanLimited=false,rescanRequested=false;
static uint32_t coverPixels[COVER_W*COVER_H];
static char coverStatus[80]="Open a title to load its cover",serviceStatus[160]="Starting services";
static int http=-1,ssl=-1,pool=-1,activeRequest=-1;
static void lock(){scePthreadMutexLock(&mutex);}static void unlock(){scePthreadMutexUnlock(&mutex);}
static bool interrupted(int slot){lock();bool b=stopping || (slot>=0 && (cancel[slot] || pauseJob[slot]));unlock();return b;}
static int completion=-1;
static void status(int slot,JobState state,const char* msg,int code=0){lock();
 if(state==READY && !jobs[slot].background &&
   (jobs[slot].state==QUEUED || jobs[slot].state==DOWNLOADING || jobs[slot].state==CHECKING))
  completion=jobs[slot].game;
 jobs[slot].state=state;jobs[slot].error=code;snprintf(jobs[slot].message,sizeof(jobs[slot].message),"%s%s",msg,code?" (see error code)":"");if(code)snprintf(jobs[slot].message,sizeof(jobs[slot].message),"%s [%08X]",msg,(unsigned)code);int game=jobs[slot].game;unlock();
 FILE* f=fopen("/data/overdrive-ps4/services.log","a");if(f){fprintf(f,"%s state=%s code=%08X %s\n",game>=0?gameAt(game).id:"unknown",jobStateName(state),(unsigned)code,msg);fclose(f);}
}
static void paths(int game,char* path,size_t n,bool partial=false){snprintf(path,n,"/data/pkg/overdrive-%s-%s.pkg%s",gameAt(game).id,gameAt(game).version,partial?".part":"");}
struct NativeFileIO {
 int open(const char* path){return sceKernelOpen(path,0,0);}
 int64_t seek(int fd,int64_t offset,int whence){return sceKernelLseek(fd,offset,whence);}
 int64_t read(int fd,void* bytes,size_t size){return (int64_t)sceKernelRead(fd,bytes,size);}
 int close(int fd){return sceKernelClose(fd);}
};
static bool validFile(int game,const char* path,bool diagnostic=false){
 const Game& g=gameAt(game);NativeFileIO io;FileCheck check=checkPackageFile(io,path,g.size,g.id);
 if(diagnostic){FILE* log=fopen("/data/overdrive-ps4/services.log","a");if(log){
  fprintf(log,"file_check title=%s stage=%d code=%lld expected=%llu measured=%lld header_bytes=%llu\n",g.id,(int)check.stage,(long long)check.code,(unsigned long long)g.size,(long long)check.measured,(unsigned long long)check.headerBytes);fclose(log);}}
 return check.stage==FILE_OK;
}
static uint64_t partialBytes(int game){char path[160];paths(game,path,sizeof(path),true);int fd=sceKernelOpen(path,0,0);if(fd<0)return 0;
 int64_t n=sceKernelLseek(fd,0,SEEK_END);unsigned char header[0x70]={};sceKernelLseek(fd,0,SEEK_SET);int64_t got=sceKernelRead(fd,header,sizeof(header));sceKernelClose(fd);
 return n>=(int64_t)sizeof(header) && (uint64_t)n<=gameAt(game).size && got==(int64_t)sizeof(header) && validPackageHeader(header,sizeof(header),gameAt(game).id)?(uint64_t)n:0;
}
static void saveJobs(){
 FILE* f=fopen("/data/overdrive-ps4/downloads.tmp","w");if(!f)return;
 lock();for(int i=0;i<MAX_JOBS;++i)if(jobs[i].game>=0)fprintf(f,"%s %d %d %d\n",gameAt(jobs[i].game).id,(int)jobs[i].state,jobs[i].background?1:0,jobs[i].systemTask);unlock();
 if(fclose(f)==0)rename("/data/overdrive-ps4/downloads.tmp","/data/overdrive-ps4/downloads.txt");
}
static void restoreJobs(){
 FILE* f=fopen("/data/overdrive-ps4/downloads.txt","r");if(!f)return;char id[128];int slot=0;
 while(slot<MAX_JOBS && fgets(id,sizeof(id),f)){JobRecord record;if(!parseJobRecord(id,record))continue;int savedState=record.state,bg=record.background?1:0,task=record.task;snprintf(id,sizeof(id),"%s",record.id);for(int g=0;g<catalogCount();++g)if(strcmp(gameAt(g).id,id)==0 && *gameAt(g).url){
  if(savedState==INSTALLED){
   lock();Job& job=jobs[slot];job.game=g;job.total=job.done=gameAt(g).size;
   job.background=bg;job.systemTask=task;unlock();
   status(slot++,INSTALLED,"Installed according to saved history");break;
  }
  if(bg==1){lock();jobs[slot].game=g;jobs[slot].background=true;jobs[slot].systemTask=task;jobs[slot].total=gameAt(g).size;unlock();
   status(slot,task>=0?BACKGROUND:FAILED,task>=0?"Managed by PS4; open Notifications for status":"Background handoff was interrupted; retry or use In-app");++slot;break;}
  char path[160];paths(g,path,sizeof(path));bool ready=validFile(g,path);lock();jobs[slot].game=g;jobs[slot].total=gameAt(g).size;jobs[slot].done=ready?gameAt(g).size:0;unlock();
  uint64_t partial=partialBytes(g);if(partial){lock();jobs[slot].done=partial;unlock();}
  if(savedState==SUBMITTED || savedState==UNVERIFIED)
   status(slot,UNVERIFIED,"No live task. Square clears only this queue entry.");
  else if(ready)status(slot,READY,"Size/header checked; no source checksum");
  else if(partial)status(slot,PAUSED,"Partial download saved; press Triangle to resume");
  else status(slot,CANCELLED,"No download file found");
  ++slot;break;
 }}fclose(f);
}
static void traceStage(const char* stage,int result=0){
 FILE* f=fopen("/data/overdrive-ps4/services.log","a");
 if(f){fprintf(f,"0.9.26 %s [%08X]\n",stage,(unsigned)result);fclose(f);}
}
static bool initHttp(){
 traceStage("network initialization starting");
 sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
 sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);
 sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
 int netResult=sceNetInit();traceStage("sceNetInit",netResult);pool=sceNetPoolCreate("overdrive",2*1024*1024,0);traceStage("network pool",pool);if(pool<0)return false;
 ssl=sceSslInit(2*1024*1024);traceStage("SSL context",ssl);if(ssl<0)return false;
 http=sceHttpInit(pool,ssl,2*1024*1024);traceStage("HTTP context",http);return http>=0;
}
// Single services worker owns these buffers; never put secrets in logs.
static char archiveSession[4096],sessionInput[16384];
static char accountSession[4096];
static bool legacySession=false;
static const char* legacyPath="/data/overdrive-ps4/archive-session.txt";
static int readLegacySession(){
 clearSecret(archiveSession,sizeof(archiveSession));
 FILE* file=fopen(legacyPath,"rb");
 if(!file)return 0;
 size_t n=fread(sessionInput,1,sizeof(sessionInput),file);bool ok=!ferror(file) && n<sizeof(sessionInput);fclose(file);
 if(ok)ok=archiveCookies(sessionInput,n,archiveSession,sizeof(archiveSession));
 clearSecret(sessionInput,sizeof(sessionInput));
 if(!ok){clearSecret(archiveSession,sizeof(archiveSession));return -1001;}
 return 1;
}
static int loadArchiveSession(){
 lock();memcpy(archiveSession,accountSession,sizeof(archiveSession));unlock();
 return archiveSession[0]?1:0;
}
// Each worker handles a single HTTP request at a time.
static char transferUrl[2048],imageUrl[2048],redirectUrl[2048];
struct Request {
 bool art=false;
 int& active(){return art?artRequest:activeRequest;}
 int tmpl=-1,conn=-1,req=-1;
 bool authenticated=false;
 void closeConnection(){lock();active()=-1;unlock();if(req>=0)sceHttpDeleteRequest(req);if(conn>=0)sceHttpDeleteConnection(conn);req=conn=-1;}
 void reset(){closeConnection();if(tmpl>=0)sceHttpDeleteTemplate(tmpl);tmpl=-1;}
 ~Request(){reset();if(!art)clearSecret(archiveSession,sizeof(archiveSession));}
 int open(const char* url,bool useSession=false,uint64_t offset=0,uint64_t expected=0){
  auto& requestUrl=art?imageUrl:transferUrl;
  if(art && useSession)return -1;
  if(useSession && archiveHttps(url)){int loaded=loadArchiveSession();if(loaded<0)return loaded;authenticated=loaded==1;}
  if(strlen(url)>=sizeof(requestUrl))return -1002;
  snprintf(requestUrl,sizeof(requestUrl),"%s",url);
  tmpl=sceHttpCreateTemplate(http,"OverdrivePS4/0.3",ORBIS_HTTP_VERSION_1_1,1);if(tmpl<0)return tmpl;
  sceHttpSetConnectTimeOut(tmpl,10000000);sceHttpSetResolveTimeOut(tmpl,10000000);sceHttpSetSendTimeOut(tmpl,10000000);
  httpRecvTimeout(tmpl,10000000);
  // Authenticated redirects are handled manually and checked BEFORE sending cookies.
  int rc=httpRedirect(tmpl,authenticated?0:1);if(rc<0)return rc;
  for(int hop=0;hop<6;++hop){
   if(authenticated && !archiveHttps(requestUrl))return -1002;
   conn=sceHttpCreateConnectionWithURL(tmpl,requestUrl,false);if(conn<0)return conn;
   req=sceHttpCreateRequestWithURL(conn,ORBIS_METHOD_GET,requestUrl,0);if(req<0)return req;
   rc=sceHttpAddRequestHeader(req,"Accept-Encoding","identity",0);if(rc<0)return rc;
   if(offset){char range[64];snprintf(range,sizeof(range),"bytes=%llu-",(unsigned long long)offset);rc=sceHttpAddRequestHeader(req,"Range",range,0);if(rc<0)return rc;}
   if(authenticated){rc=sceHttpAddRequestHeader(req,"Cookie",archiveSession,0);if(rc<0)return rc;}
   lock();active()=req;bool stop=stopping;unlock();if(stop)return -1;
   rc=sceHttpSendRequest(req,nullptr,0);if(rc<0)return rc;
   int code=0;rc=sceHttpGetStatusCode(req,&code);if(rc<0)return rc;
   if(code==200)return offset?-1004:0;
   if(code==206 && offset){char* headers=nullptr;size_t size=0;rc=sceHttpGetAllResponseHeaders(req,&headers,&size);if(rc<0)return rc;return validResumeRange(headers,size,offset,expected)?0:-1005;}
   if(authenticated && (code==301 || code==302 || code==303 || code==307 || code==308)){
    char* headers=nullptr;size_t size=0;rc=sceHttpGetAllResponseHeaders(req,&headers,&size);if(rc<0)return rc;
    if(!archiveRedirect(requestUrl,headers,size,redirectUrl,sizeof(redirectUrl)))return -1002;
    closeConnection();snprintf(requestUrl,sizeof(requestUrl),"%s",redirectUrl);continue;
   }
   return code;
  }
  return -1003;
 }
};
#include "source_service.h"
#include "account_save.h"
#include "account_service.h"
#include "player.h"
#include "pair_service.h"
static void download(int slot){
 lock();int game=jobs[slot].game;unlock();const Game& g=gameAt(game);char path[160],part[160];paths(game,path,sizeof(path));paths(game,part,sizeof(part),true);
 if(validFile(game,path)){lock();jobs[slot].done=g.size;unlock();status(slot,READY,"Existing file size/header checked; no checksum");return;}
 if(interrupted(slot)){lock();bool keep=pauseJob[slot] || stopping;unlock();status(slot,keep?PAUSED:CANCELLED,keep?"Paused":"Cancelled");return;}
 // A completed file kept after a validation failure can be checked again without downloading.
 if(validFile(game,part)){
  if(rename(part,path)!=0){status(slot,FAILED,"Cannot finalize existing file");return;}
  lock();jobs[slot].done=g.size;unlock();status(slot,READY,"Existing file size/header checked; no checksum");return;
 }
 uint64_t offset=partialBytes(game);
 if(!offset)unlink(part);
 // The SDK statvfs wrapper discards its output; statfs also has a broken
 // return value. Query fstatfs directly on the actual destination directory.
 struct statfs fs={};
 int storageFd=sceKernelOpen("/data/pkg",0,0);
 int storageOpenResult=storageFd;
 *kernelErrno()=0;
 int storageResult=storageFd<0?storageFd:fstatfs(storageFd,&fs);
 int storageErrno=storageFd<0?0:*kernelErrno();
 if(storageFd>=0)sceKernelClose(storageFd);
 uint64_t freeBytes=0,requiredBytes=0;
 bool readable=storageResult==0 && availableStorageBytes(fs.f_bsize,fs.f_blocks,fs.f_bavail,freeBytes);
 FILE* storageLog=fopen("/data/overdrive-ps4/services.log","a");
 if(storageLog){fprintf(storageLog,"storage path=/data/pkg open_rc=%d query_attempted=%d query_rc=%d kernel_errno=%d struct_bytes=%llu block_size=%llu blocks=%llu available_blocks=%lld free_bytes=%llu package_bytes=%llu\n",storageOpenResult,storageFd>=0,storageResult,storageErrno,(unsigned long long)sizeof(fs),
  (unsigned long long)fs.f_bsize,(unsigned long long)fs.f_blocks,(long long)fs.f_bavail,(unsigned long long)freeBytes,(unsigned long long)g.size);fclose(storageLog);}
 bool spaceUnknown=storageQueryDenied(storageFd,storageResult,storageErrno);
 if(!readable && !spaceUnknown){char message[120];
  if(storageFd<0)snprintf(message,sizeof(message),"Cannot open download folder; see services.log");
  else snprintf(message,sizeof(message),"Storage query failed (errno %d); see services.log",storageErrno);
  status(slot,FAILED,message,storageResult);return;}
 if(!requiredStorageBytes(g.size,requiredBytes)){status(slot,FAILED,"Invalid package size");return;}
 if(readable && freeBytes<requiredBytes){char message[120];snprintf(message,sizeof(message),"Need %.2f GiB; available %.2f GiB",requiredBytes/1073741824.0,freeBytes/1073741824.0);status(slot,FAILED,message);return;}
 status(slot,DOWNLOADING,spaceUnknown?"Connecting; free space unknown":"Connecting");Request request;int rc=request.open(g.url,true,offset,g.size);
 if(rc!=0){
  const char* message="Connection/HTTP failure";
  if(rc==401)message=request.authenticated?"Session expired or access denied. Check Settings > Archive.org":"Sign in under Settings > Archive.org";
  else if(rc==-1001)message="Check Settings > Archive.org";
  else if(rc==-1002)message="Redirect blocked: session restricted to Archive HTTPS";
  else if(rc==-1004)message="Server cannot resume; clear this download to restart";
  else if(rc==-1005)message="Server returned an incorrect resume range; file kept";
  else if(rc==-1003)message="Too many server redirects";
  lock();bool paused=pauseJob[slot] || stopping;unlock();status(slot,paused?PAUSED:interrupted(slot)?CANCELLED:FAILED,message,rc);return;
 }
 FILE* f=fopen(part,offset?"ab":"wb");if(!f){status(slot,FAILED,"Cannot create download file");return;}
 // Only the services worker uses this scratch buffer. Keeping it in static
 // storage prevents inlining from adding 64 KiB to the worker's stack frame.
 static unsigned char buf[65536];
 unsigned char header[0x70]={};size_t headerSize=0;uint64_t total=offset;bool ok=true;
 if(offset)headerSize=sizeof(header);
 uint64_t speedStart=sceKernelGetProcessTime(),speedBytes=total;
 const char* writeStage=nullptr;int writeErrno=0,nativeWriteErrno=0;
 auto captureWriteError=[&](const char* stage){if(!writeStage){writeStage=stage;writeErrno=errno;nativeWriteErrno=*kernelErrno();}ok=false;};
 while(!interrupted(slot)){
  int n=sceHttpReadData(request.req,buf,sizeof(buf));if(n==0)break;
  if(n<0){rc=n;ok=false;break;}if((uint64_t)n>g.size-total){rc=-2;ok=false;break;}
  if(headerSize<sizeof(header)){size_t take=sizeof(header)-headerSize;if(take>(size_t)n)take=n;memcpy(header+headerSize,buf,take);headerSize+=take;
   if(headerSize==sizeof(header) && !validPackageHeader(header,headerSize,g.id)){rc=-3;ok=false;break;}}
  errno=0;*kernelErrno()=0;
  if(fwrite(buf,1,n,f)!=(size_t)n){captureWriteError("write");break;}total+=n;
  uint64_t now=sceKernelGetProcessTime();lock();if(now-speedStart>=1000000){jobs[slot].bytesPerSecond=(total-speedBytes)*1000000/(now-speedStart);speedStart=now;speedBytes=total;}jobs[slot].done=total;snprintf(jobs[slot].message,sizeof(jobs[slot].message),"%.2f / %.2f GiB%s",total/1073741824.0,g.size/1073741824.0,spaceUnknown?"; free space unknown":"");unlock();
 }
 bool cancelled=interrupted(slot);
 errno=0;*kernelErrno()=0;if(fflush(f)!=0)captureWriteError("flush");
 errno=0;*kernelErrno()=0;if(fsync(fileno(f))!=0)captureWriteError("sync");
 errno=0;*kernelErrno()=0;if(fclose(f)!=0)captureWriteError("close");
 if(cancelled){lock();bool keep=pauseJob[slot] || stopping;unlock();if(!keep)unlink(part);status(slot,keep?PAUSED:CANCELLED,keep?"Paused; partial download saved":"Cancelled; partial file removed");return;}
 if(writeStage){
  FILE* log=fopen("/data/overdrive-ps4/services.log","a");
  if(log){fprintf(log,"file_io stage=%s errno=%d kernel_errno=%d bytes=%llu\n",writeStage,writeErrno,nativeWriteErrno,(unsigned long long)total);fclose(log);}
  unlink(part);status(slot,FAILED,(writeErrno==ENOSPC || nativeWriteErrno==ENOSPC)?"Disk full while writing; partial file removed":"File write failed; see services.log",writeErrno?writeErrno:nativeWriteErrno);return;
 }
 status(slot,CHECKING,"Checking size and title ID");
 FILE* completionLog=fopen("/data/overdrive-ps4/services.log","a");
 if(completionLog){fprintf(completionLog,"transfer_complete title=%s ok=%d received=%llu expected=%llu code=%d\n",g.id,ok,(unsigned long long)total,(unsigned long long)g.size,rc);fclose(completionLog);}
 if(!ok || total!=g.size){status(slot,FAILED,"Transfer interrupted; retry resumes saved data",rc);return;}
 if(!validFile(game,part,true)){status(slot,FAILED,"File check failed; download kept for diagnosis");return;}
 if(interrupted(slot)){lock();bool keep=pauseJob[slot] || stopping;unlock();if(!keep)unlink(part);status(slot,keep?PAUSED:CANCELLED,keep?"Paused; completed file saved for verification":"Cancelled; partial file removed");return;}
 if(rename(part,path)!=0){status(slot,FAILED,"Cannot finalize file");return;}
 status(slot,READY,"Size/header checked; source has no checksum");
}
// Resolve the module loaded by Sysmodule; do not assume a firmware filesystem path.
static int serviceHandle(OrbisSysModuleInternal moduleId,const char* probe,const char* label){
 int rc=sceSysmoduleLoadModuleInternal(moduleId);traceStage(label,rc);
 static OrbisKernelModule modules[256];size_t count=0;
 int listed=sceKernelGetModuleList(modules,256,&count);traceStage("installer module list",listed);
 if(listed!=0)count=0;
 if(count>256)count=256;
 for(size_t i=0;i<count;++i){void* symbol=nullptr;
  if(sceKernelDlsym(modules[i],probe,&symbol)==0 && symbol){traceStage("installer module resolved",modules[i]);return modules[i];}}
 const char* path=moduleId==ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL
  ?"/system/common/lib/libSceAppInstUtil.sprx":"/system/common/lib/libSceBgft.sprx";
 int handle=(int)sceKernelLoadStartModule(path,0,nullptr,0,nullptr,nullptr);
 traceStage("installer standard module load",handle);
 if(handle>=0){void* symbol=nullptr;if(sceKernelDlsym(handle,probe,&symbol)==0 && symbol)return handle;}
 return rc<0?rc:handle<0?handle:-1;
}
static OrbisBgftInitParams bgftMemory={};
static int (*bgftTerm)()=nullptr;
static void stopInstaller(){
 if(bgftMemory.heap && bgftTerm){int rc=bgftTerm();traceStage("BGFT terminate",rc);if(rc==0){free(bgftMemory.heap);bgftMemory={};}}
}
static InstallerPermissionState installerPermissions;
static bool permissionRestoreFailed=false;
struct InstallerPermissionScope {
 int slot;
 explicit InstallerPermissionScope(int s):slot(s){}
 ~InstallerPermissionScope(){
  int result=installerPermissionLeave(installerPermissions);
  traceStage("installer permissions restored",result);
  if(result!=0){permissionRestoreFailed=true;if(slot>=0){lock();bool handedOff=jobs[slot].background && jobs[slot].systemTask>=0;unlock();status(slot,handedOff?BACKGROUND:FAILED,"Permission restore failed; close and restart app",result);}}
 }
};
static int ensureBgft(){
 if(bgHandle<0)bgHandle=serviceHandle(ORBIS_SYSMODULE_INTERNAL_BGFT,"sceBgftServiceIntInit","BGFT load");
 if(bgHandle<0)return bgHandle;
 if(bgftMemory.heap)return 0;
 int(*init)(OrbisBgftInitParams*)=nullptr;sceKernelDlsym(bgHandle,"sceBgftServiceIntInit",(void**)&init);
 sceKernelDlsym(bgHandle,"sceBgftServiceIntTerm",(void**)&bgftTerm);
 if(!init || !bgftTerm)return -1;
 bgftMemory.heapSize=1024*1024;bgftMemory.heap=calloc(1,bgftMemory.heapSize);if(!bgftMemory.heap)return -1;
 int rc=init(&bgftMemory);if(rc){free(bgftMemory.heap);bgftMemory={};}return rc;
}
static void backgroundDownload(int slot){
 lock();int game=jobs[slot].game;unlock();const Game& g=gameAt(game);
 status(slot,INSTALLING,"Preparing PS4 background download");
 // Probe only the header without application cookies: BGFT cannot inherit them.
 unsigned char header[112]={};size_t got=0;
 {
  Request request;int rc=request.open(g.url,false);
  if(rc!=0){status(slot,FAILED,rc==401 || rc==403?"This link needs login; choose In-app download":"Background link check failed; try In-app mode",rc);return;}
  while(got<sizeof(header) && !interrupted(slot)){int n=sceHttpReadData(request.req,header+got,sizeof(header)-got);if(n<=0)break;got+=(size_t)n;}
 }
 if(interrupted(slot)){status(slot,FAILED,"Background handoff interrupted; no task submitted");return;}
 if(!validPackageHeader(header,got,g.id)){status(slot,FAILED,"Background link did not return this package; use In-app");return;}
 if(permissionRestoreFailed){status(slot,FAILED,"Restart Overdrive before submitting another task");return;}
 int grant=installerPermissionEnter(installerPermissions);if(grant!=0){status(slot,FAILED,"Background permission setup failed",grant);return;}
 InstallerPermissionScope scope(slot);
 int rc=ensureBgft();if(rc){status(slot,FAILED,"PS4 background service unavailable",rc);return;}
 int(*registerPkg)(OrbisBgftDownloadParam*,OrbisBgftTaskId*)=nullptr;int(*start)(OrbisBgftTaskId)=nullptr;
 sceKernelDlsym(bgHandle,"sceBgftServiceIntDebugDownloadRegisterPkg",(void**)&registerPkg);
 sceKernelDlsym(bgHandle,"sceBgftServiceDownloadStartTask",(void**)&start);
 if(!registerPkg || !start){status(slot,FAILED,"PS4 background API unavailable");return;}
 OrbisBgftDownloadParam params={};params.entitlementType=5;params.id="";params.contentUrl=g.url;params.contentExUrl="";
 params.contentName=g.title;params.iconPath=g.cover;params.skuId="";params.option=ORBIS_BGFT_TASK_OPT_DISABLE_CDN_QUERY_PARAM;
 params.playgoScenarioId="0";params.releaseDate="";params.packageType="";params.packageSubType="";
 int task=-1;rc=registerPkg(&params,&task);traceStage("BGFT web registration",rc);
 if(rc || task<0){status(slot,FAILED,(unsigned)rc==0x80990086?"Already queued on PS4; check Notifications":"PS4 rejected background download; try In-app",rc?rc:-1);return;}
 lock();jobs[slot].systemTask=task;unlock();
 // Persist ownership before starting, so reopening never submits a duplicate.
 status(slot,INSTALLING,"Registered on PS4; starting download");saveJobs();
 rc=start(task);traceStage("BGFT web start",rc);
 status(slot,BACKGROUND,rc?"PS4 could not start task; retry through Notifications":"Downloading on PS4; you can close Overdrive",rc);saveJobs();
}
static void install(int slot){
 lock();int game=jobs[slot].game;unlock();char path[160];paths(game,path,sizeof(path));
 status(slot,INSTALLING,"Rechecking package before installation");
 if(!validFile(game,path,true)){status(slot,FAILED,"Package is missing or changed");return;}
 if(permissionRestoreFailed){status(slot,FAILED,"Close and restart app before another install");return;}
 traceStage("installer permissions entering");
 int permissionResult=installerPermissionEnter(installerPermissions);
 traceStage("installer permissions entered",permissionResult);
 if(permissionResult!=0){status(slot,READY,"Installer permission setup failed; file kept",permissionResult);return;}
 InstallerPermissionScope permissionScope(slot);
 if(appHandle<0)appHandle=serviceHandle(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL,"sceAppInstUtilInitialize","AppInstUtil load");
 if(appHandle<0){status(slot,READY,"PS4 installer unavailable. Package saved in /data/pkg",appHandle);return;}
 int(*init)()=nullptr;int(*getId)(const char*,char*,int*)=nullptr;int(*exists)(const char*,int*)=nullptr;
 sceKernelDlsym(appHandle,"sceAppInstUtilInitialize",(void**)&init);
 sceKernelDlsym(appHandle,"sceAppInstUtilGetTitleIdFromPkg",(void**)&getId);sceKernelDlsym(appHandle,"sceAppInstUtilAppExists",(void**)&exists);
 if(!init || !getId || !exists){status(slot,READY,"Installer API unavailable; file kept");return;}
 int rc=0;
 if(!appInitialized){rc=init();traceStage("AppInstUtil initialize",rc);if(rc!=0){status(slot,READY,"Installer initialization failed",rc);return;}appInitialized=true;}
 char title[16]={};int isApp=0;rc=getId(path,title,&isApp);title[sizeof(title)-1]=0;traceStage("Installer package title",rc);
 if(rc!=0 || strcmp(title,gameAt(game).id)!=0){status(slot,READY,"Installer rejected package title",rc);return;}
 int installed=0;rc=exists(title,&installed);traceStage("Installer existing title check",rc);
 if(rc!=0){status(slot,READY,"Cannot check existing installation",rc);return;}
 if(installed){status(slot,INSTALLED,"Installed on this PS4");return;}
 if(bgHandle<0)bgHandle=serviceHandle(ORBIS_SYSMODULE_INTERNAL_BGFT,"sceBgftServiceIntInit","BGFT load");
 if(bgHandle<0){status(slot,READY,"Background installer unavailable; file kept",bgHandle);return;}
 int(*bgInit)(OrbisBgftInitParams*)=nullptr;
 int(*registerTask)(OrbisBgftDownloadParamEx*,OrbisBgftTaskId*)=nullptr;
 int(*startTask)(OrbisBgftTaskId)=nullptr;
 sceKernelDlsym(bgHandle,"sceBgftServiceIntInit",(void**)&bgInit);
 sceKernelDlsym(bgHandle,"sceBgftServiceIntTerm",(void**)&bgftTerm);
 sceKernelDlsym(bgHandle,"sceBgftServiceIntDownloadRegisterTaskByStorageEx",(void**)&registerTask);
 sceKernelDlsym(bgHandle,"sceBgftServiceDownloadStartTask",(void**)&startTask);
 if(!bgInit || !bgftTerm || !registerTask || !startTask){status(slot,READY,"Background installer API unavailable");return;}
 if(!bgftMemory.heap){
  bgftMemory.heapSize=1024*1024;bgftMemory.heap=calloc(1,bgftMemory.heapSize);
  if(!bgftMemory.heap){status(slot,READY,"Cannot allocate installer memory");return;}
  rc=bgInit(&bgftMemory);traceStage("BGFT initialize",rc);
  if(rc!=0){free(bgftMemory.heap);bgftMemory={};status(slot,READY,"Background installer initialization failed",rc);return;}
 }
 unsigned char header[112]={};FILE* file=fopen(path,"rb");size_t read=file?fread(header,1,sizeof(header),file):0;if(file)fclose(file);
 if(!validPackageHeader(header,read,title)){status(slot,READY,"Cannot read installer content ID");return;}
 char contentId[49]={};memcpy(contentId,header+0x40,48);
 for(size_t i=0;contentId[i];++i){char c=contentId[i];if(!((c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9') || c=='-' || c=='_')){status(slot,READY,"Invalid installer content ID");return;}}
 // BGFT runs outside the app's /data mount, so use its system-visible path.
 char systemPath[180];snprintf(systemPath,sizeof(systemPath),"/user%s",path);
 OrbisBgftDownloadParamEx params={};params.params.entitlementType=5;
 params.params.id=contentId;params.params.contentUrl=systemPath;params.params.contentName=gameAt(game).title;
 params.params.iconPath="";params.params.playgoScenarioId="0";params.params.option=ORBIS_BGFT_TASK_OPT_NONE;params.slot=0;
 // Retain registered IDs across retries in this process; never create a second task after a start failure.
 int task=taskRegistered[game]?taskIds[game]:-1;
 if(task<0){
  rc=registerTask(&params,&task);traceStage("BGFT register local package",rc);
  if(rc!=0 || task<0){status(slot,READY,"Installer registration failed; file kept",rc?rc:-1);return;}
  taskIds[game]=task;taskRegistered[game]=true;
 }
 rc=startTask(task);traceStage("BGFT start task",rc);
 status(slot,rc!=0?READY:SUBMITTED,rc!=0?"Installer start failed; file kept":"Accepted: check PS4 Notifications for completion",rc);
}
// Worker-only refresh. Installed titles survive the installer moving their PKG.
static void refreshConsoleState(bool force=false){
 if(permissionRestoreFailed)return;
 installerPermissions.storage=true;
 int grant=installerPermissionEnter(installerPermissions);traceStage("console status permissions",grant);
 if(grant!=0){installerPermissions.storage=false;return;}
 {
  InstallerPermissionScope scope(-1);
  static struct statfs fs;memset(&fs,0,sizeof(fs));uint64_t bytes=0;
  int fd=sceKernelOpen("/data/pkg",0,0),rc=fd>=0?fstatfs(fd,&fs):fd;
  if(fd>=0)sceKernelClose(fd);
  bool known=rc==0 && availableStorageBytes(fs.f_bsize,fs.f_blocks,fs.f_bavail,bytes);
  lock();diskKnown=known;if(known){diskFree=bytes;diskTotal=(uint64_t)fs.f_blocks*fs.f_bsize;}unlock();
  traceStage("storage refresh",rc);
  static bool checkedService=false;
  if((force || !checkedService) && appHandle<0){
   checkedService=true;
   appHandle=serviceHandle(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL,"sceAppInstUtilInitialize","AppInstUtil status load");
  }
  int(*init)()=nullptr;int(*exists)(const char*,int*)=nullptr;
  if(appHandle>=0){sceKernelDlsym(appHandle,"sceAppInstUtilInitialize",(void**)&init);sceKernelDlsym(appHandle,"sceAppInstUtilAppExists",(void**)&exists);}
  if(init && !appInitialized)appInitialized=init()==0;
  static uint64_t lastScan=0;
  uint64_t now=sceKernelGetProcessTime();
  if(force || !lastScan || now-lastScan>=60000000){
   static bool discovered[MAX_GAMES];memset(discovered,0,sizeof(discovered));
   bool readable=false;
   for(const char* root : {"/user/app","/mnt/ext0/user/app"}){
    DIR* dir=opendir(root);
    if(!dir){traceStage(root,-1);continue;}
    int entries=0;
    while(dirent* item=readdir(dir)){
     if(strncmp(item->d_name,"CUSA",4))continue;
     ++entries;
     for(int g=0;g<catalogCount();++g)if(!strcmp(gameAt(g).id,item->d_name))discovered[g]=true;
    }
    closedir(dir);traceStage(root,entries);readable|=entries>0;
   }
   if(!readable && !(appInitialized && exists)){
    // Some environments permit metadata lookups but restrict directory enumeration.
    for(int g=0;g<catalogCount() && !interrupted(-1);++g){
     char path[128];OrbisKernelStat info={};
     for(const char* root:{"/user/app","/mnt/ext0/user/app"}){
      snprintf(path,sizeof(path),"%s/%s/app.pkg",root,gameAt(g).id);
      if(sceKernelStat(path,&info)==0){discovered[g]=true;readable=true;break;}
     }
    }
   }
   bool anyQuery=false;
   if(appInitialized && exists)for(int g=0;g<catalogCount() && !interrupted(-1);++g){
    int present=0;if(exists(gameAt(g).id,&present)==0){anyQuery=true;discovered[g]|=present!=0;}
   }
   if(interrupted(-1))return;
   traceStage("library lookup available",readable || anyQuery);
   int matches=0;
   for(int g=0;g<catalogCount();++g)if(discovered[g])++matches;
   traceStage("live catalog matches",matches);
   static bool imported[MAX_GAMES];
   int64_t space=-1;
   FILE* snapshot=fopen("/data/overdrive-ps4/library.txt","r");
   int total=0,hits=0;
   bool valid=readLibrary(snapshot,imported,space,&total);
   if(valid)for(int i=0;i<catalogCount();++i)hits+=imported[i];
   traceStage("sync file titles",valid?total:snapshot?-1:-2);
   traceStage("sync catalog matches",hits);
   if(snapshot)fclose(snapshot);
   lock();
   syncCount=valid?total:snapshot?-1:0;
   syncMatches=hits;
   usingSnapshot=valid && !matches && hits>0;
   snapshotFree=space;
   if(usingSnapshot)memcpy(discovered,imported,sizeof(imported));
   else if(!readable && !anyQuery){
    memcpy(discovered,installedTitles,sizeof(installedTitles));
    for(const Job& job:jobs)if(job.game>=0 && job.state==INSTALLED)discovered[job.game]=true;
   }
   for(Job& job:jobs){
    if(job.game>=0 && job.state==UNVERIFIED && discovered[job.game] && (readable || anyQuery || valid)){
     job.state=INSTALLED;job.done=job.total;queueDirty=true;
     snprintf(job.message,sizeof(job.message),"%s",usingSnapshot?"Installed at last sync":"Installed on this PS4");
    }
   }
   if(memcmp(discovered,installedTitles,sizeof(installedTitles))){
    memcpy(installedTitles,discovered,sizeof(installedTitles));++installedRevision;
   }
   scanLimited=usingSnapshot || (!anyQuery && !readable);scanDone=!rescanRequested;unlock();lastScan=now;
  }
  if(appInitialized && exists)for(int i=0;i<MAX_JOBS;++i){
   lock();int game=jobs[i].game;JobState state=jobs[i].state;unlock();
   if(game<0 || state==DOWNLOADING || state==QUEUED || state==CHECKING || state==INSTALLING)continue;
   if(state==BACKGROUND){
    lock();int task=jobs[i].systemTask;unlock();
    if(task<0 || ensureBgft()!=0)continue;
    int(*progress)(OrbisBgftTaskId,OrbisBgftTaskProgress*)=nullptr;sceKernelDlsym(bgHandle,"sceBgftServiceDownloadGetProgress",(void**)&progress);
    OrbisBgftTaskProgress info={};int result=progress?progress(task,&info):-1;
    if(result!=0){status(i,BACKGROUND,"Task status unavailable; check PS4 Notifications",result);continue;}
    if(info.errorResult){status(i,BACKGROUND,"PS4 download error; manage it in Notifications",info.errorResult);continue;}
    lock();snprintf(jobs[i].message,sizeof(jobs[i].message),"PS4 background task active; see Notifications for progress");unlock();
    // AppExists can become true before a background transfer has finished.
    if(info.length==0 || info.transferred<info.length || info.localCopyPercent!=100)continue;
   }
   if(state==SUBMITTED && taskRegistered[game]){
    int(*progress)(OrbisBgftTaskId,OrbisBgftTaskProgress*)=nullptr;
    if(bgHandle>=0)sceKernelDlsym(bgHandle,"sceBgftServiceDownloadGetProgress",(void**)&progress);
    OrbisBgftTaskProgress info={};
    if(!progress || progress(taskIds[game],&info)!=0)continue;
    if(info.errorResult!=0){status(i,SUBMITTED,"PS4 installer reported an error; check Notifications",info.errorResult);continue;}
    if(info.localCopyPercent!=100){lock();snprintf(jobs[i].message,sizeof(jobs[i].message),"Installing on PS4: %u%%",(unsigned)info.localCopyPercent);unlock();continue;}
   }
   int installed=0;int result=exists(gameAt(game).id,&installed);
   if(result==0 && installed){lock();if(!installedTitles[game]){installedTitles[game]=true;++installedRevision;}if(jobs[i].game==game && jobs[i].state!=INSTALLED){jobs[i].state=INSTALLED;jobs[i].done=jobs[i].total;jobs[i].error=0;snprintf(jobs[i].message,sizeof(jobs[i].message),"Installed on this PS4");queueDirty=true;}unlock();}
  }
 }
 installerPermissions.storage=false;
}
// Only remove files owned by this app, for completed installs still in history.
static void cleanupPackages(){
 if(permissionRestoreFailed)return;
 installerPermissions.storage=true;
 int grant=installerPermissionEnter(installerPermissions);
 if(grant!=0){installerPermissions.storage=false;lock();snprintf(serviceStatus,sizeof(serviceStatus),"Cleanup unavailable: cannot check installed titles");unlock();return;}
 {
  InstallerPermissionScope scope(-1);int removed=0,failed=0;
  int(*exists)(const char*,int*)=nullptr;if(appHandle>=0)sceKernelDlsym(appHandle,"sceAppInstUtilAppExists",(void**)&exists);
  for(int i=0;exists && i<MAX_JOBS;++i){lock();int game=jobs[i].game;bool eligible=jobs[i].state==INSTALLED;unlock();
   if(game<0 || !eligible)continue;
   int present=0;if(exists(gameAt(game).id,&present)!=0 || !present)continue;
   char path[160];paths(game,path,sizeof(path));
   int fd=sceKernelOpen(path,0,0);if(fd<0)continue;sceKernelClose(fd);
   if(unlink(path)==0)++removed;else ++failed;
  }
  lock();snprintf(serviceStatus,sizeof(serviceStatus),exists?"Cleanup: %d package files removed, %d failed":"Cleanup unavailable: installer service missing",removed,failed);unlock();
 }
 installerPermissions.storage=false;
 refreshConsoleState();
}
static bool fetchArt(const char* url,bool banner,uint32_t* pixels,bool shot=false,int anchor=50){
 if(url[0]=='/' && (shot || banner)){
  FILE* file=fopen(url,"rb");if(!file)return false;
  constexpr int capBytes=12*1024*1024;
  auto bytes=(unsigned char*)malloc(capBytes);
  int len=bytes?(int)fread(bytes,1,capBytes,file):0;fclose(file);
  bool valid=len && decodeArt(bytes,len,banner,pixels,shot,anchor);
  free(bytes);return valid;
 }
 if(!url[0] || http<0 || interrupted(-1))return false;
 Request req;req.art=true;
 int rc=req.open(url);
 if(rc){if(shot)traceStage("gallery HTTP",rc);else if(banner)traceStage("landscape HTTP",rc);return false;}
 constexpr int limit=12*1024*1024;
 auto data=(unsigned char*)malloc(limit);
 if(!data)return false;
 int size=0;
 while(size<limit && !interrupted(-1)){
  int n=sceHttpReadData(req.req,data+size,limit-size>65536?65536:limit-size);
  if(n<0){if(shot)traceStage("gallery read",n);size=0;break;}
  if(!n)break;
  size+=n;
 }
 bool ok=decodeArt(data,size,banner,pixels,shot,anchor);
 if(shot && !ok && size)traceStage("gallery decode bytes",size);
 free(data);return ok;
}
static void loadCover(int game,bool banner=false,bool discover=false){
 static uint32_t pixels[App::bannerW*App::bannerH];
 const Game& g=gameAt(game);
 char cache[160];
 // Direct-mapped banner cache caps disk use at eight images.
 if(banner)snprintf(cache,sizeof(cache),"/data/overdrive-ps4/covers/stage926-%d.bin",game%8);
 else snprintf(cache,sizeof(cache),"/data/overdrive-ps4/covers/%s%s.argb",g.id,
  (!strcmp(g.id,"CUSA03041") || !strcmp(g.id,"CUSA08519"))?"-19":"");
 size_t bytes=banner?sizeof(bannerPixels):sizeof(coverPixels);
 FILE* f=fopen(cache,"rb");
 bool ok=false;
 if(f){
  char key[10]={};
  bool match=!banner || (fread(key,1,9,f)==9 && strcmp(key,g.id)==0);
  ok=match && fread(pixels,bytes,1,f)==1;
  fclose(f);
 }
 // Carousel dwell time is shorter than a CDN timeout. Show the bundled
 // feature immediately on a cache miss, then try the Store on opening details.
 if(!ok && banner && discover)ok=bundled(g.id,true,pixels);
 if(!ok){
  if(!banner)ok=bundled(g.id,false,pixels);
  bool western=!strcmp(g.id,"CUSA03041") || !strcmp(g.id,"CUSA08519");
  if(!ok && !banner && western)
   ok=fetchArt("https://cdn.cloudflare.steamstatic.com/steam/apps/1174180/library_600x900.jpg",false,pixels);
  const char* alt=altCovers[game];
  if(!ok && !banner && *alt && strcmp(alt,g.cover))ok=fetchArt(alt,false,pixels);
  if(!ok && !banner)ok=fetchArt(g.cover,false,pixels);
  if(!ok && !banner){
   // Try one different edition before falling back to landscape art.
   for(int i=0;i<catalogCount();++i){
    if(i==game || strcmp(gameAt(i).title,g.title) || strcmp(gameAt(i).publisher,g.publisher))continue;
    const char* url=*altCovers[i]?altCovers[i]:gameAt(i).cover;
    if(!*url || !strcmp(url,alt) || !strcmp(url,g.cover))continue;
    ok=fetchArt(url,false,pixels);break;
   }
   if(!ok && *g.hero)ok=fetchArt(g.hero,false,pixels);
  }
  if(!ok && banner){
   // Only use designated store artwork. Gallery stills stay in Media.
   auto storeHero=[&](int index){
    const char* url=gameAt(index).hero;
    if(!strstr(url,"image.api.playstation.com/") || strstr(url,"PREVIEW_SCREENSHOT"))return false;
    size_t length=strcspn(url,"?");
    for(int k=0;k<shotCount(index);k++){
     const char* still=shotUrl(index*10+k);
     if(length==strcspn(still,"?") && !strncmp(url,still,length))return false;
    }
    return loadStill(url,true,[&](const char* variant){
     lock();bool current=wantedBanner==game;unlock();
     return current && fetchArt(variant,true,pixels);
    },true);
   };
   ok=storeHero(game);
   for(int i=0;!ok && i<catalogCount();++i){
    const auto& other=gameAt(i);
    if(i!=game && !strcmp(g.title,other.title) && !strcmp(g.publisher,other.publisher)
        && strcmp(g.hero,other.hero))ok=storeHero(i);
   }
   lock();bool current=wantedBanner==game;unlock();
   if(!ok && current && steamArt[game]){
    char url[160];
    snprintf(url,sizeof(url),"https://cdn.cloudflare.steamstatic.com/steam/apps/%u/library_hero.jpg",steamArt[game]);
    ok=fetchArt(url,true,pixels,false,western?100:!strcmp(g.id,"CUSA13285")?15:50);
   }
  }
  if(ok){
   char temp[180];snprintf(temp,sizeof(temp),"%s.tmp",cache);
   f=fopen(temp,"wb");
   if(f){
    bool saved=(!banner || fwrite(g.id,1,9,f)==9) && fwrite(pixels,bytes,1,f)==1;
    if(fclose(f)!=0)saved=false;
    if(!saved || rename(temp,cache)!=0)unlink(temp);
   }
  }
 }
 if(banner){
  if(!ok)ok=bundled(g.id,true,pixels);
  lock();
  finishedDiscover=discover;finishedBanner=game;readyBanner=ok?game:-1;
  if(ok)memcpy(bannerPixels,pixels,bytes);
  unlock();return;
 }
 lock();finishedCover=game;coverGame=ok?game:-1;if(ok)memcpy(coverPixels,pixels,bytes);++coverRevision;
 snprintf(coverStatus,sizeof(coverStatus),"%s",ok?"Cover cached on PS4":"Cover unavailable; check connection");unlock();
}
// Exactly one artwork producer, even when thread creation fails.
static bool artStep(){
 lock();
 if(video::wanted>=0 && video::requested!=video::finished){
  int key=video::wanted;unsigned task=video::requested;unlock();video::run(task,key);return true;
 }
 if(localPending){unlock();processLocal();return true;}
 if(logoutPending){unlock();processLogout();return true;}
 if(loginPending){unlock();processLogin();return true;}
 int thumb=wantedThumb!=finishedThumb?wantedThumb:-1;
 int shot=wantedShot!=finishedShot?wantedShot:-1;
 int cg=wantedCover!=finishedCover?wantedCover:-1;
 bool discover=discoverBanner;
 int bg=(wantedBanner!=finishedBanner || (finishedDiscover && !discover))?wantedBanner:-1;
 unlock();
 if(shot>=0 || (thumb>=0 && bg<0)){
  static uint32_t decoded[WIDTH*HEIGHT];
  bool full=shot>=0;
  int key=full?shot:thumb;
  const char* url=shotUrl(key);
  bool ok=loadStill(url,full,[&](const char* variant){
   if(interrupted(-1))return false;
   return fetchArt(variant,false,decoded,true);
  });
  if(!ok && !interrupted(-1)){
   traceStage(strstr(url,"/steam/apps/")?"gallery Steam key":strstr(url,"igdb.com/")?"gallery IGDB key":"gallery PS/local key",key);
  }
  lock();
  if(full){
   finishedShot=key;shotOk=ok;
   if(ok)memcpy(shotPixels,decoded,sizeof(decoded));
  }else{
   finishedThumb=key;thumbOk=ok;
   if(ok)thumbnail(thumbPixels,decoded);
  }
  unlock();
 }else if(bg>=0)loadCover(bg,true,discover);
 else if(cg>=0){loadCover(cg);
 }else return false;
 return true;
}
static void* artWorker(void*){
 while(!interrupted(-1))if(!artStep())sceKernelUsleep(20000);
 return nullptr;
}
static void* worker(void*){
 traceStage("worker entered");
 bool available=accountSave.init();
 int saved=available?accountSave.run(AccountSave::Read):-2;
 int local=0;
 if(accountSave.user>=0){
  snprintf(profileDir,sizeof(profileDir),"/data/overdrive-ps4/profile-%08X",(unsigned)accountSave.user);
  struct stat info={};
  if(!stat(profileDir,&info) && S_ISDIR(info.st_mode))
   local=SessionFile(profileDir).read(verified,sizeof(verified),sessionInput,sizeof(sessionInput));
 }
 // A legacy file alongside a profile save must not silently sign the user
 // back in after they clear the profile. Include both in the confirmation.
 int legacy=0;
 if(!local && (saved==0 || saved==-2))legacy=readLegacySession();
 else if(FILE* old=fopen(legacyPath,"rb")){legacy=2;fclose(old);}
 lock();
 accountReady=true;saveAvailable=saved!=-2;savePresent=saved==1 || saved==-1;
 if(saved==1){memcpy(accountSession,archiveSession,sizeof(accountSession));authMessage="Saved Archive.org session restored.";}
 if(saved==-1)authMessage="Saved session unreadable. Sign out to clear it.";
 if(saved==-2)authMessage="PS4 Save Data unavailable. New sign-ins last for this launch.";
 localPresent=local!=0;
 if(local==1 && saved!=1){
  memcpy(accountSession,verified,sizeof(verified));authMessage="Local session restored. Sign out to delete it.";
 }else if(local<0 && saved!=1)authMessage="Local session unreadable. Select Clear saved session.";
 clearSecret(verified,sizeof(verified));
 legacySession=legacy!=0;
 if(legacy==1){memcpy(accountSession,archiveSession,sizeof(accountSession));authMessage="Session file loaded. Sign out to delete it.";}
 if(legacy<0)authMessage="Saved session is invalid. Remove it to sign in.";
 clearSecret(archiveSession,sizeof(archiveSession));unlock();
 restoreJobs();refreshConsoleState();traceStage("queue restored");lock();restored=true;unlock();bool net=initHttp();lock();snprintf(serviceStatus,sizeof(serviceStatus),"%s",net?"Network ready":"Network initialization failed; offline library available");unlock();
 OrbisPthreadAttr attr;
 bool separate=false;
 if(!scePthreadAttrInit(&attr)){
  if(!scePthreadAttrSetstacksize(&attr,2*1024*1024))
   separate=scePthreadCreate(&artThread,&attr,artWorker,nullptr,"od-art")==0;
  scePthreadAttrDestroy(&attr);
 }
 traceStage("independent artwork worker",separate);
 unsigned idleTicks=0;
 while(!interrupted(-1)){
  if(feeds::service())continue;
  lock();bool refresh=rescanRequested;rescanRequested=false;unlock();
  if(refresh){refreshConsoleState(true);idleTicks=0;}
  lock();bool clean=cleanupRequested;cleanupRequested=false;unlock();if(clean){cleanupPackages();continue;}
  int cleanup=-1;lock();for(int i=0;i<catalogCount();++i)if(clearPartial[i]){cleanup=i;clearPartial[i]=false;break;}unlock();
  if(cleanup>=0){char path[160];paths(cleanup,path,sizeof(path),true);unlink(path);continue;}
  lock();bool persist=queueDirty;queueDirty=false;unlock();if(persist)saveJobs();
  int slot=-1;bool doInstall=false;
  lock();for(int i=0;i<MAX_JOBS;++i)if(installRequest[i]){slot=i;doInstall=true;installRequest[i]=false;break;}
  if(slot<0)for(int i=0;i<MAX_JOBS;++i)if(jobs[i].state==QUEUED){slot=i;break;}
  unlock();
  if(slot>=0){lock();serviceBusy[slot]=true;bool background=jobs[slot].background;unlock();saveJobs();if(doInstall)install(slot);else if(net && background)backgroundDownload(slot);else if(net)download(slot);else status(slot,FAILED,"Network unavailable; restart app to retry");lock();serviceBusy[slot]=false;unlock();saveJobs();refreshConsoleState();idleTicks=0;}
  else if(separate || !artStep()){sceKernelUsleep(50000);if(++idleTicks>=100){refreshConsoleState();idleTicks=0;}}
 }
 if(separate)scePthreadJoin(artThread,nullptr);
 if(localPending)processLocal();
 if(logoutPending)processLogout();
 if(http>=0)sceHttpTerm(http);if(ssl>=0)sslTerm(ssl);if(pool>=0)sceNetPoolDestroy(pool);
 return nullptr;
}
bool servicesStart(){
 mkdir("/data/overdrive-ps4",0777);mkdir("/data/overdrive-ps4/covers",0777);mkdir("/data/pkg",0777);
 feeds::restore();
 const char* media="/data/overdrive-ps4/media";
 mkdir(media,0755);
 if(DIR* dir=opendir(media)){
  while(auto entry=readdir(dir))indexLocalMedia(media,entry->d_name);
  closedir(dir);
 }
 if(scePthreadMutexInit(&mutex,nullptr,"od-services")!=0)return false;
 OrbisPthreadAttr attr;
 int rc=scePthreadAttrInit(&attr);
 if(rc!=0){scePthreadMutexDestroy(&mutex);return false;}
 // Do not depend on the platform's default stack size. HTTP, libc and image
 // decoder calls need additional stack beyond our own small worker frame.
 rc=scePthreadAttrSetstacksize(&attr,2*1024*1024);
 if(rc==0)rc=scePthreadCreate(&thread,&attr,worker,nullptr,"od-services");
 scePthreadAttrDestroy(&attr);
 started=rc==0;if(!started)scePthreadMutexDestroy(&mutex);return started;
}
void servicesTick(App& a){
 if(!started){
  if(a.sources.request){a.sources.request=SRC_NONE;strcpy(a.sources.message,"Service unavailable. Restart the app.");}
  if(a.playing){a.playing=false;a.videoMessage="Media service unavailable. Use the QR option.";}
  if(a.submitLogin || a.signOut){
   a.submitLogin=a.signOut=false;clearSecret(a.email,sizeof(a.email));clearSecret(a.password,sizeof(a.password));
   snprintf(a.accountMessage,sizeof(a.accountMessage),"Account service unavailable. Restart Overdrive.");
  }
  a.installedScanDone=true;a.scanLimited=true;snprintf(a.notice,sizeof(a.notice),"Background services unavailable");a.action=NO_ACTION;return;}
 companion::tick(a);
 feeds::tick(a);
 static bool favoritesLoaded=false;
 if(!favoritesLoaded){
  FILE* f=fopen("/data/overdrive-ps4/favorites.txt","r");
  if(f){char id[64];while(fgets(id,sizeof(id),f)){id[strcspn(id,"\r\n")]=0;
   for(int i=0;i<catalogCount();++i)if(strcmp(gameAt(i).id,id)==0)a.favorites[i]=true;}fclose(f);}
  a.grid=true;FILE* view=fopen("/data/overdrive-ps4/view.txt","r");if(view){int mode=fgetc(view);if(mode=='0' || mode=='1')a.grid=mode=='1';fclose(view);}
  FILE* settings=fopen("/data/overdrive-ps4/settings.txt","r");if(settings){
   int sort,bg,g,r,av,fav;
   int fields=fscanf(settings,"%d %d %d %d %d %d",&sort,&bg,&g,&r,&av,&fav);
   fclose(settings);
   if(fields>=1 && unsigned(sort)<6)a.sort=sort;
   if(fields>=2 && unsigned(bg)<2)a.backgroundDownload=bg==1;
   if(fields==6 && unsigned(g)<12 && unsigned(r)<6 && unsigned(av)<2 && unsigned(fav)<2){
    a.savedGenre=g;a.savedRegion=r;a.savedAvailability=av;a.savedFavorites=fav;
    if(!a.discover)a.restoreFilters();
   }
  }
  rebuildResults(a);favoritesLoaded=true;
 }
 if(a.favoritesDirty){
  bool ok=false;FILE* f=fopen("/data/overdrive-ps4/favorites.tmp","w");
  if(f){ok=true;for(int i=0;i<catalogCount();++i)if(a.favorites[i] && fprintf(f,"%s\n",gameAt(i).id)<0)ok=false;
   if(fclose(f)!=0)ok=false;if(ok)ok=rename("/data/overdrive-ps4/favorites.tmp","/data/overdrive-ps4/favorites.txt")==0;}
  a.favoritesDirty=false;
  if(!ok){lock();snprintf(serviceStatus,sizeof(serviceStatus),"Could not save favorites to disk");unlock();}
 }
 if(a.settingsDirty){
  bool ok=false;FILE* f=fopen("/data/overdrive-ps4/settings.tmp","w");if(f){ok=fprintf(f,"%d %d %d %d %d %d\n",a.sort,int(a.backgroundDownload),a.savedGenre,a.savedRegion,a.savedAvailability,int(a.savedFavorites))>0;if(fclose(f)!=0)ok=false;if(ok)ok=rename("/data/overdrive-ps4/settings.tmp","/data/overdrive-ps4/settings.txt")==0;}
  a.settingsDirty=false;if(!ok){lock();snprintf(serviceStatus,sizeof(serviceStatus),"Could not save settings");unlock();}
 }
 if(a.viewDirty){
  bool ok=false;FILE* f=fopen("/data/overdrive-ps4/view.tmp","w");if(f){ok=fputc(a.grid?'1':'0',f)!=EOF;if(fclose(f)!=0)ok=false;
   if(ok)ok=rename("/data/overdrive-ps4/view.tmp","/data/overdrive-ps4/view.txt")==0;}
  a.viewDirty=false;if(!ok){lock();snprintf(serviceStatus,sizeof(serviceStatus),"Could not save preferred view");unlock();}
 }
 static int previewGame=-1,previewTicks=0;
 int current=a.queue?a.jobs[a.jobSelected].game:selectedGame(a);
 if(current!=previewGame){previewGame=current;previewTicks=0;}else if(previewTicks<20)++previewTicks;
 lock();
 accountTick(a);
 video::tick(a);
 if(a.retryImage){
  a.retryImage=false;
  for(int i=0;i<10;++i)if(a.thumbState[i]<0)a.thumbState[i]=0;
  finishedThumb=finishedShot=-1;
 }
 if(a.rescan){a.rescan=false;rescanRequested=true;scanDone=false;}
 bool visible=!a.settings && !a.queue && !a.filters && !a.confirm;
 bool home=visible && a.discover && !a.details;
 bool detail=visible && a.details && current>=0;
 discoverBanner=home;
 wantedBanner=((home && a.shelf<0) || (detail && !a.fullscreen))?current:-1;
 wantedThumb=-1;
 if(!detail || a.thumbGame!=current){
  a.thumbGame=detail?current:-1;
  memset(a.thumbState,0,sizeof(a.thumbState));
  finishedThumb=finishedShot=a.loadedShot=-1;
 }
 if(detail && !a.showInfo && !a.fullscreen && a.clip<0){
  if(finishedThumb>=0 && finishedThumb/10==current){
   int i=finishedThumb%10;
   if(!a.thumbState[i]){
    if(thumbOk){memcpy(a.thumbs[i],thumbPixels,sizeof(thumbPixels));a.thumbState[i]=1;}
    else dropStill(a,current,i);
   }
  }
  int count=gallerySize(a,current),first=galleryStart(a.shot,count);
  for(int i=first;i<count && i<first+5;++i){
   int slot=gallerySlot(a,current,i);
   if(slot>=0 && !a.thumbState[slot] && (wantedThumb<0 || i==a.shot))wantedThumb=current*10+slot;
  }
 }
 int slot=detail && a.fullscreen?gallerySlot(a,current,a.shot):-1;
 wantedShot=slot>=0?current*10+slot:-1;
 if(wantedShot>=0 && finishedShot==wantedShot){
  if(shotOk && a.loadedShot!=finishedShot){
   if(!a.thumbState[slot]){thumbnail(a.thumbs[slot],shotPixels);a.thumbState[slot]=1;}
   memcpy(a.screenshot,shotPixels,sizeof(shotPixels));a.loadedShot=finishedShot;
  }else if(!shotOk){
   dropStill(a,current,slot);
   finishedShot=wantedShot=-1;
  }
 }
 static bool lastDiscover=false;
 if(a.bannerGame!=readyBanner || lastDiscover!=finishedDiscover){lastDiscover=finishedDiscover;a.bannerGame=readyBanner;if(readyBanner>=0)memcpy(a.banner,bannerPixels,sizeof(bannerPixels));}
 wantedCover=-1;
 if(a.queue || detail)wantedCover=detail && (a.fullscreen || readyBanner==current)?-1:current;
 else if(visible && a.count && previewTicks>=3){
  if(a.grid || home || a.search){
   int start=a.selected/6*6,slots=home?12:6;
   // Prioritize the five visible feature covers over the shelf below.
   for(int step=0;step<slots;++step){
    int i=home && a.shelf<0?(step+6)%12:step;
    int id=home?discoveryTile(a,i):(start+i<a.count?a.matches[start+i]:-1);
    if(id<0)continue;
    if(id==finishedCover && a.tileIds[i]!=id){
     a.tileIds[i]=id;a.tileReady[i]=coverGame==id;
     if(a.tileReady[i])memcpy(a.tiles[i],coverPixels,sizeof(coverPixels));
    }
    if(a.tileIds[i]!=id && (wantedCover<0 || id==current))wantedCover=id;
   }
  }else wantedCover=current;
 }
 if(a.action==CLEAN_PACKAGES){cleanupRequested=true;snprintf(serviceStatus,sizeof(serviceStatus),"Cleanup queued; waiting for active work to finish");a.action=NO_ACTION;}
 if(a.action!=NO_ACTION && !restored){snprintf(serviceStatus,sizeof(serviceStatus),"Restoring downloads; please try again shortly");a.action=NO_ACTION;}
 if(a.action!=NO_ACTION){int slot=-1;for(int i=0;i<MAX_JOBS;++i)if(jobs[i].game==a.actionGame)slot=i;
  if(a.action==ADD_DOWNLOAD || a.action==ADD_BACKGROUND){
   if(slot<0)for(int i=0;i<MAX_JOBS;++i)if(jobs[i].state==EMPTY || jobs[i].state==CANCELLED || jobs[i].state==FAILED || jobs[i].state==INSTALLED){slot=i;break;}
   if(slot>=0 && !serviceBusy[slot] && jobs[slot].state!=DOWNLOADING && jobs[slot].state!=CHECKING && jobs[slot].state!=INSTALLING && jobs[slot].state!=READY && jobs[slot].state!=BACKGROUND && jobs[slot].state!=UNVERIFIED && jobs[slot].state!=SUBMITTED){
    jobs[slot]=Job{};jobs[slot].background=a.action==ADD_BACKGROUND;jobs[slot].game=a.actionGame;jobs[slot].total=gameAt(a.actionGame).size;jobs[slot].state=QUEUED;cancel[slot]=false;pauseJob[slot]=false;queueDirty=true;a.jobSelected=slot;
   }else if(slot<0)snprintf(serviceStatus,sizeof(serviceStatus),"Queue full: finish or cancel an existing download");
  }else if(slot>=0 && !serviceBusy[slot] && a.action==REMOVE_DOWNLOAD){JobState state=jobs[slot].state;
   if(state==READY || state==FAILED || state==CANCELLED || state==INSTALLED || state==PAUSED || state==BACKGROUND || state==UNVERIFIED){if(!jobs[slot].background && state!=UNVERIFIED)clearPartial[jobs[slot].game]=true;jobs[slot]=Job{};cancel[slot]=false;pauseJob[slot]=false;installRequest[slot]=false;queueDirty=true;}
  }else if(slot>=0 && a.action==PAUSE_DOWNLOAD){pauseJob[slot]=true;if(jobs[slot].state==QUEUED)jobs[slot].state=PAUSED;queueDirty=true;
  }else if(slot>=0 && a.action==CANCEL_DOWNLOAD){cancel[slot]=true;if(jobs[slot].state==QUEUED)jobs[slot].state=CANCELLED;}
  else if(slot>=0 && a.action==INSTALL_PACKAGE && jobs[slot].state==READY){installRequest[slot]=true;jobs[slot].state=INSTALLING;}
  a.action=NO_ACTION;
 }
 static unsigned seenRevision=0;
 bool installedChanged=seenRevision!=installedRevision;
 if(!a.installedOnly || (!a.details && !a.confirm))seenRevision=installedRevision;
 memcpy(a.installed,installedTitles,sizeof(installedTitles));a.installedScanDone=scanDone;a.scanLimited=scanLimited;
 if(installedChanged && a.installedOnly && !a.details && !a.confirm){int selected=selectedGame(a);rebuildResults(a);for(int i=0;i<a.count;++i)if(a.matches[i]==selected)a.selected=i;}
 a.snapshot=usingSnapshot;a.syncCount=syncCount;a.syncMatches=syncMatches;
 a.spaceSnapshot=!diskKnown && snapshotFree>=0;
 a.storageKnown=diskKnown || a.spaceSnapshot;
 a.storageFree=a.spaceSnapshot?(uint64_t)snapshotFree:diskFree;
 a.storageTotal=diskTotal;
 if(completion>=0){a.completedGame=completion;a.completedUs=9500000;completion=-1;}
 memcpy(a.jobs,jobs,sizeof(jobs));snprintf(a.notice,sizeof(a.notice),"%s",serviceStatus);
 if(a.details && selectedGame(a)!=finishedCover)snprintf(a.coverStatus,sizeof(a.coverStatus),"Loading cover");
 else snprintf(a.coverStatus,sizeof(a.coverStatus),"%s",coverStatus);
 if(a.coverRevision!=coverRevision){a.coverRevision=coverRevision;a.coverGame=coverGame;memcpy(a.cover,coverPixels,sizeof(coverPixels));snprintf(a.coverStatus,sizeof(a.coverStatus),"%s",coverStatus);}
 unlock();
}
void servicesStop(){
 companion::closePair();
 if(!started)return;lock();stopping=true;if(activeRequest>=0)sceHttpAbortRequest(activeRequest);if(artRequest>=0)sceHttpAbortRequest(artRequest);unlock();
 scePthreadJoin(thread,nullptr);scrubLogin();clearSecret(accountSession,sizeof(accountSession));stopInstaller();saveJobs();scePthreadMutexDestroy(&mutex);started=false;
}
