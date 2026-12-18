#include "../PEPEWMiner/trace178.h"
#include <cassert>
#include <cstdio>
#include <string>
int main(){
  auto shape=[](const std::string &x){return pepewTraceShape(x.data(),x.size());};
  auto a=shape(R"({"id":2,"method":"mining.authorize","params":["PSECRET.worker","p@ssword"]})");
  assert(strstr(a.text,"mining.authorize")&&!strstr(a.text,"PSECRET")&&!strstr(a.text,"p@ssword"));
  auto b=shape(R"({"error":[25,"invalid password: PASSWORD","PSECRET"],"result":false})");
  assert(!strstr(b.text,"PASSWORD")&&!strstr(b.text,"PSECRET"));
  auto c=shape(R"({"params":["abc\"def","fake" ,"secret)");
  assert(c.truncated&&!strstr(c.text,"secret")&&!strstr(c.text,"abc"));
  auto d=shape("garbage secret\r\n1234567");
  assert(!strstr(d.text,"secret")&&!strstr(d.text,"1234567"));
  auto e=shape(std::string(5000,'{'));assert(e.truncated&&strlen(e.text)<sizeof(e.text));
  char line[]="{\"a\":2,\"b\":\"x,y:z\",\"c\":true}";
  auto n=pepewFlatLog(line,strlen(line));assert(n==strlen(line));
  assert(!strcmp(line,"\"a\"=2 \"b\"=\"x,y:z\" \"c\"=true"));
  puts("TRACE redaction, malformed packet handling, truncation and TXT PASS");
}
