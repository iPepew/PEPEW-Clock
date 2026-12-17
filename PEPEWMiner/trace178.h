#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The wire is untrusted, even on a known pool. Never copy input bytes into the
// trace except JSON structural punctuation and exact allowlisted keys/methods.
// All payload strings (including wallet/worker/password/coinbase/server error),
// numbers and malformed atoms are replaced, including unterminated strings.
// This deliberately preserves shape, not a replayable credential-bearing packet.
struct PepewTraceShape {
  char text[385]={};
  bool truncated=false;
};
inline PepewTraceShape pepewTraceShape(const char *p,size_t n){
  PepewTraceShape out;
  size_t r=0,w=0;
  bool expectMethod=false;
  auto emit=[&](const char *s,size_t k){
    if(w+k>=sizeof(out.text)){out.truncated=true;return false;}
    memcpy(out.text+w,s,k);w+=k;return true;
  };
  while(r<n&&w+8<sizeof(out.text)){
    const char c=p[r];
    if(c==' '||c=='\t'||c=='\r'||c=='\n'){++r;continue;}
    if(c=='"'){
      size_t a=++r;bool escaped=false,closed=false;
      while(r<n){if(p[r]=='\\'){escaped=true;++r;if(r<n)++r;continue;}
        if(p[r]=='"'){closed=true;break;}++r;}
      const size_t k=r-a;
      if(closed)++r;
      size_t next=r;while(next<n&&(p[next]==' '||p[next]=='\t'||p[next]=='\r'||p[next]=='\n'))++next;
      const bool key=closed&&next<n&&p[next]==':';
      const char *allowed=nullptr;
      if(!escaped&&closed){
        if(key){
          const char *keys[]={"id","method","params","result","error","code","message"};
          for(auto s:keys)if(strlen(s)==k&&!memcmp(p+a,s,k)){allowed=s;break;}
        }else if(expectMethod){
          const char *methods[]={"mining.subscribe","mining.authorize","mining.notify","mining.set_difficulty","mining.set_extranonce","mining.set_target","mining.submit","mining.suggest_difficulty","client.reconnect","client.show_message","client.get_version"};
          for(auto s:methods)if(strlen(s)==k&&!memcmp(p+a,s,k)){allowed=s;break;}
        }
      }
      expectMethod=key&&allowed&&!strcmp(allowed,"method");
      const char *value=allowed?allowed:"[redacted]";
      if(!emit("'",1)||!emit(value,strlen(value))||!emit("'",1))break;
      if(!closed){out.truncated=true;break;}
      continue;
    }
    if(strchr("{}[],:",c)&&c!=0){
      if(!emit(&c,1))break;
      if(c!=':')expectMethod=false;
      ++r;continue;
    }
    expectMethod=false;
    // Do not leak an unquoted malformed credential or an arbitrary number.
    while(r<n&&p[r]!=' '&&p[r]!='\t'&&p[r]!='\r'&&p[r]!='\n'&&
          p[r]!='"'&&(!p[r]||!strchr("{}[],:",p[r])))++r;
    if(!emit("#",1))break;
  }
  if(r<n)out.truncated=true;
  return out;
}

// Device-generated flat JSON (not wire payload): turn punctuation into an
// unambiguous single-line key=value record while keeping quoted values intact.
// Used by .txt export, with NDJSON retained for existing tooling.
inline size_t pepewFlatLog(char *s,size_t n){
  bool quoted=false,escaped=false;size_t w=0;
  for(size_t i=0;i<n;++i){
    const char c=s[i];
    if(quoted){
      s[w++]=c;
      if(escaped)escaped=false;
      else if(c=='\\')escaped=true;
      else if(c=='"')quoted=false;
    }else if(c=='"'){quoted=true;s[w++]=c;}
    else if(c==':'||c==',')s[w++]=c==':'?'=':' ';
    else if(c!='{'&&c!='}')s[w++]=c;
  }
  s[w]=0;return w;
}
