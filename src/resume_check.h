#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
// Accept a single exact byte range; never append an unrelated response.
inline bool validResumeRange(const char* headers,size_t size,uint64_t offset,uint64_t expected){
 const char* key="content-range:";size_t pos=0;bool found=false;
 while(pos<size){size_t end=pos;while(end<size && headers[end]!='\n')++end;
  if(end-pos>=14){bool match=true;for(int i=0;i<14;++i)if(tolower((unsigned char)headers[pos+i])!=key[i])match=false;
   if(match){if(found)return false;found=true;char line[128];size_t n=end-pos-14;if(n>=sizeof(line))return false;memcpy(line,headers+pos+14,n);line[n]=0;
    unsigned long long start=0,last=0,total=0;char extra;
    if(sscanf(line," bytes %llu-%llu/%llu %c",&start,&last,&total,&extra)!=3 || start!=offset || total!=expected || last<start || last!=expected-1)return false;
   }}pos=end+1;
 }return found;
}
