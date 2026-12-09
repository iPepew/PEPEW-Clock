#include "../PEPEWMiner/check.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

static uint64_t ticks=0;
static uint64_t fakeClock() {return ++ticks;}

int main() {
    if(!chainCheck())return 1;
    const uint32_t nonces[]={0,1,2,255,256,0x339d6da9U,0x7fffffffU,0xfffffffeU,0xffffffffU};
    for(unsigned job=0;job<4;++job) {
        uint8_t prefix[76];
        std::memcpy(prefix,chainHeader,sizeof(prefix));
        prefix[4]^=(uint8_t)job;
        pow_prepare(prefix);
        for(uint32_t nonce:nonces) {
            uint8_t plain[32],profiled[32];
            pow_nonce(nonce,plain);
            pow_profile_sample sample={};
            ticks=0;
            pow_nonce_profile(nonce,profiled,fakeClock,&sample);
            if(std::memcmp(plain,profiled,32)!=0 || ticks!=4 ||
               sample.first_blake3_us!=1 || sample.matrix_us!=1 ||
               sample.final_blake3_us!=1)return 2;
            if(job==0 && nonce==0x339d6da9U &&
               std::memcmp(profiled,chainDigest,32)!=0)return 3;
        }
    }
    if(!chainCheck())return 4;
    std::puts("HooHash profile parity: 36 nonce/header pairs + chain vector OK");
    return 0;
}
