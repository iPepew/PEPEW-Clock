#include "../PEPEWMiner/tft_profile.h"
#include <assert.h>
#include <stdio.h>
#include <initializer_list>
using namespace PepewTft;
int main() {
  assert(valid(255)==NORMAL && valid(7)==NORMAL);
  Mode m=NORMAL;
  for(uint8_t i=0;i<=COMPATFLIP_SWAP;++i){
    assert(parse(name(Mode(i)),m) && m==i);
    assert(spiHz(m)==(m==NORMAL?10000000:5000000));
    assert(rotation(m)==(software(m)?0:(m==FLIP?3:1)));
  }
  assert(!parse("COMPAT INVALID",m));
  assert(color(0xf800,true)==0x001f && color(0x001f,true)==0xf800);
  assert(color(0x07e0,true)==0x07e0);
  for(unsigned c=0;c<=0xffff;++c)assert(color(color(c,true),true)==c);
  for(bool flip:{false,true}){
    bool seen[320][240]={};
    for(int16_t y=0;y<240;++y)for(int16_t x=0;x<320;++x){
      Rect p=portrait({x,y,1,1},flip);
      assert(p.x>=0 && p.x<240 && p.y>=0 && p.y<320);
      assert(!seen[p.y][p.x]);seen[p.y][p.x]=true;
    }
    Rect all=portrait({0,0,320,240},flip);
    assert(all.x==0 && all.y==0 && all.w==240 && all.h==320);
    Rect sub=portrait({12,35,46,19},flip);
    assert(sub.w==19 && sub.h==46);
    for(int16_t i=0;i<46;++i) {
      Rect p=portrait({int16_t(12+i),35,1,1},flip);
      Rect row=portrait({12,35,46,1},flip);
      assert(p.x==row.x && p.y==row.y+(flip?45-i:i));
    }
  }
  Rect r={-4,-3,20,20};
  assert(clip(r) && r.x==0 && r.y==0 && r.w==16 && r.h==17);
  r={315,232,25,30};
  assert(clip(r) && r.w==5 && r.h==8);
  r={320,0,10,20};assert(!clip(r));
  r={0,0,-1,1};assert(!clip(r));
  puts("TFT profile / full 76800 pix mapping / clipped rectangles / color tests PASS");
}
