// Included by app.cpp so the renderer shares one font and drawing context.
static void shelfView(const App& a,int row,int y,int base,bool focused){
 if(row>=ROWS)return;
 const Shelf& shelf=shelves[row];
 char info[64];
 text(48,y,shelf.name,WHITE);
 if(focused){
  snprintf(info,sizeof(info),"%d  /  %d",a.card+1,shelf.count);
  text(1230-textWidth(info),y,info,MUTED);
 }
 for(int col=0;col<6;++col){
  int game=discoveryTile(a,base+col);
  if(game<0)break;
  int x=48+201*col,top=y+46;
  bool hot=focused && col==a.card%6;
  int lift=hot?(int)(a.hover*5):0;
  if(hot)rect(x-5-lift,top-5-2*lift,188+2*lift,188+2*lift,ACCENT,15);
  artwork(a,game,x-lift,top-2*lift,178+2*lift,178+2*lift);
  const Game& g=gameAt(game);
  if(g.size && focused)sizeBadge(g,x+7,top+133);
  if(top+183<634){
   char label[128];int used=0,n=0;
   while(g.title[n] && n<120){
    unsigned c=(unsigned char)g.title[n];
    used+=CAP_ADVANCE[(c>=32 && c<127?c:63)-32];
    if(used>161)break;
    label[n]=g.title[n];++n;
   }
   label[n]=0;if(g.title[n])strcat(label,"...");
   text(x,top+188,label,hot?WHITE:MUTED,3,x+178);
   if(hot)rect(x,top+219,33,3,ACCENT,1);
  }
 }
}
static void discoverView(const App& a){
 int shift=(int)a.rowOffset;
 if(a.shelf>=0){
  shelfView(a,a.shelf,112+shift,0,true);
  if(a.shelf+1<ROWS)shelfView(a,a.shelf+1,417+shift,6,false);
  else text(48,461,"End of Discover     /     Circle returns to the top",MUTED);
  return;
 }
 int id=featured[a.slide];const Game& g=gameAt(id);
 const char* decks[]={
  "Guide Kratos and his son Atreus through the wilds of the Norse realms.",
  "Ride with Arthur Morgan as the Van der Linde gang fights to stay together.",
  "Plan daring heists across Los Santos with Michael, Franklin and Trevor.",
  "Explore a world built from blocks. Build a home, brave the caves or create with friends.",
  "Follow a distant light through the dunes, alone or with a stranger at your side.",
  "Fight your way out of the Underworld with a little help from the gods of Olympus.",
  "Take one more leap with Madeline on her climb to the summit of Celeste Mountain.",
  "Descend into Hallownest and uncover the secrets of a fallen insect kingdom.",
  "Turn an overgrown plot into a farm and meet the people of Pelican Town.",
  "Sneak past a suspicious neighbor to find out what is hidden in his basement.",
  "Guide a lone boy through a world where every shadow could conceal a threat.",
  "Search a monochrome wilderness for your sister and outwit the traps in your path."
 };
 static_assert(sizeof(decks)/sizeof(*decks)==SLIDES,"Featured descriptions");
 // Extend the artwork under the navigation. Cache the shaded image between frames.
 constexpr int W=WIDTH,H=538;
 static uint32_t previous[W*H],last[W*H],backdrop[W*H];
 static int displayed=-1,prepared=-2,priorRow=0,currentRow=0;
 bool loaded=a.bannerGame==id;
 int image=loaded?id:-1;
 if(prepared!=image){
  prepared=image;
  for(int row=0;row<H;row++){
   constexpr int inset=38;
   const auto src=a.banner+((row<inset?0:row-inset)*App::bannerH/(H-inset))*App::bannerW;
   for(int x=0;x<W;x++){
    int fade=256;
    if(x>830)fade=256-(x-830)*95/(W-830);
    if(row<120)fade=fade*(row+26)/146;
    if(row>337)fade=fade*(H-row)/(H-337);
    if(x<610)fade=fade*(x<420?95:95+(x-420)*161/190)/256;
    backdrop[row*W+x]=blendGlass(BG,loaded?src[(x<900?x:900+(x-900)/2)*App::bannerW/1100]:PANEL,fade);
   }
  }
 }
 if(displayed!=id && a.slideFade && displayed>=0)memcpy(previous,last,sizeof(last));
 if(displayed!=id){
  priorRow=currentRow;
  currentRow=a.slide-railStart(a);
 }
 displayed=id;
 for(int row=0;row<H;row++)memcpy(fb+row*WIDTH,backdrop+row*W,W*4);
 if(!loaded && coverPixels(a,id))artwork(a,id,588,115,240,320);
 int y=147+shift/2;
 text(49,y,*g.genres?g.genres:"PS4",WHITE,3,625);
 int width=0;
 for(auto c=(const unsigned char*)g.title;*c;c++)width+=DISPLAY_ADVANCE[(*c>=32 && *c<=126?*c:63)-32];
 if(width<635)text(46,y+27,g.title,WHITE,2,697);
 else paragraph(48,y+27,468,2,g.title);
 paragraph(49,y+101,438,4,decks[a.slide]);
 bool view=!a.sidebar && a.heroFocus==0;
 bool save=!a.sidebar && a.heroFocus==1;
 if(view)selectedButton(a,48,y+236,162,56,WHITE,28);
 else glass(48,y+236,162,56,28,false);
 centered(48,y+248,162,"View game",view?BG:WHITE);
 if(save)selectedButton(a,221,y+236,a.favorites[id]?147:242,56,WHITE,28);
 else glass(221,y+236,a.favorites[id]?147:242,56,28,false);
 favoriteHeart(a,id,241,y+252,save?BG:WHITE);
 text(278,y+248,a.favorites[id]?"Saved":"Add to favorites",save?BG:WHITE);
 unsigned t=a.slideFade?(a.slideFade*256/430000):256;
 unsigned alpha=t*t*(768-2*t)>>16;
 for(int row=0;row<H;++row){
  auto dst=fb+row*WIDTH;
  if(a.slideFade)for(int x=0;x<W;++x)dst[x]=blendGlass(previous[row*W+x],dst[x],alpha);
  memcpy(last+row*W,dst,W*4);
 }
 // Keep the text baseline fixed even when only one image is ready.
 glass(923,106,313,382,30,false);
 int focusTop=112+74*currentRow;
 if(a.slideFade && (currentRow-priorRow==1 || priorRow-currentRow==1)){
  unsigned dt=a.slideFade<240000?a.slideFade:240000;
  int rest=256-int(dt*256/240000);
  focusTop+=(priorRow-currentRow)*74*rest*rest/65536;
 }
 if(a.heroFocus==2 && !a.sidebar)rect(928,focusTop-2,303,77,ACCENT,26);
 glass(930,focusTop,299,73,24,true);
 for(int i=0;i<5;i++){
  int game=discoveryTile(a,6+i),top=112+74*i;
  const char* name=gameAt(game).title;
  bool hot=game==id;
  if(hot){

   rect(1009,top+62,196,3,FOCUS,1);
   int fill=int(uint64_t(196)*a.elapsed/App::slideDuration);
   if(fill>0)rect(1009,top+62,fill,3,WHITE,1);
  }
  if(coverPixels(a,game))artwork(a,game,944,top+6,47,61);
  else{
   rect(944,top+6,47,61,rgb(42,44,50),10);
   emblem(0,955,top+24,MUTED);
  }
  int offset=0;
  for(int line=0;line<2 && name[offset];line++){
   char part[128];int n=0,w=0;
   while(name[offset+n] && n<120){
    unsigned c=(unsigned char)name[offset+n];
    w+=CAP_ADVANCE[(c>=32 && c<127?c:63)-32];
    if(w>(line?188:205))break;
    part[n]=name[offset+n];n++;
   }
   if(!line && name[offset+n])for(int j=n;j>0;--j)if(name[offset+j]==' '){n=j;break;}
   offset+=n;while(name[offset]==' ')offset++;
   part[n]=0;if(line && name[offset])strcat(part,"...");
   text(1009,top+(line?35:name[offset]?12:23),part,hot?WHITE:rgb(224,226,230),3,1218);
  }
 }
 shelfView(a,0,504+shift,0,false);
}
