#pragma once
// Cache pixels by physical index. Only the navigation order changes on failure.
inline int gallerySize(const App& a,int game){
 int n=shotCount(game);
 if(game==a.thumbGame)for(int i=0;i<shotCount(game);++i)n-=a.thumbState[i]<0;
 return n;
}
inline int gallerySlot(const App& a,int game,int index){
 if(game!=a.thumbGame)return index;
 for(int i=0;i<shotCount(game);++i)if(a.thumbState[i]>=0 && index--==0)return i;
 return -1;
}
inline void dropStill(App& a,int game,int slot){
 if(game!=a.thumbGame || slot<0 || slot>=shotCount(game) || a.thumbState[slot]<0)return;
 int current=gallerySlot(a,game,a.shot);
 a.thumbState[slot]=-1;
 if(slot<current && a.shot)--a.shot;
 int left=gallerySize(a,game);
 if(a.shot>=left)a.shot=left?left-1:0;
 if(!left)a.fullscreen=false;
}
