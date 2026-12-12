/*
 * PEPEW Clock v1.6.3: signed GitHub Releases OTA + English TFT status.
 * SHA-256 and signed manifest, HTTPS CA validation, two OTA app slots.
 * The bootloader in standard Arduino core may NOT have automatic crash rollback.
 * This module includes a limited application-level trial/rollback mechanism.
 * GPL-3.0-or-later.
 */
// ESP32 Arduino core 3.3.12+ provides the built-in Mozilla CA bundle.
// v3.3.13 is the pinned and CI-validated toolchain for PEPEW Clock.
// Core 2.x lacks both useBuiltinCACertBundle() and NetworkClient.
#include <esp_arduino_version.h>
#if !defined(ESP_ARDUINO_VERSION_MAJOR)
  #error "PEPEW Clock: ESP32 core version unknown. Install 'esp32 by Espressif Systems' v3.3.13 in Arduino IDE Board Manager."
#elif ESP_ARDUINO_VERSION_MAJOR < 3
  #error "PEPEW Clock: ESP32 Core 2.x is unsupported. Install 'esp32 by Espressif Systems' v3.3.13. Do not select 'Arduino ESP32 Boards'."
#elif ESP_ARDUINO_VERSION_MAJOR == 3 && ESP_ARDUINO_VERSION_MINOR < 3
  #error "PEPEW Clock: ESP32 Core < 3.3.12 lacks secure OTA CA bundle support. Install Espressif esp32 v3.3.13."
#elif ESP_ARDUINO_VERSION_MAJOR == 3 && ESP_ARDUINO_VERSION_MINOR == 3 && ESP_ARDUINO_VERSION_PATCH < 12
  #error "PEPEW Clock: ESP32 Core < 3.3.12 lacks useBuiltinCACertBundle(). Install Espressif esp32 v3.3.13."
#endif
#include "clock_ota.h"
#include "serial_trace.h"
#include "ota_public_key.h"
#include "sha256_compat.h"
#include "network_guard.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <Preferences.h>
#include <cJSON.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_heap_caps.h>
#include <mbedtls/pk.h>
#include <mbedtls/md.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <ctype.h>
#include <time.h>
#include <math.h>
#include <string.h>

namespace {
constexpr char kBoard[] = "ESP32S3-N16R8-ILI9341";
constexpr char kChannel[] = "stable";
constexpr char kManifestUrl[] = "https://raw.githubusercontent.com/iPepew/PEPEW-Clock/main/ota/stable.json";
constexpr char kReleasePrefix[] = "https://github.com/iPepew/PEPEW-Clock/releases/download/";
constexpr uint32_t kFirstCheckMs = 180000;        // first check after 3 minutes
constexpr uint32_t kCheckIntervalMs = 6UL*60*60*1000; // then every six hours
constexpr uint32_t kRetryIntervalMs = 30UL*60*1000;
constexpr uint32_t kHealthWindowMs = 120000;
constexpr uint32_t kMaxImageSize = 0x300000;     // 3MB per OTA slot
const char *gVersion = "1.6.8";
volatile bool gSuspended = false;
bool gTrial = false;
bool gReady = false;
uint32_t gStartup = 0;
TaskHandle_t gTask = nullptr;
ClockOtaTransferHook gTransferHook = nullptr;
// One writer (OTA Core 0); byte-size UI snapshots are read by TFT Core 1.
volatile uint8_t gUiStage = OTA_UI_IDLE;
volatile uint8_t gUiProgress = 0;
volatile uint32_t gUiChangedAt = 0;
void setUi(ClockOtaUiStage stage, uint8_t percent=0) {
  gUiProgress = percent>100 ? 100 : percent;
  gUiChangedAt = millis();
  gUiStage = static_cast<uint8_t>(stage);
  SerialTrace::event("OTA_UI\tstage=%u percent=%u",(unsigned)stage,(unsigned)gUiProgress);
}

struct Manifest {
  String board, channel, version, sha, url, signature;
  uint32_t size = 0;
  bool enabled = false;
};

bool validHex(const String &s, size_t expectedChars) {
  if(s.length()!=expectedChars) return false;
  for(size_t i=0;i<s.length();i++) if(!isxdigit((unsigned char)s[i])) return false;
  return true;
}
int nibbleHex(char c) {
  if(c>='0'&&c<='9')return c-'0';
  if(c>='a'&&c<='f')return c-'a'+10;
  if(c>='A'&&c<='F')return c-'A'+10;
  return -1;
}
size_t bytesFromHex(const String &s,uint8_t *dest,size_t cap) {
  if((s.length()&1)!=0 || s.length()/2>cap)return 0;
  for(size_t i=0;i<s.length()/2;i++) {
    int hi=nibbleHex(s[i*2]),lo=nibbleHex(s[i*2+1]);
    if(hi<0||lo<0)return 0;
    dest[i]=(uint8_t)((hi<<4)|lo);
  }
  return s.length()/2;
}
String toHex(const uint8_t *digest,size_t size) {
  const char chars[]="0123456789abcdef";
  String out;out.reserve(size*2);
  for(size_t i=0;i<size;i++) {out+=chars[digest[i]>>4];out+=chars[digest[i]&15];}
  return out;
}

bool parseThree(const String &s,int v[3]) {
  if(s.length()==0 || s.length()>20)return false;
  int i=0,n=0;v[0]=v[1]=v[2]=0;
  while(i<(int)s.length()) {
    if(n>=3 || !isdigit((unsigned char)s[i]))return false;
    int value=0, digits=0;
    while(i<(int)s.length() && isdigit((unsigned char)s[i])) {
      if(++digits>5)return false;
      value=value*10+(s[i++]-'0');
    }
    v[n++]=value;
    if(i==(int)s.length())break;
    if(s[i++]!='.')return false;
    if(i==(int)s.length())return false;
  }
  return n==3;
}
bool newerVersion(const String &remote) {
  int a[3],b[3];
  if(!parseThree(remote,a) || !parseThree(gVersion,b))return false;
  for(int i=0;i<3;i++) {if(a[i]>b[i])return true; if(a[i]<b[i])return false;}
  return false;
}
String canonical(const Manifest &m) {
  // Exact matching format in scripts/sign_ota_manifest.py.
  String s="PEPEW-CLOCK-OTA-V1\n";
  s+=m.board+"\n"+m.channel+"\n"+m.version+"\n";
  s+=String(m.size)+"\n"+m.sha+"\n"+m.url+"\n";
  s+=(m.enabled?"true\n":"false\n");
  return s;
}
bool signedManifest(const Manifest &m) {
  // P-256 ECDSA signature in ASN.1 DER, encoded as hex. No token on device.
  if(m.signature.length()<120 || m.signature.length()>160 || !validHex(m.signature,m.signature.length()))return false;
  uint8_t sig[80]={};
  const size_t sigLen=bytesFromHex(m.signature,sig,sizeof(sig));
  if(sigLen<64 || sigLen>80)return false;
  String text=canonical(m);
  uint8_t digest[32];
  pepew_sha256((const uint8_t*)text.c_str(),text.length(),digest);
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int rc=mbedtls_pk_parse_public_key(&pk,(const unsigned char *)PEPEW_OTA_PUBLIC_KEY,
                                     strlen(PEPEW_OTA_PUBLIC_KEY)+1);
  if(rc==0) rc=mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,digest,sizeof(digest),sig,sigLen);
  mbedtls_pk_free(&pk);
  return rc==0;
}
bool parseManifest(const String &json,Manifest &m) {
  if(json.length()>2048 || !pepewJsonShape(json.c_str(),json.length(),16))return false;
  cJSON *doc=cJSON_ParseWithOpts(json.c_str(),nullptr,1);
  if(!doc)return false;
  auto getStr=[doc](const char *key)->String{
    const char *s=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc,key));
    return s?String(s):String();
  };
  cJSON *schema=cJSON_GetObjectItemCaseSensitive(doc,"schema");
  cJSON *bytes=cJSON_GetObjectItemCaseSensitive(doc,"size");
  cJSON *enabled=cJSON_GetObjectItemCaseSensitive(doc,"enabled");
  bool exactFields=cJSON_IsObject(doc)&&cJSON_GetArraySize(doc)==9;
  const char *names[]={"board","channel","version","sha256","url","signature"};
  for(const char *name:names) exactFields=exactFields && cJSON_IsString(cJSON_GetObjectItemCaseSensitive(doc,name));
  const bool valid=exactFields&&cJSON_IsNumber(schema)&&schema->valuedouble==1 &&
                   cJSON_IsNumber(bytes)&&bytes->valuedouble>=0 &&
                   bytes->valuedouble<=kMaxImageSize &&
                   (cJSON_IsTrue(enabled)||cJSON_IsFalse(enabled));
  if(valid) {
    m.board=getStr("board");m.channel=getStr("channel");m.version=getStr("version");
    m.sha=getStr("sha256");m.url=getStr("url");m.signature=getStr("signature");
    m.enabled=cJSON_IsTrue(enabled);m.size=(uint32_t)bytes->valuedouble;
  }
  const bool integral=valid && bytes->valuedouble==floor(bytes->valuedouble);
  cJSON_Delete(doc);
  int parts[3]={};
  return integral && m.board==kBoard && m.channel==kChannel && parseThree(m.version,parts);
}

bool otaPartitionsReady() {
  const esp_partition_t *running=esp_ota_get_running_partition();
  const esp_partition_t *dest=esp_ota_get_next_update_partition(nullptr);
  bool isOta=running && (running->subtype==ESP_PARTITION_SUBTYPE_APP_OTA_0 ||
                         running->subtype==ESP_PARTITION_SUBTYPE_APP_OTA_1);
  return isOta && dest && dest!=running && dest->size>=kMaxImageSize;
}

bool downloadAndApply(const Manifest &m) {
  if(gSuspended || WiFi.status()!=WL_CONNECTED || !otaPartitionsReady()) {
    setUi(OTA_UI_FAILED);return false;
  }
  setUi(OTA_UI_STOPPING);
  SerialTrace::event("OTA_MEMORY\tphase=before_stop internalFree=%u internalLargest=%u",
    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
  // Release the Stratum socket and wait until the independent market-price
  // HTTPS fetch has stopped. A second simultaneous TLS session can exhaust
  // internal heap even when ordinary mining has ~140 KB free.
  if(gTransferHook && !gTransferHook(true)) {
    Serial.println("[OTA] transfer deferred: network workers not quiescent");
    gTransferHook(false);
    setUi(OTA_UI_FAILED);
    return false;
  }
  struct TransferGuard {
    bool committed=false;
    ~TransferGuard() {
      if(!committed)setUi(OTA_UI_FAILED);
      if(gTransferHook)gTransferHook(false);
    }
  } transferGuard;
  setUi(OTA_UI_PREPARING);
  SerialTrace::event("OTA_MEMORY\tphase=transfer_prepared freeHeap=%u maxAlloc=%u internalFree=%u internalLargest=%u taskStackFree=%u",
    ESP.getFreeHeap(),ESP.getMaxAllocHeap(),
    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
    (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  const esp_partition_t *running=esp_ota_get_running_partition();
  WiFiClientSecure net;
  net.useBuiltinCACertBundle();
  // ESP32 Arduino Core 3.3.13 allocates TLS buffers internally; do not call
  // unsupported setBufferSizes() or compromise CA certificate verification.
  HTTPClient https;
  https.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  https.setRedirectLimit(5);
  https.setConnectTimeout(7000);https.setTimeout(10000);
  if(!https.begin(net,m.url)) {Serial.println("[OTA] firmware HTTPS begin failed");return false;}
  const uint32_t started=millis();
  const int status=https.GET();
  const int receivedLength=https.getSize();
  const uint32_t remaining=ESP.getFreeHeap();
  const uint32_t maxAlloc=ESP.getMaxAllocHeap();
  SerialTrace::event("OTA_HTTP\tstage=firmware http=%d length=%d expected=%lu elapsedMs=%lu freeHeap=%u maxAlloc=%u internalFree=%u taskStackFree=%u",
    status,receivedLength,(unsigned long)m.size,
    (unsigned long)(millis()-started),remaining,maxAlloc,
    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
    (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  if(status!=HTTP_CODE_OK || receivedLength!=(int)m.size) {
    char tlsError[160]={};
    net.lastError(tlsError,sizeof(tlsError));
    Serial.printf("[OTA] download rejected HTTP=%d length=%d expected=%lu tls=%s\n",
      status,receivedLength,(unsigned long)m.size,tlsError);
    https.end();return false;
  }
  // Keep the existing safety margin. Lowering it masked the actual source
  // of the 1.5.4 failure and risks a partial update on 1.5.6.
  if(remaining<50000) {
    SerialTrace::event("OTA_MEMORY\tresult=INSUFFICIENT freeHeap=%u maxAlloc=%u requiredFree=50000",
      remaining,maxAlloc);
    https.end();return false;
  }
  if(!Update.begin(m.size,U_FLASH)) {
    Serial.printf("[OTA] Update.begin failed: %s\n",Update.errorString());
    https.end();return false;
  }
  setUi(OTA_UI_DOWNLOADING,0);
  NetworkClient *stream=https.getStreamPtr();
  pepew_sha256_ctx hash;pepew_sha256_init(&hash);
  uint8_t buf[2048];uint32_t done=0;uint32_t lastProgress=0;
  uint32_t lastGood=millis();bool good=true;
  while(done<m.size) {
    if(gSuspended || WiFi.status()!=WL_CONNECTED) {good=false;break;}
    int available=stream->available();
    if(available>0) {
      uint32_t n=(uint32_t)available;
      if(n>sizeof(buf))n=sizeof(buf);
      if(n>m.size-done)n=m.size-done;
      int nr=stream->read(buf,n);
      if(nr>0) {
        pepew_sha256_update(&hash,buf,nr);
        if(Update.write(buf,nr)!=(size_t)nr) {good=false;break;}
        done+=(uint32_t)nr;lastGood=millis();
        // Real firmware bytes written to the inactive OTA slot, not a fake timer.
        const uint8_t pct=(uint8_t)((uint64_t)done*100ULL/m.size);
        if(pct!=gUiProgress) {gUiProgress=pct;}
        // Five reports per megabyte: enough for a diagnostic without
        // making the hash worker or Serial transport a bottleneck.
        if(done-lastProgress>=262144U || done==m.size) {
          lastProgress=done;
          SerialTrace::event("OTA_PROGRESS\treceived=%lu total=%lu percent=%u freeHeap=%u",
            (unsigned long)done,(unsigned long)m.size,
            (unsigned)(done*100UL/m.size),ESP.getFreeHeap());
        }
      }
    } else if(!stream->connected() || millis()-lastGood>12000) {good=false;break;}
    vTaskDelay(pdMS_TO_TICKS(1));
  }
  https.end();
  if(!good || done!=m.size) {
    Serial.printf("[OTA] download incomplete %lu/%lu\n",(unsigned long)done,(unsigned long)m.size);
    Update.abort();return false;
  }
  setUi(OTA_UI_VERIFYING,100);
  uint8_t digest[32];pepew_sha256_final(&hash,digest);
  if(!toHex(digest,32).equalsIgnoreCase(m.sha)) {
    Serial.println("[OTA] SHA256 MISMATCH: update aborted");Update.abort();return false;
  }
  // Record the preceding OTA slot for app-level recovery BEFORE changing otadata.
  Preferences p;
  if(!p.begin("pepew-ota",false)) {Update.abort();return false;}
  if(p.putString("prev",running->label)!=strlen(running->label) || p.putUChar("tries",0)!=1 || p.putBool("trial",true)!=1) {
    p.end();Update.abort();return false;
  }
  p.end();
  if(!Update.end(false)) {
    Serial.printf("[OTA] Update.end failed: %s\n",Update.errorString());
    Preferences q;if(q.begin("pepew-ota",false)){q.putBool("trial",false);q.end();}
    return false;
  }
  SerialTrace::event("OTA\tstate=VERIFIED version=%s bytes=%lu sha256=OK signature=OK action=RESTART",
    m.version.c_str(),(unsigned long)m.size);
  transferGuard.committed=true;
  setUi(OTA_UI_RESTARTING,100);
  vTaskDelay(pdMS_TO_TICKS(1200));
  ESP.restart();return true;
}

// Destroy the manifest TLS client before allocating the firmware TLS client.
// In v1.5.4/1.5.5 both objects were in checkOnce()'s scope during the
// download; https.end() does not guarantee complete mbedTLS object release.
bool fetchManifestJson(String &json) {
  WiFiClientSecure net;
  net.useBuiltinCACertBundle();
  HTTPClient https;
  https.setConnectTimeout(8000);https.setTimeout(10000);
  if(!https.begin(net,kManifestUrl)) {
    Serial.println("[OTA] manifest HTTPS begin failed");
    return false;
  }
  const uint32_t started=millis();
  const int status=https.GET();
  const int length=https.getSize();
  if(status==HTTP_CODE_OK && length>0 && length<=2048 && json.reserve(length)) {
    NetworkClient *stream=https.getStreamPtr();
    const uint32_t bodyStarted=millis();
    while(json.length()<static_cast<size_t>(length) && millis()-bodyStarted<10000UL) {
      if(stream->available()) {
        const int c=stream->read();
        if(c<=0 || !json.concat(static_cast<char>(c))) {json="";break;}
      } else {
        if(!stream->connected())break;
        vTaskDelay(pdMS_TO_TICKS(1));
      }
    }
    if(json.length()!=static_cast<size_t>(length)) json="";
  }
  char tlsError[160]={};
  if(status!=HTTP_CODE_OK)net.lastError(tlsError,sizeof(tlsError));
  SerialTrace::event("OTA_HTTP\tstage=manifest http=%d length=%d received=%u elapsedMs=%lu freeHeap=%u maxAlloc=%u tls=%s",
    status,length,(unsigned)json.length(),(unsigned long)(millis()-started),
    ESP.getFreeHeap(),ESP.getMaxAllocHeap(),tlsError);
  https.end();
  if(status!=HTTP_CODE_OK || json.isEmpty()) {
    Serial.printf("[OTA] manifest unavailable HTTP=%d\n",status);
    return false;
  }
  return true;
}
bool checkOnce() {
  SerialTrace::event("OTA_CHECK\tversion=%s wifi=%d suspended=%u partitionsReady=%u epoch=%ld heap=%u maxAlloc=%u",
    gVersion,(int)WiFi.status(),(unsigned)gSuspended,
    (unsigned)otaPartitionsReady(),(long)time(nullptr),ESP.getFreeHeap(),ESP.getMaxAllocHeap());
  if(gSuspended || WiFi.status()!=WL_CONNECTED || !otaPartitionsReady())return false;
  if(time(nullptr)<1700000000) {Serial.println("[OTA] clock not synchronized, skipping TLS");return false;}
  String json;
  if(!fetchManifestJson(json))return false;
  // fetchManifestJson's local TLS/HTTP objects have been destructed here.
  SerialTrace::event("OTA_MEMORY\tphase=manifest_released freeHeap=%u maxAlloc=%u",
    ESP.getFreeHeap(),ESP.getMaxAllocHeap());
  Manifest m;
  if(!parseManifest(json,m)) {Serial.println("[OTA] invalid manifest schema/board");return false;}
  if(!signedManifest(m)) {Serial.println("[OTA] MANIFEST SIGNATURE INVALID");return false;}
  if(!m.enabled) {
    if(m.size!=0 || m.sha.length()!=0 || m.url.length()!=0)return false;
    SerialTrace::event("OTA_CHECK\tresult=CHANNEL_DISABLED");return true;
  }
  const String expectedUrl=String(kReleasePrefix)+"v"+m.version+"/PEPEW-Clock-ESP32S3.bin";
  if(m.size<100000 || m.size>kMaxImageSize || !validHex(m.sha,64) || m.url!=expectedUrl) {
    Serial.println("[OTA] unsafe/incompatible update fields");return false;
  }

  if(!newerVersion(m.version)) {SerialTrace::event("OTA_CHECK\tresult=UP_TO_DATE current=%s remote=%s",gVersion,m.version.c_str());return true;}
  SerialTrace::event("OTA_CHECK\tresult=SIGNED_UPDATE_AVAILABLE current=%s remote=%s bytes=%lu signature=ECDSA_P256_VALID",
    gVersion,m.version.c_str(),(unsigned long)m.size);
  setUi(OTA_UI_AVAILABLE);
  vTaskDelay(pdMS_TO_TICKS(1100));
  return downloadAndApply(m);
}
void otaTask(void *) {
  vTaskDelay(pdMS_TO_TICKS(kFirstCheckMs));
  for(;;) {
    bool ok=checkOnce();
    const uint32_t next=ok?kCheckIntervalMs:kRetryIntervalMs;
    const uint32_t started=millis();
    SerialTrace::event("OTA_SCHEDULE\tcheck_ok=%u interval_ms=%lu next_due_uptime_ms=%lu",
      (unsigned)ok,(unsigned long)next,(unsigned long)(started+next));
    // Re-check periodically without reboot; millis() subtraction is rollover-safe.
    while((uint32_t)(millis()-started)<next)vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
} // namespace

ClockOtaUiStage clockOtaGetUiStage() {
  const ClockOtaUiStage stage=static_cast<ClockOtaUiStage>(gUiStage);
  if((stage==OTA_UI_FAILED || stage==OTA_UI_SUCCESS) &&
     (uint32_t)(millis()-gUiChangedAt)>=5000UL)return OTA_UI_IDLE;
  return stage;
}
uint8_t clockOtaGetUiProgress() {return gUiProgress;}

void clockOtaSuspend(bool suspended) {gSuspended=suspended;}
void clockOtaSetTransferHook(ClockOtaTransferHook hook) {gTransferHook=hook;}

void clockOtaEarlyBoot(const char *version) {
  gVersion=version;
  gStartup=millis();
  Preferences p;
  if(!p.begin("pepew-ota",false))return;
  gTrial=p.getBool("trial",false);
  if(gTrial) {
    String prev=p.getString("prev","");
    const esp_partition_t *running=esp_ota_get_running_partition();
    if(running && prev==running->label) {
      // The previous app is running again; clear a stale trial marker.
      p.putBool("trial",false);p.putUChar("tries",0);gTrial=false;
      Serial.println("[OTA] already running previous partition; cleared trial");
    } else {
      uint8_t tries=p.getUChar("tries",0);
      if(tries<250)tries++;
      p.putUChar("tries",tries);
      Serial.printf("[OTA] probation boot attempt %u/3\n",(unsigned)tries);
      if(tries>=3 && prev.length()) {
        const esp_partition_t *old=esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                         ESP_PARTITION_SUBTYPE_ANY,prev.c_str());
        if(old && esp_ota_set_boot_partition(old)==ESP_OK) {
          Serial.println("[OTA] restoring previous app slot");
          p.putBool("trial",false);p.end();delay(100);ESP.restart();
        }
      }
    }
  }
  p.end();
}
void clockOtaHealthTick(bool selfTestsAndWorkerOK) {
  if(!gTrial || gReady || !selfTestsAndWorkerOK || millis()-gStartup<kHealthWindowMs)return;
  const esp_partition_t *running=esp_ota_get_running_partition();
  if(running) {
    esp_ota_img_states_t state;
    if(esp_ota_get_state_partition(running,&state)==ESP_OK && state==ESP_OTA_IMG_PENDING_VERIFY &&
       esp_ota_mark_app_valid_cancel_rollback()!=ESP_OK)return;
  }
  Preferences p;
  if(!p.begin("pepew-ota",false))return;
  const bool cleared=p.putUChar("tries",0)==1 && p.putBool("trial",false)==1;
  p.end();
  if(!cleared)return;
  gReady=true;gTrial=false;
  setUi(OTA_UI_SUCCESS,100);
  Serial.println("[OTA] probation complete: app operational");
}
void clockOtaStart() {
  if(!otaPartitionsReady()) {
    Serial.println("[OTA] DISABLED: two 3MB OTA slots and running ota_0/ota_1 required");
    return;
  }
  // TLS allocations are heap-backed; reserve a leaner OTA task stack to
  // reclaim 8 KiB internal RAM. Validate stack headroom on device.
  if(!gTask && xTaskCreatePinnedToCore(otaTask,"pepew_ota",12288,nullptr,1,&gTask,0)!=pdPASS)
    Serial.println("[OTA] background task creation failed");
  else SerialTrace::event("OTA\tstate=WATCHING channel=%s firstCheckMs=%lu successIntervalMs=%lu failureRetryMs=%lu",
    kChannel,(unsigned long)kFirstCheckMs,(unsigned long)kCheckIntervalMs,(unsigned long)kRetryIntervalMs);
}

void clockOtaFatalBootFailure() {
  if(!gTrial)return;
  Preferences p;
  if(!p.begin("pepew-ota",false))return;
  String previous=p.getString("prev","");
  const esp_partition_t *old=esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                         ESP_PARTITION_SUBTYPE_ANY,previous.c_str());
  if(previous.length() && old && esp_ota_set_boot_partition(old)==ESP_OK) {
    Serial.println("[OTA] hash self-test failed on trial image; reverting to previous app");
    p.putBool("trial",false);p.end();delay(150);ESP.restart();
  }
  p.end();
}