#pragma once
#include "package_check.h"
enum FileCheckStage { FILE_OK, FILE_OPEN, FILE_LENGTH, FILE_SIZE, FILE_SEEK, FILE_READ, FILE_HEADER, FILE_CLOSE };
struct FileCheck {FileCheckStage stage;int64_t measured;int64_t code;size_t headerBytes;};
// Use descriptor seeks, avoiding any dependency on the SDK/native stat layout.
// IO supplies open(path), seek(fd,offset,whence), read(fd,buffer,size), close(fd).
template<class IO> FileCheck checkPackageFile(IO& io,const char* path,uint64_t expected,const char* title){
 FileCheck result={FILE_OK,-1,0,0};int fd=io.open(path);
 if(fd<0){result.stage=FILE_OPEN;result.code=fd;return result;}
 result.measured=io.seek(fd,0,2);
 if(result.measured<0){result.stage=FILE_LENGTH;result.code=result.measured;}
 else if((uint64_t)result.measured!=expected)result.stage=FILE_SIZE;
 else {
  int64_t seek=io.seek(fd,0,0);
  if(seek!=0){result.stage=FILE_SEEK;result.code=seek;}
  else {
   unsigned char header[0x70]={};
   while(result.headerBytes<sizeof(header)){
    int64_t n=io.read(fd,header+result.headerBytes,sizeof(header)-result.headerBytes);
    if(n<=0 || (uint64_t)n>sizeof(header)-result.headerBytes){result.stage=FILE_READ;result.code=n;break;}
    result.headerBytes+=(size_t)n;
   }
   if(result.stage==FILE_OK && !validPackageHeader(header,result.headerBytes,title))result.stage=FILE_HEADER;
  }
 }
 int close=io.close(fd);if(close!=0 && result.stage==FILE_OK){result.stage=FILE_CLOSE;result.code=close;}
 return result;
}
