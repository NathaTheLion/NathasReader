// AUDIT19 resource-release test: real CBZ worker lifecycle, in-flight network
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
    std::fprintf(stderr, "AUDIT19 CHECK FAILED: %s\n", what);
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
  const std::string base = envOrDie("AUDIT19_BASE");
  const std::string stats = envOrDie("AUDIT19_STATS");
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
  const std::string openLog = readFile("sdmc:/3ds/manga3ds/audit19.log");
  check(openLog.find("stage=worker_init") != std::string::npos &&
            openLog.find("stage=thread_attempt") != std::string::npos,
        "worker lifecycle telemetry");
  check(openLog.find("stage=release_worker") != std::string::npos,
        "release_worker telemetry");
  std::printf("PASS audit19 worker_release\n");
  return 0;
}
