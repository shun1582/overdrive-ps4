#include "../src/gallery_sources.h"
#include <cassert>
#include <set>
#include <string>
#include <algorithm>
#include "../generated/screens.h"
int main(){
 int tries=0;
 assert(loadStill("https://image.api.playstation.com/art.jpg?w=1920&thumb=false",true,[&](const char* url){
  ++tries;
  assert(strstr(url,tries==1?"w=1920":"w=1280"));
  return tries==2;
 },true));
 assert(tries==2);
 int mixed=0, images=0;
 for(auto& row:screens){
  std::multiset<std::string> expected,actual;
  bool seenOther=false,seenSteam=false;
  for(int i=0;i<10 && row[i];++i){
   ++images;
   expected.insert(row[i]);
   const char* url=gallerySource(row,i);
   actual.insert(url);
   if(strstr(url,"/steam/apps/")){assert(!seenOther);seenSteam=true;}
   else seenOther=true;
   std::set<std::string> attempts;
   assert(!loadStill(url,false,[&](const char* u){
    assert(!strncmp(u,"https://",8));attempts.insert(u);return false;
   }));
   assert(attempts.count(url));
   assert(loadStill(url,true,[&](const char* u){return !strcmp(u,url);}));
  }
  assert(expected==actual);
  mixed+=seenOther && seenSteam;
 }
 assert(loadStill("/media/local.jpg",false,[](const char* u){return !strcmp(u,"/media/local.jpg");}));
 assert(loadStill("https://images.igdb.com/igdb/image/upload/t_1080p/abc.jpg",false,[](const char* u){return strstr(u,"/t_720p/abc.jpg")!=nullptr;}));
 printf("%d mixed galleries, %d stills verified\n",mixed,images);
}
