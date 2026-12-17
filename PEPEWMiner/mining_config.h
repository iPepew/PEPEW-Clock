#pragma once
#include <stdint.h>
#include <string.h>
#include "network_guard.h"
// Single NVS record; legacy settings are retained for signed firmware rollback.
struct PepewMiningConfig {
  uint32_t magic;
  uint16_t port;
  char wallet[81],worker[25],host[81],password[129];
};
static constexpr uint32_t PEPEW_CONFIG_MAGIC=0x504d4331U;
inline bool pepewMiningConfigValid(const PepewMiningConfig &c){
  if(c.magic!=PEPEW_CONFIG_MAGIC||!c.port||
     !memchr(c.wallet,0,sizeof(c.wallet))||!memchr(c.worker,0,sizeof(c.worker))||
     !memchr(c.host,0,sizeof(c.host))||!memchr(c.password,0,sizeof(c.password)))return false;
  const size_t w=strlen(c.wallet);
  return w>=20&&w<=80&&strspn(c.wallet,"123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz")==w&&
    c.worker[0]&&pepewSafeIdentifier(c.worker,strlen(c.worker))&&c.host[0]&&
    pepewSafeHostname(c.host,strlen(c.host))&&c.password[0]&&
    pepewPrintable(c.password,strlen(c.password))&&!strstr(c.password,"m=solo");
}
struct PepewPoolPreset {const char *name,*host;uint16_t port;const char *password;};
static constexpr PepewPoolPreset PEPEW_POOLS[]={
 {"Edison Lab","pool.pepepow.net",39333,"x"},
 {"Foztor","stratum-eu.pepepow.foztor.net",13232,"x"},
 {"Bowserlab","bowserlab.ddns.net",9912,"x"},
 {"Zpool","hoohash-pepew.sea.mine.zpool.ca",8335,"c=PEPEW,zap=PEPEW"}
};
inline int pepewPresetIndex(const char *host,uint16_t port){
 for(int i=0;i<4;i++)if(port==PEPEW_POOLS[i].port&&!strcmp(host,PEPEW_POOLS[i].host))return i;
 return 4;
}

// Keep the 1.7.5 EU target for stored/manual endpoints without listing a second preset.
inline int pepewWorkProfile(const char *host,uint16_t port){
 if(port==8335&&!strcmp(host,"hoohash-pepew.eu.mine.zpool.ca"))return 3;
 return pepewPresetIndex(host,port);
}
inline const char *pepewPoolLabel(unsigned id){
  return id==0?"Edison":id<4?PEPEW_POOLS[id].name:"Custom Pool";
}
struct PoolVisit {
  uint32_t firstA=0,firstR=0,number=0;
  void begin(uint32_t a,uint32_t r){firstA=a;firstR=r;++number;}
  uint32_t acceptedSince(uint32_t a)const{return a-firstA;}
  uint32_t rejectedSince(uint32_t r)const{return r-firstR;}
};
