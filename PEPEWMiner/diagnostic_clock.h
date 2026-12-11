#pragma once
#include <stdint.h>
// One phase-locked deadline for live sampling, tolerant of millis rollover.
struct PepewSampleClock {
 uint32_t due=0;uint8_t mode=255;uint8_t ecoPhase=0;
 bool tick(uint32_t now,uint8_t nextMode,uint32_t interval,uint32_t &missed,bool &ecoDue){
  missed=0;ecoDue=false;
  if(mode!=nextMode){mode=nextMode;due=now;ecoPhase=0;}
  if(int32_t(now-due)<0)return false;
  const uint32_t steps=(now-due)/interval+1;
  due+=steps*interval;missed=steps-1;
  ecoDue=(ecoPhase==0||steps>=(6U-ecoPhase+1U));
  ecoPhase=uint8_t((uint32_t(ecoPhase)+steps)%6U);
  return true;
 }
};
