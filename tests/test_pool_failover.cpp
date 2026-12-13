#include "../PEPEWMiner/pool_failover.h"
#include <cassert>
#include <cstdio>
int main(){
  PepewPoolFailover f;f.configure("stratum-eu.pepepow.foztor.net",13232);
  assert(!f.enabled&&!f.select(1,1));
  f.configure("pool.pepepow.net",39333);
  assert(f.enabled&&f.route==0);
  assert(!f.select(0,1)&&!f.select(2,1));
  assert(f.networkFailure("Pool unreachable"));
  assert(f.networkFailure("Stratum silent after share ACK timeout"));
  assert(!f.networkFailure("WiFi lost"));
  assert(!f.networkFailure("OTA firmware transfer"));
  assert(!f.networkFailure("Factory Reset"));
  assert(f.select(1,100)&&f.route==1&&f.switches==1);
  assert(!f.due(100+f.RETURN_MS-1)&&f.due(100+f.RETURN_MS));
  assert(f.select(0,100+f.RETURN_MS)&&!f.due(100+2*f.RETURN_MS));
  assert(f.select(1,0xffffff00U));
  assert(!f.due(0xffffff00U+f.RETURN_MS-1));
  assert(f.due(0xffffff00U+f.RETURN_MS));
  puts("Pool failover policy PASS (host test, not hardware)");
}
