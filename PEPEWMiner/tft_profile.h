#pragma once
#include <stdint.h>
#include <string.h>

// The UI always uses 320x240 coordinates. Some write-only SPI panels appear
// to ignore MADCTL.MV and remain in 240x320 portrait addressing.
namespace PepewTft {
enum Mode : uint8_t { NORMAL=0, SAFE=1, FLIP=2, COMPAT=3, COMPATFLIP=4,
                      COMPAT_SWAP=5, COMPATFLIP_SWAP=6 };
inline Mode valid(uint8_t v) { return v<=COMPATFLIP_SWAP ? Mode(v) : NORMAL; }
inline bool software(Mode m) { return m>=COMPAT; }
inline bool reverse(Mode m) { return m==COMPATFLIP || m==COMPATFLIP_SWAP; }
inline bool swap(Mode m) { return m==COMPAT_SWAP || m==COMPATFLIP_SWAP; }
inline uint8_t rotation(Mode m) { return software(m)?0:(m==FLIP?3:1); }
inline uint32_t spiHz(Mode m) { return m==NORMAL?10000000UL:5000000UL; }
inline const char *name(Mode m) {
  switch(m) {
    case SAFE:return "SAFE";
    case FLIP:return "FLIP";
    case COMPAT:return "COMPAT";
    case COMPATFLIP:return "COMPATFLIP";
    case COMPAT_SWAP:return "COMPAT SWAP";
    case COMPATFLIP_SWAP:return "COMPATFLIP SWAP";
    default:return "NORMAL";
  }
}
inline bool parse(const char *cmd,Mode &m) {
  for(uint8_t i=NORMAL;i<=COMPATFLIP_SWAP;++i) {
    Mode candidate=Mode(i);
    if(!strcmp(cmd,name(candidate))){m=candidate;return true;}
  }
  return false;
}
struct Rect { int16_t x,y,w,h; };
inline bool clip(Rect &r) {
  if(r.w<=0 || r.h<=0)return false;
  int32_t x0=r.x,y0=r.y,x1=x0+r.w,y1=y0+r.h;
  if(x0<0)x0=0;
  if(y0<0)y0=0;
  if(x1>320)x1=320;
  if(y1>240)y1=240;
  if(x0>=x1 || y0>=y1)return false;
  r={int16_t(x0),int16_t(y0),int16_t(x1-x0),int16_t(y1-y0)};
  return true;
}
inline Rect portrait(Rect r,bool flip) {
  if(flip)return {r.y,int16_t(320-r.x-r.w),r.h,r.w};
  return {int16_t(240-r.y-r.h),r.x,r.h,r.w};
}
inline uint16_t color(uint16_t c,bool swapRB) {
  if(!swapRB)return c;
  return uint16_t(((c&0xf800)>>11)|(c&0x07e0)|((c&0x001f)<<11));
}
}
