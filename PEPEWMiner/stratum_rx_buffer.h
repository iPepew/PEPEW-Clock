#pragma once
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
// Socket owner remains external. Exactly one reader; only fill an empty
// buffer. A positive read is never discarded, EOF differs from EAGAIN.
class PepewStratumRxBuffer {
  uint8_t bytes[1024];
  size_t pos=0,end=0;
 public:
  uint32_t calls=0,dataCalls=0,emptyCalls=0,interrupts=0;
  bool eof=false;int fatal=0;
  void reset(){pos=end=0;calls=dataCalls=emptyCalls=interrupts=0;eof=false;fatal=0;}
  size_t buffered()const{return end-pos;}
  bool terminal()const{return eof||fatal!=0;}
  int read(){return buffered()?bytes[pos++]:-1;}
  template<class Receive> size_t fill(Receive receive){
    if(buffered()||terminal())return buffered();
    pos=end=0;++calls;
    const int n=receive(bytes,sizeof(bytes));
    const int error=n<0?errno:0;
    if(n>0){
      if(size_t(n)>sizeof(bytes)){fatal=EIO;return 0;}
      end=size_t(n);++dataCalls;
    }else if(n==0)eof=true;
    else if(error==EAGAIN||error==EWOULDBLOCK)++emptyCalls;
    else if(error==EINTR)++interrupts;
    else fatal=error?error:EIO;
    return buffered();
  }
};
