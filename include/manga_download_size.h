#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace manga_download_size {
// Evenly distributed samples, including both ends. Never probe every page
// of a long series just to display a size estimate.
inline std::vector<size_t> SampleIndices(size_t count, size_t limit) {
  std::vector<size_t> result;
  const size_t n=std::min(count,limit);
  if(n==1) result.push_back(count/2);
  else for(size_t i=0;i<n;++i) result.push_back(i*(count-1)/(n-1));
  return result;
}
struct Estimate {
  uint64_t sum=0;
  size_t measured=0;
  void Add(uint64_t bytes){if(bytes){sum+=bytes;++measured;}}
  uint64_t For(size_t count) const {
    return measured ? (sum*count+measured-1)/measured : 0;
  }
};
// ZIP_STORED uses roughly 100 bytes of metadata per image. Include a small
// allowance; provider sizes and filesystem allocation can still differ.
inline uint64_t ChapterBytes(const Estimate &pages,size_t count){
  return pages.measured ? pages.For(count)+128ull*count+22 : 0;
}
inline std::string Format(uint64_t bytes){
  char out[32];
  if(bytes>=1024ull*1024*1024) std::snprintf(out,sizeof out,"%.2f GiB",bytes/1073741824.0);
  else if(bytes>=1024ull*1024) std::snprintf(out,sizeof out,"%.1f MiB",bytes/1048576.0);
  else std::snprintf(out,sizeof out,"%llu KiB",(unsigned long long)((bytes+1023)/1024));
  return out;
}
}
