#include "../src/pair_http.h"
#include <cassert>
int main(){
 PairHttp h={};
 const char* code="ABCDE23456FGHJK789AB";
 char email[255]={},password[257]={};
 auto parse=[&](){return h.parse("192.168.1.2:9842",code,email,password);};
 h.used=snprintf(h.data,sizeof(h.data),"GET / HTTP/1.1\r\nHost: 192.168.1.2:9842\r\n\r\n");
 assert(parse()==PairHttp::Page);
 h.used=snprintf(h.data,sizeof(h.data),"POST /pair HTTP/1.1\r\nHost: 192.168.1.2:9842\r\nOrigin: http://192.168.1.2:9842\r\nContent-Length: 552\r\n\r\n");
 assert(fread(h.data+h.used,1,552,stdin)==552);
 h.used+=551;char last=h.data[h.used];assert(parse()==PairHttp::More);h.data[h.used]=last;
 ++h.used;assert(parse()==PairHttp::Accepted);
 assert(!strcmp(email,"dummy@example.invalid") && !strcmp(password,"fake!123"));
 h.data[h.used-1]^=1;assert(parse()==PairHttp::Reject);
 h.data[h.used-1]^=1;strstr(h.data,"Origin:")[0]='x';assert(parse()==PairHttp::Reject);
}
