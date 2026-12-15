#pragma once
#include "app.h"
#include "catalog_select.h"
#include <stdio.h>
#include <string.h>

// Only commit a complete snapshot. A file can be replaced while the UI is running.
inline bool readLibrary(FILE* f,bool* matches,int64_t& freeBytes,int* total=nullptr){
 char line[80];
 long long space=-1;
 int count=0;
 if(!f || !fgets(line,sizeof(line),f) || sscanf(line,"OD1 %lld %d",&space,&count)!=2 ||
    count<1 || count>10000 || space< -1 || space>100000000000000LL)return false;
 bool found[GAME_COUNT]={};
 for(int i=0;i<count;++i){
  if(!fgets(line,sizeof(line),f))return false;
  line[strcspn(line,"\r\n")]=0;
  if(strlen(line)!=9 || strncmp(line,"CUSA",4) || strspn(line+4,"0123456789")!=5)return false;
  for(int g=0;g<catalogCount();++g)if(!strcmp(gameAt(g).id,line))found[g]=true;
 }
 if(!fgets(line,sizeof(line),f) || (strcmp(line,"END\n") && strcmp(line,"END\r\n") && strcmp(line,"END")))return false;
 if(total)*total=count;
 memset(matches,0,MAX_GAMES*sizeof(bool));
 memcpy(matches,found,sizeof(found));
 freeBytes=space;
 return true;
}
