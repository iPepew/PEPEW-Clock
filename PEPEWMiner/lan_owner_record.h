#pragma once
#include <string.h>
#include "network_guard.h"
// New record P:<password>, D=disabled. Legacy parser used only if new key
// absent; corrupted or disabled new records must never fall back to old ones.
inline bool pepewOwnerPassword(const char *p,size_t n){return n>=8&&n<=64&&pepewPrintable(p,n);}
inline bool pepewDecodeOwnerRecord(const char *record,size_t n,bool modern,char out[65]){
 if(!out)return false;out[0]=0;if(!record)return false;
 const char *password=record;size_t len=0;
 if(modern){if(n<2||record[0]!='P'||record[1]!=':')return false;password=record+2;len=n-2;}
 else{
  const char *sep=static_cast<const char*>(memchr(record,'\n',n));if(!sep)return false;
  len=size_t(sep-record);const size_t tokenLen=n-len-1;
  if(tokenLen<32||tokenLen>64||!pepewSafeIdentifier(sep+1,tokenLen)||(len==tokenLen&&!memcmp(password,sep+1,len)))return false;
 }
 if(!pepewOwnerPassword(password,len))return false;
 memcpy(out,password,len);out[len]=0;return true;
}
