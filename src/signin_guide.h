#pragma once
static const char* browsers[]={"Chrome or Chromium","Safari","Firefox"};
static void guideInput(App& a,unsigned p){
 int& m=a.accountMode;
 if(m==10){if(p&CIRCLE)m=7;return;}
 if(p&CIRCLE){
  if(m==8)m=7;
  else if(m>=5 && m<=6)m=8;
  else if(m==9)m=8;
  else eraseFields(a);
  return;
 }
 if(m==7 || m==8){
  int& row=m==7?a.method:a.browser;
  int n=3;
  row=(row+n+((p&UP)?-1:(p&DOWN)?1:0))%n;
  if(p&CROSS)m=m==7?(row==2?10:row?8:1):5;
 }else if(p&LEFT)m=m==9?6:m==6?5:8;
 else if(p&(RIGHT|CROSS)){if(m==9)eraseFields(a);else m=m==5?6:9;}
}
static void guideView(const App& a){
 int m=a.accountMode;
 if(m==10){
  text(52,121,"Connect a computer",WHITE,2);
  text(54,211,"1    Open Overdrive Companion on a computer on the same Wi-Fi.",WHITE);
  text(54,260,"2    Enter this PS4 address and one-time code in the companion page.",WHITE);
  glass(52,321,1176,174,24,false);
  text(84,346,"PS4 ADDRESS",MUTED,3);text(84,391,*a.pairAddress?a.pairAddress:"Starting...",WHITE,2);
  text(580,346,"ONE-TIME CODE",MUTED,3);
  text(580,400,a.pairCode,ACCENT);
  char label[100];snprintf(label,sizeof(label),"Expires in %d:%02d    /    Keep this screen open. Never share the code.",a.pairSeconds/60,a.pairSeconds%60);
  text(54,542,*a.pairCode?label:"If pairing is unavailable, check Wi-Fi, go back and try again.",WHITE);
  text(54,596,"Overdrive handles pairing. Leave Payloader Server off.",MUTED,3);
  return;
 }
 if(m==7 || m==8){
  bool choose=m==7;
  text(50,117,choose?"Sign in to Archive.org":"Choose your browser",WHITE,2);
  text(52,191,choose?"Choose how to connect this PS4.":"Use your own account on a private computer.",MUTED);
  const char* names[]={"Email and password","Manual session file","Companion device"};
  const char* desc[]={"Enter your details on PS4. Overdrive saves the session, never the password.","Use a web browser and transfer a session file from your computer.","Use your computer keyboard and a one-time code on the same network."};
  for(int i=0;i<3;++i){
   int y=242+i*(choose?109:87);
   option(a,52,y,1176,choose?102:70,i==(choose?a.method:a.browser));
   text(84,y+19,choose?names[i]:browsers[i]);
   if(choose)text(84,y+58,desc[i],MUTED,3);
  }
  text(54,592,"Keep session files private. Anyone with the file may be able to use your account.",ACCENT,3);
  return;
 }
 int page=m==5?1:m==6?2:3;
 char tag[100];snprintf(tag,sizeof(tag),"%s    /    %d of 3",browsers[a.browser],page);
 text(50,110,page==1?"Find your session":page==2?"Create a private file":"Transfer to PS4",WHITE,2);
 text(52,179,tag,ACCENT);
 const char* first[][3]={
  {"Right-click the page and select Inspect. Open Application in the top bar.",
   "If hidden, open the double arrow menu. Expand Storage > Cookies.",
   "Choose https://archive.org and look at the Name and Value columns."},
  {"In Safari > Settings > Advanced, enable features for web developers.",
   "Open Develop > Show Web Inspector (Option + Command + I).",
   "Select Storage > Cookies > archive.org. Find the Name and Value columns."},
  {"Right-click the page and select Inspect. Open the Storage tab.",
   "If hidden, open the double arrow menu in the developer toolbar.",
   "Expand Cookies > https://archive.org. Find the Name and Value columns."}
 };
 const char* one[]={"Sign in at https://archive.org on your own computer.",first[a.browser][0],first[a.browser][1],first[a.browser][2],
  "Locate logged-in-user and logged-in-sig. Keep the exact encoded values.",
  "Never share these values, screenshots or the session file."};
 const char* two[]={"Open Notepad or TextEdit. In TextEdit select Format > Make Plain Text.",
  "Type one line using this pattern. Replace USER and SIG with the values.",
  "logged-in-user=USER; logged-in-sig=SIG",
  "Keep the semicolon and space. Do not add quotes or other cookies.",
  "Save as archive-session.txt in UTF-8, outside cloud folders.",
  "Check the extension. Do not save your password in the file."};
 const char* three[]={"Quit Overdrive. Start your PS4 file server and note the address and port.",
  "Use encrypted transfer. Plain FTP exposes your login on the network.",
  "Connect using the server protocol and port. Upload the file here:",
  "/data/overdrive-ps4/archive-session.txt",
  "Stop the server. Delete the computer copy and clear clipboard history.",
  "Reopen Settings > Archive.org. Sign out to remove this shared session."};
 for(int i=0;i<6;++i){
  int y=248+i*60;
  rect(53,y,34,34,FOCUS,16);char num[2]={(char)('1'+i),0};centered(53,y,34,num,ACCENT);
  text(109,y,page==1?one[i]:page==2?two[i]:three[i],i==5?ACCENT:WHITE);
 }
}
