#include "../PEPEWMiner/setup_pairing.h"
#include <cassert>
#include <cstdio>
int main(){
 PepewSetupPairing p;assert(!p.confirm(100,100,false,1));p.begin(100,42);
 assert(!p.confirm(200,100,true,1));assert(!p.confirm(200,10,false,1));assert(!p.confirm(200,100,false,0));
 assert(p.confirm(200,100,false,1));assert(!p.confirm(250,100,false,1));
 assert(!p.claim(300,43,true,true)&&!p.claim(300,42,false,true)&&!p.claim(300,42,true,false));
 assert(p.claim(300,42,true,true)&&!p.claim(90100,42,true,true));
 p.clear();assert(!p.claim(300,42,true,true));
 p.begin(0xfffffff0U,42);assert(p.confirm(100,100,false,1));assert(p.claim(200,42,true,true));
 puts("Setup pairing physical approval, peer binding and expiry PASS");
}
