// Manga3DS 0.2.0 BLACK, AGPL-3.0-or-later. See LICENSES/MANGA-CLI.txt.
// Pure policies shared by the online reader, downloader and cover cache.
// Keeping the limits and selection rules here makes them host-testable and
// prevents divergent magic numbers across the manga sources.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>

namespace m3 {
namespace policy {

// Network and decode caps. The streaming reader never writes page data to SD.
static const size_t kMaxResponseBytes = 8u * 1024u * 1024u;
static const size_t kMaxCoverBytes = 2u * 1024u * 1024u;
static const size_t kMaxDownloadBytes = 512u * 1024u * 1024u;
static const size_t kMaxPages = 800u;
static const size_t kMaxSourceDim = 4096u;
static const uint64_t kMaxSourcePixels = 4000000ull;
static const int kPageMaxWidth = 800;
static const int kPageMaxHeight = 1600;
static const size_t kPageMaxBytes =
    size_t(kPageMaxWidth) * size_t(kPageMaxHeight) * 3u; // 3,840,000
static const size_t kStreamMaxPages = 3u;
static const size_t kStreamCacheBudgetBytes =
    kPageMaxBytes * kStreamMaxPages; // 11,520,000

// Cover cache: 92x130 RGB thumbnails, at most 48 resident in RAM.
static const int kThumbWidth = 92;
static const int kThumbHeight = 130;
static const size_t kThumbBytes =
    size_t(kThumbWidth) * size_t(kThumbHeight) * 3u; // 35,880
static const int kMaxReaderArt = 48;
static const int kCoverMaxWidth = 2048;
static const int kCoverMaxHeight = 2400;
static const uint64_t kCoverMaxPixels = 2600000ull;
static const int kMaxCoverAttempts = 3;
static const int kMaxFeedAttempts = 2;
static const int kMaxPrefetchAttempts = 1;
static const int kMaxFeedItems = 24;
static const size_t kMaxProgressEntries = 200;

// Customizable online reader controls.
static const int kReaderKeyCount = 11;
static const int kReaderActionCount = 6;

inline bool WithinResponseLimit(const std::string &sink, size_t size,
                                size_t count, size_t limit) {
  if (sink.size() > limit)
    return false;
  if (size == 0 || count == 0)
    return true;
  if (count > limit / size)
    return false;
  const size_t bytes = size * count;
  return bytes <= limit - sink.size();
}

inline bool ValidPageSource(int w, int h) {
  if (w <= 0 || h <= 0)
    return false;
  if ((size_t)w > kMaxSourceDim || (size_t)h > kMaxSourceDim)
    return false;
  return uint64_t(w) * uint64_t(h) <= kMaxSourcePixels;
}

inline bool ValidCoverSource(int w, int h) {
  if (w <= 0 || h <= 0)
    return false;
  if (w > kCoverMaxWidth || h > kCoverMaxHeight)
    return false;
  return uint64_t(w) * uint64_t(h) <= kCoverMaxPixels;
}

// Scale a page to fit 800x1600 while preserving aspect ratio as far as
// integer dimensions allow. Never returns zero dimensions or an oversized box.
inline bool FitPageSize(int w, int h, int &outW, int &outH) {
  outW = 0;
  outH = 0;
  if (w <= 0 || h <= 0)
    return false;
  if (w <= kPageMaxWidth && h <= kPageMaxHeight) {
    outW = w;
    outH = h;
    return true;
  }
  const uint64_t sw = (uint64_t)w;
  const uint64_t sh = (uint64_t)h;
  if (sw * kPageMaxHeight > sh * kPageMaxWidth) {
    outW = kPageMaxWidth;
    const uint64_t scaled = sh * (uint64_t)outW / sw;
    outH = scaled < 1 ? 1 : (int)scaled;
  } else {
    outH = kPageMaxHeight;
    const uint64_t scaled = sw * (uint64_t)outH / sh;
    outW = scaled < 1 ? 1 : (int)scaled;
  }
  outW = std::max(1, std::min(outW, kPageMaxWidth));
  outH = std::max(1, std::min(outH, kPageMaxHeight));
  return true;
}

inline bool ValidDecodedPage(int w, int h, size_t bytes) {
  if (w <= 0 || h <= 0 || w > kPageMaxWidth || h > kPageMaxHeight)
    return false;
  const size_t expected = size_t(w) * size_t(h) * 3u;
  return bytes == expected && bytes <= kPageMaxBytes;
}

inline bool ValidThumbnailSize(size_t bytes) {
  return bytes == kThumbBytes;
}

// Pick one prefetch page. The neighbour in the reading direction is preferred
// (direction -1 means earlier pages, otherwise later pages). When that side is
// unavailable, cached or failed, the opposite neighbour is considered so both
// free slots can be filled without exceeding the three-page cache. A failed
// target is marked blocked by the caller until navigation resets attempts.
// `blocked` may be empty or the same size as `cached`.
inline int ChoosePrefetchTarget(int index, int count, int direction,
                                const std::vector<unsigned char> &cached,
                                const std::vector<unsigned char> &blocked) {
  if (index < 0 || index >= count || count <= 1)
    return -1;
  if ((int)cached.size() != count)
    return -1;
  if (!blocked.empty() && (int)blocked.size() != count)
    return -1;
  const int step = direction < 0 ? -1 : 1;
  const int first = index + step;
  const int second = index - step;
  if (first >= 0 && first < count && !cached[(size_t)first] &&
      (blocked.empty() || !blocked[(size_t)first]))
    return first;
  if (second >= 0 && second < count && !cached[(size_t)second] &&
      (blocked.empty() || !blocked[(size_t)second]))
    return second;
  return -1;
}

inline std::vector<int> DefaultBindings() {
  std::vector<int> v;
  v.push_back(1); // next
  v.push_back(0); // previous
  v.push_back(4); // zoom in
  v.push_back(5); // zoom out
  v.push_back(8); // scroll up
  v.push_back(9); // scroll down
  return v;
}

inline std::vector<int> NormalizeBindings(const std::vector<int> &in) {
  const std::vector<int> fallback = DefaultBindings();
  if (in.size() != (size_t)kReaderActionCount)
    return fallback;
  bool used[kReaderKeyCount] = {};
  for (int key : in) {
    if (key < 0 || key >= kReaderKeyCount || used[key])
      return fallback;
    used[key] = true;
  }
  return in;
}

// Assign a physical key to an action. If another action already owns that
// key, the two bindings swap so every action keeps one unique value.
inline std::vector<int> AssignReaderControl(std::vector<int> v, int action,
                                            int key) {
  v = NormalizeBindings(v);
  if (action < 0 || action >= kReaderActionCount)
    return v;
  if (key < 0 || key >= kReaderKeyCount)
    return v;
  const int old = v[(size_t)action];
  for (size_t i = 0; i < v.size(); ++i) {
    if (v[i] == key)
      v[i] = old;
  }
  v[(size_t)action] = key;
  return v;
}

inline std::string ProgressKey(const std::string &chapter) {
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < chapter.size(); ++i) {
    h ^= (unsigned char)chapter[i];
    h *= 1099511628211ull;
  }
  static const char hex[] = "0123456789abcdef";
  std::string out(16, '0');
  for (int i = 15; i >= 0; --i) {
    out[(size_t)i] = hex[h & 0xf];
    h >>= 4;
  }
  return out;
}

inline bool ParseProgressLine(const std::string &line, std::string &key,
                              int &pos) {
  const size_t eq = line.find('=');
  if (eq == std::string::npos || eq != 16 || eq + 1 >= line.size())
    return false;
  for (size_t i = 0; i < eq; ++i) {
    const char c = line[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
      return false;
  }
  int value = 0;
  for (size_t i = eq + 1; i < line.size(); ++i) {
    const char c = line[i];
    if (c < '0' || c > '9')
      return false;
    if (value > 100000000)
      return false;
    value = value * 10 + (c - '0');
  }
  key = line.substr(0, eq);
  pos = value;
  return true;
}

inline int FindProgress(const std::vector<std::string> &lines,
                        const std::string &key) {
  for (size_t i = 0; i < lines.size(); ++i) {
    std::string k;
    int pos = -1;
    if (ParseProgressLine(lines[i], k, pos) && k == key)
      return pos;
  }
  return -1;
}

inline void UpdateProgress(std::vector<std::string> &lines,
                           const std::string &key, int pos,
                           size_t maxEntries = kMaxProgressEntries) {
  if (pos < 0 || maxEntries == 0)
    return;
  const std::string entry = key + "=" + std::to_string(pos);
  for (size_t i = 0; i < lines.size();) {
    std::string k;
    int old = -1;
    if (ParseProgressLine(lines[i], k, old) && k == key)
      lines.erase(lines.begin() + (long)i);
    else
      ++i;
  }
  lines.insert(lines.begin(), entry);
  if (lines.size() > maxEntries)
    lines.resize(maxEntries);
}

} // namespace policy
} // namespace m3
