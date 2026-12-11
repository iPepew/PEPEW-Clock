#include "../PEPEWMiner/pepew_history.h"
#include <cassert>
#include <cstdio>
struct Sample{uint64_t counter;double rate;};
int main(){
 Sample storage[3];PepewHistory<Sample> ring;ring.attach(storage,3);
 Sample out={};assert(ring.append({1,40.5}));assert(ring.append({2,41}));
 PepewHistory<Sample>::Range pinned;assert(ring.pin(pinned)&&pinned.first==0&&pinned.end==2);
 assert(ring.append({3,42}));assert(!ring.append({4,43}));assert(!ring.clear());
 assert(ring.read(0,out)&&out.counter==1&&out.rate==40.5);assert(ring.read(1,out)&&out.counter==2);
 ring.unpin();assert(ring.append({4,43}));assert(!ring.read(0,out));
 assert(ring.range().first==1&&ring.range().end==4&&ring.read(3,out)&&out.counter==4);
 assert(ring.clear()&&ring.count()==0);assert(ring.append({5,44})&&ring.read(4,out)&&out.counter==5);
 ring.attach(nullptr,0);assert(!ring.append({6,45})&&!ring.pin(pinned));
 assert(pepewHistoryDesired(1)==10080&&pepewHistoryDesired(2)==8640&&pepewHistoryDesired(3)==3600&&pepewHistoryDesired(0)==0);
 puts("PSRAM history ring wrap, pin, overwrite prevention, clear and capacities PASS");
}
