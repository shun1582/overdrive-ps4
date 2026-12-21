#include "gallery_sources.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "../generated/font.h"
#include "../generated/display_font.h"
#include "../generated/logo.h"
#include "catalog_select.h"
#include "../generated/discovery.h"
#include "../generated/ratings.h"
#include "../generated/screens.h"
#include "../generated/trailers.h"
#include "../generated/movies.h"
// Optional local media takes precedence, with online slots following.
static unsigned localShots[GAME_COUNT],localMovies[GAME_COUNT];
static char localDir[128];
void indexLocalMedia(const char* dir,const char* filename){
 if(strlen(filename)<15 || filename[9]!='-')return;
 int index=filename[10]-'0';
 if(index<0 || index>9)return;
 bool clip=!strcmp(filename+11,".mp4");
 if(clip?index>2:strcmp(filename+11,".jpg")!=0)return;
 for(int g=0;g<GAME_COUNT;++g)if(!strncmp(gameAt(g).id,filename,9)){
  snprintf(localDir,sizeof(localDir),"%s",dir);
  (clip?localMovies:localShots)[g]|=1u<<index;
 }
}
static const char* sourceAt(int g,int i,bool video){
 unsigned mask=(video?localMovies:localShots)[g];
 for(int bit=0;mask;mask>>=1,++bit)if(mask&1){
  if(i--==0){
   static char paths[2][192];
   snprintf(paths[video],192,"%s/%s-%d.%s",localDir,gameAt(g).id,bit,video?"mp4":"jpg");
   return paths[video];
  }
 }
 return video?movieIds[g][i]:gallerySource(screens[g],i);
}
const char* movieId(int key){return key<0 || key>=GAME_COUNT*3?nullptr:sourceAt(key/3,key%3,true);}
static int movieCount(int id){
 int n=__builtin_popcount(localMovies[id]),i=0;while(n<3 && movieIds[id][i++])++n;return n;
}
#include "../generated/caption.h"

static_assert(GAME_COUNT <= MAX_GAMES, "Increase result capacity for this catalog");
static uint32_t* fb;
static uint32_t rgb(unsigned r, unsigned g, unsigned b) {
    return 0xff000000u | (r << 16) | (g << 8) | b;
}
static const uint32_t BG = rgb(12,13,15), PANEL = rgb(27,29,35);
static const uint32_t WHITE = rgb(250,250,252), MUTED = rgb(181,182,186);
static const uint32_t ACCENT = rgb(167,212,255), FOCUS = rgb(54,55,59);
// Coverage is evaluated only in the four corner squares. The interior stays opaque.
static uint32_t roundedPixel(uint32_t back,uint32_t front,int x,int y,int w,int h,int r){
    int dx=r-1-(x<w-1-x?x:w-1-x);
    int dy=r-1-(y<h-1-y?y:h-1-y);
    if(dx<0 || dy<0)return front;
    if(dx*dx+dy*dy>=r*r)return back;
    if((dx+1)*(dx+1)+(dy+1)*(dy+1)<=r*r)return front;
    static unsigned char samples[32][32][32]={};
    int coverage=r<32?samples[r][dy][dx]:0;
    if(!coverage){
    for(int sy=1;sy<16;sy+=2)for(int sx=1;sx<16;sx+=2){
        int px=16*dx+sx,py=16*dy+sy;
        coverage+=px*px+py*py<=256*r*r;
    }
    if(r<32)samples[r][dy][dx]=(unsigned char)coverage;
    }
    uint32_t out=0xff000000;
    for(int shift=0;shift<24;shift+=8){
        unsigned value=((front>>shift)&255)*coverage+((back>>shift)&255)*(64-coverage);
        out|=((value+32)>>6)<<shift;
    }
    return out;
}
static void rect(int x,int y,int w,int h,uint32_t color,int radius=-1){
    if(w<=0 || h<=0)return;
    if(radius<0)radius=(color==PANEL || color==FOCUS)?12:0;
    if(radius>w/2)radius=w/2;
    if(radius>h/2)radius=h/2;
    int first=x<0?-x:0,last=x+w>WIDTH?WIDTH-x:w;
    for(int row=y<0?-y:0;row<h && y+row<HEIGHT;++row){
        uint32_t* scan=fb+(y+row)*WIDTH;
        bool corners=row<radius || row>=h-radius;
        for(int col=first;col<last;++col){
            uint32_t& dest=scan[x+col];
            dest=corners && (col<radius || col>=w-radius)
                ?roundedPixel(dest,color,col,row,w,h,radius):color;
        }
    }
}

static void line(int x0,int y0,int x1,int y1,uint32_t c){
 int dx=x1-x0,dy=y1-y0,n=(dx<0?-dx:dx)>(dy<0?-dy:dy)?(dx<0?-dx:dx):(dy<0?-dy:dy);
 if(!n)return;for(int i=0;i<=n;++i)rect(x0+dx*i/n,y0+dy*i/n,2,2,c);
}
static void text(int x, int y, const char* s, uint32_t color = WHITE,
                 int scale = 1, int limit = WIDTH - 48) {
    for (; *s; ++s) {
        unsigned c = (unsigned char)*s;
        if (c < 32 || c > 126) c = '?';
        const int index = c - 32, advance = scale==3?CAP_ADVANCE[index]:scale==2?DISPLAY_ADVANCE[index]:FONT_ADVANCE[index];
        const int gw=scale==3?CAP_W:scale==2?56:FONT_W, gh=scale==3?CAP_H:scale==2?60:FONT_H;
        const unsigned char* bitmap=scale==3?CAP_BITMAP[index]:scale==2?DISPLAY_BITMAP[index]:FONT_BITMAP[index];
        if (x + advance > limit) break;
        for (int yy = 0; yy < gh; ++yy)
            for (int xx = 0; xx < gw; ++xx) {
                unsigned a = bitmap[yy * gw + xx];
                if (!a) continue;
                for (int dy = 0; dy < 1; ++dy)
                    for (int dx = 0; dx < 1; ++dx) {
                        int px = x + xx + dx, py = y + yy + dy;
                        if (px < 0 || px >= limit || px >= WIDTH || py < 0 || py >= HEIGHT) continue;
                        uint32_t back = fb[py * WIDTH + px], out = 0xff000000u;
                        for (int shift = 0; shift < 24; shift += 8) {
                            unsigned v = (((color >> shift) & 255) * a + ((back >> shift) & 255) * (255 - a)) / 255;
                            out |= v << shift;
                        }
                        fb[py * WIDTH + px] = out;
                    }
            }
        x += advance;
    }
}
static const char* GENRES[]={"All genres","Action","Adventure","Role Playing","Shooter","Puzzle","Sport","Racing","Strategy","Simulation","Horror","Platformer"};
static const char* REGIONS[]={"All regions","USA","EUR","JAP","ASI","Unknown"};
static const char* SORTS[]={"Title A-Z","Title Z-A","Smallest first","Largest first","Newest release","Most popular"};
static const char* KEYS="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -'";
static bool contains(const char* text,const char* needle) {
 if (!*needle) return true;
 for (;*text;++text) { const char* a=text; const char* b=needle;
  while (*a && *b && tolower((unsigned char)*a)==tolower((unsigned char)*b)) {++a;++b;}
  if (!*b) return true;
 } return false;
}
static Game dynamicGames[GAME_COUNT];
static bool dynamicReady=false;
Game& catalogEntry(int i){
 if(!dynamicReady){memcpy(dynamicGames,GAMES,sizeof(GAMES));dynamicReady=true;}
 return dynamicGames[i];
}
const Game& gameAt(int i) {return catalogEntry(i<0 || i>=GAME_COUNT?0:i);}
int catalogCount() {return GAME_COUNT;}
constexpr int ROWS=sizeof(shelves)/sizeof(*shelves),SLIDES=sizeof(featured)/sizeof(*featured);
int shotCount(int game){
 if(game<0 || game>=GAME_COUNT)return 0;
 int n=__builtin_popcount(localShots[game]),i=0;while(n<10 && screens[game][i++])++n;return n;
}
const char* shotUrl(int key){return sourceAt(key/10,key%10,false);}
static constexpr int order[]={5,0,6,1,2,3,4};
static constexpr int position[]={1,3,4,5,6,0,2};
static int railStart(const App& a){return a.slide<2?0:a.slide>SLIDES-3?SLIDES-5:a.slide-2;}
int discoveryTile(const App& a,int slot){
 if(a.shelf<0 && slot>=6 && slot<11)return featured[railStart(a)+slot-6];
 int row=(a.shelf<0?0:a.shelf)+slot/6;
 if(row>=ROWS || (a.shelf<0 && slot>=6))return -1;
 int n=(row==a.shelf?a.card/6*6:0)+slot%6;
 return n<shelves[row].count?shelves[row].ids[n]:-1;
}
int selectedGame(const App& a) {
 if(a.discover)return a.shelf<0?featured[a.slide]:shelves[a.shelf].ids[a.card];
 return a.count>0?a.matches[a.selected]:-1;
}
void rebuildResults(App& a) {
 a.count=0;a.selected=0;a.initialized=true;
 for(int i=0;i<GAME_COUNT && a.count<MAX_GAMES;++i) {
  const Game& g=gameAt(i);
  if(a.favoritesOnly && !a.favorites[i])continue;
  if(a.installedOnly && !a.installed[i])continue;
  if (!contains(g.title,a.query) && !contains(g.id,a.query)) continue;
  if (a.genre && !contains(g.genres,GENRES[a.genre])) continue;
  if (a.region && (a.region==5?*g.region!=0:strcmp(g.region,REGIONS[a.region])!=0)) continue;
  if (!a.installedOnly && a.availability && !*g.url) continue;
  a.matches[a.count++]=i;
 }
 // Offline editorial ranking. Preserve title order for unranked games.
 static int rank[MAX_GAMES];
 if(a.sort==5){
  int next=1;
  for(int id:featured)if(!rank[id])rank[id]=next++;
  for(int id:row0)if(!rank[id])rank[id]=next++;
  for(int i=0;i<GAME_COUNT;++i)if(!rank[i])rank[i]=MAX_GAMES;
 }
 for(int i=1;i<a.count;++i){int v=a.matches[i],j=i;const Game& g=gameAt(v);
  while(j>0){const Game& prev=gameAt(a.matches[j-1]);int cmp=strcmp(prev.title,g.title);
   bool after=a.sort==5?rank[a.matches[j-1]]>rank[v]:a.sort==1?cmp<0:a.sort==2?prev.size>g.size:a.sort==3?prev.size<g.size:a.sort==4?strcmp(prev.date,g.date)<0:cmp>0;
   if(!after)break;a.matches[j]=a.matches[j-1];--j;}a.matches[j]=v;
 }
}
const char* jobStateName(JobState s) {
 const char* names[]={"Empty","Queued","Downloading","Checking","Ready to install","Installing","Installing on PS4","Failed","Cancelled","Installed","Paused","PS4 background","Status unknown"};
 return names[(int)s];
}
static int jobFor(const App& a,int game) { for(int i=0;i<MAX_JOBS;++i) if(a.jobs[i].game==game && a.jobs[i].state!=EMPTY)return i; return -1; }
static int wrapLine(const char* str,int width){
 int n=0,space=-1,used=0;
 while(str[n] && n<190){
  unsigned c=(unsigned char)str[n];
  int advance=FONT_ADVANCE[(c>=32 && c<=126?c:63)-32];
  if(used+advance>width-25)break;
  if(str[n]==' ')space=n;
  used+=advance;++n;
 }
 return str[n] && space>0?space:n;
}
static int descriptionLines(const char* str){
 int lines=0;
 while(*str){
  str+=wrapLine(str,548);
  while(*str==' ')++str;
  ++lines;
 }
 return lines;
}
static void accountView(const App& a);
static void accountInput(App& a,unsigned p);
static void eraseFields(App& a);
#include "tour.h"
static void sourceInput(App&,unsigned);
struct Commands {
 const char* label[8];
 unsigned button[8];
 int count=0;
 void add(const char* name,unsigned key){label[count]=name;button[count++]=key;}
};
static Commands commands(const App& a){
 Commands list{};
 if(a.queue){
  auto state=a.jobs[a.jobSelected].state;
  if(state==PAUSED || state==QUEUED || state==DOWNLOADING)
   list.add(state==PAUSED?"Resume":"Pause",TRIANGLE);
  if(state==CHECKING || state==QUEUED || state==DOWNLOADING)list.add("Cancel download",SQUARE);
  else if(state!=EMPTY && state!=INSTALLING && state!=SUBMITTED)list.add("Clear entry",SQUARE);
 }else if(!a.settings){
  if(a.count)list.add(a.favorites[selectedGame(a)]?"Remove favorite":"Add favorite",R3);
  if(a.details && a.count){
   list.add("Trailers",R2);
   if(gallerySize(a,selectedGame(a))){
    list.add("Open screenshot",SQUARE);
    list.add(a.showInfo?"Media":"Game information",L2);
   }
   list.add("Downloads",TRIANGLE);
  }else{
   list.add("Search",SQUARE);
   list.add("Filters",TRIANGLE);
   if(!a.discover)list.add(a.grid?"List view":"Grid view",R2);
   if(a.installedOnly)list.add("Refresh",L3);
  }
 }
 list.add("Exit Overdrive",OPTIONS);
 return list;
}
static bool canOpenActions(const App& a){
 return !a.tour.step && !a.search && !a.filters && !a.sidebar && !a.confirm &&
  !a.sources.page && !a.accountMode && !a.cleanupConfirm && !a.diagnostics &&
  !a.fullscreen && !a.playing && a.clip<0;
}
static void startSearch(App& a){
 a.browseIndex=a.selected;
 a.browseGenre=a.genre;a.browseRegion=a.region;a.browseAvailability=a.availability;
 a.browseFavorites=a.favoritesOnly;a.browseInstalled=a.installedOnly;
 a.favoritesOnly=a.installedOnly=false;
 a.genre=a.region=a.availability=0;
 a.search=true;a.inResults=false;a.query[0]=0;
 rebuildResults(a);
}
static void closeSearch(App& a){
 a.search=a.inResults=a.returnToSearch=false;a.query[0]=0;
 a.genre=a.browseGenre;a.region=a.browseRegion;a.availability=a.browseAvailability;
 a.favoritesOnly=a.browseFavorites;a.installedOnly=a.browseInstalled;
 rebuildResults(a);
 if(a.browseIndex<a.count)a.selected=a.browseIndex;
}
static void input(App& a,uint32_t buttons) {
 a.spin=(a.spin+a.frameUs)%900000;
 if(a.details && a.count && a.shot>=gallerySize(a,selectedGame(a)))a.shot=0;
 if(!a.details){a.reading=a.descFocus=false;a.mediaClip=-1;a.detailFocus=0;a.shotsFocus=false;a.showInfo=false;a.descriptionLine=0;a.shot=0;a.fullscreen=false;}
 if(!a.initialized) rebuildResults(a);
 // Approximate exponential easing with a 36 ms time constant.
 float t=a.frameUs/36000.f;
 float ease=t>=4?1.f:1.f-1.f/(1.f+t+t*t*(0.5f+t/6.f));
 a.focusRow+=((a.selected%6)*65-a.focusRow)*ease;
 int tab=a.sidebar?a.nav:a.queue?2:(a.search || a.returnToSearch)?6:a.settings?4:a.installedOnly?3:a.favoritesOnly?1:a.discover?5:0;
 a.buttons=buttons;uint32_t p=buttons&~a.previous;a.previous=buttons;if(p)++a.presses;
 int sx=(int)a.stickX-128,sy=(int)a.stickY-128;uint32_t direction=0;
 if(a.connected){int ax=sx<0?-sx:sx,ay=sy<0?-sy:sy;if(ax>64 || ay>64)direction=ax>ay?(sx<0?LEFT:RIGHT):(sy<0?UP:DOWN);}
 if(direction!=a.stickDirection){a.stickDirection=direction;a.stickFrames=0;p|=direction;}
 else if(direction){++a.stickFrames;if(a.stickFrames>=24 && (a.stickFrames-24)%8==0)p|=direction;}
 a.favoriteUs=a.favoriteUs>a.frameUs?a.favoriteUs-a.frameUs:0;
 if(a.reading){
  if(p&(CIRCLE|CROSS)){a.reading=false;return;}
  int last=descriptionLines(gameAt(selectedGame(a)).about)-14;
  a.descriptionLine+=(p&UP)?-1:(p&DOWN)?1:(p&L1)?-13:(p&R1)?13:0;
  if(a.descriptionLine>last)a.descriptionLine=last;
  if(a.descriptionLine<0)a.descriptionLine=0;
  return;
 }
 if(a.actionsOpen){
  Commands list=commands(a);
  if(a.queue && (a.jobs[a.jobSelected].game!=a.menuJob || int(a.jobs[a.jobSelected].state)!=a.menuState)){
   a.actionsOpen=false;return;
  }
  if(a.actionRow>=list.count || (p&(CIRCLE|OPTIONS))){a.actionsOpen=false;return;}
  if((p&UP) && a.actionRow>0)--a.actionRow;
  if((p&DOWN) && a.actionRow+1<list.count)++a.actionRow;
  if(!(p&CROSS))return;
  a.actionsOpen=false;
  p=list.button[a.actionRow];
  if(p==OPTIONS){eraseFields(a);a.exitRequested=true;return;}
 }else if((p&OPTIONS) && canOpenActions(a)){
  a.toolbar=-1;
  a.menuJob=a.jobs[a.jobSelected].game;
  a.menuState=int(a.jobs[a.jobSelected].state);
  a.actionsOpen=true;a.actionRow=0;return;
 }
 if(a.tour.step){tourInput(a,p);return;}
 if(!a.playing && !a.accountMode && !a.fullscreen && !a.confirm)a.completedUs=a.completedUs>a.frameUs?a.completedUs-a.frameUs:0;
 if(a.details && a.count && !a.confirm && !a.queue && !a.fullscreen){
  if(a.clip<0){
   int game=selectedGame(a);
   if(p&(L1|R1)){a.reading=true;a.descriptionLine=0;return;}
   bool downloads=*gameAt(game).url;
   if(!downloads && !a.detailFocus)a.detailFocus=2;
   int movies=movieCount(game),shots=gallerySize(a,game);
   if(a.shotsFocus && ((!shots && !movies) || a.showInfo))a.shotsFocus=false;
   if(a.descFocus){
    if(p&(UP|CIRCLE)){a.descFocus=false;a.shotsFocus=!a.showInfo && (movies || shots);}
    else if(p&CROSS){a.reading=true;a.descriptionLine=0;}
    return;
   }
   if(a.shotsFocus){
    if(p&DOWN){a.shotsFocus=false;a.descFocus=true;return;}
    if(p&(UP|CIRCLE)){a.shotsFocus=false;return;}
    if(!shots && a.mediaClip<0)a.mediaClip=0;
    if(p&(LEFT|RIGHT)){
     int total=movies+shots;
     int pos=a.mediaClip>=0?a.mediaClip:movies+a.shot;
     pos=(pos+((p&LEFT)?total-1:1))%total;
     a.mediaClip=pos<movies?pos:-1;
     a.shot=pos<movies?0:pos-movies;return;
    }
    if((p&CROSS) && a.mediaClip>=0){
     a.clip=a.mediaClip;a.qrIndex=0;a.videoMessage="";a.playing=true;a.videoReady=false;a.videoBytes=0;return;
    }
    if(p&CROSS)p=SQUARE;
   }else{
    if(p&LEFT){if(a.detailFocus==1)a.detailFocus=2;else if(downloads)a.detailFocus=0;return;}
    if(p&RIGHT){a.detailFocus=a.detailFocus?1:2;return;}
    if((p&DOWN) && (a.showInfo || !(movies || shots))){a.descFocus=true;return;}
    if((p&DOWN) && !a.showInfo && (movies || shots)){
     a.shotsFocus=true;a.mediaClip=movies?0:-1;a.shot=0;return;
    }
    if(p&CROSS){
     if(a.detailFocus==1){
      if(movies || shots)a.showInfo=!a.showInfo;
      else {a.clip=0;a.qrIndex=0;}
      return;
     }
     if(a.detailFocus==2)p=R3;
    }
   }
  }
  int id=selectedGame(a),n=movieCount(id)+1;
  if(a.clip>=0){
   if(a.playing){
    if(a.videoReady){
     a.showControls=a.showControls>a.frameUs?a.showControls-a.frameUs:0;
     if(p)a.showControls=3500000;
     if(p&CROSS)a.paused=!a.paused;
     if(p&SQUARE)a.muted=!a.muted;
     if(p&LEFT)a.jumpSeconds=-10;
     if(p&RIGHT)a.jumpSeconds=10;
     if(p&TRIANGLE)a.jumpSeconds=-999;
    }
    if(p&(CIRCLE|R2)){a.playing=a.videoReady=false;a.videoMessage="";if(p&CIRCLE)a.clip=-1;}
    return;
   }
   if(p&(CIRCLE|R2)){a.clip=-1;a.videoMessage="";return;}
   if(a.clip==n-1 && (p&(LEFT|RIGHT))){
    int codes=clipStart[id+1]-clipStart[id];
    a.qrIndex=(a.qrIndex+((p&LEFT)?codes-1:1))%codes;
    return;
   }
   if(p&(UP|LEFT|DOWN|RIGHT)){a.clip=(a.clip+((p&(UP|LEFT))?n-1:1))%n;a.videoMessage="";}
   if((p&CROSS) && a.clip<n-1){a.playing=true;a.videoBytes=0;a.videoMessage="";}
   return;
  }
  if(p&R2){a.clip=0;a.qrIndex=0;a.videoMessage="";a.playing=n>1;a.videoReady=false;a.videoBytes=0;return;}
 }else {a.clip=-1;a.playing=false;}
 if(a.sources.page){sourceInput(a,p);return;}
 if(a.accountMode){accountInput(a,p);return;}
 if(a.queue && a.returnToSearch && !a.confirm){
  a.details=false;closeSearch(a);
 }
 if(canOpenActions(a) && !a.details){
  if(!a.settings && !a.queue && !a.discover){
   if(a.toolbar>=0){
    if(p&LEFT)a.toolbar=0;
    if(p&RIGHT)a.toolbar=1;
    if(p&CROSS){
     if(a.toolbar==0)a.filters=true;
     else {a.grid=!a.grid;a.viewDirty=true;}
     a.toolbar=-1;return;
    }
    if(!(p&(DOWN|UP|CIRCLE|L2|SQUARE|TRIANGLE)))return;
    a.toolbar=-1;
    if(p&DOWN)return;
   }else if((p&UP) && a.selected<(a.grid?6:1)){
    a.toolbar=0;return;
   }
  }
  bool top=a.settings?a.settingsRow==0:a.queue?a.jobSelected==0:a.discover?a.shelf<0:a.selected<(a.grid?6:1);
  if(((p&UP) && top && !(a.discover && a.heroFocus==2 && a.slide>0)) || ((p&CIRCLE) && !a.settings && !a.queue && (!a.discover || a.shelf<0))){
   a.sidebar=true;a.nav=tab;return;
  }
 }
 if(a.settings && !a.sidebar && (!(p&L2) || a.cleanupConfirm)){
  if(a.cleanupConfirm){if(p&CIRCLE)a.cleanupConfirm=false;if(p&CROSS){a.action=CLEAN_PACKAGES;a.cleanupConfirm=false;}return;}
  if(p&CIRCLE){a.settings=false;return;}
  if(p&UP)a.settingsRow=(a.settingsRow+6)%7;if(p&DOWN)a.settingsRow=(a.settingsRow+1)%7;
  if(a.settingsRow==4 && !a.busy){

   if((p&SQUARE) && a.offerLocal){a.accountMode=4;return;}
  }
  if(p&LEFT || p&RIGHT || p&CROSS){
   if(a.settingsRow==0){a.grid=!a.grid;a.viewDirty=true;}
   if(a.settingsRow==1){a.sort=(a.sort+(p&LEFT?5:1))%6;a.settingsDirty=true;rebuildResults(a);}
   if(a.settingsRow==2){a.backgroundDownload=!a.backgroundDownload;a.settingsDirty=true;}
   if(a.settingsRow==3 && p&CROSS)a.cleanupConfirm=true;
   if(a.settingsRow==6 && (p&CROSS)){a.sources.page=1;a.sources.row=0;a.sources.message[0]=0;return;}
   if(a.settingsRow==5 && (p&CROSS)){beginTour(a,true);return;}
   if(a.settingsRow==4 && (p&CROSS) && !a.busy){
    eraseFields(a);a.method=a.browser=0;a.accountMode=(a.signedIn || a.legacy || a.clearSaved)?3:7;
   }
  }return;
 }
 if(!a.confirm && (!a.search || a.sidebar) && !a.filters && !a.details && !a.diagnostics){
  if(p&L2){if(!a.sidebar)a.nav=tab;a.sidebar=!a.sidebar;return;}
  if(a.sidebar){
   if(p&LEFT)a.nav=order[(position[a.nav]+6)%7];if(p&RIGHT)a.nav=order[(position[a.nav]+1)%7];
   if(p&CIRCLE){a.sidebar=false;return;}
   if(p&(CROSS|DOWN)){
    if(a.search){
     if(a.nav==6){a.sidebar=false;return;}
     closeSearch(a);
    }
    if(a.nav==6){
     a.sidebar=a.discover=a.settings=a.queue=false;
     startSearch(a);return;
    }
    a.heroFocus=0;
    if(a.nav==5){a.shelf=-1;a.card=0;a.elapsed=0;a.genre=a.region=a.availability=0;a.query[0]=0;}
    if(a.nav==3){a.rescan=true;a.genre=a.region=0;a.query[0]=0;}
    a.discover=a.nav==5;a.queue=a.nav==2;a.settings=a.nav==4;a.favoritesOnly=a.nav==1;a.installedOnly=a.nav==3;if(a.nav==0)a.restoreFilters();if(!a.queue && !a.settings)rebuildResults(a);a.sidebar=false;}return;
  }
  if(!a.queue && !a.discover && p&R2){a.grid=!a.grid;a.viewDirty=true;return;}
 }
 if(a.confirm) {
  int currentJob=jobFor(a,selectedGame(a));bool localInstall=currentJob>=0 && a.jobs[currentJob].state==READY;
  if(!localInstall && (p&LEFT || p&RIGHT)){a.backgroundDownload=!a.backgroundDownload;}
  if(p&CIRCLE)a.confirm=false;
  if(p&CROSS){int g=selectedGame(a);int j=jobFor(a,g);a.action=(j>=0 && a.jobs[j].state==READY)?INSTALL_PACKAGE:a.backgroundDownload?ADD_BACKGROUND:ADD_DOWNLOAD;a.actionGame=g;a.confirm=false;a.queue=true;a.details=false;if(a.returnToSearch)closeSearch(a);}
  return;
 }
 if(a.search) {
  if((p&(L2|CIRCLE)) || ((p&UP) && (a.inResults?a.selected==0:a.key<10))){
   a.sidebar=true;a.nav=6;return;
  }
  if(p&R2){a.systemKeys=true;a.keyboardError=false;return;}
  int n=(int)strlen(a.query);

  if(!a.count)a.inResults=false;
  if(a.inResults){
   if(p&RIGHT){a.inResults=false;return;}
   if((p&UP) && a.selected>0)--a.selected;
   if((p&DOWN) && a.selected+1<a.count)++a.selected;
   if(p&CROSS){a.search=false;a.details=true;a.returnToSearch=true;return;}
  }else if((p&LEFT) && a.key%10==0 && a.count){a.inResults=true;return;}
  if(p&TRIANGLE){a.query[0]=0;rebuildResults(a);}
  if(p&SQUARE && n){a.query[n-1]=0;rebuildResults(a);}
  if(a.inResults)return;
  if(p&LEFT)a.key=(a.key+39)%40;if(p&RIGHT)a.key=(a.key+1)%40;
  if(p&UP)a.key=(a.key+30)%40;if(p&DOWN)a.key=(a.key+10)%40;
  n=(int)strlen(a.query);
  if(p&CROSS){if(a.key==39){if(a.count)a.inResults=true;else {a.sidebar=true;a.nav=6;}return;}if(n<48){a.query[n]=KEYS[a.key];a.query[n+1]=0;rebuildResults(a);}}
  return;
 }
 if(a.filters) {
  if(p&CIRCLE || p&TRIANGLE){a.filters=false;return;}
  if(p&UP)a.filterRow=(a.filterRow+4)%5;if(p&DOWN)a.filterRow=(a.filterRow+1)%5;
  int delta=(p&LEFT)?-1:((p&RIGHT || p&CROSS)?1:0);
  if(delta && a.filterRow==4){a.favoritesOnly=!a.favoritesOnly;a.rememberFilters();rebuildResults(a);return;}
  if(delta){int* v=a.filterRow==0?&a.genre:a.filterRow==1?&a.region:a.filterRow==2?&a.availability:&a.sort;int n=a.filterRow==0?12:a.filterRow==1?6:a.filterRow==2?2:6;*v=(*v+delta+n)%n;a.rememberFilters();rebuildResults(a);}return;
 }
 if(a.queue) {
  if(p&CIRCLE){a.queue=false;return;}
  if((p&(UP|DOWN)) || a.jobs[a.jobSelected].game<0){
   int step=(p&UP)?MAX_JOBS-1:1;
   for(int n=0;n<MAX_JOBS;++n){a.jobSelected=(a.jobSelected+step)%MAX_JOBS;if(a.jobs[a.jobSelected].game>=0)break;}
  }
  Job& j=a.jobs[a.jobSelected];
  if(p&TRIANGLE && (j.state==QUEUED || j.state==DOWNLOADING)){a.action=PAUSE_DOWNLOAD;a.actionGame=j.game;}
  if(p&TRIANGLE && j.state==PAUSED){a.action=ADD_DOWNLOAD;a.actionGame=j.game;}
  if(p&SQUARE && (j.state==QUEUED || j.state==DOWNLOADING || j.state==CHECKING)){a.action=CANCEL_DOWNLOAD;a.actionGame=j.game;}
  if(p&SQUARE && j.game>=0 && (j.state==READY || j.state==FAILED || j.state==CANCELLED || j.state==INSTALLED || j.state==PAUSED || j.state==BACKGROUND || j.state==UNVERIFIED)){a.action=REMOVE_DOWNLOAD;a.actionGame=j.game;}
  if(p&CROSS && j.game>=0 && (j.state==READY || j.state==FAILED || j.state==CANCELLED || j.state==PAUSED)) {
   // Restore the selected item even if it is outside the current filters.
   a.discover=false;a.genre=a.region=a.availability=0;a.favoritesOnly=false;a.installedOnly=false;a.query[0]=0;rebuildResults(a);
   for(int i=0;i<a.count;++i)if(a.matches[i]==j.game)a.selected=i;
   a.queue=false;a.returnToSearch=false;a.details=true;a.confirm=true;
  }return;
 }
 if(a.diagnostics){if(p&CIRCLE)a.diagnostics=false;return;}
 if(a.installedOnly && !a.details && p&L3){
  a.rescan=true;
  if(a.query[0] || a.genre || a.region){a.query[0]=0;a.genre=a.region=0;rebuildResults(a);}
  return;
 }
 if(a.details && !a.fullscreen && (p&L3)){a.retryImage=true;return;}
 if(a.details && a.count && gallerySize(a,selectedGame(a))){

  int n=gallerySize(a,selectedGame(a));
  if((p&L2) && !a.fullscreen){a.showInfo=!a.showInfo;a.shotsFocus=false;return;}
  if(p&SQUARE){a.showInfo=false;a.fullscreen=!a.fullscreen;return;}
  if(p&(LEFT|RIGHT)){a.showInfo=false;a.shot=(a.shot+((p&LEFT)?n-1:1))%n;return;}
  if(a.fullscreen){if(p&CIRCLE)a.fullscreen=false;return;}
 }
 if(p&R3 && a.count){int id=selectedGame(a);a.favorites[id]=!a.favorites[id];a.favoriteGame=id;a.favoriteUs=a.favorites[id]?340000:0;a.favoritesDirty=true;
  if(a.favoritesOnly){rebuildResults(a);if(!a.count)a.details=false;}return;}
 if(a.details) {
  if(p&CIRCLE){
   a.details=false;
   if(a.returnToSearch){a.search=true;a.inResults=a.count>0;a.returnToSearch=false;}
   return;
  }
  if(p&TRIANGLE){a.queue=true;return;}
  if(p&CROSS && selectedGame(a)>=0 && *gameAt(selectedGame(a)).url) {
   int j=jobFor(a,selectedGame(a));
   if(j>=0 && (a.jobs[j].state==QUEUED || a.jobs[j].state==DOWNLOADING || a.jobs[j].state==CHECKING || a.jobs[j].state==INSTALLING || a.jobs[j].state==SUBMITTED || a.jobs[j].state==UNVERIFIED || a.jobs[j].state==BACKGROUND || a.jobs[j].state==INSTALLED)){a.jobSelected=j;a.queue=true;}
   else a.confirm=true;
  }
  return;
 }
 if(a.discover && (p&(SQUARE|TRIANGLE))){a.discover=false;a.restoreFilters();rebuildResults(a);}
 if(p&SQUARE){startSearch(a);return;}
 if(p&TRIANGLE){a.filters=true;return;}
 if(a.discover){
  if(a.shelf<0){
   if(p&RIGHT){if(a.heroFocus<2)++a.heroFocus;a.slideFade=0;return;}
   if(p&LEFT){if(a.heroFocus>0)--a.heroFocus;a.slideFade=0;return;}
   if(a.heroFocus==1 && (p&CROSS)){
    int id=selectedGame(a);a.favorites[id]=!a.favorites[id];a.favoriteGame=id;a.favoriteUs=a.favorites[id]?340000:0;a.favoritesDirty=true;return;
   }
   if(a.heroFocus==2 && (p&UP) && a.slide>0)p=L1;
   if(a.heroFocus==2 && (p&DOWN))p=R1;
  }
  a.rowOffset*=1-ease;
  int old=a.shelf;
  if((p&DOWN) && a.shelf<ROWS-1)++a.shelf;
  if((p&UP) && a.shelf>=0)--a.shelf;
  if(p&CIRCLE)a.shelf=-1;
  if(old!=a.shelf){a.heroFocus=0;a.card=0;a.rowOffset=old<a.shelf?44:-30;return;}
  int dir=(p&(RIGHT|R1))?1:(p&(LEFT|L1))?-1:0;
  if(a.shelf<0){
   int prior=a.slide;
   if(dir){a.slide=(a.slide+dir+SLIDES)%SLIDES;a.elapsed=0;}
   else if(!(p&CROSS) && !a.heroFocus){
    a.elapsed+=a.frameUs>250000?250000:a.frameUs;
    if(a.elapsed>=App::slideDuration){a.elapsed-=App::slideDuration;a.slide=(a.slide+1)%SLIDES;}
   }
   if(prior!=a.slide){a.slideFade=a.heroFocus==2?0:1;}
   else if(a.slideFade){
    a.slideFade+=a.frameUs>65000?65000:a.frameUs;
    if(a.slideFade>=430000)a.slideFade=0;
   }
  }else if(dir){
   int count=shelves[a.shelf].count;
   a.card+=dir*((p&(L1|R1))?6:1);
   if(a.card>=count)a.card=count-1;
   if(a.card<0)a.card=0;
  }
  if(p&CROSS)a.details=true;
  return;
 }
 if(p&LEFT && (!a.grid || a.selected%6==0)){a.sidebar=true;a.nav=a.installedOnly?3:a.favoritesOnly?1:0;return;}
 if(p&RIGHT && !a.grid){a.diagnostics=true;return;}
 int delta=0;if(p&UP)delta=a.grid?-6:-1;if(p&DOWN)delta=a.grid?6:1;if(a.grid && p&LEFT)delta=-1;if(a.grid && p&RIGHT)delta=1;if(p&L1)delta=-6;if(p&R1)delta=6;
 a.selected+=delta;if(a.selected<0)a.selected=0;if(a.selected>=a.count)a.selected=a.count>0?a.count-1:0;
 if(p&CROSS && a.count)a.details=true;
}
static const uint32_t* coverPixels(const App& a,int id){
 const uint32_t* src=nullptr;
 if(a.coverGame==id)src=a.cover;
 for(int i=0;i<12 && !src;++i)if(a.tileIds[i]==id && a.tileReady[i])src=a.tiles[i];
 return src;
}
static void artwork(const App& a,int id,int x,int y,int w,int h){
 const uint32_t* src=coverPixels(a,id);
 if(!src){
  rect(x,y,w,h,rgb(29,30,33),9);
 }
 if(src){
  int columns[WIDTH];
  for(int xx=0;xx<w;++xx)columns[xx]=xx*COVER_W/w;
  for(int yy=0;yy<h && y+yy<HEIGHT;++yy){
   uint32_t* dest=fb+(y+yy)*WIDTH+x;
   const uint32_t* source=src+(yy*COVER_H/h)*COVER_W;
   int edge=(yy<10 || yy>=h-10)?10:0;
   if(w==COVER_W)memcpy(dest+edge,source+edge,(w-2*edge)*sizeof(uint32_t));
   else for(int xx=edge;xx<w-edge;++xx)dest[xx]=source[columns[xx]];
   for(int i=0;i<edge;++i){
    int j=w-1-i;
    dest[i]=roundedPixel(dest[i],source[columns[i]],i,yy,w,h,10);
    dest[j]=roundedPixel(dest[j],source[columns[j]],j,yy,w,h,10);
   }
  }
 }
 else {bool unavailable=false;for(int i=0;i<12;++i)if(a.tileIds[i]==id && !a.tileReady[i])unavailable=true;
  if(selectedGame(a)==id && strstr(a.coverStatus,"unavailable"))unavailable=true;
  if(w>=100 && h>=100){
   int left=x+(w-LOGO_W)/2,top=y+(h-LOGO_H)/2;
   for(int j=0;j<LOGO_H && top+j<HEIGHT;j++)for(int i=0;i<LOGO_W;i++){
    unsigned light=(LOGO_PIXELS[j*LOGO_W+i]>>24)/9;
    fb[(top+j)*WIDTH+left+i]=rgb(29+light,30+light,33+light);
   }
   if(unavailable && h>170)text(x+14,y+12,gameAt(id).id,MUTED,3,x+w-10);
  }
 }
}
static void sizeBadge(const Game& g,int x,int y){
 char label[40];
 if(!g.size)return;
 else if(g.size<1073741824ULL)snprintf(label,sizeof(label),"%.0f MiB",g.size/1048576.0);
 else snprintf(label,sizeof(label),"%.2f GiB",g.size/1073741824.0);
 int width=26;
 for(const char* c=label;*c;++c)width+=FONT_ADVANCE[*c-32];
 rect(x,y,width,37,rgb(24,25,28),6);
 text(x+13,y+3,label,WHITE,1,x+width-6);
}
static void paragraph(int x,int y,int width,int lines,const char* str,int skip=0){
 if(!str || !*str)return;
 while(skip-->0 && *str){str+=wrapLine(str,width);while(*str==' ')++str;}
 for(int row=0;row<lines && *str;++row){
  int n=wrapLine(str,width);
  if(!n)break;
  char line[200];memcpy(line,str,n);line[n]=0;str+=n;while(*str==' ')++str;
  if(row==lines-1 && *str)strcat(line,"...");
  text(x,y+row*30,line,WHITE,1,x+width);
 }
}
static int textWidth(const char* value){
 int width=0;
 for(;*value;++value){
  unsigned c=(unsigned char)*value;
  width+=FONT_ADVANCE[(c>=32 && c<=126?c:63)-32];
 }
 return width;
}
static void centered(int x,int y,int width,const char* value,uint32_t color){
 text(x+(width-textWidth(value))/2,y,value,color,1,x+width);
}
static void feature(const App& a,int id,int x,int y){
 constexpr int w=940,h=336;
 if(a.bannerGame==id){
  for(int row=0;row<h;++row){
   uint32_t* dest=fb+(y+row)*WIDTH+x;
   const uint32_t* source=a.banner+(row+(App::bannerH-h)/2)*App::bannerW+(App::bannerW-w)/2;
   int edge=row<22 || row>=h-22?22:0;
   memcpy(dest+edge,source+edge,(w-2*edge)*sizeof(uint32_t));
   for(int i=0;i<edge;++i){
    dest[i]=roundedPixel(dest[i],source[i],i,row,w,h,22);
    dest[w-i-1]=roundedPixel(dest[w-i-1],source[w-i-1],i,row,w,h,22);
   }
  }
 }else{
  rect(x+328,y,612,h,rgb(15,18,24),18);

  artwork(a,id,x+567,y+24,216,288);
 }
}
#include "glass.h"
#include "controller_guide.h"
#include "navigation.h"
#include "source_view.h"
#include "discover_view.h"
static void field(int x,int y,const char* label,const char* value) {char s[256];snprintf(s,sizeof(s),"%s: %s",label,*value?value:"Unknown");text(x,y,s,MUTED,1,1220);}
#include "details_view.h"
#include "trailer_view.h"
#include "account_view.h"
static void page(uint32_t* pixels,const App& a) {
 fb=pixels;
 if(a.playing && a.videoReady && a.movieFrame){
  memcpy(pixels,a.movieFrame,WIDTH*HEIGHT*sizeof(*pixels));
  if(a.showControls || a.paused){

   char label[180];unsigned secs=a.positionMs/1000;
   snprintf(label,sizeof(label),"%02u:%02u    X %s    Left/Right 10s    /\\ Restart    [] %s    O Exit",
    secs/60,secs%60,a.paused?"Resume":"Pause",a.muted?"Unmute":"Mute");
   guide::row(label,645,false);
   if(a.videoHeight){
    snprintf(label,sizeof(label),"%u x %u",a.videoWidth,a.videoHeight);
    int w=textWidth(label)+38;
    rect(WIDTH-46-w,38,w,46,BG,18);
    centered(WIDTH-46-w,45,w,label,WHITE);
   }
   if(*a.videoMessage){rect(440,540,400,48,BG,14);centered(440,550,400,a.videoMessage,ACCENT);}
  }
  return;
 }
 rect(0,0,WIDTH,HEIGHT,BG);
 if(a.playing){
  if(a.videoReady)memcpy(pixels,a.screenshot,sizeof(a.screenshot));
  else{
   spinner(a,640,320,27);
   char label[100];snprintf(label,sizeof(label),"Buffering trailer    /    %.1f MB",a.videoBytes/1048576.0);
   centered(0,378,WIDTH,label,WHITE);guide::row("O Cancel",645,false);
  }
  return;
 }
 if(a.fullscreen && a.details){
  int id=selectedGame(a);galleryImage(a,id,a.shot,0,0,true);
  char info[64];snprintf(info,sizeof(info),"Left/Right %d / %d    O Back",a.shot+1,gallerySize(a,id));
  guide::row(info,645,false);return;
 }
 int section=a.sidebar?a.nav:a.queue?2:(a.search || a.returnToSearch)?6:a.settings?4:a.installedOnly?3:a.favoritesOnly?1:a.discover?5:0;
 bool tools=position[section]>=3;
 float at=a.tabPosition;
 int cx=tools?int(990+66*(at-3)):int(388+158*at);
 bool showcase=a.discover && a.shelf<0 && !a.settings && !a.queue && !a.details && !a.confirm &&
               !a.search && !a.filters && !a.diagnostics && !a.sources.page && !a.accountMode;
 if(showcase)discoverView(a);
 else{
  // A soft neutral backdrop keeps the control layer visible away from artwork.
  static uint32_t wash[HEIGHT][WIDTH];
  static bool ready=false;
  if(!ready){
   for(int j=0;j<HEIGHT;j++)for(int i=0;i<WIDTH;i++){
    int dx=i-830,dy=j+45;
    int l=390000-dx*dx-dy*dy;
    l=l>0?l/10000:0;
    int depth=l*l/38;
    wash[j][i]=rgb(12+depth/2,13+depth*2/3,16+depth);
   }
   ready=true;
  }
  memcpy(fb,wash,sizeof(wash));
 }
 if(a.details && !a.confirm && !a.queue && a.clip<0 && a.bannerGame>=0 && a.bannerGame==selectedGame(a)){
  constexpr int heroHeight=355;
  for(int y=0;y<heroHeight;++y){
   int t=y<180?0:(y-180)*256/(heroHeight-181);
   int edge=t*t*(768-2*t)/65536;
   for(int x=0;x<WIDTH-340;++x){
    int shade=x<440?255-x*200/440:55;
    auto &out=fb[y*WIDTH+340+x];
    out=blendGlass(a.banner[(y+(App::bannerH-heroHeight)/2)*App::bannerW+x+170],out,shade+(256-shade)*edge/256);
   }
  }
 }
 static const char* tabs[]={"Browse","Favorites","Downloads","Installed","Settings","Discover","Search"};
 if(!a.details || a.queue || a.settings || a.sidebar){
  // Compact masthead leaves the artwork as the main visual focus.
  for(int yy=0;yy<LOGO_H;++yy)for(int xx=0;xx<LOGO_W;++xx){uint32_t src=LOGO_PIXELS[yy*LOGO_W+xx];unsigned alpha=src>>24;int at=(yy+25)*WIDTH+xx+48;uint32_t back=fb[at],out=0xff000000u;for(int shift=0;shift<24;shift+=8)out|=((((src>>shift)&255)*alpha+((back>>shift)&255)*(255-alpha))/255)<<shift;fb[at]=out;}
  text(108,36,"Overdrive Store");
  glass(302,21,488,60,30,false);
  glass(950,21,280,60,30,false);
  // Stretch along the motion axis. The highlight tightens as the spring settles.
  float speed=a.tabVelocity<0?-a.tabVelocity:a.tabVelocity;
  float travel=speed>11?1:speed/11;
  int half=(tools?28:76)+int(a.tabLift*(tools?4:6)+travel*(tools?10:23)+a.tabPulse*5);
  int rise=int(6*a.tabLift+3*a.tabPulse-3*travel);
  int h=48+2*rise;
  int left=cx-half,right=cx+half;
  int minX=tools?944:296,maxX=tools?1236:796;
  if(left<minX)left=minX;
  if(right>maxX)right=maxX;
  glass(left,51-h/2,right-left,h,h/2,true,a.tabLift,a.tabVelocity);
  for(int step=0;step<7;++step){
   int tab=order[step],center=step<3?388+158*step:990+66*(step-3);
   uint32_t color=section==tab?WHITE:rgb(218,221,228);
   int left=center-(step<3?(textWidth(tabs[tab])+34)/2:12);
   emblem(tab,left,39,color);
   if(step<3)text(left+34,36,tabs[tab],color);
  }
 }
 char s[256];const char* footer="D-pad Move   L1/R1 Page   X Details   [] Search   /\\ Filters";
 if(a.sources.page){
  sourceView(a);footer=a.sources.busy?"Checking source...":a.sources.page==1 && a.sources.first?"D-pad Choose     X Select     O Set up later":"D-pad Choose     X Select     O Back";
 }else if(a.accountMode){
  accountView(a);
  footer=a.accountMode==10?"O Cancel":(a.accountMode==7 || a.accountMode==8)?"Up/Down Choose    X Select    O Back":a.accountMode>=5?"Left/Right Page    X Next / Done    O Back":a.accountMode==4?"X Save locally    O This launch only":a.accountMode==3?"X Sign out    O Cancel":a.accountMode==2?"X Type   [] Delete   /\\ Shift   R2 Sign in   O Cancel":"X Type   [] Delete   /\\ Shift / Symbols   R2 Next   O Cancel";
 }else if(a.settings){
  text(48,112,a.cleanupConfirm?"Remove leftover packages?":"Settings",WHITE,2);
  if(a.cleanupConfirm){
   text(50,260,"Remove Overdrive package files for completed installs in download history.",WHITE);
   text(50,310,"Installed games, saves and active downloads are kept.",MUTED);
   text(50,360,"A removed package must be downloaded again if you want to reinstall.",MUTED);
   footer="X Remove packages    O Cancel";
  }else{
   const char* names[]={"Preferred view","Default sort","Download mode","Remove installed package files","Archive.org","Feature tour","Sources"};
   const char* values[]={a.grid?"Grid":"List",SORTS[a.sort],a.backgroundDownload?"PS4 background":"In-app","Review cleanup",a.busy?"Please wait...":a.clearSaved?"Clear saved session":a.legacy?(a.signedIn?"Sign out   /   Saved session":"Remove saved session"):a.signedIn?"Signed in   /   Sign out":"Sign in","Replay tour","Manage catalogs"};
   const char* tips[]={
    "Choose a cover grid or a list with a larger preview.",
    "Choose which games appear first when you open Browse.",
    a.backgroundDownload?"Manage transfers in PS4 Notifications. Background downloads cannot use your Archive.org sign-in.":"Keep Overdrive open during transfers. In-app downloads can use your Archive.org sign-in.",
    "Remove leftover package files after installation. Games and saves stay on the console.",
    "Manage the Archive.org account used for in-app downloads.",
    "Walk through Discover, Search and Downloads with your controller.",
    "Add a catalog from Archive.org, a web address or a local JSON file."
   };
   text(1228-textWidth("PS4    v0.9.26"),131,"PS4    v0.9.26",MUTED);
   int setting=a.settingsRow;
   text(866,207,setting==3?"Package cleanup":names[setting],ACCENT);
   paragraph(866,258,346,7,tips[setting]);
   for(int i=0;i<7;++i){
    int y=190+i*58;
    option(a,48,y,752,56,i==a.settingsRow);
    int inset=i==a.settingsRow?(int)(a.hover*8):0;
    text(66+inset,y+12,names[i]);text(780-textWidth(values[i]),y+12,values[i],i==a.settingsRow?WHITE:MUTED);
   }
   if(setting==4 && a.offerLocal)text(866,475,"Square   Save locally",ACCENT);
   text(49,603,setting==4?a.accountMessage:a.notice,MUTED,3,1228);
   footer="L2 Menu    Up/Down Select    Left/Right Change    X Select    O Back";
  }
 }else if(a.confirm) {
  int g=selectedGame(a),j=jobFor(a,g);bool install=j>=0 && a.jobs[j].state==READY;
  text(48,177,install?"Install this package?":a.backgroundDownload?"Download with the PS4?":"Download inside Overdrive?",WHITE,2);
  text(50,260,gameAt(g).title,ACCENT);
  snprintf(s,sizeof(s),"%s / %s / %.2f GiB",gameAt(g).id,gameAt(g).region,gameAt(g).size/1073741824.0);text(50,310,s);
  text(50,365,install?"The PS4 installer will process the downloaded package.":a.backgroundDownload?"Mode: PS4 background  (Left / Right to change)":"Mode: In-app  (Left / Right to change)",ACCENT);
  text(50,415,a.backgroundDownload && !install?"Continues after closing Overdrive. Manage it in PS4 Notifications.":"Keep Overdrive open while downloading; pause to continue later.",MUTED);
  if(a.backgroundDownload && !install)text(50,525,"Login-required links may need In-app mode.",MUTED);
  snprintf(s,sizeof(s),"Allow %.2f GiB for package + installation%s",(2.0*gameAt(g).size+268435456.0)/1073741824.0,a.storageKnown?"":" (free space unavailable)");text(50,470,s,MUTED);
  footer=install?"X Confirm    O Cancel":"Left/Right Download mode    X Confirm    O Cancel";
 } else if(a.search) {
  snprintf(s,sizeof(s),"%d matches",a.count);
  text(48,133,"Results",WHITE,2);
  text(480-textWidth(s),151,s,MUTED);
  if(!a.count)text(48,242,"Try a different title or ID",MUTED);
  int start=a.selected/6*6;
  for(int i=start;i<a.count && i<start+6;++i){
   int y=207+(i-start)*72,id=a.matches[i];
   if(!a.sidebar && a.inResults && i==a.selected)option(a,40,y,464,69,true);
   if(coverPixels(a,id))artwork(a,id,52,y+4,46,61);
   else{
    rect(52,y+4,46,61,rgb(32,41,54),9);
    char initial[]={gameAt(id).title[0],0};
    centered(52,y+18,46,initial,MUTED);
   }
   text(115,y+4,gameAt(id).title,WHITE,1,494);
   text(115,y+36,gameAt(id).id,MUTED,3);
  }
  glass(541,133,689,68,20,false);
  emblem(6,558,155,MUTED);
  const char* query=a.query;
  while(*query && textWidth(query)>588)++query;
  text(599,151,*query?query:"Game title or CUSA ID",*query?WHITE:MUTED);
  for(int i=0;i<40;++i){
   int x=542+(i%10)*70,y=245+(i/10)*75;
   bool focus=!a.sidebar && !a.inResults && i==a.key;
   keycap(a,x,y,59,61,focus);
   char c[2]={KEYS[i],0};
   if(i==36){
    auto ink=focus?BG:WHITE;
    rect(x+15,y+34,29,2,ink);rect(x+15,y+28,2,7,ink);rect(x+42,y+28,2,7,ink);
   }else centered(x,y+15,59,i==39?"OK":c,focus?BG:WHITE);
  }
  text(542,562,a.inResults?"Right to edit search":"Left from the first column to select results",MUTED);
  text(542,601,a.keyboardError?"PS4 keyboard unavailable":"R2   PS4 keyboard",MUTED);
  footer=a.inResults?"X View game    O Menu":"X Type    [] Delete    /\\ Clear    O Menu";
 } else if(a.filters) {
  text(48,177,"Filter library",WHITE,2);
  const char* vals[]={GENRES[a.genre],REGIONS[a.region],a.availability?"Downloadable":"All entries",SORTS[a.sort],a.favoritesOnly?"Favorites only":"All games"};
  const char* labels[]={"Genre","Region","Availability","Sort by","Collection"};
  for(int i=0;i<5;++i){option(a,48,245+i*65,1184,57,i==a.filterRow);text(68,258+i*65,labels[i]);text(500,258+i*65,vals[i],ACCENT);}
  snprintf(s,sizeof(s),"%d matching entries",a.count);text(50,590,s,MUTED);footer="Up/Down Select    Left/Right Change    O Library";
 } else if(a.queue) {
  text(48,110,"Downloads",WHITE,2);
  rect(873,192,1,360,FOCUS);
  int used=0;for(int i=0;i<MAX_JOBS;++i)if(a.jobs[i].game>=0)++used;
  snprintf(s,sizeof(s),"%d / %d slots",used,MAX_JOBS);text(1232-textWidth(s),129,s,MUTED);
  int row=0;
  for(int i=0;i<MAX_JOBS;++i){const Job& j=a.jobs[i];if(j.game<0)continue;
   int y=196+row++*47;option(a,48,y,800,43,i==a.jobSelected);
   
   text(67,y+5,gameAt(j.game).title,WHITE,1,485);text(499,y+5,jobStateName(j.state),MUTED,1,770);
   if(j.total && (j.state==DOWNLOADING || j.state==PAUSED)){
    snprintf(s,sizeof(s),"%.0f%%",100.0*j.done/j.total);text(773,y+6,s,ACCENT);
   }
   if(j.total){double fraction=(double)j.done/j.total;rect(67,y+36,759,3,BG,1);rect(67,y+36,(int)(759*(fraction>1?1:fraction)),3,ACCENT,1);}
  }
  if(!used)text(48,262,"Your download queue is empty",MUTED);
  const Job& active=a.jobs[a.jobSelected];
  if(active.game>=0){
   artwork(a,active.game,950,187,204,204);
   centered(880,402,345,jobStateName(active.state),WHITE);
  }else centered(880,285,345,"No active downloads",MUTED);
  rect(901,452,303,1,FOCUS);
  centered(880,465,345,"Internal storage",MUTED);
  if(a.storageKnown){
   snprintf(s,sizeof(s),a.spaceSnapshot?"%.1f GB at last sync":"%.1f GiB free",a.storageFree/(a.spaceSnapshot?1000000000.0:1073741824.0));
   centered(880,498,345,s,WHITE);
  }else centered(880,498,345,"Unavailable",MUTED);
  if(active.state==UNVERIFIED){text(50,578,"Check PS4 Notifications for the installation result.",ACCENT);}
  else if(active.state==READY && active.game>=0){
   const Game& game=gameAt(active.game);
   snprintf(s,sizeof(s),"/data/pkg/overdrive-%s-%s.pkg",game.id,game.version);
   if(active.error)snprintf(s,sizeof(s),"Installer error [%08X]   /   overdrive-%s-%s.pkg",(unsigned)active.error,game.id,game.version);
   text(50,575,s,ACCENT);
  }else if(active.game>=0){if(active.state==DOWNLOADING && active.bytesPerSecond){uint64_t seconds=(active.total>active.done?active.total-active.done:0)/active.bytesPerSecond;snprintf(s,sizeof(s),"%.1f / %.1f MiB   |   %.1f MiB/s   |   %llu min remaining",active.done/1048576.0,active.total/1048576.0,active.bytesPerSecond/1048576.0,(unsigned long long)((seconds+59)/60));}else snprintf(s,sizeof(s),"%.1f / %.1f MiB",active.done/1048576.0,active.total/1048576.0);text(50,587,s,ACCENT);}
  if(active.state==READY && !active.background)text(50,610,"GoldHEN or other HEN   >   Debug Settings   >   Package Installer   >   /data/pkg",WHITE);
  else text(50,615,*active.message?active.message:a.notice,MUTED,1,1220);
  footer=active.state==UNVERIFIED?"[] Clear history entry    O Back":active.state==BACKGROUND?"[] Remove entry (PS4 task continues)    O Back":"X Install / Retry   /\\ Pause / Resume   [] Cancel / Clear   O Back";
 } else if(a.details && a.count) {
  if(a.clip>=0){
   trailerView(a,selectedGame(a));
   int mediaGame=selectedGame(a);
   footer=a.clip<movieCount(mediaGame)?"X Play trailer     Up/Down Select     O Back":
    clipStart[mediaGame+1]-clipStart[mediaGame]>1?"Left/Right QR links     Up/Down Select     O Back":"Up/Down Select     O Back";
  }else{
  detailsView(a);
  footer=gallerySize(a,selectedGame(a))?(a.showInfo?"X Select    L2 Screenshots    Up/Down Scroll    O Back":"X Select    [] Enlarge    Left/Right Shots    L2 Info    Up/Down Scroll    O Back"):"X Select    Up/Down Scroll    R3 Favorite    O Back";
  }
 } else if(a.diagnostics) {
  text(48,175,"Controller diagnostics",WHITE,2);
  snprintf(s,sizeof(s),"Connected: %s / read result: %d",a.connected?"yes":"no",a.padResult);text(50,270,s);
  snprintf(s,sizeof(s),"Buttons: %08X / presses: %u",a.buttons,a.presses);text(50,320,s);
  text(50,390,a.notice,MUTED);footer="O Library";
 } else if(a.discover){
  if(!showcase)discoverView(a);
  footer=a.shelf<0?"L2 Menu       Left/Right Featured       Down Explore       X View game       R3 Favorite":"L2 Menu     X Details     L1/R1 Page     R3 Favorite     O Top     [] Search";
 } else {
  const char* heading=a.discover?"Discover":a.installedOnly?"Installed":a.favoritesOnly?"Favorites":"Browse";
  text(48,108,heading,WHITE,2);
  if(a.installedOnly && a.installedScanDone && a.snapshot)snprintf(s,sizeof(s),"Last sync   /   %d catalog matches   /   %d IDs",a.syncMatches,a.syncCount);
  else if(a.installedOnly && a.scanLimited && a.installedScanDone)snprintf(s,sizeof(s),"Saved history  /  %d games",a.count);
  else if(a.installedOnly && !a.installedScanDone)snprintf(s,sizeof(s),"Scanning console...");
  else if(a.count)snprintf(s,sizeof(s),"%d  /  %d",a.selected+1,a.count);
  else snprintf(s,sizeof(s),"No matches");
  text(1226-textWidth(s),128,s,MUTED);
  int start=a.selected/6*6;
  for(int k=0;k<2;++k){
   bool focus=a.toolbar==k && !a.sidebar;
   int x=k?201:48;
   if(focus)selectedButton(a,x,177,140,46,WHITE,23);
   else glass(x,177,140,46,23,false);
   centered(x,184,140,k?(a.grid?"List view":"Grid view"):"Filters",focus?BG:WHITE);
  }
  text(364,184,SORTS[a.sort],MUTED);
  if(a.grid && a.count){
   for(int col=0;col<6 && start+col<a.count;++col){
    int i=start+col,id=a.matches[i],x=48+col*201;const Game& g=gameAt(id);
    bool selected=i==a.selected && !a.sidebar && a.toolbar<0;
    int d=selected?(int)(a.hover*5):0;
    if(selected)rect(x-4-d,252-2*d,188+2*d,248+2*d,ACCENT,14);
    artwork(a,id,x-d,256-2*d,180+2*d,240+2*d);
    if(g.size)sizeBadge(g,x+8,450);
    if(a.favorites[id]){rect(x+8,265,90,35,BG,17);text(x+18,267,"Saved",ACCENT);}
    paragraph(x,514,187,2,g.title);
    const char* genres=*g.genres?g.genres:g.region;
    char genre[48]={};size_t n=strcspn(genres,",");
    if(n>=sizeof(genre))n=sizeof(genre)-1;
    memcpy(genre,genres,n);
    text(x,586,genre,selected?ACCENT:MUTED,1,x+181);
   }
  }else if(a.count){
   for(int row=0;row<6 && start+row<a.count;++row){
    int i=start+row,id=a.matches[i],y=236+row*65;const Game& g=gameAt(id);
    bool selected=i==a.selected && !a.sidebar && a.toolbar<0;
    option(a,48,y,755,58,selected);
    text(68,y+13,g.title,selected?ACCENT:WHITE,1,626);
    text(657,y+13,a.favorites[id]?"Saved":g.region,MUTED,1,790);
   }
   int id=selectedGame(a);
   artwork(a,id,902,231,264,352);
   if(gameAt(id).size)sizeBadge(gameAt(id),916,528);
   if(textWidth(gameAt(id).title)<388)centered(840,595,388,gameAt(id).title,WHITE);
  }
  if(!a.count){
   if(!a.installedOnly)text(65,350,"No games match. Try another filter.",MUTED);
   else if(!a.installedScanDone)text(65,350,"Checking installed titles on your PS4...",MUTED);
   else if(a.query[0] || a.genre || a.region)text(65,350,"No matches. Press L3 to clear filters and refresh.",MUTED);
   else if(a.syncCount>0 && !a.syncMatches){
    snprintf(s,sizeof(s),"Found %d title IDs in the sync file. None match this catalog.",a.syncCount);
    text(65,350,s,MUTED);
   }else{
    text(65,305,a.scanLimited?"PS4 library unavailable":"No catalog games detected",WHITE);
    text(65,350,a.syncCount<0?"The library file is incomplete or invalid.":"No library sync file found.",MUTED);
    text(65,390,"Run Sync-Overdrive.command on your Mac, then press L3 here.",ACCENT);
   }
  }
  footer=a.discover?"L2 Menu      X Details      [] Search      /\\ Filters":"L2 Menu   R2 View   L1/R1 Page   X Details   [] Search   /\\ Filters";

 }
 if(a.installedOnly && !a.details && !a.search && !a.filters && !a.queue && !a.settings)footer="L2 Menu    L3 Refresh    R2 View    X Details    [] Search";
 if(a.sidebar){snprintf(s,sizeof(s),"%s      Left/Right Navigate   X Open   O Back",tabs[a.nav]);footer=s;}
 // Fade content behind the floating guide, keeping its color in the lenses.
 for(int y=646;y<HEIGHT;y++)for(int x=0;x<WIDTH;x++){
  auto& c=fb[y*WIDTH+x];c=blendGlass(c,BG,110+(y-646)*2);
 }
 if(canOpenActions(a)){
  if(a.toolbar>=0)footer="X Select    Down Games    Up Menu";
  else if(a.settings)footer="X Select    O Back    OPTIONS More";
  else if(a.queue){
   auto state=a.jobs[a.jobSelected].state;
   footer=state==READY || state==FAILED || state==CANCELLED || state==PAUSED?
    "X Install / Retry    O Back    OPTIONS More":"O Back    OPTIONS More";
  }
  else if(a.details)footer=a.descFocus?"X More details    O Back":a.shotsFocus?(a.mediaClip>=0?"X Play trailer    Down Description    O Buttons":"X Enlarge    Down Description    O Buttons"):"X Select    Down Explore    O Back    OPTIONS More";
  else if(a.discover && a.shelf<0 && a.heroFocus==2)footer="Up/Down Featured    X View game    O Menu";
  else if(a.discover && a.shelf<0 && a.heroFocus==1)footer="X Toggle favorite    O Menu    OPTIONS More";
  else footer=a.discover && a.shelf>=0?"X View game    O Top    OPTIONS More":"X View game    O Menu    OPTIONS More";
 }
 if(!a.actionsOpen)guide::row(footer,655,false);
}

void renderStartup(uint32_t* pixels){
 fb=pixels;rect(0,0,WIDTH,HEIGHT,BG);
 const int size=144;
 for(int y=0;y<size;++y)for(int x=0;x<size;++x){
  unsigned alpha=LOGO_PIXELS[(y*LOGO_H/size)*LOGO_W+x*LOGO_W/size]>>24;
  unsigned v=5+alpha*245/255;
  fb[(HEIGHT/2-size/2+y)*WIDTH+WIDTH/2-size/2+x]=rgb(v,v,v);
 }
}


#include "tour_view.h"
void render(uint32_t* pixels,const App& a){
 fb=pixels;
 if(a.tour.step && a.tour.step<=3){showcase(a);return;}
 page(pixels,a);
 if(a.reading){reader(a);return;}
 if(a.tour.step){coach(a);return;}
 if(a.actionsOpen){
  Commands list=commands(a);
  for(int i=0;i<WIDTH*HEIGHT;++i)fb[i]=blendGlass(fb[i],BG,162);
  glass(816,100,418,112+list.count*64,26,false);
  text(850,128,"Options",WHITE);
  for(int i=0;i<list.count;++i){
   int y=182+i*64;
   if(i==a.actionRow)selectedButton(a,834,y,382,56,WHITE,14);
   text(856,y+12,list.label[i],i==a.actionRow?BG:WHITE);
  }
  guide::row("X Select    O Back",655,false);
  return;
 }
 if(a.completedUs && !a.sources.page && !a.playing && !a.accountMode && !a.fullscreen && !a.confirm){
  rect(38,532,1204,110,ACCENT,21);rect(40,534,1200,106,PANEL,19);
  char title[180];snprintf(title,sizeof(title),"Download complete   /   %s",gameAt(a.completedGame).title);
  text(65,548,title,ACCENT,1,1200);
  text(65,589,"Install via GoldHEN or other HEN   >   Debug Settings   >   Package Installer   >   /data/pkg");
 }
}

// Fractional time steps keep the spring stable during slow PS4 frames.
static void animateTabs(App& a){
 int section=a.sidebar?a.nav:a.queue?2:(a.search || a.returnToSearch)?6:a.settings?4:a.installedOnly?3:a.favoritesOnly?1:a.discover?5:0;
 int target=position[section];
 if(a.lastTab<0 || (a.lastTab<3)!=(target<3)){
  // Separate glass groups: land on the new group instead of crossing the gap.
  a.tabPosition=target;a.tabVelocity=0;
  if(a.lastTab>=0 && a.sidebar){a.tabLift=.28f;a.liftVelocity=10;}
 }
 if(a.lastTab!=target && a.sidebar)a.tabPulse=1;
 a.lastTab=target;
 unsigned remaining=a.frameUs>80000?80000:a.frameUs;
 while(remaining){
  unsigned step=remaining>4000?4000:remaining;remaining-=step;
  float dt=step*.000001f;
  a.tabVelocity+=dt*(875*(target-a.tabPosition)-43*a.tabVelocity);
  a.tabPosition+=a.tabVelocity*dt;
  a.liftVelocity+=dt*(770*((a.sidebar?1.f:0.f)-a.tabLift)-36*a.liftVelocity);
  a.tabLift+=a.liftVelocity*dt;
  a.tabPulse*=1-13*dt;
 }
}
void update(App& a,uint32_t buttons){
 input(a,buttons);
 animateTabs(a);
 int focus=a.actionsOpen?90000+a.actionRow:a.sources.page?10000+a.sources.page*100+a.sources.row*10+a.sources.choice:
    a.accountMode?20000+a.accountMode*100+a.method*10+a.browser+a.accountKey:
    a.sidebar?30000+a.nav:a.settings?40000+a.settingsRow:a.search?(a.inResults?51000+a.selected:50000+a.key):
    a.filters?60000+a.filterRow:a.queue?70000+a.jobSelected:a.details?80000+(a.shotsFocus?20+a.shot+10*(a.mediaClip+1):a.descFocus?4:a.detailFocus)+(a.clip+1)*100:
    a.toolbar>=0?91000+a.toolbar:a.discover && a.shelf<0?92000+a.heroFocus:selectedGame(a);
 if(focus!=a.focusId){a.focusId=focus;a.hover=0;}
 float dt=a.frameUs/48000.f;
 a.hover+=(1-a.hover)*(dt/(1+dt));
}
