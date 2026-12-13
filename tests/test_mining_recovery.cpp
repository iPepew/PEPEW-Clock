#include "../PEPEWMiner/mining_recovery.h"
#include <cassert>
#include <cstdio>
int main(){
 PepewRejectGuard g;for(unsigned i=1;i<=4;++i){assert(g.outcome(true)==i);assert(!g.tripped);}
 assert(g.outcome(true)==5&&g.tripped);assert(g.outcome(false)==5);
 g.reset();assert(g.outcome(true)==1);assert(g.outcome(false)==0);assert(g.outcome(true)==1);
 assert(!pepewUsePoolEstimate(false,true,123,300000));
 assert(!pepewUsePoolEstimate(true,false,123,300000));
 assert(!pepewUsePoolEstimate(true,true,0,299999));
 assert(pepewUsePoolEstimate(true,true,0,300000));
 assert(pepewUsePoolEstimate(true,true,1,1000));
 assert(!pepewUsePoolEstimate(true,true,NAN,300000));
 puts("Mining recovery guard and display policy PASS");
}
