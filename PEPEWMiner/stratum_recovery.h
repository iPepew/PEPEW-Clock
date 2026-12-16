#pragma once
#include <stdint.h>
// A recent matched response indicates the connection has delivered some
// submit replies. Never extend the initial handshake or silence guard.
// Unsigned subtraction is safe across millis wrap for these short windows.
static inline bool pepewRecentAck(uint32_t now,uint32_t lastAck,uint32_t sessionStart){
  return lastAck!=0 && uint32_t(lastAck-sessionStart)<0x80000000U &&
         uint32_t(now-lastAck)<45000U;
}

// AUTO requires sustained absence of matched replies as well as expired sends.
static inline bool pepewAutoAckStalled(uint32_t now,uint32_t firstSubmit,uint32_t lastAck,uint32_t consecutive){
  if(!firstSubmit || consecutive<8U)return false;
  const uint32_t anchor=lastAck?lastAck:firstSubmit;
  return uint32_t(now-anchor)>=90000U;
}

// Controlled fallback experiment: only natural ACK-silent reconnects at the
// same baseline pacing profile count. No forced reconnect of a healthy socket.
struct PepewRxProbe {
  bool preferDirect=true;
  uint8_t cappedStalls=0,positiveRun=0;
  void sessionReset(){positiveRun=0;}
  void interrupt(){positiveRun=0;}
  void positive(){
    if(positiveRun<24)++positiveRun;
    if(positiveRun>=24)cappedStalls=0;
  }
  bool silent(bool capped){
    positiveRun=0;
    if(!capped){cappedStalls=0;return false;}
    if(++cappedStalls<2)return false;
    cappedStalls=0;preferDirect=!preferDirect;return true;
  }
};
