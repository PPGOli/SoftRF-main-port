#ifndef SOFTRF_M1_PAGE_REFRESH_H
#define SOFTRF_M1_PAGE_REFRESH_H

#include <stdint.h>

struct M1PageRefresh {
  static const uint32_t WHITE_HOLD_MS = 500;
  uint32_t cleared_at = 0;
  bool holding = false;

  void cleared(uint32_t now)
  {
    cleared_at = now;
    holding = true;
  }

  bool waiting(uint32_t now)
  {
    if (!holding) return false;
    if (uint32_t(now - cleared_at) < WHITE_HOLD_MS) return true;
    holding = false;
    return false;
  }
};

#endif
