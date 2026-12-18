#pragma once
#include <stdint.h>
#include "work_probe.h"
// Test windows are wall-time caps, NOT proof of shares or server credit.
// Explicit user start; no persist/restore side effects in this pure state.
struct PepewPoolSweep {
  enum State : uint8_t {IDLE=0,RUNNING=1,COMPLETE=2,CANCELLED=3};
  uint8_t state=IDLE,index=0;
  uint32_t began=0;
  static uint32_t windowMs(uint8_t){return 3600000U;}
  void start(uint32_t now){state=RUNNING;index=0;began=now;}
  bool running()const{return state==RUNNING;}
  bool due(uint32_t now)const{return running()&&uint32_t(now-began)>=windowMs(index);}
  bool advance(uint32_t now){
    if(!running())return false;
    if(index>=3){state=COMPLETE;return false;}
    ++index;began=now;return true;
  }
  void cancel(){if(running())state=CANCELLED;}
  uint32_t remaining(uint32_t now)const{
    if(!running()||due(now))return 0;
    return (windowMs(index)-uint32_t(now-began)+999U)/1000U;
  }
};
struct PepewPoolSweepRow{
  uint32_t duration_s,accepted,rejected,jobs,found,sent,stale,timeouts,drops;
  uint64_t hashes;
  WorkProbe best;
  uint32_t shadowChecks[2],shadowMismatches[2];
  uint64_t virtualHits[3];
  double exposure,difficulty;
  uint8_t profile,finished;
};
// state is independent of evidence: no ACK = insufficient or failure, not
// "supported"; ACK means transport accepted, not independently credited.
struct PepewPoolSweepReport{
  PepewPoolSweepRow rows[4]={};
  uint8_t state=0,index=0;
  uint32_t remaining_s=0;
};
