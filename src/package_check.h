#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
// Structural screening only. This does not authenticate package contents.
inline bool validPackageHeader(const unsigned char* p,size_t size,const char* title) {
 return size>=0x70 && p[0]==0x7f && p[1]=='C' && p[2]=='N' && p[3]=='T'
  && strlen(title)==9 && memcmp(p+0x47,title,9)==0;
}
