#pragma once
#include <stdint.h>
#include <string.h>

// Raw PoW material only. No pool usernames, coinbase, login or Wi-Fi data.
struct WorkProbe {
  uint8_t bytes[144]; // header80 (LE nonce), digest32 BE, effective threshold32 BE
  uint32_t generation;
  void capture(uint32_t gen,const uint8_t *header,uint32_t nonce,
               const uint8_t *digest,const uint8_t *target){
    generation=gen;memcpy(bytes,header,76);
    for(unsigned i=0;i<4;i++)bytes[76+i]=uint8_t(nonce>>(8*i));
    memcpy(bytes+80,digest,32);memcpy(bytes+112,target,32);
  }
  void hex(char out[289])const{
    const char digits[]="0123456789abcdef";
    if(!generation){out[0]=0;return;}
    for(unsigned i=0;i<144;i++){out[i*2]=digits[bytes[i]>>4];out[i*2+1]=digits[bytes[i]&15];}
    out[288]=0;
  }
};
