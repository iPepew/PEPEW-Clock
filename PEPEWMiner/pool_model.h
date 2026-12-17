#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

// The Lab target and the ccminer HooHash target use distinct diff1 bases.
// A profile is a local hypothesis, never evidence of server-side credit.
inline bool usesHooTarget(unsigned profile) {return profile>=1 && profile<=3;}
inline void encodeThreshold(double value,uint8_t out[32]){
  if(value>=ldexp(1.0,256)){memset(out,255,32);return;}
  if(!(value>0)){memset(out,0,32);return;}
  for(int i=0;i<32;++i){
    const int shift=248-i*8;
    out[i]=uint8_t(ldexp(value,-shift));
    value-=ldexp(double(out[i]),shift);
  }
}
inline double blockDifficulty(uint32_t bits){
  unsigned exp=bits>>24, mant=bits&0x7fffff;
  if((bits&0x800000)||!mant||exp<3||exp>33||(exp==33&&mant>65535))return 0;
  return ldexp(65535.0/double(mant),8*(29-int(exp)));
}
inline void includeBlockThreshold(uint32_t bits,uint8_t out[32]){
  if(!blockDifficulty(bits))return;
  uint8_t block[32];
  encodeThreshold(ldexp(double(bits&0x7fffff),8*(int(bits>>24)-3)),block);
  if(memcmp(block,out,32)>0)memcpy(out,block,32);
}
struct VisitWork {
  uint64_t start=0,last=0;
  double sum=0;
  uint32_t bits=0,code=0;
  uint8_t failures=0;
  void begin(uint64_t t){start=t;last=0;sum=0;bits=code=failures=0;}
  void credit(uint64_t t,double wire){
    if(!(wire>0)||!isfinite(wire))return;
    sum+=wire;last=t;failures=0;
  }
  void reject(uint32_t error){code=error;if(failures<255)++failures;}
  double modelHps(uint64_t t)const{
    return t>start?sum*65536.0/double(t-start):0;
  }
};
