#pragma once
// Outline icons in a 24-unit square. Cache 4x subpixel coverage for each stroke.
static void emblem(int tab,int x,int y,uint32_t color){
 static unsigned char masks[7][24][24];
 static bool ready[7];
 if(!ready[tab]){
  ready[tab]=true;
  for(int j=0;j<96;j++)for(int i=0;i<96;i++){
   float u=(i+.5f)*.25f,v=(j+.5f)*.25f;
   bool ink=false;
   auto stroke=[&](float a,float b,float c,float d){
    float dx=c-a,dy=d-b,t=((u-a)*dx+(v-b)*dy)/(dx*dx+dy*dy);
    t=t<0?0:t>1?1:t;
    float ex=u-a-dx*t,ey=v-b-dy*t;
    ink|=ex*ex+ey*ey<.83f;
   };
   auto ring=[&](float a,float b,float r){
    float z=(u-a)*(u-a)+(v-b)*(v-b);
    ink|=z<(r+.94f)*(r+.94f)&&z>(r-.94f)*(r-.94f);
   };
   switch(tab){
   case 0:
    stroke(6,6,18,6);stroke(8,15,16,15);
    stroke(6,9,6,13);stroke(4,11,8,11);stroke(16,12,16.3f,12);stroke(18,10,18.3f,10);
    if(u>12)u=24-u;
    stroke(6,6,3.6,8);stroke(3.6,8,1.4,17);stroke(1.4,17,3,19);stroke(3,19,5,18.5);stroke(5,18.5,8,15);break;
   case 1:
    if(u>12)u=24-u;
    if(v<10)ring(7.1,9.6,5.2);
    stroke(2,10,3.1,13);stroke(3.1,13,12,21);break;
   case 2:
    stroke(12,2,12,15);stroke(7,10,12,15);stroke(17,10,12,15);
    stroke(3,16,3,20);stroke(3,20,21,20);stroke(21,20,21,16);break;
   case 3:
    stroke(2,5,9,5);stroke(9,5,12,8);stroke(12,8,22,8);stroke(22,8,22,20);
    stroke(22,20,2,20);stroke(2,20,2,5);break;
   case 4:
    ring(12,12,3.3);u-=12;v-=12;
    for(int k=0;k<8;k++){
     stroke(-1.4,10,1.4,10);stroke(1.4,10,2.2,7.5);stroke(-1.4,10,-2.2,7.5);stroke(2.2,7.5,3.76,6.86);
     float t=(u-v)*.70710678f;v=(u+v)*.70710678f;u=t;
    }break;
   case 5:
    ring(12,12,10);stroke(7.5,16.5,10,10);stroke(10,10,16.5,7.5);
    stroke(16.5,7.5,14,14);stroke(14,14,7.5,16.5);break;
   case 6:ring(10.5,10.5,7.8);stroke(16,16,22,22);break;
   }
   if(ink)masks[tab][j/4][i/4]++;
  }
 }
 for(int j=0;j<24;j++)for(int i=0;i<24;i++){
  uint32_t& dst=fb[(y+j)*WIDTH+x+i];dst=blendGlass(dst,color,masks[tab][j][i]*16);
 }
}

static void favoriteHeart(const App& a,int id,int x,int y,uint32_t ink){
 if(!a.favorites[id]){emblem(1,x,y,ink);return;}
 float t=id==a.favoriteGame?a.favoriteUs/340000.f:0;
 float radius=9.f+32.f*t*(1-t)*(t-.25f);
 for(int j=-17;j<=17;j++)for(int i=-17;i<=17;i++){
  int coverage=0;
  for(int v=0;v<3;v++)for(int u=0;u<3;u++){
   float X=(i+(u+.5f)/3)/radius,Y=(1-j-(v+.5f)/3)/radius;
   float q=X*X+Y*Y-1;
   if(q*q*q<X*X*Y*Y*Y)coverage++;
  }
  auto& c=fb[(y+12+j)*WIDTH+x+12+i];
  if(coverage)c=blendGlass(c,rgb(238,54,91),coverage*256/9);
 }
}
