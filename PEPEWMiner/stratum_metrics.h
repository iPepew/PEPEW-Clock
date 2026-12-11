#pragma once
#include <stdint.h>
#include "stratum_pacing.h"
// Bounded, cumulative histogram; no sorting or allocation on ACK path.
class PepewAckHistogram {
  uint32_t buckets[12]={};
  uint32_t count=0,minValue=0,maxValue=0;
  static uint32_t limit(unsigned i){
    const uint32_t limits[]={100,200,300,500,750,1000,1500,2500,5000,9000,15000};
    return i<11?limits[i]:0xffffffffU;
  }
 public:
  void record(uint32_t value){
    if(!count||value<minValue)minValue=value;
    if(value>maxValue)maxValue=value;
    ++count;unsigned i=0;while(i<11&&value>limit(i))++i;++buckets[i];
  }
  uint32_t minMs()const{return count?minValue:0;}
  uint32_t maxMs()const{return count?maxValue:0;}
  uint32_t percentileUpper(uint8_t p)const{
    if(!count)return 0;
    uint64_t rank=(uint64_t(count)*p+99)/100,seen=0;
    for(unsigned i=0;i<12;++i){seen+=buckets[i];if(seen>=rank)return limit(i)<maxValue?limit(i):maxValue;}
    return maxValue;
  }
};
inline bool pepewContainsText(const char *s,const char *p){
  if(!s||!p||!*p)return false;
  for(const char *q=s;*q;++q){
    const char *a=q,*b=p;
    while(*a&&*b){char c=*a;if(c>='A'&&c<='Z')c=char(c+('a'-'A'));if(c!=*b)break;++a;++b;}
    if(!*b)return true;
  }
  return false;
}
enum PepewReject : uint8_t { POOL_REJECT_OTHER,POOL_REJECT_STALE,POOL_REJECT_DUPLICATE,POOL_REJECT_LOW_DIFF,POOL_REJECT_RATE_LIMIT,POOL_REJECT_COUNT };
inline PepewReject pepewClassifyReject(int code,const char *s){
  if(pepewRateLimitText(s))return POOL_REJECT_RATE_LIMIT;
  // Conventional Stratum v1 codes and explicit text; pool-specific meanings may differ.
  if(code==21||pepewContainsText(s,"stale")||pepewContainsText(s,"job not found"))return POOL_REJECT_STALE;
  if(code==22||pepewContainsText(s,"duplicate"))return POOL_REJECT_DUPLICATE;
  if(code==23||pepewContainsText(s,"low difficulty"))return POOL_REJECT_LOW_DIFF;
  return POOL_REJECT_OTHER;
}
