#include "../PEPEWMiner/stratum_pacing.h"
#include <cassert>
#include <cstdio>
int main(){
  PepewAutoPace p;uint32_t gap=1200;
  // Field-shaped sessions: eight ACKs plus two NOTIFYs, then silence.
  // NOTIFY is not a share outcome. One timed-out request is enough for the
  // normal silence recovery; the fast path may see two.
  for(int i=0;i<8;++i)p.positive(gap,true,650);
  p.timeout(gap,true);p.timeout(gap,true);
  assert(p.observed==10&&gap==1200);
  p.stalled(gap);p.sessionReset();
  assert(p.observed==10&&gap==2500&&p.window==1&&p.recovering);
  for(int i=0;i<8;++i)p.positive(gap,true,650);
  assert(p.recovering&&gap==2500&&p.window==1);
  p.timeout(gap,true);p.stalled(gap);p.sessionReset();
  assert(p.recovering&&gap==5000&&p.window==1);
  for(int s=0;s<32;++s){
    for(int i=0;i<9;++i)p.positive(gap,true,650);
    p.timeout(gap,true);p.stalled(gap);p.sessionReset();
    assert(p.recovering&&gap==5000&&p.window==1);
  }
  // Recovery must not be inferred from repeated short connections.
  for(int i=0;i<23;++i)p.positive(gap,true,650);
  p.interruptRecovery();assert(p.recovering&&p.recoverySuccess==0);
  for(int i=0;i<23;++i)p.positive(gap,true,650);
  assert(p.recovering&&gap==5000);
  p.positive(gap,true,650);
  assert(!p.recovering&&p.window==2&&gap==5000);
  for(int i=0;i<12;++i)p.positive(gap,true,650);
  assert(gap==4800&&p.window==3);
  p.limited(gap,5000);assert(p.recovering&&gap==5000&&p.window==1);
  p.reset();assert(!p.recovering&&p.window==4&&p.observed==0);
  puts("v1.7.1 short-session pacing replay PASS; no live-pool claim");
}
