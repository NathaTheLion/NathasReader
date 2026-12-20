// Manga3DS AUDIT23 host real-behavior suite.
// Exercises the real Session/Prediction17/Adjacent15/Network/manga_online
// code against a local HTTPS fixture server. Host 3ds.h stubs provide input,
// clocks and threads; this is not an ARM/console runtime measurement.
#include "../../source/manga.cpp"
#include "formats/cbz/cbz_state.h"
#include "formats/common/format_limits.h"
#include "formats/common/image_buffer.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

CbzArchiveReader::CbzArchiveReader() : archive_(nullptr) {}
CbzArchiveReader::~CbzArchiveReader() {}
namespace battery_utils {
bool ReadBatteryState(u8 *, bool *, bool *) { return false; }
}
fixed_layout_gpu::TextureCache::~TextureCache() {}
// Local download/decode paths are covered by the existing CBZ suites; this
// harness only needs link-compatible stubs for sections referenced by
// Session::run's download branch and local cover recovery.
extern "C" zipFile zipOpen(const char *, int) { return nullptr; }
extern "C" int zipOpenNewFileInZip(zipFile, const char *, const zip_fileinfo *,
                                   const void *, uInt, const void *, uInt,
                                   const char *, int, int) { return -1; }
extern "C" int zipWriteInFileInZip(zipFile, const void *, unsigned) { return -1; }
extern "C" int zipCloseFileInZip(zipFile) { return -1; }
extern "C" int zipClose(zipFile, const char *) { return -1; }
bool IndexCbzArchiveEntries(const std::string &, std::vector<CbzPageEntry> *) {
  return false;
}
bool ReadCbzArchiveEntryBytes(const std::string &, const CbzPageEntry &,
                              std::vector<unsigned char> *, size_t) {
  return false;
}
bool DecodeCbzPageImage(const std::vector<unsigned char> &, int, int, int,
                        CbzDecodedPage *) { return false; }
bool ScaleCbzBitmap(const CbzBitmap &, int, int, bool, CbzBitmap *) {
  return false;
}

using namespace m3;

namespace {

std::string gBase, gJpegPath, gStatsPath;

std::string envOrDie(const char *name) {
  const char *v = std::getenv(name);
  if (!v || !*v) {
    std::fprintf(stderr, "missing env %s\n", name);
    std::exit(2);
  }
  return v;
}

std::string readFile(const std::string &path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
}

std::string logText(const char *name) {
  audit19::flushAll();
  return readFile(std::string("sdmc:/3ds/manga3ds/") + name);
}

int countLines(const std::string &text, const std::string &needle) {
  int count = 0;
  size_t pos = 0;
  while ((pos = text.find(needle, pos)) != std::string::npos) {
    ++count;
    pos += needle.size();
  }
  return count;
}

int statCount(const std::string &path) {
  std::ifstream in(gStatsPath);
  std::string line;
  int count = 0;
  while (std::getline(in, line))
    if (line == path) ++count;
  return count;
}

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "AUDIT23 CHECK FAILED: %s\n", what);
    std::exit(1);
  }
}

template <class F> bool waitUntil(F f, int timeoutMs = 5000) {
  using namespace std::chrono;
  const auto deadline = steady_clock::now() + milliseconds(timeoutMs);
  while (!f()) {
    if (steady_clock::now() >= deadline) return false;
    std::this_thread::sleep_for(milliseconds(2));
  }
  return true;
}

void resetRuntime() {
  m3::stop = false;
  m3::cancel = false;
  m3::session = Session();
  m3::passage15() = Passage15();
  m3::shown12() = Progress12();
  m3::requested12() = Progress12();
  m3::autoTarget15.clear();
  m3::legacyParent15.clear();
  m3::adjacent15.clear();
  m3::prediction17.reset();
  hostResetInput();
  hostExtraMs.store(0);
}

std::string seriesUrl(const char *slug) {
  return gBase + "/manga/1/" + slug;
}
std::string chapterUrl(const char *name) {
  return gBase + "/chapter/" + name;
}
std::string imageUrl(const char *name, int page1) {
  return gBase + "/img/" + name + "/p" + std::to_string(page1) + ".jpg";
}
std::string folderUrl(const std::string &s) { return s; }

std::string saveProgress(const std::string &parent,
                         const std::string &chapter, int page, int count) {
  const std::string online = "Online - " + filename(parent, chapter);
  check(save("page" + idof(online),
             {online, std::to_string(page), std::to_string(count)}),
        "save progress");
  return online;
}

void configureDirect(const std::string &parent, const List &chapters, int pos,
                     bool single = true) {
  session.parent = parent;
  session.chapters = chapters;
  session.pos = pos;
  session.single = single;
  session.direct = true;
}

std::string openSessionDirect(const char *origin) {
  audit19::begin(origin);
  Network net;
  std::string target = session.run(net);
  audit19::flushAll();
  return target;
}

bool readAndDraw(const std::string &target, int page) {
  std::vector<CbzPageEntry> entries;
  if (!manga_online::Index(target, &entries) || page < 0 ||
      page >= (int)entries.size())
    return false;
  audit19::drawRequest(page);
  std::vector<unsigned char> bytes;
  const bool ok = manga_online::Read(entries[page], &bytes,
                                     format_limits::kMaxCbzPageEntryBytes);
  if (ok && !bytes.empty()) {
    audit19::finish(page);
    return true;
  }
  audit19::cancel("draw_failed");
  return false;
}

struct FakeBook {
  std::string name;
  int page = 0;
  int count = 0;
  const char *GetFileName() { return name.c_str(); }
  int GetPageCount() { return count; }
  void SetPosition(int p) { page = p; }
};

void testSavedPageAndReusedIndex() {
  const std::string parent = seriesUrl("series-one");
  const std::string chap = chapterUrl("one");
  const std::string online = saveProgress(parent, chap, 2, 4);
  resetRuntime();
  configureDirect(parent, {chap}, 0);
  std::string target = openSessionDirect("history");
  check(target == "manga-online:/" + online, "virtual target name");
  check(statCount("/chapter/one") == 1, "one chapter index request");
  check(statCount("/img/one/p3.jpg") == 0, "image not fetched before read");
  std::vector<CbzPageEntry> entries;
  check(manga_online::Index(target, &entries) && entries.size() == 4,
        "index from session");
  check(entries[2].path == imageUrl("one", 3), "saved page maps to third url");
  FakeBook book;
  book.name = online;
  book.count = 4;
  requested12() = readProgress(online);
  check(requested12().page == 2 && requested12().count == 4,
        "requested page restored");
  Progress12 req = requested12();
  req.restore(&book);
  check(book.page == 2, "reader restores saved page 2");
  check(readAndDraw(target, 2), "read saved page");
  check(statCount("/img/one/p3.jpg") == 1, "image downloaded once");
  std::string openLog = logText("audit23.log");
  std::string httpLog = logText("audit23_http.log");
  std::string memoryLog = logText("audit23_memory.log");
  check(openLog.find("stage=requested_page page=2") != std::string::npos,
        "requested_page log");
  check(openLog.find("stage=saved_page page=2") != std::string::npos,
        "saved_page log");
  check(openLog.find("stage=draw page=2") != std::string::npos &&
            openLog.find("first_page_ms=") != std::string::npos,
        "first page draw log");
  check(httpLog.find("cache19") != std::string::npos &&
            httpLog.find("result=miss") != std::string::npos &&
            httpLog.find("transfer19") != std::string::npos &&
            httpLog.find("dns_ms=") != std::string::npos &&
            httpLog.find("connect_ms=") != std::string::npos &&
            httpLog.find("tls_ms=") != std::string::npos &&
            httpLog.find("first_ms=") != std::string::npos &&
            httpLog.find("total_ms=") != std::string::npos,
        "http transfer telemetry");
  check(memoryLog.find("stage=open_begin") != std::string::npos &&
            memoryLog.find("stage=first_page") != std::string::npos,
        "memory telemetry");

  // Reopen the same chapter: Session must reuse its RAM index and the image
  // cache must satisfy the read without another HTTP request.
  session.direct = true;
  session.single = true;
  session.pos = 0;
  const std::string target2 = openSessionDirect("menu");
  check(target2 == target, "same virtual target");
  check(statCount("/chapter/one") == 1, "reused index did not refetch");
  check(readAndDraw(target2, 2), "cached page read");
  check(statCount("/img/one/p3.jpg") == 1, "cached image not refetched");
  openLog = logText("audit23.log");
  httpLog = logText("audit23_http.log");
  check(openLog.find("source=session") != std::string::npos,
        "index_ram session log");
  check(httpLog.find("result=hit") != std::string::npos,
        "cache hit log");
  check(httpLog.find("source=network") != std::string::npos,
        "network source log");
}

void testPredictionFinishedReused() {
  const std::string parent = seriesUrl("pred-series");
  const std::string chap = chapterUrl("pred-one");
  const std::string online = saveProgress(parent, chap, 2, 4);
  resetRuntime();
  prediction17.select(chap);
  hostAdvance(400);
  gridPredict18(parent, chap, false);
  check(prediction17.job.handle != nullptr &&
            prediction17.job.active == chap &&
            prediction17.job.prepared.empty(),
        "grid prediction started index");
  check(waitUntil([&] {
          prediction17.pump(true);
          return prediction17.valid(chap) &&
                 prediction17.job.images16.count(
                     prediction17.job.imageUrl) != 0;
        }),
        "prediction finished index and image");
  check(statCount("/chapter/pred-one") == 1, "prediction index once");
  check(statCount("/img/pred-one/p3.jpg") == 1,
        "prediction image only target page");
  configureDirect(parent, {chap}, 0);
  std::string target = openSessionDirect("grid");
  check(target == "manga-online:/" + online, "virtual target from prediction");
  check(statCount("/chapter/pred-one") == 1,
        "prediction index reused without HTTP");
  check(readAndDraw(target, 2), "read computed page from prediction");
  check(statCount("/img/pred-one/p3.jpg") == 1,
        "cache hit from prediction, no duplicate download");
  check(statCount("/img/pred-one/p1.jpg") == 0, "no duplicate page fetch");
  const std::string openLog = logText("audit23.log");
  const std::string httpLog = logText("audit23_http.log");
  check(openLog.find("source=prediction") != std::string::npos,
        "index_ram prediction log");
  check(openLog.find("stage=index_ready") != std::string::npos &&
            openLog.find("stage=image_ready") != std::string::npos,
        "prediction ready telemetry");
  check(openLog.find("stage=prediction_cached") != std::string::npos,
        "prediction_cached log");
  check(httpLog.find("result=hit") != std::string::npos,
        "reader hit cached predicted page");
  check(httpLog.find("duplicate=1") == std::string::npos,
        "no duplicate download flagged");
}

void testPredictionInflightAdopted() {
  const std::string parent = seriesUrl("adopt-series");
  const std::string chap = chapterUrl("adopt-slow-one");
  saveProgress(parent, chap, 1, 4);
  resetRuntime();
  prediction17.select(chap);
  hostAdvance(400);
  gridPredict18(parent, chap, false);
  check(waitUntil([&] {
          prediction17.pump(true);
          return prediction17.valid(chap) &&
                 prediction17.job.handle != nullptr &&
                 prediction17.job.active == prediction17.job.imageUrl &&
                 prediction17.job.images16.empty();
        }),
        "prediction image in flight");
  // Kick the multi handle once so the request reaches the slow server while
  // it must remain in flight for adoption by the session open.
  prediction17.pump(true);
  check(waitUntil([&] { return statCount("/img/adopt-slow-one/p2.jpg") == 1; },
                  1000),
        "image request reached server");
  check(prediction17.job.handle != nullptr &&
            prediction17.job.images16.empty(),
        "slow image still in flight");
  configureDirect(parent, {chap}, 0);
  audit19::begin("grid");
  Network net;
  using namespace std::chrono;
  const auto started = steady_clock::now();
  std::string target = session.run(net);
  const long long openMs =
      duration_cast<milliseconds>(steady_clock::now() - started).count();
  check(!target.empty(), "open returned while image in flight");
  check(openMs < 350, "open did not wait for slow image");
  check(statCount("/img/adopt-slow-one/p2.jpg") == 1,
        "no second image request for adopted transfer");
  std::vector<CbzPageEntry> entries;
  check(manga_online::Index(target, &entries) && entries.size() == 4,
        "index after adoption");
  audit19::drawRequest(1);
  std::vector<unsigned char> bytes;
  check(manga_online::Read(entries[1], &bytes,
                           format_limits::kMaxCbzPageEntryBytes) &&
            bytes.size() > 2 && bytes[0] == 0xff && bytes[1] == 0xd8,
        "reader completed adopted transfer");
  audit19::finish(1);
  check(statCount("/img/adopt-slow-one/p2.jpg") == 1,
        "adopted transfer was reused, not duplicated");
  const std::string openLog = logText("audit23.log");
  const std::string httpLog = logText("audit23_http.log");
  check(openLog.find("stage=image_adopted") != std::string::npos,
        "image adopted logged");
  check(httpLog.find("transfer_reuse") != std::string::npos &&
            httpLog.find("source=prediction_reuse") != std::string::npos,
        "transfer reuse logged");
  check(httpLog.find("transfer19") != std::string::npos &&
            httpLog.find("status=200") != std::string::npos,
        "adopted transfer completed log");
  check(httpLog.find("duplicate=1") == std::string::npos,
        "adoption not a duplicate download");
}

void testIndexInflightSlow() {
  const std::string parent = seriesUrl("slowindex-series");
  const std::string chap = chapterUrl("slowindex-one");
  const std::string online = saveProgress(parent, chap, 2, 4);
  resetRuntime();
  prediction17.select(chap);
  hostAdvance(400);
  gridPredict18(parent, chap, false);
  check(prediction17.job.handle != nullptr &&
            prediction17.job.prepared.empty() &&
            prediction17.job.active == chap,
        "slow index in flight");
  configureDirect(parent, {chap}, 0);
  const std::string target = openSessionDirect("history");
  check(target == "manga-online:/" + online, "slow prediction index opened");
  check(statCount("/chapter/slowindex-one") == 1,
        "in-flight index reused without duplicate HTTP");
  check(readAndDraw(target, 2), "read page after slow index");
  check(statCount("/img/slowindex-one/p3.jpg") == 1,
        "image fetched once after slow index");
  const std::string openLog = logText("audit23.log");
  check(openLog.find("stage=index_wait") != std::string::npos,
        "index wait logged");
  check(openLog.find("source=prediction") != std::string::npos,
        "prediction index reused after wait");
}

void testCancelDuringIndexWait() {
  const std::string parent = seriesUrl("cancel-series");
  const std::string chap = chapterUrl("slowindex-cancel-one");
  saveProgress(parent, chap, 1, 4);
  resetRuntime();
  prediction17.select(chap);
  hostAdvance(400);
  gridPredict18(parent, chap, false);
  check(waitUntil([&] {
          prediction17.pump(true);
          return statCount("/chapter/slowindex-cancel-one") == 1;
        }),
        "slow index request reached server");
  check(prediction17.job.handle != nullptr &&
            prediction17.job.prepared.empty(),
        "index in flight before cancel");
  configureDirect(parent, {chap}, 0);
  audit19::begin("history");
  hostPushKey(KEY_B);
  Network net;
  const std::string target = session.run(net);
  audit19::flushAll();
  check(target.empty(), "B cancels pending open");
  check(statCount("/chapter/slowindex-cancel-one") == 1,
        "no fallback HTTP request after cancel");
  const std::string openLog = logText("audit23.log");
  check(openLog.find("stage=index_wait") != std::string::npos,
        "wait logged before cancel");
  check(openLog.find("reason=user_cancel") != std::string::npos,
        "user cancellation reason logged");
  check(prediction17.job.handle == nullptr, "prediction cancelled");
}

void testLateResponseTimeoutFallback() {
  const std::string parent = seriesUrl("late-series");
  const std::string chap = chapterUrl("late-one");
  const std::string online = saveProgress(parent, chap, 1, 4);
  resetRuntime();
  prediction17.select(chap);
  hostAdvance(400);
  gridPredict18(parent, chap, false);
  check(prediction17.job.handle != nullptr &&
            prediction17.job.active == chap,
        "late index in flight");
  configureDirect(parent, {chap}, 0);
  const std::string target = openSessionDirect("grid");
  check(target == "manga-online:/" + online, "fallback opened fresh index");
  check(statCount("/chapter/late-one") == 2,
        "timed out prediction plus fallback HTTP");
  check(readAndDraw(target, 1), "read after late response fallback");
  check(statCount("/img/late-one/p2.jpg") == 1,
        "image fetched once after fallback");
  const std::string openLog = logText("audit23.log");
  check(openLog.find("stage=index_timeout") != std::string::npos,
        "index timeout logged");
  check(openLog.find("stage=index_http") != std::string::npos,
        "fallback index HTTP logged");
  // Let the server finish its deliberately late first response so it cannot
  // disturb later scenarios; the stale curl handle is already detached.
  std::this_thread::sleep_for(std::chrono::milliseconds(900));
  check(statCount("/chapter/late-one") == 2, "late reply caused no extra request");
  check(statCount("/img/late-one/p2.jpg") == 1, "late reply did not refetch image");
}

void testNetworkErrorsAndMalformed() {
  resetRuntime();
  const std::string parent = seriesUrl("error-series");
  const std::string errChap = chapterUrl("error-one");
  saveProgress(parent, errChap, 0, 4);
  configureDirect(parent, {errChap}, 0);
  std::string target = openSessionDirect("history");
  check(!target.empty(), "index fetched for 404 image chapter");
  std::vector<CbzPageEntry> entries;
  check(manga_online::Index(target, &entries) && entries.size() == 4,
        "index available");
  std::vector<unsigned char> bytes;
  check(!manga_online::Read(entries[0], &bytes,
                            format_limits::kMaxCbzPageEntryBytes) &&
            bytes.empty(),
        "404 image rejected");
  check(!manga_online::Read(entries[0], &bytes,
                            format_limits::kMaxCbzPageEntryBytes),
        "404 image retry fails without cache pollution");
  check(statCount("/img/error-one/p1.jpg") == 2,
        "failed image retried over network");
  std::string httpLog = logText("audit23_http.log");
  check(httpLog.find("reason=http") != std::string::npos &&
            httpLog.find("status=404") != std::string::npos,
        "HTTP error telemetry");
  check(httpLog.find("duplicate=1") == std::string::npos,
        "failed retry not flagged duplicate");
  audit19::finish(0);

  // Malformed image payload with HTTP 200.
  resetRuntime();
  const std::string badChap = chapterUrl("bad-one");
  saveProgress(parent, badChap, 0, 4);
  configureDirect(parent, {badChap}, 0);
  target = openSessionDirect("history");
  check(target == "manga-online:/Online - " + filename(parent, badChap),
        "bad chapter virtual target");
  check(manga_online::Index(target, &entries) && entries.size() == 4,
        "bad chapter index");
  check(!manga_online::Read(entries[0], &bytes,
                            format_limits::kMaxCbzPageEntryBytes) &&
            bytes.empty(),
        "malformed image rejected");
  httpLog = logText("audit23_http.log");
  check(httpLog.find("reason=format") != std::string::npos,
        "format failure telemetry");

  // Unreachable image endpoint.
  const std::string dead = "https://127.0.0.1:1/img/dead/p1.jpg";
  manga_online::Prepare("Online - dead.cbz", chapterUrl("dead-chapter"),
                        {dead});
  CbzPageEntry e;
  e.path = dead;
  e.normalized_path = chapterUrl("dead-chapter");
  check(!manga_online::Read(e, &bytes, format_limits::kMaxCbzPageEntryBytes) &&
            bytes.empty(),
        "connection refused fails cleanly");
  httpLog = logText("audit23_http.log");
  check(httpLog.find("reason=transfer") != std::string::npos &&
            httpLog.find("curl=7") != std::string::npos,
        "network transfer error telemetry");

  // Unreachable index via Session: an unavailable console cancels the
  // progress callback, so the failure returns without entering the modal
  // notice loop (which needs a physical dismiss key).
  resetRuntime();
  const std::string deadChap = "https://127.0.0.1:1/chapter/dead";
  configureDirect(parent, {deadChap}, 0);
  audit19::begin("menu");
  hostApt = false;
  Network net;
  const std::string failed = session.run(net);
  audit19::flushAll();
  hostApt = true;
  check(failed.empty(), "unreachable chapter open fails gracefully");
}

void testSlowInterruptedCancelled() {
  resetRuntime();
  const std::string trickleChap = chapterUrl("trickle-one");
  const std::string trickleUrl = imageUrl("trickle-one", 1);
  manga_online::Prepare("Online - trickle.cbz", trickleChap, {trickleUrl});
  CbzPageEntry e;
  e.path = trickleUrl;
  e.normalized_path = trickleChap;
  using namespace std::chrono;
  auto start = steady_clock::now();
  std::vector<unsigned char> bytes;
  check(manga_online::Read(e, &bytes, format_limits::kMaxCbzPageEntryBytes) &&
            bytes.size() > 2,
        "slow trickled transfer succeeds");
  const long long elapsed =
      duration_cast<milliseconds>(steady_clock::now() - start).count();
  check(elapsed >= 250, "trickled transfer actually waited for chunks");
  std::string httpLog = logText("audit23_http.log");
  check(httpLog.find("transfer19") != std::string::npos &&
            httpLog.find("source=network") != std::string::npos &&
            httpLog.find("status=200") != std::string::npos &&
            httpLog.find("bytes=") != std::string::npos,
        "slow transfer telemetry");
  check(httpLog.find("cache19") != std::string::npos &&
            httpLog.find("result=store") != std::string::npos,
        "slow transfer stored");

  // Interrupted body: partial JPEG then server closes.
  const std::string intrChap = chapterUrl("interrupt-one");
  const std::string intrUrl = imageUrl("interrupt-one", 1);
  manga_online::Prepare("Online - intr.cbz", intrChap, {intrUrl});
  e.path = intrUrl;
  e.normalized_path = intrChap;
  bytes.clear();
  check(!manga_online::Read(e, &bytes, format_limits::kMaxCbzPageEntryBytes) &&
            bytes.empty(),
        "interrupted transfer rejected");
  check(!manga_online::Read(e, &bytes, format_limits::kMaxCbzPageEntryBytes),
        "interrupted transfer not cached");
  check(statCount("/img/interrupt-one/p1.jpg") == 2,
        "interrupted transfer retried over network");
  httpLog = logText("audit23_http.log");
  check(httpLog.find("reason=transfer") != std::string::npos,
        "interrupted transfer failure telemetry");

  // Cancel a slow transfer from another thread through the cancel flag.
  const std::string cancelChap = chapterUrl("cancel-transfer-one");
  const std::string cancelUrl = imageUrl("trickle-cancel", 1);
  manga_online::Prepare("Online - cancel.cbz", cancelChap, {cancelUrl});
  std::atomic<bool> cancelFlag{false};
  bool cancelledOk = true;
  std::string cancelledLog;
  std::thread worker([&] {
    CbzPageEntry ce;
    ce.path = cancelUrl;
    ce.normalized_path = cancelChap;
    std::vector<unsigned char> cb;
    manga_online::Connection conn;
    cancelledOk = manga_online::Read(ce, &cb,
                                     format_limits::kMaxCbzPageEntryBytes,
                                     &cancelFlag, &conn);
    check(cb.empty(), "cancelled transfer has no bytes");
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(60));
  cancelFlag.store(true, std::memory_order_release);
  worker.join();
  check(!cancelledOk, "cancelled transfer returns false");
  httpLog = logText("audit23_http.log");
  check(httpLog.find("reason=cancel") != std::string::npos &&
            httpLog.find("curl=42") != std::string::npos,
        "transfer cancellation telemetry with CURL abort code");
  check(statCount("/img/trickle-cancel/p1.jpg") == 1,
        "cancelled transfer not repeated");
}

void testRapidPagesAndSelection() {
  resetRuntime();
  const std::string parent = seriesUrl("rapid-series");
  const std::string chap = chapterUrl("rapid-one");
  List urls;
  for (int i = 1; i <= 4; ++i) urls.push_back(imageUrl("rapid-one", i));
  manga_online::Prepare("Online - rapid.cbz", chap, urls);
  const int order[] = {3, 1, 2, 0, 2, 1, 3, 0};
  for (int index : order) {
    CbzPageEntry e;
    e.path = urls[index];
    e.normalized_path = chap;
    std::vector<unsigned char> bytes;
    check(manga_online::Read(e, &bytes,
                             format_limits::kMaxCbzPageEntryBytes) &&
              !bytes.empty(),
          "rapid page read");
  }
  for (int i = 1; i <= 4; ++i)
    check(statCount("/img/rapid-one/p" + std::to_string(i) + ".jpg") == 1,
          "each rapid page downloaded once");
  std::string httpLog = logText("audit23_http.log");
  check(countLines(httpLog, "result=hit") >= 4, "rapid repeats hit cache");
  check(httpLog.find("duplicate=1") == std::string::npos,
        "rapid page changes caused no duplicate downloads");

  // Cached page larger than caller limit is rejected without eviction.
  CbzPageEntry small;
  small.path = urls[0];
  small.normalized_path = chap;
  std::vector<unsigned char> bytes;
  check(!manga_online::Read(small, &bytes, 1), "cache limit rejection");
  httpLog = logText("audit23_http.log");
  check(httpLog.find("result=hit_rejected") != std::string::npos,
        "cache hit rejected telemetry");
  check(manga_online::Read(small, &bytes,
                           format_limits::kMaxCbzPageEntryBytes) &&
            !bytes.empty(),
        "cache entry survives rejected smaller limit");

  // Rapid prediction selection: cancel slow A, switch to B, then feed a late A
  // response to ensure it cannot contaminate B.
  resetRuntime();
  const std::string chapA = chapterUrl("slowindex-rapid-a");
  const std::string chapB = chapterUrl("rapid-b");
  prediction17.select(chapA);
  hostAdvance(400);
  gridPredict18(parent, chapA, false);
  check(prediction17.job.handle != nullptr &&
            prediction17.job.active == chapA,
        "prediction A in flight");
  prediction17.select(chapB);
  check(prediction17.job.handle == nullptr, "selection change cancelled A");
  hostAdvance(400);
  gridPredict18(parent, chapB, false);
  check(waitUntil([&] {
          prediction17.pump(true);
          return prediction17.valid(chapB);
        }),
        "prediction B ready");
  const std::string htmlA =
      "<img class='js-page' src='" + imageUrl("rapid-a", 1) + "'>";
  prediction17.accept(chapA, htmlA, false);
  check(prediction17.valid(chapB) &&
            prediction17.job.urls.size() == 4 &&
            prediction17.job.urls[0] == imageUrl("rapid-b", 1),
        "late A response did not replace B prediction");
  prediction17.pump(true);
  check(waitUntil([&] {
          return statCount("/img/rapid-b/p1.jpg") == 1;
        }, 1500),
        "prediction B image request count");
}

void testBidirectionalChaptersAndLocal() {
  resetRuntime();
  const std::string parent = seriesUrl("nav-series");
  const std::string ch1 = chapterUrl("nav-one");
  const std::string ch2 = chapterUrl("nav-two");
  const std::string ch3 = chapterUrl("nav-three");
  List chapters = {ch1, ch2, ch3};
  const std::string online2 = saveProgress(parent, ch2, 3, 4);
  configureDirect(parent, chapters, 1, false);
  audit19::begin("history");
  Network openNet;
  std::string target2 = session.run(openNet);
  check(target2 == "manga-online:/" + online2, "open middle chapter");
  shown12().file = target2.substr(14);
  shown12().page = 3;
  shown12().count = 4;
  requested12() = readProgress(shown12().file);
  check(requested12().page == 3 && requested12().count == 4,
        "saved page on ch2");
  FakeBook book;
  book.name = shown12().file;
  book.count = 4;
  requested12().restore(&book);
  check(book.page == 3, "ch2 restored saved page before navigation");
  bind15(target2);
  check(passage15().enabled, "passage enabled on virtual chapter");

  // Let the next-chapter predictor fetch the index and up to 3 neighbor
  // images without a user turn.
  std::string target3;
  bool navigated = false;
  for (int i = 0; i < 400; ++i) {
    tick15();
    if (adjacent15.prepared == ch3 && adjacent15.images16.size() >= 3)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  check(adjacent15.prepared == ch3, "next chapter index anticipated");
  check(adjacent15.images16.size() == 3,
        "next chapter anticipated three images");
  check(statCount("/chapter/nav-three") == 1,
        "anticipated next index fetched once");
  for (int i = 1; i <= 3; ++i)
    check(statCount("/img/nav-three/p" + std::to_string(i) + ".jpg") == 1,
          "anticipated neighbor image fetched once");
  check(statCount("/img/nav-three/p4.jpg") == 0,
        "fourth neighbor image not prefetched");

  passage15().request(1, 3, 4, 3);
  check(passage15().edge == 1, "forward edge at final page");
  for (int i = 0; i < 30 && !navigated; ++i) {
    navigated = tick15() == 1;
    if (!navigated) std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
  check(navigated && session.pos == 2, "moved to next chapter");
  check(autoTarget15 == "manga-online:/Online - " + filename(parent, ch3),
        "next target virtual file");
  target3 = autoTarget15;
  std::string openLog = logText("audit23.log");
  check(openLog.find("stage=next_chapter") != std::string::npos &&
            openLog.find("dir=1") != std::string::npos,
        "next chapter telemetry");
  check(openLog.find("prepared=1") != std::string::npos &&
            countLines(openLog, "stage=neighbor_cached") >= 3,
        "prepared neighbor cached telemetry");
  check(statCount("/chapter/nav-three") == 1,
        "prepared next index not refetched on navigation");
  // Restore behavior after forward navigation.
  shown12().file = target3.substr(14);
  shown12().page = 0;
  shown12().count = 4;
  book.name = shown12().file;
  book.count = 4;
  book.page = 9;
  passage15().entry = 1;
  requested12() = readProgress(shown12().file);
  requested12().restore(&book);
  check(book.page == 0, "forward entry restores first page");

  bind15(target3);
  passage15().request(-1, 0, 4, 0);
  check(passage15().edge == -1, "backward edge at first page");
  const int back = tick15();
  check(back == 1 && session.pos == 1, "moved back to previous chapter");
  check(autoTarget15 == "manga-online:/" + online2,
        "previous chapter target virtual file");
  openLog = logText("audit23.log");
  check(openLog.find("stage=prev_chapter") != std::string::npos &&
            openLog.find("dir=-1") != std::string::npos,
        "previous chapter telemetry");
  // Backward after resume: saved page is still on disk for the chapter and a
  // backward entry opens the last page as expected by passage logic.
  requested12() = readProgress("Online - " + filename(parent, ch2));
  check(requested12().page == 3 && requested12().count == 4,
        "saved page persists after round trip");
  book.name = "Online - " + filename(parent, ch2);
  book.count = 8;
  book.page = 1;
  passage15().entry = -1;
  requested12().restore(&book);
  check(book.page == 7, "backward entry restores last page");
  audit19::finish(0);

  // Local CBZ preference: downloaded chapter opens directly and neighbors
  // resolve to a local file without network access.
  const std::string localParent = seriesUrl("local-series");
  const std::string localChap = chapterUrl("local-one");
  const std::string localName = filename(localParent, localChap);
  const std::string localPath = paths::GetBookDir() + "/" + localName;
  const std::string cmd =
      "cd '" + paths::GetBookDir() + "' && zip -q -j '" + localName + "' '" +
      gJpegPath + "'";
  check(std::system(cmd.c_str()) == 0, "create local cbz");
  check(readFile(localPath).compare(0, 2, "PK") == 0, "local cbz exists");
  resetRuntime();
  configureDirect(localParent, {localChap}, 0);
  audit19::begin("local");
  Network localNet;
  const std::string localTarget = session.run(localNet);
  audit19::finish(0);
  check(localTarget == localName, "local chapter opens without network");
  check(statCount("/chapter/local-one") == 0,
        "local chapter did not fetch index");
  const std::string unzip =
      "unzip -tq '" + localPath + "' >/dev/null 2>&1";
  check(std::system(unzip.c_str()) == 0, "local cbz archive valid");

  const std::string remoteChap = chapterUrl("nav-local-remote");
  saveProgress(localParent, remoteChap, 0, 4);
  resetRuntime();
  configureDirect(localParent, {remoteChap, localChap}, 0, false);
  audit19::begin("history");
  Network navNet;
  const std::string remoteTarget = session.run(navNet);
  check(!remoteTarget.empty(), "remote chapter opened before local neighbor");
  shown12().file = remoteTarget.substr(14);
  shown12().page = 3;
  shown12().count = 4;
  bind15(remoteTarget);
  passage15().request(1, 3, 4, 3);
  const int localStep = tick15();
  check(localStep == 1 && session.pos == 1 &&
            autoTarget15 == localName,
        "neighbor local file preferred over network");
  openLog = logText("audit23.log");
  check(openLog.find("neighbor_local_open") != std::string::npos,
        "local neighbor telemetry");
  check(statCount("/chapter/local-one") == 0,
        "local neighbor did not request index");
  audit19::finish(0);
}

void testMemoryPressureAndCovers() {
  resetRuntime();
  audit19::begin("memory");
  image_memory::Bytes buffer;
  check(buffer.resize(4), "small buffer allocate");
  check(!buffer.resize(8u * 1024u * 1024u + 1), "image buffer budget enforced");
  check(buffer.size() == 4, "rejected resize preserves old buffer");
  audit19::finish(0);
  std::string memoryLog = logText("audit23_memory.log");
  check(memoryLog.find("alloc_fail") != std::string::npos &&
            memoryLog.find("where=image_buffer_limit") != std::string::npos,
        "allocation failure telemetry");

  // Prime more pages than the 12-page RAM cache permits.
  resetRuntime();
  const std::string chap = chapterUrl("mem-one");
  List urls;
  for (int i = 1; i <= 14; ++i) urls.push_back(imageUrl("mem-one", i));
  manga_online::Prepare("Online - mem.cbz", chap, urls);
  const std::string jpeg = readFile(gJpegPath);
  check(!jpeg.empty(), "test jpeg readable");
  for (int i = 0; i < 14; ++i)
    check(manga_online::Prime15(chap, urls[i], jpeg) == (i < 12),
          "cache page cap evicts/rejects beyond 12 pages");
  std::string httpLog = logText("audit23_http.log");
  check(httpLog.find("result=prime_rejected") != std::string::npos &&
            httpLog.find("reason=pages") != std::string::npos,
        "cache page rejection telemetry");
  CbzPageEntry e;
  e.path = urls[0];
  e.normalized_path = chap;
  std::vector<unsigned char> bytes;
  check(manga_online::Read(e, &bytes, format_limits::kMaxCbzPageEntryBytes) &&
            bytes == std::vector<unsigned char>(jpeg.begin(), jpeg.end()),
        "primed cached page readable without network");

  // Budget pressure: four 3 MiB valid-header images fill 12 MiB; the fifth is
  // rejected by the byte budget even below the page cap.
  resetRuntime();
  const std::string chapBig = chapterUrl("mem-big");
  List urlsBig;
  for (int i = 1; i <= 6; ++i)
    urlsBig.push_back(imageUrl("mem-big", i));
  manga_online::Prepare("Online - mem-big.cbz", chapBig, urlsBig);
  std::string big = jpeg;
  const size_t targetSize = 3u * 1024u * 1024u;
  if (big.size() < targetSize) big.resize(targetSize, 0);
  for (int i = 0; i < 6; ++i)
    check(manga_online::Prime15(chapBig, urlsBig[i], big) == (i < 4),
          "cache byte budget rejects pages over 12 MiB");
  httpLog = logText("audit23_http.log");
  check(httpLog.find("reason=budget") != std::string::npos,
        "cache byte budget rejection telemetry");

  // Covers: real HTTPS fetch, worker decode, writer thread and failure log.
  resetRuntime();
  const std::string coverKey = seriesUrl("cover-series");
  images[coverKey] = imageUrl("cover-good", 1);
  visible = {coverKey};
  int freeBefore = hostFreeCount, joinBefore = hostJoinCount;
  {
    Network net;
    Covers12 covers;
    for (int i = 0; i < 300 && artFor(coverKey).empty(); ++i) {
      covers.tick(net, false, false);
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    check(artFor(coverKey).size() == policy::kThumbBytes,
          "cover fetched and decoded");
    for (int i = 0; i < 20; ++i) {
      covers.tick(net, false, false);
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    covers.clear();
  }
  check(hostFreeCount > freeBefore && hostJoinCount > joinBefore,
        "cover worker and writer threads released");
  std::string coversLog = logText("audit23_covers.log");
  check(coversLog.find("cover_metric") != std::string::npos &&
            coversLog.find("event=http") != std::string::npos &&
            coversLog.find("event=decode") != std::string::npos,
        "cover timing telemetry");

  // Malformed cover logs cover_decode and releases resources cleanly.
  resetRuntime();
  const std::string badCover = seriesUrl("bad-cover-series");
  images[badCover] = imageUrl("bad-cover", 1);
  visible = {badCover};
  {
    Network net;
    Covers12 covers;
    for (int i = 0; i < 150 && !countLines(logText("audit23_covers.log"),
                                           "cover_decode"); ++i) {
      covers.tick(net, false, false);
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    covers.clear();
  }
  coversLog = logText("audit23_covers.log");
  check(coversLog.find("cover_decode") != std::string::npos &&
            coversLog.find("signature=") != std::string::npos,
        "cover decode failure telemetry");
}

void testReopenWrite() {
  const std::string parent = seriesUrl("reopen-series");
  const std::string chap = chapterUrl("reopen-one");
  const std::string online = saveProgress(parent, chap, 2, 4);
  resetRuntime();
  configureDirect(parent, {chap}, 0);
  const std::string target = openSessionDirect("grid");
  check(target == "manga-online:/" + online, "reopen write target");
  check(readAndDraw(target, 2), "reopen write read saved page");
  MangaStop15();
  check(statCount("/chapter/reopen-one") == 1, "reopen write index once");
  check(statCount("/img/reopen-one/p3.jpg") == 1,
        "reopen write image once");
}

void testReopenRead() {
  const std::string parent = seriesUrl("reopen-series");
  const std::string chap = chapterUrl("reopen-one");
  const std::string online = "Online - " + filename(parent, chap);
  resetRuntime();
  const Progress12 saved = readProgress(online);
  check(saved.page == 2 && saved.count == 4,
        "saved page persisted across process restart");
  configureDirect(parent, {chap}, 0);
  const std::string target = openSessionDirect("grid");
  check(target == "manga-online:/" + online, "reopen read target");
  check(readAndDraw(target, 2), "reopen read restored page 2");
  const std::string openLog = logText("audit23.log");
  check(countLines(openLog, "stage=requested_page page=2") >= 2,
        "both app runs requested saved page 2");
  check(countLines(openLog, "stage=draw page=2") >= 2,
        "both app runs drew page 2");
  MangaStop15();
}

void revisionCase(const std::string &name){
  resetRuntime();
  const auto parent=seriesUrl("revision"),chap=chapterUrl(name.c_str());
  saveProgress(parent,chap,1,4);
  prediction17.select(chap);hostAdvance(400);gridPredict18(parent,chap,false);
  if(name!="partialindex-trickle"){
    check(waitUntil([&]{prediction17.pump();return prediction17.valid(chap);}),"predictive index");
    check(prediction17.page==(name=="three_changed"?0:1),"same page-count rule as reader");
  }
  configureDirect(parent,{chap},0);
  auto target=openSessionDirect("grid");
  check(!target.empty(),"revision open");
  std::vector<CbzPageEntry> entries;
  check(manga_online::Index(target,&entries),"revision index");
  if(name=="abandoned"){
    List urls;for(auto &e:entries)urls.push_back(e.path);
    manga_online::Prepare(target.substr(14),chap,urls);
    check(logText("audit23.log").find("stage=release_transfer")!=std::string::npos,"abandoned transfer released on identical reopen");
  }
  int page=name=="three_changed"?0:1;
  check(readAndDraw(target,page),"revision read");
  check(statCount("/chapter/"+name)==1,"one index request");
  check(statCount("/img/"+name+"/p"+std::to_string(page+1)+".jpg")==
        (name=="retryonce"?2:1),"one request except interrupted transfer");
  if(name=="three_changed")check(!statCount("/img/three_changed/p2.jpg"),"no request for stale page");
  if(name=="retryonce")check(logText("audit23_http.log").find("prediction_fallback")!=std::string::npos,"explicit recovery");
  Prediction17 second;second.chapter=chap;second.page=page;second.total=(int)entries.size();
  List urls;for(auto &e:entries)urls.push_back(e.path);
  second.seed(chap,urls,osGetTime());
  check(!second.job.handle,"cached image suppresses new prediction");
  saveProgress(parent,chap,page,(int)entries.size());
  prediction17.select(chap);hostAdvance(400);gridPredict18(parent,chap,false);
  check(prediction17.valid(chap)&&!prediction17.job.handle,"grid reuses index and page");
  audit19::drawRequest(page);hostAdvance(5);audit19::finish(page);
  check(logText("audit23.log").find("stage=ready page=")!=std::string::npos,"later turn logged");
}
void menuRoundTrip20(bool fast){
 resetRuntime();const auto parent=seriesUrl("round"),a=chapterUrl("round-a"),b=chapterUrl("round-b");
 saveProgress(parent,a,2,4);
 prediction17.select(a);hostAdvance(401);gridPredict18(parent,a,false);
 check(waitUntil([&]{prediction17.pump();return !prediction17.job.images16.empty();}),"A warmed");
 prediction17.select(b);hostAdvance(401);gridPredict18(parent,b,false);
 check(waitUntil([&]{prediction17.pump();return !prediction17.job.images16.empty();}),"B warmed");
 prediction17.select(a);
 if(!fast){hostAdvance(401);gridPredict18(parent,a,false);}
 configureDirect(parent,{a},0);
 auto target=openSessionDirect("grid");
 check(readAndDraw(target,2),"A reopened");
 check(statCount("/chapter/round-a")==1&&statCount("/img/round-a/p3.jpg")==1,"A index and page fetched once");
 check(logText("audit23.log").find("stage=menu_hit")!=std::string::npos,"menu reuse logged");
}
void limits20(){
 Prediction17 p;
 auto fill=[&](const string &name,int bytes){
  p.select(name);p.chapter=name;p.job.prepared=name;p.job.stamp=osGetTime();
  p.job.urls={name+"/a",name+"/b"};p.job.imageUrl=p.job.urls[0];
  p.job.images16[p.job.imageUrl].assign(bytes,'x');
 };
 fill("A",1800000);fill("B",1800000);p.select("C");
 check(p.recent[0].charge()+p.recent[1].charge()<=p.menuCap(),"bounded menu");
 check(!p.recover("A",0,2),"old entry evicted");
 check(!p.recover("B",1,2),"different page rejected");
 hostAdvance(91000);check(!p.recover("B",0,2),"expired rejected");
 fill("D",128);p.select("E");p.forget();check(!p.recover("D",0,2),"menu exit");
}
void repairCase21(){
 resetRuntime();
 const string u=P+"/manga/11/takopi",v=K+"/manga/takopi.99";
 const string old=P+"/chapters/11-1/takopi-chapter-2",next=P+"/chapters/11-9/takopi-chapter-2.0";
 struct Fake{
  map<string,string> data;
  bool get(string url,string &html,string,string*,long,u64 end){
   if(end<=osGetTime()||!data.count(url))return false;
   html=data[url];return true;
  }
 } net;
 Progress12 savepoint;savepoint.page=1;savepoint.count=2;
 Repair21 fixed;
 net.data[u]="<a href='"+next+"'>";
 net.data[next]="<img class='js-page' src='https://x/1'><img class='js-page' src='https://x/2'>";
 auto repair=[&](List known){return repair21(net,u,old,savepoint,osGetTime()+9000,known,fixed);};
 check(repair({})&&fixed.chapter==next,"renamed exact chapter");
 net.data[u]+="<a href='"+old+"'>";
 check(!repair({}),"ambiguous numbers blocked");
 net.data[u]="<a href='/chapters/11-1/takopi-chapter-1'>";
 check(!repair({}),"chapter one cannot replace chapter two");
 net.data[v]="<a href='"+v+"/c2'>";
 net.data[v+"/c2"]="thzq=['https://x/1','https://x/2']";
 check(repair({v})&&fixed.parent==v,"known alternate");
 check(!repair({v,K+"/manga/takopi.88"}),"ambiguous alternate");
 const string query=K+"/page/1?search=takopi&search_by=m_name";
 net.data[query]="<a href='"+v+"'>";
 check(repair21(net,u,old,savepoint,osGetTime()+9000,{},fixed,true)&&fixed.parent==v,"uncached timeout P to K");
 net.data[P+"/search?q=takopi"]="<a href='"+u+"'>";
 net.data[u]="<a href='"+next+"'>";
 check(repair21(net,v,v+"/c2",savepoint,osGetTime()+9000,{},fixed,true)&&fixed.parent==u,"uncached timeout K to P");
 net.data.erase(u);
 net.data[query]+="<a href='/manga/takopi.88'>";
 check(!repair({}),"ambiguous search");
 net.data[query]="<a href='/manga/takopii-no-genzai.99'>";
 check(discover22(net,P+"/manga/11/takopis-original-sin",osGetTime()+9000)==K+"/manga/takopii-no-genzai.99","Takopi alias");
 savepoint.count=36;check(!repair({v}),"different page count");
 check(repair21(net,u,old,savepoint,osGetTime()+9000,{v},fixed,true,true)&&fixed.parent==v,"alternate can offer restart");
 string feed=u,body;
 net.data[query]="<a href='"+v+"'>";
 check(fetchSeries(net,feed,body,"").size()==1&&feed==v,"feed uncached fallback");
 savepoint.count=2;cancel=true;check(!repair({v}),"cancel recovery");
 cancel=false;
 Probe23 result;
 net.data[K+"/page/1?search=vagabond&search_by=m_name"]="<a href='"+v+"'>";
 net.data["https://x/1"]=string("\xff\xd8\xff")+string(50,'x');
 check(probe23(net,K,result,osGetTime()+9000),"K probe");
 net.data[P+"/search?q=vagabond"]="<a href='"+u+"'>";
 net.data[u]="<a href='"+next+"'>";
 check(probe23(net,P,result,osGetTime()+9000),"P probe");
 net.data["https://x/1"]=string(80,'x');
 check(!probe23(net,P,result,osGetTime()+9000)&&result.stage=="Imagen","invalid image");
 health23(K,true,100);health23(P,false,100);
 check(budget23(P,101)==1200&&budget23(K,101)==4800&&budget23(P,60100)==4800,"cooldown");
 health23(K,false,102);check(budget23(P,103)==4800,"both unavailable");
 health23(K,true,104);health23(P,true,104);
 audit19::toggle23();check(!audit19::logging23(),"logs disabled");audit19::toggle23();
 string name=filename(u,next);staged21={u,name,next};
 check(save("resume"+idof(u),{u,filename(u,old),old}),"seed old mark");
 commit21();check(load("resume"+idof(u))[2]==old,"unseen page cannot commit");
 shown12().file="Online - "+name;shown12().page=1;shown12().count=2;commit21();
 check(load("resume"+idof(u))[2]==next&&readProgress(shown12().file).page==1,"commit on display");
}
void transferRestart21(){
 resetRuntime();auto parent=seriesUrl("resume"),ch=chapterUrl("trickle-restart");
 prediction17.select(ch);hostAdvance(401);gridPredict18(parent,ch,false);
 check(waitUntil([&]{prediction17.pump();return prediction17.valid(ch)&&!prediction17.job.body.empty();}),"partial body present");
 configureDirect(parent,{ch},0);auto target=openSessionDirect("grid");
 vector<CbzPageEntry> entries;check(manga_online::Index(target,&entries),"restart index");
 vector<unsigned char> data;std::atomic<bool> interrupted{true};
 check(!manga_online::Read(entries[0],&data,3000000,&interrupted),"reader paused");
 check(readAndDraw(target,0),"replacement reader completes");
 check(statCount("/img/trickle-restart/p1.jpg")==1,"one HTTP request across restart");
 check(logText("audit23_http.log").find("transfer_park")!=string::npos,"preserved partial transfer");
}
void stalledSession20(){
 resetRuntime();
 auto u=seriesUrl("stall20"),ch=chapterUrl("stall20");
 configureDirect(u,{ch},0);closeNotice20=true;
 auto start=std::chrono::steady_clock::now();
 auto target=openSessionDirect("history");
 auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
 closeNotice20=false;
 check(target.empty()&&ms>=8000&&ms<11000,"opening uses shared 9 second deadline");
 check(statCount("/chapter/stall20")==1&&statCount("/manga/1/stall20")==0,"no series retry on timeout");
 check(logText("audit23.log").find("stage=index_failed")!=std::string::npos,"record failure before notice");
 std::printf("stall20 host_ms=%lld series_retries=0\n",(long long)ms);
}
void deadline20(){
 resetRuntime();Network net;string data;
 check(remaining20(5000,3500)==1500&&remaining20(5000,5000)==0,"shared budget");
 check(!net.get(chapterUrl("slowindex-deadline"),data,"",nullptr,9,osGetTime()+150),"bounded curl");
 check(net.lastResult==CURLE_OPERATION_TIMEDOUT,"curl timeout");
 check(!net.get(chapterUrl("unused"),data,"",nullptr,9,osGetTime()),"expired skipped");
 check(statCount("/chapter/unused")==0,"no expired request");
 check(net.get(chapterUrl("deadline-ok"),data),"normal timeout restored");
}
} // namespace

int main(int argc, char **argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: flow <scenario>\n");
    return 2;
  }
  gBase = envOrDie("AUDIT23_BASE");
  gJpegPath = envOrDie("AUDIT23_JPEG");
  gStatsPath = envOrDie("AUDIT23_STATS");
  const std::string scenario = argv[1];
  if(scenario=="repair21")repairCase21();
  else if(scenario=="restart21")transferRestart21();
  else if(scenario=="menu_fast")menuRoundTrip20(true);
  else if(scenario=="menu_idle")menuRoundTrip20(false);
  else if(scenario=="menu_limits")limits20();
  else if(scenario=="deadline")deadline20();
  else if(scenario=="stall20")stalledSession20();
  else if(scenario=="three_changed"||scenario=="partialindex-trickle"||scenario=="abandoned"||scenario=="retryonce")
    revisionCase(scenario);
  else if (scenario == "saved_reused_index")
    testSavedPageAndReusedIndex();
  else if (scenario == "prediction_finished")
    testPredictionFinishedReused();
  else if (scenario == "prediction_inflight")
    testPredictionInflightAdopted();
  else if (scenario == "index_inflight")
    testIndexInflightSlow();
  else if (scenario == "cancel_index_wait")
    testCancelDuringIndexWait();
  else if (scenario == "late_timeout")
    testLateResponseTimeoutFallback();
  else if (scenario == "errors_malformed")
    testNetworkErrorsAndMalformed();
  else if (scenario == "slow_interrupt_cancel")
    testSlowInterruptedCancelled();
  else if (scenario == "rapid_pages_selection")
    testRapidPagesAndSelection();
  else if (scenario == "chapters_local")
    testBidirectionalChaptersAndLocal();
  else if (scenario == "memory_covers")
    testMemoryPressureAndCovers();
  else if (scenario == "reopen_write")
    testReopenWrite();
  else if (scenario == "reopen_read")
    testReopenRead();
  else {
    std::fprintf(stderr, "unknown scenario %s\n", scenario.c_str());
    return 2;
  }
  MangaStop15();
  std::printf("PASS audit23 %s\n", scenario.c_str());
  return 0;
}
