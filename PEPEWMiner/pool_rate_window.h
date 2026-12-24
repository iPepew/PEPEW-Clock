#pragma once
#include <stdint.h>
#include <math.h>
// Single Stratum/control loop; monotonic seconds. Pool-equivalent work, not physical HooHash.
class PoolRateWindow {
  static constexpr unsigned SECONDS=300;
  struct Bucket { uint64_t second; double wire; };
  Bucket buckets[SECONDS]={};
public:
  void clear(){for(auto &b:buckets)b=Bucket{};}
  void credit(uint64_t second,double wire) {
    if(!isfinite(wire) || wire<=0.0) return;
    Bucket &b=buckets[second%SECONDS];
    if(b.second!=second) {b.second=second;b.wire=0.0;}
    b.wire+=wire;
  }
  double mhs(uint64_t now, unsigned seconds=SECONDS) const {
    if(seconds==0 || seconds>SECONDS) return 0.0;
    double work=0.0;
    for(const auto &b:buckets)
      if(b.second<=now && now-b.second<seconds) work+=b.wire;
    return work*65536.0/(double(seconds)*1000000.0);
  }
};
