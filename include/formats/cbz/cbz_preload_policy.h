#pragma once
#include <cstdint>
#include "formats/common/pdf_view_utils.h"

namespace cbz_preload_policy {
constexpr uint64_t kOldStartFree = 8ull * 1024 * 1024;
constexpr uint64_t kOldSpeculativeFree = 10ull * 1024 * 1024;
constexpr uint64_t kOldSpeculativeRead = 3ull * 1024 * 1024;
inline bool CanPreload(bool is_new, int current, int target, bool interacting,
                       uint64_t free, int zoom, bool wide) {
  if(is_new || target==current) return true;
  return target==current+1 && !interacting && free>=kOldSpeculativeFree &&
    pdf_view_utils::MangaDetailZoomIndex(zoom,wide)<=pdf_view_utils::kMangaQualityZoomIndex;
}
}
