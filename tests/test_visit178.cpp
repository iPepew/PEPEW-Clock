#include "../PEPEWMiner/pool_failover.h"
#include <cassert>
#include <cstdio>
int main(){
 ShareCandidate old[3]={{1,1,1,0,0,1,5},{1,2,1,1,0,1,5},{1,3,1,0,0,1,5}};
 for(unsigned visit=2;visit<10;++visit){
   for(auto &c:old)assert(!pepewSameVisitSession(c,visit,5));
   ShareCandidate candidate={2,4,1,1,0,visit,5};
   assert(pepewSameVisitSession(candidate,visit,5));
   assert(!pepewSameVisitSession(candidate,visit,6));
 }
 puts("Candidate visit/session isolation identity PASS");
}
