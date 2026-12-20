// Manga3DS AUDIT20 diagnostic logging.
// Fixed buffers, batched writes and hashed URLs keep logging off the frame path
// and out of sensitive request strings. All functions are safe to call from
// the main thread or a reader worker.
#pragma once

#include <stdint.h>
#include <stddef.h>

namespace audit19 {
inline uint32_t nextTransfer(){
 static uint32_t serial=0;
 return __atomic_add_fetch(&serial,1u,__ATOMIC_RELAXED);
}
}
#ifdef __3DS__

#include <3ds.h>
#include <malloc.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>
#include "shared/path_constants.h"

namespace audit19 {

enum { kOpen = 0, kHttp = 1, kCovers = 2, kMemory = 3, kLogCount = 4 };

struct State {
  char buf[kLogCount][8192];
  size_t used[kLogCount];
  volatile int lock;
  volatile int ioLock;
  uint64_t nextOpen;
  uint64_t openId;
  uint64_t openStart;
  uint64_t drawRequestedAt;
  bool drawLogged;
  const char *origin;
};

inline State &state() {
  static State s = {};
  return s;
}

inline void lockBuf() {
  while (__sync_lock_test_and_set(&state().lock, 1)) svcSleepThread(100000LL);
}
inline void unlockBuf() { __sync_lock_release(&state().lock); }
inline void lockIo() {
  while (__sync_lock_test_and_set(&state().ioLock, 1)) {}
}
inline void unlockIo() { __sync_lock_release(&state().ioLock); }

inline const std::string &logPath(int which) {
  static const std::string paths[kLogCount] = {
      paths::GetSdmcBase() + "/audit23.log",
      paths::GetSdmcBase() + "/audit23_http.log",
      paths::GetSdmcBase() + "/audit23_covers.log",
      paths::GetSdmcBase() + "/audit23_memory.log"};
  return paths[(which >= 0 && which < kLogCount) ? which : kOpen];
}

inline void writeFlushedLocked(int which) {
  State &s = state();
  const size_t n = s.used[which];
  if (!n)
    return;
  lockIo();
  FILE *f = std::fopen(logPath(which).c_str(), "ab");
  if (f) {
    std::fwrite(s.buf[which], 1, n, f);
    std::fclose(f);
  }
  unlockIo();
  s.used[which] = 0;
}

inline int &logFlag23(){
#ifdef __arm__
 static int flag=0;
#else
 static int flag=1;
#endif
 return flag;
}
inline bool logging23(){return __atomic_load_n(&logFlag23(),__ATOMIC_RELAXED)!=0;}
inline void toggle23(){__atomic_store_n(&logFlag23(),logging23()?0:1,__ATOMIC_RELAXED);}
inline void line(int which, const char *fmt, ...) {
  if (!logging23() || which < 0 || which >= kLogCount || !fmt)
    return;
  char text[1024];
  va_list ap;
  va_start(ap, fmt);
  int len = std::vsnprintf(text, sizeof(text), fmt, ap);
  va_end(ap);
  if (len <= 0)
    return;
  size_t n = (size_t)len;
  if (n >= sizeof(text))
    n = sizeof(text) - 1;
  State &s = state();
  lockBuf();
  if (n + s.used[which] > sizeof(s.buf[which]))
    writeFlushedLocked(which);
  if (n <= sizeof(s.buf[which]) - s.used[which]) {
    std::memcpy(s.buf[which] + s.used[which], text, n);
    s.used[which] += n;
  }
  unlockBuf();
}

inline void flush(int which) {
  if (which < 0 || which >= kLogCount)
    return;
  lockBuf();
  writeFlushedLocked(which);
  unlockBuf();
}

inline void flushAll() {
  for (int i = 0; i < kLogCount; ++i)
    flush(i);
}

inline void flushCovers() { flush(kCovers); }

inline uint32_t urlId(const char *text) {
  uint32_t h = 2166136261u;
  if (!text)
    return 0;
  for (const unsigned char *p = reinterpret_cast<const unsigned char *>(text);
       *p; ++p)
    h = (h ^ *p) * 16777619u;
  return h;
}
inline uint32_t urlId(const std::string &text) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < text.size(); ++i)
    h = (h ^ (unsigned char)text[i]) * 16777619u;
  return h;
}

inline uint64_t currentId() {
  return __atomic_load_n(&state().openId, __ATOMIC_ACQUIRE);
}

inline void memory(const char *stage, int page, const char *detail = "",
                   uint64_t cacheBytes = 0, int cachePages = -1) {
  const struct mallinfo mi = mallinfo();
  unsigned long long used = (unsigned long long)(unsigned long)mi.uordblks;
  unsigned long long freeb = (unsigned long long)(unsigned long)mi.fordblks;
  unsigned long long linearFree = 0, regionFree = 0;
#ifdef __ARM_ARCH
  linearFree = (unsigned long long)linearSpaceFree();
  regionFree = (unsigned long long)osGetMemRegionFree(MEMREGION_ALL);
#endif
  line(kMemory,
       "memory open_id=%llu stage=%s page=%d heap_used=%llu heap_free=%llu "
       "linear_free=%llu region_free=%llu cache_bytes=%llu cache_pages=%d "
       "detail=%s\n",
       (unsigned long long)currentId(), stage ? stage : "none", page, used,
       freeb, linearFree, regionFree, (unsigned long long)cacheBytes,
       cachePages, detail ? detail : "");
}

inline void allocFailure(const char *where, size_t bytes, const char *reason) {
  const struct mallinfo mi = mallinfo();
  line(kMemory,
       "memory open_id=%llu stage=alloc_fail where=%s bytes=%llu reason=%s "
       "heap_used=%llu heap_free=%llu\n",
       (unsigned long long)currentId(), where ? where : "unknown",
       (unsigned long long)bytes, reason ? reason : "unknown",
       (unsigned long long)(unsigned long)mi.uordblks,
       (unsigned long long)(unsigned long)mi.fordblks);
}

inline void begin(const char *origin) {
  State &s = state();
  uint64_t id = (uint64_t)__sync_add_and_fetch(&s.nextOpen, 1);
  // Publish all per-open fields before the id that worker logs correlate on.
  s.origin = origin ? origin : "none";
  s.drawRequestedAt = 0;
  s.drawLogged = false;
  __atomic_store_n(&s.openStart, osGetTime(), __ATOMIC_RELEASE);
  __atomic_store_n(&s.openId, id, __ATOMIC_RELEASE);
  line(kOpen, "opening id=%llu origin=%s stage=begin page=-1 elapsed_ms=0\n",
       (unsigned long long)id, s.origin);
  memory("open_begin", -1);
}

inline void eventf(const char *stage, int page, const char *fmt, ...) {
  State &s = state();
  const uint64_t started = __atomic_load_n(&s.openStart, __ATOMIC_ACQUIRE);
  if (!started || !stage)
    return;
  char extra[512] = "";
  if (fmt) {
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(extra, sizeof(extra), fmt, ap);
    va_end(ap);
  }
  line(kOpen,
       "opening id=%llu origin=%s stage=%s page=%d elapsed_ms=%llu%s%s\n",
       (unsigned long long)__atomic_load_n(&s.openId, __ATOMIC_ACQUIRE),
       s.origin, stage, page,
       (unsigned long long)(osGetTime() - started), extra[0] ? " " : "",
       extra);
}

inline void event(const char *stage, int page = -1) {
  eventf(stage, page, NULL);
}

inline void drawRequest(int page) {
  State &s = state();
  s.drawRequestedAt = osGetTime();
  if (__atomic_load_n(&s.openStart, __ATOMIC_ACQUIRE))event("draw_request",page);
  else line(kOpen,"turn open_id=%llu stage=request page=%d ms=%llu\n",
            (unsigned long long)currentId(),page,(unsigned long long)s.drawRequestedAt);
}

inline void finish(int page) {
  State &s = state();
  const uint64_t started = __atomic_load_n(&s.openStart, __ATOMIC_ACQUIRE);
  if (!started || s.drawLogged) {
    if(s.drawRequestedAt)line(kOpen,"turn open_id=%llu stage=ready page=%d wait_ms=%llu\n",
      (unsigned long long)currentId(),page,(unsigned long long)(osGetTime()-s.drawRequestedAt));
    s.drawRequestedAt=0;
    return;
  }
  uint64_t now = osGetTime();
  uint64_t elapsed = now - started;
  uint64_t wait = s.drawRequestedAt ? now - s.drawRequestedAt : 0;
  line(kOpen,
       "opening id=%llu origin=%s stage=draw page=%d elapsed_ms=%llu "
       "first_page_ms=%llu draw_wait_ms=%llu\n",
       (unsigned long long)__atomic_load_n(&s.openId, __ATOMIC_ACQUIRE),
       s.origin, page, (unsigned long long)elapsed,
       (unsigned long long)elapsed, (unsigned long long)wait);
  s.drawLogged = true;
  s.drawRequestedAt = 0;
  __atomic_store_n(&s.openStart, 0, __ATOMIC_RELEASE);
  memory("first_page", page);
  flushAll();
}

inline void cancel(const char *reason = "cancelled") {
  State &s = state();
  const uint64_t started = __atomic_load_n(&s.openStart, __ATOMIC_ACQUIRE);
  if (started) {
    line(kOpen,
         "opening id=%llu origin=%s stage=cancel page=-1 elapsed_ms=%llu "
         "reason=%s\n",
         (unsigned long long)__atomic_load_n(&s.openId, __ATOMIC_ACQUIRE),
         s.origin, (unsigned long long)(osGetTime() - started),
         reason ? reason : "cancelled");
  }
  __atomic_store_n(&s.openStart, 0, __ATOMIC_RELEASE);
  s.drawRequestedAt = 0;
  flushAll();
}

inline void prediction(const char *stage, int page, uint32_t urlHash,
                       const char *reason = "", int status = -1,
                       int curl = -1, uint64_t ms = 0, uint32_t transferId = 0,
                       const char *extra = "") {
  line(kOpen,
       "prediction open_id=%llu stage=%s page=%d url_id=%08x reason=%s "
       "status=%d curl=%d elapsed_ms=%llu transfer_id=%u%s%s\n",
       (unsigned long long)currentId(), stage ? stage : "none", page, urlHash,
       reason ? reason : "", status, curl, (unsigned long long)ms, transferId,
       extra && *extra ? " " : "", extra ? extra : "");
}

inline void chapter(const char *kind, int dir, int fromPos, int toPos,
                    int page, uint32_t chapterHash, uint64_t ms = 0,
                    const char *extra = "") {
  line(kOpen,
       "chapter open_id=%llu stage=%s dir=%d from_pos=%d to_pos=%d page=%d "
       "chapter_id=%08x elapsed_ms=%llu%s%s\n",
       (unsigned long long)currentId(), kind ? kind : "change", dir, fromPos,
       toPos, page, chapterHash, (unsigned long long)ms,
       extra && *extra ? " " : "", extra ? extra : "");
}

inline void httpf(const char *fmt, ...) {
  if (!fmt)
    return;
  char text[768];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(text, sizeof(text), fmt, ap);
  va_end(ap);
  line(kHttp, "%s", text);
}

inline void coverf(const char *fmt, ...) {
  if (!fmt)
    return;
  char text[768];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(text, sizeof(text), fmt, ap);
  va_end(ap);
  line(kCovers, "%s", text);
}

} // namespace audit19

#else

// Non-3DS host builds that compile individual modules without the console
// stubs use the same call sites as harmless no-ops.
#include <string>
namespace audit19 {
inline uint32_t urlId(const char *) { return 0; }
inline uint32_t urlId(const std::string &) { return 0; }
inline uint64_t currentId() { return 0; }
inline bool logging23(){return false;}
inline void toggle23(){}
inline void flushAll() {}
inline void flushCovers() {}
inline void memory(const char *, int, const char * = "", uint64_t = 0,
                   int = -1) {}
inline void allocFailure(const char *, size_t, const char *) {}
inline void begin(const char *) {}
inline void eventf(const char *, int, const char *, ...) {}
inline void event(const char *, int = -1) {}
inline void drawRequest(int) {}
inline void finish(int) {}
inline void cancel(const char * = "cancelled") {}
inline void prediction(const char *, int, uint32_t, const char * = "",
                       int = -1, int = -1, uint64_t = 0, uint32_t = 0,
                       const char * = "") {}
inline void chapter(const char *, int, int, int, int, uint32_t, uint64_t = 0,
                    const char * = "") {}
inline void httpf(const char *, ...) {}
inline void coverf(const char *, ...) {}
} // namespace audit19

#endif
