// SPDX-License-Identifier: GPL-3.0-or-later
#include "app.h"
#include "tour_save.h"
#include "services.h"
#include <orbis/VideoOut.h>
#include <orbis/Pad.h>
#include <orbis/ImeDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include <orbis/libkernel.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>

static FILE* logfile;
static void log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    if (logfile) { vfprintf(logfile, format, args); fputc('\n', logfile); fflush(logfile); }
    va_end(args);
}
struct KeyboardDialog {
 decltype(&sceImeDialogInit) init=nullptr;
 decltype(&sceImeDialogGetStatus) status=nullptr;
 decltype(&sceImeDialogGetResult) result=nullptr;
 decltype(&sceImeDialogTerm) term=nullptr;
 bool load(){
  if(init)return true;
  sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG);
  OrbisKernelModule modules[256];
  size_t count=0;
  if(sceKernelGetModuleList(modules,256,&count)!=0)return false;
  for(size_t i=0;i<count && i<256;++i){
   KeyboardDialog found;
   if(sceKernelDlsym(modules[i],"sceImeDialogInit",(void**)&found.init)==0 &&
      sceKernelDlsym(modules[i],"sceImeDialogGetStatus",(void**)&found.status)==0 &&
      sceKernelDlsym(modules[i],"sceImeDialogGetResult",(void**)&found.result)==0 &&
      sceKernelDlsym(modules[i],"sceImeDialogTerm",(void**)&found.term)==0 &&
      found.init && found.status && found.result && found.term){
    *this=found;return true;
   }
  }
  return false;
 }
};
static bool keyboard(App& app){
 static KeyboardDialog dialog;
 static bool open=false;
 static uint16_t value[256];
 static bool source=false;
 if(!open && !app.systemKeys)return false;
 if(!open){
  app.systemKeys=false;source=app.sources.ime;app.sources.ime=false;int user=-1;
  OrbisImeDialogSetting settings={};
  settings.type=ORBIS_TYPE_BASIC_LATIN;settings.enterLabel=ORBIS_BUTTON_LABEL_SEARCH;
  settings.maxTextLength=source?255:48;settings.inputTextBuffer=reinterpret_cast<wchar_t*>(value);
  memset(value,0,sizeof(value));const char* start=source?app.sources.edit:app.query;for(size_t i=0;start[i] && i<255;++i)value[i]=(unsigned char)start[i];
  int rc=sceUserServiceGetInitialUser(&user);settings.userId=user;
  if(rc>=0)rc=dialog.load()?dialog.init(&settings,nullptr):-1;
  if(rc<0){if(source)strcpy(app.sources.message,"Keyboard unavailable. Use file import instead.");else app.keyboardError=true;log("keyboard init %08x",rc);return true;}
  open=true;
 }else if(dialog.status()!=ORBIS_DIALOG_STATUS_RUNNING){
  OrbisDialogResult result={};
  if(dialog.result(&result)==0 && result.endstatus==ORBIS_DIALOG_OK){
   if(source){
    int n=0;for(;n<255 && value[n];++n)app.sources.edit[n]=value[n]<128?(char)value[n]:' ';
    app.sources.edit[n]=0;
    if(n)app.sources.request=SRC_URL;
   }else{
   int n=0;for(;n<48 && value[n];++n)app.query[n]=value[n]<128?(char)value[n]:'?';
   app.query[n]=0;rebuildResults(app);app.inResults=app.count>0;}
  }
  dialog.term();open=false;
 }
 return true;
}
static int runApp() {
    mkdir("/data/overdrive-ps4", 0777);
    logfile = fopen("/data/overdrive-ps4/prototype.log", "w");
    log("Overdrive PS4 catalog 0.9.26 starting");
    int video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, nullptr);
    log("sceVideoOutOpen: %d", video);
    if (video < 0) return 1;
    const size_t frameBytes = WIDTH * HEIGHT * sizeof(uint32_t);
    const size_t alignment = 0x200000;
    const size_t memoryBytes = (2 * frameBytes + alignment - 1) & ~(alignment - 1);
    off_t offset = 0;
    void* memory = nullptr;
    int rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), memoryBytes, alignment, 3, &offset);
    log("allocate display memory: %d", rc);
    if (rc < 0) { sceVideoOutClose(video); return 2; }
    rc = sceKernelMapDirectMemory(&memory, memoryBytes, 0x33, 0, offset, alignment);
    log("map display memory: %d", rc);
    if (rc < 0) { sceKernelReleaseDirectMemory(offset, memoryBytes); sceVideoOutClose(video); return 3; }
    void* buffers[2] = {memory, (char*)memory + frameBytes};
    memset(memory, 0, memoryBytes);
    OrbisVideoOutBufferAttribute attr = {};
    sceVideoOutSetBufferAttribute(&attr, 0x80000000,
        ORBIS_VIDEO_OUT_TILING_MODE_LINEAR, ORBIS_VIDEO_OUT_ASPECT_RATIO_16_9, WIDTH, HEIGHT, WIDTH);
    rc = sceVideoOutRegisterBuffers(video, 0, buffers, 2, &attr);
    log("register 1280x720 linear buffers: %d", rc);
    if (rc < 0) {
        sceVideoOutClose(video); sceKernelMunmap(memory, memoryBytes);
        sceKernelReleaseDirectMemory(offset, memoryBytes); return 4;
    }
    sceVideoOutSetFlipRate(video, ORBIS_VIDEO_OUT_FLIP_60HZ);
    OrbisUserServiceInitializeParams params = {};
    params.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    rc = sceUserServiceInitialize(&params);
    log("user service initialize: %d", rc);
    const int padInit = scePadInit();
    log("pad initialize: %d", padInit);
    static App app;app.discover=true;
    const char* tourPath="/data/overdrive-ps4/tour.done";
    if(!sawTour(tourPath))beginTour(app,false);
    bool servicesAttempted = false;
    bool splashHidden = false;
    int active = 0;
    uint64_t tick = 0;
    int64_t frame = 1;
    while (!app.exitRequested) {
        if (app.padHandle < 0 && padInit >= 0 && tick % 60 == 0) {
            OrbisUserServiceUserId user = -1;
            rc = sceUserServiceGetInitialUser(&user);
            if (rc >= 0) app.padHandle = scePadOpen(user, ORBIS_PAD_PORT_TYPE_STANDARD, 0, nullptr);
            log("controller open: user result %d, handle %d", rc, app.padHandle);
        }
        uint32_t buttons = 0;
        if (app.padHandle >= 0) {
            OrbisPadData pad = {};
            app.padResult = scePadReadState(app.padHandle, &pad);
            const bool wasConnected = app.connected;
            app.connected = app.padResult >= 0 && pad.connected;
            if (app.connected) { buttons = pad.buttons; app.stickX = pad.leftStick.x; app.stickY = pad.leftStick.y; }
            if(!app.connected){app.stickX=128;app.stickY=128;}
            if (wasConnected != app.connected) log("controller connected: %d, read result %d", app.connected, app.padResult);
            if (app.padResult < 0) { scePadClose(app.padHandle); app.padHandle = -1; }
        }
        const int oldSelection = app.selected;
        const bool oldDetails = app.details, oldDiagnostics = app.diagnostics;
        static uint64_t lastUpdate=0;
        uint64_t now=sceKernelGetProcessTime();
        app.frameUs=lastUpdate && now>lastUpdate ? (unsigned)(now-lastUpdate) : 16667;
        lastUpdate=now;
        const bool splash = frame == 1;
        if(splash || keyboard(app))app.previous=buttons;else update(app, buttons);
        if (servicesAttempted) servicesTick(app);
        if(app.tour.save){
            if(!rememberTour(tourPath))log("Could not save tour completion");
            app.tour.save=false;
        }
        if (oldSelection != app.selected || oldDetails != app.details || oldDiagnostics != app.diagnostics)
            log("navigation: selection %d, details %d, diagnostics %d", app.selected, app.details, app.diagnostics);
        if (app.exitRequested) break;
        // Keep compositing reads in ordinary memory, then stream the finished frame once.
        alignas(64) static uint32_t canvas[WIDTH*HEIGHT];
        // With no overlay the retained decoder slot is already a finished frame.
        if(app.playing && app.videoReady && app.movieFrame && !app.paused && !app.showControls)
            memcpy(buffers[active],app.movieFrame,frameBytes);
        else {
            if(splash)renderStartup(canvas);else render(canvas, app);
            memcpy(buffers[active],canvas,frameBytes);
        }
        rc = sceVideoOutSubmitFlip(video, active, ORBIS_VIDEO_OUT_FLIP_VSYNC, frame);
        if (rc < 0) { log("submit flip failed: %d", rc); break; }
        if (!splashHidden && frame <= 120) {
            if (frame == 1) {
                const int load = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
                log("system service load: %08x", load);
            }
            const int hide = sceSystemServiceHideSplashScreen();
            splashHidden = hide >= 0;
            if (splashHidden || frame == 1 || frame == 120) log("hide system splash: %08x", hide);
        }
        // Wait for the submitted frame before reusing either buffer. Bound the wait so a
        // display failure produces a log instead of trapping the process forever.
        bool displayed = false;
        for (int wait = 0; wait < 2000; ++wait) {
            OrbisVideoOutFlipStatus status = {};
            rc = sceVideoOutGetFlipStatus(video, &status);
            if (rc < 0) break;
            if (status.flipArg == frame) { displayed = true; break; }
            sceKernelUsleep(1000);
        }
        if (!displayed) { log("display flip timed out; status %d", rc); break; }
        if (frame == 1) log("first frame displayed; catalog entries %d", catalogCount());
        if (frame == 2) {
            log("first library frame displayed");
            servicesAttempted = true;
            const bool ready = servicesStart();
            log("background worker created: %d", ready);
        }
        active ^= 1;
        ++frame; ++tick;
    }
    log("leaving prototype");
    servicesStop();
    if (app.padHandle >= 0) scePadClose(app.padHandle);
    // Close VideoOut before releasing buffers that the scanout may still be reading.
    sceVideoOutClose(video);
    sceKernelMunmap(memory, memoryBytes);
    sceKernelReleaseDirectMemory(offset, memoryBytes);
    return 0;
}

extern "C" int main() {
    const int result = runApp();
    log("application finished: %d; requesting system exit", result);
    // Returning from main reaches libc's _exit, which raised SIGSYS on the
    // user's console. Ask SystemService to end the application instead.
    const int rc = sceSystemServiceLoadExec("exit", nullptr);
    log("system exit returned: %d; close application using the PS menu", rc);
    if (logfile) { fclose(logfile); logfile = nullptr; }
    // Never fall back to the known failing _exit path, even if the service
    // rejects the request. The PS menu can still close this process.
    for (;;) sceKernelUsleep(100000);
}
