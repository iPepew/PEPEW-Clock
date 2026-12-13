#pragma once
#include <stdint.h>
#include <math.h>
// Session-local guard. A valid positive ACK or a different rejection breaks the streak.
struct PepewRejectGuard {
  uint8_t streak=0;
  bool tripped=false;
  void reset(){streak=0;tripped=false;}
  uint8_t outcome(bool low){
    if(tripped)return 5;
    if(!low){streak=0;return 0;}
    if(streak<5)++streak;
    if(streak>=5)tripped=true;
    return streak;
  }
};
// Never apply Edison's accounting model to an unverified pool.
inline bool pepewUsePoolEstimate(bool verified,bool live,double estimate,uint32_t window){
  return verified&&live&&isfinite(estimate)&&estimate>=0.0&&(estimate>0.0||window>=300000U);
}
