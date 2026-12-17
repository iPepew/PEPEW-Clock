#pragma once
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include "sha256_compat.h"

inline void appendMerkleNode(uint8_t root[32],const uint8_t sibling[32]){
  uint8_t pair[64];
  memcpy(pair,root,32);memcpy(pair+32,sibling,32);
  pepew_sha256d(pair,sizeof(pair),root);
}
// Input contains the raw Stratum version, prevhash, ntime, nbits.
inline uint32_t finishStratumHeader(uint8_t h[76],const uint8_t root[32]){
  memcpy(h+36,root,32);
  for(unsigned i=0;i<36;i+=4)std::reverse(h+i,h+i+4);
  const uint32_t bits=(uint32_t(h[72])<<24)|(uint32_t(h[73])<<16)|(uint32_t(h[74])<<8)|h[75];
  std::reverse(h+68,h+72);std::reverse(h+72,h+76);
  return bits;
}
