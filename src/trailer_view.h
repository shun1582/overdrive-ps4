// Trailer links are generated alongside the catalog. No account data enters a URL.
static void trailerView(const App& a,int id){
 int start=clipStart[id],count=movieCount(id)+1;
 const Trailer& t=clips[start+a.qrIndex];
 rect(48,99,1184,535,rgb(19,22,30),22);
 feature(a,id,292,99);
 rect(48,323,1184,311,rgb(19,22,30),18);
 rect(76,256,486,54,BG,26);
 text(99,267,gameAt(id).title,WHITE,1,542);
 text(80,348,"TRAILERS",ACCENT,3);
 for(int i=0;i<count;++i){
  int y=383+i*51;bool active=i==a.clip;
  if(active)option(a,78,y,683,47,true);
  char name[100];if(i==count-1)snprintf(name,sizeof(name),"QR     %s",t.label);
  else snprintf(name,sizeof(name),"Play    /    Trailer %d",i+1);
  text(99,y+8,name,active?WHITE:MUTED);
  if(active)text(708,y+8,">",ACCENT);
 }
 if(*a.videoMessage)text(81,593,a.videoMessage,ACCENT,1,820);
 if(a.clip<count-1){
  centered(802,411,406,"Play on this PS4",WHITE);
  centered(802,454,406,"Video loads before playback",MUTED);
  return;
 }
 int scale=296/(t.side+8),width=t.side*scale;
 int left=1002-width/2,top=406-width/2;
 rect(841,245,322,322,0xffffffff,20);
 for(int y=0;y<t.side;++y)for(int x=0;x<t.side;++x){
  int bit=y*t.side+x;
  if(((unsigned char)t.bits[bit/8]>>(bit%8))&1)
   rect(left+scale*x,top+scale*y,scale,scale,0xff000000);
 }
 centered(820,581,364,clipStart[id+1]-start==a.qrIndex+1?"Scan to search on phone":"Scan to watch on phone",WHITE);
}
