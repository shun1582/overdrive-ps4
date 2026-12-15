#include "../src/session_file.h"
#include <cassert>
#include <cstdlib>
#include <sys/stat.h>
int main(){
 char dir[]="/tmp/od-session-XXXXXX";assert(mkdtemp(dir));
 char data[512]={},scratch[1024]={};
 const char* first="logged-in-user=demo; logged-in-sig=fake";
 const char* next="logged-in-user=test; logged-in-sig=other";
 SessionFile f(dir);
 assert(f.read(data,sizeof(data),scratch,sizeof(scratch))==0);
 assert(f.save(first));
 struct stat info={};assert(stat(f.path,&info)==0 && !(info.st_mode&077));
 SessionFile reopened(dir);
 assert(reopened.read(data,sizeof(data),scratch,sizeof(scratch))==1 && !strcmp(data,first));
 for(char c:scratch)assert(!c);
 assert(mkdir(f.temp,0700)==0);
 assert(!f.save(next));assert(rmdir(f.temp)==0);
 assert(f.read(data,sizeof(data),scratch,sizeof(scratch))==1 && !strcmp(data,first));
 assert(f.save(next));
 FILE* incomplete=fopen(f.temp,"wb");assert(incomplete);fputs("partial",incomplete);fclose(incomplete);
 assert(reopened.read(data,sizeof(data),scratch,sizeof(scratch))==1 && !strcmp(data,next));
 assert(access(f.temp,F_OK)<0);
 assert(truncate(f.path,strlen(next))==0);
 assert(f.read(data,sizeof(data),scratch,sizeof(scratch))==-1 && !*data);
 assert(f.erase() && f.erase());
 assert(reopened.read(data,sizeof(data),scratch,sizeof(scratch))==0 && !*data);
 assert(rmdir(dir)==0 && !f.save(first));
}
