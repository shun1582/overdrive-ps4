#include "../src/archive_auth.h"
#include <assert.h>
#include <stdio.h>
static bool parse(const char* text,char* out,size_t cap=512){char input[2048];snprintf(input,sizeof(input),"%s",text);return archiveCookies(input,strlen(input),out,cap);}
int main(){
 assert(archiveHttps("https://archive.org/download/test"));
 assert(archiveHttps("https://ia801.us.archive.org:443/a?b=c"));
 assert(archiveHttps("HTTPS://ARCHIVE.ORG/a"));
 const char* bad[]={"http://archive.org/a","https://archive.org.evil.test/a","https://evilarchive.org/a","https://archive.org@evil.test/a","https://evil@archive.org/a","https://archive.org:444/a","https://archive.org./a","https://.archive.org/a","https://a..archive.org/a","https://%61rchive.org/a","https://archive.org\\@evil.test/a","https://archive.org/a\r\nX: y"};
 for(auto u:bad)assert(!archiveHttps(u));
 char out[512];
 assert(parse("Cookie: analytics=no; logged-in-user=dummy%40example.test; logged-in-sig=FAKE_TOKEN\r\n",out));
 assert(strcmp(out,"logged-in-user=dummy%40example.test; logged-in-sig=FAKE_TOKEN")==0);
 assert(!parse("logged-in-user=a",out));
 assert(!parse("logged-in-user=a; logged-in-sig=b\r\nInjected: value",out));
 assert(!parse("logged-in-user=a; logged-in-user=c; logged-in-sig=b",out));
 assert(!parse("logged-in-user=; logged-in-sig=b",out));
 assert(!parse("logged-in-user=a; logged-in-sig=b",out,8));
 const char* current="https://archive.org/download/test";
 const char* h="HTTP/1.1 302 Found\r\nLocation: https://ia801.us.archive.org/a\r\n\r\n";
 assert(archiveRedirect(current,h,strlen(h),out,sizeof(out)));
 for(auto u:bad){if(strchr(u,'\r'))continue;char header[512];snprintf(header,sizeof(header),"Location: %s\r\n",u);assert(!archiveRedirect(current,header,strlen(header),out,sizeof(out)));}
 h="Location: /new\r\n";assert(archiveRedirect(current,h,strlen(h),out,sizeof(out)));assert(strcmp(out,"https://archive.org/new")==0);
 h="Location: //ia801.us.archive.org/new\r\n";assert(archiveRedirect(current,h,strlen(h),out,sizeof(out)));
 h="Location: /a\r\nLocation: /b\r\n";assert(!archiveRedirect(current,h,strlen(h),out,sizeof(out)));
 char binary[]={'l','o','g','g','e','d','-','i','n','-','u','s','e','r','=','a',0,'x'};assert(!archiveCookies(binary,sizeof(binary),out,sizeof(out)));
 clearSecret(out,sizeof(out));for(char c:out)assert(c==0);
 puts("Archive auth tests passed: host restrictions, redirects, cookie filtering, injection rejection, size limits and clearing.");
}
