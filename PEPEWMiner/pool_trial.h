#pragma once
#include "pool_model.h"

// Estimate search exposure from the actual big-endian inclusive threshold.
// Called on job changes, never in the nonce loop.
inline double hitProbability(const uint8_t target[32]){
  double n=0;
  for(unsigned i=0;i<32;++i)n=ldexp(n,8)+target[i];
  return ldexp(n+1,-256);
}
struct PoolTrial {
  uint64_t cursor=0;
  double exposure=0,probability=0;
  uint32_t jobs=0,drops=0,firstFound=0,firstSent=0,firstStale=0,firstTimeout=0;
  uint8_t disconnect=0,reject=0;
  void sample(uint64_t hashes){
    exposure+=double(hashes-cursor)*probability;
    cursor=hashes;
  }
  void job(uint64_t hashes,const uint8_t target[32]){
    sample(hashes);probability=hitProbability(target);++jobs;
  }
  void stop(uint64_t hashes){sample(hashes);probability=0;}
};
struct DiffTrial {
  // Share IDs wrap before this ID. One explicit experiment per connection.
  static constexpr uint32_t id=2000000000U;
  bool sent=false,announced=false;
  unsigned reply=0;
  double applied=0;
  void announcedByPool(){if(sent)announced=true;}
  void onJob(double wire){
    if(announced){applied=wire;announced=false;}
  }
  bool allowed(unsigned profile,uint32_t wanted,uint32_t current,bool live)const{
    return !sent&&live&&wanted&&wanted==current&&usesHooTarget(profile);
  }
};
