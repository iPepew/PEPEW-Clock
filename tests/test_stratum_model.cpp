// Synthetic replay only. No pool or ESP32 I/O; no prediction of live acceptance.
#include "../PEPEWMiner/stratum_pacing.h"
#include "../PEPEWMiner/stratum_metrics.h"
#include <cassert>
#include <cstdio>
#include <deque>
#include <vector>
struct Reply{uint32_t due;bool missed,reject;};
struct Result{uint32_t found=0,sent=0,accepted=0,stale=0,timeout=0,rejected=0;};
Result simulate(bool automatic){
 Result r;PepewAutoPace p;uint32_t gap=automatic?1200:5000,lastSend=0,nextFound=0,nextJob=19330;
 std::deque<uint32_t> queue;std::vector<Reply> outstanding;
 for(uint32_t now=0;now<3600000;now+=10){
   if(now>=nextJob){r.stale+=queue.size();queue.clear();nextJob+=19330;}
   if(now>=nextFound){++r.found;queue.push_back(now);nextFound+=1212;}
   for(size_t i=0;i<outstanding.size();){
     const Reply reply=outstanding[i];
     if(now<reply.due){++i;continue;}
     if(reply.missed){++r.timeout;if(automatic)p.timeout(gap,!queue.empty());}
     else if(reply.reject){++r.rejected;if(automatic)p.reject(gap,!queue.empty());}
     else{++r.accepted;if(automatic)p.positive(gap,!queue.empty(),640);}
     outstanding.erase(outstanding.begin()+i);
   }
   if(!queue.empty()&&outstanding.size()<(automatic?p.window:2)&&(!r.sent||now-lastSend>=gap)){
     queue.pop_front();++r.sent;lastSend=now;
     const bool miss=r.sent%5==0,reject=!miss&&r.sent%53==0;
     outstanding.push_back({now+(miss?9000U:640U),miss,reject});
   }
   assert(outstanding.size()<=8);assert(gap>=500&&gap<=5000);
 }
 assert(r.found==r.sent+r.stale+queue.size());
 assert(r.sent==r.accepted+r.rejected+r.timeout+outstanding.size());
 return r;
}
int main(){
 const Result old=simulate(false),next=simulate(true);
 printf("Synthetic 1h replay fixed gap: found=%u sent=%u accepted=%u stale=%u\\n",old.found,old.sent,old.accepted,old.stale);
 printf("Synthetic 1h replay AUTO: found=%u sent=%u accepted=%u stale=%u\\n",next.found,next.sent,next.accepted,next.stale);
 assert(next.accepted>old.accepted*2);assert(next.stale<old.stale/2);
 PepewAckHistogram h;assert(h.percentileUpper(95)==0);
 for(unsigned i=0;i<95;++i)h.record(640);
 for(unsigned i=0;i<4;++i)h.record(1100);h.record(12000);
 assert(h.minMs()==640&&h.maxMs()==12000&&h.percentileUpper(95)==750&&h.percentileUpper(99)==1500);
 assert(pepewClassifyReject(21,"job not found")==POOL_REJECT_STALE);
 assert(pepewClassifyReject(20,"Too Many Shares")==POOL_REJECT_RATE_LIMIT);
 assert(pepewClassifyReject(22,nullptr)==POOL_REJECT_DUPLICATE);
 puts("Synthetic replay and bounded Stratum metrics PASS; not live throughput");
}
