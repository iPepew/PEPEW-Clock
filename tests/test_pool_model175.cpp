#include "../PEPEWMiner/pool_model.h"
#include "../PEPEWMiner/pool_trial.h"
#include <cassert>
#include <cstdio>
int main(){
 uint8_t t[32]={},lab[32]={};
 assert(!usesHooTarget(0)&&!usesHooTarget(4));
 for(int i=1;i<=3;i++)assert(usesHooTarget(i));
 encodeThreshold(ldexp(65535.0,208)/(32.0/65536.0),t);
 encodeThreshold(ldexp(65535.0,224)/(32.0/65536.0),lab);
 assert(t[0]==0&&t[1]==0&&t[2]==7&&t[3]==255&&t[4]==248);
 assert(!memcmp(t+2,lab,30));
 assert(fabs(blockDifficulty(0x1c3bbe20)-4.284978709145)<1e-10);
 assert(!blockDifficulty(0)&&!blockDifficulty(0x1c80aaaa));
 uint8_t block[32]={};
 includeBlockThreshold(0x1d00ffff,block);
 assert(block[4]==255&&block[5]==255);
 includeBlockThreshold(0x1d00ffff,t);assert(t[2]==7);
 VisitWork r;r.begin(50);r.credit(51,32);r.reject(25);r.credit(53,64);
 assert(r.modelHps(54)==96*65536.0/4&&r.failures==0&&r.code==25);
 r.begin(55);assert(r.sum==0&&r.modelHps(56)==0&&r.code==0);
 // Foztor scaling vectors: local mathematical model, not server acceptance.
 const double config[]={0.05,0.01,0.001,0.0001,0.00001};
 const double wire[]={3276.8,655.36,65.536,6.5536,0.65536};
 double previous=0;
 for(unsigned i=0;i<5;++i){
   assert(fabs(config[i]*65536.0/wire[i]-1.0)<1e-12);
   encodeThreshold(ldexp(65535.0,208)/(wire[i]/65536.0),t);
   const double p=hitProbability(t);
   assert(fabs(p*wire[i]*65536.0/(65535.0/65536.0)-1.0)<1e-10);
   assert(p>previous);previous=p;
 }
 assert(fabs(1.0/(90.0*previous)-477.22587)<0.1);
 puts("Target profiles, compact network bits and weighted ACK accounting PASS");
}
