// SPDX-License-Identifier: GPL-3.0-or-later
#include "app.h"
#include "../vendor/qr/qrcodegen.h"
#include "tour_save.h"
#include "art_pixels.h"
#include "library_snapshot.h"
#include "package_check.h"
#include "resume_check.h"
#include "job_record.h"
#include "catalog_select.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <initializer_list>
static void press(App& a,uint32_t b){update(a,b);update(a,0);}
static void tests(){
 static App a;update(a,0);assert(a.count==catalogCount());
 static App demo;demo.discover=true;
 update(demo,0);assert(!demo.sidebar && demo.heroFocus==0 && demo.shelf==-1);
 assert(demo.matches[0]==selectedGame(demo));
 press(demo,TRIANGLE);demo.filterRow=2;press(demo,CROSS);assert(demo.settingsDirty && demo.savedAvailability==1);
 press(demo,CIRCLE);press(demo,L2);demo.nav=5;press(demo,CROSS);assert(demo.count && !demo.availability);
 press(demo,L2);demo.nav=0;press(demo,CROSS);assert(demo.availability==1);
 press(demo,TRIANGLE);press(demo,CROSS);press(demo,CIRCLE);assert(!demo.savedAvailability);
 press(demo,L2);demo.nav=5;press(demo,CROSS);
 beginTour(demo,false);
 for(int i=0;i<110;++i){demo.frameUs=100000;update(demo,0);}
 assert(demo.tour.step==4);
 for(unsigned key:{DOWN,CROSS,CROSS,UP,RIGHT,CROSS,SQUARE,CROSS,TRIANGLE,CROSS,CROSS,CROSS,CROSS})press(demo,key);
 assert(!demo.tour.step && demo.tour.save && demo.discover && demo.action==NO_ACTION);
 assert(demo.sources.page==1 && demo.sources.first);press(demo,CIRCLE);
 press(demo,L2);demo.nav=4;press(demo,CROSS);demo.settingsRow=4;press(demo,DOWN);press(demo,CROSS);
 assert(demo.tour.step==1);press(demo,RIGHT);press(demo,L1);press(demo,CIRCLE);
 assert(demo.settings && demo.settingsRow==5 && !demo.tour.step && !demo.tour.save);
 int game=0;while(game<catalogCount() && shotCount(game)<6)++game;
 assert(game<catalogCount());demo.thumbGame=game;demo.fullscreen=true;
 int n=gallerySize(demo,game);
 dropStill(demo,game,0);dropStill(demo,game,1);dropStill(demo,game,2);
 assert(gallerySlot(demo,game,0)==3 && gallerySize(demo,game)==n-3);
 demo.shot=2;dropStill(demo,game,3);assert(gallerySlot(demo,game,demo.shot)==5);
 for(int k=4;k<n;k++)dropStill(demo,game,k);
 assert(!demo.fullscreen && !gallerySize(demo,game) && gallerySlot(demo,game,0)<0);

 press(a,CROSS);press(a,DOWN);if(a.shotsFocus)press(a,DOWN);assert(a.descFocus);press(a,CROSS);assert(a.reading);
 press(a,DOWN);press(a,UP);assert(!a.descriptionLine);press(a,CIRCLE);assert(!a.reading && a.details);
 press(a,UP);assert(!a.descFocus);if(a.shotsFocus)press(a,UP);press(a,CIRCLE);
 assert(a.sort==5);a.sort=0;rebuildResults(a);press(a,CROSS);press(a,R1);assert(a.reading);
 press(a,DOWN);assert(a.descriptionLine>0);
 for(int k=0;k<100;++k)press(a,R1);
 int last=a.descriptionLine;press(a,DOWN);assert(last==a.descriptionLine);
 press(a,CIRCLE);assert(a.details && !a.reading);press(a,CIRCLE);press(a,CROSS);assert(a.descriptionLine==0);press(a,CIRCLE);
 FILE* f=tmpfile();assert(f);
 fputs("OD1 30000000000 1\nCUSA09386\nEND\n",f);rewind(f);
 bool ids[MAX_GAMES]={};int64_t space=0;
 assert(readLibrary(f,ids,space) && space==30000000000LL);fclose(f);
 int hits=0;
 for(int i=0;i<catalogCount();++i)if(ids[i]){++hits;assert(!strcmp(gameAt(i).id,"CUSA09386"));}
 assert(hits==1);
 f=tmpfile();assert(f);fputs("OD1 -1 2\r\nCUSA09386\r\nCUSA04550\r\nEND\r\n",f);rewind(f);
 int total=0;assert(readLibrary(f,ids,space,&total) && total==2 && space==-1);fclose(f);
 space=30000000000LL;
 static App probe;
 probe.installedOnly=true;memcpy(probe.installed,ids,sizeof(ids));strcpy(probe.query,"zzzzzz");
 rebuildResults(probe);assert(!probe.count);press(probe,L3);assert(probe.rescan && probe.count==2);
 probe.selected=1;probe.frameUs=33333;
 for(int i=0;i<4;i++)update(probe,0);
 float slow=probe.focusRow;probe.focusRow=0;probe.frameUs=16667;
 for(int i=0;i<8;i++)update(probe,0);
 assert(slow>62 && slow-probe.focusRow<1 && probe.focusRow-slow<1);
 f=tmpfile();assert(f);fputs("OD1 10 1\nCUSA09386\n",f);rewind(f);
 assert(!readLibrary(f,ids,space) && space==30000000000LL);fclose(f);
 press(a,UP);assert(a.toolbar==0);press(a,UP);assert(a.sidebar);press(a,CIRCLE);assert(a.selected==0);update(a,DOWN);update(a,DOWN);assert(a.selected==1);update(a,0);
 press(a,CROSS);assert(a.details);press(a,DOWN);assert(a.selected==1);if(a.shotsFocus || a.descFocus)press(a,UP);press(a,CIRCLE);assert(!a.details);
 strcpy(a.query,"cUsA09267");rebuildResults(a);assert(a.count==1);assert(strcmp(gameAt(selectedGame(a)).id,"CUSA09267")==0);
 bool source=*gameAt(selectedGame(a)).url;
 a.availability=1;rebuildResults(a);assert(a.count==(source?1:0));
 a.region=3;rebuildResults(a);assert(a.count==0);press(a,CROSS);assert(!a.details);assert(a.selected==0);
 a.region=0;a.query[0]=0;rebuildResults(a);int available=0;for(int i=0;i<catalogCount();++i)available+=*gameAt(i).url!=0;
 assert(a.count==available);
 press(a,SQUARE);assert(a.search);a.key=0;press(a,CROSS);assert(strcmp(a.query,"A")==0);press(a,SQUARE);assert(!*a.query);
 a.key=39;press(a,CROSS);if(a.search){press(a,CIRCLE);assert(a.sidebar);press(a,LEFT);press(a,CROSS);}assert(!a.search);
 if(source){strcpy(a.query,"CUSA09267");rebuildResults(a);press(a,CROSS);press(a,CROSS);assert(a.confirm && a.action==NO_ACTION);
 press(a,CIRCLE);assert(!a.confirm && a.action==NO_ACTION);press(a,CROSS);press(a,CROSS);assert(a.action==ADD_DOWNLOAD && a.queue);
 int g=a.actionGame;a.action=NO_ACTION;a.jobs[0].game=g;a.jobs[0].state=READY;a.jobSelected=0;press(a,CROSS);assert(a.confirm);press(a,CROSS);assert(a.action==INSTALL_PACKAGE);
 a.action=NO_ACTION;a.jobs[0].state=UNVERIFIED;press(a,SQUARE);assert(a.action==REMOVE_DOWNLOAD);
 a.action=NO_ACTION;a.jobs[0].state=DOWNLOADING;press(a,SQUARE);assert(a.action==CANCEL_DOWNLOAD);
 press(a,CIRCLE);}
 a.details=false;a.query[0]=0;a.availability=0;rebuildResults(a);
 for(int i=0;i<catalogCount();++i)press(a,R1);assert(a.selected==a.count-1);
 for(int i=0;i<catalogCount();++i)press(a,L1);assert(a.selected==0);

 // Favorites-only results and removing the last favorite must be safe.
 int favorite=selectedGame(a);press(a,R3);assert(a.favorites[favorite] && a.favoritesDirty && a.favoriteUs && a.favoriteGame==favorite);
 a.favoritesOnly=true;rebuildResults(a);assert(a.count==1 && selectedGame(a)==favorite);
 press(a,R3);assert(a.count==0 && !a.favorites[favorite]);
 a.favoritesOnly=false;
 for(int sort=0;sort<5;++sort){a.sort=sort;rebuildResults(a);
  for(int i=1;i<a.count;++i){const Game& before=gameAt(a.matches[i-1]);const Game& after=gameAt(a.matches[i]);
   if(sort==0)assert(strcmp(before.title,after.title)<=0);
   if(sort==1)assert(strcmp(before.title,after.title)>=0);
   if(sort==2)assert(before.size<=after.size);
   if(sort==3)assert(before.size>=after.size);
   if(sort==4)assert(strcmp(before.date,after.date)>=0);
  }
 }
 a.filters=true;a.filterRow=4;press(a,CROSS);assert(a.favoritesOnly && a.count==0);
 press(a,CROSS);assert(!a.favoritesOnly && a.count==catalogCount());
 press(a,CIRCLE);assert(!a.filters);
 a.sort=0;rebuildResults(a);int old=selectedGame(a);press(a,R2);assert(a.grid && a.viewDirty && selectedGame(a)==old);
 press(a,RIGHT);assert(a.selected==1);press(a,R1);assert(a.selected==7);
 press(a,L2);a.nav=0;press(a,RIGHT);assert(a.nav==6);press(a,CROSS);assert(a.search && !a.sidebar);a.key=0;press(a,UP);assert(a.sidebar && a.nav==6);press(a,LEFT);press(a,CROSS);
 press(a,L2);assert(a.sidebar);a.nav=1;press(a,CROSS);assert(!a.sidebar && a.favoritesOnly && a.count==0);
 press(a,L2);a.nav=0;press(a,CROSS);assert(!a.favoritesOnly && a.count==catalogCount());
 press(a,L2);a.nav=2;press(a,CROSS);assert(a.queue);press(a,CIRCLE);assert(!a.queue);
 a.selected=a.count-1;press(a,R1);assert(a.selected==a.count-1);press(a,R2);assert(!a.grid);
 a.connected=true;a.stickY=220;int selected=a.selected;update(a,0);assert(a.selected>=selected);
 a.selected=0;a.stickY=128;update(a,0);a.stickY=220;update(a,0);assert(a.selected==1);
 for(int i=0;i<23;++i)update(a,0);assert(a.selected==1);update(a,0);assert(a.selected==2);
 a.stickY=128;update(a,0);for(int i=0;i<40;++i)update(a,0);assert(a.selected==2);
 a.queue=true;a.jobs[0].game=0;a.jobs[0].state=INSTALLED;a.jobSelected=0;a.action=NO_ACTION;
 press(a,SQUARE);assert(a.action==REMOVE_DOWNLOAD);a.action=NO_ACTION;a.jobs[0].state=INSTALLING;
 press(a,SQUARE);assert(a.action==NO_ACTION);
 a.jobs[0].state=DOWNLOADING;press(a,TRIANGLE);assert(a.queue && a.action==PAUSE_DOWNLOAD);
 a.jobs[0].state=PAUSED;press(a,TRIANGLE);assert(a.action==ADD_DOWNLOAD);
 a.action=NO_ACTION;press(a,SQUARE);assert(a.action==REMOVE_DOWNLOAD);
 const char* range="HTTP/1.1 206 Partial Content\r\nContent-Range: bytes 112-999/1000\r\n";
 assert(validResumeRange(range,strlen(range),112,1000));
 assert(!validResumeRange(range,strlen(range),113,1000));assert(!validResumeRange(range,strlen(range),112,1001));
 const char* duplicate="Content-Range: bytes 112-999/1000\nContent-Range: bytes 112-999/1000\n";
 assert(!validResumeRange(duplicate,strlen(duplicate),112,1000));assert(!validResumeRange("",0,112,1000));
 a.queue=false;a.details=false;a.action=NO_ACTION;a.installed[5]=true;a.installed[9]=true;
 a.genre=a.region=a.availability=0;a.query[0]=0;a.favoritesOnly=false;a.installedOnly=true;rebuildResults(a);
 assert(a.count==2);for(int i=0;i<a.count;++i)assert(a.installed[a.matches[i]]);
 press(a,L2);a.nav=4;press(a,CROSS);assert(a.settings && !a.sidebar);
 a.settingsRow=0;bool oldView=a.grid;press(a,CROSS);assert(a.grid!=oldView && a.viewDirty);
 a.settingsRow=1;int oldSort=a.sort;press(a,RIGHT);assert(a.sort==(oldSort+1)%6 && a.settingsDirty);
 a.settingsRow=2;a.backgroundDownload=false;press(a,CROSS);assert(a.backgroundDownload && a.settingsDirty);
 a.settingsRow=6;press(a,CROSS);assert(a.sources.page==1);
 press(a,DOWN);press(a,CROSS);assert(a.sources.page==2);press(a,CROSS);assert(a.sources.request==SRC_IMPORT);
 a.sources.request=SRC_NONE;press(a,CIRCLE);press(a,CIRCLE);
 a.settingsRow=4;press(a,CROSS);assert(a.accountMode==7);press(a,UP);press(a,CROSS);assert(a.accountMode==10);press(a,CIRCLE);press(a,UP);press(a,CROSS);assert(a.accountMode==8);
 press(a,DOWN);press(a,CROSS);assert(a.accountMode==5 && a.browser==1);
 press(a,RIGHT);assert(a.accountMode==6);press(a,RIGHT);assert(a.accountMode==9);press(a,CROSS);assert(!a.accountMode);
 a.offerLocal=true;press(a,SQUARE);assert(a.accountMode==4);press(a,CROSS);assert(a.saveLocal);
 a.saveLocal=a.offerLocal=false;press(a,CROSS);press(a,CROSS);assert(a.accountMode==1);
 strcpy(a.email,"test@example.invalid");press(a,R2);assert(a.accountMode==2);
 assert(!a.revealPassword);press(a,R1);assert(a.revealPassword);
 press(a,CROSS);assert(*a.password);press(a,R1);assert(!a.revealPassword);
 press(a,R1);press(a,CIRCLE);assert(!a.revealPassword && !a.accountMode && !*a.password && !*a.email);
 press(a,CROSS);press(a,CROSS);strcpy(a.email,"test@example.invalid");press(a,R2);
 assert(a.accountMode==2 && !a.revealPassword);press(a,R1);press(a,CROSS);press(a,R2);
 assert(!a.revealPassword && !a.accountMode && a.submitLogin);
 a.submitLogin=false;
 a.signedIn=true;press(a,CROSS);assert(a.accountMode==3);press(a,CROSS);assert(a.signOut);a.signOut=a.signedIn=false;
 a.settingsRow=3;press(a,CROSS);assert(a.cleanupConfirm && a.action==NO_ACTION);
 press(a,CIRCLE);assert(!a.cleanupConfirm && a.action==NO_ACTION);
 press(a,CROSS);press(a,CROSS);assert(a.action==CLEAN_PACKAGES && !a.cleanupConfirm);
 press(a,CIRCLE);assert(!a.settings);
 a.action=NO_ACTION;a.queue=false;a.details=true;a.jobs[0].state=FAILED;a.confirm=true;a.backgroundDownload=false;
 press(a,RIGHT);assert(a.backgroundDownload);press(a,CROSS);assert(a.action==ADD_BACKGROUND && a.queue);
 a.action=NO_ACTION;a.jobs[0].state=BACKGROUND;a.jobs[0].background=true;a.jobSelected=0;
 press(a,TRIANGLE);assert(a.action==NO_ACTION);press(a,CROSS);assert(a.action==NO_ACTION && a.queue);
 press(a,SQUARE);assert(a.action==REMOVE_DOWNLOAD);
 JobRecord record;assert(parseJobRecord("CUSA09267\n",record) && !record.background);
 assert(parseJobRecord("CUSA09267 4\n",record) && record.state==READY && !record.background);
 assert(parseJobRecord("CUSA09267 11 1 123\n",record) && record.background && record.task==123 && record.state==BACKGROUND);
 assert(!parseJobRecord("CUSA09267 11 1\n",record));assert(!parseJobRecord("CUSA09267 999 0 -1",record));
 assert(!parseJobRecord("INVALIDID 1",record));
 a.queue=false;a.search=true;press(a,R2);assert(a.systemKeys);a.systemKeys=false;a.search=false;
 a.details=a.queue=a.confirm=false;
 press(a,L2);a.nav=4;press(a,CROSS);assert(a.settings);
 press(a,L2);assert(a.sidebar && a.nav==4);press(a,RIGHT);press(a,CROSS);
 assert(a.discover && !a.settings && a.shelf==-1);
 assert(galleryStart(0,10)==0 && galleryStart(3,10)==1 && galleryStart(9,10)==5);
 assert(galleryStart(2,3)==0);
 int first=selectedGame(a);assert(shotCount(first)>1);
 press(a,CROSS);assert(a.details);press(a,L2);assert(a.showInfo);press(a,L2);assert(!a.showInfo);
 press(a,R2);assert(a.clip==0 && a.playing);a.videoReady=true;
 press(a,CROSS);assert(a.paused);press(a,CROSS);assert(!a.paused);
 press(a,LEFT);assert(a.jumpSeconds==-10);press(a,RIGHT);assert(a.jumpSeconds==10);
 press(a,TRIANGLE);assert(a.jumpSeconds==-999);press(a,SQUARE);assert(a.muted);
 press(a,R2);assert(!a.playing);
 press(a,DOWN);assert(a.clip==1);press(a,CROSS);assert(a.playing);press(a,R2);
 press(a,UP);press(a,UP);press(a,CROSS);assert(!a.playing);
 press(a,RIGHT);assert(a.qrIndex==1);press(a,LEFT);assert(!a.qrIndex);
 press(a,CIRCLE);assert(a.clip==-1 && a.details && !a.shot);
 press(a,RIGHT);assert(a.detailFocus>0);
 for(int i=0;i<100 && !a.shotsFocus;++i)press(a,DOWN);assert(a.shotsFocus);
 assert(a.mediaClip==0);press(a,DOWN);assert(a.descFocus);press(a,UP);assert(a.shotsFocus && a.mediaClip==0);press(a,CROSS);assert(a.playing);press(a,CIRCLE);assert(a.clip==-1 && a.details && a.shotsFocus && a.mediaClip==0);
 press(a,LEFT);assert(a.shot==shotCount(first)-1);press(a,RIGHT);assert(!a.shot);
 for(int k=0;k<4 && a.mediaClip>=0;k++)press(a,RIGHT);assert(a.mediaClip==-1);press(a,RIGHT);assert(a.shot==1);
 press(a,CROSS);assert(a.fullscreen);press(a,CIRCLE);assert(!a.fullscreen && a.details);press(a,UP);press(a,CIRCLE);
 a.elapsed=App::slideDuration-1;update(a,0);assert(selectedGame(a)!=first && a.slideFade);
 for(int i=0;i<35;++i)update(a,0);
 assert(!a.slideFade);
 for(int i=1;i<12;++i){(void)bundled(gameAt(selectedGame(a)).id,true,a.banner);press(a,R1);}
 assert(selectedGame(a)==first);
 // One ready poster must be visible without waiting for the other four.
 static uint32_t check[WIDTH*HEIGHT];
 a.tileIds[8]=discoveryTile(a,8);a.tileReady[8]=true;
 for(auto& pixel:a.tiles[8])pixel=0xff10cd52;
 render(check,a);
 assert(check[(112+2*74+30)*WIDTH+968]==0xff10cd52);
 a.tileIds[8]=-1;a.tileReady[8]=false;
 for(int i=0;i<catalogCount();++i){
  int count=shotCount(i);assert(count>=0 && count<=10);
  for(int j=0;j<count;++j)assert(!strncmp(shotUrl(i*10+j),"https://",8));
 }
 int blank=-1;
 for(int i=0;i<catalogCount();++i)if(!shotCount(i) && !movieId(i*3)){blank=i;break;}
 if(blank>=0){
  char file[64];snprintf(file,sizeof(file),"%s-0.jpg",gameAt(blank).id);
  indexLocalMedia("/test",file);assert(shotCount(blank)==1 && !strncmp(shotUrl(blank*10),"/test/",6));
  snprintf(file,sizeof(file),"%s-2.mp4",gameAt(blank).id);
  indexLocalMedia("/test",file);assert(!strncmp(movieId(blank*3),"/test/",6));
 }
 press(a,RIGHT);press(a,RIGHT);press(a,DOWN);assert(a.heroFocus==2 && a.slide==1 && !a.slideFade);press(a,UP);press(a,LEFT);press(a,LEFT);assert(selectedGame(a)==first);
 bool saved=a.favorites[first];press(a,RIGHT);press(a,CROSS);assert(a.favorites[first]!=saved && !a.details);
 press(a,LEFT);press(a,CROSS);assert(a.details);press(a,CIRCLE);
 press(a,DOWN);assert(a.shelf==0 && selectedGame(a)==discoveryTile(a,0));
 press(a,R1);assert(a.card==6);press(a,L1);assert(a.card==0);
 for(int n=0;n<25;++n){press(a,DOWN);assert(selectedGame(a)>=0 && selectedGame(a)<catalogCount());}
 press(a,CIRCLE);assert(a.shelf==-1);
 press(a,UP);assert(a.sidebar);press(a,RIGHT);press(a,DOWN);assert(!a.discover);
 press(a,SQUARE);a.key=0;press(a,CROSS);assert(a.count);press(a,LEFT);assert(a.inResults);
 press(a,CROSS);assert(a.details);press(a,CIRCLE);assert(a.search && a.inResults);
 press(a,RIGHT);assert(!a.inResults);press(a,CIRCLE);assert(a.sidebar && a.search);press(a,LEFT);press(a,CROSS);assert(!*a.query && a.count==catalogCount());
 press(a,OPTIONS);assert(a.actionsOpen);press(a,CIRCLE);assert(!a.actionsOpen);
 press(a,OPTIONS);for(int i=0;i<8;++i)press(a,DOWN);press(a,CROSS);assert(a.exitRequested);
 unsigned char h[0x70]={0x7f,'C','N','T'};memcpy(h+0x47,"CUSA09267",9);
 assert(validPackageHeader(h,sizeof(h),"CUSA09267"));assert(!validPackageHeader(h,4,"CUSA09267"));
 assert(!validPackageHeader(h,sizeof(h),"CUSA00000"));h[0]='<';assert(!validPackageHeader(h,sizeof(h),"CUSA09267"));
}
int main(int argc,char** argv){
 tests();static App a;update(a,0);a.connected=true;
 const char* page=argc>2?argv[2]:"library";
 if(!strncmp(page,"tour",4)){
  a.discover=true;beginTour(a,false);
  int step=atoi(page+4);
  for(int i=1;i<step;++i)press(a,R1);
  a.tour.us=1710000;a.bannerGame=selectedGame(a);
  if(!bundled(gameAt(a.bannerGame).id,true,a.banner))a.bannerGame=-1;
  for(int i=0;i<6;++i){int id=discoveryTile(a,i);if(id>=0){a.tileIds[i]=id;a.tileReady[i]=bundled(gameAt(id).id,false,a.tiles[i]);}}
 }
 if(!strcmp(page,"complete")){a.queue=true;a.jobs[0].game=11;a.jobs[0].state=READY;a.completedUs=1000000;a.completedGame=11;}
 if(!strcmp(page,"sources") || !strcmp(page,"import") || !strcmp(page,"manage")){
  a.settings=true;a.sources.page=!strcmp(page,"sources")?1:!strcmp(page,"import")?2:3;
  a.sources.info[0].count=12;a.sources.info[0].enabled=true;
 }
 if(!strncmp(page,"guide",5)){a.settings=true;a.accountMode=atoi(page+5);a.browser=1;}
 if(!strcmp(page,"trailers")){
  a.discover=true;a.details=true;a.shelf=-1;a.bannerGame=selectedGame(a);
  if(!bundled(gameAt(a.bannerGame).id,true,a.banner))a.bannerGame=-1;press(a,R2);press(a,CIRCLE);
 }
 if(!strcmp(page,"guide10")){
  strcpy(a.pairAddress,"192.168.1.24:9842");strcpy(a.pairCode,"ABCDE  23456  FGHJK  789AB");a.pairSeconds=138;
  uint8_t tmp[220];
  assert(qrcodegen_encodeText("http://192.168.1.24:9842/#ABCDE23456FGHJK789AB",tmp,a.pairQr,qrcodegen_Ecc_MEDIUM,1,6,qrcodegen_Mask_AUTO,true));
  assert(qrcodegen_getSize(a.pairQr)==a.pairQr[0]);
  for(int y=0;y<a.pairQr[0];y++)for(int x=0;x<a.pairQr[0];x++){
   int bit=y*a.pairQr[0]+x;
   assert(qrcodegen_getModule(a.pairQr,x,y)==bool(a.pairQr[1+bit/8]&(1<<(bit%8))));
  }
 }
 if(!strcmp(page,"ftp") || !strcmp(page,"fallback")){a.settings=true;a.settingsRow=4;a.accountMode=!strcmp(page,"ftp")?5:4;}
 if(!strcmp(page,"controls")){
  a.discover=a.details=a.playing=a.videoReady=a.paused=true;a.movieFrame=a.screenshot;
  a.positionMs=74000;a.clip=0;
 }
 if(!strcmp(page,"password")){a.settings=true;a.settingsRow=4;a.accountMode=2;strcpy(a.password,"Example123");}
 if(!strcmp(page,"login") || !strcmp(page,"account")){a.settings=true;a.settingsRow=4;if(!strcmp(page,"login"))a.accountMode=1;}
 if(strcmp(page,"settings")==0){a.settings=true;a.settingsRow=2;a.backgroundDownload=true;}
 if(strcmp(page,"cleanup")==0){a.settings=true;a.cleanupConfirm=true;}
 if(strcmp(page,"installed")==0){a.installed[0]=true;a.installed[2]=true;a.installedOnly=true;a.installedScanDone=true;rebuildResults(a);}
 if(!strcmp(page,"discover") || !strcmp(page,"shelves") || !strcmp(page,"studio")){
  a.discover=true;a.elapsed=3450000;a.shelf=!strcmp(page,"discover")?-1:!strcmp(page,"studio")?11:0;
  if(a.shelf<0){a.bannerGame=selectedGame(a);if(!bundled(gameAt(a.bannerGame).id,true,a.banner))a.bannerGame=-1;}
  for(int i=0;i<12;++i){int id=discoveryTile(a,i);if(id>=0){a.tileIds[i]=id;a.tileReady[i]=bundled(gameAt(id).id,false,a.tiles[i]);}}
 }
 if(!strcmp(page,"media") || !strcmp(page,"gamepage") || !strcmp(page,"reader") || !strcmp(page,"description")){
  a.discover=true;if(strcmp(page,"media"))a.slide=10;press(a,CROSS);
  if(!strcmp(page,"gamepage")){press(a,R3);for(int i=0;i<24;i++)update(a,0);}
  if(!strcmp(page,"reader") || !strcmp(page,"description")){
   press(a,DOWN);press(a,DOWN);if(!strcmp(page,"reader"))press(a,CROSS);
  }
  if(!strcmp(page,"media"))press(a,DOWN);
  a.bannerGame=selectedGame(a);
  if(!bundled(gameAt(a.bannerGame).id,true,a.banner))a.bannerGame=-1;
 }
 if(!strcmp(page,"feature") || !strcmp(page,"knight") || !strcmp(page,"western")){
  a.discover=true;a.shelf=-1;a.slide=!strcmp(page,"knight")?7:!strcmp(page,"western")?1:5;a.elapsed=3100000;a.bannerGame=selectedGame(a);
  if(!bundled(gameAt(a.bannerGame).id,true,a.banner))a.bannerGame=-1;
  for(int i=0;i<6;++i){int id=discoveryTile(a,i);a.tileIds[i]=id;a.tileReady[i]=bundled(gameAt(id).id,false,a.tiles[i]);}
 }
 if(strcmp(page,"actions")==0)press(a,OPTIONS);
 if(strcmp(page,"grid")==0)a.grid=true;
 if(strcmp(page,"sidebar")==0){a.sidebar=true;a.nav=1;}
 if(strcmp(page,"diagnostics")==0)a.diagnostics=true;
 if(strcmp(page,"background")==0){a.backgroundDownload=true;a.confirm=true;strcpy(a.query,"CUSA09267");rebuildResults(a);}
 if(strcmp(page,"details")==0 || strcmp(page,"confirm")==0){strcpy(a.query,"CUSA09267");rebuildResults(a);a.details=true;a.confirm=strcmp(page,"confirm")==0;}
 if(strcmp(page,"search")==0){a.search=true;strcpy(a.query,"FINAL");rebuildResults(a);}
 if(strcmp(page,"filters")==0){a.filters=true;a.availability=1;rebuildResults(a);}
 if(strcmp(page,"queue")==0){a.queue=true;a.jobs[0].game=discoveryTile(a,1);a.coverGame=a.jobs[0].game;if(!bundled(gameAt(a.coverGame).id,false,a.cover))a.coverGame=-1;a.jobs[0].state=DOWNLOADING;a.jobs[0].total=80530636800ULL;a.jobs[0].done=33822867456ULL;a.jobs[0].bytesPerSecond=11534336;strcpy(a.jobs[0].message,"Download progress preview");}
 if(strcmp(page,"scroll")==0){a.details=true;press(a,R1);}
 if(strcmp(page,"history")==0){
  a.queue=true;a.nav=2;a.tabPosition=4;a.spaceSnapshot=a.storageKnown=true;
  a.storageFree=30000000000LL;
  for(int i=0;i<catalogCount();++i){
   if(!strcmp(gameAt(i).id,"CUSA09386")){a.jobs[0].game=i;a.jobs[0].state=UNVERIFIED;}
   if(!strcmp(gameAt(i).id,"CUSA04550")){a.jobs[1].game=i;a.jobs[1].state=READY;}
  }
  strcpy(a.jobs[0].message,"No live task. Square clears only this queue entry.");
 }
 if(!strcmp(page,"gallery") || !strcmp(page,"fullscreen")){
  int id=discoveryTile(a,1);
  a.discover=true;a.shelf=0;a.card=1;a.details=true;a.coverGame=id;
  if(!bundled(gameAt(id).id,false,a.cover))a.coverGame=-1;
  for(int i=3;i<argc && i<14;++i){
   FILE* shot=fopen(argv[i],"rb");assert(shot);
   static unsigned char data[4194304];
   int len=fread(data,1,sizeof(data),shot);fclose(shot);
   if(i==3){assert(decodeArt(data,len,true,a.banner));a.bannerGame=id;}
   else{
    assert(decodeArt(data,len,false,a.screenshot,true));a.loadedShot=id*10+i-4;
    a.thumbGame=id;a.thumbState[i-4]=1;thumbnail(a.thumbs[i-4],a.screenshot);
   }
  }
  a.fullscreen=!strcmp(page,"fullscreen");
 }
 for(int i=0;i<24;++i)update(a,0);
 static uint32_t pixels[WIDTH*HEIGHT];
 if(argc==4 && !strcmp(argv[3],"motion")){
  a.elapsed=0;
  for(int frame=0;frame<300;frame++){
   unsigned key=frame==24?L2:frame==61 || frame==96 || frame==150 || frame==179?RIGHT:
                frame==129 || frame==211?LEFT:frame==248?CIRCLE:0;
   update(a,key);render(pixels,a);
   if(fwrite(pixels,sizeof(pixels),1,stdout)!=1)return 1;
  }
  return 0;
 }
 render(pixels,a);
 FILE* f=fopen(argc>1?argv[1]:"preview.ppm","wb");if(!f)return 1;fprintf(f,"P6\n%d %d\n255\n",WIDTH,HEIGHT);
 for(int i=0;i<WIDTH*HEIGHT;++i){unsigned char p[3]={(unsigned char)(pixels[i]>>16),(unsigned char)(pixels[i]>>8),(unsigned char)pixels[i]};fwrite(p,1,3,f);}fclose(f);
 puts("Search, filters, empty results, queue confirmation, cancellation, navigation and package-header tests passed.");
}
