// Included after Request and the shared service mutex helpers.
#include "archive_login.h"
static char form[1600],reply[32768],candidate[4096];
static const char* authMessage="";
static bool loginPending=false,logoutPending=false;
static void scrubLogin(){
 clearSecret(form,sizeof(form));clearSecret(reply,sizeof(reply));clearSecret(candidate,sizeof(candidate));
}
static const char* doLogin(){
 if(http<0)return "Network unavailable. Reopen Overdrive when connected.";
 const char* endpoint="https://archive.org/services/xauthn/?op=login";
 Request r;r.art=true;
 r.tmpl=sceHttpCreateTemplate(http,"OverdriveStore/0.9.19",ORBIS_HTTP_VERSION_1_1,0);
 if(r.tmpl<0 || httpRedirect(r.tmpl,0)<0)return "Cannot start secure sign-in.";
 sceHttpSetConnectTimeOut(r.tmpl,10000000);httpRecvTimeout(r.tmpl,15000000);
 sceHttpSetResolveTimeOut(r.tmpl,10000000);sceHttpSetSendTimeOut(r.tmpl,10000000);
 r.conn=sceHttpCreateConnectionWithURL(r.tmpl,endpoint,false);
 if(r.conn<0)return "Cannot connect to Archive.org.";
 r.req=sceHttpCreateRequestWithURL(r.conn,ORBIS_METHOD_POST,endpoint,strlen(form));
 if(r.req<0 || sceHttpAddRequestHeader(r.req,"Content-Type","application/x-www-form-urlencoded",0)<0 ||
    sceHttpAddRequestHeader(r.req,"Accept-Encoding","identity",0)<0)return "Could not create the login request.";
 lock();artRequest=r.req;bool quit=stopping;unlock();
 if(quit || sceHttpSendRequest(r.req,form,strlen(form))<0)return "Secure connection failed. Check network and console date.";
 clearSecret(form,sizeof(form));
 int code=0;
 if(sceHttpGetStatusCode(r.req,&code)<0 || code!=200)
  return code==429?"Too many attempts. Wait before signing in again.":"Archive.org declined the request. Check your account.";
 size_t n=0;
 while(n<sizeof(reply)-1 && !interrupted(-1)){
  int got=sceHttpReadData(r.req,reply+n,sizeof(reply)-1-n);
  if(got<0)return "Connection interrupted. Please try again.";
  if(!got)break;
  n+=got;
 }
 static LoginResponse parser;
 if(n==sizeof(reply)-1)return "Archive.org response too large. Session was not saved.";
 if(!parser.parse(reply,n,candidate,sizeof(candidate))){
  if(!parser.accepted)return parser.error;
  char* headers=nullptr;size_t bytes=0;
  if(sceHttpGetAllResponseHeaders(r.req,&headers,&bytes)<0 ||
     !loginHeaderSession(headers,bytes,candidate,sizeof(candidate),reply,sizeof(reply)))return parser.error;
 }
 return nullptr;
}
static void processLocal(){
 bool ok=false;
 if(*profileDir && *accountSession){
  mkdir(profileDir,0700);
  ok=SessionFile(profileDir).save(accountSession) && verifySession(accountSession,true);
 }
 lock();localPending=false;localPresent=true;offerLocal=!ok;
 authMessage=ok?"Local session saved and verified. Sign out to delete it.":"Could not verify local storage. Keep this app open.";
 unlock();
}
static void processLogin(){
 const char* error=doLogin();
 int saved=(!error && saveAvailable)?accountSave.run(AccountSave::Write,candidate):0;
 bool confirmed=saved==1 && verifySession(candidate,false);
 lock();
 if(!error){
  offerLocal=!confirmed && *profileDir;
  memcpy(accountSession,candidate,sizeof(candidate));
  savePresent=saved!=0 && saved!=-3;
 }
 authMessage=error?error:confirmed?"Signed in. PS4 save verified.":offerLocal?
  "Signed in. PS4 save failed. Press Square for local storage.":"Signed in for this launch only. Profile unavailable.";
 scrubLogin();loginPending=false;
 unlock();
}
static void processLogout(){
 bool removed=!savePresent || accountSave.run(AccountSave::Erase)==1;
 bool localRemoved=!localPresent || SessionFile(profileDir).erase();
 bool oldRemoved=!legacySession || SessionFile::removeFile(legacyPath);
 lock();
 offerLocal=false;if(localRemoved)localPresent=false;
 if(removed)savePresent=false;
 if(oldRemoved)legacySession=false;
 authMessage=!removed || !oldRemoved || !localRemoved?"Could not remove saved session. Retry sign-out.":
  !saveAvailable?"Signed out in memory. Could not check PS4 Save Data.":"Signed out of Overdrive on this PS4.";
 logoutPending=false;
 unlock();
}
static void accountTick(App& a){
 // Caller holds the mutex. The worker owns the form until it publishes the result.
 if(a.submitLogin){
  a.submitLogin=false;
  if(!loginPending){
   loginPending=loginForm(a.email,a.password,form,sizeof(form));
   authMessage=loginPending?"Signing in...":"Enter your email and password.";
   if(!loginPending)scrubLogin();
  }
  clearSecret(a.email,sizeof(a.email));clearSecret(a.password,sizeof(a.password));
 }
 if(a.saveLocal){
  a.saveLocal=false;
  if(offerLocal && !loginPending && !logoutPending && *accountSession){
   localPending=true;authMessage="Saving local session...";
  }
 }
 if(a.signOut && !localPending){
  a.signOut=false;
  clearSecret(accountSession,sizeof(accountSession));
  logoutPending=true;authMessage="Signing out...";
 }
 a.signedIn=accountSession[0]!=0;a.legacy=legacySession;
 a.offerLocal=offerLocal && !localPending;
 a.clearSaved=(savePresent || localPresent) && !a.signedIn;
 a.busy=localPending || !accountReady || loginPending || logoutPending;
 snprintf(a.accountMessage,sizeof(a.accountMessage),"%s",authMessage);
}
