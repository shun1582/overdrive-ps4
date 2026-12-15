#include "../src/app.h"
#include "../src/catalog_select.h"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <unistd.h>
static Job jobs[MAX_JOBS];
static bool restored=true,serviceBusy[MAX_JOBS],installRequest[MAX_JOBS];
static int http=1;
static void lock(){}
static void unlock(){}
static void sceKernelUsleep(int){}
static bool interrupted(int){return false;}
static const char* web="";
static size_t offset;static char requested[512];
struct Request{
 int req=1;
 int open(const char* url,bool login){assert(!login && !strncmp(url,"https://",8));if(strstr(url,"/advancedsearch.php?"))web=R"({"response":{"docs":[{"identifier":"first"},{"identifier":"second"}]}})";
 if(strstr(url,"/metadata/first"))web=R"({"files":[{"name":"CUSA09267.pkg","size":150}]})";
 if(strstr(url,"/metadata/second"))web=R"({"files":[{"name":"CUSA00362.pkg","size":160}]})";
 strcpy(requested,url);offset=0;return 0;}
};
static int sceHttpReadData(int,char* out,int n){
 size_t rem=strlen(web)-offset;
 if(rem>(size_t)n)rem=n;
 if(rem>23)rem=23;
 memcpy(out,web+offset,rem);offset+=rem;return (int)rem;
}
#include "../src/source_service.h"
static App app;
static void act(int slot,SourceAction action){
 app.sources.slot=slot;app.sources.request=action;
 feeds::tick(app);assert(app.sources.busy);
 assert(feeds::service());feeds::tick(app);assert(!app.sources.busy);
}
int main(int argc,char** argv){
 char dir[]="/tmp/overdrive-feed-XXXXXX";assert(mkdtemp(dir));
 char path[256];snprintf(path,sizeof(path),"%s/source.json",dir);
 feeds::restore(dir);
 FILE* f=fopen(path,"wb");assert(f);
 if(argc>1){
  FILE* input=fopen(argv[1],"rb");assert(input);
  int c;while((c=fgetc(input))!=EOF)fputc(c,f);
  fclose(input);
 }else fputs(R"({"CUSA09267":{"size":1234,"url":"https://example.invalid/test.pkg"}})",f);
 fclose(f);
 act(0,SRC_IMPORT);auto& s=app.sources;
 printf("Import: %s\n",s.message);fflush(stdout);
 int count=s.info[0].count;assert(count>0 && s.info[0].enabled);
 app.availability=1;rebuildResults(app);assert(app.count==count);
 int id=selectedGame(app);assert(id>=0 && *gameAt(id).url);
 jobs[0].game=id;jobs[0].state=READY;
 act(0,SRC_REMOVE);assert(s.info[0].count==count && strstr(s.message,"queue"));
 jobs[0]=Job{};
 assert(!unlink(path));act(0,SRC_REFRESH);assert(strstr(s.message,"missing") && s.info[0].count==count);
 memset(&feeds::db,0,sizeof(feeds::db));feeds::restore(dir);
 rebuildResults(app);assert(app.count==count);
 act(0,SRC_TOGGLE);assert(!app.count);
 memset(&feeds::db,0,sizeof(feeds::db));feeds::restore(dir);
 rebuildResults(app);assert(app.count==0);
 act(0,SRC_TOGGLE);assert(app.count==count);
 strcpy(s.edit,"https://example.invalid/feed.json");
 web=R"({"CUSA09267":{"url":"https://example.invalid/game.pkg","size":999}})";
 act(1,SRC_URL);assert(s.info[1].count==1);
 act(0,SRC_REMOVE);assert(app.count==1 && gameAt(selectedGame(app)).size==999);
 web=R"({"CUSA09267":{"url":"https://example.invalid/game.pkg","size":1999}})";
 act(1,SRC_REFRESH);assert(gameAt(selectedGame(app)).size==1999);
 web=R"({"CUSA09267":{"url":"http://example.invalid/game.pkg","size":999}})";
 act(1,SRC_REFRESH);assert(strstr(s.message,"Invalid") && gameAt(selectedGame(app)).size==1999);
 web=R"({"CUSA09267":{"url":"https://example.invalid/game.pkg","size":999,"version":"../"}})";
 act(1,SRC_REFRESH);assert(strstr(s.message,"Invalid"));
 web=R"({"CUSA09267":{"url":"https://example.invalid/game.pkg","size":999}})";
 strcpy(s.edit,"https://example.invalid/new.json");act(1,SRC_URL);
 assert(!strcmp(s.info[1].address,s.edit));act(1,SRC_REMOVE);assert(!app.count);
 strcpy(s.edit,"https://archive.org/download/test-item/");
 web=R"({"files":[{"name":"A & B CUSA09267.pkg","size":"1234"},{"name":"../CUSA09267.pkg","size":999}]})";
 act(1,SRC_URL);assert(!strcmp(requested,"https://archive.org/metadata/test-item"));
 assert(app.count==1 && strstr(gameAt(selectedGame(app)).url,"A%20%26%20B%20CUSA09267.pkg"));
 memset(&feeds::db,0,sizeof(feeds::db));feeds::restore(dir);
 web=R"({"files":[]})";act(1,SRC_REFRESH);assert(s.info[1].count==1 && strstr(s.message,"No matching"));
 strcpy(s.edit,"https://archive.org/details/test-collection");
 web=R"({"metadata":{"mediatype":"collection"}})";
 act(1,SRC_URL);assert(app.count==2 && s.info[1].count==2);
 strcpy(s.edit,"https://archive.org/metadata/test-item");
 web=R"({"files":[{"name":"CUSA09267.pkg","size":150}]})";
 act(1,SRC_URL);assert(app.count==1);
 if(argc>2){
  static char raw[feeds::cap+1];
  FILE* live=fopen(argv[2],"rb");assert(live);fread(raw,1,feeds::cap,live);fclose(live);
  web=raw;act(1,SRC_REFRESH);printf("Archive: %s\n",s.message);fflush(stdout);assert(app.count==46);
 }
 act(1,SRC_REMOVE);
 assert(!rmdir(dir));puts("Restore, matching, refresh, invalid data, toggle, edit and removal passed");
}
