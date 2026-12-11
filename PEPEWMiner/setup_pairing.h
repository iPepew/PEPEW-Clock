#pragma once
#include <stdint.h>
// The setup loop is the sole owner; the browser challenge is stored separately.
// A short fresh button press approves one pending request, never the initial hold.
struct PepewSetupPairing {
  uint32_t began=0,peer=0;
  bool pending=false,approved=false;
  void clear(){began=peer=0;pending=approved=false;}
  void begin(uint32_t now,uint32_t ip){began=now;peer=ip;pending=true;approved=false;}
  bool live(uint32_t now)const{return pending&&uint32_t(now-began)<90000U;}
  bool confirm(uint32_t now,uint32_t duration,bool initialHold,unsigned stations){
    if(!live(now)||approved||initialHold||stations!=1||duration<50U||duration>=1000U)return false;
    approved=true;return true;
  }
  bool claim(uint32_t now,uint32_t ip,bool tokenMatches,bool csrfMatches)const{
    return live(now)&&approved&&peer==ip&&tokenMatches&&csrfMatches;
  }
};
