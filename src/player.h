// Optional PS4 AVPlayer interface, loaded only on an explicit trailer request.
#include <orbis/AudioOut.h>
#include "video_pixels.h"
#include "pcm_queue.h"
#include "stream_window.h"
namespace video {
struct Init {
 void* object;
 void* (*alloc)(void*,uint32_t,uint32_t);
 void (*release)(void*,void*);
 void* (*texture)(void*,uint32_t,uint32_t);
 void (*unmap)(void*,void*);
 void* fileObject;
 int (*openFile)(void*,const char*);
 int (*closeFile)(void*);
 int (*readFile)(void*,unsigned char*,uint64_t,uint32_t);
 uint64_t (*fileSize)(void*);
 void* events[2];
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
static unsigned stamp=0,frameWidth=0,frameHeight=0;
static int seek=0;
static const char* warning="";
static PcmQueue pcmQueue;
static int port=-1;
static bool drain=false,finishAudio=false;
static void* audioThread(void*){
 static int16_t block[2048];
 for(;;){
  lock();
  bool quit=drain || (finishAudio && !pcmQueue.count);
  bool ready=!quit && (!wantPause || finishAudio) && pcmQueue.pop(block,silent,finishAudio);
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
// AVPlayer pulls MP4 bytes from the CDN on demand. No temporary file.
struct Remote {
 Request connection;
 const char* url;
 unsigned task;
 uint64_t next=0;
 bool busy=false;
 // The decoder callback has a platform-owned stack. Keep all HTTP operations
 // on one large-stack worker, including the first request and cleanup.
 OrbisPthread io;
 bool started=false,failed=false;
 int state=0,answer=0;
 unsigned char* dest=nullptr;
 uint64_t offset=0;
 unsigned amount=0;
 static void* worker(void* opaque){
  auto& r=*(Remote*)opaque;
  for(;;){
   int cmd=__atomic_load_n(&r.state,__ATOMIC_ACQUIRE);
   if(cmd==3)break;
   if(!cmd){sceKernelUsleep(500);continue;}
   r.answer=cmd==1?(r.connect(0)?1:-1):r.pull(r.offset,r.dest,r.amount);
   if(r.answer<=0)r.failed=true;
   __atomic_store_n(&r.state,0,__ATOMIC_RELEASE);
  }
  r.connection.reset();
  return nullptr;
 }
 int dispatch(int cmd,uint64_t pos=0,unsigned char* data=nullptr,unsigned n=0){
  if(failed || !current(task))return -1;
  offset=pos;dest=data;amount=n;
  __atomic_store_n(&state,cmd,__ATOMIC_RELEASE);
  while(__atomic_load_n(&state,__ATOMIC_ACQUIRE))sceKernelUsleep(250);
  return answer;
 }
 ~Remote(){
  if(started){__atomic_store_n(&state,3,__ATOMIC_RELEASE);scePthreadJoin(io,nullptr);}
 }
 static StreamWindow window;
 static unsigned char prefix[131072];
 unsigned cached=0;
 Remote(const char* src,unsigned t):url(src),task(t){connection.art=true;}
 bool connect(uint64_t pos){
  connection.reset();
  if(!current(task))return false;
  int rc=connection.open(url,false,pos,window.length);
  if(rc){traceStage("Trailer HTTP",rc);return false;}
  if(!pos){
   int type=0;size_t size=0;
   if(sceHttpGetResponseContentLength(connection.req,&type,&size)<0 || size<12 ||
      (window.length && window.length!=size)){traceStage("Trailer length unavailable",type);return false;}
   window.length=size;
  }
  next=pos;return true;
 }
 int pull(uint64_t pos,unsigned char* out,unsigned len){
  for(int attempt=0;attempt<2 && current(task);++attempt){
   if((attempt || pos!=next || connection.req<0) && !connect(pos))continue;
   int n=sceHttpReadData(connection.req,out,len);
   if(n>0){next+=n;lock();downloaded+=n;unlock();return n;}
   traceStage("Trailer read",n);
  }
  return -1;
 }
 static int read(void* obj,unsigned char* out,uint64_t pos,uint32_t len){
  auto& r=*(Remote*)obj;
  while(__atomic_test_and_set(&r.busy,__ATOMIC_ACQUIRE))sceKernelUsleep(500);
  if(out && pos<r.cached && len<=r.cached-pos){
   memcpy(out,prefix+pos,len);
   __atomic_clear(&r.busy,__ATOMIC_RELEASE);
   return (int)len;
  }
  int n=current(r.task)?window.read(out,pos,len,[&](uint64_t off,unsigned char* buf,unsigned size){
   return r.dispatch(2,off,buf,size);
  }):-1;
  __atomic_clear(&r.busy,__ATOMIC_RELEASE);
  return n;
 }
 bool prepare(){
  window.length=window.used=0;
  OrbisPthreadAttr attr;
  if(scePthreadAttrInit(&attr))return false;
  started=!scePthreadAttrSetstacksize(&attr,2*1024*1024) &&
          !scePthreadCreate(&io,&attr,worker,this,"od-stream");
  scePthreadAttrDestroy(&attr);
  if(!started || dispatch(1)<0)return false;
  int n=read(this,prefix,0,sizeof(prefix));
  if(n<12 || memcmp(prefix+4,"ftyp",4)){traceStage("Trailer MP4 header",n);return false;}
  cached=n;traceStage("Trailer prefix ready",n);return true;
 }
};
StreamWindow Remote::window;
unsigned char Remote::prefix[131072];
static const char* attemptPlay(unsigned task,const char* id,bool local){
 Remote stream(id,task);
 if(!local && !stream.prepare())return "Stream unavailable. Try another trailer.";
 if(!current(task))return "";
 Init cfg={};cfg.alloc=allocate;cfg.release=release;cfg.texture=texture;cfg.unmap=unmap;
 if(!local){
  cfg.fileObject=&stream;
  cfg.openFile=[](void*,const char*){return 0;};
  cfg.closeFile=[](void*){return 0;};
  cfg.readFile=Remote::read;
  cfg.fileSize=[](void*){return Remote::window.length;};
 }
 cfg.priority=160;cfg.buffers=3;cfg.start=true;cfg.language="eng";
 void* player=init(&cfg);if(!player)return "PS4 player initialization failed.";
 bool shown=false;
 traceStage("Trailer adding source");
 int added=source(player,local?id:"/stream.mp4");
 traceStage("Trailer source result",added);
 if(added>=0){
  port=audioOpen?audioOpen(0xff,ORBIS_AUDIO_OUT_PORT_TYPE_MAIN,0,1024,48000,ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO):-1;
  OrbisPthread soundThread;
  pcmQueue.reset();drain=finishAudio=false;
  bool threaded=port>=0 && scePthreadCreate(&soundThread,nullptr,audioThread,nullptr,"od-pcm")==0;
  uint64_t last=sceKernelGetProcessTime(),started=last;
  static int16_t pcm[2048];unsigned used=0,phase=0,frameCount=0;
  bool paused=false,ended=false;
  while(current(task) && sceKernelGetProcessTime()-last<(shown?12000000:6500000)){
   lock();bool requestedPause=wantPause;int delta=seek;seek=0;unlock();
   if(requestedPause!=paused){
    if(pausePlayer && resumePlayer && (requestedPause?pausePlayer:resumePlayer)(player)>=0)paused=requestedPause;
    else {lock();pauseRejected=true;wantPause=paused;warning="Pause unavailable";unlock();}
   }
   if(delta){
    int64_t target=delta==-999?0:(int64_t)stamp+delta*1000;
    if(jump && jump(player,(uint64_t)(target>0?target:0))>=0){
     lock();pcmQueue.reset();unlock();used=phase=0;last=sceKernelGetProcessTime();
    }else{lock();warning="Seek unavailable";unlock();}
   }
   if(paused){last=sceKernelGetProcessTime();sceKernelUsleep(5000);continue;}
   Frame v={},a={};
   for(int packet=0;packet<6;++packet){
    lock();bool room=pcmQueue.room();unlock();
    if(!room || !audio(player,&a))break;
    if(!(threaded && a.pixels && a.sound.channels==2 &&
      a.sound.size<=65536 && (a.sound.rate==48000 || a.sound.rate==44100)))continue;
    auto samples=(const int16_t*)a.pixels;
    for(unsigned i=0;i<a.sound.size/4;++i){
     phase+=48000;
     while(phase>=a.sound.rate){
      phase-=a.sound.rate;pcm[used++]=samples[i*2];pcm[used++]=samples[i*2+1];
      if(used==2048){
       lock();
       pcmQueue.push(pcm);
       unlock();used=0;
      }
     }
    }
   }
   bool got=frame(player,&v);
   if(got){
    auto info=v.image;
    if(!shown){traceStage("Trailer decoded width",info.w);traceStage("Trailer decoded height",info.h);}
    if(!videoPixels(frames[writing],v.pixels,info.w,info.h,info.pitch,info.full))break;
    lock();
    if(requested==task){
     int swap=writing;writing=pending;pending=swap;
     frameWidth=info.w;frameHeight=info.h;stamp=(unsigned)v.stamp;++revision;
    }
    unlock();
    last=sceKernelGetProcessTime();shown=true;++frameCount;
   }else if(shown && !active(player)){ended=true;break;}
   if(!got)sceKernelUsleep(1000);
  }
  if(threaded){
   lock();
   if(ended && requested==task){
    if(used && pcmQueue.count<PcmQueue::capacity){
     memset(pcm+used,0,(2048-used)*sizeof(*pcm));pcmQueue.push(pcm);
    }
    finishAudio=true;
   }else drain=true;
   unlock();
   scePthreadJoin(soundThread,nullptr);
  }
  traceStage("Trailer decoded frames",(int)frameCount);
  traceStage("Trailer elapsed ms",(int)((sceKernelGetProcessTime()-started)/1000));
  if(port>=0)audioClose(port);
  stop(player);
 }
 closePlayer(player);
 return shown?"":"Video format unavailable. Try the QR option.";
}
static const char* play(unsigned task,int key){
 if(!bind())return "PS4 video player unavailable. Use the QR option.";
 const char* id=movieId(key);
 if(!id)return "Trailer unavailable.";
 if(id[0]=='/')return attemptPlay(task,id,true);
 if(http<0)return "Trailer unavailable offline.";
 if(!strncmp(id,"https://",8))return attemptPlay(task,id,false);
 const char* error="Trailer unavailable.";
 for(int i=0;i<4 && current(task);++i){
  char url[512];
  snprintf(url,sizeof(url),"https://cdn.%s.steamstatic.com/steam/apps/%s/movie%s.mp4",
           (i&1)?"akamai":"cloudflare",id,i<2?"_max":"480");
  traceStage(i<2?"Trailer maximum quality":"Trailer 480p fallback",i);
  error=attemptPlay(task,url,false);
  if(!*error)break;
 }
 return error;
}
static void run(unsigned task,int key){
 const char* msg=play(task,key);

 lock();if(requested==task){finished=task;result=msg;}unlock();
}
static void tick(App& a){
 static unsigned seen=0;
 static uint64_t since=0;
 int target=a.playing?selectedGame(a)*3+a.clip:-1;
 if(target!=wanted){
  since=sceKernelGetProcessTime();
  wanted=target;++requested;downloaded=0;seen=revision;a.videoReady=false;
  seek=0;wantPause=pauseRejected=false;a.paused=false;a.jumpSeconds=0;
  a.movieFrame=nullptr;a.positionMs=0;a.showControls=3500000;warning="";

 }
 if(target<0)return;
 if(!a.paused && sceKernelGetProcessTime()-since>22000000 && seen==revision){
  ++requested;wanted=-1;a.playing=a.videoReady=false;a.movieFrame=nullptr;
  a.videoMessage="Stream timed out. Try another trailer or the QR option.";
  return;
 }
 if(a.paused || seen!=revision)since=sceKernelGetProcessTime();
 if(pauseRejected){a.paused=wantPause;pauseRejected=false;}
 wantPause=a.paused;silent=a.muted;
 if(a.jumpSeconds){seek=a.jumpSeconds;a.jumpSeconds=0;warning="";}
 a.videoMessage=warning;
 a.videoBytes=downloaded;
 if(finished==requested){if(!*result)a.clip=-1;a.playing=false;a.videoReady=false;a.videoMessage=result;wanted=-1;return;}
 if(seen!=revision){
  int swap=pending;pending=displayed;displayed=swap;
  a.movieFrame=frames[displayed];a.videoWidth=frameWidth;a.videoHeight=frameHeight;a.positionMs=stamp;seen=revision;a.videoReady=true;
 }
}
}
