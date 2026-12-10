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
 std::puts("Stratum recovery window PASS");
}
