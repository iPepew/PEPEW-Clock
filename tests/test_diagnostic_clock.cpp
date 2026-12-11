#include "../PEPEWMiner/diagnostic_clock.h"
#include <cassert>
#include <cstdio>
int main(){
 PepewSampleClock c;uint32_t missed;bool eco;
 assert(c.tick(0,2,10000,missed,eco)&&eco&&!missed);
 assert(!c.tick(9999,2,10000,missed,eco));
 assert(c.tick(10001,2,10000,missed,eco)&&!eco&&!missed);
 assert(c.tick(20000,2,10000,missed,eco)&&!missed);
 assert(c.tick(40000,2,10000,missed,eco)&&missed==1);
 assert(c.tick(50000,2,10000,missed,eco)&&!eco);
 assert(c.tick(60000,2,10000,missed,eco)&&eco);
 assert(c.tick(60001,3,1000,missed,eco)&&eco);
 assert(c.tick(63001,3,1000,missed,eco)&&missed==2);
 PepewSampleClock wrap;assert(wrap.tick(0xfffffff0U,2,10000,missed,eco));
 assert(!wrap.tick(100,2,10000,missed,eco));
 assert(wrap.tick(9984,2,10000,missed,eco)&&!missed);
 puts("Diagnostic phase-locked sampling and missed periods PASS");
}
