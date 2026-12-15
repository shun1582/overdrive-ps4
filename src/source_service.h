#pragma once
#include "archive_item.h"
extern Game& catalogEntry(int);
namespace feeds {
static Store db;
static SourceAction command=SRC_NONE;
static int target=0;
static char address[256],result[140];
static bool available=false,changed=false,done=false;
static void apply(){
 for(int g=0;g<GAME_COUNT;g++){
  const Entry* e=db.lookup(g);
  Game& item=catalogEntry(g);
  item.url=e?e->url:GAMES[g].url;
  item.size=e?e->size:GAMES[g].size;
  item.version=e && e->version[0]?e->version:GAMES[g].version;
 }
}
static void restore(const char* root="/data/overdrive-ps4"){
 snprintf(db.root,sizeof(db.root),"%s",root);
 for(int i=0;i<slots;++i)if(db.load(i))db.saved[i]=db.pending;
 apply();
}
static const char* fetch(const char* url){
   Request req;
   if(req.open(url,false)!=0)return "Could not open this URL. Check the connection and direct link.";
   db.bytes=0;
   while(db.bytes<=cap && !interrupted(-1)){
    int len=cap+1-db.bytes;
    int n=sceHttpReadData(req.req,db.raw+db.bytes,len>65536?65536:len);
    if(n<0)return "Transfer interrupted. Previous source kept.";
    if(!n)break;
    db.bytes+=n;
   }
   if(db.bytes>cap || interrupted(-1) || memchr(db.raw,0,db.bytes))return "Invalid file or over 1 MiB.";
   db.raw[db.bytes]=0;
   return nullptr;
}
static const char* prepare(){
 const auto& old=db.saved[target];
 if(command==SRC_REMOVE)memset(&db.pending,0,sizeof(db.pending));
 else if(command==SRC_TOGGLE){
  if(!db.load(target))return "Could not read the cached source. Try refreshing it.";
  db.pending.enabled=!old.enabled;
 }else{
  const char* url=command==SRC_URL?address:command==SRC_IMPORT?"":old.address;
  if(*url){
   if(!valid(url))return "Enter an HTTPS JSON or Archive.org item URL.";
   if(http<0)return "Network unavailable. Restart Overdrive or import a file.";
   char id[129],metadata[192];
   bool item=archive::identifier(url,id);
   if(item)snprintf(metadata,sizeof(metadata),"https://archive.org/metadata/%s",id);
   if(const char* error=fetch(item?metadata:url))return error;
   if(item){
    if(const char* error=archive::ingest(db,id,fetch))return error;
   }
  }else{
   char inbox[256];snprintf(inbox,sizeof(inbox),"%s/source.json",db.root);
   FILE* f=fopen(inbox,"rb");
   if(!f)return "File missing. Copy source.json to /data/overdrive-ps4/ first.";
   bool ok=db.read(f);fclose(f);if(!ok)return "Check the JSON file. Maximum size is 1 MiB.";
  }
  if(!db.decode(url,!old.count || old.enabled))return "Invalid JSON or no matching titles. Check the catalog format.";
 }
 for(int i=0;i<MAX_JOBS;++i){
  lock();int g=jobs[i].game;JobState state=jobs[i].state;unlock();
  if(g<0 || state==INSTALLED || state==CANCELLED || state==EMPTY)continue;
  const Entry* before=db.lookup(g);const Entry* after=db.lookup(g,target);
  if(before!=after && (!before || !after || before->size!=after->size ||
     strcmp(before->url,after->url) || strcmp(before->version,after->version)))
    return "A download uses this source. Finish or clear its queue entry first.";
 }
 if(command==SRC_REMOVE){
  char path[256];db.file(path,target,"cache");
  if(remove(path)!=0)return "Could not remove the cached source.";
 }else if(!db.save(target))return "Could not save to PS4 storage. Previous source kept.";
 return nullptr;
}
// Only the download worker stages updates. It waits for the UI to apply the
// new mapping before reading catalog fields for the next job.
static bool service(){
 lock();bool active=command!=SRC_NONE;bool waiting=done;unlock();
 if(!active)return false;
 if(waiting){sceKernelUsleep(10000);return true;}
 const char* err=prepare();
 lock();changed=!err;done=true;
 if(err)snprintf(result,sizeof(result),"%s",err);
 else if(command==SRC_REMOVE)strcpy(result,"Source removed. The original file is unchanged.");
 else snprintf(result,sizeof(result),"%d matching games   /   %s",db.pending.count,db.pending.enabled?"Enabled":"Disabled");
 unlock();return true;
}
static void tick(App& a){
 auto& s=a.sources;
 lock();
 bool rebuild=done && changed;
 if(done){
  if(changed){db.saved[target]=db.pending;apply();s.page=1;s.row=target+2;}
  snprintf(s.message,sizeof(s.message),"%s",result);
  done=false;command=SRC_NONE;s.busy=false;
 }
 if(!available || rebuild){
  for(int i=0;i<slots;++i){
   s.info[i].count=db.saved[i].count;s.info[i].enabled=db.saved[i].enabled;
   strcpy(s.info[i].address,db.saved[i].address);
  }
  available=true;
 }
 if(s.request!=SRC_NONE && !s.busy){
  bool blocked=!restored;
  for(int i=0;i<MAX_JOBS;++i)blocked|=serviceBusy[i] || jobs[i].state==QUEUED || installRequest[i];
  if(blocked)strcpy(s.message,"Wait for startup or active transfers to finish, then try again.");
  else{
   target=s.slot;command=s.request;strcpy(address,s.edit);s.busy=true;
   strcpy(s.message,"Checking the source...");
  }
  s.request=SRC_NONE;
 }
 unlock();
 if(rebuild)rebuildResults(a);
}
}
