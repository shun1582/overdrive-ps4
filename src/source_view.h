#pragma once
static void sourceInput(App& a,unsigned p){
 auto& s=a.sources;
 if(s.busy || s.request!=SRC_NONE)return;
 if(p&CIRCLE){
  if(s.page==1){s.page=0;s.first=false;}
  else if(s.page==4)s.page=3;
  else if(s.page==2 && s.row>=2)s.page=3;
  else s.page=1;
  s.message[0]=0;return;
 }
 int delta=p&UP?-1:p&DOWN?1:0;
 if(delta)s.message[0]=0;
 if(s.page==1){
  if(delta || (p&(LEFT|RIGHT) && s.row<2)){if(!delta)delta=s.row?-1:1;do{s.row=(s.row+6+delta)%6;}while(s.row>=2 && !s.info[s.row-2].count);}
  if(!(p&CROSS))return;
  s.message[0]=0;
  if(s.row==0){
   for(int i=1;i<4;++i)if(!s.info[i].count){
    s.slot=i;strcpy(s.edit,"https://");s.ime=a.systemKeys=true;return;
   }
   strcpy(s.message,"Three URLs saved. Select an existing one to edit or remove it.");
  }else if(s.row==1){s.slot=0;s.page=2;}
  else{s.slot=s.row-2;s.choice=0;s.page=3;}
 }else if(s.page==2){if(p&CROSS)s.request=SRC_IMPORT;}
 else if(s.page==4){if(p&CROSS)s.request=SRC_REMOVE;}
 else{
  s.choice=(s.choice+delta+4)%4;
  if(!(p&CROSS))return;
  if(!s.choice)s.request=SRC_REFRESH;
  else if(s.choice==1)s.request=SRC_TOGGLE;
  else if(s.choice==2){
   if(!s.slot)s.page=2;
   else{strcpy(s.edit,s.info[s.slot].address);s.ime=a.systemKeys=true;}
  }else s.page=4;
 }
}
static void sourceView(const App& a){
 const auto& s=a.sources;
 const auto& f=s.info[s.slot];
 text(52,106,s.page==1?(s.first?"Set up your library":"Sources"):s.page==2?"Import a JSON file":s.page==3?"Manage source":"Remove this source?",WHITE,2);
 if(s.page==1){
  text(54,173,s.first?"Add a trusted catalog to enable downloads, or press Circle to browse.":"The first enabled source for each title ID takes priority.",MUTED);
  for(int i=0;i<2;++i){
   int x=50+600*i;
   option(a,x,223,580,111,s.row==i);
   int cx=x+50,cy=277;
   rect(cx-23,cy-23,46,46,rgb(54,55,59),16);
   if(i){
    line(cx,cy-13,cx,cy+5,ACCENT);line(cx-8,cy-2,cx,cy+6,ACCENT);line(cx+8,cy-2,cx,cy+6,ACCENT);
    rect(cx-12,cy+11,25,2,ACCENT);
   }else{rect(cx-12,cy-1,25,3,ACCENT);rect(cx-1,cy-12,3,25,ACCENT);}
   text(x+95,244,i?"Import from PS4":"Add catalog URL");
   text(x+95,287,i?"Use source.json from console storage":"Archive.org item, collection or HTTPS JSON",MUTED,3);
  }
  text(52,359,"SAVED SOURCES",ACCENT,3);
  bool has=false;
  for(int i=2;i<6;++i){
   int y=391;
   for(int k=0;k<i-2;++k)if(s.info[k].count)y+=49;
   if(!s.info[i-2].count)continue;
   has=true;option(a,48,y,1184,43,i==s.row);
   char name[160],state[80];
   {
    const auto& item=s.info[i-2];
    if(i==2)strcpy(name,"Local catalog");
    else snprintf(name,sizeof(name),"Web %d    /    %.*s",i-2,(int)strcspn(item.address+8,"/?"),item.address+8);
    snprintf(state,sizeof(state),"%d games   /   %s",item.count,item.enabled?"Enabled":"Disabled");
   }
   text(74,y+6,name,WHITE,1,838);text(1200-textWidth(state),y+6,state,i==s.row?ACCENT:MUTED);
  }
  if(!has){
   text(52,415,"No catalogs added yet",WHITE);
   text(52,463,"You can still explore games, watch trailers and save favorites.",MUTED);
  }
 }else if(s.page==2){
  const char* steps[]={"1    Save the catalog as source.json on your computer. Maximum size is 1 MiB.",
    "2    Start your PS4 file server. Connect using its address, port and protocol.",
    "3    Upload the file to /data/overdrive-ps4/source.json and stop the server.",
    "4    Choose Import below. Overdrive checks the title IDs and download links."};
  for(int i=0;i<4;++i)text(54,203+i*63,steps[i],WHITE);
  text(54,467,f.count?"This replaces your local catalog after validation.":"Only import files you trust. Never include passwords or cookies.",MUTED);
  option(a,50,525,330,57,true);text(82,537,"Import source.json");
 }else if(s.page==3){
  char label[300];snprintf(label,sizeof(label),"%d matches    /    %.*s",f.count,s.slot?(int)strcspn(f.address,"?"):40,s.slot?f.address:"Local file   /   source.json");
  text(54,182,label,MUTED);
  const char* items[]={"Refresh source",f.enabled?"Disable source":"Enable source",s.slot?"Edit URL":"Replace file","Remove source"};
  for(int i=0;i<4;++i){int y=250+i*74;option(a,50,y,1180,62,s.choice==i);text(76,y+16,items[i]);}
 }else{
  text(50,220,"This removes the cached catalog. Your installed games and original file stay in place.");
  option(a,50,315,380,60,true);text(76,328,"Confirm removal");
 }
 if(*s.message)text(52,596,s.message,ACCENT);
}
