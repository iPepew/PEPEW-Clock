#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "tft_profile.h"

// Use portrait-addressed physical RAM and rotate all primitives in software.
// No full-frame buffer; bitmap rows use at most 640 bytes of stack.
class PepewPortraitGfx : public Adafruit_GFX {
  Adafruit_ILI9341 &panel;
  PepewTft::Mode profile=PepewTft::COMPAT;
public:
  explicit PepewPortraitGfx(Adafruit_ILI9341 &p):Adafruit_GFX(320,240),panel(p){}
  void setProfile(PepewTft::Mode m) { profile=m; }
  void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override {
    PepewTft::Rect r={x,y,w,h};
    if(!PepewTft::clip(r))return;
    r=PepewTft::portrait(r,PepewTft::reverse(profile));
    panel.fillRect(r.x,r.y,r.w,r.h,PepewTft::color(c,PepewTft::swap(profile)));
  }
  void drawPixel(int16_t x,int16_t y,uint16_t c) override { fillRect(x,y,1,1,c); }
  void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override { fillRect(x,y,w,1,c); }
  void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override { fillRect(x,y,1,h,c); }
  void fillScreen(uint16_t c) override { panel.fillScreen(PepewTft::color(c,PepewTft::swap(profile))); }
  void drawPortraitBitmap(int16_t x,int16_t y,const uint16_t *pixels,int16_t w,int16_t h) {
    PepewTft::Rect r={x,y,w,h};
    if(!pixels || !PepewTft::clip(r))return;
    const bool flip=PepewTft::reverse(profile),swapRB=PepewTft::swap(profile);
    uint16_t row[320];
    for(int16_t j=0;j<r.h;++j) {
      const int32_t offset=(int32_t(r.y)+j-y)*w+(r.x-x);
      for(int16_t i=0;i<r.w;++i) {
        const int16_t index=flip?r.w-1-i:i;
        row[index]=PepewTft::color(pgm_read_word(pixels+offset+i),swapRB);
      }
      PepewTft::Rect dest=PepewTft::portrait({r.x,int16_t(r.y+j),r.w,1},flip);
      panel.drawRGBBitmap(dest.x,dest.y,row,dest.w,dest.h);
      yield(); // Compatibility drawing must not monopolize the core.
    }
  }
};

// Native mode delegates to the original library and fast drawing path. Only
// explicitly selected compatibility profiles use software-rotated primitives.
class PepewDisplay {
  Adafruit_ILI9341 panel;
  PepewPortraitGfx compat;
  PepewTft::Mode profile=PepewTft::NORMAL;
  bool software() const { return PepewTft::software(profile); }
public:
  PepewDisplay(int8_t cs,int8_t dc,int8_t rst):panel(cs,dc,rst),compat(panel){}
  void begin(PepewTft::Mode m) {
    profile=PepewTft::valid(uint8_t(m));compat.setProfile(profile);
    panel.begin(PepewTft::spiHz(profile));
    delay(25);
    panel.setRotation(PepewTft::rotation(profile));
    delay(25);
    // Reassert MADCTL after the panel has settled; some modules miss the first write.
    panel.setRotation(PepewTft::rotation(profile));
    delay(10);
  }
  void fillScreen(uint16_t c){if(software())compat.fillScreen(c);else panel.fillScreen(c);}
  void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c){if(software())compat.fillRect(x,y,w,h,c);else panel.fillRect(x,y,w,h,c);}
  void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c){if(software())compat.drawFastHLine(x,y,w,c);else panel.drawFastHLine(x,y,w,c);}
  void drawLine(int16_t x,int16_t y,int16_t a,int16_t b,uint16_t c){if(software())compat.drawLine(x,y,a,b,c);else panel.drawLine(x,y,a,b,c);}
  void fillRoundRect(int16_t x,int16_t y,int16_t w,int16_t h,int16_t r,uint16_t c){if(software())compat.fillRoundRect(x,y,w,h,r,c);else panel.fillRoundRect(x,y,w,h,r,c);}
  void drawRoundRect(int16_t x,int16_t y,int16_t w,int16_t h,int16_t r,uint16_t c){if(software())compat.drawRoundRect(x,y,w,h,r,c);else panel.drawRoundRect(x,y,w,h,r,c);}
  void fillCircle(int16_t x,int16_t y,int16_t r,uint16_t c){if(software())compat.fillCircle(x,y,r,c);else panel.fillCircle(x,y,r,c);}
  void drawRGBBitmap(int16_t x,int16_t y,const uint16_t *p,int16_t w,int16_t h){if(software())compat.drawPortraitBitmap(x,y,p,w,h);else panel.drawRGBBitmap(x,y,p,w,h);}
  void setTextWrap(bool v){if(software())compat.setTextWrap(v);else panel.setTextWrap(v);}
  void setTextSize(uint8_t v){if(software())compat.setTextSize(v);else panel.setTextSize(v);}
  void setTextColor(uint16_t c){if(software())compat.setTextColor(c);else panel.setTextColor(c);}
  void setCursor(int16_t x,int16_t y){if(software())compat.setCursor(x,y);else panel.setCursor(x,y);}
  template<class T> size_t print(const T &v){return software()?compat.print(v):panel.print(v);}
};
