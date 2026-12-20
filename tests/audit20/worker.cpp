// AUDIT20 resource-release test: real CBZ worker lifecycle, in-flight network
// cancellation and thread join/free accounting. Host simulation only.
#include "../../source/formats/cbz/cbz_worker.cpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

CbzArchiveReader::CbzArchiveReader() : archive_(nullptr) {}
CbzArchiveReader::~CbzArchiveReader() {}
namespace battery_utils {
bool ReadBatteryState(u8 *, bool *, bool *) { return false; }
}
fixed_layout_gpu::TextureCache::~TextureCache() {}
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

namespace {
void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "AUDIT20 CHECK FAILED: %s\n", what);
    std::exit(1);
  }
}
std::string envOrDie(const char *name) {
  const char *v = std::getenv(name);
  if (!v || !*v) {
    std::fprintf(stderr, "missing env %s\n", name);
    std::exit(2);
  }
  return v;
}
int statCount(const std::string &path, const std::string &needle) {
  std::ifstream in(path);
  std::string line;
  int count = 0;
  while (std::getline(in, line))
    if (line == needle) ++count;
  return count;
}
std::string readFile(const std::string &path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
}
} // namespace

int main() {
  audit19::begin("worker_release");
  const std::string base = envOrDie("AUDIT20_BASE");
  const std::string stats = envOrDie("AUDIT20_STATS");
  const std::string slowUrl = base + "/img/trickle-worker/p1.jpg";
  const std::string chapter = base + "/chapter/worker-one";

  // 1. Idle virtual CBZ worker: primary + ahead threads created and released.
  int join0 = hostJoinCount, free0 = hostFreeCount;
  {
    Book::CbzState state;
    state.is_new_3ds = true;
    state.archive_path = "manga-online:/Online - idle.cbz";
    InitCbzWorker(&state);
    check(state.worker != nullptr && state.worker != NULL &&
              state.worker->thread_handle != nullptr &&
              state.worker->ahead.thread != nullptr,
          "virtual worker and ahead threads started");
    ShutdownCbzWorker(&state);
    check(state.worker == nullptr, "worker pointer released");
  }
  check(hostJoinCount - join0 == 2, "virtual worker joined two threads");
  check(hostFreeCount - free0 == 2, "virtual worker freed two thread handles");

  // Retarget a live download and read the completed body again from RAM.
  {
    const auto url=base+"/img/trickle-resize/p1.jpg";
    manga_online::Prepare("size.cbz",chapter,{url});
    Book::CbzState state; state.is_new_3ds=true;state.archive_path="manga-online:/size.cbz";
    check(manga_online::Index(state.archive_path,&state.entries),"resize index");
    InitCbzWorker(&state); auto *w=state.worker;check(w!=nullptr,"resize worker");
    w->compressed_only=true;w->job_entries=&state.entries;w->job_page_index=0;
    w->job_submitted=true;__atomic_store_n(&w->job_pending,true,__ATOMIC_RELEASE);
    LightEvent_Signal(&w->submit_event);
    for(int i=0;i<500&&!statCount(stats,"/img/trickle-resize/p1.jpg");++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(4));
    check(RetainOnlineWorker20(&state)&&state.worker==w,"retain on resize");
    state.target_top_width=400;state.target_top_height=240;
    for(int i=0;i<1000&&__atomic_load_n(&w->job_pending,__ATOMIC_ACQUIRE);++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(4));
    check(!__atomic_load_n(&w->job_pending,__ATOMIC_ACQUIRE)&&w->job_result,"resize download completed");
    std::vector<unsigned char> data;
    check(manga_online::Read(state.entries.front(),&data,3u*1024u*1024u)&&!data.empty(),"read after resize");
    check(statCount(stats,"/img/trickle-resize/p1.jpg")==1,"resize single request");
    ShutdownCbzWorker(&state);
  }
  // 2. In-flight compressed online job cancelled by shutdown.
  join0 = hostJoinCount;
  free0 = hostFreeCount;
  {
    Book::CbzState state;
    state.is_new_3ds = true;
    state.archive_path = "manga-online:/Online - cancel.cbz";
    InitCbzWorker(&state);
    check(state.worker != nullptr, "worker created for cancel case");
    std::vector<CbzPageEntry> entries(1);
    entries[0].path = slowUrl;
    entries[0].normalized_path = chapter;
    auto *w = state.worker;
    w->compressed_only = true;
    w->job_entries = &entries;
    w->job_page_index = 0;
    w->job_pending = true;
    w->job_submitted = true;
    LightEvent_Signal(&w->submit_event);
    // Wait until the worker's HTTP request reached the fixture server.
    for (int i = 0; i < 500 &&
                    statCount(stats, "/img/trickle-worker/p1.jpg") == 0;
         ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(4));
    check(statCount(stats, "/img/trickle-worker/p1.jpg") == 1,
          "worker request reached slow server");
    check(RetainOnlineWorker20(&state)&&state.worker==w&&!w->cancel.load(),"retain in-flight worker on resize");
    check(hostJoinCount==join0,"no worker restart");
    SignalCbzWorkerShutdown(&state);
    check(!RetainOnlineWorker20(&state),"HOME shutdown takes priority");
    const auto started = std::chrono::steady_clock::now();
    ShutdownCbzWorker(&state);
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - started)
                             .count();
    check(state.worker == nullptr, "cancelled worker released");
    check(elapsed < 2000, "shutdown did not wait for full slow transfer");
    check(statCount(stats, "/img/trickle-worker/p1.jpg") == 1,
          "cancelled worker made no retry request");
  }
  check(hostJoinCount - join0 == 2, "cancelled worker joined both threads");
  check(hostFreeCount - free0 == 2, "cancelled worker freed both handles");
  audit19::flushAll();
  audit19::cancel("worker_release_done");
  const std::string openLog = readFile("sdmc:/3ds/manga3ds/audit20.log");
  check(openLog.find("stage=worker_init") != std::string::npos &&
            openLog.find("stage=thread_attempt") != std::string::npos,
        "worker lifecycle telemetry");
  check(openLog.find("stage=release_worker") != std::string::npos,
        "release_worker telemetry");
  std::printf("PASS audit20 worker_release\n");
  return 0;
}
