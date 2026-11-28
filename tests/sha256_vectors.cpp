#include "../PEPEWMiner/sha256_compat.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

static void hex(const uint8_t a[32], char b[65]) {
  for(int i=0;i<32;i++)std::sprintf(b+2*i,"%02x",a[i]);
  b[64]=0;
}
int main() {
  struct Test{const char* str;const char* exp;};
  const Test cases[]={
    {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
    {"The quick brown fox jumps over the lazy dog", "d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592"}
  };
  uint8_t digest[32];char out[65];
  for(const Test &test:cases) {
    pepew_sha256((const uint8_t*)test.str,std::strlen(test.str),digest);
    hex(digest,out);
    if(std::strcmp(out,test.exp)) {std::printf("SHA256 FAILED: %s\n",out);return 1;}
  }
  // Double-SHA256 must also support overlapping input and output buffers.
  uint8_t data[80];for(int i=0;i<80;++i)data[i]=(uint8_t)i;
  pepew_sha256d(data,sizeof(data),digest);
  hex(digest,out);
  const char* exp="852c98044fb00507122ff63bda7b529566348fc204f72b00dff1afd7b40501e4";
  if(std::strcmp(out,exp)) {std::printf("SHA256d FAILED: %s\n",out);return 2;}
  uint8_t inPlace[64];for(int i=0;i<64;++i)inPlace[i]=(uint8_t)i;
  uint8_t before[32];pepew_sha256d(inPlace,64,before);
  pepew_sha256d(inPlace,64,inPlace);
  if(std::memcmp(before,inPlace,32)) {std::puts("SHA256d overlap FAILED");return 3;}
  // OTA updates are streamed in variable-size blocks, never held fully in RAM.
  const char *message="The quick brown fox jumps over the lazy dog";
  pepew_sha256_ctx stream;
  pepew_sha256_init(&stream);
  for(size_t i=0;i<std::strlen(message);i+=3) {
    size_t n=std::strlen(message)-i;
    if(n>3)n=3;
    pepew_sha256_update(&stream,(const uint8_t*)message+i,n);
  }
  pepew_sha256_final(&stream,digest);
  hex(digest,out);
  if(std::strcmp(out,cases[2].exp)) {std::printf("SHA256 streaming FAILED: %s\n",out);return 4;}
  std::puts("SHA256 + double-SHA256 + streamed OTA SHA256 vectors OK");
}