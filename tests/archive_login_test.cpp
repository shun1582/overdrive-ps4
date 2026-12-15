#include "../src/archive_login.h"
#include <assert.h>
int main(){
 char form[200],cookie[250];
 assert(loginForm("a+b@c","&= %",form,sizeof(form)));
 assert(!strcmp(form,"email=%61%2B%62%40%63&password=%26%3D%20%25"));
 assert(!loginForm("abc","foo",form,7));
 LoginResponse parser;
 const char* ok=R"({"success":true,"values":{"s3":{"secret":"unused"},"cookies":{"logged-in-user":"test%40example.invalid","logged-in-sig":"demo"}}})";
 assert(parser.parse(ok,strlen(ok),cookie,sizeof(cookie)));
 assert(!strcmp(cookie,"logged-in-user=test%40example.invalid; logged-in-sig=demo"));
 assert(!parser.parse(ok,strlen(ok)-1,cookie,sizeof(cookie)));
 assert(!parser.parse(ok,strlen(ok),cookie,10));
 const char* bad[]={R"({"success":false,"values":{"reason":"account_bad_password"}})",R"({"success":true,"values":{"cookies":{"logged-in-user":"x; y","logged-in-sig":"z"}}})",R"({"success":true,"values":{"cookies":{"logged-in-user":"x"}}})","<html>Not available</html>"};
 assert(!parser.parse(bad[0],strlen(bad[0]),cookie,sizeof(cookie)) && strstr(parser.error,"password"));
 assert(!parser.parse(bad[1],strlen(bad[1]),cookie,sizeof(cookie)) && strstr(parser.error,"no usable session"));
 assert(!parser.parse(bad[3],strlen(bad[3]),cookie,sizeof(cookie)) && strstr(parser.error,"Unreadable"));
 const char* missing=R"({"success":false,"error":"account_not_found"})";
 assert(!parser.parse(missing,strlen(missing),cookie,sizeof(cookie)) && strstr(parser.error,"email"));
 for(auto input:bad)assert(!parser.parse(input,strlen(input),cookie,sizeof(cookie)));

 const char* escaped=R"({"success":true,"cookies":{"logged-in-user":"test%40example.invalid","logged-in-sig":"demo\u003d"}})";
 assert(parser.parse(escaped,strlen(escaped),cookie,sizeof(cookie)) && strstr(cookie,"demo="));
 const char* headers="Set-Cookie: other=ignored; Path=/\r\nset-cookie: logged-in-user=demo; Secure\r\nSet-Cookie: logged-in-sig=test; HttpOnly\r\n";
 char scratch[1024];
 assert(loginHeaderSession(headers,strlen(headers),cookie,sizeof(cookie),scratch,sizeof(scratch)));
 assert(!strcmp(cookie,"logged-in-user=demo; logged-in-sig=test"));
 assert(!loginHeaderSession(headers,40,cookie,sizeof(cookie),scratch,sizeof(scratch)));
 assert(!parser.parse(bad[0],strlen(bad[0]),cookie,sizeof(cookie)) && !parser.accepted);
}
