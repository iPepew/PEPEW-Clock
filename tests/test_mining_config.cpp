#include "../PEPEWMiner/mining_config.h"
#include <cassert>
#include <cstdio>
int main(){
 PepewMiningConfig c={};c.magic=PEPEW_CONFIG_MAGIC;c.port=39333;
 strcpy(c.wallet,"P123456789ABCDEFGHJKLMNPQRSTUVW");strcpy(c.worker,"esp32");strcpy(c.host,"pool.pepepow.net");strcpy(c.password,"x");
 assert(pepewMiningConfigValid(c));assert(pepewPresetIndex(c.host,c.port)==0);
 c.port=0;assert(!pepewMiningConfigValid(c));c.port=39333;
 strcpy(c.password,"m=solo");assert(!pepewMiningConfigValid(c));strcpy(c.password,"x");
 strcpy(c.host,"bad/path");assert(!pepewMiningConfigValid(c));strcpy(c.host,"pool.pepepow.net");
 strcpy(c.worker,"bad worker");assert(!pepewMiningConfigValid(c));strcpy(c.worker,"esp32");
 memset(c.wallet,'a',sizeof(c.wallet));assert(!pepewMiningConfigValid(c));
 assert(pepewPresetIndex("stratum-eu.pepepow.foztor.net",13232)==1);
 assert(pepewPresetIndex("custom.example.com",3333)==4);
 assert(strcmp(PEPEW_POOLS[1].name,"Foztor")==0);
 static_assert(sizeof(PEPEW_POOLS)/sizeof(PEPEW_POOLS[0])==4,"Four preset cards");
 assert(!strcmp(PEPEW_POOLS[3].name,"Zpool"));
 assert(pepewPresetIndex("hoohash-pepew.sea.mine.zpool.ca",8335)==3);
 assert(pepewPresetIndex("hoohash-pepew.eu.mine.zpool.ca",8335)==4);
 assert(pepewWorkProfile("hoohash-pepew.eu.mine.zpool.ca",8335)==3);
 assert(pepewWorkProfile("hoohash-pepew.eu.mine.zpool.ca",1234)==3);
 assert(!pepewVerifiedTcpEndpoint("hoohash-pepew.eu.mine.zpool.ca",1234));
 assert(!pepewVerifiedTcpEndpoint("stratum-eu.pepepow.foztor.net",13432));
 assert(pepewWorkProfile("stratum-eu.pepepow.foztor.net",13432)==1);
 assert(!pepewVerifiedTcpEndpoint("custom.example.com",3333));
 assert(pepewVerifiedTcpEndpoint("hoohash-pepew.sea.mine.zpool.ca",8335));
 assert(pepewZpoolHasWorker("esp32test,c=PEPEW,zap=PEPEW"));
 assert(!pepewZpoolHasWorker("c=PEPEW,zap=PEPEW"));
 PoolVisit v;
 assert(v.acceptedSince(5733)==5733);
 v.begin(5733,750);
 assert(v.acceptedSince(5733)==0 && v.rejectedSince(750)==0);
 assert(v.acceptedSince(5735)==2 && v.rejectedSince(785)==35);
 v.begin(5735,785);
 assert(v.number==2 && !v.acceptedSince(5735) && !v.rejectedSince(785));
 assert(!strcmp(pepewPoolLabel(2),"Bowserlab") && !strcmp(pepewPoolLabel(3),"Zpool"));
 assert(!strcmp(pepewPoolLabel(4),"Custom Pool"));
 puts("Mining config bounds and preset validation PASS");
}
