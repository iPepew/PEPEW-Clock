#include "../PEPEWMiner/check.h"
#include <thread>
#include <memory>
#include <cstring>
#include <cstdio>
#include <atomic>
int main(){
 auto a=std::unique_ptr<pow_context>(new pow_context),b=std::unique_ptr<pow_context>(new pow_context);
 uint8_t head[2][76];std::memcpy(head[0],chainHeader,76);std::memcpy(head[1],chainHeader,76);head[1][4]^=0x55;
 uint8_t expected[2][512][32];
 for(int i=0;i<2;++i){pow_prepare(head[i]);for(unsigned n=0;n<512;++n)pow_nonce(n*2+i,expected[i][n]);}
 std::atomic<bool> ok{true};
 auto worker=[&](int i,pow_context *ctx){pow_context_prepare(ctx,head[i]);for(unsigned n=0;n<512;++n){uint8_t hash[32];pow_context_nonce(ctx,n*2+i,hash);if(std::memcmp(hash,expected[i][n],32))ok=false;}};
 std::thread t(worker,0,a.get()),u(worker,1,b.get());t.join();u.join();
 if(!ok.load()||!chainCheck())return 1;
 std::puts("Independent HooHash contexts: 1024 concurrent host vectors PASS");
}
