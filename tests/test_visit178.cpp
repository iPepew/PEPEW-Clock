#include "../PEPEWMiner/pool_failover.h"
#include "../PEPEWMiner/stratum_jobs.h"
#include <cassert>
#include <cstdio>
int main(){
 ShareCandidate old[3]={{1,1,1,0,0,1,5,1,{}},{1,2,1,1,0,1,5,2,{}},{1,3,1,0,0,1,5,1,{}}};
 for(unsigned visit=2;visit<10;++visit){
   for(auto &c:old)assert(!pepewSameVisitSession(c,visit,5));
   ShareCandidate candidate={2,4,1,1,0,visit,5,3,{}};
   assert(pepewSameVisitSession(candidate,visit,5));
   assert(!pepewSameVisitSession(candidate,visit,6));
 }
 PepewLateLedger ledger;ledger.add(3,10,20,32,1,7,9);PepewLateAck ack={};
 assert(ledger.take(3,25,ack)&&ack.generation==7&&ack.trace==9);
 assert(!ledger.take(3,25,ack));
 puts("Candidate visit/session isolation identity PASS");
}
