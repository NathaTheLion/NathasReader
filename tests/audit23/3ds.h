#pragma once
// Host stubs for AUDIT19 tests. Time advances on each simulated vblank so the
// prediction/open timeouts can be exercised deterministically without sleep.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <new>
#include <string>
#include <thread>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s32 = int32_t;
using s64 = int64_t;
using Result = int;
using Thread = std::thread *;
using gfxScreen_t = int;

enum { GFX_TOP, GFX_BOTTOM, GFX_LEFT };
enum { SWKBD_TYPE_NORMAL, SWKBD_NOTEMPTY_NOTBLANK, SWKBD_BUTTON_CONFIRM };
enum {
  KEY_A = 1, KEY_B = 2, KEY_SELECT = 4, KEY_START = 8, KEY_DRIGHT = 16,
  KEY_DLEFT = 32, KEY_DUP = 64, KEY_DDOWN = 128, KEY_R = 256, KEY_L = 512,
  KEY_X = 1024, KEY_Y = 2048, KEY_TOUCH = 4096,
  KEY_RIGHT = KEY_DRIGHT, KEY_LEFT = KEY_DLEFT,
  KEY_UP = KEY_DUP, KEY_DOWN = KEY_DDOWN
};
enum { RESET_STICKY = 0, CUR_THREAD_HANDLE = 1 };
enum { MEMREGION_ALL = 0 };

struct touchPosition { int px = 0, py = 0; };
struct SwkbdState {};

struct LightLock { std::mutex m; };
inline void LightLock_Init(LightLock *) {}
inline void LightLock_Lock(LightLock *l) { l->m.lock(); }
inline void LightLock_Unlock(LightLock *l) { l->m.unlock(); }

struct LightEvent {
  std::mutex mutex;
  std::condition_variable cv;
  bool ready = false;
};
inline void LightEvent_Init(LightEvent *e, int) {
  std::lock_guard<std::mutex> l(e->mutex);
  e->ready = false;
}
inline void LightEvent_Clear(LightEvent *e) {
  std::lock_guard<std::mutex> l(e->mutex);
  e->ready = false;
}
inline void LightEvent_Wait(LightEvent *e) {
  std::unique_lock<std::mutex> l(e->mutex);
  e->cv.wait(l, [&] { return e->ready; });
}
inline void LightEvent_Signal(LightEvent *e) {
  std::lock_guard<std::mutex> l(e->mutex);
  e->ready = true;
  e->cv.notify_all();
}

inline std::atomic<uint64_t> hostExtraMs{0};
inline uint64_t hostNowMs() {
  using namespace std::chrono;
  return (uint64_t)duration_cast<milliseconds>(
      steady_clock::now().time_since_epoch()).count();
}
inline u64 osGetTime() { return hostNowMs() + hostExtraMs.load(); }
inline void hostAdvance(u64 ms) { hostExtraMs.fetch_add(ms); }

inline std::deque<u32> hostKeys;
inline u32 hostCurrentKey = 0;
inline bool hostApt = true;
inline int hostFreeCount = 0;
inline int hostJoinCount = 0;

inline void hostPushKey(u32 key) { hostKeys.push_back(key); }
inline void hostClearKeys() { hostKeys.clear(); hostCurrentKey = 0; }
inline void hostResetInput() {
  hostClearKeys();
  hostApt = true;
}
inline void hidScanInput() {
  if (!hostKeys.empty()) {
    hostCurrentKey = hostKeys.front();
    hostKeys.pop_front();
  } else {
    hostCurrentKey = 0;
  }
}
inline bool closeNotice20=false;
inline u32 hidKeysDown() { return closeNotice20 ? KEY_A : hostCurrentKey; }
inline u32 hidKeysDownRepeat() { return hostCurrentKey; }
inline u32 hidKeysHeld() { return hostCurrentKey; }
inline void hidTouchRead(touchPosition *t) { if (t) *t = touchPosition(); }
inline void hidSetRepeatParameters(int, int) {}
inline bool aptMainLoop() { return hostApt; }
inline void gspWaitForVBlank() {
  hostAdvance(9);
  std::this_thread::sleep_for(std::chrono::milliseconds(8));
}
inline void svcSleepThread(long long ns) {
  if (ns <= 0) return;
  std::this_thread::sleep_for(std::chrono::nanoseconds(ns));
}

inline u8 topBuf[400 * 240 * 3];
inline u8 bottomBuf[320 * 240 * 3];
inline u8 *gfxGetFramebuffer(int s, int, void *, void *) {
  return s == GFX_TOP ? topBuf : bottomBuf;
}
inline void gfxFlushBuffers() {}
inline void gfxSwapBuffers() {}
inline void swkbdInit(...) {}
inline void swkbdSetHintText(...) {}
inline void swkbdSetValidation(...) {}
inline int swkbdInputText(...) { return 0; }

inline int socInit(...) { return 0; }
inline void socExit() {}
inline bool R_FAILED(int r) { return r < 0; }
inline unsigned char osGetWifiStrength() { return 2; }
inline u32 linearSpaceFree() { return 32u * 1024u * 1024u; }
inline u64 osGetMemRegionFree(int) { return 64u * 1024u * 1024u; }

inline int svcGetThreadPriority(...) { return 0; }
inline Thread threadCreate(void (*f)(void *), void *p, unsigned, int, int, bool) {
  return new (std::nothrow) std::thread(f, p);
}
inline Result threadJoin(Thread t, u64) {
  if (!t) return -1;
  if (t->joinable()) t->join();
  ++hostJoinCount;
  return 0;
}
inline void threadFree(Thread t) {
  if (!t) return;
  delete t;
  ++hostFreeCount;
}
inline bool R_SUCCEEDED(int x) { return x >= 0; }
