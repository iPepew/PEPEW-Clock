#pragma once
// PEPEW Clock 1.5.6 experimental SD diagnostics.
// SD and TFT share SPI; only the Arduino loop calls drain(), so bus access
// is serialized with display drawing. Producers enqueue without SD I/O.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <stdarg.h>
#include <time.h>

namespace SdTrace {
constexpr int kSdCs=16;
constexpr int kSdMiso=15;
constexpr uint32_t kSdHz=8000000;
constexpr size_t kQueueLen=96;
constexpr size_t kSerialOnlyQueueLen=24; // Preserve ~17 KB heap without a microSD card.
struct Record {
  uint32_t uptimeMs;
  uint32_t unixSeconds;
  char message[224];
};
static QueueHandle_t queue=nullptr;
static File file;
static bool ready=false;
static uint32_t failedEntries=0;
static uint32_t fileWriteErrors=0;
static uint32_t lastFlush=0;
static char fileName[24]="";

inline void event(const char *format, ...) {
  if(!queue) return;
  Record r={};
  r.uptimeMs=millis();
  const time_t t=time(nullptr);
  r.unixSeconds=(t>1700000000)?(uint32_t)t:0;
  va_list ap;va_start(ap,format);
  vsnprintf(r.message,sizeof(r.message),format,ap);
  va_end(ap);
  if(xQueueSend(queue,&r,0)!=pdTRUE)
    __atomic_fetch_add(&failedEntries,1U,__ATOMIC_RELAXED);
}
inline bool begin() {
  // SPI.begin(SCK, MISO, MOSI, TFT_CS) has already run in setup().
  // Select lines for TFT and SD must be wired independently.
  pinMode(kSdCs,OUTPUT);digitalWrite(kSdCs,HIGH);
  const bool cardMounted=SD.begin(kSdCs,SPI,kSdHz);
  // A 96-element queue consumed ~22 KB even when no microSD was mounted.
  // Keep the Serial trace, but use a smaller queue on SD-less clocks.
  queue=xQueueCreate(cardMounted?kQueueLen:kSerialOnlyQueueLen,sizeof(Record));
  if(!queue) {Serial.println("[SD] queue allocation failed");return false;}
  if(!cardMounted) {
    Serial.printf("[SD] mount failed; USB serial logging active (%u entries)\n",
                  (unsigned)kSerialOnlyQueueLen);
    return false;
  }
  bool nameFound=false;
  for(unsigned n=0;n<1000;n++) {
    snprintf(fileName,sizeof(fileName),"/P156_%03u.LOG",n);
    if(!SD.exists(fileName)) {nameFound=true;break;}
  }
  if(!nameFound) {Serial.println("[SD] no unused log filename");return false;}
  file=SD.open(fileName,FILE_WRITE);
  if(!file) {Serial.println("[SD] unable to open log");return false;}
  file.println("# PEPEW Clock 1.5.6 SD diagnostic log");
  file.println("# columns: uptime_ms<TAB>unix_seconds<TAB>event");
  file.flush();
  ready=true;lastFlush=millis();
  Serial.printf("[SD] log ready %s\n",fileName);
  event("BOOT\tfirmware=1.5.6\tSD_CS=%d\tSD_MISO=%d",kSdCs,kSdMiso);
  return true;
}
inline void drain() {
  if(!queue) return;
  Record r;
  // Limit synchronous work to avoid long latency in the network/UI loop.
  for(int n=0;n<8 && xQueueReceive(queue,&r,0)==pdTRUE;n++) {
    Serial.printf("[SDLOG] %lu\t%lu\t%s\n",
       (unsigned long)r.uptimeMs,(unsigned long)r.unixSeconds,r.message);
    if(ready && file.printf("%lu\t%lu\t%s\n",
       (unsigned long)r.uptimeMs,(unsigned long)r.unixSeconds,r.message)<=0) {
      ++fileWriteErrors;
    }
  }
  const uint32_t now=millis();
  if(ready && now-lastFlush>=4000U) {file.flush();lastFlush=now;}
}
inline uint32_t dropped() {return __atomic_load_n(&failedEntries,__ATOMIC_RELAXED);}
inline uint32_t errors() {return fileWriteErrors;}
inline uint32_t queued() {return queue?uxQueueMessagesWaiting(queue):0;}
inline bool active() {return ready;}
} // namespace SdTrace
