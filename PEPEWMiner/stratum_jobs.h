#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
// Only the networking loop owns these registries. Workers pass generation+nonce.
// No allocations, no reuse of an old job ID with different submission metadata.
struct PepewSubmitJob {
  uint32_t generation;
  double wireDiff;
  char id[129], extra2[33], ntime[9];
  uint8_t header[76],target[32];
  bool valid;
};
enum PepewStaleReason : uint8_t { STALE_UNKNOWN=0, STALE_CLEAN, STALE_SESSION, STALE_EVICTED, STALE_REUSED, STALE_INVALID, STALE_REASON_COUNT };
class PepewJobLedger {
  static constexpr size_t N=8;
  PepewSubmitJob slots[N]={};
  size_t next=0;
  // Bounded tombstones distinguish why queued work became invalid.
  struct Tombstone {uint32_t generation;PepewStaleReason reason;};
  static constexpr size_t T=128;
  Tombstone dead[T]={};size_t deadNext=0;
  void invalidate(PepewSubmitJob &j,PepewStaleReason why){
    if(!j.valid)return;
    dead[deadNext]={j.generation,why};deadNext=(deadNext+1)%T;j.valid=false;
  }
 public:
  void clear(PepewStaleReason why=STALE_SESSION){for(auto &j:slots)invalidate(j,why);next=0;}
  PepewStaleReason reason(uint32_t generation)const{
    for(size_t n=0;n<T;++n){const auto &d=dead[(deadNext+T-1-n)%T];if(d.reason!=STALE_UNKNOWN&&d.generation==generation)return d.reason;}
    return STALE_UNKNOWN;
  }
  bool put(uint32_t generation,const char *id,const char *extra2,const char *ntime,double diff,bool clean,const uint8_t *header=nullptr,const uint8_t *target=nullptr){
    if(!id||!extra2||!ntime||!id[0]||strlen(id)>128||strlen(extra2)>32||strlen(ntime)!=8||!(diff>0))return false;
    if(clean)clear(STALE_CLEAN);
    // A reused job ID can refer to a different header/target; do not submit old work.
    for(auto &j:slots)if(j.valid && (j.generation==generation || strcmp(j.id,id)==0))invalidate(j,STALE_REUSED);
    auto &j=slots[next];next=(next+1)%N;invalidate(j,STALE_EVICTED);
    j.generation=generation;j.wireDiff=diff;
    strcpy(j.id,id);strcpy(j.extra2,extra2);strcpy(j.ntime,ntime);
    if(header)memcpy(j.header,header,76);else memset(j.header,0,76);
    if(target)memcpy(j.target,target,32);else memset(j.target,0,32);
    j.valid=true;return true;
  }
  const PepewSubmitJob *find(uint32_t generation)const{
    for(const auto &j:slots)if(j.valid&&j.generation==generation)return &j;
    return nullptr;
  }
};
struct PepewLateAck {uint32_t id,sentAt,expiredAt;double wireDiff;uint8_t core;uint32_t generation,trace;};
class PepewLateLedger {
  static constexpr size_t N=32;
  PepewLateAck slots[N]={};
  size_t next=0;
 public:
  void clear(){for(auto &s:slots)s.id=0;next=0;}
  void add(uint32_t id,uint32_t sent,uint32_t now,double diff,uint8_t core=1,uint32_t generation=0,uint32_t trace=0){
    slots[next]={id,sent,now,diff,core,generation,trace};next=(next+1)%N;
  }
  bool take(uint32_t id,uint32_t now,PepewLateAck &out){
    if(!id)return false;
    for(auto &s:slots)if(s.id==id){
      out=s;s.id=0;return uint32_t(now-out.expiredAt)<=60000U;
    }
    return false;
  }
  bool contains(uint32_t id,uint32_t now)const{
    for(const auto &s:slots)if(s.id==id&&id&&uint32_t(now-s.expiredAt)<=60000U)return true;
    return false;
  }
};
