#pragma once
#include <stdint.h>

// Learn only from actual silent timeouts on the current Edison visit.
// Never close a socket merely because the observed count is ten.
struct SessionGuard {
  uint8_t repeats=0;
  bool warned=false, crossed=false;
  unsigned cycles=0;
  // One slower single-flight trial per four connections after repeated stalls.
  bool probe()const{return repeats>=2 && !crossed && cycles%4==3;}
  uint32_t grace()const{return probe()?18000U:10000U;}
  void connected(){++cycles;warned=crossed=false;}
  void frame(uint32_t count){
    if(count>10){crossed=true;repeats=0;}
  }
  void silent(uint32_t count){
    if(!crossed && count==10){if(repeats<2)++repeats;}
    else repeats=0;
  }
  bool cautious(uint32_t count)const{
    return !crossed && repeats>=2 && count>=9 && count<=10;
  }
  bool recover(uint32_t count,uint32_t expired,uint32_t pending,uint32_t quietMs)const{
    return cautious(count)&&count==10&&expired&&pending==0&&quietMs>=grace();
  }
  bool warn(uint32_t quietMs){
    if(quietMs<90000){warned=false;return false;}
    if(warned)return false;
    warned=true;return true;
  }
  static bool idle(uint32_t quietMs,bool zpool,bool keepalive){
    return quietMs>=(zpool&&keepalive?240000U:180000U);
  }
};
