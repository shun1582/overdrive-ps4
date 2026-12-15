#include "../src/storage_check.h"
#include <assert.h>
#include <stdio.h>
int main(){
 assert(storageQueryDenied(18,-1,1));
 assert(!storageQueryDenied(-1,-1,1));
 assert(!storageQueryDenied(18,-1,5));
 assert(!storageQueryDenied(18,0,1));
 uint64_t free=0,need=0;
 assert(requiredStorageBytes(358088704,need));assert(need==984612864);
 assert(availableStorageBytes(4096,120000000,25000000,free));assert(free==102400000000ULL && free>need);
 assert(!availableStorageBytes(0,120000000,25000000,free));
 assert(!availableStorageBytes(4096,0,0,free));
 assert(!availableStorageBytes(4096,100,101,free));
 assert(!availableStorageBytes(UINT64_MAX,2,1,free));
 assert(availableStorageBytes(4096,100,0,free) && free==0);
 assert(availableStorageBytes(4096,100,-1,free) && free==0);
 assert(availableStorageBytes(4096,100,100,free) && free<need);
 assert(!requiredStorageBytes(UINT64_MAX,need));
 puts("Storage checks pass: Stardew fits with 99 GB; invalid, full, low and overflowing counters handled.");
}
