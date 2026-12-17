#pragma once
// Only visit screens reachable from a clean launch or the Settings tab.
// Inputs are intercepted before the normal action handlers can change user data.
struct Lesson {const char *title,*hint,*key;unsigned button;};
static constexpr Lesson lessons[]={
 {"Discover","Move right twice for featured games. Move down from View game for collections.","Down",DOWN},
 {"Collections","L1 and R1 turn pages. Open a game to explore its media.","X  Details",CROSS},
 {"Game details","Press OPTIONS for favorites, screenshots and trailers.","X  Next",CROSS},
 {"Navigation","Move up from the first row to reach the menu.","Up  Menu",UP},
 {"Change sections","Move right from Discover to highlight Browse.","Right",RIGHT},
 {"Browse","Select the highlighted section to see the full library.","X  Open",CROSS},
 {"Search","Choose Search in the top menu or press Square.","[]  Search",SQUARE},
 {"Find a title","Type a title or ID. Move left from the first column to browse matches.","X  Next",CROSS},
 {"Filters","Choose Filters in OPTIONS or press Triangle in Browse.","/\\  Filters",TRIANGLE},
 {"Sort and filter","Use Left and Right to change a value. Circle returns to the results.","X  Next",CROSS},
 {"Downloads","Use OPTIONS to pause, resume or clear a download.","X  Next",CROSS},
 {"Installed","Choose Refresh in OPTIONS. Some systems only show saved history.","X  Next",CROSS},
 {"Settings","Choose a download mode, sign in or replay this tour here.","X  Finish",CROSS}
};
static constexpr int lastStep=3+sizeof(lessons)/sizeof(*lessons);
static void visit(App& a,int s){
 a.tour.step=s;a.tour.us=0;
 a.discover=s<=9;a.slide=0;a.shelf=(s==5 || s==6)?0:-1;a.card=0;
 a.rowOffset=0;a.slideFade=a.elapsed=0;
 a.details=s==6;a.showInfo=false;a.shot=a.descriptionLine=0;
 a.sidebar=s==8 || s==9;a.nav=s==9?0:5;
 a.search=s==11;a.filters=s==13;a.queue=s==14;a.settings=s==16;
 a.installedOnly=s==15;
 if(a.settings)a.settingsRow=5;
}
void beginTour(App& a,bool replay){
 a.tour={};a.tour.replay=replay;
 a.tour.shelf=a.shelf;a.tour.card=a.card;a.tour.slide=a.slide;
 a.tour.selected=a.selected;
 a.tour.favorites=a.favoritesOnly;a.favoritesOnly=false;
 visit(a,1);
}
static void tourInput(App& a,unsigned p){
 auto& t=a.tour;
 t.us+=a.frameUs>100000?100000:a.frameUs;
 if(t.us>6000000)t.us=6000000;
 int next=t.step;
 if(p&CIRCLE)next=lastStep+1;
 else if(p&L1){if(next>1)--next;}
 else if(next<=3){if(t.us>=3500000 || (p&(CROSS|RIGHT|R1)))++next;}
 else if(p&(lessons[next-4].button|CROSS|R1))++next;
 if(next==t.step)return;
 if(next>lastStep){
  visit(a,0);a.settings=t.replay;a.discover=!t.replay;a.settingsRow=t.replay?5:0;
  a.shelf=t.shelf;a.card=t.card;a.slide=t.slide;a.favoritesOnly=t.favorites;
  rebuildResults(a);if(t.selected>=0 && t.selected<a.count)a.selected=t.selected;
  t.save=!t.replay;
  if(!t.replay && !(p&CIRCLE)){a.sources.page=1;a.sources.first=true;a.sources.row=0;}
  return;
 }
 bool installed=a.installedOnly;
 visit(a,next);
 if(installed!=a.installedOnly || next==10 || next==5 || next==6 || next==9)rebuildResults(a);
}
