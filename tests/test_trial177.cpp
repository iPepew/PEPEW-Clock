#include "../PEPEWMiner/pool_trial.h"
#include <cassert>
#include <cstdio>
int main(){
  uint8_t t[32]={};
  assert(hitProbability(t)==ldexp(1.,-256));
  memset(t,255,32);assert(hitProbability(t)==1);
  PoolTrial a;
  encodeThreshold(ldexp(65535.,208)/(3276.8/65536.),t);
  a.job(500,t);a.sample(928585);
  assert(fabs(a.exposure-0.0043218)<0.000001);
  double prev=a.exposure;
  a.stop(928585);
  encodeThreshold(ldexp(65535.,208)/(32./65536.),t);
  a.job(930000,t);a.sample(930000+41331);
  assert(a.jobs==2&&fabs(exp(-a.exposure)-0.976257)<0.00001);
  assert(a.exposure>prev);
  includeBlockThreshold(0x207fffff,t);
  assert(hitProbability(t)>0.49&&hitProbability(t)<0.5);
  PoolTrial reset;
  memset(t,255,32);reset.job(100,t);reset.sample(105);
  assert(reset.exposure==5 && reset.counterResets==0);
  reset.sample(2);assert(reset.exposure==5 && reset.counterResets==1);
  reset.sample(4);assert(reset.exposure==7);
  assert(fabs(reset.zeroShareProbability()+reset.anyShareProbability()-1)<1e-12);
  DiffTrial d;
  for(unsigned i=0;i<5;i++)assert(d.allowed(i,3,3,true)==(i>=1&&i<=3));
  assert(!d.allowed(1,2,3,true)&&!d.allowed(1,0,0,true)&&!d.allowed(1,3,3,false));
  d.begin(100,32,0.168);d.reply=1;
  d.onJob(32);assert(d.applied==32&&d.observed==3&&!d.allowed(1,3,3,true));
  d.announcedByPool();d.onJob(4.9);assert(d.applied==4.9&&d.observed==2);
  d.announcedByPool();d.onJob(.168);assert(d.observed==1);
  DiffTrial e;e.begin(100,32,.168);e.tick(30099);assert(!e.reply);e.tick(30100);assert(e.reply==4);
  d=DiffTrial{};assert(!d.sent&&!d.applied&&!d.reply);
  // A suggestion ACK or a difficulty announcement alone must not change
  // the applied job difficulty. Only the subsequent job is authoritative.
  DiffTrial f;f.begin(100,3276.8,0.65536);f.reply=1;
  f.onJob(3276.8);assert(f.observed==3);
  f.announcedByPool();assert(f.applied==3276.8 && f.announced);
  f.onJob(327.68);assert(f.observed==2 && !f.announced);
  f.announcedByPool();f.onJob(0.65536);assert(f.observed==1);
  f=DiffTrial{};assert(!f.sent && !f.applied);
  puts("Pool trial: log 19, block threshold, stale requests and VarDiff PASS");
}
