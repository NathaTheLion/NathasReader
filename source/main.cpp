/*
    3dslibris - main.cpp

    An ebook reader for the Nintendo 3DS.
    Ported from dslibris (Nintendo DS).

    Copyright (C) 2007-2025 Ray Haleblian
    3DS port 2026, modified by Rigle.

    Changes by Rigle (summary):
    - 3DS service/bootstrap flow and framebuffer lifecycle.
    - SD directory initialization for books/prefs/cache paths.
    - Main loop integration for App run/shutdown and 3DS cleanup.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.
*/

#include "shared/main.h"

#include <3ds.h>

#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app/app.h"
#include "app/screen_idle_controller.h"
#include "shared/boot_trace.h"
#include "shared/debug_log.h"
#include "shared/path_constants.h"
#include "app/version.h"
#include "lionden_navigation.h"

namespace {

#ifdef DSLIBRIS_DEBUG
void ShutdownTrace(const char *fmt, ...) {
  if (!fmt)
    return;

  FILE *log = fopen(paths::kLogFile, "a");
  if (!log)
    return;

  char timestamp[80];
  time_t rawtime;
  time(&rawtime);
  struct tm *info = localtime(&rawtime);
  if (!info) {
    fclose(log);
    return;
  }
  strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", info);

  fprintf(log, "[%s] ", timestamp);
  va_list args;
  va_start(args, fmt);
  vfprintf(log, fmt, args);
  va_end(args);
  fputc('\n', log);
  fclose(log);
}
#else
void ShutdownTrace(const char *fmt, ...) {
  (void)fmt;
}
#endif

volatile bool g_early_apt_suspended = false;
volatile bool g_early_apt_exiting = false;
aptHookCookie g_early_apt_hook_cookie;
bool g_early_apt_hook_installed = false;

void EarlyAptHook(APT_HookType hook, void *) {
  boot_trace::RecordAptHook(hook);
  switch (hook) {
  case APTHOOK_ONSUSPEND:
  case APTHOOK_ONSLEEP:
    g_early_apt_suspended = true;
    break;
  case APTHOOK_ONRESTORE:
  case APTHOOK_ONWAKEUP:
    g_early_apt_suspended = false;
    break;
  case APTHOOK_ONEXIT:
    g_early_apt_exiting = true;
    break;
  default:
    break;
  }
}

} // namespace

static void PresentCurrentFrameToBothBuffers(Text *presenter) {
  // Re-blit before each swap so both physical backbuffers receive the same
  // software-rendered frame. Swapping twice without re-blitting would simply
  // alternate between a fresh fatal screen and a stale previous frame.
  for (int i = 0; i < 2; i++) {
    if (presenter)
      presenter->BlitToFramebuffer(); // Blit to backbuffer before each swap.
    gfxFlushBuffers();  // Ensure the backbuffer is updated before swapping.
    gfxSwapBuffers();   // Swap front and back buffers to present the frame.
    gspWaitForVBlank(); // Wait for vertical blank to avoid tearing and sync
                        // with display refresh.
  }
}

//! \param vblanks blanking intervals to wait, -1 for forever, default = -1
int halt(Text *presenter, int vblanks) {
  // Present the current frame to both buffers so we don't alternate between a
  // stale previous frame and the latest fatal/console screen.
  PresentCurrentFrameToBothBuffers(presenter);

  int timer = vblanks;
  while (aptMainLoop()) {
    hidScanInput(); // Updates the state of the input, must be called before
                    // reading keys.
    u32 kDown = hidKeysDown(); // Gets the keys that were just pressed in this
                               // frame (edge-triggered).
    if (kDown & KEY_START)
      break;
    if (timer == 0)
      break;
    else if (timer > 0)
      timer--;

    // In case of a long wait, keep the frame updated to show any status
    // messages.
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
  }
  return 1;
}

// Overload for convenience when no presenter is available (e.g. early init
// failure).
//! \param vblanks blanking intervals to wait, -1 for forever, default = -1
int halt(Text *presenter, const char *msg, int vblanks) {
  printf("%s\n", msg);
  return halt(presenter, vblanks);
}

extern "C" int lionden_anime_main(int, char **);
extern int LionDenMenu(bool, int previous_mode = -1);
extern bool LionDenUpdate(bool automatic);
static bool return_to_launcher = false;

// Lightweight, persistent stage markers for real-hardware crashes. Only
// fixed diagnostic messages are written, never titles, URLs or credentials.
extern "C" void lionden_trace(const char *stage) {
  FILE *log = fopen("sdmc:/3ds/LionDen/diagnostics.log", "a");
  if (!log) return;
  fprintf(log, "%llu %s\n", (unsigned long long)osGetTime(), stage);
  fclose(log);
}

extern "C" void lionden_back(void) {
  return_to_launcher = true;
  lionden_trace("return to launcher requested");
}

static int finish_mode(int result, bool video, int previous_mode) {
  lionden_trace("mode cleanup finished");
  if (!return_to_launcher || result != 0 || aptShouldClose() || envIsHomebrew())
    return result;

  // Show the chooser immediately after normal mode shutdown. Do not rely on
  // an APT jump just to navigate back. Starting a mode still needs a fresh
  // process because each upstream subsystem owns non-reentrant global state.
  gfxInitDefault();
  lionden_trace("returned to launcher");
  const int next = LionDenMenu(video, previous_mode);
  gfxExit();
  if (next >= 0 && !aptShouldClose()) {
    const auto intent = lionden::MakeRelaunchIntent(next);
    aptClearChainloader();
    aptSetChainloaderToSelf();
    aptSetChainloaderArgs(&intent, sizeof intent, nullptr);
    lionden_trace(next == lionden::kUpdates ? "relaunch updater requested" : next == 1 ? "relaunch anime requested" : next == 2 ? "relaunch books requested" : "relaunch manga requested");
  }
  return result;
}
int main(int argc, char **argv) {
  mkdir("sdmc:/3ds", 0777);
  mkdir("sdmc:/3ds/LionDen", 0777);
  lionden_trace("application start");
  boot_trace::Boot("main entry");
  // Initialize 3DS services
  boot_trace::Boot("before gfxInitDefault");
  gfxInitDefault();
  bool is_new_3ds = false;
  APT_CheckNew3DS(&is_new_3ds);
  int mode = -1;
  if (!envIsHomebrew()) {
    lionden::RelaunchIntent intent{};
    bool received = false;
    const Result rc = APT_ReceiveDeliverArg(&intent, sizeof intent, nullptr, nullptr, &received);
    mode = lionden::RelaunchMode(intent, R_SUCCEEDED(rc) && received, is_new_3ds);
  }
  if (mode < 0 && !envIsHomebrew()) {
    if (LionDenUpdate(true) || aptShouldClose()) { gfxExit(); return 0; }
    mode = LionDenMenu(is_new_3ds, lionden::kUpdates);
  } else if (mode < 0) mode = LionDenMenu(is_new_3ds);
  while (mode == lionden::kUpdates && !aptShouldClose()) {
    if (LionDenUpdate(false) || aptShouldClose()) { gfxExit(); return 0; }
    mode = LionDenMenu(is_new_3ds, lionden::kUpdates);
  }
  if (mode < 0) { gfxExit(); return 0; }
  // Don't deliver the chooser's confirmation/return press to a mode on entry.
  while (aptMainLoop()) {
    hidScanInput();
    if (!(hidKeysHeld() & (KEY_A | KEY_B | KEY_START | KEY_TOUCH | KEY_SELECT))) break;
    gspWaitForVBlank();
  }
  if (aptShouldClose()) { gfxExit(); return 0; }
  if (mode == 1 && is_new_3ds) {
    lionden_trace("start anime mode");
    // Let Ani3DS perform its original graphics init on a clean framebuffer.
    gfxExit();
    return finish_mode(lionden_anime_main(argc, argv), is_new_3ds, 1);
  }
  lionden::BooksMode() = mode == lionden::kBooks;
  lionden_trace(lionden::BooksMode() ? "start books mode" : "start manga mode");
  boot_trace::Boot("after gfxInitDefault");
  screen_idle::InitPlatform();
  aptHook(&g_early_apt_hook_cookie, EarlyAptHook, NULL);
  g_early_apt_hook_installed = true;
  boot_trace::Boot("early aptHook installed");
  // Use console on bottom screen for init messages.
  // Once App::Run() starts, BlitToFramebuffer() takes over both screens.
  consoleInit(GFX_BOTTOM, NULL);

  if (is_new_3ds) {
    osSetSpeedupEnable(true);
    // APT_SetAppCpuTimeLimit(30); // Optional: increase CPU time limit for more
    // demanding tasks. Disabled to test.
  }

  boot_trace::Boot("before romfsInit");
  bool romfs_ready =
      (romfsInit() ==
       0); // RomFS is optional; if it fails, built-in assets won't be available
           // but the app can still run with SD card assets.
  boot_trace::Boot(romfs_ready ? "after romfsInit ok" : "after romfsInit failed");
  if (!romfs_ready)
    printf("[WARN] romfsInit failed; built-in CIA assets are unavailable.\n");

  // Create book directory if it doesn't exist
  mkdir("sdmc:/3ds", 0777);
  mkdir("sdmc:/config", 0777);
  mkdir(paths::GetSdmcBase().c_str(), 0777);
  mkdir(paths::GetBookDir().c_str(), 0777);
  mkdir(paths::GetFontDir().c_str(), 0777);
  mkdir(paths::GetResourceDir().c_str(), 0777);
  mkdir(paths::GetCacheBaseDir().c_str(), 0777);
  mkdir(paths::GetCoverCacheDir().c_str(), 0777);

  // Run the app, which takes over the main loop until exit.
  boot_trace::Boot("before app initialization");
  App *app = new App();
  boot_trace::Boot(app ? "after app initialization" : "after app initialization failed");
  App::SetInstance(
      app); // Set the global instance pointer for access in other modules.
  boot_trace::Boot("before entering main loop");
  int result = app->Run();
  boot_trace::Boot("after main loop");

  boot_trace::Boot("before shutdown");
  DBG_LOGF(app, "SHUTDOWN begin env=%s result=%d",
           app->IsHomebrewEnvironment() ? "3dsx/homebrew" : "cia/title",
           result);
  app->PrepareForShutdown();

  // Clean up and exit. App destructor will handle resource cleanup.
  DBG_LOG(app, "SHUTDOWN App destructor begin");
  App::SetInstance(nullptr);
  delete app;
  app = nullptr;
  ShutdownTrace("SHUTDOWN App destructor done");
  boot_trace::Boot("after app shutdown");

  if (romfs_ready) {
    boot_trace::Boot("before romfsExit");
    ShutdownTrace("SHUTDOWN romfsExit begin");
    romfsExit();
    ShutdownTrace("SHUTDOWN romfsExit done");
    boot_trace::Boot("after romfsExit");
  }

  // If Run() returned early (error), wait for user
  if (result != 0) {
    printf("\nPress START to exit.\n");
    PresentCurrentFrameToBothBuffers(NULL);
    while (aptMainLoop()) {
      hidScanInput();
      if (hidKeysDown() & KEY_START)
        break;
      gfxFlushBuffers();
      gfxSwapBuffers();
      gspWaitForVBlank();
    }
  }

  if (g_early_apt_hook_installed) {
    boot_trace::Boot("before early aptUnhook");
    aptUnhook(&g_early_apt_hook_cookie);
    g_early_apt_hook_installed = false;
    boot_trace::Boot("after early aptUnhook");
  }

  ShutdownTrace("SHUTDOWN gfxExit begin");
  screen_idle::ExitPlatform();
  boot_trace::Boot("before gfxExit");
  gfxExit(); // Cleanly exit the graphics system and return to the 3DS home
             // menu.
  ShutdownTrace("SHUTDOWN gfxExit done");
  boot_trace::Boot("after gfxExit");
  ShutdownTrace("SHUTDOWN returning normally");
  boot_trace::Boot("returning normally");
  return finish_mode(result, is_new_3ds, mode);
}
