#include "../PEPEWMiner/stratum_pacing.h"
#include <cassert>
#include <cstdio>
int main(){
  PepewAutoPace p;uint32_t gap=1200;
  // Replay short sessions from v1.7.1 logs. Seven ACKs plus three NOTIFYs
  // (or eight ACKs plus two NOTIFYs), followed by two missing replies.
  for(int s=0;s<1420;++s){
    for(int i=0;i<7+(s%2);++i)p.positive(gap,true,650);
    p.timeout(gap,true);p.timeout(gap,true);
    p.stalled(gap);p.sessionReset();
    assert(!p.recovering&&gap==1200&&p.window==2);
  }
  // An actually healthy session is free to accelerate without 24 ACK gate.
  for(int i=0;i<12;++i)p.positive(gap,true,650);
  assert(gap==1000&&p.window==3&&!p.recovering);
  for(int i=0;i<36;++i)p.positive(gap,true,650);
  assert(gap==500&&p.window==6);
  p.stalled(gap);p.sessionReset();assert(gap==1200&&p.window==2);
  // An explicit server rate-limit remains a distinct protected state.
  p.limited(gap,5000);assert(p.recovering&&gap==5000&&p.window==1);
  for(int s=0;s<32;++s){
    for(int i=0;i<7;++i)p.positive(gap,true,650);
    p.timeout(gap,true);p.stalled(gap);p.sessionReset();
    assert(p.recovering&&gap==5000&&p.window==1);
  }
  for(int i=0;i<23;++i)p.positive(gap,true,650);
  p.interruptRecovery();assert(p.recovering&&p.recoverySuccess==0);
  for(int i=0;i<23;++i)p.positive(gap,true,650);
  assert(p.recovering&&gap==5000);
  p.positive(gap,true,650);
  assert(!p.recovering&&p.window==2&&gap==5000);
  for(int i=0;i<12;++i)p.positive(gap,true,650);
  assert(gap==4800&&p.window==3);
  p.stalled(gap);assert(gap==1200&&p.window==2&&!p.recovering);
  p.reset();assert(!p.recovering&&p.window==4&&p.observed==0);
  puts("v1.7.2 1420 short-session anti-lock and explicit rate-limit replay PASS");
}
