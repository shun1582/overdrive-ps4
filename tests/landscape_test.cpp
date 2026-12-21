#include <initializer_list>
#include "../src/landscape.h"
#include <cassert>
static unsigned char raw[1920*1080*4];
static uint32_t image[App::bannerW*App::bannerH+1];
int main(){
 static_assert(App::bannerW==1280 && App::bannerH==538);
 for(int y=0;y<1080;++y)for(int x=0;x<1920;++x){
  auto p=raw+4*(y*1920+x);
  p[0]=x/8;p[1]=y/8;
 }
 image[1280*538]=42;
 for(int height:{620,1080}){
  landscape(image,raw,1920,height);
  auto at=[](int x,int y){return image[y*1280+x];};
  int dx=(at(1180,10)>>16&255)-(at(980,10)>>16&255);
  int dy=(at(980,210)>>8&255)-(at(980,10)>>8&255);
  assert(dx>=dy-1 && dx<=dy+1 && dy>25);
  assert((at(900,37)&0xff00)>(at(900,0)&0xff00));
  assert(image[1280*538]==42);
 }
}
