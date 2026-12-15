#pragma once
#include "archive_auth.h"
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>

// Used inside a mounted save or the optional local profile folder. A final newline
// distinguishes a committed record from a truncated cookie value.
struct SessionFile {
 char path[128],temp[128];
 explicit SessionFile(const char* dir){
  snprintf(path,sizeof(path),"%s/archive.session",dir);
  snprintf(temp,sizeof(temp),"%s/archive.tmp",dir);
 }
 static bool removeFile(const char* name){
#ifdef __PS4__
  *kernelErrno()=0;
#endif
  errno=0;
  if(unlink(name)==0 || errno==ENOENT)return true;
#ifdef __PS4__
  return *kernelErrno()==ENOENT;
#else
  return false;
#endif
 }
 bool erase()const{
  bool cleaned=removeFile(temp);
  return removeFile(path) && cleaned;
 }
 int read(char* out,size_t cap,char* scratch,size_t size)const{
  clearSecret(out,cap);
  if(!removeFile(temp))return -1;
#ifdef __PS4__
  *kernelErrno()=0;
#endif
  FILE* f=fopen(path,"rb");
  if(!f){
#ifdef __PS4__
   if(*kernelErrno()==ENOENT)return 0;
#endif
   return errno==ENOENT?0:-1;
  }
  size_t n=fread(scratch,1,size,f);
  bool ok=!ferror(f) && n && n<size && scratch[n-1]=='\n' && archiveCookies(scratch,n,out,cap);
  fclose(f);clearSecret(scratch,size);
  return ok?1:-1;
 }
 bool save(const char* session)const{
  if(!removeFile(temp))return false;
  int fd=open(temp,O_WRONLY|O_CREAT|O_EXCL,0600);
  if(fd<0)return false;
  size_t left=strlen(session);
  while(left){
   ssize_t n=write(fd,session,left);
   if(n<=0)break;
   session+=n;left-=n;
  }
  bool ok=!left && write(fd,"\n",1)==1;
  if(close(fd)!=0)ok=false;
  if(ok && rename(temp,path)==0)return true;
  unlink(temp);return false;
 }
};
