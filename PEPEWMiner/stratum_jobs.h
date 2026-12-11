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
  bool valid;
};
class PepewJobLedger {
  static constexpr size_t N=8;
  PepewSubmitJob slots[N]={};
  size_t next=0;
 public:
  void clear(){for(auto &j:slots)j.valid=false;next=0;}
  bool put(uint32_t generation,const char *id,const char *extra2,const char *ntime,double diff,bool clean){
    if(!id||!extra2||!ntime||!id[0]||strlen(id)>128||strlen(extra2)>32||strlen(ntime)!=8||!(diff>0))return false;
    if(clean)clear();
    // A reused job ID can refer to a different header/target; do not submit old work.
    for(auto &j:slots)if(j.valid && (j.generation==generation || strcmp(j.id,id)==0))j.valid=false;
    auto &j=slots[next];next=(next+1)%N;
    j.generation=generation;j.wireDiff=diff;
    strcpy(j.id,id);strcpy(j.extra2,extra2);strcpy(j.ntime,ntime);j.valid=true;return true;
  }
  const PepewSubmitJob *find(uint32_t generation)const{
    for(const auto &j:slots)if(j.valid&&j.generation==generation)return &j;
    return nullptr;
  }
};
struct PepewLateAck {uint32_t id,sentAt,expiredAt;double wireDiff;uint8_t core;};
class PepewLateLedger {
  static constexpr size_t N=32;
  PepewLateAck slots[N]={};
  size_t next=0;
 public:
  void clear(){for(auto &s:slots)s.id=0;next=0;}
  void add(uint32_t id,uint32_t sent,uint32_t now,double diff,uint8_t core=1){
    slots[next]={id,sent,now,diff,core};next=(next+1)%N;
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
