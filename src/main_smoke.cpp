// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal startup probe: no catalog, stdio, formatting, network or installation.
#include <orbis/VideoOut.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/libkernel.h>
#include <fcntl.h>
#include <stdint.h>
#include "../generated/font.h"

static int logs[2] = {-1, -1};
template<unsigned N> static void note(const char (&s)[N]) {
    for (int fd : logs) if (fd >= 0) sceKernelWrite(fd, s, N - 1);
}
static constexpr int W = 1280, H = 720;
static uint32_t* fb;
static void text(int x, int y, const char* s, uint32_t color) {
    for (; *s; ++s) {
        const unsigned c = (unsigned char)*s;
        if (c < 32 || c > 126) continue;
        const unsigned index = c - 32;
        for (int yy = 0; yy < FONT_H; ++yy)
            for (int xx = 0; xx < FONT_W; ++xx)
                if (FONT_BITMAP[index][yy * FONT_W + xx] > 100 && x + xx < W && y + yy < H)
                    fb[(y + yy) * W + x + xx] = color;
        x += FONT_ADVANCE[index];
    }
}
extern "C" int main() {
    sceKernelMkdir("/data/overdrive-ps4", 0777);
#ifdef ENTRY_PROBE
    logs[0] = sceKernelOpen("/data/overdrive-ps4/entry-test.log", O_WRONLY | O_CREAT | O_APPEND, 0666);
    logs[1] = sceKernelOpen("/mnt/usb0/overdrive-ps4-entry-test.log", O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (logs[1] < 0) logs[1] = sceKernelOpen("/mnt/usb1/overdrive-ps4-entry-test.log", O_WRONLY | O_CREAT | O_APPEND, 0666);
    note("\nENTRY TEST 0.1.2: reached main directly, bypassing libc startup\n");
#else
    logs[0] = sceKernelOpen("/data/overdrive-ps4/boot-test.log", O_WRONLY | O_CREAT | O_APPEND, 0666);
    logs[1] = sceKernelOpen("/mnt/usb0/overdrive-ps4-boot-test.log", O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (logs[1] < 0) logs[1] = sceKernelOpen("/mnt/usb1/overdrive-ps4-boot-test.log", O_WRONLY | O_CREAT | O_APPEND, 0666);
    note("\nBOOT TEST 0.1.1: entered main\n");
#endif
    int video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, 0, 0, nullptr);
    if (video < 0) { note("FAIL video open\n"); return 1; }
    note("OK video open\n");
    constexpr size_t bytes = 0x800000;
    constexpr size_t frameBytes = W * H * 4;
    off_t offset = 0;
    void* memory = nullptr;
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), bytes, 0x200000, 3, &offset) < 0) {
        note("FAIL allocate memory\n"); return 2;
    }
    note("OK allocate memory\n");
    if (sceKernelMapDirectMemory(&memory, bytes, 0x33, 0, offset, 0x200000) < 0) {
        note("FAIL map memory\n"); return 3;
    }
    note("OK map memory\n");
    void* buffers[2] = {memory, (char*)memory + frameBytes};
    OrbisVideoOutBufferAttribute attr = {};
    // Match the OpenOrbis graphics sample's A8R8G8B8 buffer format.
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, W, H, W);
    if (sceVideoOutRegisterBuffers(video, 0, buffers, 2, &attr) < 0) {
        note("FAIL register buffers\n"); return 4;
    }
    note("OK register buffers\n");
    sceVideoOutSetFlipRate(video, 0);
    int padHandle = -1;
    bool padInitialized = false, padOpened = false, cross = false;
    uint32_t previous = 0;
    int active = 0;
    for (int64_t frame = 1;; ++frame) {
        // Show a frame before calling UserService or Pad, isolating their startup.
        if (frame == 120) {
            note("BEGIN user service\n");
            OrbisUserServiceInitializeParams param = {};
            param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
            int result = sceUserServiceInitialize(&param);
            if (result < 0) note("NOTE user service returned an error or was already initialized\n");
            note("END user service; BEGIN pad init\n");
            padInitialized = scePadInit() >= 0;
            if (padInitialized) note("OK pad init\n"); else note("FAIL pad init\n");
        }
        if (frame >= 120 && padInitialized && padHandle < 0 && frame % 60 == 0) {
            OrbisUserServiceUserId user = -1;
            if (sceUserServiceGetInitialUser(&user) >= 0) padHandle = scePadOpen(user, 0, 0, nullptr);
            if (padHandle >= 0) { padOpened = true; note("OK pad open\n"); }
        }
        if (padHandle >= 0) {
            OrbisPadData pad = {};
            if (scePadReadState(padHandle, &pad) >= 0 && pad.connected) {
                uint32_t pressed = pad.buttons & ~previous;
                previous = pad.buttons;
                if (pressed & ORBIS_PAD_BUTTON_CROSS) { cross = !cross; note("OK cross pressed\n"); }
                if (pressed & ORBIS_PAD_BUTTON_OPTIONS) { note("OK exit requested\n"); break; }
            } else previous = 0;
        }
        fb = (uint32_t*)buffers[active];
        for (int i = 0; i < W * H; ++i) fb[i] = cross ? 0xff164b35 : 0xff101b2b;
#ifdef ENTRY_PROBE
        text(80, 85, "OVERDRIVE PS4 / ENTRY TEST 0.1.2", 0xffeeeeee);
#else
        text(80, 85, "OVERDRIVE PS4 / BOOT TEST 0.1.1", 0xffeeeeee);
#endif
        text(80, 160, "Display initialization completed.", 0xff55ddaa);
        text(80, 220, frame < 120 ? "Controller initialization starts in two seconds..." :
            padOpened ? "Controller opened. Press X to change the background." :
            "Controller not available. Check the boot-test log.", 0xffeeeeee);
        text(80, 300, "OPTIONS exits. This is a startup test, not the library app.", 0xffbbbbbb);
#ifdef ENTRY_PROBE
        text(80, 390, "Log: /data/overdrive-ps4/entry-test.log", 0xffbbbbbb);
        text(80, 430, "USB log when writable: overdrive-ps4-entry-test.log", 0xffbbbbbb);
#else
        text(80, 390, "Log: /data/overdrive-ps4/boot-test.log", 0xffbbbbbb);
        text(80, 430, "USB log when writable: overdrive-ps4-boot-test.log", 0xffbbbbbb);
#endif
        if (sceVideoOutSubmitFlip(video, active, 1, frame) < 0) { note("FAIL submit flip\n"); break; }
        bool displayed = false;
        for (int wait = 0; wait < 2000; ++wait) {
            OrbisVideoOutFlipStatus status = {};
            if (sceVideoOutGetFlipStatus(video, &status) < 0) break;
            if (status.flipArg == frame) { displayed = true; break; }
            sceKernelUsleep(1000);
        }
        if (!displayed) { note("FAIL flip timeout\n"); break; }
        if (frame == 1) note("OK first frame displayed\n");
        active ^= 1;
    }
    if (padHandle >= 0) scePadClose(padHandle);
    sceVideoOutClose(video);
    sceKernelMunmap(memory, bytes);
    sceKernelReleaseDirectMemory(offset, bytes);
    note("END boot test\n");
    for (int fd : logs) if (fd >= 0) sceKernelClose(fd);
    return 0;
}
