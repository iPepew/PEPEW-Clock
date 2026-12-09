#include "../PEPEWMiner/pepew_qr.h"
#include <assert.h>
#include <stdio.h>
static uint32_t fingerprint(const PepewQR::Code &q){
  uint32_t h=2166136261u;for(int y=0;y<PepewQR::N;y++)for(int x=0;x<PepewQR::N;x++){h^=q.m[y][x];h*=16777619u;}return h;
}
int main(){
  PepewQR::Code q;
  // Independent vectors generated using python-qrcode, forced byte mode, version 3-L, mask 0.
  assert(PepewQR::encode("http://192.168.4.1",q));assert(fingerprint(q)==0x31bc84ffu);
  assert(PepewQR::encode("WIFI:T:WPA;S:PEPEW-ABCDEF;P:Ab3D4e5F6g7H;;",q));assert(fingerprint(q)==0xa18ef64fu);
  char max[55];memset(max,'a',53);max[53]=0;assert(PepewQR::encode(max,q));max[53]='a';max[54]=0;assert(!PepewQR::encode(max,q));
  puts("QR reference vectors and payload limit PASS");
}
