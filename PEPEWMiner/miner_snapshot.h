#pragma once
#include <stdint.h>
// Kept in a header so Arduino's generated function declarations can resolve it.
struct MinerSnapshot {
  uint64_t hashes;
  uint32_t lastHashAt;
  uint32_t found;
  uint32_t queueDropped;
};
