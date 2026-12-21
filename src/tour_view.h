#pragma once
static float arrive(unsigned us,unsigned delay=0,unsigned length=480000){
 if(us<=delay)return 0;
 if(us-delay>=length)return 1;
 float t=1.f-(us-delay)/(float)length;
 return 1.f-t*t*t;
}
static void showcase(const App& a){
 unsigned us=a.tour.us;
 int scene=a.tour.step-1;
 const char* heading[]={"Overdrive Store","See it in motion","Your download queue"};
 const char* line1[]={"Browse the library, explore collections","Open a game for screenshots, trailers","Choose in-app or PS4 background"};
 const char* line2[]={"and save games to Favorites.","and a closer look at the story.","downloads before you confirm."};
 int lift=(int)(42*(1-arrive(us))) - (int)(34*arrive(us,3170000,330000));
 rect(0,0,WIDTH,HEIGHT,BG);
 // A soft pool of light behind the illustration, computed on short horizontal spans.
 for(int y=0;y<HEIGHT;++y){
  int dy=y-340;
  for(int x=500;x<WIDTH;x+=4){
   int dx=x-951;
   int weight=175000-dx*dx-dy*dy;
   if(weight<=0)continue;
   unsigned v=(unsigned)(weight/170)*(weight/170)/22000;
   uint32_t c=rgb(10+v/3,11+v*(scene==1?1:2)/2,14+v*2);
   uint32_t* d=fb+y*WIDTH+x;d[0]=d[1]=d[2]=d[3]=c;
  }
 }
 int x=66;
 text(x,206+lift,scene==0?"WELCOME   /   PS4":scene==1?"GAME DETAILS":"DOWNLOADS",ACCENT,3);
 text(x,251+lift,heading[scene],WHITE,2);
 int y=341+lift+(int)(24*(1-arrive(us,120000)));
 text(x,y,line1[scene],MUTED);text(x,y+39,line2[scene],MUTED);
 if(scene==0){
  for(int i=0;i<3;++i){
   int col=i==2?1:i*2,top=172+lift+(int)(103*(1-arrive(us,70000*i)))+(i==2?0:38);
   int left=684+col*153,w=i==2?216:190;
   if(i==2)rect(left-5,top-5,w+10,298,WHITE,16);
   int id=discoveryTile(a,i);
   if(id>=0 && coverPixels(a,id))artwork(a,id,left,top,w,i==2?288:252);
   else{
    int h=i==2?288:252;
    rect(left,top,w,h,rgb(26+col*10,55+col*14,82+col*12),13);
    int size=98;
    for(int j=0;j<size;++j)for(int k=0;k<size;++k){
     unsigned alpha=LOGO_PIXELS[(j*LOGO_H/size)*LOGO_W+k*LOGO_W/size]>>24;
     if(alpha>120)fb[(top+(h-size)/2+j)*WIDTH+left+(w-size)/2+k]=WHITE;
    }
   }
  }
 }else if(scene==1){
  int top=182+lift;
  rect(664,top,540,300,PANEL,24);
  if(a.bannerGame==selectedGame(a)){
   for(int j=0;j<300;++j)for(int k=0;k<540;++k){
    int pos=(top+j)*WIDTH+664+k;
    uint32_t c=a.banner[(j*App::bannerH/300)*App::bannerW+134+k*App::bannerH/300+(int)(45*arrive(us,0,3500000))];
    fb[pos]=roundedPixel(fb[pos],c,k,j,540,300,22);
   }
  }
  rect(887,top+103,94,94,BG,30);
  for(int i=0;i<34;++i)rect(922+i,top+128+2*i/3,1,45-4*i/3,WHITE);
  rect(697,top+270,474,5,FOCUS,2);rect(697,top+270,(int)(474*arrive(us,0,3500000)),5,ACCENT,2);
 }else{
  for(int i=0;i<3;++i){
   int top=161+lift+112*i+(int)(60*(1-arrive(us,i*110000)));
   int id=discoveryTile(a,i);
   rect(664,top,540,97,i?PANEL:FOCUS,20);
   int pct=(int)(100*arrive(us,250000+i*880000,1810000));
   char b[24];snprintf(b,sizeof(b),"%d%%",pct);
   if(id>=0)text(688,top+15,gameAt(id).title,WHITE,1,1090);
   text(1114,top+15,b,ACCENT);
   rect(688,top+65,490,6,BG,3);rect(688,top+65,490*pct/100,6,ACCENT,3);
  }
  text(674,506+lift,"PREVIEW",MUTED,3);
 }
 for(int i=0;i<3;++i){
  rect(67+i*157,568,146,5,FOCUS,2);
  if(i<=scene)rect(67+i*157,568,i<scene?146:(int)(146*us/3500000),5,ACCENT,2);
 }
 guide::row("X Next    L1 Previous    O Skip tour",638,false);
}
static void coach(const App& a){
 int i=a.tour.step-4;
 const auto& tip=lessons[i];
 int y=554+(int)(28*(1-arrive(a.tour.us,0,260000)));
 rect(0,540,WIDTH,180,BG);
 rect(48,y,1184,2,FOCUS);rect(48,y,(int)(1184*(i+arrive(a.tour.us))/13),2,ACCENT);
 char tag[96];snprintf(tag,sizeof(tag),"%02d   /   13      %s",i+1,tip.title);
 text(51,y+15,tag,ACCENT);
 text(51,y+55,tip.hint,WHITE,1,1034);
 glass(1043,y+32,187,58,26,true);
 const char* action=tip.key;
 for(auto& t:guide::tokens){
  size_t len=strlen(t.name);
  if(strncmp(action,t.name,len) || (action[len] && action[len]!=' '))continue;
  action+=len;while(*action==' ')++action;
  int w=guide::width(t.key);
  int x=1043+(187-w-(*action?10+textWidth(action):0))/2;
  guide::button(x,y+44,t.key);text(x+w+10,y+45,action);
  break;
 }
 guide::row("L1 Previous    R1 Next    O Skip tour",y+90,false);
}
