#include "../PEPEWMiner/session_guard.h"
#include <cassert>
int main(){
  SessionGuard g;
  // Replay the six ACK/NOTIFY pairs from log 16.
  unsigned replies[]={9,8,9,9,9,8}, jobs[]={1,2,1,1,1,2};
  for(unsigned i=0;i<6;i++){
    g.connected();
    unsigned n=replies[i]+jobs[i];
    g.frame(n);
    assert(g.cautious(9)==(i>=2));
    assert(!g.recover(n,0,0,30000));
    assert(!g.recover(n,1,1,11000));
    assert(!g.recover(n,1,0,9999));
    assert(g.probe()==(i==2));
    assert(g.recover(n,1,0,10000)==(i>=2 && i!=2));
    if(i==2){assert(!g.recover(n,1,0,17999));assert(g.recover(n,1,0,18000));}
    g.silent(n);
  }
  g.connected();g.frame(11);
  assert(!g.cautious(10)&&g.repeats==0);
  g.silent(10);assert(!g.repeats);
  assert(g.warn(90000)&&!g.warn(100000));
  assert(!g.warn(12)&&g.warn(100000));
  assert(!g.idle(180002,true,true)&&g.idle(240000,true,true));
  assert(g.idle(180000,true,false)&&g.idle(180000,false,true));
  assert(!g.idle(uint32_t(50U-0xffffff00U),true,true));
}
