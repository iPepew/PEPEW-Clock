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
 puts("Mining config bounds and preset validation PASS");
}
