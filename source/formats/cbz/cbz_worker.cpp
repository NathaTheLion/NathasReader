#include "manga_audit19.h"
#include "shared/fixed_layout_perf.h"
#include "formats/cbz/cbz_worker.h"

#include "book/book.h"
#include "formats/cbz/cbz_state.h"
#include "formats/cbz/cbz_archive.h"
#include "formats/cbz/cbz_decode.h"
#include "formats/cbz/cbz_preload_policy.h"
#include "formats/common/format_limits.h"
#include "formats/common/fixed_layout_preview_constants.h"
#include "formats/common/fixed_layout_screen_constants.h"
#include "formats/common/pdf_view_utils.h"
#include "shared/debug_runtime_mode.h"
#include "shared/heap_budget.h"

#include <algorithm>
#include <utility>
#include <cstdio>
#include "shared/path_constants.h"
#include "manga_online.h"

namespace {

// AUDIT19: fixed-buffer telemetry is batched inside manga_audit19.h and
// flushed by finish()/flushAll() or when a buffer fills.
void flushTrace(){audit19::flushAll();}
void auditLog(const char *event,int page,int ok){
 audit19::eventf(event,page,"ok=%d",ok);
}
static const size_t kCbzWorkerStackBytes = 256u * 1024u;

bool BuildCbzSlotFromPage(const std::string &archive_path,
                          const std::vector<CbzPageEntry> &entries,
                          int page_index, int zoom_index, int max_zoom_index,
                          int top_width, int top_height,
                          int bottom_width, int bottom_height,
                          Book::CbzState::AdjacentSlot *out, const std::atomic<bool> *cancelFlag, manga_online::Connection *connection,Book::CbzState::CbzWorker &job) {
  u64 stamp=osGetTime();
  if (!out || page_index < 0 || page_index >= (int)entries.size())
    return false;

  fixed_perf::Timer perf_read(&entries, page_index, zoom_index, "cbz.prefetch_read_zip");
  std::vector<unsigned char> bytes;
  const size_t read_limit=job.lightweight_prefetch ? cbz_preload_policy::kOldSpeculativeRead : format_limits::kMaxCbzPageEntryBytes;
  if (!(manga_online::IsVirtual(archive_path) ? manga_online::Read(entries[(size_t)page_index], &bytes, read_limit, cancelFlag, connection) : ReadCbzArchiveEntryBytes(archive_path, entries[(size_t)page_index], &bytes, read_limit))) {
    perf_read.End(0);
    return false;
  }
  job.received17.store(true);
  job.read17=osGetTime()-stamp;stamp=osGetTime();
  audit19::eventf("worker_read",page_index,"bytes=%lu read_ms=%llu",(unsigned long)bytes.size(),(unsigned long long)job.read17);
  perf_read.End(1, bytes.size());
  fixed_perf::Timer perf_decode(&entries, page_index, zoom_index, "cbz.prefetch_decode");

  CbzDecodedPage decoded;
  const int detail_index=std::min(pdf_view_utils::MangaDetailZoomIndex(zoom_index,job.job_wide),max_zoom_index);
  int decode_zoom_index = detail_index;
  bool decoded_ok = false;
  for (int try_zoom = decode_zoom_index; try_zoom >= 0; --try_zoom) {
    if (DecodeCbzPageImage(bytes, try_zoom, top_width, top_height, &decoded)) {
      decode_zoom_index = try_zoom;
      decoded_ok = true;
      break;
    }
  }
  job.decode17=osGetTime()-stamp;stamp=osGetTime();
  perf_decode.End(decoded_ok ? 1 : 0, bytes.size(), decoded.source_bitmap.width, decoded.source_bitmap.height);
  audit19::eventf(decoded_ok?"worker_decode":"worker_decode_failure",page_index,"decode_ms=%llu w=%d h=%d bytes=%lu",(unsigned long long)job.decode17,decoded.source_bitmap.width,decoded.source_bitmap.height,(unsigned long)bytes.size());
  if (!decoded_ok){
    audit19::memory("decode_failure",page_index,"bytes",bytes.size(),-1);
    return false;
  }

  const pdf_view_utils::PreviewLayout preview_layout =
      pdf_view_utils::ComputePreviewLayout(
          (float)decoded.original_width, (float)decoded.original_height,
          bottom_width -
              2 * fixed_layout_preview::kPadding,
          bottom_height -
              2 * fixed_layout_preview::kPadding);
  fixed_perf::Timer perf_scale(&entries, page_index, zoom_index, "cbz.prefetch_scale");
  CbzBitmap preview_bitmap;
  if (!ScaleCbzBitmap(decoded.source_bitmap, std::max(1, preview_layout.width),
                      std::max(1, preview_layout.height), true,
                      &preview_bitmap)) {
    perf_scale.End(0);
    audit19::eventf("worker_scale_failure",page_index,"bytes=%lu",(unsigned long)bytes.size());
    audit19::memory("scale_failure",page_index,"preview",bytes.size(),-1);
    return false;
  }

  const float fit_scale =
      std::min((float)top_width /
                   std::max(1, decoded.original_width),
               (float)top_height /
                   std::max(1, decoded.original_height));
  const float zoom = pdf_view_utils::MangaZoomForIndex(detail_index);
  const int interactive_width = std::max(
      1, std::min(decoded.source_bitmap.width,
                  (int)(decoded.original_width * fit_scale * zoom + 0.5f)));
  const int interactive_height = std::max(
      1, std::min(decoded.source_bitmap.height,
                  (int)(decoded.original_height * fit_scale * zoom + 0.5f)));
  CbzBitmap interactive_bitmap;
  // Preserve thin glyph strokes when MuPDF supplies a larger JPEG level.
  if (!ScaleCbzBitmap(decoded.source_bitmap, interactive_width,
                      interactive_height, true, &interactive_bitmap)) {
    perf_scale.End(0);
    audit19::eventf("worker_scale_failure",page_index,"interactive bytes=%lu",(unsigned long)bytes.size());
    audit19::memory("scale_failure",page_index,"interactive",bytes.size(),-1);
    return false;
  }

  job.scale17=osGetTime()-stamp;
  perf_scale.End(1, interactive_bitmap.pixels.size()*sizeof(u16), interactive_width, interactive_height);
  audit19::eventf("worker_scale",page_index,"scale_ms=%llu preview=%dx%d interactive=%dx%d bytes=%lu",(unsigned long long)job.scale17,preview_bitmap.width,preview_bitmap.height,interactive_width,interactive_height,(unsigned long)bytes.size());
  audit19::memory("page_decoded",page_index,"ok",bytes.size(),-1);
  out->page = page_index;
  out->zoom_index = zoom_index;
  out->page_width = (float)decoded.original_width;
  out->page_height = (float)decoded.original_height;
  out->preview.page = page_index;
  out->preview.zoom_index = -1;
  out->preview.bitmap_width = preview_bitmap.width;
  out->preview.bitmap_height = preview_bitmap.height;
  out->preview.pixels.swap(preview_bitmap.pixels);
  out->interactive.page = page_index;
  out->interactive.zoom_index = zoom_index;
  out->interactive.bitmap_width = interactive_bitmap.width;
  out->interactive.bitmap_height = interactive_bitmap.height;
  out->interactive.pixels.swap(interactive_bitmap.pixels);
  return true;
}

void CbzWorkerThreadFunc(void *arg) {
  manga_online::Connection connection;
  Book::CbzState *cbz_state = static_cast<Book::CbzState *>(arg);
  Book::CbzState::CbzWorker *w = cbz_state->worker;

  while (true) {
    LightEvent_Wait(&w->submit_event);
    LightEvent_Clear(&w->submit_event);

    if (__atomic_load_n(&w->shutdown_requested, __ATOMIC_ACQUIRE))
      break;
    if (!__atomic_load_n(&w->job_pending, __ATOMIC_ACQUIRE))
      continue;

    ResetCbzAdjacentSlot(&w->result_slot);
    if(w->compressed_only){
      std::vector<unsigned char> bytes;
      w->job_result=manga_online::Read((*w->job_entries)[w->job_page_index], &bytes, format_limits::kMaxCbzPageEntryBytes, &w->cancel);
    } else w->job_result = BuildCbzSlotFromPage(
        w->job_archive_path, *w->job_entries, w->job_page_index,
        w->job_zoom_index, w->job_max_zoom,
        w->job_tw, w->job_th, w->job_bw, w->job_bh,
        &w->result_slot, &w->cancel, &connection,*w);

    LightEvent_Signal(&w->done_event);
    __atomic_store_n(&w->job_pending, false, __ATOMIC_RELEASE);
  }
}

using Slot = Book::CbzState::AdjacentSlot;
size_t slotBytes(const Slot &s) {
  return (s.preview.pixels.capacity()+s.interactive.pixels.capacity())*sizeof(u16);
}
// Keep nearby forward pages first. A large far-away bitmap must never evict
// the very next turn. The adjacent slots have their own fixed positions.
void keepFuture(Book::CbzState *state, Slot &incoming, int current) {
  const size_t cap=4u*1024u*1024u;
  auto &cache=state->future;
  if(incoming.page<=current || incoming.page>current+7 ||
     incoming.zoom_index!=state->viewport.zoom_index || slotBytes(incoming)>cap)return;
  cache.remove_if([&](const Slot &s){return s.page==incoming.page;});
  auto it=cache.begin();
  while(it!=cache.end() && it->page<incoming.page)++it;
  cache.insert(it,std::move(incoming));
  size_t total=0;
  for(const auto &s:cache)total+=slotBytes(s);
  while(total>cap){
    total-=slotBytes(cache.back());
    cache.pop_back();
  }
}

int FindCbzPreloadTarget(const Book::CbzState *cbz_state, int current_page) {
  if (!cbz_state || cbz_state->page_count == 0)
    return -1;

  const auto cached = [&](int p) {
    if(cbz_state->hasRecent14(p))return true;
    for (const auto &s : cbz_state->future)
      if (s.page == p && s.zoom_index == cbz_state->viewport.zoom_index &&
          CbzBitmapCacheValid(s.interactive,p,s.zoom_index)) return true;
    return false;
  };
  const int next = current_page + 1;
  if (!cached(next) && next < (int)cbz_state->page_count && cbz_state->failed_page != next &&
      !(cbz_state->next_slot.page == next &&
        CbzPreviewCacheValid(cbz_state->next_slot.preview, next) &&
        CbzBitmapCacheValid(cbz_state->next_slot.interactive, next,
                            cbz_state->viewport.zoom_index))) {
    return next;
  }

  // Prefer upcoming pages to re-decoding a page just left.
  if (!cbz_state->is_new_3ds || manga_online::IsVirtual(cbz_state->archive_path)) return -1;
  const int prev = current_page - 1;
  if (!cached(prev) && prev >= 0 && cbz_state->failed_page != prev &&
      !(cbz_state->prev_slot.page == prev &&
        CbzPreviewCacheValid(cbz_state->prev_slot.preview, prev) &&
        CbzBitmapCacheValid(cbz_state->prev_slot.interactive, prev,
                            cbz_state->viewport.zoom_index))) {
    return prev;
  }

  return -1;
}

} // namespace

namespace {
using Ahead13=Book::CbzState::CbzWorker::Ahead13;
void aheadRun13(void* ptr){
 auto &a=*static_cast<Ahead13*>(ptr);
 manga_online::Connection connection;
 for(;;){
  LightEvent_Wait(&a.wake);LightEvent_Clear(&a.wake);
  if(a.stop.load())return;
  if(!a.busy.load())continue;
  {
   std::vector<unsigned char> data;
   a.ok=manga_online::Read(a.entry,&data,3u*1024u*1024u,&a.cancel,&connection);
  }
  a.busy.store(false);
 }
}
void stopAhead13(Ahead13 &a){
 if(!a.thread)return;
 a.stop.store(true);a.cancel.store(true);LightEvent_Signal(&a.wake);
}
void pumpAhead13(Book::CbzState *s,int current){
 auto &w=*s->worker;
 auto &a=w.ahead;
 if(!a.thread||a.stop.load())return;
 if(a.busy.load()){
  if(a.page<current-1||a.page>current+7)a.cancel.store(true);
  return;
 }
 if(a.page>=0){auditLog("ahead_done",a.page,a.ok);a.page=-1;}
 // Preserve bandwidth for the opening page. Get one page beyond the
 // primary decoder, bounded by the current reading speed.
 if(!w.job_submitted||w.cancel.load())return;
 bool opening=s->opening15&&s->start15==current&&w.job_page_index==current;
 if(opening&&!w.received17.load())return;
 if(!opening&&(s->requested==current||w.job_page_index<=current))return;
 int page=w.job_page_index+1;
 const int end=std::min(current+(opening?2:s->window14),(int)s->entries.size()-1);
 for(;page<=end;++page){
  if(a.anchor==current&&a.last>=page){
    if(!a.ok)return;
    continue;
  }
  if(s->next_slot.page==page||s->hasRecent14(page))continue;
  bool ready=false;
  for(const auto &slot:s->future)if(slot.page==page){ready=true;break;}
  if(!ready&&!manga_online::CachedPage(s->entries[page]))break;
 }
 if(page>end)return;
 a.entry=s->entries[page];a.last=a.page=page;a.anchor=current;
 a.cancel.store(false);a.busy.store(true);LightEvent_Signal(&a.wake);
 auditLog("ahead_start",page,1);
}
}
void TraceOpening15(int page,int ready){
 auditLog(ready==3?"open_three":ready==2?"open_two":"open_one",page,1);
}
void TraceCbzDraw13(int page,bool ready){
 if(ready)auditLog("draw_ready",page,1);
 if(ready)audit19::finish(page);
 else audit19::drawRequest(page);
}

// Target dimensions are copied into the submitted job. Never change those
// fields until the worker has published completion.
bool RetainOnlineWorker20(Book::CbzState *s){
 if(!s||!s->worker||!manga_online::IsVirtual(s->archive_path))return false;
 auto *w=s->worker;
 if(!w->thread_handle||__atomic_load_n(&w->shutdown_requested,__ATOMIC_ACQUIRE))return false;
 w->failed_anchor=w->failed_target=-1;
 audit19::eventf("worker_retained",w->job_page_index,"pending=%d",w->job_submitted?1:0);
 return true;
}
void InitCbzWorker(Book::CbzState *cbz_state) {
  if (!cbz_state || cbz_state->worker || cbz_state->djvu)
    return;
  if (debug_runtime::BackgroundWorkersDisabled() &&
      cbz_state->is_new_3ds && !manga_online::IsVirtual(cbz_state->archive_path)) {
    cbz_state->worker_init_attempted = true;
    return;
  }
  // Old 3DS uses one low-priority worker, on the application core. Leave
  // scarce heap to the foreground decoder if even startup is tight.
  if (!cbz_state->is_new_3ds && heap_budget::FreeBytes() < cbz_preload_policy::kOldStartFree)
    return;
  cbz_state->worker_init_attempted = true;

  Book::CbzState::CbzWorker *w = new Book::CbzState::CbzWorker();
  LightEvent_Init(&w->submit_event, RESET_STICKY);
  LightEvent_Init(&w->done_event, RESET_STICKY);

  s32 prio = 0x30;
  svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
  cbz_state->worker = w;
  // MuPDF/stb decode and scaler paths are stack-hungry in debug builds.
  // Give the preload worker real headroom so a failed decode does not scribble
  // process state and surface later as an unrelated HID crash.
  // Core 1 may be unavailable to a homebrew process. Try the application
  // core explicitly, then default affinity, without reducing stack first.
  const int new_cores[] = {-2, -1, 0, 1};
  const int old_cores[] = {0, -1};
  const int *cores=cbz_state->is_new_3ds?new_cores:old_cores;
  const size_t core_count=cbz_state->is_new_3ds?4:2;
  const size_t stacks[] = {kCbzWorkerStackBytes, 128u * 1024u};
  const s32 priority = std::min<s32>(0x3f, std::max<s32>(0x18, prio + (cbz_state->is_new_3ds ? 1 : 3)));
  for (size_t stack : stacks) {
    for (size_t i=0;i<core_count;++i) {
      const int core=cores[i];
      w->thread_handle = threadCreate(CbzWorkerThreadFunc, cbz_state,
                                      stack, priority, core, false);
      audit19::eventf("thread_attempt",-1,"core=%d stack=%lu prio=%ld ok=%d",core,(unsigned long)stack,(long)priority,w->thread_handle!=NULL);
      if(w->thread_handle) break;
    }
    if(w->thread_handle) break;
  }
  if(w->thread_handle && cbz_state->is_new_3ds && manga_online::IsVirtual(cbz_state->archive_path)){
    LightEvent_Init(&w->ahead.wake,RESET_STICKY);
    w->ahead.thread=threadCreate(aheadRun13,&w->ahead,192u*1024u,std::min<s32>(priority+1,0x3f),-2,false);
    auditLog("ahead_init",-1,w->ahead.thread!=nullptr);
  }
  auditLog("worker_init",-1,w->thread_handle!=NULL);
  if (!w->thread_handle) {
    delete w;
    cbz_state->worker = NULL;
    return;
  }
}

void SignalCbzWorkerShutdown(Book::CbzState *cbz_state) {
  if (!cbz_state || !cbz_state->worker)
    return;
  __atomic_store_n(&cbz_state->worker->shutdown_requested, true, __ATOMIC_RELEASE);
  stopAhead13(cbz_state->worker->ahead);
  cbz_state->worker->cancel.store(true);
  LightEvent_Signal(&cbz_state->worker->submit_event);
}

void ShutdownCbzWorker(Book::CbzState *cbz_state) {
  if (!cbz_state || !cbz_state->worker)
    return;
  Book::CbzState::CbzWorker *w = cbz_state->worker;
  __atomic_store_n(&w->shutdown_requested, true, __ATOMIC_RELEASE);
  w->cancel.store(true);
  LightEvent_Signal(&w->submit_event);
  stopAhead13(w->ahead);
  if(w->ahead.thread){
    while(threadJoin(w->ahead.thread,UINT64_MAX)!=0)svcSleepThread(1000000);
    threadFree(w->ahead.thread);
  }
  if (w->thread_handle) {
    // Loop until joined — same as the reflow and MuPDF workers. A single
    // timeout could expire while the CBZ decode is still running and then
    // free memory the thread is still using (use-after-free).
    while (true) {
      Result join_rc = threadJoin(w->thread_handle, 500 * 1000000ULL);
      if (join_rc==0) {
        threadFree(w->thread_handle);
        w->thread_handle = NULL;
        break;
      }
      LightEvent_Signal(&w->submit_event);
    }
  }
  audit19::eventf("release_worker",-1,"ok=1");
  delete w;
  flushTrace();
  cbz_state->worker = NULL;
}

CbzPreloadPumpResult PumpCbzPreloadWorker(Book::CbzState *cbz_state,
                                          int current_page) {
  if (!cbz_state || current_page < 0 || current_page >= (int)cbz_state->page_count)
    return CbzPreloadPumpResult::Idle;

  Book::CbzState::CbzWorker *w = cbz_state->worker;
  const bool online=manga_online::IsVirtual(cbz_state->archive_path);
  const bool old=!cbz_state->is_new_3ds;
  const bool async=online||(old&&w);
  CbzPreloadPumpResult result = CbzPreloadPumpResult::Idle;

  if (w && w->job_submitted &&
      !__atomic_load_n(&w->job_pending, __ATOMIC_ACQUIRE)) {
    LightEvent_Wait(&w->done_event);
    LightEvent_Clear(&w->done_event);
    w->job_submitted = false;
    if(w->job_result&&manga_online::IsVirtual(cbz_state->archive_path)){
      audit19::eventf("cost",w->job_page_index,"zoom=%d read_ms=%llu decode_ms=%llu scale_ms=%llu",w->job_zoom_index,(unsigned long long)w->read17,(unsigned long long)w->decode17,(unsigned long long)w->scale17);
    }
    if(manga_online::IsVirtual(cbz_state->archive_path))auditLog("complete",w->job_page_index,w->job_result);

    const bool resized=!w->compressed_only&&
      (w->job_tw!=cbz_state->target_top_width||w->job_th!=cbz_state->target_top_height||
       w->job_bw!=cbz_state->target_bottom_width||w->job_bh!=cbz_state->target_bottom_height||
       w->job_wide!=cbz_state->wide_top_screen);
    if(resized)audit19::event("resize_redecode",w->job_page_index);
    if (resized || (!w->job_result && w->cancel.load()) || w->job_zoom_index != cbz_state->viewport.zoom_index) {
      cbz_state->attempted.erase(w->job_page_index);
      cbz_state->attempted.erase(-1);
      ResetCbzAdjacentSlot(&w->result_slot);
    } else if (w->job_result && !w->compressed_only) {
      if(manga_online::IsVirtual(cbz_state->archive_path) && w->result_slot.page!=current_page)
        auditLog("prefetched",w->result_slot.page,1);
      Book::CbzState::AdjacentSlot *dst = NULL;
      if (w->result_slot.page == current_page) {
        dst = &cbz_state->next_slot;
        cbz_state->requested = -1;
      } else if (w->result_slot.page == current_page + 1)
        dst = &cbz_state->next_slot;
      else if (!old && w->result_slot.page == current_page - 1)
        dst = &cbz_state->prev_slot;

      if (dst) {
        if (!old && online && dst->page >= 0 && dst->page != w->result_slot.page) {
          keepFuture(cbz_state,*dst,current_page);
        }
        ResetCbzAdjacentSlot(dst);
        *dst = std::move(w->result_slot);
        w->result_slot = Book::CbzState::AdjacentSlot();
        result = CbzPreloadPumpResult::Integrated;
        if(manga_online::IsVirtual(cbz_state->archive_path))auditLog("integrate",dst->page,1);
      } else {
        if (!old && online) {
          keepFuture(cbz_state,w->result_slot,current_page);
        }
        ResetCbzAdjacentSlot(&w->result_slot);
      }
    } else {
      w->failed_anchor=current_page;w->failed_target=w->job_page_index;
      if(cbz_state->requested==w->job_page_index && current_page==w->job_page_index && !w->lightweight_prefetch){
        cbz_state->failed_page=current_page;cbz_state->requested=-1;
        cbz_state->last_error="Network or decode failed";result=CbzPreloadPumpResult::Integrated;
      }
      ResetCbzAdjacentSlot(&w->result_slot);
    }
  }
  if(old && cbz_state->failed_page==current_page)return result;

  if(async && cbz_state->anchor!=current_page){
    u64 now=osGetTime();
    int delta=current_page-cbz_state->anchor;
    if(cbz_state->anchor<0||delta>1)cbz_state->window14=3;
    else if(delta<0)cbz_state->window14=2;
    else cbz_state->window14=(now-cbz_state->turn14<2200)?5:3;
    cbz_state->turn14=now;
    cbz_state->anchor=current_page;
    cbz_state->attempted.clear();
    if(old){
      cbz_state->window14=1;
      if(cbz_state->next_slot.page!=current_page && cbz_state->next_slot.page!=current_page+1)
        ResetCbzAdjacentSlot(&cbz_state->next_slot);
      ResetCbzAdjacentSlot(&cbz_state->prev_slot);
      ResetCbzAdjacentSlot(&cbz_state->second_prev);
    }
    cbz_state->future.remove_if([&](const Slot &s){
      return s.page<current_page || s.page>current_page+7 ||
             s.zoom_index!=cbz_state->viewport.zoom_index;
    });
  }
  if(online && w)pumpAhead13(cbz_state,current_page);
  if(async && w && w->job_submitted && cbz_state->requested==current_page && w->job_page_index!=current_page && !CbzBitmapCacheValid(cbz_state->current_interactive,current_page,cbz_state->viewport.zoom_index)){
    // A zoom change can be satisfied from compressed RAM. Keep the next
    // transfer alive in that case instead of restarting it from byte zero.
    bool nearby=online && w->job_page_index==current_page+1 && current_page<(int)cbz_state->entries.size() &&
        manga_online::CachedPage(cbz_state->entries[current_page]);
    u64 now=osGetTime();
    if(nearby&&!w->grace_until)w->grace_until=now+120;
    bool incoming=w->ahead.busy.load() && w->ahead.page==current_page && !w->ahead.cancel.load();
    if(!incoming&&(!nearby||now>=w->grace_until)&&!w->cancel.exchange(true))auditLog("cancel_jump",w->job_page_index,0);
  }
  if(async && w && w->job_submitted)return result;
  // Once the window is full there is nothing to scan until navigation,
  // a zoom change or an explicit miss wakes the scheduler.
  if(async && w && !w->job_submitted && cbz_state->requested<0 &&
     cbz_state->anchor==current_page && !cbz_state->preload_pending &&
     cbz_state->attempted.count(-1))return result;
  int target_page = async && cbz_state->requested==current_page ? current_page : FindCbzPreloadTarget(cbz_state, current_page);
  bool compressed_only=false;
  if(w && w->failed_anchor==current_page && w->failed_target==target_page && target_page!=current_page)target_page=-1;
  if(async && target_page!=current_page && cbz_state->attempted.count(target_page)) target_page=-1;
  if(old && target_page>=0 && target_page!=current_page && !cbz_preload_policy::CanPreload(false,current_page,target_page,
      cbz_state->viewport.interaction_active,heap_budget::FreeBytes(),cbz_state->viewport.zoom_index,cbz_state->wide_top_screen)){
    // Retry later if the user stops panning or zooms out. Never decode a
    // speculative large raster on the low-memory model.
    cbz_state->preload_pending=false;
    return result;
  }
  if(!old && online && target_page<0){
    // Avoid speculative decoding once another similar page would not fit.
    size_t reserved=0;
    for(const auto &s:cbz_state->future)reserved+=slotBytes(s);
    const size_t estimate=cbz_state->future.empty()?0:slotBytes(cbz_state->future.back());
    for(int p=current_page+1;p<=current_page+7 && p<(int)cbz_state->page_count;++p){
      if(cbz_state->hasRecent14(p) || cbz_state->attempted.count(p) || cbz_state->next_slot.page==p) continue;
      bool found=false;for(const auto &s:cbz_state->future) if(s.page==p && s.zoom_index==cbz_state->viewport.zoom_index) found=true;
      if(!found){
        if(reserved+estimate<=4u*1024u*1024u || cbz_state->future.empty() ||
           p<cbz_state->future.back().page)target_page=p;
        break;
      }
    }
  }
  cbz_state->preload_pending = (target_page >= 0);
  if (target_page < 0) {
    if(async && w && !w->job_submitted)cbz_state->attempted.insert(-1);
    return result;
  }

  if (!w)
    return result;
  if (w->job_submitted || __atomic_load_n(&w->job_pending, __ATOMIC_ACQUIRE))
    return result;

  if(online && w->ahead.busy.load() && w->ahead.page==target_page){
    // The compressed worker already owns this transfer. Poll on next frame.
    cbz_state->preload_pending=true;
    return result;
  }
  w->received17.store(false);w->read17=w->decode17=w->scale17=0;
  w->grace_until=0;
  w->cancel.store(false);
  if(async) cbz_state->attempted.insert(target_page);
  w->compressed_only=compressed_only;
  w->lightweight_prefetch=old&&target_page!=current_page;
  w->job_page_index = target_page;
  w->job_zoom_index = cbz_state->viewport.zoom_index;
  w->job_max_zoom=cbz_state->viewport.max_zoom_index;
  w->job_wide=cbz_state->wide_top_screen;
  w->job_tw=cbz_state->target_top_width;w->job_th=cbz_state->target_top_height;
  w->job_bw=cbz_state->target_bottom_width;w->job_bh=cbz_state->target_bottom_height;
  w->job_archive_path = cbz_state->archive_path;
  w->job_entries = &cbz_state->entries;
  w->job_result = false;
  ResetCbzAdjacentSlot(&w->result_slot);
  LightEvent_Clear(&w->done_event);
  __atomic_store_n(&w->job_pending, true, __ATOMIC_RELEASE);
  w->job_submitted = true;
  LightEvent_Signal(&w->submit_event);
  if(online){
    auditLog("submit",target_page,1);
    if(cbz_state->opening15 && target_page==current_page)pumpAhead13(cbz_state,current_page);
  }
  return result == CbzPreloadPumpResult::Integrated ? result : CbzPreloadPumpResult::Submitted;
}
