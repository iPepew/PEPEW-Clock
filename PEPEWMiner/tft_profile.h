#pragma once
#include <stdint.h>
#include <string.h>

// The UI always uses 320x240 coordinates. Some write-only SPI panels appear
// to ignore MADCTL.MV and remain in 240x320 portrait addressing.
namespace PepewTft {
enum Mode : uint8_t { NORMAL=0, SAFE=1, FLIP=2, COMPAT=3, COMPATFLIP=4,
                      COMPAT_SWAP=5, COMPATFLIP_SWAP=6,
                      ROTATE_90=7, ROTATE_270=8, ROTATE_0=9, ROTATE_180=10,
                      PORTRAIT=11, PORTRAITFLIP=12, PORTRAIT_SWAP=13, PORTRAITFLIP_SWAP=14 };
static constexpr uint8_t LAST=PORTRAITFLIP_SWAP;
inline Mode valid(uint8_t v) { return v<=LAST ? Mode(v) : NORMAL; }
inline bool software(Mode m) { return m>=COMPAT; }
inline bool forcedLandscape(Mode m) { return m>=ROTATE_90 && m<=ROTATE_180; }
inline bool fitPortrait(Mode m) { return m>=PORTRAIT && m<=PORTRAITFLIP_SWAP; }
inline bool legacyPortrait(Mode m) { return m>=COMPAT && m<=COMPATFLIP_SWAP; }
inline bool reverse(Mode m) { return m==COMPATFLIP || m==COMPATFLIP_SWAP; }
inline bool swap(Mode m) { return m==COMPAT_SWAP || m==COMPATFLIP_SWAP || forcedLandscape(m) || m==PORTRAIT_SWAP || m==PORTRAITFLIP_SWAP; }
inline uint8_t rotation(Mode m) {
  switch(m) {
    // Alternate landscape modules: keep 320x240 library bounds while trying
    // raw controller MADCTL orientations. 90 is the first trial for the
    // reported panel; the angle names are relative to its COMPAT SWAP image.
    case ROTATE_90: return 2;
    case ROTATE_270: return 0;
    case ROTATE_0: return 3;
    case ROTATE_180: return 1;
    case PORTRAIT: case PORTRAIT_SWAP: return 0;
    case PORTRAITFLIP: case PORTRAITFLIP_SWAP: return 2;
    default: return legacyPortrait(m)?0:(m==FLIP?3:1);
  }
}
inline uint32_t spiHz(Mode m) { return m==NORMAL?10000000UL:5000000UL; }
inline const char *name(Mode m) {
  switch(m) {
    case SAFE:return "SAFE";
    case FLIP:return "FLIP";
    case COMPAT:return "COMPAT";
    case COMPATFLIP:return "COMPATFLIP";
    case COMPAT_SWAP:return "COMPAT SWAP";
    case COMPATFLIP_SWAP:return "COMPATFLIP SWAP";
    case ROTATE_90:return "ROTATE 90";
    case ROTATE_270:return "ROTATE 270";
    case ROTATE_0:return "ROTATE 0";
    case ROTATE_180:return "ROTATE 180";
    case PORTRAIT:return "PORTRAIT";
    case PORTRAITFLIP:return "PORTRAITFLIP";
    case PORTRAIT_SWAP:return "PORTRAIT SWAP";
    case PORTRAITFLIP_SWAP:return "PORTRAITFLIP SWAP";
    default:return "NORMAL";
  }
}
inline bool parse(const char *cmd,Mode &m) {
  if(!strcmp(cmd,"LANDSCAPE")){m=NORMAL;return true;}
  if(!strcmp(cmd,"LANDSCAPEFLIP")){m=FLIP;return true;}
  for(uint8_t i=NORMAL;i<=LAST;++i) {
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
inline int16_t scalePortrait(int16_t v) { return int16_t(int32_t(v)*3/4); }
// Preserve the full logical composition in portrait mode, 240x180 centered
// in the native 240x320 address space. Bounds are clipped before mapping.
inline Rect fit(Rect r) {
  const int16_t x=scalePortrait(r.x),y=scalePortrait(r.y);
  return {x,int16_t(y+70),int16_t(scalePortrait(r.x+r.w)-x),int16_t(scalePortrait(r.y+r.h)-y)};
}
inline Rect map(Rect r,Mode m) {
  if(legacyPortrait(m))return portrait(r,reverse(m));
  if(fitPortrait(m))return fit(r);
  return r;
}
inline uint16_t color(uint16_t c,bool swapRB) {
  if(!swapRB)return c;
  return uint16_t(((c&0xf800)>>11)|(c&0x07e0)|((c&0x001f)<<11));
}
}
