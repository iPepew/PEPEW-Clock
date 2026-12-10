#include "../PEPEWMiner/lan_auth_crypto.h"
#include <cstdio>
int main(){const char *password="password123",*nonce="0123456789abcdef0123456789abcdef";uint8_t digest[32];pepewLoginProof((const uint8_t*)password,strlen(password),nonce,digest);for(unsigned i=0;i<32;++i)printf("%02x",digest[i]);puts("");}
