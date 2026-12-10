#pragma once
#include <stdint.h>
// A recent matched response indicates the connection has delivered some
// submit replies. Never extend the initial handshake or silence guard.
// Unsigned subtraction is safe across millis wrap for these short windows.
static inline bool pepewRecentAck(uint32_t now,uint32_t lastAck,uint32_t sessionStart){
  return lastAck!=0 && uint32_t(lastAck-sessionStart)<0x80000000U &&
         uint32_t(now-lastAck)<45000U;
}
