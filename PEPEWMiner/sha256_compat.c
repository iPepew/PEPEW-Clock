/* PEPEW Miner: compact, portable SHA-256 implementation.
 * Copyright (c) 2026 PEPEW Miner contributors. GPL-3.0-or-later.
 * No dependency on mbedTLS or ESP32-specific crypto APIs.
 */
#include "sha256_compat.h"
#include <string.h>

typedef pepew_sha256_ctx sha256_ctx;

static uint32_t rotr32(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }
static uint32_t load32be(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static void store32be(uint8_t *p, uint32_t x) {
  p[0]=(uint8_t)(x>>24);p[1]=(uint8_t)(x>>16);
  p[2]=(uint8_t)(x>>8); p[3]=(uint8_t)x;
}
static const uint32_t k[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
static void transform(sha256_ctx *ctx, const uint8_t b[64]) {
  uint32_t w[64];
  for (int i=0; i<16; ++i) w[i]=load32be(b+4*i);
  for (int i=16; i<64; ++i) {
    uint32_t x=w[i-15],y=w[i-2];
    uint32_t s0=rotr32(x,7)^rotr32(x,18)^(x>>3);
    uint32_t s1=rotr32(y,17)^rotr32(y,19)^(y>>10);
    w[i]=w[i-16]+s0+w[i-7]+s1;
  }
  uint32_t a=ctx->h[0], b0=ctx->h[1], c=ctx->h[2], d=ctx->h[3];
  uint32_t e=ctx->h[4], f=ctx->h[5], g=ctx->h[6], h=ctx->h[7];
  for (int i=0;i<64;++i) {
    uint32_t s1=rotr32(e,6)^rotr32(e,11)^rotr32(e,25);
    uint32_t ch=(e&f)^(~e&g);
    uint32_t t1=h+s1+ch+k[i]+w[i];
    uint32_t s0=rotr32(a,2)^rotr32(a,13)^rotr32(a,22);
    uint32_t maj=(a&b0)^(a&c)^(b0&c);
    uint32_t t2=s0+maj;
    h=g;g=f;f=e;e=d+t1;d=c;c=b0;b0=a;a=t1+t2;
  }
  ctx->h[0]+=a;ctx->h[1]+=b0;ctx->h[2]+=c;ctx->h[3]+=d;
  ctx->h[4]+=e;ctx->h[5]+=f;ctx->h[6]+=g;ctx->h[7]+=h;
}
void pepew_sha256_init(pepew_sha256_ctx *ctx) {
  static const uint32_t h0[8]={
    0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
    0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
  };
  memcpy(ctx->h,h0,sizeof(h0));ctx->bytes=0;ctx->used=0;
}
void pepew_sha256_update(pepew_sha256_ctx *ctx, const uint8_t *data, size_t len) {
  ctx->bytes+=(uint64_t)len;
  while (len>0) {
    size_t take=64-ctx->used;
    if(take>len)take=len;
    memcpy(ctx->block+ctx->used,data,take);
    ctx->used+=take;data+=take;len-=take;
    if(ctx->used==64) {transform(ctx,ctx->block);ctx->used=0;}
  }
}
void pepew_sha256_final(pepew_sha256_ctx *ctx, uint8_t out[32]) {
  uint64_t nbits=ctx->bytes*8;
  ctx->block[ctx->used++]=0x80;
  if(ctx->used>56) {
    memset(ctx->block+ctx->used,0,64-ctx->used);
    transform(ctx,ctx->block);ctx->used=0;
  }
  memset(ctx->block+ctx->used,0,56-ctx->used);
  for (int i=0;i<8;++i) ctx->block[56+i]=(uint8_t)(nbits>>(56-8*i));
  transform(ctx,ctx->block);
  for (int i=0;i<8;++i) store32be(out+4*i,ctx->h[i]);
}
void pepew_sha256(const uint8_t *data, size_t size, uint8_t digest[32]) {
  sha256_ctx ctx;
  pepew_sha256_init(&ctx);pepew_sha256_update(&ctx,data,size);pepew_sha256_final(&ctx,digest);
}
void pepew_sha256d(const uint8_t *data, size_t size, uint8_t digest[32]) {
  uint8_t tmp[32];
  pepew_sha256(data,size,tmp);
  pepew_sha256(tmp,sizeof(tmp),digest);
}