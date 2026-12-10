#include "../PEPEWMiner/check.h"
#include "../PEPEWMiner/pow_math.h"
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
extern "C" void pow164_prepare(const uint8_t prefix[76]);
extern "C" void pow164_nonce(uint32_t nonce,uint8_t digest[32]);

static uint32_t rnd=0x165a2b9dU;
static uint32_t random32() {rnd^=rnd<<13;rnd^=rnd>>17;rnd^=rnd<<5;return rnd;}
static bool factorParity(double x) {
    const double y=x/1024.0;
    return bool(pow_small_fraction(x))==(y-std::floor(y)<=0.02);
}
int main() {
    const double infinity=std::numeric_limits<double>::infinity();
    const double nan=std::numeric_limits<double>::quiet_NaN();
    const double boundaries[]={-infinity,-4294967296.0,-1024.0,-0.1,-0.0,0.0,0.02*1024.0,1024.0,4294967296.0,infinity,nan};
    for(double x:boundaries)if(!factorParity(x))return 1;
    for(unsigned i=0;i<100000;++i) {
        const double base=double(random32()&0xfffffc00U);
        const double cut=base+0.02*1024.0;
        if(!factorParity(cut)||!factorParity(std::nextafter(cut,-infinity))||
           !factorParity(std::nextafter(cut,infinity))||!factorParity(base)||
           !factorParity(std::nextafter(base,-infinity))||
           !factorParity(double(random32())/128.0))return 2;
    }
    if(!chainCheck())return 3;
    using clock=std::chrono::steady_clock;
    uint64_t baseline_ns=0, optimized_ns=0;
    unsigned tested=0;
    static double cache[4096];
    const uint32_t edges[]={0,1,255,256,0x339d6da9U,0x7fffffffU,0xfffffffeU,0xffffffffU};
    for(unsigned job=0;job<100;++job) {
        uint8_t prefix[76];std::memcpy(prefix,chainHeader,sizeof(prefix));
        if(job)for(auto &b:prefix)b=uint8_t(random32());
        pow164_prepare(prefix);if(job&1U)pow_prepare_cached(prefix,cache);else pow_prepare(prefix);
        for(unsigned i=0;i<1000;++i) {
            const uint32_t nonce=i<sizeof(edges)/sizeof(edges[0])?edges[i]:random32();
            uint8_t a[32],b[32];
            auto start=clock::now();
            if(i&1U) {
                pow_nonce(nonce,b);
                auto mid=clock::now();
                pow164_nonce(nonce,a);
                auto end=clock::now();
                optimized_ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(mid-start).count();
                baseline_ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(end-mid).count();
            } else {
                pow164_nonce(nonce,a);
                auto mid=clock::now();
                pow_nonce(nonce,b);
                auto end=clock::now();
                baseline_ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(mid-start).count();
                optimized_ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(end-mid).count();
            }
            if(std::memcmp(a,b,32)!=0) {
                std::fprintf(stderr,"digest mismatch job=%u nonce=%08x\n",job,nonce);return 4;
            }
            if(i<sizeof(edges)/sizeof(edges[0])) {
                uint8_t r[32];pow_nonce_reference(nonce,r);
                if(std::memcmp(a,r,32)!=0)return 5;
            }
            ++tested;
        }
    }
    if(!chainCheck())return 6;
    std::printf("HooHash parity against v1.6.4: %u vectors PASS; threshold boundary tests PASS\n",tested);
    if(baseline_ns && optimized_ns)
        std::printf("Host only: baseline %.2f H/s, optimized %.2f H/s, gain %+.2f%% (not ESP32 performance)\n",
                    tested*1e9/double(baseline_ns),tested*1e9/double(optimized_ns),100.0*(double(baseline_ns)/double(optimized_ns)-1.0));
}
