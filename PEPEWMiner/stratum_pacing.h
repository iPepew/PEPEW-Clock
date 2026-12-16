#pragma once
#include <stdint.h>
// Same-route outcome batches survive reconnects. A silent socket is evidence
// of a stall, not proof of rate limiting. Recovery uses a bounded probe rate.
struct PepewAutoPace {
  static constexpr uint8_t MAX_WINDOW=8;
  static constexpr uint32_t MIN_GAP=500;
  static constexpr uint32_t START_GAP=1200;
  static constexpr uint32_t NORMAL_BACKOFF_CAP=2500;
  // Silence alone does not establish a pool rate limit. Retry at the
  // conservative baseline instead of locking into the explicit limit mode.
  static constexpr uint32_t SILENCE_GAP=START_GAP;
  static constexpr uint8_t SILENCE_WINDOW=2;
  static constexpr uint8_t OUTCOMES=12;
  static constexpr uint8_t RECOVERY_ACKS=24;
  uint8_t window=4,observed=0,accepted=0,missed=0,rejected=0,slow=0,pressure=0;
  // Reserved for an explicit pool rate-limit reply, not a silent socket.
  bool recovering=false;
  uint8_t recoverySuccess=0;
  void clearFeedback(){observed=accepted=missed=rejected=slow=pressure=0;}
  void reset(){window=4;recovering=false;recoverySuccess=0;clearFeedback();}
  // Retain outcome batches and route-specific backoff across sessions.
  // A new connection is not proof of recovery; require ACKs in one session.
  void sessionReset(){recoverySuccess=0;}
  void interruptRecovery(){recoverySuccess=0;}
  void feedback(uint32_t &gap,bool backlog,uint8_t outcome,uint32_t latency){
    ++observed;
    if(outcome==0){++accepted;if(latency>1500U)++slow;}
    else if(outcome==1)++missed;
    else ++rejected;
    if(backlog)++pressure;
    if(recovering){
      if(outcome==0){
        if(++recoverySuccess>=RECOVERY_ACKS){recovering=false;recoverySuccess=0;window=2;clearFeedback();return;}
      }else recoverySuccess=0;
    }
    if(observed<OUTCOMES)return;
    if(!recovering&&accepted==OUTCOMES&&slow<=3&&pressure>=4){
      if(window<MAX_WINDOW)++window;
      if(gap>MIN_GAP)gap=gap>MIN_GAP+200U?gap-200U:MIN_GAP;
    }else if(!recovering&&(accepted<=3||missed>=8||rejected>=4||slow>=6)){
      if(window>2)--window;
      if(gap<NORMAL_BACKOFF_CAP){
        const uint32_t raised=gap+400U;
        gap=raised<NORMAL_BACKOFF_CAP?raised:NORMAL_BACKOFF_CAP;
      }
    }
    clearFeedback();
  }
  void positive(uint32_t &gap,bool backlog,uint32_t latency){feedback(gap,backlog,0,latency);}
  void timeout(uint32_t &gap,bool backlog){feedback(gap,backlog,1,0);}
  void reject(uint32_t &gap,bool backlog){feedback(gap,backlog,2,0);}
  void limited(uint32_t &gap,uint32_t ceiling){clearFeedback();window=1;gap=ceiling;recovering=true;recoverySuccess=0;}
  void stalled(uint32_t &gap){
    recoverySuccess=0;clearFeedback();
    if(recovering){window=1;return;} // honor explicit pool limit across reconnects
    window=SILENCE_WINDOW;gap=SILENCE_GAP;
  }
};
inline bool pepewRateLimitText(const char *s){
  if(!s)return false;
  const char *patterns[]={"rate limit","rate-limit","too many request","too many share","throttl","submit limit"};
  for(const char *p:patterns){
    for(const char *q=s;*q;++q){
      const char *a=q,*b=p;
      while(*a&&*b){char c=*a;if(c>='A'&&c<='Z')c=char(c+('a'-'A'));if(c!=*b)break;++a;++b;}
      if(!*b)return true;
    }
  }
  return false;
}
