#include "../src/pair_packet.h"
#include <cassert>
#include <cstdio>
int main(){
 PairPacket p={};char email[255]={},password[257]={};
 assert(fread(&p,sizeof(p),1,stdin)==1);
 const char* code="ABCDE23456FGHJK789AB";
 assert(!p.unpack("BBCDE23456FGHJK789AB",email,password));
 assert(p.unpack(code,email,password));
 assert(!strcmp(email,"dummy@example.invalid") && !strcmp(password,"fake!123"));
 p.body[32]^=1;assert(!p.unpack(code,email,password));
}
