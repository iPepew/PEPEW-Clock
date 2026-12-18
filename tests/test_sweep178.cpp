#include "../PEPEWMiner/pool_sweep178.h"
#include <cassert>
#include <cstdio>
int main(){
 PepewPoolSweep s;assert(!s.running());
 s.start(0xfffffff0U);assert(s.running()&&s.index==0&&s.remaining(0xfffffff0U)==3600);
 assert(!s.due(uint32_t(0xfffffff0U+3599999U)));assert(s.due(uint32_t(0xfffffff0U+3600000U)));
 assert(s.advance(1)&&s.index==1&&s.remaining(1)==3600);
 assert(s.advance(3)&&s.index==2&&s.remaining(3)==3600);assert(s.advance(5)&&s.index==3&&s.remaining(5)==3600);assert(!s.advance(7)&&s.state==s.COMPLETE);
 s.start(20);s.cancel();assert(!s.running()&&s.state==s.CANCELLED);
 puts("Explicit pool sweep state/wrap/time windows PASS");
}
