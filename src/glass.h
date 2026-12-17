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
  int sheen=(h-j)*8/h;
  for(int i=0;i<w;++i){
   int dx=i<w-1-i?i:w-1-i;
   int side=dx<8?(8-dx)*(8-dx)/8:0;
   int u=(i+(i<w/2?side:-side))/2;
   uint32_t& b=fb[(y+j)*WIDTH+x+i];
   auto sample=frost[v*stride+u];
   auto fill=blendGlass(sample,rgb(12,14,19),hot?60:140);
   fill=blendGlass(fill,WHITE,(hot?48:10)+sheen);
   if(lift>0){
    int streak=i-w/2-int(velocity*2);
    if(streak<0)streak=-streak;
    int spec=streak<42?(42-streak)*(h-j)/h:0;
    fill=blendGlass(fill,WHITE,unsigned((23+spec)*lift));
   }
   int light=(hot?28:12)*(h-j)/h+3;
   auto edge=blendGlass(fill,WHITE,light+int(lift*20));
   auto inside=dx && dy?roundedPixel(edge,fill,i-1,j-1,w-2,h-2,r-1):edge;
   b=roundedPixel(b,inside,i,j,w,h,r);
  }
 }
}
static void option(const App& a,int x,int y,int w,int h,bool active){
 if(active){
  int d=int(a.hover*4);
  glass(x-d,y-d/2,w+2*d,h+2*(d/2),h>54?24:h/2,true);
 }else if(w>310)rect(x+16,y+h-1,w-32,1,rgb(52,54,60));
 else rect(x,y,w,h,PANEL,14);
}

static void selectedButton(const App& a,int x,int y,int w,int h,uint32_t color,int radius){
 int d=int(a.hover*5+.5f);
 rect(x-d,y-d/2,w+2*d,h+2*(d/2),color,radius+d/2);
}

static void keycap(const App& a,int x,int y,int w,int h,bool focus){
 if(focus){
  int lift=int(a.hover*3+.5f);
  x-=lift;y-=lift;w+=2*lift;h+=2*lift;
  for(int d=6;d>0;--d){
   for(int j=-d;j<h+d;++j)for(int i=-d;i<w+d;++i){
    if(i>=6 && i<w-6 && j>=6 && j<h-6)continue;
    auto& pixel=fb[(y+j)*WIDTH+x+i];
    pixel=roundedPixel(pixel,blendGlass(pixel,rgb(85,186,255),5*(7-d)),i+d,j+d,w+2*d,h+2*d,12+d);
   }
  }
  rect(x,y,w,h,rgb(181,226,255),12);
  rect(x+1,y+1,w-2,h-2,rgb(126,205,255),11);
 }else glass(x,y,w,h,12,false);
}
