#pragma once
// PEPEW Clock v1.5.6: USB CDC/UART diagnostic console, no microSD.
// A fixed-size stack buffer avoids dynamic allocations during mining.
// Lines use a stable timestamp/category/payload format for human review and parsers.
#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace SerialTrace {
inline bool &verboseFlag() {
  static bool enabled=false;
  return enabled;
}
inline bool verboseEnabled() {return verboseFlag();}
inline void setVerbose(bool enabled) {verboseFlag()=enabled;}

inline void event(const char *format, ...) {
  if(!format)return;
  char message[384];
  va_list ap;va_start(ap,format);
  vsnprintf(message,sizeof(message),format,ap);
  va_end(ap);
  // Existing telemetry uses "CATEGORY<TAB>key=value" formatting.
  // Preserve all fields while giving every event a consistent prefix.
  char *payload=strchr(message,'\t');
  if(payload) {
    *payload++='\0';
    Serial.printf("[PEPEW][%8lu ms][%-12.12s] %s\n",
                  (unsigned long)millis(),message,payload);
  } else {
    Serial.printf("[PEPEW][%8lu ms][%-12.12s]\n",
                  (unsigned long)millis(),message);
  }
}
} // namespace SerialTrace
