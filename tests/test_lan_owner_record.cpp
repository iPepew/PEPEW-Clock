#include "../PEPEWMiner/lan_owner_record.h"
#include <cassert>
#include <cstdio>
int main(){
 char out[65];
 const char *legacy="password123\n0123456789abcdef0123456789abcdef";
 assert(pepewDecodeOwnerRecord(legacy,strlen(legacy),false,out)&&!strcmp(out,"password123"));
 assert(pepewDecodeOwnerRecord("P:password123",13,true,out)&&!strcmp(out,"password123"));
 assert(!pepewDecodeOwnerRecord("D",1,true,out)&&out[0]==0);
 assert(!pepewDecodeOwnerRecord("disabled",8,false,out));
 assert(!pepewDecodeOwnerRecord(legacy,strlen(legacy),true,out));
 assert(!pepewDecodeOwnerRecord("P:short",7,true,out));
 assert(!pepewDecodeOwnerRecord("password123\nshort",17,false,out));
 assert(!pepewDecodeOwnerRecord("P:abcdefgh\n",11,true,out));
 assert(pepewDecodeOwnerRecord("P:disabled",10,true,out)&&!strcmp(out,"disabled"));
 puts("LAN owner migration formats and fail-closed records PASS");
}
