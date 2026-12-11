#pragma once
#include <stdint.h>
// Candidate AUTO policy; bounded by a fixed maximum and explicit backoff.
// Only confirmed positive ACKs with queue pressure grow the send window.
struct PepewAutoPace {
  static constexpr uint8_t MAX_WINDOW=8;
  static constexpr uint32_t MIN_GAP=100;
  uint8_t window=2,successes=0;
  void reset(){window=2;successes=0;}
  void positive(uint32_t &gap,bool backlog,uint32_t latency){
    if(++successes<8)return;
    successes=0;
    if(!backlog || latency>1500U)return;
    if(window<MAX_WINDOW)++window;
    if(gap>MIN_GAP)gap=gap>MIN_GAP+200U?gap-200U:MIN_GAP;
  }
  void negative(uint32_t &gap,uint32_t ceiling){
    successes=0;window=window>=4?uint8_t(window/2):2;
    const uint32_t raised=gap+750U;gap=raised<ceiling?raised:ceiling;
  }
};
