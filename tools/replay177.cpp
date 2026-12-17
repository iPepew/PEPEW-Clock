// Feed proof_hex strings via stdin. Never sends work to a pool.
#include "../PEPEWMiner/work_probe.h"
#include "../PEPEWMiner/check.h"
#include <iostream>
#include <string>
static bool verify(const std::string &line){
  if(line.size()!=288)return false;
  WorkProbe p={};
  const std::string digits="0123456789abcdef";
  for(unsigned i=0;i<144;i++){
    auto a=digits.find(line[2*i]),b=digits.find(line[2*i+1]);
    if(a>15||b>15)return false;
    p.bytes[i]=uint8_t(a*16+b);
  }
  uint32_t n=0;
  for(unsigned i=0;i<4;++i)n|=uint32_t(p.bytes[76+i])<<(8*i);
  uint8_t hash[32];pow_prepare(p.bytes);pow_nonce_reference(n,hash);
  if(memcmp(hash,p.bytes+80,32))return false;
  std::cout<<(memcmp(hash,p.bytes+112,32)<=0?"hit":"miss")<<" nonce="<<n<<"\n";
  return true;
}
int main(int argc,char **argv){
  if(!chainCheck())return 2;
  if(argc==2&&std::string(argv[1])=="--test"){
    WorkProbe p={};char hex[289];p.hex(hex);if(*hex)return 3;
    p.capture(1,chainHeader,0x339d6da9,chainDigest,chainDigest);p.hex(hex);
    if(!verify(hex)||memcmp(p.bytes,chainHeader,80))return 4;
    hex[160]='f';return verify(hex)?5:0;
  }
  unsigned count=0;std::string line;
  while(std::getline(std::cin,line)){
    if(!verify(line)){std::cerr<<"Mismatch at proof "<<count+1<<"\n";return 1;}
    count++;
  }
  std::cerr<<count<<" verified\n";
  return count?0:6;
}
