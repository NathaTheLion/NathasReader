#include <cstdint>
#include <atomic>
#include <cstring>
#pragma once
#include <string>
#include <vector>
#include <stddef.h>
#include "formats/cbz/cbz_types.h"
namespace manga_online {
const char *Folder();
inline bool IsOnlineFolder(const char *folder) {
 return folder && std::strcmp(folder, Folder()) == 0;
}
// Owned by one worker thread for the lifetime of a chapter.
struct Connection {
 void *handle = nullptr;
 Connection() = default;
 ~Connection();
 Connection(const Connection&) = delete;
 Connection& operator=(const Connection&) = delete;
};
// Ownership handoff for a matching in-flight predictive image transfer.
// The caller must stop touching the CURLM/CURL handles after a true return.
struct AdoptedTransferSource {
 std::string url, referer, body;
 void *multi = nullptr;
 void *handle = nullptr;
 uint32_t transferId=0;
 uint64_t started = 0;
};
bool InitNetwork();
bool IsVirtual(const std::string &path);
void Prepare(const std::string &file, const std::string &chapter, const std::vector<std::string> &urls);
// Only menu code touches these callbacks. Host-only stubs leave them empty.
using WarmHook = bool (*)(const std::string &,const std::string &);
inline WarmHook &warmHook(){static WarmHook f=nullptr;return f;}
inline bool WarmPage(const std::string &chapter,const std::string &url){
 return warmHook() && warmHook()(chapter,url);
}
using ReleaseHook = void (*)();
inline ReleaseHook &releaseHook(){static ReleaseHook f=nullptr;return f;}
inline void DropPending(){if(releaseHook())releaseHook()();}
using AdoptHook = bool (*)(AdoptedTransferSource &);
// Inline hook keeps standalone tests that stub manga_online link-compatible.
inline AdoptHook &adoptHook() { static AdoptHook hook = nullptr; return hook; }
inline bool AdoptTransfer(AdoptedTransferSource &src) {
 AdoptHook hook = adoptHook();
 return hook ? hook(src) : false;
}
bool Index(const std::string &path, std::vector<CbzPageEntry> *entries);
bool Prime15(const std::string &chapter,const std::string &url,const std::string &data);
bool CachedPage(const CbzPageEntry &entry);
bool Read(const CbzPageEntry &entry, std::vector<unsigned char> *out, size_t max_bytes, const std::atomic<bool> *cancelFlag=nullptr, Connection *connection=nullptr);
}
