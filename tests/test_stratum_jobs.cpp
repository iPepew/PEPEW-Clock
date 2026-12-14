#include "../PEPEWMiner/stratum_jobs.h"
#include "../PEPEWMiner/stratum_pacing.h"
#include <cassert>
#include <cstdio>
int main(){
 PepewJobLedger j;
 assert(j.put(1,"job1","00","12345678",98.304,true));
 assert(j.put(2,"job2","01","12345679",196.608,false));
 assert(j.find(1)&&j.find(2));assert(j.find(1)->wireDiff==98.304);
 assert(!strcmp(j.find(1)->extra2,"00")&&!strcmp(j.find(1)->ntime,"12345678"));
 assert(j.put(3,"job1","02","12345680",100,false));assert(!j.find(1)&&j.find(3)&&j.reason(1)==STALE_REUSED);
 assert(j.put(4,"job4","03","12345681",100,true));assert(!j.find(2)&&!j.find(3)&&j.find(4)&&j.reason(2)==STALE_CLEAN&&j.reason(3)==STALE_CLEAN);
 for(unsigned i=5;i<=12;++i){char id[16];snprintf(id,sizeof(id),"job%u",i);assert(j.put(i,id,"00","12345678",100,false));}
 assert(!j.find(4)&&j.find(12)&&j.reason(4)==STALE_EVICTED);j.clear();assert(!j.find(12)&&j.reason(12)==STALE_SESSION);
 PepewLateLedger late;PepewLateAck a;
 late.add(3,10,9011,98.304,0);assert(late.contains(3,9020));assert(late.take(3,9020,a)&&a.wireDiff==98.304&&a.core==0);assert(!late.take(3,9021,a));
 late.add(4,100,9101,100);assert(!late.take(4,69102,a));
 late.add(5,100,9101,100);late.clear();assert(!late.take(5,9200,a));
 late.add(6,0xfffff000U,0xfffffff0U,100);assert(late.take(6,100U,a));
 PepewAutoPace p;uint32_t gap=1200;
 for(unsigned i=0;i<12;i++)p.positive(gap,false,100);assert(gap==1200&&p.window==4);
 // Interleave timeouts with successes: the old consecutive-ACK algorithm stalled.
 for(unsigned batch=0;batch<6;++batch){
   for(unsigned k=0;k<3;++k){p.positive(gap,true,640);p.positive(gap,true,640);p.positive(gap,true,640);p.timeout(gap,true);}
 }
 // A 25% timeout rate must not trigger acceleration.
 assert(gap==1200&&p.window==4);
 // Clean batches with backlog still accelerate, with the original bounds.
 for(unsigned i=0;i<72;++i)p.positive(gap,true,640);
 assert(gap==500&&p.window==8);
 for(unsigned i=0;i<12;i++)p.timeout(gap,true);assert(gap==900&&p.window==7);
 for(unsigned i=0;i<120;i++)p.timeout(gap,true);assert(gap==2500&&p.window==2);
 p.limited(gap,5000);assert(gap==5000&&p.window==1&&p.recovering);
 p.sessionReset();assert(gap==5000&&p.window==1&&p.recovering);
 assert(pepewRateLimitText("Too Many Requests")&&!pepewRateLimitText("stale share"));
 p.reset();assert(p.window==4);
 puts("Stratum job retention, bounded late ACK and adaptive pacing PASS");
}
