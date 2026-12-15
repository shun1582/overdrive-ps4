#pragma once
#include <stdio.h>
inline bool sawTour(const char* path){
 FILE* f=fopen(path,"rb");if(!f)return false;
 bool ok=fgetc(f)=='1';fclose(f);return ok;
}
inline bool rememberTour(const char* path){
 FILE* f=fopen(path,"wb");if(!f)return false;
 bool ok=fputc('1',f)=='1';
 return fclose(f)==0 && ok;
}
