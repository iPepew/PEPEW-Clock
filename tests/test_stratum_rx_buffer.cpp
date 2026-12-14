#include "../PEPEWMiner/stratum_rx_buffer.h"
#include <sys/socket.h>
#include <unistd.h>
#include <cassert>
#include <cstdio>
#include <string>
#include <algorithm>
int main(){
 int fd[2];assert(socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0);
 PepewStratumRxBuffer r;
 auto read=[&](uint8_t *p,size_t n){return int(recv(fd[0],p,n,MSG_DONTWAIT));};
 assert(!r.fill(read)&&!r.terminal()&&r.emptyCalls==1);
 std::string input,output;
 for(unsigned i=0;i<1200;++i){
   if(i%11==0)input+="{\"id\":null,\"method\":\"mining.notify\",\"params\":[\""+std::to_string(i)+"\"]}\r\n";
   else if(i%13==0)input+="{\"id\":null,\"method\":\"mining.set_difficulty\",\"params\":[0.001]}\n";
   else input+="{\"id\":"+std::to_string(i+3)+",\"result\":true,\"error\":null}\n";
 }
 size_t written=0;
 // Fragmented and coalesced JSON lines, greater than 10 frames and 1024 bytes.
 const size_t chunks[]={7,1100,1,37,2048,512,3,1024};
 unsigned next=0;
 while(written<input.size()){
   const size_t chunk=std::min(chunks[next++%8],input.size()-written);
   assert(send(fd[1],input.data()+written,chunk,0)==ssize_t(chunk));written+=chunk;
   while(r.fill(read)){
     const uint32_t before=r.calls;assert(r.fill(read)>0&&r.calls==before);
     while(r.buffered())output+=char(r.read());
   }
 }
 assert(input==output&&!r.terminal()&&r.dataCalls>=3);
 assert(std::count(output.begin(),output.end(),'\n')==1200);
 assert(shutdown(fd[1],SHUT_WR)==0);
 assert(r.fill(read)==0&&r.eof&&r.terminal());
 close(fd[0]);close(fd[1]);r.reset();
 assert(!r.terminal()&&!r.calls);
 assert(!r.fill([](uint8_t*,size_t){errno=EINTR;return -1;})&&!r.terminal()&&r.interrupts==1);
 assert(!r.fill([](uint8_t*,size_t){errno=ECONNRESET;return -1;})&&r.fatal==ECONNRESET);
 puts("Direct Stratum RX fragmented/coalesced 1200 mixed frames, EAGAIN, EOF and error PASS (host sockets)");
}
