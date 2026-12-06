#pragma once
// Shared, host-testable input guards. No Arduino or network dependencies.
#include <stddef.h>
#include <stdint.h>
#include <math.h>

inline bool pepewPrintable(const char *s,size_t n) {
  if(!s)return false;
  for(size_t i=0;i<n;++i) {
    unsigned char c=(unsigned char)s[i];
    if(c<32 || c>126)return false;
  }
  return true;
}
inline bool pepewAlphaNum(unsigned char c) {
  return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');
}
inline bool pepewSafeIdentifier(const char *s,size_t n) {
  if(!s)return false;
  for(size_t i=0;i<n;++i)
    if(!pepewAlphaNum(s[i]) && s[i]!='_' && s[i]!='-' && s[i]!='.')return false;
  return true;
}
inline bool pepewSafeHostname(const char *s,size_t n) {
  if(!s)return false;
  if(!n)return true; // setup handler chooses the default pool
  size_t label=0;
  for(size_t i=0;i<n;++i) {
    const unsigned char c=s[i];
    if(c=='.') {
      if(!label || s[i-1]=='-')return false;
      label=0;
    } else {
      if(!pepewAlphaNum(c) && c!='-')return false;
      if(!label && c=='-')return false;
      if(++label>63)return false;
    }
  }
  return label && s[n-1]!='-';
}
inline bool pepewParsePort(const char *s,size_t n,uint16_t &out) {
  if(!s||!n||n>5)return false;
  uint32_t v=0;
  for(size_t i=0;i<n;++i) {
    if(s[i]<'0'||s[i]>'9')return false;
    v=v*10U+(uint32_t)(s[i]-'0');
  }
  if(!v||v>65535U)return false;
  out=(uint16_t)v;return true;
}
inline bool pepewValidDifficulty(double v) {
  // Numerical safety envelope, not a change to the pool-target formula.
  return isfinite(v) && v>=1e-12 && v<=1e15;
}
inline bool pepewJsonShape(const char *s,size_t n,unsigned maxDepth) {
  // Bound nesting before passing untrusted data into recursive cJSON.
  // This is a shape check; cJSON still validates JSON syntax and full consumption.
  if(!s||!n||!maxDepth||maxDepth>32)return false;
  char stack[32];unsigned depth=0;bool inString=false,escaped=false;
  for(size_t i=0;i<n;++i) {
    const unsigned char c=s[i];
    if(c==0)return false;
    if(inString) {
      if(c<32)return false;
      if(escaped){escaped=false;continue;}
      if(c=='\\'){escaped=true;continue;}
      if(c=='"')inString=false;
    } else {
      if(c<32 && c!='\t' && c!='\r' && c!='\n')return false;
      if(c=='"')inString=true;
      else if(c=='{'||c=='[') {
        if(depth>=maxDepth)return false;
        stack[depth++]=(char)c;
      } else if(c=='}'||c==']') {
        if(!depth || (c=='}'&&stack[depth-1]!='{') || (c==']'&&stack[depth-1]!='['))return false;
        --depth;
      }
    }
  }
  return depth==0 && !inString && !escaped;
}
