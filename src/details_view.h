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
 rect(48,99,1184,336,rgb(15,18,24),12);
 feature(a,id,292,99);
 // Darken the bright edge of the art behind the description.
 for(int x=292;x<759;++x){
  int amount=x<600?(x-292)*110/308:(759-x)*110/159;
  for(int y=99;y<435;++y){
   uint32_t& pixel=fb[y*WIDTH+x];uint32_t out=0xff000000;
   for(int c=0;c<24;c+=8){
    unsigned base=(rgb(15,18,24)>>c)&255;
    out|=((((pixel>>c)&255)*(255-amount)+base*amount)/255)<<c;
   }
   pixel=out;
  }
 }
 snprintf(s,sizeof(s),"PS4    /    %s",*g.genres?g.genres:"Game");
 text(80,119,s,ACCENT,3,633);
 int titleW=0;
 for(const unsigned char* c=(const unsigned char*)g.title;*c;++c)titleW+=DISPLAY_ADVANCE[(*c>=32 && *c<=126?*c:63)-32];
 if(titleW<680)text(78,146,g.title,WHITE,2,780);
 else paragraph(80,147,608,2,g.title);
 int j=jobFor(a,id);
 const char* action="Download game";
 if(!*g.url)action="No download available";
 else if(j>=0){
  JobState state=a.jobs[j].state;
  action=state==READY?"Install game":state==FAILED || state==CANCELLED?"Retry download":"View download";
 }
 const char* desc=*g.about?g.about:*g.publisher?g.publisher:"No description available.";
 paragraph(80,216,548,4,desc,a.descriptionLine);
 int lines=descriptionLines(desc);
 if(lines>4){
  int thumb=448/lines;if(thumb<12)thumb=12;
  rect(630,222,4,112,FOCUS,2);
  rect(630,222+(112-thumb)*a.descriptionLine/(lines-4),4,thumb,WHITE,2);
 }
 int buttonWidth=textWidth(action)+52;
 rect(80,357,buttonWidth,53,*g.url?WHITE:PANEL,26);
 centered(80,369,buttonWidth,action,*g.url?BG:MUTED);
 const char* video=movieCount(id)>0 || clipStart[id+1]-clipStart[id]>1?"R2   Trailers":"R2   Find trailers";
 int left=96+buttonWidth,w=textWidth(video)+42;
 glass(left,357,w,53,26,false);
 centered(left,369,w,video,WHITE);
 text(left+w+18,370,a.favorites[id]?"R3   Saved":"R3   Favorite",WHITE);
 if(g.size)sizeBadge(g,a.bannerGame==id?1010:872,370);
 if(n && !a.showInfo){
  text(48,450,"Screenshots",WHITE);
  snprintf(s,sizeof(s),"%d   /   %d",a.shot+1,n);
  text(1230-textWidth(s),450,s,MUTED);
  int first=galleryStart(a.shot,n);
  for(int i=first;i<first+5 && i<n;++i){
   int x=48+(i-first)*240;
   int top=496-(i==a.shot?(int)(a.hover*6):0);
   if(i==a.shot)rect(x-5,top-5,234,136,ACCENT,14);
   galleryImage(a,id,i,x,top,false);
  }
 }else{
  text(48,450,"Game information",WHITE);
  field(48,497,"Publisher",g.publisher);field(705,497,"Released",g.date);
  field(48,539,"Title ID",g.id);field(392,539,"Region",g.region);
  field(705,539,"Version",g.version);field(956,539,"Firmware",g.firmware);
  if(j>=0)text(48,594,a.jobs[j].message,MUTED,1,1220);
 }
}
