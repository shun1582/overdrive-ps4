// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
constexpr int WIDTH=1280, HEIGHT=720, MAX_GAMES=4096, MAX_JOBS=8, COVER_W=180, COVER_H=240;
enum Button : uint32_t { L2=0x0100, R2=0x0200, L3=0x0002, R3=0x0004, OPTIONS=0x0008, UP=0x0010, RIGHT=0x0020, DOWN=0x0040, LEFT=0x0080,
 L1=0x0400, R1=0x0800, TRIANGLE=0x1000, CIRCLE=0x2000, CROSS=0x4000, SQUARE=0x8000 };
enum JobState { EMPTY, QUEUED, DOWNLOADING, CHECKING, READY, INSTALLING, SUBMITTED, FAILED, CANCELLED, INSTALLED, PAUSED, BACKGROUND, UNVERIFIED };
struct Job { bool background=false; int systemTask=-1; int game=-1; JobState state=EMPTY; uint64_t done=0,total=0; uint64_t bytesPerSecond=0; int error=0; char message[120]={}; };
enum Action { NO_ACTION, ADD_DOWNLOAD, CANCEL_DOWNLOAD, INSTALL_PACKAGE, REMOVE_DOWNLOAD, PAUSE_DOWNLOAD, CLEAN_PACKAGES, ADD_BACKGROUND };
struct Game;
struct Tour {
 int step=0;
 unsigned us=0;
 bool replay=false,save=false,favorites=false;int selected=0;
 int shelf=-1,card=0,slide=0;
};
#include "source_ui.h"
struct App {
 int toolbar=-1,heroFocus=0,detailFocus=0;
 bool shotsFocus=false;
 int browseIndex=0,browseGenre=0,browseRegion=0,browseAvailability=0;
 bool browseFavorites=false,browseInstalled=false;
 bool inResults=false,returnToSearch=false,actionsOpen=false;
 int actionRow=0, menuJob=-1, menuState=-1;
 SourceUI sources;
 int browser=0,method=0;
 float hover=0;
 int focusId=-1;
 Tour tour;
 unsigned completedUs=0;
 int completedGame=-1;
 static constexpr int bannerW=WIDTH,bannerH=538;
 uint32_t banner[bannerW*bannerH]={}; int bannerGame=-1;
 unsigned frameUs=16667;
 int syncCount=0, syncMatches=0;
 int clip=-1;
 bool playing=false,videoReady=false,paused=false,muted=false;
 int jumpSeconds=0;unsigned positionMs=0,showControls=0;
 const uint32_t* movieFrame=nullptr;
 unsigned videoBytes=0,videoWidth=0,videoHeight=0;
 const char* videoMessage="";
 unsigned slideFade=0;
 int qrIndex=0;
 bool retryImage=false;
 bool reading=false,descFocus=false;
 unsigned favoriteUs=0;
 int favoriteGame=-1;
 int descriptionLine=0;
 int shot=0,loadedShot=-1;
 bool fullscreen=false,showInfo=false;
 unsigned spin=0;
 static constexpr int tw=224,th=126;
 int thumbGame=-1,thumbState[10]={};
 uint32_t thumbs[10][tw*th]={};
 int accountMode=0,accountKey=0,accountPage=0;
 bool offerLocal=false,saveLocal=false;
 bool clearSaved=false,revealPassword=false,signedIn=false,legacy=false,busy=false,submitLogin=false,signOut=false;
 unsigned char pairQr[220]={};
 char pairAddress[32]={},pairCode[32]={};int pairSeconds=0;
 char email[255]={},password[257]={},accountMessage[120]={};
 uint32_t screenshot[WIDTH*HEIGHT]={};
 bool snapshot=false,spaceSnapshot=false;
 bool rescan=false;
 bool systemKeys=false,keyboardError=false,scanLimited=false; float focusRow=0,tabPosition=0;
 float tabVelocity=0,tabLift=0,liftVelocity=0,tabPulse=0;
 int lastTab=-1;
 bool backgroundDownload=false;
 bool installed[MAX_GAMES]={}, installedOnly=false, installedScanDone=false;
 bool settings=false, cleanupConfirm=false, settingsDirty=false; int settingsRow=0;
 uint32_t stickDirection=0; unsigned stickFrames=0;
 bool storageKnown=false; uint64_t storageFree=0,storageTotal=0;
 int selected=0, matches[MAX_GAMES]={}, count=0;
 bool initialized=false, details=false, diagnostics=false, exitRequested=false, search=false, filters=false, queue=false, confirm=false;
 bool favorites[MAX_GAMES]={}, favoritesOnly=false, favoritesDirty=false;
 static constexpr unsigned slideDuration=6000000;
 int shelf=-1,slide=0,card=0;
 unsigned elapsed=0;
 float rowOffset=0;
 bool discover=false; bool grid=false, viewDirty=false, sidebar=false; int nav=0;
 int tileIds[12]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1}; bool tileReady[12]={};
 uint32_t tiles[12][COVER_W*COVER_H]={};
 int sort=5;
 int savedGenre=0,savedRegion=0,savedAvailability=0;
 bool savedFavorites=false;
 int mediaClip=-1;
 void restoreFilters(){
  genre=savedGenre;region=savedRegion;availability=savedAvailability;favoritesOnly=savedFavorites;
 }
 void rememberFilters(){
  savedGenre=genre;savedRegion=region;savedAvailability=availability;savedFavorites=favoritesOnly;settingsDirty=true;
 }
 int genre=0, region=0, availability=0, filterRow=0, key=0, jobSelected=0;
 char query[49]={}, notice[160]={};
 uint32_t buttons=0, previous=0; unsigned presses=0;
 int padHandle=-1,padResult=0; bool connected=false; uint8_t stickX=128,stickY=128;
 Job jobs[MAX_JOBS]; Action action=NO_ACTION; int actionGame=-1;
 uint32_t cover[COVER_W*COVER_H]={}; int coverGame=-1,coverRevision=0;
 char coverStatus[80]="Cover loads when details are opened";
};
const Game& gameAt(int index);
int catalogCount();
inline int galleryStart(int index,int count){
 if(count<=5 || index<3)return 0;
 return index-2<count-5?index-2:count-5;
}
void indexLocalMedia(const char* dir,const char* filename);
const char* movieId(int key);
int shotCount(int game);
const char* shotUrl(int key);
int discoveryTile(const App&,int slot);
int selectedGame(const App& app);
void rebuildResults(App& app);
void update(App& app,uint32_t buttons);
void render(uint32_t* pixels,const App& app);
const char* jobStateName(JobState state);

void renderStartup(uint32_t* pixels);

#include "gallery_state.h"
void beginTour(App&,bool);
