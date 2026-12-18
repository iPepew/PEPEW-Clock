#pragma once
#include <stdint.h>
#include <string.h>
// Declared before Arduino auto-generated sketch prototypes.
struct ShareCandidate { uint32_t generation; uint32_t nonce; uint32_t foundAt; uint8_t core,route; uint32_t visit,session,trace; uint8_t digest[32]; };
inline bool pepewSameVisitSession(const ShareCandidate &c,uint32_t visit,uint32_t session){return c.visit==visit&&c.session==session;}
// Experiment only: one active Stratum session, no cross-pool replay.
struct PepewPoolFailover {
  static constexpr uint32_t RETURN_MS=20UL*60UL*1000UL;
  bool enabled=false;
  uint8_t route=0;
  uint32_t switches=0, selectedAt=0;
  void configure(const char *host,uint16_t port){
    enabled=host&&strcmp(host,"pool.pepepow.net")==0&&port==39333;
  }
  bool select(uint8_t next,uint32_t now){
    if(!enabled||next>1||route==next)return false;
    route=next;selectedAt=now;++switches;return true;
  }
  bool due(uint32_t now)const{return enabled&&route==1&&uint32_t(now-selectedAt)>=RETURN_MS;}
  static bool networkFailure(const char *s){
    const char *reasons[]={"Pool unreachable","Pool reconnect","Stratum handshake/job timeout",
      "Stratum silent after share ACK timeout","Stratum sustained ACK stall",
      "Repeated Stratum share ACK timeouts; reconnect","Stratum submit TX failed",
      "Stratum subscribe TX failed","Stratum authorize TX failed"};
    for(const char *r:reasons)if(strcmp(s,r)==0)return true;
    return false;
  }
};
