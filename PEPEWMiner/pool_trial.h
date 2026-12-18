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
  uint32_t counterResets=0;
  // A reset is a discontinuity, not 2^64 hashes of evidence.
  double zeroShareProbability() const {return exp(-exposure);}
  double anyShareProbability() const {return -expm1(-exposure);}
  void sample(uint64_t hashes){
    if(hashes<cursor){++counterResets;cursor=hashes;return;}
    exposure+=double(hashes-cursor)*probability;
    cursor=hashes;
  }
  void job(uint64_t hashes,const uint8_t target[32]){
    sample(hashes);probability=hitProbability(target);++jobs;
  }
  void stop(uint64_t hashes){sample(hashes);probability=0;}
};
struct DiffTrial {
  static constexpr uint32_t id=2000000000U;
  // reply: pending/no request=0, ACK=1, decline=2, other=3, timeout=4.
  // observed: no new job=0, matches=1, different=2, unchanged=3.
  bool sent=false,announced=false;
  unsigned reply=0,observed=0;
  uint32_t sentAt=0;
  double requested=0,baseline=0,applied=0;
  void begin(uint32_t now,double current,double wanted){
    sent=true;sentAt=now;baseline=current;requested=wanted;
  }
  void tick(uint32_t now){if(sent&&!reply&&uint32_t(now-sentAt)>=30000U)reply=4;}
  void announcedByPool(){if(sent)announced=true;}
  void onJob(double wire){
    if(!sent)return;
    applied=wire;
    if(fabs(wire-requested)<=fmax(1e-12,requested*1e-6))observed=1;
    else if(fabs(wire-baseline)<=fmax(1e-12,baseline*1e-6))observed=3;
    else observed=2;
    announced=false;
  }
  bool allowed(unsigned profile,uint32_t wanted,uint32_t current,bool live)const{
    return !sent&&live&&wanted&&wanted==current&&usesHooTarget(profile);
  }
};
