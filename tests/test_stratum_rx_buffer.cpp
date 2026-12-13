#include "../PEPEWMiner/stratum_rx_buffer.h"
#include <sys/socket.h>
#include <unistd.h>
#include <cassert>
#include <cstdio>
#include <string>
int main(){
 int fd[2];assert(socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0);
 PepewStratumRxBuffer r;
 auto read=[&](uint8_t *p,size_t n){return int(recv(fd[0],p,n,MSG_DONTWAIT));};
 assert(!r.fill(read)&&!r.terminal()&&r.emptyCalls==1);
 std::string input,output;
 for(unsigned i=0;i<100;++i)input+="{\"id\":"+std::to_string(i)+",\"result\":true}\n";
 size_t written=0;
 // Fragmented and coalesced JSON lines, greater than 10 frames and 1024 bytes.
 for(size_t chunk: {size_t(7),size_t(1100),input.size()-1107}){
   assert(send(fd[1],input.data()+written,chunk,0)==ssize_t(chunk));written+=chunk;
   while(r.fill(read)){
     const uint32_t before=r.calls;assert(r.fill(read)>0&&r.calls==before);
     while(r.buffered())output+=char(r.read());
   }
 }
 assert(input==output&&!r.terminal()&&r.dataCalls>=3);
 assert(shutdown(fd[1],SHUT_WR)==0);
 assert(r.fill(read)==0&&r.eof&&r.terminal());
 close(fd[0]);close(fd[1]);r.reset();
 assert(!r.terminal()&&!r.calls);
 assert(!r.fill([](uint8_t*,size_t){errno=EINTR;return -1;})&&!r.terminal()&&r.interrupts==1);
 assert(!r.fill([](uint8_t*,size_t){errno=ECONNRESET;return -1;})&&r.fatal==ECONNRESET);
 puts("Direct Stratum RX fragmented/coalesced >100 frames, EAGAIN, EOF and error PASS (host sockets)");
}
