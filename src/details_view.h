static void reader(const App& a){
 const auto& g=gameAt(selectedGame(a));
 const char* body=*g.about?g.about:"No description available.";
 for(int i=0;i<WIDTH*HEIGHT;i++)fb[i]=blendGlass(fb[i],BG,195);
 rect(319,39,642,642,rgb(67,69,77),29);
 rect(320,40,640,640,rgb(25,27,33),28);
 text(362,76,g.title,WHITE,1,918);
 rect(362,126,556,1,FOCUS);
 paragraph(362,146,548,14,body,a.descriptionLine);
 int lines=descriptionLines(body);
 if(lines>14){
  int h=420*14/lines;if(h<16)h=16;
  rect(916,146,4,420,FOCUS,2);
  rect(916,146+(420-h)*a.descriptionLine/(lines-14),4,h,WHITE,2);
 }
 rect(362,590,556,1,FOCUS);
 guide::row(lines>14?"Up/Down Scroll    L1/R1 Page    O Close":"O Close",610,false);
}

// Enlarge short headings with bilinear filtering of the display font.
static void gameTitle(const char* title,int width){
 if(width>780){paragraph(48,79,780,2,title);return;}
 int scale=width>585?780*256/width:340;
 int x=46;
 for(auto c=(const unsigned char*)title;*c;++c){
  int index=(*c>=32 && *c<=126?*c:63)-32;
  auto pixels=DISPLAY_BITMAP[index];
  for(int j=0;j*256<59*scale;++j)for(int i=0;i*256<55*scale;++i){
   int u=i*65536/scale,v=j*65536/scale;
   auto q=pixels+(v>>8)*56+(u>>8);
   int dx=u&255,dy=v&255;
   int alpha=((q[0]*(256-dx)+q[1]*dx)*(256-dy)+(q[56]*(256-dx)+q[57]*dx)*dy)>>16;
   auto& out=fb[(75+j)*WIDTH+x+i];
   if(alpha)out=blendGlass(out,WHITE,alpha);
  }
  x+=(DISPLAY_ADVANCE[index]*scale+128)/256;
 }
}
static void spinner(const App& a,int x,int y,int r){
 static constexpr int unit[][2]={{0,-100},{50,-87},{87,-50},{100,0},{87,50},{50,87},{0,100},{-50,87},{-87,50},{-100,0},{-87,-50},{-50,-87}};
 int d=r/4;
 for(int i=0;i<12;++i){
  int k=(i+a.spin/75000)%12,v=51+i*18;
  rect(x+r*unit[k][0]/100-d,y+r*unit[k][1]/100-d,2*d,2*d,rgb(v,v,v+6),d);
 }
}
static void galleryImage(const App& a,int id,int index,int x,int y,bool large){
 index=gallerySlot(a,id,index);if(index<0)return;
 int w=large?WIDTH:App::tw,h=large?HEIGHT:App::th,key=10*id+index;
 bool ready=large?a.loadedShot==key:a.thumbGame==id && a.thumbState[index]>0;
 if(!ready){
  rect(x,y,w,h,PANEL,10);
  spinner(a,x+w/2,y+h/2,large?28:16);
  return;
 }
 if(large){memcpy(fb,a.screenshot,sizeof(a.screenshot));return;}
 for(int row=0;row<h;++row){
  uint32_t* dst=fb+(y+row)*WIDTH+x;
  const uint32_t* src=a.thumbs[index]+row*w;
  int edge=row<10 || row>=h-10?10:0;
  memcpy(dst+edge,src+edge,(w-edge*2)*4);
  for(int i=0;i<edge;++i){
   dst[i]=roundedPixel(dst[i],src[i],i,row,w,h,10);
   int j=w-i-1;dst[j]=roundedPixel(dst[j],src[j],j,row,w,h,10);
  }
 }
}
static void detailsView(const App& a){
 int id=selectedGame(a),n=gallerySize(a,id);
 const Game& g=gameAt(id);
 char s[200];
 // The wide art runs to the top edge and fades into the media shelf.
 if(a.bannerGame!=id && coverPixels(a,id))artwork(a,id,740,35,216,288);
 snprintf(s,sizeof(s),"PS4    /    %s",*g.genres?g.genres:"Game");
 text(48,45,s,ACCENT,3,633);
 int titleW=0;
 for(const unsigned char* c=(const unsigned char*)g.title;*c;++c)titleW+=DISPLAY_ADVANCE[(*c>=32 && *c<=126?*c:63)-32];
 gameTitle(g.title,titleW);
 int j=jobFor(a,id);
 const char* action="Download game";
 if(!*g.url)action="No download available";
 else if(j>=0){
  JobState state=a.jobs[j].state;
  action=state==READY?"Install game":state==FAILED || state==CANCELLED?"Retry download":"View download";
 }
 const auto rating=ratings[id];
 int rx=48;
 if(rating.meta){
  uint32_t color=rating.meta>=75?rgb(138,221,122):rating.meta>=50?rgb(255,205,83):rgb(255,121,117);
  rect(rx,169,48,38,color,8);
  snprintf(s,sizeof(s),"%d",rating.meta);
  centered(rx,172,48,s,BG);
  text(rx+60,172,"Metacritic",WHITE);
  rx+=201;
 }
 if(rating.stars){
  if(rating.meta)rect(rx-18,176,1,24,MUTED);
  snprintf(s,sizeof(s),"%d.%02d / 5",rating.stars/100,rating.stars%100);
  text(rx,172,s,WHITE);
  text(rx+textWidth(s)+12,172,"PS Store",MUTED);
 }
 const char* labels[]={action,!(n+movieCount(id))?"Find trailers":a.showInfo?"Media":"Game info",a.favorites[id]?"Saved":"Favorite"};
 int left=48;
 const int order[]={0,2,1};
 for(int i:order){
  int icon=i==2?32:0;
  int w=textWidth(labels[i])+44+icon;
  bool enabled=i || *g.url;
  bool focus=enabled && !a.descFocus && !a.shotsFocus && (a.detailFocus==i || (i==2 && !*g.url && !a.detailFocus));
  if(focus)selectedButton(a,left,263,w,53,WHITE,26);
  else glass(left,263,w,53,26,false);
  if(icon)favoriteHeart(a,id,left+17,277,focus?BG:WHITE);
  centered(left+icon,275,w-icon,labels[i],focus?BG:enabled?WHITE:MUTED);
  left+=w+14;
 }
 glass(958,156,278,160,16,false);
 text(980,170,*g.publisher?g.publisher:"Publisher unknown",WHITE,3,1218);
 text(980,208,*g.date?g.date:"Date unavailable",MUTED,3);
 snprintf(s,sizeof(s),"%s    %s",g.id,g.region);
 text(980,240,s,MUTED,3,1218);
 if(g.size)sizeBadge(g,978,272);
 int movies=movieCount(id),total=n+movies;
 // Snap by section, retaining the last media selection.
 int shift=a.descFocus?390:115;
 if(a.descFocus){
  rect(0,0,WIDTH,HEIGHT,BG,0);
  text(48,22,g.title,MUTED,3,1200);
 }
 if(total && !a.showInfo){
  text(48,460-shift,"Media",WHITE);
  int pos=!a.shotsFocus && !a.descFocus?0:a.mediaClip>=0?a.mediaClip:movies+a.shot;
  snprintf(s,sizeof(s),"%d   /   %d",pos+1,total);
  text(1230-textWidth(s),460-shift,s,MUTED);
  int first=galleryStart(pos,total);
  for(int i=first;i<total && i<first+5;++i){
   int x=48+(i-first)*240;
   int top=504-shift-(i==pos?(int)(a.hover*6):0);
   if(a.shotsFocus && i==pos)rect(x-5,top-5,234,136,WHITE,14);
   if(i>=movies){galleryImage(a,id,i-movies,x,top,false);continue;}
   rect(x,top,224,126,PANEL,10);
   if(a.bannerGame==id){
    for(int y=0;y<126;y++)for(int u=0;u<224;u++){
     auto &out=fb[(y+top)*WIDTH+x+u];
     unsigned pixel=a.banner[(y*4+17)*App::bannerW+u*4+192];
     out=roundedPixel(out,blendGlass(pixel,BG,90+y),u,y,224,126,10);
    }
   }
   rect(x+90,top+25,44,44,WHITE,22);
   for(int dy=-10;dy<=10;dy++)rect(x+106,top+47+dy,18-(dy<0?-dy:dy)*16/10,1,BG);
   snprintf(s,sizeof(s),"Trailer %d",i+1);centered(x,top+82,224,s,WHITE);
  }
 }else{
  text(48,460-shift,"Game information",WHITE);
  field(48,497-shift,"Publisher",g.publisher);field(705,497-shift,"Released",g.date);
  field(48,539-shift,"Title ID",g.id);field(392,539-shift,"Region",g.region);
  field(705,539-shift,"Version",g.version);field(956,539-shift,"Firmware",g.firmware);
  if(j>=0)text(48,594-shift,a.jobs[j].message,MUTED,1,1220);
 }
 if(!a.descFocus){
  rect(48,542,1184,125,rgb(26,29,36),21);
  text(76,555,"Description",WHITE);
  text(1028,555,"More details",ACCENT);
  for(int k=-8;k<=8;k++)rect(1190+k,567+8-(k<0?-k:k),2,3,ACCENT);
  paragraph(76,593,1124,2,*g.about?g.about:"No description available.");
  for(int y=612;y<667;y++)for(int x=48;x<1232;x++){
   auto& pixel=fb[y*WIDTH+x];
   pixel=blendGlass(pixel,BG,(y-611)*256/55);
  }
 }else{
  text(48,284,"Description",WHITE);

  int lift=int(a.hover*4);
  rect(48-lift,332-lift,1184+2*lift,290+2*lift,WHITE,24);
  auto tint=rgb(24,27,33);
  rect(50-lift,334-lift,1180+2*lift,286+2*lift,tint,22);
  paragraph(82,361,1110,6,*g.about?g.about:"No description available.");
  for(int y=496;y<546;y++)for(int x=80;x<1200;x++){
   auto& out=fb[y*WIDTH+x];
   out=blendGlass(out,tint,(y-495)*256/50);
  }
  text(82,562,"More details",ACCENT);
  for(int k=-6;k<=6;k++)rect(232-(k<0?-k:k),578+k,3,1,WHITE);
 }
}
