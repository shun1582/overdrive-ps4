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
 // The wide art runs behind the navigation and fades into the media shelf.
 if(a.bannerGame!=id && coverPixels(a,id))artwork(a,id,734,111,216,288);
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
 const char* labels[]={action,!(n+movieCount(id))?"Find trailers":a.showInfo?"Media":"Game info",a.favorites[id]?"Saved":"Favorite"};
 int left=80;
 const int order[]={0,2,1};
 for(int i:order){
  int w=textWidth(labels[i])+44;
  bool enabled=i || *g.url;
  bool focus=enabled && !a.shotsFocus && (a.detailFocus==i || (i==2 && !*g.url && !a.detailFocus));
  if(focus)rect(left,357,w,53,WHITE,26);
  else glass(left,357,w,53,26,false);
  centered(left,369,w,labels[i],focus?BG:enabled?WHITE:MUTED);
  left+=w+14;
 }
 glass(958,254,278,160,16,false);
 text(980,268,*g.publisher?g.publisher:"Publisher unknown",WHITE,3,1218);
 text(980,306,*g.date?g.date:"Date unavailable",MUTED,3);
 snprintf(s,sizeof(s),"%s    %s",g.id,g.region);
 text(980,338,s,MUTED,3,1218);
 if(g.size)sizeBadge(g,978,370);
 int movies=movieCount(id),total=n+movies;
 if(total && !a.showInfo){
  text(48,450,"Media",WHITE);
  int pos=!a.shotsFocus?0:a.mediaClip>=0?a.mediaClip:movies+a.shot;
  snprintf(s,sizeof(s),"%d   /   %d",pos+1,total);
  text(1230-textWidth(s),450,s,MUTED);
  int first=galleryStart(pos,total);
  for(int i=first;i<total && i<first+5;++i){
   int x=48+(i-first)*240;
   int top=496-(i==pos?(int)(a.hover*6):0);
   if(a.shotsFocus && i==pos)rect(x-5,top-5,234,136,WHITE,14);
   if(i>=movies){galleryImage(a,id,i-movies,x,top,false);continue;}
   rect(x,top,224,126,PANEL,10);
   if(a.bannerGame==id){
    for(int y=0;y<126;y++)for(int u=0;u<224;u++){
     auto &out=fb[(y+top)*WIDTH+x+u];
     unsigned pixel=a.banner[(y*3+20)*App::bannerW+u*3+220];
     out=roundedPixel(out,blendGlass(pixel,BG,90+y),u,y,224,126,10);
    }
   }
   rect(x+90,top+25,44,44,WHITE,22);
   for(int dy=-10;dy<=10;dy++)rect(x+106,top+47+dy,18-(dy<0?-dy:dy)*16/10,1,BG);
   snprintf(s,sizeof(s),"Trailer %d",i+1);centered(x,top+82,224,s,WHITE);
  }
 }else{
  text(48,450,"Game information",WHITE);
  field(48,497,"Publisher",g.publisher);field(705,497,"Released",g.date);
  field(48,539,"Title ID",g.id);field(392,539,"Region",g.region);
  field(705,539,"Version",g.version);field(956,539,"Firmware",g.firmware);
  if(j>=0)text(48,594,a.jobs[j].message,MUTED,1,1220);
 }
}
