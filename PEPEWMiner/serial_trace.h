#pragma once
// PEPEW Clock: lightweight USB-Serial-only diagnostic events.
// No microSD support, SD.h, file I/O, or FreeRTOS logging queue.
// The serial console is already used by the firmware for mining diagnostics.
#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>

namespace SerialTrace {
inline void event(const char *format, ...) {
  if(!format) return;
  char message[224];
  va_list ap;
  va_start(ap,format);
  vsnprintf(message,sizeof(message),format,ap);
  va_end(ap);
  Serial.printf("[DIAG] %lu\t%s\n",(unsigned long)millis(),message);
}
} // namespace SerialTrace
