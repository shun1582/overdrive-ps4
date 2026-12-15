#pragma once
#include "app.h"
#include <stdio.h>
#include <string.h>
struct JobRecord { char id[16]={}; int state=-1; bool background=false; int task=-1; };
inline bool parseJobRecord(const char* line,JobRecord& record){
 int background=0,task=-1,state=-1;char id[16]={};
 int fields=sscanf(line,"%15s %d %d %d",id,&state,&background,&task);
 if(fields<1 || strlen(id)!=9 || strncmp(id,"CUSA",4)!=0)return false;
 for(int i=4;i<9;++i)if(id[i]<'0' || id[i]>'9')return false;
 if(fields>=2 && (state<EMPTY || state>UNVERIFIED))return false;
 if(fields>=3 && background!=0 && background!=1)return false;
 if(fields==3 || task < -1)return false;
 memcpy(record.id,id,sizeof(id));record.state=state;record.background=background==1;record.task=record.background?task:-1;return true;
}
