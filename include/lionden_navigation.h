#pragma once

#include <stdint.h>

namespace lionden {

// Small, versioned APT delivery argument used only to select a mode after a
// clean process restart. Unrelated launch arguments cannot select a mode.
struct RelaunchIntent {
  uint32_t magic;
  uint32_t version;
  int32_t mode;
};

constexpr uint32_t kRelaunchMagic = 0x4c44454e; // LDEN

constexpr int kManga = 0, kAnime = 1, kBooks = 2, kUpdates = 3;

inline bool ModeAvailable(int mode, bool video) {
  return mode == kManga || mode == kBooks || (mode == kAnime && video);
}

inline int NextMode(int selected, int direction, bool video) {
  do { selected = (selected + direction + 3) % 3; }
  while (!ModeAvailable(selected, video));
  return selected;
}

// Shared process-local reader mode (both modes use the native book engine).
inline bool &BooksMode() { static bool value = false; return value; }

inline RelaunchIntent MakeRelaunchIntent(int mode) {
  return {kRelaunchMagic, 1, mode};
}

inline int RelaunchMode(const RelaunchIntent &intent, bool received, bool video) {
  if (!received || intent.magic != kRelaunchMagic || intent.version != 1)
    return -1;
  if (ModeAvailable(intent.mode, video) || intent.mode == kUpdates)
    return intent.mode;
  return -1;
}

} // namespace lionden
