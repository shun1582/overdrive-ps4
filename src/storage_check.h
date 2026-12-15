#pragma once
#include <stdint.h>
// PS4 EPERM is 1. Only a denied query on an open folder permits unknown space.
inline bool storageQueryDenied(int fd,int result,int nativeErrno) {
 return fd>=0 && result==-1 && nativeErrno==1;
}
// Validate native filesystem counters before converting blocks to bytes.
inline bool availableStorageBytes(uint64_t blockSize,uint64_t blocks,int64_t available,uint64_t& bytes) {
 if(!blockSize || !blocks || blocks>UINT64_MAX/blockSize)return false;
 if(available>0 && (uint64_t)available>blocks)return false;
 bytes=available>0?(uint64_t)available*blockSize:0;
 return true;
}
inline bool requiredStorageBytes(uint64_t packageSize,uint64_t& bytes) {
 const uint64_t reserve=256*1024*1024ULL;
 if(packageSize>(UINT64_MAX-reserve)/2)return false;
 bytes=packageSize*2+reserve;return true;
}
