#pragma once
#include "sha256_compat.h"
#include <string.h>
// HMAC-SHA256 (RFC 2104), passwords already limited to 8..64 ASCII bytes.
static inline void pepewLoginProof(const uint8_t *key,size_t size,const char *nonce,uint8_t out[32]){
  uint8_t pad[64]={0},inner[32];pepew_sha256_ctx ctx;
  if(size>64)pepew_sha256(key,size,pad);else memcpy(pad,key,size);
  for(unsigned i=0;i<64;++i)pad[i]^=0x36;
  pepew_sha256_init(&ctx);pepew_sha256_update(&ctx,pad,64);
  const char domain[]="PEPEW-LAN-v1:";
  pepew_sha256_update(&ctx,(const uint8_t*)domain,sizeof(domain)-1);
  pepew_sha256_update(&ctx,(const uint8_t*)nonce,strlen(nonce));pepew_sha256_final(&ctx,inner);
  for(unsigned i=0;i<64;++i)pad[i]^=0x36^0x5c;
  pepew_sha256_init(&ctx);pepew_sha256_update(&ctx,pad,64);pepew_sha256_update(&ctx,inner,32);pepew_sha256_final(&ctx,out);
}
