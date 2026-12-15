#pragma once
#include "archive_auth.h"
static const char* layouts[]={
 "1234567890-+qwertyuiop@.asdfghjkl_!?zxcvbnm,/:' ",
 "1234567890-+QWERTYUIOP@.ASDFGHJKL_!?ZXCVBNM,/:' ",
 "1234567890-+!@#$%^&*()_=~`[]{}<>|\\/;:\"',.?+-$%& "
};
static void eraseFields(App& a){
 clearSecret(a.email,sizeof(a.email));clearSecret(a.password,sizeof(a.password));
 a.revealPassword=false;
 a.accountMode=a.accountKey=a.accountPage=0;
}
#include "signin_guide.h"
static void accountInput(App& a,unsigned p){
 if(a.accountMode>=5){guideInput(a,p);return;}
 if(p&CIRCLE){eraseFields(a);return;}
 if(a.accountMode==4){if(p&CROSS){a.saveLocal=true;eraseFields(a);}return;}
 if(a.accountMode==3){
  if(p&CROSS){a.signOut=true;eraseFields(a);}
  return;
 }
 if(a.accountMode==2 && (p&R1))a.revealPassword=!a.revealPassword;
 int& key=a.accountKey;
 if(p&LEFT)key=key/12*12+(key+11)%12;
 if(p&RIGHT)key=key/12*12+(key+1)%12;
 if(p&UP)key=(key+36)%48;
 if(p&DOWN)key=(key+12)%48;
 if(p&TRIANGLE)a.accountPage=(a.accountPage+1)%3;
 char* str=a.accountMode==1?a.email:a.password;
 size_t n=strlen(str);
 if((p&SQUARE) && n)str[n-1]=0;
 if(p&R2){
  if(a.accountMode==1 && strchr(a.email,'@') && a.email[0]!='@' && strchr(a.email,'@')[1]){
   a.revealPassword=false;a.accountMode=2;a.accountPage=a.accountKey=0;
  }else if(a.accountMode==2 && n){a.revealPassword=false;a.submitLogin=true;a.accountMode=0;}
  return;
 }
 if((p&CROSS) && n+1<(a.accountMode==1?sizeof(a.email):sizeof(a.password))){
  char c=layouts[a.accountPage][key];
  if(c && (c!=' ' || a.accountMode==2)){str[n]=c;str[n+1]=0;}
 }
}
static void accountView(const App& a){
 if(a.accountMode==4){
  text(48,134,"Save on this PS4?",WHITE,2);
  text(48,245,"PS4 Save Data could not be verified. Overdrive can save a local session instead.",WHITE);
  text(48,306,"The file is unencrypted. Other apps or FTP users could access your account.",ACCENT);
  text(48,367,"Use this only on a private console. Your password is never saved.",WHITE);
  text(48,428,"Sign out here to delete the file. Circle keeps this login in memory only.",MUTED);
  return;
 }
 if(a.accountMode>=5){guideView(a);return;}
 if(a.accountMode==3){
  text(48,143,"Sign out of Archive.org?",WHITE,2);
  text(48,241,a.legacy?"This clears the session and deletes archive-session.txt on this PS4.":"This removes your saved Archive.org session from this PS4 profile.",WHITE);
  text(48,289,"Downloads already in progress can finish.",MUTED);
  return;
 }
 bool email=a.accountMode==1;
 text(48,110,"Archive.org",WHITE,2);
 text(49,182,email?"1 / 2     Account email":"2 / 2     Password",ACCENT);
 char mask[65]={};size_t n=strlen(a.password);
 memset(mask,'*',n>64?64:n);
 rect(48,227,1184,58,PANEL);
 const char* value=email?a.email:(a.revealPassword?a.password:mask);
 size_t first=strlen(value);int width=0;
 while(first){
  unsigned c=(unsigned char)value[first-1];
  width+=FONT_ADVANCE[(c>=32 && c<=126?c:63)-32];
  if(width>940)break;
  --first;
 }
 text(70,240,value+first,WHITE,1,1020);
 if(!email)text(965,182,a.revealPassword?"R1   Hide password":"R1   Show password",ACCENT);
 text(1040,240,email?"R2   Next":"R2   Sign in",ACCENT);
 for(int i=0;i<48;++i){
  int x=50+i%12*99,y=310+i/12*65;
  rect(x,y,90,56,i==a.accountKey?WHITE:PANEL,10);
  char k[]={layouts[a.accountPage][i],0};
  centered(x,y+13,90,*k==' '?"Space":k,i==a.accountKey?BG:WHITE);
 }
 text(48,593,"Overdrive will try PS4 Save Data. Your password is never saved.",MUTED);
}
