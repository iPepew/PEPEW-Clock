#include "../PEPEWMiner/stratum_recovery.h"
#include <cassert>
#include <cstdio>
int main(){
 assert(!pepewRecentAck(100000,0,50000));
 assert(pepewRecentAck(100000,90000,50000));
 assert(pepewRecentAck(100000,55001,50000));
 assert(!pepewRecentAck(100000,55000,50000));
 assert(!pepewRecentAck(100000,49000,50000));
 assert(pepewRecentAck(1000,0xfffffff0U,0xfffff000U));
 assert(!pepewAutoAckStalled(100000,1000,70000,8));
 assert(!pepewAutoAckStalled(100000,1000,0,7));
 assert(pepewAutoAckStalled(91000,1000,0,8));
 assert(!pepewAutoAckStalled(90999,1000,0,8));
 assert(!pepewAutoAckStalled(100000,0,0,20));
 assert(pepewAutoAckStalled(100000,0xfffff000U,0xfffffff0U,8));
 PepewRxProbe probe;
 assert(probe.preferDirect&&!probe.silent(false));
 assert(!probe.silent(true)&&probe.preferDirect);
 probe.sessionReset();
 for(int i=0;i<9;++i)probe.positive();
 probe.interrupt();assert(probe.silent(true)&&!probe.preferDirect);
 // At equal pacing, two failures on legacy return to direct.
 assert(!probe.silent(true));assert(probe.silent(true)&&probe.preferDirect);
 assert(!probe.silent(true));
 for(int i=0;i<24;++i)probe.positive();
 assert(probe.cappedStalls==0&&!probe.silent(true)&&probe.preferDirect);
 assert(!probe.silent(false)&&probe.cappedStalls==0);
 std::puts("Stratum manual and sustained AUTO recovery and RX probe PASS");
}
