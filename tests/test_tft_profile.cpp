#include "../PEPEWMiner/tft_profile.h"
#include <assert.h>
#include <stdio.h>
#include <initializer_list>
using namespace PepewTft;
int main() {
  assert(valid(255)==NORMAL && valid(15)==NORMAL);
  Mode m=NORMAL;
  for(uint8_t i=0;i<=LAST;++i){
    assert(parse(name(Mode(i)),m) && m==i);
    assert(spiHz(m)==(m==NORMAL?10000000:5000000));
    assert(rotation(m)<=3);
  }
  assert(!parse("COMPAT INVALID",m));
  assert(parse("LANDSCAPE",m)&&m==NORMAL);
  assert(parse("LANDSCAPEFLIP",m)&&m==FLIP);
  assert(rotation(NORMAL)==1 && rotation(FLIP)==3 && rotation(COMPAT_SWAP)==0);
  assert(rotation(ROTATE_90)==2 && rotation(ROTATE_270)==0);
  assert(rotation(ROTATE_0)==3 && rotation(ROTATE_180)==1);
  assert(rotation(PORTRAIT)==0 && rotation(PORTRAITFLIP)==2);
  assert(swap(ROTATE_90)&&swap(ROTATE_270)&&!swap(PORTRAIT));
  for(Mode alt:{ROTATE_0,ROTATE_90,ROTATE_180,ROTATE_270}){
    assert(forcedLandscape(alt)&&!legacyPortrait(alt)&&!fitPortrait(alt));
    Rect full=map({0,0,320,240},alt);
    assert(full.x==0&&full.y==0&&full.w==320&&full.h==240);
    Rect edge=map({319,239,1,1},alt);
    assert(edge.x==319&&edge.y==239&&edge.w==1&&edge.h==1);
  }
  for(Mode p:{PORTRAIT,PORTRAITFLIP,PORTRAIT_SWAP,PORTRAITFLIP_SWAP}){
    bool seen[180][240]={};
    unsigned drawn=0;
    for(int16_t y=0;y<240;++y)for(int16_t x=0;x<320;++x){
      Rect q=map({x,y,1,1},p);
      if(!q.w||!q.h)continue;
      assert(q.w==1&&q.h==1&&q.x>=0&&q.x<240&&q.y>=70&&q.y<250);
      assert(!seen[q.y-70][q.x]);seen[q.y-70][q.x]=true;++drawn;
    }
    assert(drawn==43200);
    Rect full=map({0,0,320,240},p);
    assert(full.x==0&&full.y==70&&full.w==240&&full.h==180);
  }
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
