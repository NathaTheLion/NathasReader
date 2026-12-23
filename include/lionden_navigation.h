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

inline RelaunchIntent MakeRelaunchIntent(int mode) {
  return {kRelaunchMagic, 1, mode};
}

inline int RelaunchMode(const RelaunchIntent &intent, bool received, bool video) {
  if (!received || intent.magic != kRelaunchMagic || intent.version != 1)
    return -1;
  if (intent.mode == 0 || (intent.mode == 1 && video))
    return intent.mode;
  return -1;
}

} // namespace lionden
