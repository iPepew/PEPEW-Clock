#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <lwip/sockets.h>
#include "stratum_rx_buffer.h"
// Controlled RX experiment: the owner still handles DNS, connect, TX and
// close. Never mix the Arduino reader/MSG_PEEK with the direct reader.
// Define PEPEW_STRATUM_LEGACY_RX for a same-source control build.
class PepewStratumTransport {
  // Only the connector uses the inactive client. The loop adopts it after
  // acquire, or discards it if settings, OTA or Wi-Fi changed in flight.
  WiFiClient clients[2];
  unsigned current=0;
  WiFiClient &owner(){return clients[current];}
  std::atomic<int> state{0};
  char hostname[81]={};
  uint16_t port_=0;
  bool cancelled=false;
  uint32_t began=0;
  int failure=0;
  static void dial(void *arg){
    auto &self=*static_cast<PepewStratumTransport*>(arg);
    IPAddress ip;
    int result=-1;
    errno=0;
    if(WiFi.hostByName(self.hostname,ip)==1){
      errno=0;
      result=self.clients[self.current^1].connect(ip,self.port_,2500)?2:-2;
    }
    self.failure=errno;
    self.state.store(result);
    vTaskDelete(nullptr);
  }
  PepewStratumRxBuffer rx;
  uint32_t lastEmptyPoll=0;
  bool emptyPolled=false;
  bool useDirect=defaultDirect();
 public:
  static constexpr bool defaultDirect(){
#ifdef PEPEW_STRATUM_LEGACY_RX
    return false;
#else
    return true;
#endif
  }
  bool direct()const{return useDirect;}
  void reapCancelled(){
    if(cancelled && state.load()!=1){
      clients[current^1].stop();state.store(0);cancelled=false;
    }
  }
  int pollConnect(const char *host,uint16_t port,bool preferDirect,uint32_t &elapsed,int &error){
    reapCancelled();
    const int status=state.load();
    if(status==1)return 0;
    if(!status){
      strlcpy(hostname,host,sizeof hostname);port_=port;began=millis();
      state.store(1);
      if(xTaskCreatePinnedToCore(dial,"pool_dial",6144,this,1,nullptr,0)==pdPASS)return 0;
      state.store(0);error=ENOMEM;elapsed=0;return -3;
    }
    elapsed=millis()-began;error=failure;state.store(0);
    if(status<0 || strcmp(host,hostname) || port!=port_){
      clients[current^1].stop();return status<0?status:0;
    }
    current^=1;
    // Mode is immutable for this socket's lifetime. Never mix readers.
    useDirect=defaultDirect()&&preferDirect;
    rx.reset();emptyPolled=false;
    return 1;
  }
  // Seconds in lwIP TCP_KEEPIDLE/INTVL. No synthetic Stratum messages.
  bool enableKeepalive(int probes=4){
#if defined(TCP_KEEPIDLE) && defined(TCP_KEEPINTVL) && defined(TCP_KEEPCNT)
    int fd=owner().fd(),on=1,idle=45,interval=15,count=probes;
    return fd>=0 && setsockopt(fd,IPPROTO_TCP,TCP_KEEPIDLE,&idle,sizeof idle)==0 &&
      setsockopt(fd,IPPROTO_TCP,TCP_KEEPINTVL,&interval,sizeof interval)==0 &&
      setsockopt(fd,IPPROTO_TCP,TCP_KEEPCNT,&count,sizeof count)==0 &&
      setsockopt(fd,SOL_SOCKET,SO_KEEPALIVE,&on,sizeof on)==0;
#else
    return false;
#endif
  }
  void stop(){if(state.load()!=0)cancelled=true;owner().stop();rx.reset();emptyPolled=false;}
  bool connected(){
    if(!direct())return owner().connected();
    return owner().fd()>=0&&(!rx.terminal()||rx.buffered());
  }
  int available(){
    if(!direct())return owner().available();
    if(rx.buffered())return int(rx.buffered());
    const int fd=owner().fd();
    if(fd<0||rx.terminal())return 0;
    // At most one empty syscall per millisecond; buffered data remains
    // drainable within the existing 4096-byte application budget.
    const uint32_t now=millis();
    if(emptyPolled&&now==lastEmptyPoll)return 0;
    const size_t n=rx.fill([fd](uint8_t *p,size_t size){return ::recv(fd,p,size,MSG_DONTWAIT);});
    emptyPolled=!n;lastEmptyPoll=now;return int(n);
  }
  int read(){return direct()?rx.read():owner().read();}
  size_t write(const uint8_t *p,size_t n){return owner().write(p,n);}
  uint32_t cached()const{return direct()?uint32_t(rx.buffered()):0;}
  uint32_t calls()const{return rx.calls;}
  uint32_t dataCalls()const{return rx.dataCalls;}
  uint32_t emptyCalls()const{return rx.emptyCalls;}
  uint32_t interruptedReads()const{return rx.interrupts;}
  uint32_t eof()const{return rx.eof?1U:0U;}
  uint32_t fatal()const{return uint32_t(rx.fatal);}
  bool hasFd(){return owner().fd()>=0;}
  // Diagnostic only; never use FIONREAD to gate recv in direct mode.
  uint32_t kernelPending(){
    int n=-1;const int fd=owner().fd();
    return fd>=0&&lwip_ioctl(fd,FIONREAD,&n)==0&&n>=0?uint32_t(n):0xffffffffU;
  }
  // SO_ERROR can clear the pending error: call ONLY immediately before close.
  uint32_t closingError(uint32_t &callError){
    int e=0;socklen_t len=sizeof(e);const int fd=owner().fd();callError=0;
    if(fd<0){callError=EBADF;return 0xffffffffU;}
    if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&e,&len)!=0){callError=errno;return 0xffffffffU;}
    return uint32_t(e);
  }
};
