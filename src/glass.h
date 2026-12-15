#pragma once
// Translucent vertical tint with a thin illuminated rim. Uses existing framebuffer pixels.
static uint32_t blendGlass(uint32_t b,uint32_t c,unsigned opacity){
 constexpr unsigned mask=0xff00ff;
 unsigned inv=256-opacity;
 return 0xff000000|((((b&mask)*inv+(c&mask)*opacity)>>8)&mask)|
   ((((b&0xff00)*inv+(c&0xff00)*opacity)>>8)&0xff00);
}
// Local backdrop only. Sample before writing the control so the lens cannot
// pick up its own highlights. The half-size texture is shared between draws.
static void glass(int x,int y,int w,int h,int r,bool hot,float lift=0,float velocity=0){
 constexpr int stride=WIDTH/2+2;
 static uint32_t frost[stride*(HEIGHT/2+2)];
 if(x<0 || y<0 || w<2 || h<2 || x+w>WIDTH || y+h>HEIGHT)return;
 if(r>31)r=31;
 if(r>w/2)r=w/2;
 if(r>h/2)r=h/2;
 for(int j=0;j<=h/2;j++){
  int sy=y+j*2;sy=sy<7?7:sy>HEIGHT-8?HEIGHT-8:sy;
  for(int i=0;i<=w/2;i++){
   int sx=x+i*2;sx=sx<7?7:sx>WIDTH-8?WIDTH-8:sx;
   auto q=fb+sy*WIDTH+sx;
   unsigned rb=0,g=0;
   for(int oy=-6;oy<=6;oy+=4)for(int ox=-6;ox<=6;ox+=4){
    uint32_t c=q[oy*WIDTH+ox];rb+=c&0xff00ff;g+=c&0xff00;
   }
   frost[j*stride+i]=0xff000000|((rb>>4)&0xff00ff)|((g>>4)&0xff00);
  }
 }
 for(int j=0;j<h;++j){
  int dy=j<h-1-j?j:h-1-j;
  int bend=dy<8?(8-dy)*(8-dy)/8:0;
  int v=(j+(j<h/2?bend:-bend))/2;
  int sheen=(j<10?(10-j)*(10-j)/5:0)+(h-1-j<5?5-(h-1-j):0);
  for(int i=0;i<w;++i){
   int dx=i<w-1-i?i:w-1-i;
   int side=dx<8?(8-dx)*(8-dx)/8:0;
   int u=(i+(i<w/2?side:-side))/2;
   uint32_t& b=fb[(y+j)*WIDTH+x+i];
   auto sample=frost[v*stride+u];
   auto fill=blendGlass(sample,rgb(12,14,19),hot?50:92);
   fill=blendGlass(fill,WHITE,(hot?56:19)+sheen+side);
   if(lift>0){
    int streak=i-w/2-int(velocity*2);
    if(streak<0)streak=-streak;
    int spec=streak<42?(42-streak)*(h-j)/h:0;
    fill=blendGlass(fill,WHITE,unsigned((23+spec)*lift));
   }
   int light=(h-j)*52/h+(i<w/2?w-i:i)*34/w;
   if(dx<r && dy<r)light+=((i<w/2)==(j<h/2))?65:12;
   auto edge=blendGlass(fill,WHITE,light+int(lift*58));
   auto inside=dx && dy?roundedPixel(edge,fill,i-1,j-1,w-2,h-2,r-1):edge;
   b=roundedPixel(b,inside,i,j,w,h,r);
  }
 }
}
static void option(const App& a,int x,int y,int w,int h,bool active){
 if(active){
  int d=int(a.hover*4);
  glass(x-d,y,w+2*d,h,h>54?24:h/2,true);
 }else if(w>310)rect(x+16,y+h-1,w-32,1,rgb(52,54,60));
 else rect(x,y,w,h,PANEL,14);
}
