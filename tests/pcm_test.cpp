#include "../src/pcm_queue.h"
#include <cassert>
int main(){
 PcmQueue q;
 int16_t block[2048]={},out[2048];
 for(int turn=0;turn<100;++turn){
  for(int i=0;i<24;++i){
   assert(q.room()==(i<=6));
   block[0]=block[2047]=i+1;
   q.push(block);
   if(i<2)assert(!q.pop(out,false,false));
  }
  for(int i=0;i<24;++i){
   assert(q.pop(out,i==8,false));
   assert(out[0]==(i==8?0:i+1) && out[2047]==out[0]);
  }
  assert(!q.pop(out,false,false));
 }
 q.push(block);
 assert(q.pop(out,false,true));
 q.push(block);q.reset();
 assert(!q.pop(out,false,true));
}
