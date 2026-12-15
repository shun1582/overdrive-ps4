// Optional PS4 AVPlayer interface, loaded only on an explicit trailer request.
#include <orbis/AudioOut.h>
#include "video_pixels.h"
namespace video {
struct Init {
 void* object;
 void* (*alloc)(void*,uint32_t,uint32_t);
 void (*release)(void*,void*);
 void* (*texture)(void*,uint32_t,uint32_t);
 void (*unmap)(void*,void*);
 void* files[5];void* events[2];
 int debug,priority,buffers;bool start;char reserved[3];const char* language;
};
struct Frame {
 unsigned char* pixels;uint64_t reserved,stamp;
 union {
  struct {int w,h;float aspect;char lang[4];uint32_t fps,left,right,top,bottom,pitch;unsigned char depth,chroma,full;} image;
  struct {uint16_t channels,pad;uint32_t rate,size;} sound;
  char padding[80];
 };
};
static_assert(sizeof(Init)==120 && sizeof(Frame)==104,"AVPlayer ABI");
struct Page {void* address;size_t size;off_t offset;};
static void* allocate(void*,uint32_t alignment,uint32_t bytes){
 if(alignment<16)alignment=16;
 if((alignment&(alignment-1)) || alignment>4194304 || bytes>134217728)return nullptr;
 void* base=malloc((size_t)bytes+alignment+sizeof(void*));if(!base)return nullptr;
 auto result=(void**)(((uintptr_t)base+sizeof(void*)+alignment-1)&~(uintptr_t)(alignment-1));
 result[-1]=base;return result;
}
static void release(void*,void* p){if(p)free(((void**)p)[-1]);}
static void* texture(void*,uint32_t align,uint32_t bytes){
 if(align<16384)align=16384;
 if(!bytes || bytes>67108864 || align>4194304 || (align&(align-1)))return nullptr;
 size_t size=(bytes+align+16383)&~size_t(16383);
 off_t offset=0;void* base=nullptr;
 if(sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),size,align,3,&offset)<0)return nullptr;
 if(sceKernelMapDirectMemory(&base,size,0x33,0,offset,align)<0){sceKernelReleaseDirectMemory(offset,size);return nullptr;}
 auto out=(Page*)((char*)base+align);out[-1]={base,size,offset};return out;
}
static void unmap(void*,void* p){
 if(!p)return;
 Page page=((Page*)p)[-1];
 sceKernelMunmap(page.address,page.size);sceKernelReleaseDirectMemory(page.offset,page.size);
}
template<class T> static bool resolve(T& fn,const char* name){
 static OrbisKernelModule handles[256];size_t count=0;
 if(sceKernelGetModuleList(handles,256,&count)!=0)return false;
 for(size_t i=0;i<count && i<256;++i)
  if(!sceKernelDlsym(handles[i],name,(void**)&fn) && fn)return true;
 fn=nullptr;return false;
}
static void* (*init)(Init*);
static int (*source)(void*,const char*);
static int (*closePlayer)(void*);
static int (*stop)(void*);
static int (*pausePlayer)(void*);
static int (*resumePlayer)(void*);
static int (*jump)(void*,uint64_t);
static bool (*active)(void*);
static bool (*frame)(void*,Frame*);
static bool (*audio)(void*,Frame*);
static decltype(&sceAudioOutInit) audioInit;
static decltype(&sceAudioOutOpen) audioOpen;
static decltype(&sceAudioOutOutput) output;
static decltype(&sceAudioOutClose) audioClose;
static bool bind(){
 static bool ready=false;if(ready)return true;
 sceSysmoduleLoadModule(ORBIS_SYSMODULE_AV_PLAYER);
 sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_AUDIOOUT);
 if(resolve(audioInit,"sceAudioOutInit") && resolve(audioOpen,"sceAudioOutOpen") &&
    resolve(output,"sceAudioOutOutput") && resolve(audioClose,"sceAudioOutClose"))audioInit();
 else audioOpen=nullptr;
 resolve(pausePlayer,"sceAvPlayerPause");resolve(resumePlayer,"sceAvPlayerResume");
 resolve(jump,"sceAvPlayerJumpToTime");
 ready=resolve(init,"sceAvPlayerInit") && resolve(source,"sceAvPlayerAddSource") &&
  resolve(closePlayer,"sceAvPlayerClose") && resolve(stop,"sceAvPlayerStop") &&
  resolve(active,"sceAvPlayerIsActive") && resolve(frame,"sceAvPlayerGetVideoDataEx") &&
  resolve(audio,"sceAvPlayerGetAudioData");
 return ready;
}
static unsigned requested=0,finished=0,revision=0;
// The UI retains the displayed slot through render. Only the worker writes
// the third slot. A new frame can replace a pending one without blocking.
static int wanted=-1,displayed=0,pending=1,writing=2;
static uint32_t frames[3][WIDTH*HEIGHT];
static bool wantPause=false,silent=false,pauseRejected=false;
static unsigned stamp=0;
static int seek=0;
static const char* warning="";
static int16_t queue[4][2048];
static int head=0,queued=0,port=-1;
static bool drain=false;
static void* audioThread(void*){
 static int16_t block[2048];
 for(;;){
  lock();bool quit=drain,ready=queued>0 && !wantPause;
  if(ready){
   if(silent)memset(block,0,sizeof(block));else memcpy(block,queue[head],sizeof(block));
   head=(head+1)%4;--queued;
  }
  unlock();
  if(quit)break;
  if(ready)output(port,block);else sceKernelUsleep(1000);
 }
 return nullptr;
}
static unsigned downloaded=0;
static const char* result="";
static bool current(unsigned task){
 lock();bool ok=!stopping && requested==task;unlock();return ok;
}
static constexpr const char* path="/data/overdrive-ps4/trailer.mp4";
static bool fetch(unsigned task,const char* url){
 Request request;request.art=true;
 if(request.open(url)!=0)return false;
 FILE* f=fopen(path,"wb");if(!f)return false;
 static unsigned char buffer[65536];
 unsigned size=0;bool ok=false;
 while(current(task) && size<180*1024*1024){
  int got=sceHttpReadData(request.req,buffer,sizeof(buffer));
  if(got<=0){ok=got==0 && size>1024;break;}
  if(fwrite(buffer,1,got,f)!=(size_t)got)break;
  size+=got;lock();downloaded=size;unlock();
 }
 if(fclose(f)!=0)ok=false;
 if(!ok)return false;
 f=fopen(path,"rb");if(!f)return false;
 unsigned char header[12];ok=fread(header,1,12,f)==12 && !memcmp(header+4,"ftyp",4);
 fclose(f);return ok;
}
static const char* play(unsigned task,int key){
 if(!bind())return "PS4 video player unavailable. Use the QR option.";
 char url[512];const char* id=movieId(key);
 if(!id)return "Trailer unavailable.";
 bool local=id[0]=='/';
 if(!local && http<0)return "Trailer unavailable offline.";
 if(!local && !strncmp(id,"https://",8)){
  if(!fetch(task,id))return "Trailer unavailable. Try the QR option.";
 }else if(!local){
 snprintf(url,sizeof(url),"https://cdn.cloudflare.steamstatic.com/steam/apps/%s/movie480.mp4",id);
 if(!fetch(task,url)){
  if(!current(task))return "";
  snprintf(url,sizeof(url),"https://cdn.akamai.steamstatic.com/steam/apps/%s/movie480.mp4",id);
  if(!fetch(task,url))return "Video unavailable. Try another trailer or the QR option.";
 }
 }
 if(!current(task))return "";
 Init cfg={};cfg.alloc=allocate;cfg.release=release;cfg.texture=texture;cfg.unmap=unmap;
 cfg.priority=160;cfg.buffers=3;cfg.start=true;cfg.language="eng";
 void* player=init(&cfg);if(!player)return "PS4 player initialization failed.";
 bool shown=false;
 if(source(player,local?id:path)>=0){
  port=audioOpen?audioOpen(0xff,ORBIS_AUDIO_OUT_PORT_TYPE_MAIN,0,1024,48000,ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO):-1;
  OrbisPthread soundThread;
  head=queued=0;drain=false;
  bool threaded=port>=0 && scePthreadCreate(&soundThread,nullptr,audioThread,nullptr,"od-pcm")==0;
  uint64_t last=sceKernelGetProcessTime(),started=last;
  static int16_t pcm[2048];unsigned used=0,phase=0,frameCount=0;
  bool paused=false;
  while(current(task) && sceKernelGetProcessTime()-last<12000000){
   lock();bool requestedPause=wantPause;int delta=seek;seek=0;bool room=queued<3;unlock();
   if(requestedPause!=paused){
    if(pausePlayer && resumePlayer && (requestedPause?pausePlayer:resumePlayer)(player)>=0)paused=requestedPause;
    else {lock();pauseRejected=true;wantPause=paused;warning="Pause unavailable";unlock();}
   }
   if(delta){
    int64_t target=delta==-999?0:(int64_t)stamp+delta*1000;
    if(jump && jump(player,(uint64_t)(target>0?target:0))>=0){
     lock();head=queued=0;unlock();used=phase=0;last=sceKernelGetProcessTime();
    }else{lock();warning="Seek unavailable";unlock();}
   }
   if(paused){last=sceKernelGetProcessTime();sceKernelUsleep(5000);continue;}
   Frame v={},a={};
   bool got=frame(player,&v);
   if(got){
    auto info=v.image;
    if(!videoPixels(frames[writing],v.pixels,info.w,info.h,info.pitch,info.full))break;
    lock();
    if(requested==task){
     int swap=writing;writing=pending;pending=swap;
     stamp=(unsigned)v.stamp;++revision;
    }
    unlock();
    last=sceKernelGetProcessTime();shown=true;++frameCount;
   }else if(shown && !active(player))break;
   if(room && audio(player,&a) && threaded && a.pixels && a.sound.channels==2 &&
      a.sound.size<=65536 && (a.sound.rate==48000 || a.sound.rate==44100)){
    auto samples=(const int16_t*)a.pixels;
    for(unsigned i=0;i<a.sound.size/4;++i){
     phase+=48000;
     while(phase>=a.sound.rate){
      phase-=a.sound.rate;pcm[used++]=samples[i*2];pcm[used++]=samples[i*2+1];
      if(used==2048){
       lock();
       if(queued<4){memcpy(queue[(head+queued)%4],pcm,sizeof(pcm));++queued;}
       unlock();used=0;
      }
     }
    }
   }
   if(!got)sceKernelUsleep(1000);
  }
  if(threaded){lock();drain=true;unlock();scePthreadJoin(soundThread,nullptr);}
  traceStage("Trailer decoded frames",(int)frameCount);
  traceStage("Trailer elapsed ms",(int)((sceKernelGetProcessTime()-started)/1000));
  if(port>=0)audioClose(port);
  stop(player);
 }
 closePlayer(player);
 return shown?"Trailer ended. Press X to replay.":"Video format unavailable. Try the QR option.";
}
static void run(unsigned task,int key){
 const char* msg=play(task,key);
 unlink(path);
 lock();if(requested==task){finished=task;result=msg;}unlock();
}
static void tick(App& a){
 static unsigned seen=0;
 int target=a.playing?selectedGame(a)*3+a.clip:-1;
 if(target!=wanted){
  wanted=target;++requested;downloaded=0;seen=revision;a.videoReady=false;
  seek=0;wantPause=pauseRejected=false;a.paused=false;a.jumpSeconds=0;
  a.movieFrame=nullptr;a.positionMs=0;a.showControls=3500000;warning="";

 }
 if(target<0)return;
 if(pauseRejected){a.paused=wantPause;pauseRejected=false;}
 wantPause=a.paused;silent=a.muted;
 if(a.jumpSeconds){seek=a.jumpSeconds;a.jumpSeconds=0;warning="";}
 a.videoMessage=warning;
 a.videoBytes=downloaded;
 if(finished==requested){a.playing=false;a.videoReady=false;a.videoMessage=result;wanted=-1;return;}
 if(seen!=revision){
  int swap=pending;pending=displayed;displayed=swap;
  a.movieFrame=frames[displayed];a.positionMs=stamp;seen=revision;a.videoReady=true;
 }
}
}
