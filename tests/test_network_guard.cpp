#include "../PEPEWMiner/network_guard.h"
#include <cassert>
#include <cstring>
#include <limits>
#include <string>
static bool shape(const char *s,unsigned depth=16){return pepewJsonShape(s,strlen(s),depth);}
int main() {
  assert(shape("{\"a\":[1,{\"b\":\"[{}] and \\\"\"}]}"));
  assert(!shape("{[}]"));
  assert(!shape("{\"a\":\"unterminated}"));
  assert(!shape("{\"a\":\"\n\"}"));
  const char nul[]={'{','}',0,'x'};
  assert(!pepewJsonShape(nul,sizeof(nul),16));
  std::string deep(17,'[');deep+=std::string(17,']');
  assert(!pepewJsonShape(deep.data(),deep.size(),16));
  assert(shape("[[[[]]]]",4));
  uint16_t port=0;
  assert(pepewParsePort("65535",5,port)&&port==65535);
  for(auto p:{"0","65536","1x","-1","1.5"," 80","000000",""})assert(!pepewParsePort(p,strlen(p),port));
  assert(pepewSafeHostname("pool.pepepow.net",16));
  assert(pepewSafeHostname("127.0.0.1",9));
  for(auto p:{"a..b","-a.example","a-.example","a/b","a:1","a b","a\nb"})assert(!pepewSafeHostname(p,strlen(p)));
  assert(pepewSafeIdentifier("esp32-1",7));
  assert(!pepewSafeIdentifier("a\nb",3));
  assert(pepewPrintable("c=PEPEW,zap=PEPEW",17));
  assert(!pepewPrintable("x\n",2));
  assert(pepewValidDifficulty(98.304));
  assert(!pepewValidDifficulty(0));
  assert(!pepewValidDifficulty(1e-100));
  assert(!pepewValidDifficulty(std::numeric_limits<double>::infinity()));
  assert(!pepewValidDifficulty(std::numeric_limits<double>::quiet_NaN()));
}
