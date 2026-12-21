#pragma once
#include "../vendor/monocypher/monocypher.h"
#include <string.h>
// Fixed-size authenticated datagram. Never accept partial or truncated fields.
struct PairPacket {
 uint8_t nonce[24],body[512],tag[16];
 bool unpack(const char* code,char* email,char* password) const {
  uint8_t key[32],plain[512];
  crypto_blake2b(key,32,(const uint8_t*)code,20);
  bool valid=!crypto_aead_unlock(plain,tag,key,nonce,(const uint8_t*)"OD23",4,body,sizeof(body));
  crypto_wipe(key,sizeof(key));
  if(valid){
   valid=plain[0] && plain[255] && !plain[254] && !plain[511] && memchr(plain,'@',254);
   if(valid){memcpy(email,plain,255);memcpy(password,plain+255,257);}
  }
  crypto_wipe(plain,sizeof(plain));
  return valid;
 }
};
static_assert(sizeof(PairPacket)==552,"Companion protocol");
