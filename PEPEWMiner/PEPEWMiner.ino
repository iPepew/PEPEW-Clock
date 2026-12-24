// PEPEW Clock 1.8.0 — ESP32-S3 N16R8 + 2.8" ILI9341 320x240
// Based on the PEPEW Miner v1.2 working Stratum/HooHash experimental source.
// GPL-3.0-or-later. Preserve existing license notices; release via signed OTA only.
#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "pepew_display.h"
#include <esp_timer.h>
#include <esp_system.h>
#include "sha256_compat.h"
#include <cJSON.h>
#include <algorithm>
#include <vector>
#include <math.h>
#include <time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "check.h"
#include "pepew_icons.h"
#include "clock_ota.h"
#include "serial_trace.h"
#include "miner_snapshot.h"
#include "network_guard.h"
#include "lan_diagnostics.h"
#include "pool_rate_window.h"
#include "pool_trial.h"
#include "stratum_header.h"
#include "session_guard.h"
static SessionGuard sessionGuard;
static bool keepaliveEnabled=false;
#include "stratum_recovery.h"
#include "stratum_jobs.h"
#include "stratum_pacing.h"
#include "stratum_metrics.h"
#include "stratum_transport.h"
#include "pool_failover.h"
#include "mining_recovery.h"
#include "mining_config.h"
#include "diagnostic_clock.h"
#include "web_theme.h"
#include "pepew_qr.h"
#include "pepew_timezone.h"
#include <DNSServer.h>
#include <esp_wifi.h>
#include <esp_ota_ops.h>
#include <esp_heap_caps.h>
#include <ctype.h>
#include <atomic>

#define FW_VERSION "1.8.4"
#define PEPEW_BENCHMARK_BUILD FW_VERSION
// The WORKING wiring verified with v1.4.x. DO NOT use the old v1.2 ZIP pin order.
#define TFT_CS   10
#define TFT_RST  11
#define TFT_DC   12
#define TFT_MOSI 13
#define TFT_SCK  14

static const uint16_t BLACK=ILI9341_BLACK;
static const uint16_t LIME=0x7FE0, GREEN=0x07E0, PURPLE=0x780F;
static const uint16_t PURPLE_EDGE=0xF81F, CYAN=0x07FF, RED=0xF800;
static const uint16_t YELLOW=0xFFE0, WHITE=0xFFFF, GRAY=0xA514;
static const uint16_t BROWN=0xAA20, METAL=0xC618, DARK_METAL=0x630C;

// Hardware SPI: shares the proven pins of the v1.4.0 display build.
PepewDisplay tft(TFT_CS,TFT_DC,TFT_RST);
static PepewTft::Mode tftProfile=PepewTft::NORMAL;
WebServer web(80);
Preferences prefs;
// Both display and headless clocks run one binary. On initial upgrade, unknown
// defaults to the old TFT behaviour; a one-time USB command stores the profile.
enum DeviceType : uint8_t {DEVICE_UNKNOWN=0,DEVICE_TFT=1,DEVICE_HEADLESS=2};
DeviceType deviceType=DEVICE_UNKNOWN;
bool displayEnabled() {return deviceType!=DEVICE_HEADLESS;}
const char *deviceTypeName() {
  switch(deviceType) {
    case DEVICE_TFT:return "TFT_ILI9341";
    case DEVICE_HEADLESS:return "HEADLESS";
    default:return "UNSPECIFIED_TFT_COMPAT";
  }
}
// Signalled from the OTA worker on Core 0; the Arduino loop owns TCP shutdown.
static volatile bool otaTransferRequested=false;
static volatile bool otaTransferReady=false;
static volatile bool priceFetching=false;
PepewStratumTransport pool;
String ssid, password, wallet, worker, stratumWorker, poolHost, poolPassword, line, extra1, extra2, job, jobTime, status, setupKey;
uint16_t poolPort=39333;
static PepewPoolFailover poolRoute;
static const char *reserveHost="stratum-eu.pepepow.foztor.net";
static constexpr uint16_t reservePort=13232;
static uint32_t routeFound[2]={},routeSubmitted[2]={},routeAccepted[2]={},routeRejected[2]={},routeStale[2]={},routeTimeout[2]={};
static double routeAcceptedDiff[2]={};
static uint32_t routeFirstAckAt=0;
static PepewRejectGuard rejectGuard;
// Foztor returned 178 low-difficulty errors in the field log. Do not use it automatically until protocol vectors and real ACKs validate it.
static constexpr bool RESERVE_PROFILE_VERIFIED=false;
static bool primaryEdison=false;
static PoolVisit visit;
static VisitWork visitWork;
static PoolTrial trial;
static DiffTrial suggestion;
// Retain an operator-approved Foztor request only within this visit, after
// both a positive response and an actual matching job. No independent retarget.
static bool repeatFoztorDiff=false;
static double foztorLastLowerWire=0;
static uint32_t jobWaitAt=0;
static uint64_t rateSeconds(){return uint64_t(esp_timer_get_time())/1000000ULL;}
static bool refreshVisit=false;
static uint8_t poolProfile(){
  return poolRoute.route?1:pepewWorkProfile(poolHost.c_str(),poolPort);}
static bool verifiedPoolEstimate(){return primaryEdison&&!poolRoute.route;}
// Experimental Foztor display model only; never use for transport or target decisions.
static bool foztorRateModel(){return poolProfile()==1; }
static uint32_t rejectQuarantines=0;
static uint32_t rejectCooldownMs=0;
String setupCsrf, setupSsid, setupSession, setupLoginNonce;
static uint32_t setupSessionPeer=0;
static uint8_t setupScreenState=255;
String ownerTimezone;
DNSServer setupDns;
static uint32_t setupLastFailure=0, bootQrAt=0, wifiLostAt=0;
static bool setupLoginFailed=false, bootQrShown=false, bootQrFinished=false, setupDnsActive=false;
static constexpr uint32_t WIFI_RECOVERY_MS=180000UL;
uint32_t setupStartedAt=0;
bool setupWasConfigured=false;
static constexpr uint32_t SETUP_TIMEOUT_MS=10UL*60UL*1000UL;
uint8_t target[32];
uint32_t accepted=0, rejected=0, sequence=3;
uint32_t retryAt=0, lastRx=0, sessionConnectedAt=0;
// Diagnostic experiment: allow two independent inflight submits so a single
// missing ACK does not block all useful work. Reconnect only after three
// consecutive ACK timeouts; ordinary server replies normally arrive < 5s.
// Mining still continues independently while the network session is active.
struct OutstandingShare { uint32_t id; uint32_t sentAt; double wireDiff; uint8_t core; uint32_t generation,trace; };
static const uint8_t MAX_OUTSTANDING_SHARES = PepewAutoPace::MAX_WINDOW;
static PepewAutoPace autoPace;
static PepewRxProbe edisonRxProbe;
static PepewAutoPace routePace[2];
static uint32_t routeGap[2]={1200U,1200U};
static PepewJobLedger submitJobs;
static PepewLateLedger lateAcks;
static uint32_t lateResolved=0,txLostCandidates=0;
static uint32_t staleReasons[STALE_REASON_COUNT]={};
static uint32_t rejectReasons[POOL_REJECT_COUNT]={};
static PepewAckHistogram ackHistogram;
static uint32_t disconnectAckSilent=0,disconnectAckStall=0,disconnectTcp=0,disconnectHandshake=0,disconnectWifi=0;
static const uint8_t MAX_CONSECUTIVE_ACK_TIMEOUTS = 3;
static const uint32_t SHARE_ACK_TIMEOUT_MS=9000U;
static const uint32_t SHARE_MIN_GAP_FLOOR_MS=2500U;
static const uint32_t SHARE_MIN_GAP_CEIL_MS=5000U;
// AUTO starts at 1200 ms, adapts by outcome batches with queue pressure.
uint32_t pacingFloorMs=PepewAutoPace::MIN_GAP, pacingCeilMs=SHARE_MIN_GAP_CEIL_MS;
bool pacingFast=false;
bool pacingAuto=true;
const char *pacingModeName(){return pacingAuto?"AUTO":(pacingFast?"FAST":"SAFE");}
uint32_t submitMinGapMs=1200U;
uint32_t shareTxFailures=0, shareAckCount=0;
uint64_t totalAckLagMs=0;
uint8_t replySuccessStreak=0;
uint32_t lastMatchedAckAt=0;
OutstandingShare outstanding[MAX_OUTSTANDING_SHARES] = {};
uint8_t pendingCount = 0;
uint32_t lastSubmitAt=0, lastReplyAt=0, lastJobAt=0, firstSessionSubmitAt=0;
uint32_t shareReplyTimeouts=0, consecutiveReplyTimeouts=0, staleCandidates=0;
uint32_t submittedShares=0;
// Counters never imply pool credit: only a matching positive ACK does.
uint32_t discardedInflight=0, unmatchedAcks=0, rxByteCount=0, rxFrameCount=0;
uint32_t lastRxByteAt=0, lastRxFrameAt=0, notifyClean=0, notifyKeep=0;
static uint32_t rxSessionBytes=0,rxSessionFrames=0,rxBudgetHits=0,rxReadErrors=0,txFrames=0,txBytes=0,txMaxMs=0;
static uint32_t rxSessionAckFrames=0,rxSessionNotifyFrames=0,rxSessionDiffFrames=0,txSessionSubmitFrames=0;
static uint8_t rxSessionLastKind=0;
static uint32_t loopMaxGap=0,runPoolMaxMs=0,flushMaxMs=0,loopSlowCount=0,sampleMissed=0;
static uint32_t lastMiningLoopAt=0;
static uint32_t rxBufferedAtTimeout=0,rxPartialAtTimeout=0;
static uint32_t workerCoreMatrixCount[2]={},workerCoreMatrixMs[2]={};
uint32_t lastRateDiag=0;
uint32_t lastTftRecovery=0, lastUiTick=0, lastWifiTick=0;
bool authorized=false, subscribed=false, active=false, online=false, configure=false, healthy=false;
// Mining is independent of TFT, Stratum I/O, Wi-Fi reconnect and HTTP(S).
// pow_prepare()/pow_nonce() exclusively run in miningTask on core 1.
// The control plane publishes an immutable 76-byte work header + target snapshot.
struct WorkSnapshot { uint8_t header[76]; uint8_t target[32]; uint32_t generation; bool enabled; uint8_t route; uint32_t visit,session; double probability; };
static WorkSnapshot sharedWork={};
static WorkProbe workProbe={};
static WorkProbe bestJobProbe={};
static WorkProbe bestVisitProbe={};
static uint32_t shadowChecks[2]={},shadowMismatches[2]={};
static uint64_t virtualHits[3]={};
static portMUX_TYPE miningMux=portMUX_INITIALIZER_UNLOCKED;
static QueueHandle_t shareQueue=nullptr;
static TaskHandle_t miningTaskHandle=nullptr;
static TaskHandle_t secondMiningTaskHandle=nullptr;
static std::atomic<bool> dualMiningEnabled{false};
static bool dualWanted=true;
static std::atomic<bool> dualRetire{false},dualRetired{false};
static double *primaryLinearCache=nullptr;
static uint32_t dualEnabledAt=0;
static uint32_t workerCoreLastHash[2]={0,0};
static uint64_t workerCoreHashes[2]={0,0};
static uint32_t workerCoreFound[2]={0,0},coreAccepted[2]={0,0};
static uint64_t queueAgeSumMs=0;
static uint32_t queueAgeCount=0,queueAgeMaxMs=0;
// Main-loop-owned automatic recovery, separate from the owner's saved mode.
static uint8_t dualReason=0; // 0 ready, 1 manual single, 2 resource wait, 3 low heap, 4 no progress, 5 cooldown, 6 not connected
static uint32_t dualFallbackAt=0,dualCooldownMs=0;
static uint32_t dualFallbackCount=0;
static bool dualCooling=false;
static double coreRate[2]={0,0};
static uint64_t previousCoreHashes[2]={0,0};
static uint32_t previousCoreSample=0;
static uint64_t workerHashes=0,workerVisitHashes=0;
static double workerVisitExposure=0;
static uint32_t workerVisitFound=0,visitStale=0,workerTrace=0;
static std::atomic<uint32_t> queuePublishers{0};
static uint32_t workerLastHashAt=0, workerFound=0, workerQueueDropped=0;
static uint32_t workerMatrixMs=0, workerMatrixCount=0;
static uint32_t lanPoolConnections=0, lanWifiConnections=0;
// MinerSnapshot is declared in miner_snapshot.h before Arduino-generated prototypes.
MinerSnapshot readMinerSnapshot() {
  MinerSnapshot out={};
  portENTER_CRITICAL(&miningMux);
  out.hashes=workerHashes;out.lastHashAt=workerLastHashAt;
  out.found=workerFound;out.queueDropped=workerQueueDropped;
  portEXIT_CRITICAL(&miningMux);
  return out;
}
uint32_t activeGeneration() {
  uint32_t out;
  portENTER_CRITICAL(&miningMux);out=sharedWork.generation;portEXIT_CRITICAL(&miningMux);
  return out;
}
void pauseMining() {
  portENTER_CRITICAL(&miningMux);
  sharedWork.enabled=false;sharedWork.generation++;
  portEXIT_CRITICAL(&miningMux);
}
// Called by clock_ota.cpp on Core 0; only the main loop touches Stratum.
bool otaTransferHook(bool start) {
  if(!start) {
    otaTransferRequested=false;
    return true;
  }
  dualMiningEnabled.store(false); // quiesce secondary during OTA; loop may resume after abort
  dualRetire.store(true);
  otaTransferRequested=true;
  const uint32_t began=millis();
  while(millis()-began<18000UL) {
    if(otaTransferReady && !priceFetching) {
      vTaskDelay(pdMS_TO_TICKS(250));
      if(!priceFetching) return true;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  Serial.printf("[OTA] preparation timeout ready=%d priceBusy=%d\n",
    (int)otaTransferReady,(int)priceFetching);
  return false;
}
void publishMiningWork(const uint8_t header[76],const uint8_t nextTarget[32]) {
  const double probability=hitProbability(nextTarget);
  portENTER_CRITICAL(&miningMux);
  memcpy(sharedWork.header,header,76);
  memcpy(sharedWork.target,nextTarget,32);
  sharedWork.generation++;
  sharedWork.enabled=online && authorized;sharedWork.route=poolRoute.route;
  sharedWork.visit=visit.number;sharedWork.session=lanPoolConnections;sharedWork.probability=probability;
  portEXIT_CRITICAL(&miningMux);
}
void authorizeMiningWork() {
  portENTER_CRITICAL(&miningMux);
  if(active && online && authorized) { sharedWork.enabled=true; } // retain the registered job generation
  portEXIT_CRITICAL(&miningMux);
}
void miningTask(void *arg) {
  pow_context *context=static_cast<pow_context*>(arg);
  const bool secondary=context!=nullptr;
  uint32_t seenGeneration=UINT32_MAX, nextNonce=0;
  uint8_t targetLocal[32]={};uint8_t headerLocal[76]={};
  uint32_t batch=0;uint8_t workRoute=0;
  uint32_t shadowAt=0;
  for(;;) {
    if(secondary && dualRetire.load()){
      heap_caps_free(context);dualRetired.store(true);vTaskDelete(nullptr);return;
    }
    // Give IDLE0 a scheduled window during long LAN transfers. Primary stays live.
    if(secondary && LanDiagnostics::exporting.load())vTaskDelay(pdMS_TO_TICKS(12));
    WorkSnapshot snapshot;
    portENTER_CRITICAL(&miningMux);
    snapshot=sharedWork;
    portEXIT_CRITICAL(&miningMux);
    if(!snapshot.enabled || (secondary && !dualMiningEnabled.load())) {vTaskDelay(pdMS_TO_TICKS(20));continue;}
    if(snapshot.generation!=seenGeneration) {
      memcpy(headerLocal,snapshot.header,76);
      memcpy(targetLocal,snapshot.target,32);
      uint32_t start=millis();
      if(secondary)pow_context_prepare(context,headerLocal);
      else if(primaryLinearCache)pow_prepare_cached(headerLocal,primaryLinearCache);
      else pow_prepare(headerLocal); // exclusive primary worker context after boot.
      portENTER_CRITICAL(&miningMux);
      workerMatrixMs=millis()-start;++workerMatrixCount;
      ++workerCoreMatrixCount[secondary?0:1];workerCoreMatrixMs[secondary?0:1]+=workerMatrixMs;
      portEXIT_CRITICAL(&miningMux);
      seenGeneration=snapshot.generation;workRoute=snapshot.route;nextNonce=(esp_random() & ~1U) | (secondary?1U:0U);
      SerialTrace::event("WORK_START\tgen=%lu\tmatrix_ms=%lu\tcore=%d",
        (unsigned long)seenGeneration,(unsigned long)(millis()-start),xPortGetCoreID());
    }
    const uint32_t nonceToHash=nextNonce;nextNonce+=2U;
    uint8_t digest[32];if(secondary)pow_context_nonce(context,nonceToHash,digest);else pow_nonce(nonceToHash,digest);
    bool checked=false,mismatch=false;
    if(LanDiagnostics::sweepState.load()==PepewPoolSweep::RUNNING && uint32_t(millis()-shadowAt)>=10000U){
      shadowAt=millis();uint8_t reference[32];
      if(secondary)pow_context_nonce_reference(context,nonceToHash,reference);else pow_nonce_reference(nonceToHash,reference);
      checked=true;mismatch=memcmp(digest,reference,32)!=0;
    }
    const bool found=(memcmp(digest,targetLocal,32)<=0)&&!mismatch;
    const uint32_t now=millis();
    portENTER_CRITICAL(&miningMux);
    if(sharedWork.enabled&&seenGeneration==sharedWork.generation&&
       workProbe.generation!=seenGeneration)
      workProbe.capture(seenGeneration,headerLocal,nonceToHash,digest,targetLocal);
    if(sharedWork.enabled&&seenGeneration==sharedWork.generation&&
       (bestJobProbe.generation!=seenGeneration||memcmp(digest,bestJobProbe.bytes+80,32)<0))
      bestJobProbe.capture(seenGeneration,headerLocal,nonceToHash,digest,targetLocal);
    ++workerHashes;++workerCoreHashes[secondary?0:1];workerCoreLastHash[secondary?0:1]=now;workerLastHashAt=now;
    const bool same=sharedWork.enabled&&snapshot.visit==sharedWork.visit&&snapshot.session==sharedWork.session;
    if(same){if(LanDiagnostics::sweepState.load()==PepewPoolSweep::RUNNING){
      // Fixed diagnostic thresholds: 8, 12 and 16 leading zero bits.
      if(digest[0]==0){++virtualHits[0];if((digest[1]&0xf0)==0){++virtualHits[1];if(digest[1]==0)++virtualHits[2];}}
    }if(checked){++shadowChecks[secondary?0:1];if(mismatch)++shadowMismatches[secondary?0:1];}++workerVisitHashes;workerVisitExposure+=snapshot.probability;
      if(!bestVisitProbe.generation||memcmp(digest,bestVisitProbe.bytes+80,32)<0)
        bestVisitProbe.capture(seenGeneration,headerLocal,nonceToHash,digest,targetLocal);
    }
    const bool publish=found&&same&&shareQueue;
    const uint32_t traceId=publish?++workerTrace:0;
    if(publish){++workerFound;++workerVisitFound;++workerCoreFound[secondary?0:1];++routeFound[workRoute];queuePublishers.fetch_add(1);}
    portEXIT_CRITICAL(&miningMux);
    if(publish) {
      ShareCandidate candidate={seenGeneration,nonceToHash,now,(uint8_t)(secondary?0:1),workRoute,snapshot.visit,snapshot.session,traceId,{}};
      memcpy(candidate.digest,digest,32);
      if(xQueueSend(shareQueue,&candidate,0)!=pdTRUE) {
        portENTER_CRITICAL(&miningMux);workerQueueDropped++;portEXIT_CRITICAL(&miningMux);
      }
      queuePublishers.fetch_sub(1);
    }
    // Cooperative scheduling: the display/network loop must never be starved.
    if(secondary || ++batch>=16) {batch=0;vTaskDelay(1);}
  }
}
// Actual completed hashes sampled in ~1 s buckets over a true 30 s time window.
// A share acknowledgment no longer controls the speed meter.
static constexpr uint8_t RATE_BUCKETS=30;
uint32_t bucketHash[RATE_BUCKETS]={}, bucketMs[RATE_BUCKETS]={};
uint8_t bucketPos=0, bucketCount=0;
uint32_t bucketHashTotal=0, bucketMsTotal=0, bucketSince=0;
uint64_t lastMeterHashCount=0;
double oneSecondRate=0;
uint32_t droppedShares=0;
uint32_t acceptedAtLastDiag=0, rejectedAtLastDiag=0;
uint32_t lastDiffLog=0;
uint32_t lastSubmitWindow=0;
uint32_t lastMinerStatus=0;
uint32_t hashAuditBeganAt=0, lastHashAuditAt=0;
double nextDiff=0, jobDiff=0, realRate=0, benchmarkRate=0;
static double benchmarkReferenceRate=0;
static uint64_t benchmarkPrepareUs=0, benchmarkFirstUs=0, benchmarkMatrixUs=0, benchmarkFinalUs=0;
double acceptedWireDiffSum=0, rejectedWireDiffSum=0;
// Local hashes are physical computations; pool H/s is an independent
// share-difficulty estimate and may diverge due to luck and reporting windows.
double poolRateMhs=0;
uint32_t poolRateWindowMs=0;
static PoolRateWindow poolRateWindow;

// Per-sample counters. The pool estimate is based on accepted share difficulty,
// NOT on completed nonce hashes. Compare at matching elapsed-time windows.
struct AuditBucket {uint32_t elapsedMs;uint32_t hashes;double acceptedWire;};
static AuditBucket auditBuckets[600]={};
static uint16_t auditPos=0,auditFilled=0;
static double acceptedWireAtLastBucket=0;

bool webStarted=false;
int prevWifiLevel=-100;
uint32_t lastDisplayA=UINT32_MAX, lastDisplayR=UINT32_MAX;
char lastRateShown[32]="";
uint32_t lastPickFrame=0;
uint8_t currentPickFrame=255;
char lastPriceShown[24]="";
char lastClockShown[6]="";

// Price is read by a lower priority FreeRTOS task, so SHA256 work is not paused by HTTPS.
SemaphoreHandle_t priceLock=nullptr;
double priceUsd=0;
uint32_t priceFetchedMillis=0;
bool priceGood=false;

String htmlEscape(String s) {
  s.replace("&","&amp;"); s.replace("<","&lt;"); s.replace(">","&gt;");
  s.replace("\"","&quot;"); s.replace("'","&#39;");
  return s;
}
void note(const char *s) {
  if(status != s) {
    status=s;
    SerialTrace::event("STATE\tmessage=%s",s);
  }
}

// USB Serial at 115200 baud. No secrets, no dynamic string allocation.
// Two physical boards may share one signed binary, but their display cannot
// reliably be auto-detected over the TFT's write-only SPI connection.
void logSystemStatus(const char *why) {
  const esp_partition_t *running=esp_ota_get_running_partition();
  const uint64_t chip=ESP.getEfuseMac();
  const uint32_t intFree=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  SerialTrace::event("STATUS\twhy=%s fw=%s board=%012llX device=%s otaSlot=%s heap=%u intHeap=%u maxAlloc=%u psramFree=%u wifi=%d rssi=%d pool=%d worker=%s",
    why,FW_VERSION,(unsigned long long)chip,deviceTypeName(),
    running?running->label:"unknown",ESP.getFreeHeap(),intFree,
    ESP.getMaxAllocHeap(),ESP.getFreePsram(),(int)WiFi.status(),
    (WiFi.status()==WL_CONNECTED)?WiFi.RSSI():0,(int)online,
    stratumWorker.length()?stratumWorker.c_str():"not_configured");
}

void logShareFlow() {
  const MinerSnapshot snapshot=readMinerSnapshot();
  const uint32_t queueDepth=shareQueue?(uint32_t)uxQueueMessagesWaiting(shareQueue):0U;
  const int64_t unknownFound=(int64_t)snapshot.found-(int64_t)submittedShares
      -(int64_t)staleCandidates-(int64_t)snapshot.queueDropped-(int64_t)queueDepth-(int64_t)txLostCandidates;
  const int64_t unknownSent=(int64_t)submittedShares-(int64_t)accepted
      -(int64_t)rejected-((int64_t)shareReplyTimeouts-(int64_t)lateResolved)
      -(int64_t)discardedInflight-(int64_t)pendingCount;
  const uint32_t now=millis();
  SerialTrace::event("FLOW_FOUND\tfound=%lu sent=%lu stale=%lu queue=%lu queueDropped=%lu unknown=%lld",
      (unsigned long)snapshot.found,(unsigned long)submittedShares,
      (unsigned long)staleCandidates,(unsigned long)queueDepth,
      (unsigned long)snapshot.queueDropped,(long long)unknownFound);
  SerialTrace::event("FLOW_NET\tsent=%lu accepted=%lu rejected=%lu ackTimeout=%lu abandoned=%lu inflight=%u unmatchedAck=%lu unknown=%lld",
      (unsigned long)submittedShares,(unsigned long)accepted,(unsigned long)rejected,
      (unsigned long)shareReplyTimeouts,(unsigned long)discardedInflight,
      (unsigned)pendingCount,(unsigned long)unmatchedAcks,(long long)unknownSent);
  SerialTrace::event("FLOW_V167\tlateResolved=%lu txLost=%lu window=%u",(unsigned long)lateResolved,(unsigned long)txLostCandidates,(unsigned)(pacingAuto?autoPace.window:2U));
  SerialTrace::event("FLOW_RX\tbytes=%lu frames=%lu byteAgeMs=%lu frameAgeMs=%lu wifi=%u socket=%u gapMs=%lu pace=%s clean=%lu keep=%lu",
      (unsigned long)rxByteCount,(unsigned long)rxFrameCount,
      (unsigned long)(lastRxByteAt?now-lastRxByteAt:0U),
      (unsigned long)(lastRxFrameAt?now-lastRxFrameAt:0U),
      (unsigned)(WiFi.status()==WL_CONNECTED),(unsigned)pool.connected(),
      (unsigned long)submitMinGapMs,pacingModeName(),
      (unsigned long)notifyClean,(unsigned long)notifyKeep);
}

// Main-loop owned controller. Keep Wi-Fi, TLS and LAN headroom.
static bool tryEnableDual(){
  if(dualMiningEnabled.load())return true;
  if(dualRetired.exchange(false)){secondMiningTaskHandle=nullptr;dualRetire.store(false);}
  if(dualRetire.load() && secondMiningTaskHandle)return false;
  if(!dualWanted){dualReason=1;return false;}
  if(!healthy || !miningTaskHandle || configure || otaTransferRequested || !online || !authorized || !active){if(!dualCooling)dualReason=6;return false;}
  if(dualCooling && uint32_t(millis()-dualFallbackAt)<dualCooldownMs)return false;
  dualCooling=false;
  const size_t internal=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  if(internal<(secondMiningTaskHandle?85000U:100000U)){dualReason=2;return false;}
  if(!secondMiningTaskHandle){
    if(ESP.getFreePsram()<sizeof(pow_context)+65536U){dualReason=2;return false;}
    pow_context *ctx=static_cast<pow_context*>(heap_caps_malloc(sizeof(pow_context),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!ctx){dualReason=2;return false;}
    dualRetire.store(false);dualRetired.store(false);
    if(xTaskCreatePinnedToCore(miningTask,"hoohash_core0",12288,ctx,1,&secondMiningTaskHandle,0)!=pdPASS){
      heap_caps_free(ctx);secondMiningTaskHandle=nullptr;dualReason=2;return false;
    }
  }
  if(otaTransferRequested){dualRetire.store(true);return false;}
  dualEnabledAt=millis();dualReason=0;dualMiningEnabled.store(true);
  SerialTrace::event("MINER_MODE\trequested=DUAL result=enabled");return true;
}
void serialCommand(const char *cmd) {
  if(!strcmp(cmd,"HELP")) {
    SerialTrace::event("COMMAND\thelp=HELP|STATUS|FLOW|PACE AUTO|PACE SAFE|PACE FAST|MINER SINGLE|MINER DUAL|DEVICE TFT|DEVICE HEADLESS|DEVICE STATUS|LOG NORMAL|LOG VERBOSE");
    SerialTrace::event("COMMAND\tdisplay=DISPLAY STATUS|DISPLAY NORMAL|DISPLAY SAFE|DISPLAY FLIP|DISPLAY COMPAT|DISPLAY COMPATFLIP|DISPLAY COMPAT SWAP|DISPLAY COMPATFLIP SWAP");
    SerialTrace::event("COMMAND\tdisplay_orientation=DISPLAY LANDSCAPE|DISPLAY LANDSCAPEFLIP|DISPLAY PORTRAIT|DISPLAY PORTRAITFLIP|DISPLAY PORTRAIT SWAP|DISPLAY PORTRAITFLIP SWAP|DISPLAY ROTATE 0|DISPLAY ROTATE 90|DISPLAY ROTATE 180|DISPLAY ROTATE 270");
  } else if(!strcmp(cmd,"STATUS") || !strcmp(cmd,"DEVICE STATUS")) {
    logSystemStatus("usb_command");
  } else if(!strcmp(cmd,"FLOW")) {
    logShareFlow();
  } else if(!strcmp(cmd,"MINER SINGLE")) {
    dualWanted=false;dualReason=1;dualCooling=false;dualCooldownMs=0;dualMiningEnabled.store(false);dualRetire.store(true);prefs.putBool("dual_off",true);
    SerialTrace::event("MINER_MODE\trequested=SINGLE");
  } else if(!strcmp(cmd,"MINER DUAL")) {
    dualWanted=true;dualCooling=false;dualCooldownMs=0;prefs.putBool("dual_off",false);
    tryEnableDual();
  } else if(!strcmp(cmd,"PACE AUTO")) {
    pacingAuto=true;pacingFast=false;pacingFloorMs=PepewAutoPace::MIN_GAP;pacingCeilMs=SHARE_MIN_GAP_CEIL_MS;submitMinGapMs=1200U;replySuccessStreak=0;autoPace.reset();
    SerialTrace::event("PACE\tmode=AUTO");
  } else if(!strcmp(cmd,"PACE FAST")) {
    pacingFloorMs=1200U;pacingCeilMs=3000U;submitMinGapMs=pacingFloorMs;
    pacingAuto=false;pacingFast=true;replySuccessStreak=0;
    SerialTrace::event("PACE\tmode=FAST gapMs=%lu capMs=%lu usbOnly=1",
        (unsigned long)submitMinGapMs,(unsigned long)pacingCeilMs);
  } else if(!strcmp(cmd,"PACE SAFE")) {
    pacingFloorMs=SHARE_MIN_GAP_FLOOR_MS;pacingCeilMs=SHARE_MIN_GAP_CEIL_MS;
    submitMinGapMs=pacingFloorMs;pacingAuto=false;pacingFast=false;replySuccessStreak=0;
    SerialTrace::event("PACE\tmode=SAFE gapMs=%lu capMs=%lu usbOnly=1",
        (unsigned long)submitMinGapMs,(unsigned long)pacingCeilMs);
  } else if(!strcmp(cmd,"LOG VERBOSE")) {
    SerialTrace::setVerbose(true);
    SerialTrace::event("COMMAND\tloglevel=VERBOSE; full work headers, 1s samples and comparisons");
  } else if(!strcmp(cmd,"LOG NORMAL")) {
    SerialTrace::setVerbose(false);
    SerialTrace::event("COMMAND\tloglevel=NORMAL; 10s samples and 60s comparisons");
  } else if(!strcmp(cmd,"DISPLAY STATUS")) {
    SerialTrace::event("DISPLAY\tprofile=%s enabled=%u software_rotation=%u rotation=%u spi_hz=%lu",
      PepewTft::name(tftProfile),unsigned(displayEnabled()),unsigned(PepewTft::software(tftProfile)),
      unsigned(PepewTft::rotation(tftProfile)),(unsigned long)PepewTft::spiHz(tftProfile));
  } else if(!strncmp(cmd,"DISPLAY ",8)) {
    PepewTft::Mode next;
    if(!PepewTft::parse(cmd+8,next)){
      SerialTrace::event("DISPLAY\tinvalid_profile; send HELP");
    }else if(otaTransferRequested){
      SerialTrace::event("DISPLAY\tbusy_ota; retry after update");
    }else if(!displayEnabled()){
      SerialTrace::event("DISPLAY\tprofile_not_changed; enable DEVICE TFT first");
    }else if(next==tftProfile){
      SerialTrace::event("DISPLAY\tprofile=%s unchanged",PepewTft::name(tftProfile));
    }else if(prefs.putUChar("tft_mode",uint8_t(next))!=1){
      SerialTrace::event("ERROR\tdisplay_profile_save_failed");
    }else{
      SerialTrace::event("DISPLAY\tprofile_saved=%s rebooting_to_apply=1",PepewTft::name(next));
      Serial.flush();delay(100);ESP.restart();
    }
  } else if(!strcmp(cmd,"DEVICE TFT") || !strcmp(cmd,"DEVICE HEADLESS")) {
    const DeviceType next=(!strcmp(cmd,"DEVICE TFT"))?DEVICE_TFT:DEVICE_HEADLESS;
    if(next==deviceType) {
      SerialTrace::event("DEVICE\tprofile=%s unchanged",deviceTypeName());
    } else if(prefs.putUChar("devtype",(uint8_t)next)!=1) {
      SerialTrace::event("ERROR\tdevice_profile_save_failed");
    } else {
      SerialTrace::event("DEVICE\tprofile_saved=%s rebooting_to_apply=1",
        next==DEVICE_TFT?"TFT_ILI9341":"HEADLESS");
      Serial.flush();delay(100);ESP.restart();
    }
  } else {
    SerialTrace::event("COMMAND\tunknown=%s; send HELP",cmd);
  }
}
void pollSerialConsole() {
  static char cmd[48]={};
  static uint8_t used=0;
  // Bound console parsing so a burst never delays Stratum processing.
  for(uint8_t n=0;n<24 && Serial.available()>0;n++) {
    int ch=Serial.read();
    if(ch=='\n' || ch=='\r') {
      if(used) {
        cmd[used]='\0';
        for(uint8_t i=0;i<used;i++)cmd[i]=(char)toupper((unsigned char)cmd[i]);
        serialCommand(cmd);used=0;
      }
    } else if(ch>=32 && ch<127) {
      if(used<sizeof(cmd)-1)cmd[used++]=(char)ch;
      else used=0;
    }
  }
}
void logWifiTransition() {
  static int lastState=-100;
  const int now=(int)WiFi.status();
  if(now==lastState)return;
  lastState=now;
  if(now==WL_CONNECTED) {
    ++lanWifiConnections;
    SerialTrace::event("WIFI\tconnected=1 ip=%s rssi=%d dBm gateway=%s mac=%s",
      WiFi.localIP().toString().c_str(),WiFi.RSSI(),
      WiFi.gatewayIP().toString().c_str(),WiFi.macAddress().c_str());
  } else {
    SerialTrace::event("WIFI\tconnected=0 status=%d reconnect=automatic",now);
  }
}

// -------------------------- TFT: fixed layout, NO full-screen repaint per second.
void drawDeviceQr(const String &payload,int x,int y) {
  PepewQR::Code q;
  if(!PepewQR::encode(payload.c_str(),q))return;
  constexpr int scale=4, side=(PepewQR::N+8)*scale;
  tft.fillRect(x,y,side,side,WHITE);
  for(int j=0;j<PepewQR::N;j++)for(int i=0;i<PepewQR::N;i++)
    if(q.m[j][i])tft.fillRect(x+(i+4)*scale,y+(j+4)*scale,scale,scale,BLACK);
}
void showSetupScreen() {
  if(!displayEnabled())return;
  tft.fillScreen(BLACK);tft.setTextWrap(false);
  tft.setTextSize(2);tft.setTextColor(LIME);tft.setCursor(8,8);tft.print("PEPEW SMART SETUP");
  tft.drawFastHLine(8,32,304,LIME);
  drawDeviceQr(String("WIFI:T:WPA;S:")+setupSsid+";P:"+setupKey+";;",8,43);
  tft.setTextSize(1);tft.setTextColor(WHITE);
  tft.setCursor(164,48);tft.print("SCAN TO JOIN WI-FI");
  tft.setCursor(164,66);tft.print("Scan with camera");
  tft.setCursor(164,90);tft.print(setupSsid);
  tft.setCursor(164,111);tft.print("Temporary password");
  tft.setCursor(164,127);tft.setTextColor(LIME);tft.print(setupKey);
  tft.setCursor(164,150);tft.setTextColor(WHITE);
  tft.print(WiFi.softAPgetStationNum()?"Open setup page":"Waiting for phone");
  tft.setCursor(164,166);tft.print("If needed, open:");
  tft.setCursor(164,182);tft.print("192.168.4.1");
  tft.setCursor(8,218);tft.print(setupWasConfigured?"Hold BOOT 3 sec to exit.":"Scan QR to join and open setup.");
}
void showBootAccess() {
  if(!displayEnabled())return;
  tft.fillScreen(BLACK);tft.setTextWrap(false);
  tft.setTextSize(2);tft.setTextColor(LIME);tft.setCursor(8,8);tft.print("PEPEW LOCAL ACCESS");
  tft.drawFastHLine(8,32,304,LIME);
  const String ip=WiFi.localIP().toString();
  drawDeviceQr(String("http://")+ip,8,43);
  tft.setTextSize(1);tft.setTextColor(WHITE);
  tft.setCursor(164,60);tft.print("Scan to open panel");
  tft.setCursor(164,92);tft.print(ip);
  tft.setCursor(164,118);tft.print("Same Wi-Fi network");
  tft.setCursor(164,140);tft.print("Login: admin");
  tft.setCursor(8,218);tft.print("Mining continues. Clock returns shortly.");
}
void wifiIcon(int x,int y,int level) {
  if(level<0)level=0;
  if(level>3)level=3;
  // Small, anti-aliased RGB565 sprite. Full status region is NOT redrawn.
  tft.drawRGBBitmap(x-16,y-13,PEPEW_WIFIS[level],PEPEW_WIFI_W,PEPEW_WIFI_H);
}
int wifiLevel() {
  if(WiFi.status()!=WL_CONNECTED) return 0;
  int dbm=WiFi.RSSI();
  return dbm>=-58 ? 3 : dbm>=-72 ? 2 : 1;
}
// Geometric 7-segment font, guaranteed to stay within screen.
// Digits 51x89, no glyph overflow or dependence on Adafruit_GFX font scaling.
void segment(int x,int y,int w,int h,bool horizontal) {
  tft.fillRoundRect(x,y,w,h,3,PURPLE);
  tft.drawRoundRect(x,y,w,h,3,PURPLE_EDGE);
  if(horizontal && w>10) tft.drawFastHLine(x+4,y+1,w-8,0xE03F);
}
void digit(int d,int x,int y) {
  const uint8_t codes[10]={0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
  const uint8_t bits=(d>=0 && d<=9)?codes[d]:0;
  const int w=52,h=93,t=8;
  tft.fillRect(x-1,y-1,w+2,h+2,BLACK);
  if(bits&0x01) segment(x+8,y,w-16,t,true);             // a
  if(bits&0x02) segment(x+w-t,y+8,t,33,false);         // b
  if(bits&0x04) segment(x+w-t,y+51,t,33,false);        // c
  if(bits&0x08) segment(x+8,y+h-t,w-16,t,true);        // d
  if(bits&0x10) segment(x,y+51,t,33,false);            // e
  if(bits&0x20) segment(x,y+8,t,33,false);             // f
  if(bits&0x40) segment(x+8,y+42,w-16,t,true);         // g
}
void drawClock(bool force=false) {
  time_t now=time(nullptr);
  struct tm tmv={};
  char buf[6]="--:--";
  bool synced=(now>1700000000 && localtime_r(&now,&tmv));
  if(synced) snprintf(buf,sizeof(buf),"%02d:%02d",tmv.tm_hour,tmv.tm_min);
  if(!force && strcmp(buf,lastClockShown)==0) return;
  strncpy(lastClockShown,buf,sizeof(lastClockShown));
  // x=25,88, 169,232 => visible width exactly 259px, right edge 284.
  const int xs[4]={25,88,169,232};
  for(int i=0;i<4;i++) {
    char ch=buf[i<2?i:i+1];
    digit(ch>='0' && ch<='9'?ch-'0':-1,xs[i],45);
  }
  tft.fillRect(152,74,11,38,BLACK);
  tft.fillCircle(157,82,4,PURPLE_EDGE);
  tft.fillCircle(157,105,4,PURPLE_EDGE);
}
void drawPick(int frame,bool moving) {
  if(!displayEnabled())return;
  if(!moving)frame=1; // Stable natural pose when mining is paused.
  if(frame<0 || frame>2)frame=1;
  // Three PepewPick community icon frames; the rest of the status bar stays intact.
  tft.drawRGBBitmap(3,153,PEPEW_PICKS[frame],PEPEW_PICK_W,PEPEW_PICK_H);
}
void drawRate(bool force=false) {
  const bool estimated=pepewUsePoolEstimate(verifiedPoolEstimate(),online&&authorized&&active,poolRateMhs,poolRateWindowMs);
  const bool modeled=usesHooTarget(poolProfile())&&online&&active&&authorized&&visitWork.sum>0;
  const double rate=estimated?poolRateMhs:(modeled?visitWork.modelHps(rateSeconds()):(isfinite(realRate)&&realRate>=0?realRate:0.0));
  const char *name=pepewPoolLabel(poolProfile());
  const bool live=online&&authorized&&active;
  const char *unit=estimated?" MH/s":" H/s";
  char shown[16],key[32];
  if(rate>=100000.0)snprintf(shown,sizeof(shown),"%.1e",rate);
  else if(rate>=1000.0)snprintf(shown,sizeof(shown),"%.0f",rate);
  else snprintf(shown,sizeof(shown),"%.2f",rate);
  const char *state=!live?(online?" wait":(strlen(name)>10?" off":" offline")):
      (visitWork.failures>=3?" reject":(estimated?" est":(modeled?" model":" local")));
  snprintf(key,sizeof(key),"%s%s%s%s",shown,unit,name,state);
  if(!force && strcmp(key,lastRateShown)==0) return;
  snprintf(lastRateShown,sizeof(lastRateShown),"%s",key);
  tft.fillRect(45,156,113,29,BLACK);
  tft.setTextSize(strlen(shown)>6?1:2);tft.setTextColor(CYAN);tft.setCursor(45,157);
  tft.print(shown);tft.setTextSize(1);tft.print(unit);
  tft.setCursor(45,176);tft.setTextColor(WHITE);tft.print(name);tft.print(state);
}
void drawShares(bool force=false) {
  if(force || lastDisplayA!=visit.acceptedSince(accepted)) {
    lastDisplayA=visit.acceptedSince(accepted);
    tft.fillRect(166,156,80,27,BLACK);
    tft.setTextSize(2);tft.setTextColor(GREEN);tft.setCursor(166,160);
    String s=String(visit.acceptedSince(accepted));
    tft.print("A");
    if(s.length()>5) {tft.setTextSize(1);tft.setCursor(181,166);}
    tft.print(s);
  }
  if(force || lastDisplayR!=visit.rejectedSince(rejected)) {
    lastDisplayR=visit.rejectedSince(rejected);
    tft.fillRect(251,156,68,27,BLACK);
    tft.setTextSize(2);tft.setTextColor(RED);tft.setCursor(251,160);
    String s=String(visit.rejectedSince(rejected));
    tft.print("R");
    if(s.length()>3) {tft.setTextSize(1);tft.setCursor(266,166);}
    tft.print(s);
  }
}
// OTA overlay occupies ONLY the previous mining/rate/share row (y=148..189).
// Never draw TFT from the OTA task: this function is owned by loop() on Core 1.
void drawOtaProgress(ClockOtaUiStage stage, uint8_t percent, bool force=false) {
  static ClockOtaUiStage lastStage=OTA_UI_IDLE;
  static uint8_t lastPercent=255;
  if(!force && stage==lastStage && percent==lastPercent)return;
  lastStage=stage;lastPercent=percent;
  const char *label="OTA UPDATE", *detail="";
  switch(stage) {
    case OTA_UI_AVAILABLE:   label="UPDATE AVAILABLE"; detail="Signature verified"; break;
    case OTA_UI_STOPPING:    label="STOPPING MINING"; detail="Closing Stratum connection"; break;
    case OTA_UI_PREPARING:   label="MINING STOPPED"; detail="Preparing firmware download"; break;
    case OTA_UI_DOWNLOADING: label="DOWNLOADING"; detail="Writing firmware to flash"; break;
    case OTA_UI_VERIFYING:   label="VERIFYING UPDATE"; detail="Checking SHA-256 integrity"; break;
    case OTA_UI_RESTARTING:  label="RESTARTING..."; detail="Booting new firmware"; break;
    case OTA_UI_FAILED:      label="UPDATE FAILED"; detail="Resuming normal operation"; break;
    case OTA_UI_SUCCESS:     label="UPDATE SUCCESS"; detail="Firmware verified"; break;
    default: break;
  }
  // Clear only the mining row; retain live time, Wi-Fi icon, frog and Price.
  tft.fillRect(0,148,320,42,BLACK);
  tft.setTextWrap(false);
  tft.setTextSize(1);tft.setTextColor(stage==OTA_UI_FAILED?RED:CYAN);
  tft.setCursor(8,150);tft.print(label);
  tft.setTextColor(WHITE);tft.setCursor(8,162);tft.print(detail);
  if(stage==OTA_UI_DOWNLOADING || stage==OTA_UI_VERIFYING ||
     stage==OTA_UI_RESTARTING || stage==OTA_UI_SUCCESS) {
    tft.setTextSize(2);tft.setTextColor(LIME);tft.setCursor(261,149);
    tft.print((unsigned)percent);tft.print("%");
  }
  tft.drawRoundRect(7,174,306,13,4,GRAY);
  const uint16_t inner=(uint16_t)((uint32_t)percent*302U/100U);
  if(inner>0) tft.fillRoundRect(9,176,inner,9,3,stage==OTA_UI_FAILED?RED:LIME);
}

void drawPrice(bool force=false) {
  double value=0; uint32_t ageMs=0;bool okay=false;
  if(priceLock && xSemaphoreTake(priceLock,pdMS_TO_TICKS(5))==pdTRUE) {
    value=priceUsd;ageMs=millis()-priceFetchedMillis;okay=priceGood;xSemaphoreGive(priceLock);
  }
  // Stale after 1 hour, even if NTP was not available during the fetch.
  if(ageMs>3600000UL) okay=false;
  char out[24];
  if(!okay) strcpy(out,"--");
  else if(value>=0.00000001) snprintf(out,sizeof(out),"$%.8f",value);
  else snprintf(out,sizeof(out),"$%.10f",value);
  if(!force && strcmp(out,lastPriceShown)==0) return;
  strncpy(lastPriceShown,out,sizeof(lastPriceShown)-1);lastPriceShown[sizeof(lastPriceShown)-1]=0;
  tft.fillRect(130,209,175,24,BLACK);
  tft.setTextColor(YELLOW);tft.setTextSize(2);tft.setCursor(130,210);
  size_t n=strlen(out);
  if(n>14) tft.setTextSize(1);
  tft.print(out);
}
void drawHeader() {
  if(!displayEnabled())return;
  tft.fillScreen(BLACK);tft.setTextWrap(false);
  tft.setTextSize(3);tft.setTextColor(YELLOW);tft.setCursor(7,4);tft.print("PEPEW");
  // Thin kinked top border like chosen concept.
  tft.drawFastHLine(7,34,108,LIME); tft.drawLine(115,34,123,30,LIME);
  tft.drawFastHLine(123,30,190,LIME);
  tft.setTextSize(1);tft.setTextColor(WHITE);tft.setCursor(267,7);tft.print("v" FW_VERSION);
  tft.drawFastHLine(7,190,306,LIME);
  tft.drawRoundRect(6,202,308,33,7,LIME);
  // PEPEW community helmeted frog logo, RGB565.
  tft.drawRGBBitmap(13,206,PEPEW_FROG,PEPEW_FROG_W,PEPEW_FROG_H);
  tft.setTextSize(2);tft.setTextColor(WHITE);tft.setCursor(45,210);tft.print("Price");
  prevWifiLevel=-100;lastClockShown[0]='\0';lastPriceShown[0]='\0';
  lastDisplayA=lastDisplayR=UINT32_MAX;lastRateShown[0]='\0';currentPickFrame=255;
}
void paintDisplay(bool all=false) {
  if(configure || !displayEnabled()) return;
  static bool wasOtaOverlay=false;
  const ClockOtaUiStage otaStage=clockOtaGetUiStage();
  if(otaStage==OTA_UI_IDLE && wasOtaOverlay) {
    wasOtaOverlay=false;all=true; // Restore normal rate, shares and pick after a failure/success.
  }
  if(all)drawHeader();
  int level=wifiLevel();
  if(all || prevWifiLevel!=level) {
    prevWifiLevel=level;wifiIcon(245,15,level);
  }
  drawClock(all);drawPrice(all);
  if(otaStage!=OTA_UI_IDLE) {
    drawOtaProgress(otaStage,clockOtaGetUiProgress(),all || !wasOtaOverlay);
    wasOtaOverlay=true;
    return;
  }
  drawRate(all);drawShares(all);
}

// -------------------------- Setup portal (only active in AP mode)
// -------------------------- Setup portal (only active in AP mode)
void setupHeaders() {
  web.sendHeader("Cache-Control","no-store");
  web.sendHeader("X-Content-Type-Options","nosniff");
  web.sendHeader("X-Frame-Options","DENY");
  web.sendHeader("Referrer-Policy","no-referrer");
  web.sendHeader("Content-Security-Policy","default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
}
void setupMessage(int code,const char *title,const char *message) {
  String h=pepewPage(title,FW_VERSION);h+=F("<section><h2>");h+=title;h+=F("</h2><p class='notice'>");h+=message;h+=F("</p>");
  if(code!=200)h+=F("<p><a href='/'>Return to setup</a></p>");
  h+=F("</section>");h+=pepewPageEnd();web.send(code,"text/html; charset=utf-8",h);
}
bool setupLocal() {
  setupHeaders();
  const IPAddress peer=web.client().remoteIP();
  if(!configure || WiFi.getMode()!=WIFI_AP || WiFi.softAPgetStationNum()!=1 || !setupKey.length() || peer[0]!=192 || peer[1]!=168 || peer[2]!=4 ||
     (web.hostHeader()!="192.168.4.1" && web.hostHeader()!="192.168.4.1:80")) {
    setupMessage(403,"Setup unavailable","Connect directly to the PEPEW setup Wi-Fi.");return false;
  }return true;
}
void setupLoginPage(int code=200) {
  String h=pepewPage("Sign in",FW_VERSION);
  h+=F("<h2>Welcome to your device</h2><form method='post' action='/login'><input type='hidden' name='nonce' value='");
  h+=setupLoginNonce;h+=F("'><label>Username</label><input name='user' value='admin' readonly><label>Temporary setup password</label><div class='row'><input id='pw' type='password' name='password' maxlength='64' required autocomplete='off'><button class='secondary' type='button' onclick=\"let p=document.getElementById('pw');p.type=p.type==='password'?'text':'password'\">Show</button></div><button>Sign in</button></form><section><h2>Where is my password?</h2><p>Use admin and the temporary password shown on your PEPEW Clock display. It is the same password as the setup Wi-Fi. For a headless device, use the USB serial console.</p></section>");
  if(code!=200)h+=F("<p class='notice error'>Incorrect password or expired request. Wait a moment and try again.</p>");
  h+=pepewPageEnd();web.send(code,"text/html; charset=utf-8",h);
}
bool setupAccess() {
  if(!setupLocal())return false;
  // TFT QR conveys the unique WPA password for this isolated single-station AP.
  // All mutations still require setup CSRF. Headless keeps password login.
  if(displayEnabled())return true;
  const String cookie=web.header("Cookie");bool authorizedCookie=false;
  int begin=0;while(begin<(int)cookie.length()){int end=cookie.indexOf(';',begin);if(end<0)end=cookie.length();String part=cookie.substring(begin,end);part.trim();if(LanDiagnostics::sameSecret(part,String("pepew_setup=")+setupSession)){authorizedCookie=true;break;}begin=end+1;}
  if(setupSession.length()!=32 || !authorizedCookie || setupSessionPeer!=(uint32_t)web.client().remoteIP()) {
    setupLoginPage();return false;
  }return true;
}
String setupRandomPassword() {
  static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
  String out;out.reserve(12);while(out.length()<12){uint8_t v=(uint8_t)esp_random();const unsigned n=sizeof(alphabet)-1;if(v<256-(256%n))out+=alphabet[v%n];}return out;
}
// Compatibility runs are in-memory only: reboot or OTA restores NVS.
static PepewPoolSweep sweep;
static PepewPoolSweepReport sweepReport;
static PepewMiningConfig sweepOriginal={};
static void publishSweepState(){
  sweepReport.state=sweep.state;sweepReport.index=sweep.index;
  sweepReport.remaining_s=sweep.remaining(millis());
  LanDiagnostics::publishSweep(sweepReport);
}
static void captureSweepRow(){
  if(!sweep.running())return;
  auto &r=sweepReport.rows[sweep.index];
  r.profile=sweep.index;r.finished=1;r.duration_s=(millis()-sweep.began)/1000U;
  r.accepted=visit.acceptedSince(accepted);r.rejected=visit.rejectedSince(rejected);
  r.jobs=trial.jobs;r.sent=submittedShares-trial.firstSent;r.stale=visitStale;
  r.timeouts=shareReplyTimeouts-trial.firstTimeout;r.drops=trial.drops;r.difficulty=jobDiff;
  portENTER_CRITICAL(&miningMux);r.hashes=workerVisitHashes;r.found=workerVisitFound;r.exposure=workerVisitExposure;r.best=bestVisitProbe;memcpy(r.virtualHits,virtualHits,sizeof virtualHits);memcpy(r.shadowChecks,shadowChecks,sizeof shadowChecks);memcpy(r.shadowMismatches,shadowMismatches,sizeof shadowMismatches);portEXIT_CRITICAL(&miningMux);
}
static void applySweepPool(){
  PepewMiningConfig test=sweepOriginal;
  const auto &p=PEPEW_POOLS[sweep.index];
  strcpy(test.host,p.host);test.port=p.port;strcpy(test.password,p.password);
  strcpy(test.worker,strcmp(sweepOriginal.worker,"esp32-test178")?"esp32-test178":"esp32-test178b");
  switchMiningConfig(test);
  // Prevent normal global ID from hiding the separate test worker on Edison.
  stratumWorker=worker+"-v" FW_VERSION;
  poolRoute.enabled=false;
  publishSweepState();
}
static void cancelSweep(){
  LanDiagnostics::sweepCommand.store(0);
  if(!sweep.running())return;
  captureSweepRow();sweep.cancel();
  switchMiningConfig(sweepOriginal);
  memset(&sweepOriginal,0,sizeof(sweepOriginal));
  publishSweepState();
}
static void pollPoolSweep(){
  const uint8_t request=LanDiagnostics::sweepCommand.exchange(0);
  if(request==2){cancelSweep();return;}
  if(request==1&&!sweep.running()&&!otaTransferRequested&&!configure){
    sweepOriginal={};sweepOriginal.magic=PEPEW_CONFIG_MAGIC;sweepOriginal.port=poolPort;
    wallet.toCharArray(sweepOriginal.wallet,sizeof sweepOriginal.wallet);
    worker.toCharArray(sweepOriginal.worker,sizeof sweepOriginal.worker);
    poolHost.toCharArray(sweepOriginal.host,sizeof sweepOriginal.host);
    poolPassword.toCharArray(sweepOriginal.password,sizeof sweepOriginal.password);
    if(!pepewMiningConfigValid(sweepOriginal)||LanDiagnostics::currentMode()==LanDiagnostics::OFF){
      memset(&sweepOriginal,0,sizeof(sweepOriginal));return;
    }
    sweepReport=PepewPoolSweepReport{};sweep.start(millis());applySweepPool();return;
  }
  if(sweep.due(millis())){
    captureSweepRow();
    if(sweep.advance(millis()))applySweepPool();
    else {
      switchMiningConfig(sweepOriginal);
      memset(&sweepOriginal,0,sizeof(sweepOriginal));publishSweepState();
    }
  }else if(sweep.running()){
    static uint32_t previous=0;
    if(millis()-previous>=1000U){previous=millis();publishSweepState();}
  }
}
static void cancelQueuedSettings();
void startSetup() {
  if(configure) return;
  cancelQueuedSettings();
  configure=true; clockOtaSuspend(true); online=authorized=subscribed=active=false; pauseMining(); pool.stop();
  if(!LanDiagnostics::suspendForSetup()){Serial.println("LAN task did not stop; rebooting safely");ESP.restart();return;}
  discardedInflight+=(uint32_t)pendingCount;
  for(auto &slot:outstanding) slot.id=0; pendingCount=0;submitJobs.clear();lateAcks.clear();autoPace.sessionReset();firstSessionSubmitAt=0;
  // Enable RF before drawing credentials from the hardware RNG.
  WiFi.setAutoReconnect(false);WiFi.mode(WIFI_AP);
  setupKey=setupRandomPassword();setupCsrf=LanDiagnostics::randomHex();setupLoginNonce=LanDiagnostics::randomHex();setupSession="";
  char name[20];snprintf(name,sizeof(name),"PEPEW-%06lX",(unsigned long)(ESP.getEfuseMac()&0xffffff));setupSsid=name;
  setupStartedAt=millis();setupScreenState=255;setupLoginFailed=false;setupSessionPeer=0;
  setupWasConfigured=ssid.length()>0 && wallet.length()>0;
  if(!WiFi.softAP(setupSsid.c_str(),setupKey.c_str(),1,0,1)) {note("Setup AP failed");delay(1000);ESP.restart();return;}
  setupDnsActive=setupDns.start(53,"*",WiFi.softAPIP());
  if(!displayEnabled())Serial.printf("Setup AP %s password=%s, URL http://192.168.4.1; login admin, same password\n",setupSsid.c_str(),setupKey.c_str());
  else Serial.println("Setup AP active; credentials on TFT; login admin");
  if(!webStarted) {
    const char *keys[]={"Cookie"};web.collectHeaders(keys,1);
    web.on("/login",HTTP_GET,[](){if(setupLocal())setupLoginPage();});
    web.on("/login",HTTP_POST,[](){
      if(!setupLocal())return;
      if(setupLoginFailed && millis()-setupLastFailure<3000UL){setupLoginPage(429);return;}
      if(web.arg("user")!="admin" || !LanDiagnostics::sameSecret(web.arg("nonce"),setupLoginNonce) || !LanDiagnostics::sameSecret(web.arg("password"),setupKey)){
        setupLoginFailed=true;setupLastFailure=millis();setupLoginPage(401);return;
      }
      setupLoginFailed=false;setupSession=LanDiagnostics::randomHex();setupCsrf=LanDiagnostics::randomHex();setupLoginNonce=LanDiagnostics::randomHex();
      setupSessionPeer=(uint32_t)web.client().remoteIP();
      web.sendHeader("Set-Cookie","pepew_setup="+setupSession+"; Path=/; HttpOnly; SameSite=Strict");
      web.sendHeader("Location","/");web.send(303,"text/plain","");
    });
    web.on("/",HTTP_GET,[](){
      const IPAddress peer=web.client().remoteIP();
      if(configure&&peer[0]==192&&peer[1]==168&&peer[2]==4&&web.hostHeader()!="192.168.4.1"&&web.hostHeader()!="192.168.4.1:80"){
        setupHeaders();web.sendHeader("Location","http://192.168.4.1/");web.send(302,"text/plain","Open PEPEW Setup");return;
      }
      if(!setupAccess())return;
      String h=pepewPage("Device setup",FW_VERSION);
      h+=F("<p class='sub'>Smart Setup &middot; Wi-Fi 2.4 GHz</p><form method='POST' action='/save' id='setup'><input type='hidden' name='csrf' value='");
      h+=setupCsrf;
      h+=F("'><section class='step'><h2>1. Connect to Wi-Fi</h2><label>Wi-Fi network</label><input id='ssid' name='s' maxlength='32' required value='");
      h+=htmlEscape(ssid);
      h+=F("'><button type='button' class='secondary' onclick='scan()'>Scan Wi-Fi Networks</button><div id='networks' aria-live='polite'></div><label>Wi-Fi password</label><input name='p' type='password' maxlength='63' autocomplete='new-password'><small>Leave blank to keep the password for the same network. Hidden networks can be entered manually.</small><h2>Clock time zone</h2><label for='timezone'>Time zone</label><input id='timezone' name='timezone' list='zones' maxlength='64' required autocomplete='off' value='");
      h+=htmlEscape(ownerTimezone);
      h+=F("'><datalist id='zones'></datalist><button type='button' class='secondary' onclick='usePhoneZone()'>Use phone time zone</button><button type='button' class='secondary' onclick='useFixedOffset()'>Use phone UTC offset only</button><small id='tznotice' aria-live='polite'>Choose a city/time zone. Fixed offsets do not adjust for daylight saving.</small></section><section class='step'><h2>2. Mining Setup</h2><label>PEPEW wallet</label><input name='w' maxlength='80' required value='");
      h+=htmlEscape(wallet);
      h+=F("'><label>Device / worker name</label><input name='worker' maxlength='24' value='");h+=htmlEscape(worker);
      h+=F("'><label class='choice'><input type='checkbox' name='globalstats' value='1'");
      if(prefs.getString("global_id","").length()==32)h+=F(" checked");
      h+=F("> Participate in PEPEW Global Network (Edison PPLNS only)</label><small>Optional: the pool receives a random persistent worker ID instead of your custom worker name. GitHub will publish aggregate counts and estimated pool rate, never wallet addresses or IDs. No extra requests from the clock. Uncheck to opt out.</small><label>Mining pool</label><div id='pools'><label class='choice'><input type='radio' name='preset' value='lab'> Edison Lab</label><label class='choice'><input type='radio' name='preset' value='foztor'> Foztor</label><label class='choice'><input type='radio' name='preset' value='bowser'> Bowserlab</label><label class='choice'><input type='radio' name='preset' value='zpool'> Zpool</label><label class='choice'><input type='radio' name='preset' value='custom'> Custom Stratum</label></div><details id='advanced'><summary>Advanced Settings</summary><label>Pool host</label><input id='host' name='host' maxlength='80' required value='");
      h+=htmlEscape(poolHost);
      h+=F("'><label>Pool port</label><input id='port' name='port' type='number' min='1' max='65535' required value='");h+=String(poolPort);
      h+=F("'><label>Stratum password</label><input id='poolpass' name='poolpass' type='password' maxlength='128' autocomplete='new-password'><small>Blank keeps the existing password for the same pool. SOLO is not configured.</small></details></section><section class='step'><h2>3. Local Access</h2><p>Access your clock and download its recorded history from your phone or computer on the same trusted Wi-Fi.</p><label>Access password (8-64 characters)</label><div class='row'><input id='lanadmin' name='lanadmin' type='password' maxlength='64' autocomplete='new-password'><button type='button' class='secondary' onclick=\"show('lanadmin')\">Show</button></div><button type='button' class='secondary' onclick=\"generate('lanadmin')\">Generate new password</button><button type='button' class='secondary' onclick=\"copyField('lanadmin')\">Copy password</button><small>Blank password preserves the existing local access settings. Never expose this device to the Internet.</small><label class='choice'><input type='checkbox' name='landisable' value='1'> Disable local access</label><p id='feedback' aria-live='polite'></p></section><section class='step'><h2>4. Review settings</h2><p id='review'></p><p>Save only when your Wi-Fi, wallet and pool are correct. Your device will restart.</p><button type='submit'>Save &amp; Restart</button></section><div class='row'><button type='button' class='secondary' id='back' onclick='step(-1)'>Back</button><button type='button' id='next' onclick='step(1)'>Continue</button></div></form>");
      h+=R"HTML(<script>
const $=id=>document.getElementById(id), csrf=document.querySelector('[name=csrf]').value;
const presets={lab:['pool.pepepow.net','39333','x'],foztor:['stratum-eu.pepepow.foztor.net','13232','x'],bowser:['bowserlab.ddns.net','9912','x'],zpool:['hoohash-pepew.sea.mine.zpool.ca','8335','c=PEPEW,zap=PEPEW']};
const radios=[...document.querySelectorAll('[name=preset]')];let current=Object.keys(presets).find(k=>presets[k][0]===$('host').value&&presets[k][1]===$('port').value)||'custom';
radios.forEach(r=>{r.checked=r.value===current;r.onchange=()=>{const p=presets[r.value];if(p){$('host').value=p[0];$('port').value=p[1];$('poolpass').value=p[2]}$('advanced').open=!p;}});$('advanced').open=current==='custom';
const steps=[...document.querySelectorAll('.step')];let idx=0;
function paint(){steps.forEach((e,i)=>e.hidden=i!==idx);$('back').hidden=idx===0;$('next').hidden=idx===steps.length-1;if(idx===3)$('review').textContent='Wi-Fi: '+$('ssid').value+' | Time zone: '+$('timezone').value+' | Wallet: '+document.querySelector('[name=w]').value+' | Pool: '+$('host').value+':'+$('port').value;}
function phoneOffset(){const n=-new Date().getTimezoneOffset();return 'UTC'+(n<0?'-':'+')+String(Math.floor(Math.abs(n)/60)).padStart(2,'0')+':'+String(Math.abs(n)%60).padStart(2,'0');}
function useFixedOffset(){ $('timezone').value=phoneOffset();$('tznotice').textContent='Fixed offset selected. You must adjust it if the local time changes seasonally.'; }
async function usePhoneZone(){let z;try{z=Intl.DateTimeFormat().resolvedOptions().timeZone;}catch(_){}if(!z){useFixedOffset();return;}try{const r=await fetch('/timezone/check',{method:'POST',body:new URLSearchParams({csrf,timezone:z})});if(r.ok){$('timezone').value=z;$('tznotice').textContent='Detected from this phone: '+z+'. Verify that this is where the clock will be used.';}else{useFixedOffset();$('tznotice').textContent='The zone '+z+' has no supported recurring rule. Using the phone current UTC offset; adjust it manually after a seasonal change.';}}catch(_){$('timezone').value=z;$('tznotice').textContent='Phone time zone suggested. Verify before saving.';}}
let zoneNames=['UTC','Europe/Moscow','Europe/Kaliningrad','Europe/London','Europe/Paris','Europe/Berlin','Europe/Warsaw','Europe/Kyiv','America/New_York','America/Los_Angeles','Asia/Dubai','Asia/Kolkata','Asia/Tokyo','Australia/Sydney','Pacific/Auckland'];try{if(Intl.supportedValuesOf)zoneNames=[...new Set(zoneNames.concat(Intl.supportedValuesOf('timeZone')))];}catch(_){}for(const z of zoneNames){const o=document.createElement('option');o.value=z;$('zones').appendChild(o);}
if(!$('timezone').value)usePhoneZone();
function step(d){if(d>0)for(const e of steps[idx].querySelectorAll('input'))if(!e.checkValidity()){if(e.closest('details'))e.closest('details').open=true;e.reportValidity();return;}idx=Math.max(0,Math.min(steps.length-1,idx+d));paint();}
$('setup').addEventListener('submit',e=>{for(let i=0;i<steps.length;i++)for(const x of steps[i].querySelectorAll('input'))if(!x.checkValidity()){e.preventDefault();idx=i;paint();if(x.closest('details'))x.closest('details').open=true;x.reportValidity();return;}});
function show(id){const e=$(id);e.type=e.type==='password'?'text':'password';}
function copyField(id){const e=$(id),old=e.type;e.type='text';e.select();try{if(!document.execCommand('copy'))throw Error();$('feedback').textContent='Copied';}catch(_){$('feedback').textContent='Select the value and copy manually.';return;}e.type=old;}
async function generate(id){try{const r=await fetch('/generate',{method:'POST',body:new URLSearchParams({csrf,kind:id})});if(!r.ok)throw Error();$(id).value=await r.text();$(id).type='text';$('feedback').textContent='New value pending Save & Restart.';}catch(_){$('feedback').textContent='Generation failed. Try again.';}}
let scanning=false;
async function scan(){if(scanning)return;scanning=true;const out=$('networks');out.textContent='Scanning...';try{let r=await fetch('/scan',{method:'POST',body:new URLSearchParams({csrf})});for(let i=0;r.status===202&&i<15;i++){await new Promise(resolve=>setTimeout(resolve,700));r=await fetch('/scan',{method:'POST',body:new URLSearchParams({csrf})});}if(!r.ok)throw Error();const data=await r.json();out.textContent='';for(const n of data){const b=document.createElement('button');b.type='button';b.className='secondary';b.textContent=n.ssid+' · '+n.rssi+' dBm · '+(n.secure?'Protected':'Open');b.onclick=()=>{$('ssid').value=n.ssid;out.textContent='Selected: '+n.ssid;};out.appendChild(b)}if(!data.length)out.textContent='No networks found. Enter your network manually.';}catch(_){out.textContent='Scan unavailable. Enter your network manually.';}finally{scanning=false;}}
paint();
</script>)HTML";
      String oldPass;
      if(!LanDiagnostics::loadCredentials(oldPass) && !setupWasConfigured){
        h+=F("<script>document.getElementById('lanadmin').value='");h+=setupRandomPassword();
        h+=F("';</script>");
      }
      h+=pepewPageEnd();web.send(200,"text/html; charset=utf-8",h);
    });
    web.on("/timezone/check",HTTP_POST,[](){
      if(!setupAccess())return;
      if(!LanDiagnostics::sameSecret(web.arg("csrf"),setupCsrf)){web.send(403,"text/plain","Invalid token");return;}
      char rule[96];const String zone=web.arg("timezone");
      if(PepewTimezone::resolve(zone.c_str(),rule,sizeof(rule)))web.send(200,"text/plain","OK");
      else web.send(400,"text/plain","Unsupported time zone");
    });
    web.on("/generate",HTTP_POST,[](){
      if(!setupAccess())return;
      if(!LanDiagnostics::sameSecret(web.arg("csrf"),setupCsrf)){web.send(403,"text/plain","Invalid token");return;}
      const String k=web.arg("kind");
      if(k=="lanadmin")web.send(200,"text/plain",setupRandomPassword());
      else web.send(400,"text/plain","Unknown credential");
    });
    web.on("/scan",HTTP_POST,[](){
      if(!setupAccess())return;
      if(!LanDiagnostics::sameSecret(web.arg("csrf"),setupCsrf)){web.send(403,"text/plain","Invalid token");return;}
      static bool pending=false;
      if(!pending){WiFi.mode(WIFI_AP_STA);WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);WiFi.scanDelete();const int n=WiFi.scanNetworks(true,false);if(n==WIFI_SCAN_FAILED){web.send(503,"text/plain","Scan unavailable");return;}pending=true;}
      const int count=WiFi.scanComplete();
      if(count==WIFI_SCAN_RUNNING){web.send(202,"text/plain","Scanning");return;}
      pending=false;if(count<0){WiFi.scanDelete();web.send(503,"text/plain","Scan failed");return;}
      cJSON *arr=cJSON_CreateArray();if(!arr){WiFi.scanDelete();web.send(503,"text/plain","Memory unavailable");return;}
      int ids[32];const int limit=count<32?count:32;for(int i=0;i<limit;i++)ids[i]=i;
      std::sort(ids,ids+limit,[](int a,int b){return WiFi.RSSI(a)>WiFi.RSSI(b);});
      for(int j=0;j<limit;j++){const int i=ids[j];const String name=WiFi.SSID(i);if(!name.length())continue;cJSON *obj=cJSON_CreateObject();if(!obj)break;cJSON_AddStringToObject(obj,"ssid",name.c_str());cJSON_AddNumberToObject(obj,"rssi",WiFi.RSSI(i));cJSON_AddBoolToObject(obj,"secure",WiFi.encryptionType(i)!=WIFI_AUTH_OPEN);cJSON_AddItemToArray(arr,obj);}
      char *json=cJSON_PrintUnformatted(arr);cJSON_Delete(arr);WiFi.scanDelete();if(json){web.send(200,"application/json",json);cJSON_free(json);}else web.send(503,"text/plain","Memory unavailable");
    });
    web.on("/save",HTTP_POST,[](){
      if(!setupAccess())return;
      if(!web.hasArg("csrf") || setupCsrf.length()!=32 || web.arg("csrf")!=setupCsrf) {setupMessage(403,"Invalid setup token","Return to setup and try again.");return;}
      String s=web.arg("s"),p=web.arg("p"),w=web.arg("w");
      String wr=web.arg("worker"), h=web.arg("host"), pp=web.arg("poolpass");
      w.trim();wr.trim();h.trim();pp.trim();
      uint16_t requestedPort=0;
      const String portText=web.arg("port");
      if(s.length()==0 || s.length()>32 || p.length()>63 || w.length()<20 || w.length()>80 ||
         strspn(w.c_str(),"123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz")!=w.length() ||
         wr.length()>24 || h.length()>80 || pp.length()>128 || pp.indexOf("m=solo")>=0 ||
         !pepewSafeIdentifier(wr.c_str(),wr.length()) || !pepewSafeHostname(h.c_str(),h.length()) ||
         !pepewPrintable(pp.c_str(),pp.length()) || !pepewParsePort(portText.c_str(),portText.length(),requestedPort)) {
        setupMessage(400,"Check your settings","The Wi-Fi name, wallet, worker or pool parameters are invalid.");return;
      }
      if(h.length()==0) h="pool.pepepow.net";
      if(wr.length()==0) wr="esp32";
      if(!pp.length()) pp=(h==poolHost && requestedPort==poolPort && poolPassword.length())?poolPassword:String("x");
      const String lanAdmin=web.arg("lanadmin");
      const bool lanDisable=web.arg("landisable")=="1";
      if(!LanDiagnostics::validCredentialChange(lanAdmin,lanDisable)) {setupMessage(400,"Check local access","Use a valid access password (8–64 printable characters).");return;}
      const String zone=web.arg("timezone");
      char tzRule[96];if(!PepewTimezone::resolve(zone.c_str(),tzRule,sizeof(tzRule))){setupMessage(400,"Check time zone","Choose a supported city/time zone or the fixed UTC offset shown by your phone.");return;}
      // Check each NVS write; this does not make the multi-key operation atomic.
      bool saved=prefs.putString("ssid",s)==s.length();
      if(p.length() || s!=ssid) saved=(prefs.putString("pass",p)==p.length() && prefs.getString("pass","")==p) && saved;
      saved=(prefs.putString("wallet",w)==w.length()) && saved;
      saved=(prefs.putString("worker",wr)==wr.length()) && saved;
      saved=(prefs.putString("pool",h)==h.length()) && saved;
      saved=(prefs.putUShort("port",requestedPort)==sizeof(uint16_t)) && saved;
      saved=(prefs.putString("poolpass",pp)==pp.length()) && saved;
      saved=(prefs.putString("timezone",zone)==zone.length()) && saved;
      if(saved){
        if(web.arg("globalstats")=="1"){
          String gid=prefs.getString("global_id","");
          if(gid.length()!=32 || strspn(gid.c_str(),"0123456789abcdef")!=32)gid=LanDiagnostics::randomHex();
          saved=gid.length()==32 && prefs.putString("global_id",gid)==gid.length();
        }else if(prefs.isKey("global_id"))saved=prefs.remove("global_id");
      }
      if(saved)saved=LanDiagnostics::configureCredentials(lanAdmin,lanDisable);
      if(saved&&prefs.isKey("mining_cfg"))saved=prefs.remove("mining_cfg");
      if(!saved) {setupMessage(500,"Settings not fully saved","Storage write failed. Verify settings and try again.");return;}
      setupCsrf="";
      setupMessage(200,"Settings saved!","Your PEPEW Clock is restarting. Reconnect your phone to your home Wi-Fi. Check the clock display for its local IP and QR code. Mining will start after connection to the selected pool. You can close this page."); delay(800);ESP.restart();
    });
    // OS connectivity probes and unknown paths redirect only from the setup subnet.
    // Do not grant access on a probe or serve sensitive content under another Host.
    web.onNotFound([](){const IPAddress peer=web.client().remoteIP();setupHeaders();
      if(!configure||peer[0]!=192||peer[1]!=168||peer[2]!=4){web.send(403,"text/plain","Unavailable");return;}
      web.sendHeader("Location","http://192.168.4.1/");web.send(302,"text/plain","Open PEPEW Setup");});
    web.begin();webStarted=true;
  }
  note("Setup mode");showSetupScreen();
}

// -------------------------- PEPEW Lab Pool: original v1.2 mining engine
int nibble(char c) {
  if(c>='0'&&c<='9') return c-'0';if(c>='A'&&c<='F') return c-'A'+10;
  if(c>='a'&&c<='f') return c-'a'+10;return -1;
}
bool decode(const String &s,uint8_t *out,size_t n) {
  if(s.length()!=2*n) return false;
  for(size_t i=0;i<n;i++) {
    int a=nibble(s[2*i]),b=nibble(s[2*i+1]);if(a<0||b<0) return false;
    out[i]=(a<<4)|b;
  }return true;
}
String item(cJSON *a,int i) {
  const char *s=cJSON_GetStringValue(cJSON_GetArrayItem(a,i));return s?s:"";
}
void setTarget(double wire) {
  // Only verified endpoints reach this routine; no silent Custom→Edison.
  const double diff1=usesHooTarget(poolProfile())?ldexp(65535.0,208):ldexp(65535.0,224);
  encodeThreshold(diff1/(wire/65536.0),target);
  includeBlockThreshold(visitWork.bits,target);
}
// Portable, host-validated double SHA-256 (no mbedTLS dependency).
void sha256d(const uint8_t *data,size_t size,uint8_t *digest) {
  pepew_sha256d(data,size,digest);
}

static bool jobValidationFailed(uint8_t detail){
  LanDiagnostics::recordEvent(LanDiagnostics::EV_PARSE_FAILURE,0,activeGeneration(),0,nextDiff,255,detail);
  return false;
}
bool newJob(cJSON *p) {
  if(!subscribed) return jobValidationFailed(10);
  if(!(nextDiff>0)) return jobValidationFailed(11);
  if(!cJSON_IsArray(p)||cJSON_GetArraySize(p)<9) return jobValidationFailed(12);
  uint8_t h[80]={}, branch[64];
  String id=item(p,0), tm=item(p,7);
  cJSON *branches=cJSON_GetArrayItem(p,4);
  if(!id.length() || id.length()>128 || !pepewPrintable(id.c_str(),id.length()) ||
     !cJSON_IsArray(branches) || cJSON_GetArraySize(branches)>64 ||
     !cJSON_IsBool(cJSON_GetArrayItem(p,8)) || !decode(item(p,5),h,4) ||
     !decode(item(p,1),h+4,32) || !decode(tm,h+68,4) || !decode(item(p,6),h+72,4)) return jobValidationFailed(13);
  const String cb1=item(p,2), cb2=item(p,3);
  const size_t total=cb1.length()+extra1.length()+extra2.length()+cb2.length();
  if(total%2!=0 || total>8192) return jobValidationFailed(14);
  String cb=cb1+extra1+extra2+cb2;
  if(cb.length()!=total) return jobValidationFailed(15);
  std::vector<uint8_t> bytes(cb.length()/2);
  if(bytes.empty()||!decode(cb,bytes.data(),bytes.size())) return jobValidationFailed(16);
  sha256d(bytes.data(),bytes.size(),branch);
  for(int i=0;i<cJSON_GetArraySize(branches);i++) {
    if(!decode(item(branches,i),branch+32,32)) return jobValidationFailed(17);
    appendMerkleNode(branch,branch+32);
  }
  visitWork.bits=finishStratumHeader(h,branch);
  setTarget(nextDiff);jobDiff=nextDiff;
  if(!poolRoute.route && poolProfile()==1 && jobDiff>=0.65536 && jobDiff<3276.8)
    foztorLastLowerWire=jobDiff;
  trial.job(readMinerSnapshot().hashes,target);
  const unsigned previousObserved=suggestion.observed;
  const double previousApplied=suggestion.applied;
  suggestion.onJob(jobDiff);
  job=id;jobTime=tm;
  lastJobAt=millis();
  publishMiningWork(h,target);
  const uint32_t generation=activeGeneration();
  if(!submitJobs.put(generation,id.c_str(),extra2.c_str(),tm.c_str(),jobDiff,cJSON_IsTrue(cJSON_GetArrayItem(p,8)),h,target))return jobValidationFailed(18);
  if(suggestion.sent && (previousObserved!=suggestion.observed || previousApplied!=jobDiff))
    LanDiagnostics::recordEvent(LanDiagnostics::EV_DIFF_JOB,DiffTrial::id,generation,suggestion.reply,jobDiff,255,suggestion.observed);
  LanDiagnostics::recordJobProof(generation,h,target);
  LanDiagnostics::recordEvent(LanDiagnostics::EV_NOTIFY,0,generation,shareQueue?uxQueueMessagesWaiting(shareQueue):0,jobDiff,255,cJSON_IsTrue(cJSON_GetArrayItem(p,8))?1:0,visitWork.bits,usesHooTarget(poolProfile())?208:224);
  SerialTrace::event("JOB\tgen=%lu\tjob=%s\twireDiff=%.9g\tntime=%s",
     (unsigned long)generation,job.c_str(),jobDiff,jobTime.c_str());
  // Detailed headers (150+ hex chars) are useful only during PoW debugging;
  // formatting them on every job wastes time and serial bandwidth.
  if(SerialTrace::verboseEnabled()) {
    char headerHex[153]={},targetHex[65]={};
    const char alphabet[]="0123456789abcdef";
    for(int i=0;i<76;i++) {headerHex[2*i]=alphabet[h[i]>>4];headerHex[2*i+1]=alphabet[h[i]&15];}
    for(int i=0;i<32;i++) {targetHex[2*i]=alphabet[target[i]>>4];targetHex[2*i+1]=alphabet[target[i]&15];}
    SerialTrace::event("WORK_HEADER\tgen=%lu\thex=%s",(unsigned long)generation,headerHex);
    SerialTrace::event("WORK_TARGET\tgen=%lu\thex=%s",(unsigned long)generation,targetHex);
  }
  return true;
}
static String activeWorker(){return poolRoute.route?worker+"-v" FW_VERSION:stratumWorker;}
static String activeLogin(){
  if(poolProfile()==3)return wallet;
  return wallet+"."+activeWorker();
}
static String activePoolPassword(){
  if(poolRoute.route)return "x";
  if(poolProfile()!=3||pepewZpoolHasWorker(poolPassword.c_str()))return poolPassword;
  if(poolPassword=="x"||!poolPassword.length())return worker;
  if(poolPassword.startsWith("x,"))return worker+poolPassword.substring(1);
  return worker+","+poolPassword;
}
static void selectPool(uint8_t next,uint8_t reason){
  const uint8_t old=poolRoute.route;
  if(!poolRoute.select(next,millis()))return;
  routePace[old]=autoPace;routeGap[old]=submitMinGapMs;
  autoPace=routePace[next];autoPace.sessionReset();
  submitMinGapMs=pacingAuto?routeGap[next]:pacingFloorMs;
  visitWork.begin(rateSeconds());poolRateWindow.clear();poolRateMhs=0;poolRateWindowMs=0;
  routeFirstAckAt=0;
  LanDiagnostics::setActivePool(next);
  LanDiagnostics::recordEvent(LanDiagnostics::EV_POOL_SWITCH,0,activeGeneration(),poolRoute.switches,0,255,reason,old,next);
}
static void countStale(const ShareCandidate &c){
  ++staleCandidates;++routeStale[c.route];
  const auto why=pepewSameVisitSession(c,visit.number,lanPoolConnections)?submitJobs.reason(c.generation):STALE_SESSION;
  ++staleReasons[why];
  if(c.visit==visit.number)++visitStale;
  LanDiagnostics::recordEvent(LanDiagnostics::EV_STALE,0,c.generation,millis()-c.foundAt,0,c.core,why,c.visit,c.session,c.trace);
}
void publishLanSnapshot();
void drop(const char *reason) {
  const bool onlineBeforeDrop=online;
  if(online){
    uint8_t detail=LanDiagnostics::DISC_OTHER;
    if(!strcmp(reason,"Stratum silent after share ACK timeout")){++disconnectAckSilent;detail=LanDiagnostics::DISC_ACK_SILENT;}
    else if(!strcmp(reason,"Stratum sustained ACK stall")||!strcmp(reason,"Repeated Stratum share ACK timeouts; reconnect")){++disconnectAckStall;detail=LanDiagnostics::DISC_ACK_STALL;}
    else if(!strcmp(reason,"Stratum idle deadline"))detail=LanDiagnostics::DISC_IDLE;
    else if(!strcmp(reason,"Local mining settings change"))detail=LanDiagnostics::DISC_SETTINGS;
    else if(!strcmp(reason,"Pool reconnect")){++disconnectTcp;detail=LanDiagnostics::DISC_TCP;}
    else if(!strcmp(reason,"Stratum handshake/job timeout")){++disconnectHandshake;detail=LanDiagnostics::DISC_HANDSHAKE;}
    else if(!strcmp(reason,"WiFi lost")){++disconnectWifi;detail=LanDiagnostics::DISC_WIFI;}
    else if(strstr(reason,"setup")||strstr(reason,"Setup")||!strcmp(reason,"Wi-Fi recovery"))detail=LanDiagnostics::DISC_SETUP;
    else if(!strcmp(reason,"OTA firmware transfer"))detail=LanDiagnostics::DISC_OTA;
    else if(!strcmp(reason,"Factory Reset"))detail=LanDiagnostics::DISC_RESET;
    else if(!strcmp(reason,"Stratum low difficulty quarantine"))detail=LanDiagnostics::DISC_LOW_DIFF;
    else if(!strcmp(reason,"Stratum rejection quarantine"))detail=LanDiagnostics::DISC_OTHER_REJECT;
    else if(strstr(reason,"JSON")||strstr(reason,"difficulty")||strstr(reason,"subscribe")||strstr(reason,"authorize")||strstr(reason,"subscription"))detail=LanDiagnostics::DISC_PROTOCOL;
    if(detail!=LanDiagnostics::DISC_SETTINGS){
      ++trial.drops;trial.disconnect=detail;
    }
    // Observe the existing client buffer only at a failure boundary.
    const uint32_t kernel=pool.kernelPending(),cached=pool.cached();
    LanDiagnostics::recordEvent(LanDiagnostics::EV_TCP_STATE,0,activeGeneration(),kernel,0,255,2,cached,pool.eof()?0xffffffffU:pool.fatal());
    uint32_t probeError=0;const uint32_t socketError=pool.closingError(probeError);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_TCP_ERROR,0,activeGeneration(),socketError,0,255,1,probeError,pool.hasFd()?1:0);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_RX_STATE,0,activeGeneration(),cached,0,255,2,line.length(),millis()-lastRx);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_SESSION_RX,0,activeGeneration(),pool.calls(),0,255,0,pool.dataCalls(),pool.emptyCalls());
    LanDiagnostics::recordEvent(LanDiagnostics::EV_SESSION_AGE,0,activeGeneration(),millis()-sessionConnectedAt,jobDiff,255,detail,routeFirstAckAt?routeFirstAckAt-sessionConnectedAt:0xffffffffU,rejectQuarantines);
    // Compact counters remain meaningful even if early RX_FRAME events are overwritten.
    LanDiagnostics::recordEvent(LanDiagnostics::EV_SESSION_FLOW,rxSessionAckFrames,rxSessionNotifyFrames,txSessionSubmitFrames,0,255,pool.direct()?1:0,rxSessionDiffFrames,rxSessionLastKind);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_DISCONNECT,0,activeGeneration(),pendingCount,jobDiff,255,detail,rxSessionFrames,rxSessionBytes);
  }
  SerialTrace::event("DISCONNECT\treason=%s\tA=%lu\tR=%lu\tsent=%lu",
    reason,(unsigned long)accepted,(unsigned long)rejected,(unsigned long)submittedShares);
  discardedInflight+=(uint32_t)pendingCount;
  SerialTrace::event("LINK_DROP\tinflightAbandoned=%u totalAbandoned=%lu buffered=%u byteAgeMs=%lu frameAgeMs=%lu",
    (unsigned)pendingCount,(unsigned long)discardedInflight,
    (unsigned)(shareQueue?uxQueueMessagesWaiting(shareQueue):0U),
    (unsigned long)(lastRxByteAt?millis()-lastRxByteAt:0U),
    (unsigned long)(lastRxFrameAt?millis()-lastRxFrameAt:0U));
  const bool incompatible=!strcmp(reason,"Stratum low difficulty quarantine")||!strcmp(reason,"Stratum rejection quarantine");
  // Disable new publications first. A producer which already reserved a
  // queue write may complete it; wait only for that short nonblocking write,
  // never for a hashing/matrix operation. Tagged late entries are safe even
  // if the bound is reached.
  pauseMining();
  const uint32_t stoppedAt=millis();
  while(queuePublishers.load()&&millis()-stoppedAt<50U)vTaskDelay(1);
  pool.stop();online=authorized=subscribed=active=false;
  rejectGuard.reset();
  for(auto &slot:outstanding) slot.id=0;pendingCount=0;consecutiveReplyTimeouts=0;
  submitJobs.clear();
  ShareCandidate oldCandidate;while(shareQueue&&xQueueReceive(shareQueue,&oldCandidate,0)==pdTRUE)countStale(oldCandidate);
  lateAcks.clear();autoPace.sessionReset();firstSessionSubmitAt=0;
  // Preserve adaptive pacing through reconnects. Previous versions reset it
  // immediately, cancelling every backoff adjustment after an ACK timeout.
  replySuccessStreak=0;
  lastSubmitAt=0;sessionConnectedAt=0;lastMatchedAckAt=0;
  // Do NOT zero the hashrate meter on a network event. Its real-hash
  // 30s window naturally decays while the mining worker is paused.
  trial.stop(readMinerSnapshot().hashes);
  repeatFoztorDiff=onlineBeforeDrop && poolProfile()==1 && suggestion.reply==1 &&
      suggestion.observed==1 && !strcmp(reason,"Pool reconnect");
  suggestion=DiffTrial{};lastJobAt=0;
  visitWork.bits=0;nextDiff=jobDiff=0;line="";extra1="";extra2="";
  retryAt=millis()+5000;note(reason);
  if(incompatible){
    ++rejectQuarantines;
    if(poolRoute.route)selectPool(0,3);
    rejectCooldownMs=rejectCooldownMs?std::min<uint32_t>(900000U,rejectCooldownMs*2U):60000U;
    retryAt=millis()+rejectCooldownMs;
    return;
  }
  if(poolRoute.enabled&&RESERVE_PROFILE_VERIFIED&&PepewPoolFailover::networkFailure(reason)&&WiFi.status()==WL_CONNECTED){
    const bool toReserve=poolRoute.route==0;
    selectPool(toReserve?1:0,1);
    retryAt=millis()+(toReserve?250U:5000U);
  }
}
bool request(uint32_t id,const char *method,std::initializer_list<String> args) {
  cJSON *root=cJSON_CreateObject();
  if(!root)return false;
  cJSON_AddNumberToObject(root,"id",id);cJSON_AddStringToObject(root,"method",method);
  cJSON *params=cJSON_AddArrayToObject(root,"params");
  if(!params){cJSON_Delete(root);return false;}
  for(const String &v:args)cJSON_AddItemToArray(params,cJSON_CreateString(v.c_str()));
  char *msg=cJSON_PrintUnformatted(root);cJSON_Delete(root);
  if(!msg)return false;
  const size_t bytes=strlen(msg);
  String packet;
  bool ready=packet.reserve(bytes+2);
  if(ready){packet=msg;packet+='\n';}
  cJSON_free(msg);
  if(!ready || packet.length()!=bytes+1)return false;
  LanDiagnostics::recordTrace(1,activeGeneration(),packet.c_str(),packet.length());
  const uint32_t txStarted=millis();
  const size_t written=pool.write((const uint8_t*)packet.c_str(),packet.length());
  const uint32_t txElapsed=millis()-txStarted;
  ++txFrames;txBytes+=written;if(txElapsed>txMaxMs)txMaxMs=txElapsed;
  const uint8_t kind=!strcmp(method,"mining.subscribe")?1:(!strcmp(method,"mining.authorize")?2:(!strcmp(method,"mining.submit")?3:0));
  LanDiagnostics::recordEvent(LanDiagnostics::EV_TX_FRAME,id,activeGeneration(),written,0,255,kind,packet.length(),txElapsed);
  if(written!=packet.length()){
    ++shareTxFailures;
    Serial.printf("[TX] incomplete %s id=%lu sent=%u/%u; reconnect required\n",
       method,(unsigned long)id,(unsigned)written,(unsigned)packet.length());
    return false;
  }
  return true;
}
// Match asynchronous share responses to the correct mining.submit ID.
int findOutstanding(uint32_t id) {
  for(int i=0;i<MAX_OUTSTANDING_SHARES;i++)
    if(outstanding[i].id==id) return i;
  return -1;
}
bool addOutstanding(uint32_t id,uint32_t now,double wireDiff,uint8_t core,uint32_t generation,uint32_t trace) {
  for(auto &slot:outstanding) {
    if(slot.id==0) {
      slot.id=id;slot.sentAt=now;slot.wireDiff=wireDiff;slot.core=core;slot.generation=generation;slot.trace=trace;pendingCount++;return true;
    }
  }
  return false;
}
void clearOutstanding(int i) {
  if(i<0 || i>=MAX_OUTSTANDING_SHARES || !outstanding[i].id) return;
  outstanding[i].id=0;
  if(pendingCount)pendingCount--;
  lastReplyAt=millis();
}
static bool checkRejectGuard(bool positive,PepewReject rejection){
  if(positive)rejectCooldownMs=0;
  const bool low=rejection==POOL_REJECT_LOW_DIFF;
  const bool ambiguous=usesHooTarget(poolProfile())&&rejection==POOL_REJECT_OTHER&&visitWork.code==25;
  const uint8_t streak=rejectGuard.outcome(!positive&&(low||ambiguous));
  if(streak==3){SerialTrace::event("REJECTION_WARNING\tstreak=3");LanDiagnostics::recordEvent(LanDiagnostics::EV_REJECT_GUARD,0,activeGeneration(),streak,jobDiff,255,1,visitWork.code,uint8_t(rejection));}
  if(streak>=5){
    SerialTrace::event("REJECTION_QUARANTINE\tstreak=%u",(unsigned)streak);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_REJECT_GUARD,0,activeGeneration(),streak,jobDiff,255,2,visitWork.code,uint8_t(rejection));
    drop(low?"Stratum low difficulty quarantine":"Stratum rejection quarantine");return true;
  }
  return false;
}
// Encode wire shape and numeric error only; never export untrusted server text.
static uint32_t ackErrorCode(const cJSON *err){
  const cJSON *code=cJSON_IsArray(err)?cJSON_GetArrayItem(err,0):(cJSON_IsObject(err)?cJSON_GetObjectItem(err,"code"):nullptr);
  return cJSON_IsNumber(code)?uint32_t(int32_t(code->valueint)):0U;
}
static PepewReject classifyPoolError(const cJSON *err){
  const cJSON *msg=cJSON_IsArray(err)?cJSON_GetArrayItem(err,1):(cJSON_IsObject(err)?cJSON_GetObjectItem(err,"message"):err);
  const PepewReject kind=pepewClassifyReject(int(ackErrorCode(err)),cJSON_GetStringValue(msg));
  trial.reject=1+uint8_t(kind); // fixed categories only, no server strings
  return kind;
}
static uint32_t ackWireShape(const cJSON *res,const cJSON *err){
  const uint32_t resultKind=!res?0U:(cJSON_IsTrue(res)?1U:(cJSON_IsFalse(res)?2U:(cJSON_IsNull(res)?3U:4U)));
  const uint32_t errorKind=!err?0U:(cJSON_IsNull(err)?1U:(cJSON_IsArray(err)?2U:(cJSON_IsObject(err)?3U:(cJSON_IsString(err)?4U:5U))));
  return resultKind|(errorKind<<4);
}
void message(cJSON *root) {
  cJSON *res=cJSON_GetObjectItem(root,"result"),*err=cJSON_GetObjectItem(root,"error");
  cJSON *params=cJSON_GetObjectItem(root,"params");
  const char *method=cJSON_GetStringValue(cJSON_GetObjectItem(root,"method"));
  if(method) {
    if(!strcmp(method,"mining.set_difficulty")) {
      cJSON *difficulty=cJSON_GetArrayItem(params,0);
      nextDiff=cJSON_GetNumberValue(difficulty);
      if(!cJSON_IsArray(params)||!cJSON_IsNumber(difficulty)||!pepewValidDifficulty(nextDiff)) drop("Bad difficulty");
      else {
        suggestion.announcedByPool();
        LanDiagnostics::recordEvent(LanDiagnostics::EV_DIFFICULTY,0,activeGeneration(),0,nextDiff,255,0);
        SerialTrace::event("DIFFICULTY\twire=%.12g",nextDiff);
      }
    } else if(!strcmp(method,"mining.notify")) {
      // Job ledger retains previous generations only when clean_jobs is false.
      const cJSON *clean=cJSON_GetArrayItem(params,8);
      if(cJSON_IsTrue(clean))notifyClean++;else notifyKeep++;
      active=newJob(params);if(!active){submitJobs.clear(STALE_INVALID);pauseMining();}
      SerialTrace::event("NOTIFY\tclean=%u totalClean=%lu totalKeep=%lu queue=%u",
        (unsigned)cJSON_IsTrue(clean),(unsigned long)notifyClean,
        (unsigned long)notifyKeep,
        (unsigned)(shareQueue?uxQueueMessagesWaiting(shareQueue):0U));
      note(active?"Job received":"Unsupported job");
    } else if(!strcmp(method,"mining.set_extranonce")){
      const String fresh=item(params,0);
      const double n=cJSON_GetNumberValue(cJSON_GetArrayItem(params,1));
      uint8_t tmp[32];
      if(!subscribed||!cJSON_IsString(cJSON_GetArrayItem(params,0))||fresh.length()>64||
         !decode(fresh,tmp,fresh.length()/2)||!(n>=1&&n<=16&&n==floor(n))){
        drop("Bad subscription update");return;
      }
      active=false;pauseMining();submitJobs.clear(STALE_INVALID);jobWaitAt=millis();lastJobAt=0;jobDiff=0;visitWork.bits=0;
      trial.stop(readMinerSnapshot().hashes);
      extra1=fresh;extra2="";for(int i=0;i<int(n);++i)extra2+="00";
      LanDiagnostics::recordEvent(LanDiagnostics::EV_EXTRA,0,activeGeneration(),uint32_t(n),0,255,0);
    } else if(!strcmp(method,"mining.set_target")){
      LanDiagnostics::recordEvent(LanDiagnostics::EV_TARGET_UNKNOWN,0,activeGeneration(),0,0,255,0);
      drop("Unsupported difficulty target");
    }
    return;
  }
  double id=cJSON_GetNumberValue(cJSON_GetObjectItem(root,"id"));
  bool ok=(!err||cJSON_IsNull(err));
  if(id==DiffTrial::id){
    if(suggestion.sent&&(!suggestion.reply||suggestion.reply==4)){
      suggestion.reply=ok&&cJSON_IsTrue(res)?1:(!ok||cJSON_IsFalse(res)?2:3);
      LanDiagnostics::recordEvent(LanDiagnostics::EV_SUGGEST,DiffTrial::id,activeGeneration(),ackErrorCode(err),suggestion.requested,255,suggestion.reply);
    }
    return;
  }
  if(id==1) {
    if(subscribed || !cJSON_IsArray(res)) {drop("Unexpected subscribe response");return;}
    extra1=item(res,1);double n=cJSON_GetNumberValue(cJSON_GetArrayItem(res,2));
    uint8_t tmp[32];
    if(!ok||extra1.length()>64||!decode(extra1,tmp,extra1.length()/2)||
       !(n>=1&&n<=16&&n==floor(n))) {LanDiagnostics::recordEvent(LanDiagnostics::EV_SUBSCRIPTION,1,activeGeneration(),ackErrorCode(err),0,255,0,extra1.length(),ackWireShape(res,err));drop("Subscribe failed");return;}
    extra2="";for(int i=0;i<(int)n;i++)extra2+="00";
    subscribed=true;
    LanDiagnostics::recordEvent(LanDiagnostics::EV_SUBSCRIPTION,1,activeGeneration(),uint32_t(extra1.length()/2),0,255,1,uint32_t(n),ackWireShape(res,err));
    if(!request(2,"mining.authorize",{activeLogin(),activePoolPassword()}))drop("Stratum authorize TX failed");
  } else if(id==2) {
    if(!subscribed || authorized) {drop("Unexpected authorize response");return;}
    authorized=ok&&cJSON_IsTrue(res);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_AUTHORIZATION,2,activeGeneration(),ackErrorCode(err),0,255,authorized?1:0,ackWireShape(res,err));
    if(!authorized) drop("Wallet rejected");
    else {authorizeMiningWork();note(active?"Mining":"Waiting for job");}
  } else if(id>=3 && id<=2000000000.0 && id==floor(id) &&
            findOutstanding((uint32_t)id)>=0) {
    const int index=findOutstanding((uint32_t)id);
    const bool positive=ok&&cJSON_IsTrue(res);
    const PepewReject rejection=positive?POOL_REJECT_OTHER:classifyPoolError(err);
    if(positive) {
      accepted++;++coreAccepted[outstanding[index].core];acceptedWireDiffSum+=outstanding[index].wireDiff;++routeAccepted[poolRoute.route];routeAcceptedDiff[poolRoute.route]+=outstanding[index].wireDiff;
      visitWork.credit(rateSeconds(),outstanding[index].wireDiff);
      if(verifiedPoolEstimate()||foztorRateModel())poolRateWindow.credit(rateSeconds(),outstanding[index].wireDiff);
    }
    else {
      rejected++;++routeRejected[poolRoute.route];++rejectReasons[rejection];visitWork.reject(ackErrorCode(err));rejectedWireDiffSum+=outstanding[index].wireDiff;
      Serial.printf("[SHARE] rejected id=%lu code=%lu category=%u wireDiff=%.9g\n",
        (unsigned long)id,(unsigned long)ackErrorCode(err),(unsigned)rejection,outstanding[index].wireDiff);
    }
    SerialTrace::event("ACK\tid=%lu\tok=%u\twireDiff=%.12g\tA=%lu\tR=%lu",
      (unsigned long)id,(unsigned)(ok&&cJSON_IsTrue(res)),
      outstanding[index].wireDiff,(unsigned long)accepted,(unsigned long)rejected);
    uint32_t elapsed=millis()-outstanding[index].sentAt;
    totalAckLagMs+=elapsed;shareAckCount++;ackHistogram.record(elapsed);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_ACK,(uint32_t)id,outstanding[index].generation,elapsed,outstanding[index].wireDiff,outstanding[index].core,positive?0:uint8_t(rejection)+1,ackErrorCode(err),ackWireShape(res,err),outstanding[index].trace);
    SerialTrace::event("ACK_LATENCY\tid=%lu\tms=%lu",
      (unsigned long)id,(unsigned long)elapsed);
    clearOutstanding(index);consecutiveReplyTimeouts=0;lastMatchedAckAt=millis();
    if(verifiedPoolEstimate()){if(positive)edisonRxProbe.positive();else edisonRxProbe.interrupt();}
    if(positive&&!routeFirstAckAt){routeFirstAckAt=millis();LanDiagnostics::recordEvent(LanDiagnostics::EV_POOL_FIRST_ACK,(uint32_t)id,activeGeneration(),routeFirstAckAt-sessionConnectedAt,0,255,0,routeFirstAckAt-poolRoute.selectedAt,0);}
    if(checkRejectGuard(positive,rejection))return;
    // AUTO evaluates a bounded batch of responses, not a single lost ACK.
    if(pacingAuto){
      const bool backlog=shareQueue&&uxQueueMessagesWaiting(shareQueue)>0;
      if(ok&&cJSON_IsTrue(res))autoPace.positive(submitMinGapMs,backlog,elapsed);
      else if(rejection==POOL_REJECT_RATE_LIMIT)autoPace.limited(submitMinGapMs,pacingCeilMs);
      else if(rejection!=POOL_REJECT_LOW_DIFF)autoPace.reject(submitMinGapMs,backlog);
      else autoPace.interruptRecovery();
    }else if(!(ok&&cJSON_IsTrue(res)))replySuccessStreak=0;
    else if(++replySuccessStreak>=4) {
      replySuccessStreak=0;
      if(submitMinGapMs>pacingFloorMs)
        submitMinGapMs=std::max(pacingFloorMs,submitMinGapMs-250U);
    }
  } else if(id>=3 && id<=2000000000.0 && id==floor(id)) {
    PepewLateAck late;
    if(lateAcks.take((uint32_t)id,millis(),late)){
      ++lateResolved;lastMatchedAckAt=millis();consecutiveReplyTimeouts=0;
      uint8_t eventDetail=0;
      PepewReject lateRejection=POOL_REJECT_OTHER;
      if(ok&&cJSON_IsTrue(res)){
        ++accepted;++coreAccepted[late.core];acceptedWireDiffSum+=late.wireDiff;++routeAccepted[poolRoute.route];routeAcceptedDiff[poolRoute.route]+=late.wireDiff;
        visitWork.credit(rateSeconds(),late.wireDiff);
        if(verifiedPoolEstimate()||foztorRateModel())poolRateWindow.credit(rateSeconds(),late.wireDiff);
      }else{
        ++rejected;++routeRejected[poolRoute.route];rejectedWireDiffSum+=late.wireDiff;
        const PepewReject rejection=classifyPoolError(err);
        if(pacingAuto)autoPace.interruptRecovery();
        if(verifiedPoolEstimate())edisonRxProbe.interrupt();
        lateRejection=rejection;++rejectReasons[rejection];visitWork.reject(ackErrorCode(err));eventDetail=uint8_t(rejection)+1;if(pacingAuto&&rejection==POOL_REJECT_RATE_LIMIT)autoPace.limited(submitMinGapMs,pacingCeilMs);
      }
      const uint32_t elapsed=millis()-late.sentAt;++shareAckCount;totalAckLagMs+=elapsed;ackHistogram.record(elapsed);
      LanDiagnostics::recordEvent(LanDiagnostics::EV_LATE_ACK,(uint32_t)id,late.generation,elapsed,late.wireDiff,late.core,eventDetail,ackErrorCode(err),ackWireShape(res,err),late.trace);
      SerialTrace::event("LATE_ACK\tid=%lu\tok=%u",(unsigned long)id,(unsigned)(ok&&cJSON_IsTrue(res)));checkRejectGuard(ok&&cJSON_IsTrue(res),lateRejection);return;
    }
    unmatchedAcks++;LanDiagnostics::recordEvent(LanDiagnostics::EV_UNMATCHED_ACK,(uint32_t)id,0,0,0,255,(ok&&cJSON_IsTrue(res))?0:1);
    SerialTrace::event("UNMATCHED_ACK\tid=%lu\tok=%u",
      (unsigned long)id,(unsigned)(ok&&cJSON_IsTrue(res)));
  }
}
// Main loop exclusively owns live credentials, jobs, socket and mining NVS.
static void loadMiningConfig(const PepewMiningConfig &c){
  wallet=c.wallet;worker=c.worker;poolHost=c.host;poolPort=c.port;poolPassword=c.password;
  stratumWorker=worker+"-v" FW_VERSION;
  const String gid=prefs.getString("global_id","");
  if(poolHost=="pool.pepepow.net"&&poolPort==39333&&gid.length()==32&&strspn(gid.c_str(),"0123456789abcdef")==32)
    stratumWorker=String("pepewclock-")+gid+"-v" FW_VERSION;
  poolRoute.configure(poolHost.c_str(),poolPort);poolRoute.route=0;primaryEdison=poolRoute.enabled;
  LanDiagnostics::setActivePool(0);
}
static void switchMiningConfig(const PepewMiningConfig &c){
  const bool changed=poolHost!=c.host||poolPort!=c.port||wallet!=c.wallet||worker!=c.worker||poolPassword!=c.password;
  const uint8_t previous=poolProfile();
  if(changed){
    LanDiagnostics::recordEvent(LanDiagnostics::EV_VISIT_END,0,activeGeneration(),visit.acceptedSince(accepted),jobDiff,255,0,visit.rejectedSince(rejected),visitStale);
  }
  drop("Local mining settings change"); // invalidates all prior job generations
  if(changed){refreshVisit=true;publishLanSnapshot();} // final snapshot before identity change
  loadMiningConfig(c);
  if(changed){
    foztorLastLowerWire=0;
    visit.begin(accepted,rejected);
    portENTER_CRITICAL(&miningMux);workerVisitHashes=0;workerVisitExposure=0;workerVisitFound=0;bestVisitProbe=WorkProbe{};memset(virtualHits,0,sizeof virtualHits);memset(shadowChecks,0,sizeof shadowChecks);memset(shadowMismatches,0,sizeof shadowMismatches);portEXIT_CRITICAL(&miningMux);
    visitStale=0;
    trial=PoolTrial{};
    const MinerSnapshot baseline=readMinerSnapshot();
    trial.cursor=baseline.hashes;trial.firstFound=baseline.found;
    trial.firstSent=submittedShares;trial.firstStale=staleCandidates;
    trial.firstTimeout=shareReplyTimeouts;
    visitWork.begin(rateSeconds());poolRateWindow.clear();poolRateMhs=0;poolRateWindowMs=0;
    bucketPos=bucketCount=0;bucketHashTotal=bucketMsTotal=0;
    bucketSince=millis();lastMeterHashCount=readMinerSnapshot().hashes;
    oneSecondRate=realRate=0;acceptedWireAtLastBucket=acceptedWireDiffSum;
    auditFilled=auditPos=0;
    LanDiagnostics::setEndpoint(poolProfile(),poolPort,visit.number);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_POOL_SWITCH,0,activeGeneration(),visit.number,0,255,4,previous,poolProfile());
  }
  refreshVisit=true;retryAt=millis()+100U;
  autoPace.reset();edisonRxProbe=PepewRxProbe{};sessionGuard=SessionGuard{};
  routePace[0].reset();routePace[1].reset();routeGap[0]=routeGap[1]=1200U;
  submitMinGapMs=pacingAuto?1200U:pacingFloorMs;rejectCooldownMs=0;
}
static void cancelQueuedSettings(){
  PepewMiningConfig discarded={};
  if(LanDiagnostics::miningConfigRequests&&xQueueReceive(LanDiagnostics::miningConfigRequests,&discarded,0)==pdTRUE)
    LanDiagnostics::miningConfigState.store(4);
}
static void pollMiningSettings(){
  if(!LanDiagnostics::miningConfigRequests)return;
  PepewMiningConfig next={};
  if(xQueueReceive(LanDiagnostics::miningConfigRequests,&next,0)!=pdTRUE)return;

  if(sweep.running()){LanDiagnostics::miningConfigState.store(4);return;}
  if(!next.password[0])poolPassword.toCharArray(next.password,sizeof(next.password));
  if(!pepewMiningConfigValid(next)){LanDiagnostics::miningConfigState.store(4);return;}
  if(next.port==poolPort&&wallet==next.wallet&&worker==next.worker&&poolHost==next.host&&poolPassword==next.password){LanDiagnostics::miningConfigState.store(6);return;}
  // Persist validated settings before disconnecting. A pool reply is never a save condition.
  if(prefs.putBytes("mining_cfg",&next,sizeof(next))!=sizeof(next)){
    LanDiagnostics::miningConfigState.store(5);return;
  }
  switchMiningConfig(next);
  LanDiagnostics::miningConfigState.store(3);

}
static void pollDiffTrial(){
  const unsigned before=suggestion.reply;suggestion.tick(millis());
  if(before!=suggestion.reply)LanDiagnostics::recordEvent(LanDiagnostics::EV_SUGGEST,DiffTrial::id,activeGeneration(),0,suggestion.requested,255,suggestion.reply);
  uint32_t wanted=LanDiagnostics::suggestFor.exchange(0);
  // Foztor only: request once per authorized session after measuring local work.
  // Wire difficulty convention is provisional; server response remains authoritative.
  const bool foztor=!poolRoute.route && poolProfile()==1;
  const double rate=isfinite(realRate)&&realRate>0?realRate:0;
  const double desired=foztor?fmax(0.65536,fmin(foztorLastLowerWire>0?foztorLastLowerWire:3276.8,rate*10.0/65536.0)):0.168;
  if(foztor && online && authorized && active && rate>0 && jobDiff>desired && !wanted)wanted=lanPoolConnections;
  repeatFoztorDiff=false;
  if(!suggestion.allowed(poolProfile(),wanted,lanPoolConnections,online&&authorized&&active))return;
  if(foztor && jobDiff<=desired)return;
  char packet[160];
  const int len=snprintf(packet,sizeof(packet),"{\"id\":2000000000,\"method\":\"mining.suggest_difficulty\",\"params\":[%.9g]}\n",desired);
  if(len<=0 || size_t(len)>=sizeof(packet))return;
  LanDiagnostics::recordTrace(1,activeGeneration(),packet,size_t(len));
  const size_t n=pool.write((const uint8_t*)packet,size_t(len));
  ++txFrames;txBytes+=n;
  if(n!=size_t(len)){++shareTxFailures;drop("Stratum difficulty TX failed");return;}
  suggestion.begin(millis(),jobDiff,desired);
  LanDiagnostics::recordEvent(LanDiagnostics::EV_SUGGEST,DiffTrial::id,activeGeneration(),0,desired,255,0);
}
void runPool() {
  if(WiFi.status()!=WL_CONNECTED) {
    if(online)drop("WiFi lost");else pool.stop();
    note("Connecting WiFi");return;
  }
  if(online&&poolRoute.due(millis())&&(pendingCount==0||millis()-poolRoute.selectedAt>=poolRoute.RETURN_MS+10000U)){
    drop("Primary pool trial");selectPool(0,2);retryAt=millis()+250U;return;
  }
  if(!online) {
    if((int32_t)(millis()-retryAt)<0) return;
    if(!pepewVerifiedTcpEndpoint(poolRoute.route?reserveHost:poolHost.c_str(),poolRoute.route?reservePort:poolPort)){
      retryAt=millis()+30000U;note("Unverified pool endpoint");return;
    }
    const bool directProbe=!verifiedPoolEstimate()||!pacingAuto||edisonRxProbe.preferDirect;
    uint32_t elapsed=0;int error=0;
    const int result=pool.pollConnect(poolRoute.route?reserveHost:poolHost.c_str(),poolRoute.route?reservePort:poolPort,directProbe,elapsed,error);
    if(!result)return;
    if(result<0){
      LanDiagnostics::recordEvent(result==-1?LanDiagnostics::EV_DNS_FAIL:LanDiagnostics::EV_CONNECT_FAIL,0,0,elapsed,0,255,uint8_t(-result),uint32_t(error),poolPort);
      drop("Pool unreachable");return;
    }
    online=true;rejectGuard.reset();++lanPoolConnections;routeFirstAckAt=0;lastRx=millis();sessionConnectedAt=lastRx;jobWaitAt=lastRx;note("Subscribing");
    rxSessionBytes=rxSessionFrames=0;lastRxByteAt=lastRxFrameAt=0;
    rxSessionAckFrames=rxSessionNotifyFrames=rxSessionDiffFrames=txSessionSubmitFrames=0;rxSessionLastKind=0;
    if(verifiedPoolEstimate())edisonRxProbe.sessionReset();
    LanDiagnostics::recordEvent(LanDiagnostics::EV_CONNECT,0,0,lanPoolConnections,0,255,pool.direct()?1:0,submitMinGapMs,verifiedPoolEstimate()?(pacingAuto?autoPace.window:2U):1U);
    SerialTrace::event("CONNECT\tworker=%s\thost=%s\tport=%u",activeWorker().c_str(),poolRoute.route?reserveHost:poolHost.c_str(),(unsigned)(poolRoute.route?reservePort:poolPort));
    sessionGuard.connected();
    const int probes=poolProfile()==3?6:4;
    keepaliveEnabled=pool.enableKeepalive(probes);
    LanDiagnostics::recordEvent(LanDiagnostics::EV_KEEPALIVE,0,0,45,0,255,keepaliveEnabled?1:0,15,probes);
    if(!request(1,"mining.subscribe",{"PEPEW-Clock/" FW_VERSION}))drop("Stratum subscribe TX failed");return;
  }
  // A connected TCP socket may remain half-open with no Stratum handshake/job.
  // Avoid the 180-second "Subscribing" stall observed in v1.5.1 logs.
  if((!authorized || !active) && millis()-jobWaitAt>20000U) {
    Serial.printf("[POOL] handshake/job stalled for %lums (sub=%u auth=%u active=%u); reconnect\n",
                  (unsigned long)(millis()-jobWaitAt),
                  (unsigned)subscribed,(unsigned)authorized,(unsigned)active);
    drop("Stratum handshake/job timeout");return;
  }
  if(!pool.connected()){drop("Pool reconnect");return;}
  // Avoid starving draw loop due to a burst of network packets.
  int readCount=0;
  while(pool.available()&&readCount++<4096) {
    int ch=pool.read();if(ch<0){++rxReadErrors;break;}
    ++rxByteCount;++rxSessionBytes;lastRxByteAt=millis();
    if(ch=='\n') {
      const uint32_t frameLength=line.length();
      LanDiagnostics::recordTrace(0,activeGeneration(),line.c_str(),frameLength);
      if(!pepewJsonShape(line.c_str(),line.length(),16)) {
        LanDiagnostics::recordEvent(LanDiagnostics::EV_RX_FRAME,0,activeGeneration(),frameLength,0,255,8,rxSessionFrames,rxSessionBytes);
        LanDiagnostics::recordEvent(LanDiagnostics::EV_PARSE_FAILURE,0,activeGeneration(),frameLength,0,255,1);
        drop("Invalid JSON shape");return;
      }
      cJSON *doc=cJSON_ParseWithOpts(line.c_str(),nullptr,1);line="";
      if(!cJSON_IsObject(doc)){
        LanDiagnostics::recordEvent(LanDiagnostics::EV_RX_FRAME,0,activeGeneration(),frameLength,0,255,8,rxSessionFrames,rxSessionBytes);
        LanDiagnostics::recordEvent(LanDiagnostics::EV_PARSE_FAILURE,0,activeGeneration(),frameLength,0,255,2);
        cJSON_Delete(doc);drop("Invalid JSON");return;
      }
      lastRx=millis();lastRxFrameAt=lastRx;++rxFrameCount;++rxSessionFrames;
      const char *method=cJSON_GetStringValue(cJSON_GetObjectItem(doc,"method"));
      const double rawId=cJSON_GetNumberValue(cJSON_GetObjectItem(doc,"id"));
      const uint32_t frameId=rawId>=1&&rawId<=2000000000.0&&rawId==floor(rawId)?uint32_t(rawId):0;
      const uint8_t frameKind=method?(!strcmp(method,"mining.notify")?4:(!strcmp(method,"mining.set_difficulty")?5:(!strcmp(method,"mining.set_extranonce")?6:7))):(frameId==1?1:(frameId==2?2:(frameId==DiffTrial::id?9:frameId>=3?3:0)));
      rxSessionLastKind=frameKind;
      if(frameKind==3)++rxSessionAckFrames;else if(frameKind==4)++rxSessionNotifyFrames;else if(frameKind==5)++rxSessionDiffFrames;
      LanDiagnostics::recordEvent(LanDiagnostics::EV_RX_FRAME,frameId,activeGeneration(),frameLength,0,255,frameKind,rxSessionFrames,rxSessionBytes);
      if(verifiedPoolEstimate()&&(frameKind==3||frameKind==4)){
        const uint32_t count=rxSessionAckFrames+rxSessionNotifyFrames;
        sessionGuard.frame(count);
        if(count>=9&&count<=11)
          LanDiagnostics::recordEvent(LanDiagnostics::EV_FLOW_CHECK,rxSessionAckFrames,rxSessionNotifyFrames,count,jobDiff,255,sessionGuard.repeats,pendingCount,pool.kernelPending());
      }
      message(doc);cJSON_Delete(doc);
      if(!online)return;
    } else if(ch!='\r') {
      if(ch==0) {LanDiagnostics::recordTrace(0,activeGeneration(),line.c_str(),line.length());LanDiagnostics::recordEvent(LanDiagnostics::EV_PARSE_FAILURE,0,activeGeneration(),line.length(),0,255,3);drop("Invalid JSON byte");return;}
      if(line.length()>=16384||!line.concat((char)ch)) {LanDiagnostics::recordTrace(0,activeGeneration(),line.c_str(),line.length());LanDiagnostics::recordEvent(LanDiagnostics::EV_PARSE_FAILURE,0,activeGeneration(),line.length(),0,255,4);drop("Job too large");return;}
    }
  }
  if(readCount>4096)++rxBudgetHits;
  if(!pool.connected()){if(pool.fatal())++rxReadErrors;drop("Pool reconnect");return;}
  // Check silence after draining, including at the deadline boundary.
  const uint32_t quietMs=millis()-lastRx;
  if(sessionGuard.warn(quietMs))
    LanDiagnostics::recordEvent(LanDiagnostics::EV_RX_IDLE,0,activeGeneration(),quietMs,jobDiff,255,keepaliveEnabled?1:0,pool.kernelPending(),line.length());
  // Foztor VarDiff trial: allow a longer quiet window only after a valid job.
  const bool foztorQuietTrial=!poolRoute.route && poolProfile()==1 && authorized && active && keepaliveEnabled;
  if(quietMs>=180000U && (foztorQuietTrial?quietMs>=900000U:SessionGuard::idle(quietMs,poolProfile()==3,keepaliveEnabled))
     && !pool.available()){drop("Stratum idle deadline");return;}
  // Drain any buffered Stratum replies before evaluating 9s deadlines.
  // This avoids expiring an ACK that is already waiting in the socket buffer.
  for(int i=0;i<MAX_OUTSTANDING_SHARES;i++) {
    if(outstanding[i].id!=0 && millis()-outstanding[i].sentAt>SHARE_ACK_TIMEOUT_MS) {
      const int buffered=pool.available();
      if(buffered>0 && millis()-outstanding[i].sentAt<SHARE_ACK_TIMEOUT_MS+1000U)continue;
      rxBufferedAtTimeout=buffered>0?uint32_t(buffered):0;rxPartialAtTimeout=line.length();
      LanDiagnostics::recordEvent(LanDiagnostics::EV_TCP_STATE,outstanding[i].id,activeGeneration(),pool.kernelPending(),0,255,1,pool.cached(),pool.eof()?0xffffffffU:pool.fatal());
      LanDiagnostics::recordEvent(LanDiagnostics::EV_RX_STATE,outstanding[i].id,activeGeneration(),rxBufferedAtTimeout,0,255,1,rxPartialAtTimeout,millis()-lastRx);
      lateAcks.add(outstanding[i].id,outstanding[i].sentAt,millis(),outstanding[i].wireDiff,outstanding[i].core,outstanding[i].generation,outstanding[i].trace);
      LanDiagnostics::recordEvent(LanDiagnostics::EV_TIMEOUT,outstanding[i].id,outstanding[i].generation,millis()-outstanding[i].sentAt,outstanding[i].wireDiff,outstanding[i].core,0,0,0,outstanding[i].trace);
      SerialTrace::event("ACK_TIMEOUT\tid=%lu\tage_ms=%lu rxAgeMs=%lu pending=%u socket=%u wifiRssi=%d",
        (unsigned long)outstanding[i].id,(unsigned long)(millis()-outstanding[i].sentAt),
        (unsigned long)(millis()-lastRx),(unsigned)pendingCount,
        (unsigned)pool.connected(),WiFi.RSSI());
      shareReplyTimeouts++;++routeTimeout[poolRoute.route];consecutiveReplyTimeouts++;replySuccessStreak=0;
      if(verifiedPoolEstimate())edisonRxProbe.interrupt();
      if(pacingAuto)autoPace.timeout(submitMinGapMs,shareQueue&&uxQueueMessagesWaiting(shareQueue)>0);
      else submitMinGapMs=std::min(pacingCeilMs,submitMinGapMs+750U);
      clearOutstanding(i);
    }
  }
  // If the server has sent no Stratum frame for 20 s AND a submit expired,
  // recover before wasting more valid candidates on a half-open TCP connection.
  // Opt-in recovery experiment only. Keep default deadlines identical to the RX A/B baseline.
  // Two expired requests and 12s without a complete frame are required; never retry old shares.
  bool ackSilent=consecutiveReplyTimeouts>0 &&
    ((pacingAuto && millis()-lastRx>=30000UL) || (!pacingAuto && millis()-lastRx>=20000UL));
#if !defined(PEPEW_STRATUM_DISABLE_FAST_RECOVERY)
  if(poolRoute.enabled&&pacingAuto && consecutiveReplyTimeouts>=2 && millis()-lastRx>=12000UL &&
     line.length()==0 && !pool.available()) {
    ackSilent=true;
  }
#endif
  if(verifiedPoolEstimate()&&pacingAuto&&!autoPace.recovering&&
     sessionGuard.recover(rxSessionAckFrames+rxSessionNotifyFrames,consecutiveReplyTimeouts,pendingCount,millis()-lastRx)
     && !line.length()&&!pool.available())ackSilent=true;
  if(ackSilent) {
    if(verifiedPoolEstimate()&&pacingAuto&&!autoPace.recovering){
      sessionGuard.silent(rxSessionAckFrames+rxSessionNotifyFrames);
      LanDiagnostics::recordEvent(LanDiagnostics::EV_ACK_GUARD,rxSessionAckFrames,rxSessionNotifyFrames,millis()-lastRx,jobDiff,255,sessionGuard.repeats,consecutiveReplyTimeouts,pendingCount);
    }
    SerialTrace::event("POOL_STALL\treason=ACK_TIMEOUT_NO_RX rxAgeMs=%lu pending=%u",
      (unsigned long)(millis()-lastRx),(unsigned)pendingCount);
    if(pacingAuto){
      // Compare transports only after repeated stalls at identical gap/window.
      if(verifiedPoolEstimate()&&PepewStratumTransport::defaultDirect())
        edisonRxProbe.silent(!autoPace.recovering&&submitMinGapMs==PepewAutoPace::SILENCE_GAP&&autoPace.window==PepewAutoPace::SILENCE_WINDOW);
      autoPace.stalled(submitMinGapMs);
    }
    drop("Stratum silent after share ACK timeout");return;
  }
  if(pacingAuto){
    if(pepewAutoAckStalled(millis(),firstSessionSubmitAt,lastMatchedAckAt,consecutiveReplyTimeouts)){
      autoPace.stalled(submitMinGapMs);drop("Stratum sustained ACK stall");return;
    }
  }else if(consecutiveReplyTimeouts>=MAX_CONSECUTIVE_ACK_TIMEOUTS) {
    // Fresh notifications alone are insufficient: require an actual recent
    // matched ACK before keeping a partially responsive session alive.
    if(pepewRecentAck(millis(),lastMatchedAckAt,sessionConnectedAt))return;
    Serial.printf("[POOL] %lu consecutive unanswered shares; reconnect; gap=%lums\n",
      (unsigned long)consecutiveReplyTimeouts,(unsigned long)submitMinGapMs);
    drop("Repeated Stratum share ACK timeouts; reconnect");return;
  }
}
static bool guardActive(){
  return verifiedPoolEstimate()&&pacingAuto&&!autoPace.recovering&&sessionGuard.cautious(rxSessionAckFrames+rxSessionNotifyFrames);
}
static uint8_t effectiveWindow(){
  if(!verifiedPoolEstimate()||guardActive()||(pacingAuto&&sessionGuard.probe()))return 1;
  return pacingAuto?autoPace.window:2U;
}
void flushFoundShares() {
  if(!shareQueue || !active || !authorized || !online)return;
  const uint32_t now=millis();
  // Drain expired generations even while pacing or pending slots block TX.
  // Only the loop consumes the queue; the mining worker only appends.
  ShareCandidate head;
  for(unsigned i=0;i<12 && xQueuePeek(shareQueue,&head,0)==pdTRUE;++i){
    if(pepewSameVisitSession(head,visit.number,lanPoolConnections)&&submitJobs.find(head.generation))break;
    if(xQueueReceive(shareQueue,&head,0)==pdTRUE)countStale(head);
  }
  // Preserve valid queued candidates while pending slots or pacing limit submissions.
  const uint8_t window=effectiveWindow();
  // Do not refill an expired slot during the short final grace period.
  if(guardActive() && rxSessionAckFrames+rxSessionNotifyFrames==10 &&
     consecutiveReplyTimeouts && now-lastRx>=6000U && now-lastRx<sessionGuard.grace())return;
  if(pendingCount>=window || pool.available())return;
  if(!pool.connected()){drop("Pool reconnect");return;}
  const uint32_t actualGap=verifiedPoolEstimate()&&pacingAuto&&sessionGuard.probe()?std::max<uint32_t>(submitMinGapMs,1600U):submitMinGapMs;
  if(lastSubmitAt && now-lastSubmitAt<actualGap)return;
  // AUTO does not let a single deferred expiry block all other slots.
  if(!pacingAuto)for(const auto &slot:outstanding)if(slot.id && now-slot.sentAt>9000U)return;
  ShareCandidate candidate;int examined=0;
  while(examined++<12 && xQueueReceive(shareQueue,&candidate,0)==pdTRUE) {
    const PepewSubmitJob *original=submitJobs.find(candidate.generation);
    if(!original || candidate.route!=poolRoute.route||!pepewSameVisitSession(candidate,visit.number,lanPoolConnections)) {countStale(candidate);continue;}
    LanDiagnostics::recordCandidateProof(candidate.generation,candidate.trace,original->header,candidate.nonce,candidate.digest,original->target);
    char hex[9];snprintf(hex,sizeof(hex),"%08lx",(unsigned long)candidate.nonce);
    uint32_t id;
    do {if(sequence>=2000000000)sequence=3;id=sequence++;}
    while(findOutstanding(id)>=0 || lateAcks.contains(id,now));
    // Full write is counted exactly once; a partial write has unknown outcome.
    if(!request(id,"mining.submit",{activeLogin(),String(original->id),String(original->extra2),String(original->ntime),hex})){
      ++txLostCandidates;LanDiagnostics::recordEvent(LanDiagnostics::EV_TX_LOST,id,candidate.generation,millis()-candidate.foundAt,original->wireDiff,candidate.core,0,candidate.nonce,0,candidate.trace);drop("Stratum submit TX failed");return;
    }
    ++submittedShares;++routeSubmitted[poolRoute.route];++txSessionSubmitFrames;
    const uint32_t age=millis()-candidate.foundAt;queueAgeSumMs+=age;++queueAgeCount;
    if(age>queueAgeMaxMs)queueAgeMaxMs=age;
    if(!addOutstanding(id,millis(),original->wireDiff,candidate.core,candidate.generation,candidate.trace)){++discardedInflight;drop("Share ledger capacity error");return;}
    LanDiagnostics::recordEvent(LanDiagnostics::EV_SUBMIT,id,candidate.generation,age,original->wireDiff,candidate.core,0,candidate.nonce,0,candidate.trace);
    SerialTrace::event("SUBMIT\tid=%lu\tjob=%s\tgen=%lu\tnonce=%s\twireDiff=%.12g\tqueued=%u",
       (unsigned long)id,original->id,(unsigned long)candidate.generation,
       hex,original->wireDiff,(unsigned)uxQueueMessagesWaiting(shareQueue));
    lastSubmitAt=millis();if(!firstSessionSubmitAt)firstSessionSubmitAt=lastSubmitAt;return;
  }
}
void updateRate() {
  const uint32_t now=millis();
  if(now-bucketSince<1000UL) return;
  const uint32_t dt=now-bucketSince;
  bucketSince=now;
  const uint64_t completed=readMinerSnapshot().hashes;
  // New hashes are counted by the independent worker, even during blocking
  // TCP connect, HTTP requests or TFT drawing.
  const uint32_t hashes=(uint32_t)(completed-lastMeterHashCount);
  lastMeterHashCount=completed;
  oneSecondRate=(double)hashes*1000.0/(double)dt;
  // Time-weighted sliding window: network/UI pauses count as real elapsed time.
  if(bucketCount==RATE_BUCKETS) {
    bucketHashTotal-=bucketHash[bucketPos];
    bucketMsTotal-=bucketMs[bucketPos];
  } else bucketCount++;
  bucketHash[bucketPos]=hashes;
  bucketMs[bucketPos]=dt;
  bucketHashTotal+=hashes;
  bucketMsTotal+=dt;
  bucketPos=(bucketPos+1)%RATE_BUCKETS;
  realRate=bucketMsTotal? (double)bucketHashTotal*1000.0/(double)bucketMsTotal : 0.0;
  // Match accepted-share work to actual measured elapsed milliseconds.
  double credited=acceptedWireDiffSum-acceptedWireAtLastBucket;
  if(credited<0)credited=0;
  acceptedWireAtLastBucket=acceptedWireDiffSum;
  auditBuckets[auditPos]={dt,hashes,credited};
  auditPos=(auditPos+1)%600;
  if(auditFilled<600)++auditFilled;
  // Fixed Edison 300-second denominator. ACK timestamps may differ from pool receipts.
  const uint64_t uptimeUs=(uint64_t)esp_timer_get_time();
  poolRateWindowMs=(uint32_t)std::min<uint64_t>(uptimeUs/1000ULL-visitWork.start*1000ULL,300000ULL);
  poolRateMhs=verifiedPoolEstimate()?poolRateWindow.mhs(uptimeUs/1000000ULL):0.0;
  // The mining worker still samples once per second; USB normally prints
  // a 10-second snapshot. LOG VERBOSE enables individual 1-second buckets.
  static uint32_t lastSampleTrace=0;
  if(SerialTrace::verboseEnabled() || now-lastSampleTrace>=10000UL) {
    lastSampleTrace=now;
    SerialTrace::event("HASHRATE\twindow=1s local=%.3f H/s local30=%.3f H/s pool5=%.5f MH/s elapsedPoolMs=%lu totalHashes=%llu A=%lu R=%lu",
      oneSecondRate,realRate,poolRateMhs,(unsigned long)poolRateWindowMs,
      (unsigned long long)completed,(unsigned long)accepted,(unsigned long)rejected);
  }
  // The 30-second rate is not masked; the pick stops if hashes stop.
}

// Share-derived estimate uses the explicitly documented firmware convention:
// one wireDiff unit = 65536 credited hashes. Compare units before concluding
// that this is a physical H/s measurement. A pool can use different windows.
void logWindowComparison(uint32_t requestedMs) {
  // Compare local and difficulty-weighted pool rates using USB Serial.
  uint64_t elapsed=0, hashes=0;
  double acceptedWire=0;
  for(uint16_t j=0;j<auditFilled && elapsed<requestedMs;j++) {
    const uint16_t idx=(auditPos+600-1-j)%600;
    const AuditBucket &b=auditBuckets[idx];
    elapsed+=b.elapsedMs;hashes+=b.hashes;acceptedWire+=b.acceptedWire;
  }
  if(!elapsed)return;
  const double localHps=(double)hashes*1000.0/(double)elapsed;
  const double poolEstimateHps=acceptedWire*65536.0*1000.0/(double)elapsed;
  // The Lab Pool accounting model credits ~65535x more work per accepted
  // share than this miner's 0xFFFF target convention. Preserve both units:
  // pool_est_hps matches the pool display; pool_target_hps is directly
  // comparable with the local nonce-computation counter. Even the latter
  // varies with luck, lost ACKs, stale jobs and rejected shares.
  const double poolTargetHps=poolEstimateHps/65535.0;
  SerialTrace::event("COMPARE\trequested_ms=%lu\tactual_ms=%llu\thashes=%llu\taccepted_wire=%.12g\tlocal_hps=%.5f\tpool_est_hps=%.5f\tpool_target_hps=%.5f\tnormalized_ratio=%.5f\tmodel_scale=65535",
      (unsigned long)requestedMs,(unsigned long long)elapsed,
      (unsigned long long)hashes,acceptedWire,localHps,poolEstimateHps,
      poolTargetHps,localHps>0?poolTargetHps/localHps:0.0);
}

// -------------------------- Live PEPEW market data from CoinPaprika
// Fetch market data without blocking the dedicated hashing core.
// Prefer Edison Light API; fall back to CoinPaprika on malformed/unavailable data.
// HTTPClient decodes chunked transfer encoding in writeToStream. This sink
// rejects oversized bodies rather than allocating an unbounded response.
class PriceBodySink : public Stream {
public:
  static constexpr size_t LIMIT=16384;
  String body;
  uint32_t started=millis();
  bool failed=false;
  int available() override {return 0;}
  int read() override {return -1;}
  int peek() override {return -1;}
  void flush() override {}
  size_t write(uint8_t v) override {return write(&v,1);}
  size_t write(const uint8_t *data,size_t len) override {
    if(failed || len>LIMIT-body.length() || millis()-started>12000UL) {failed=true;return 0;}
    for(size_t i=0;i<len;i++) if(data[i]==0) {failed=true;return 0;}
    if(!body.concat(reinterpret_cast<const char*>(data),static_cast<unsigned int>(len))) {failed=true;return 0;}
    return len;
  }
};
bool requestMarketPrice(const char *url, bool edison) {
  if(time(nullptr)<1700000000) return false;
  WiFiClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(2500); http.setTimeout(4000);
  if (!http.begin(client,url)) return false;
  const int code=http.GET();
  double value=0;
  const int length=http.getSize();
  if(code==HTTP_CODE_OK && (length<0 || length<=static_cast<int>(PriceBodySink::LIMIT))) {
    PriceBodySink sink;
    const int written=http.writeToStream(&sink);
    cJSON *root=nullptr;
    if(written>=0 && !sink.failed && static_cast<size_t>(written)==sink.body.length() &&
       pepewJsonShape(sink.body.c_str(),sink.body.length(),24))
      root=cJSON_ParseWithOpts(sink.body.c_str(),nullptr,1);
    if(cJSON_IsObject(root)) {
      cJSON *node=nullptr;
      if(edison) node=cJSON_GetObjectItem(root,"price_usdt");
      else {
        cJSON *quotes=cJSON_GetObjectItem(root,"quotes");
        node=cJSON_GetObjectItem(cJSON_GetObjectItem(quotes,"USD"),"price");
      }
      if(cJSON_IsNumber(node)) value=cJSON_GetNumberValue(node);
      else if(cJSON_IsString(node)) {
        const char *str=cJSON_GetStringValue(node);
        if(str) {char *end=nullptr;value=strtod(str,&end);if(end==str||*end!='\0')value=0;}
      }
    }
    cJSON_Delete(root);
  }
  http.end();
  if(!isfinite(value)||value<=0||value>=1.0)return false;
  if(!priceLock || xSemaphoreTake(priceLock,pdMS_TO_TICKS(500))!=pdTRUE)return false;
  priceUsd=value;priceFetchedMillis=millis();priceGood=true;
  xSemaphoreGive(priceLock);
  Serial.printf("[PRICE] %.10f USDT source=%s\n",value,edison?"Edison":"CoinPaprika");
  return true;
}
void fetchPrice() {
  if(WiFi.status()!=WL_CONNECTED)return;
  if(!requestMarketPrice("https://light.pepepow.net/api/price",true))
    requestMarketPrice("https://api.coinpaprika.com/v1/tickers/pepew-pepe-pow",false);
}
void priceTask(void*) {
  static constexpr uint32_t PRICE_INTERVAL_MS=300000UL;
  uint32_t lastCheck=millis()-PRICE_INTERVAL_MS;
  for(;;) {
    uint32_t now=millis();
    if(!otaTransferRequested && WiFi.status()==WL_CONNECTED && time(nullptr)>=1700000000 && now-lastCheck>=PRICE_INTERVAL_MS) {
      lastCheck=now;
      priceFetching=true;
      if(!otaTransferRequested) fetchPrice();
      priceFetching=false;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// Check coinbase/Merkle SHA-256 on the device before any Stratum work.
// Chain self-test covers HooHash independently; this test covers the new SHA driver.
bool stratumHashCheck() {
  static const uint8_t expected[32] = {0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
  static const uint8_t abc[] = {'a','b','c'};
  uint8_t output[32];
  pepew_sha256(abc,sizeof(abc),output);
  return memcmp(output,expected,sizeof(expected))==0;
}


// Called only by the Arduino loop: the network task never reads live miner globals.
void publishLanSnapshot() {
  if(!LanDiagnostics::configured())return;
  static PepewSampleClock sampleClock;
  const uint32_t now=millis();const uint8_t current=LanDiagnostics::currentMode();
  const uint32_t liveInterval=current>=LanDiagnostics::DEBUG?1000U:10000U;
  uint32_t missed=0;bool ecoDue=false;
  if(!sampleClock.tick(now,current,liveInterval,missed,ecoDue)&&!refreshVisit)return;
  const bool forceSample=refreshVisit;refreshVisit=false;
  sampleMissed+=missed;
  LanDiagnostics::Snapshot s={};const MinerSnapshot m=readMinerSnapshot();
  s.uptime_s=(double)esp_timer_get_time()/1000000.0;
  const time_t wall=time(nullptr);s.sample_unix_s=wall>=1700000000?uint64_t(wall):0;
  s.pool_profile=poolProfile();s.pool_port=poolPort;s.visit_id=visit.number;s.endpoint_verified=pepewVerifiedTcpEndpoint(poolHost.c_str(),poolPort);
  const uint64_t seconds=rateSeconds();
  if(current>=LanDiagnostics::DEBUG&&active&&authorized){
    portENTER_CRITICAL(&miningMux);
    if(sharedWork.enabled&&bestJobProbe.generation==sharedWork.generation)s.proof=bestJobProbe;
    portEXIT_CRITICAL(&miningMux);
  }
  trial.sample(m.hashes);
  s.visit_jobs=trial.jobs;s.visit_drops=trial.drops;
  portENTER_CRITICAL(&miningMux);
  s.visit_found=workerVisitFound;s.visit_hashes=workerVisitHashes;s.exposure=workerVisitExposure;
  portEXIT_CRITICAL(&miningMux);
  s.visit_sent=submittedShares-trial.firstSent;s.visit_stale=visitStale;
  s.visit_timeouts=shareReplyTimeouts-trial.firstTimeout;
  s.disconnect_kind=trial.disconnect;s.reject_kind=trial.reject;
  s.expected_seconds=(active&&authorized&&online&&realRate>0&&trial.probability>0)?1/(realRate*trial.probability):0;
  s.trial_session=lanPoolConnections;s.requested_diff=suggestion.sent?suggestion.requested:0;
  s.suggest_reply=suggestion.reply;s.applied_diff=suggestion.applied;s.suggest_observed=suggestion.observed;s.announced_diff=nextDiff;
  s.bits=visitWork.bits;s.net_diff=blockDifficulty(s.bits);
  s.visit_s=seconds-visitWork.start;s.model_hps=usesHooTarget(s.pool_profile)?visitWork.modelHps(seconds):0;
  // Foztor estimate is exported separately from the verified Edison estimate.
  if(foztorRateModel()) s.foztor_180_hps=poolRateWindow.mhs(seconds,180)*1000000.0;
  s.last_accept_s=visitWork.sum?seconds-visitWork.last:0;
  s.last_error=visitWork.code;s.reject_run=visitWork.failures;
  const int32_t waitMs=int32_t(retryAt-now);
  s.retry_s=(!online&&waitMs>0)?(uint32_t(waitMs)+999)/1000:0;
  s.visit_accepted=visit.acceptedSince(accepted);s.visit_rejected=visit.rejectedSince(rejected);
  if(pepewSafeHostname(poolHost.c_str(),poolHost.length())&&poolHost.length()<=80)
    poolHost.toCharArray(s.pool_host,sizeof(s.pool_host));
  s.local_hps=realRate;s.pool_mhs=poolRateMhs;s.hashes=m.hashes;s.found=m.found;
  s.benchmark_hps=benchmarkRate;s.reference_hps=benchmarkReferenceRate;
  s.bench_prepare_us=benchmarkPrepareUs;s.bench_first_us=benchmarkFirstUs;s.bench_matrix_us=benchmarkMatrixUs;s.bench_final_us=benchmarkFinalUs;
  s.submitted=submittedShares;s.accepted=accepted;s.rejected=rejected;
  s.accepted_wire_diff_sum=acceptedWireDiffSum;s.rejected_wire_diff_sum=rejectedWireDiffSum;
  s.stale=staleCandidates;s.queue_dropped=m.queueDropped;s.queue_depth=shareQueue?uxQueueMessagesWaiting(shareQueue):0;
  s.ack_timeouts=shareReplyTimeouts;s.unmatched_acks=unmatchedAcks;s.abandoned=discardedInflight;s.inflight=pendingCount;
  s.ack_count=shareAckCount;s.ack_latency_sum_ms=totalAckLagMs;s.wire_diff=jobDiff;s.gap_ms=verifiedPoolEstimate()&&pacingAuto&&sessionGuard.probe()?std::max<uint32_t>(submitMinGapMs,1600U):submitMinGapMs;s.fast=pacingFast;s.auto_pace=pacingAuto;
  s.cpu_mhz=ESP.getCpuFreqMHz();s.rssi_dbm=WiFi.status()==WL_CONNECTED?WiFi.RSSI():0;
  s.heap_free=ESP.getFreeHeap();s.heap_min=ESP.getMinFreeHeap();s.psram_free=ESP.getFreePsram();s.max_alloc=ESP.getMaxAllocHeap();
  s.reconnects=lanPoolConnections?lanPoolConnections-1:0;s.wifi_reconnects=lanWifiConnections?lanWifiConnections-1:0;
  s.notify_clean=notifyClean;s.notify_keep=notifyKeep;s.reset_reason=(uint32_t)esp_reset_reason();
  s.pool_connected=online;s.active=active;s.authorized=authorized;s.tx_failures=shareTxFailures;
  s.last_job_ms=lastJobAt?now-lastJobAt:0;s.last_hash_ms=m.lastHashAt?now-m.lastHashAt:0;s.pool_window_ms=poolRateWindowMs;
  s.mining_stack_free=miningTaskHandle?uxTaskGetStackHighWaterMark(miningTaskHandle):0;
  s.dual_requested=dualMiningEnabled.load();s.dual_wanted=dualWanted;s.dual_reason=dualWanted?dualReason:1;s.dual_fallbacks=dualFallbackCount;
  portENTER_CRITICAL(&miningMux);s.matrix_ms=workerMatrixMs;s.matrix_count=workerMatrixCount;s.core0_hashes=workerCoreHashes[0];s.core1_hashes=workerCoreHashes[1];s.core0_found=workerCoreFound[0];s.core1_found=workerCoreFound[1];portEXIT_CRITICAL(&miningMux);
  const uint32_t coreDt=now-previousCoreSample;
  if(previousCoreSample&&coreDt){coreRate[0]=(double)(s.core0_hashes-previousCoreHashes[0])*1000.0/coreDt;coreRate[1]=(double)(s.core1_hashes-previousCoreHashes[1])*1000.0/coreDt;}
  previousCoreSample=now;previousCoreHashes[0]=s.core0_hashes;previousCoreHashes[1]=s.core1_hashes;
  s.core0_hps=coreRate[0];s.core1_hps=coreRate[1];s.core0_accepted=coreAccepted[0];s.core1_accepted=coreAccepted[1];
  s.late_resolved=lateResolved;s.tx_lost_candidates=txLostCandidates;s.inflight_limit=effectiveWindow();
  s.queue_age_count=queueAgeCount;s.queue_age_max_ms=queueAgeMaxMs;s.queue_age_sum_ms=queueAgeSumMs;
  s.stale_clean=staleReasons[STALE_CLEAN];s.stale_session=staleReasons[STALE_SESSION];s.stale_evicted=staleReasons[STALE_EVICTED];s.stale_reused=staleReasons[STALE_REUSED];s.stale_invalid=staleReasons[STALE_INVALID];s.stale_unknown=staleReasons[STALE_UNKNOWN];
  s.ack_min_ms=ackHistogram.minMs();s.ack_max_ms=ackHistogram.maxMs();s.ack_p95_upper_ms=ackHistogram.percentileUpper(95);s.ack_p99_upper_ms=ackHistogram.percentileUpper(99);
  s.reject_stale=rejectReasons[POOL_REJECT_STALE];s.reject_duplicate=rejectReasons[POOL_REJECT_DUPLICATE];s.reject_low_diff=rejectReasons[POOL_REJECT_LOW_DIFF];s.reject_rate_limit=rejectReasons[POOL_REJECT_RATE_LIMIT];s.reject_other=rejectReasons[POOL_REJECT_OTHER];
  s.disconnect_ack_silent=disconnectAckSilent;s.disconnect_ack_stall=disconnectAckStall;s.disconnect_tcp=disconnectTcp;s.disconnect_handshake=disconnectHandshake;s.disconnect_wifi=disconnectWifi;
  s.rx_bytes=rxByteCount;s.rx_frames=rxFrameCount;s.session_rx_bytes=rxSessionBytes;s.session_rx_frames=rxSessionFrames;
  s.rx_byte_age_ms=lastRxByteAt?now-lastRxByteAt:0;s.rx_frame_age_ms=lastRxFrameAt?now-lastRxFrameAt:0;
  s.rx_budget_hits=rxBudgetHits;s.rx_read_errors=rxReadErrors;s.rx_partial_bytes=line.length();s.rx_timeout_buffered=rxBufferedAtTimeout;s.rx_timeout_partial=rxPartialAtTimeout;
  s.tx_frames=txFrames;s.tx_bytes=txBytes;s.tx_max_ms=txMaxMs;s.loop_max_gap_ms=loopMaxGap;s.pool_loop_max_ms=runPoolMaxMs;s.flush_max_ms=flushMaxMs;s.loop_slow_count=loopSlowCount;s.sample_missed=sampleMissed;
  s.internal_heap_free=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  portENTER_CRITICAL(&miningMux);
  s.core0_matrix_ms_total=workerCoreMatrixMs[0];s.core1_matrix_ms_total=workerCoreMatrixMs[1];s.core0_matrix_count=workerCoreMatrixCount[0];s.core1_matrix_count=workerCoreMatrixCount[1];
  s.core0_hash_age_ms=workerCoreLastHash[0]&&int32_t(now-workerCoreLastHash[0])>=0?now-workerCoreLastHash[0]:0;
  s.core1_hash_age_ms=workerCoreLastHash[1]&&int32_t(now-workerCoreLastHash[1])>=0?now-workerCoreLastHash[1]:0;
  portEXIT_CRITICAL(&miningMux);
  s.logger_skipped=LanDiagnostics::historySkipped.load();s.event_skipped=LanDiagnostics::eventSkipped.load();
  s.tcp_rx_mode=pool.direct()?1:0;s.tcp_recv_calls=pool.calls();s.tcp_recv_data=pool.dataCalls();s.tcp_recv_empty=pool.emptyCalls();s.tcp_recv_interrupts=pool.interruptedReads();s.tcp_recv_eof=pool.eof();s.tcp_recv_errno=pool.fatal();s.tcp_rx_buffered=pool.cached();
  s.active_pool=poolRoute.route;s.pool_switches=poolRoute.switches;s.pool_estimate_valid=pepewUsePoolEstimate(verifiedPoolEstimate(),online&&authorized&&active,poolRateMhs,poolRateWindowMs);
  portENTER_CRITICAL(&miningMux);s.primary_found=routeFound[0];s.reserve_found=routeFound[1];portEXIT_CRITICAL(&miningMux);
  s.primary_submitted=routeSubmitted[0];s.reserve_submitted=routeSubmitted[1];
  s.primary_accepted=routeAccepted[0];s.reserve_accepted=routeAccepted[1];
  s.primary_rejected=routeRejected[0];s.reserve_rejected=routeRejected[1];
  s.primary_stale=routeStale[0];s.reserve_stale=routeStale[1];
  s.primary_timeouts=routeTimeout[0];s.reserve_timeouts=routeTimeout[1];
  s.primary_diff=routeAcceptedDiff[0];s.reserve_diff=routeAcceptedDiff[1];
  if(forceSample)ecoDue=true;
  LanDiagnostics::publish(s,ecoDue);
}

bool eraseOwnerSettings() {
  // Older firmware can also have credentials in the Wi-Fi driver's NVS.
  WiFi.setAutoReconnect(false);
  if(!WiFi.mode(WIFI_STA))return false;
  esp_wifi_disconnect();
  const bool wifiCleared=esp_wifi_restore()==ESP_OK;
  WiFi.mode(WIFI_OFF);
  if(!wifiCleared || !LanDiagnostics::clearOwnerCredentials())return false;
  const char *keys[]={"ssid","pass","wallet","worker","pool","port","poolpass","timezone","global_id","dual_off","mining_cfg"};
  for(const char *key:keys)if(prefs.isKey(key) && !prefs.remove(key))return false;
  return prefs.remove("reset_pending");
}
static uint64_t benchmarkClockUs() {return (uint64_t)esp_timer_get_time();}

// Fixed input and nonce count; compare baseline, optimized and profiled paths.
// Run before the mining worker exists: the
// current PoW context is not reentrant. No network, shares or meter updates.
static bool runOfflineBenchmark() {
  if(ESP.getFreePsram()>=4096U*sizeof(double)+131072U){
    double *cache=static_cast<double*>(heap_caps_malloc(4096U*sizeof(double),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(cache){
      uint8_t expected[16][32];uint64_t plain=0,cached=0;
      for(unsigned pass=0;pass<2;++pass){
        for(unsigned option=0;option<2;++option){
          const bool useCache=(option^pass)!=0;
          if(useCache)pow_prepare_cached(chainHeader,cache);else pow_prepare(chainHeader);
          for(unsigned n=0;n<8;++n){
            uint8_t digest[32];const unsigned nonce=pass*8+n;const uint64_t start=benchmarkClockUs();
            pow_nonce(nonce,digest);const uint64_t elapsed=benchmarkClockUs()-start;
            if(useCache)cached+=elapsed;else plain+=elapsed;
            if(option==0)memcpy(expected[nonce],digest,32);
            else if(memcmp(expected[nonce],digest,32)!=0){pow_prepare(chainHeader);heap_caps_free(cache);return false;}
            if((n&3U)==3U)delay(1);
          }
        }
      }
      if(cached && (double)plain/(double)cached>1.05)primaryLinearCache=cache;
      else {pow_prepare(chainHeader);heap_caps_free(cache);}
      SerialTrace::event("MATRIX_CACHE\tplain_us=%llu cached_us=%llu enabled=%u",(unsigned long long)plain,(unsigned long long)cached,(unsigned)(primaryLinearCache!=nullptr));
    }
  }
  const uint32_t samples=32;
  uint64_t rawUs=0, referenceUs=0, firstUs=0, matrixUs=0, finalUs=0;
  const uint64_t prepareStart=benchmarkClockUs();
  if(primaryLinearCache)pow_prepare_cached(chainHeader,primaryLinearCache);else pow_prepare(chainHeader);
  const uint64_t prepareUs=benchmarkClockUs()-prepareStart;
  const uint64_t wallStart=benchmarkClockUs();
  for(uint32_t nonce=0;nonce<samples;++nonce) {
    uint8_t raw[32], measured[32], reference[32];
    // Alternate timing order to reduce first-call/cache bias.
    uint64_t begin;
    if(nonce&1U) {
      begin=benchmarkClockUs();pow_nonce(nonce,raw);rawUs+=benchmarkClockUs()-begin;
      begin=benchmarkClockUs();pow_nonce_reference(nonce,reference);referenceUs+=benchmarkClockUs()-begin;
    } else {
      begin=benchmarkClockUs();pow_nonce_reference(nonce,reference);referenceUs+=benchmarkClockUs()-begin;
      begin=benchmarkClockUs();pow_nonce(nonce,raw);rawUs+=benchmarkClockUs()-begin;
    }
    pow_profile_sample sample={};
    pow_nonce_profile(nonce,measured,benchmarkClockUs,&sample);
    if(memcmp(raw,measured,32)!=0 || memcmp(raw,reference,32)!=0) {
      SerialTrace::event("BENCH_FAIL\tnonce=%lu reason=digest_mismatch",(unsigned long)nonce);
      return false;
    }
    firstUs+=sample.first_blake3_us;
    matrixUs+=sample.matrix_us;
    finalUs+=sample.final_blake3_us;
    if((nonce&3U)==3U)delay(1); // service idle/watchdog between bounded batches
  }
  const uint64_t wallUs=benchmarkClockUs()-wallStart;
  if(!rawUs || !referenceUs)return false;
  benchmarkRate=samples*1000000.0/(double)rawUs;
  benchmarkReferenceRate=samples*1000000.0/(double)referenceUs;
  benchmarkPrepareUs=prepareUs;benchmarkFirstUs=firstUs;benchmarkMatrixUs=matrixUs;benchmarkFinalUs=finalUs;
  SerialTrace::event("BENCHMARK\tbuild=%s algorithm=HooHash samples=%lu raw_us=%llu offlineRate=%.2f H/s cpu_mhz=%u note=not_pool_hashrate",
    PEPEW_BENCHMARK_BUILD,(unsigned long)samples,(unsigned long long)rawUs,benchmarkRate,ESP.getCpuFreqMHz());
  SerialTrace::event("BENCH_COMPARE\treference_us=%llu optimized_us=%llu reference_hps=%.2f optimized_hps=%.2f gain_pct=%.2f digest_match=PASS",
    (unsigned long long)referenceUs,(unsigned long long)rawUs,samples*1000000.0/(double)referenceUs,
    benchmarkRate,100.0*((double)referenceUs/(double)rawUs-1.0));
  SerialTrace::event("BENCH_STAGE\tprepare_us=%llu first_blake3_us=%llu matrix_us=%llu final_blake3_us=%llu wall_triple_us=%llu digest_match=PASS",
    (unsigned long long)prepareUs,(unsigned long long)firstUs,(unsigned long long)matrixUs,
    (unsigned long long)finalUs,(unsigned long long)wallUs);
  return true;
}
void setup() {
  Serial.begin(115200);delay(150);
  SerialTrace::event("BOOT\tproduct=PEPEW_CLOCK firmware=%s serial=USB_CDC baud=115200",FW_VERSION);
  SerialTrace::event("HARDWARE\tchip=ESP32-S3 flashBytes=%u psramBytes=%u resetReason=%d cpuMhz=%u",
    ESP.getFlashChipSize(),ESP.getPsramSize(),(int)esp_reset_reason(),ESP.getCpuFreqMHz());
  SerialTrace::event("MINING\tmethod=HooHash workerCore=1+0_auto ackTimeoutMs=9000 maxInflight=2 pacingMs=1200..5000 initialGapMs=2500");
  if(!prefs.begin("pepew",false)) {
    SerialTrace::event("ERROR\tpreferences_open_failed; profile defaults to TFT compatible");
  }
  if(prefs.getBool("reset_pending",false) && !eraseOwnerSettings()){
    Serial.println("Factory Reset incomplete; refusing to load owner settings.");
    // Fail closed. No mining or network connection with partly erased credentials.
    for(;;)delay(1000);
  }
  WiFi.persistent(false);
  deviceType=(DeviceType)prefs.getUChar("devtype",DEVICE_UNKNOWN);
  tftProfile=PepewTft::valid(prefs.getUChar("tft_mode",PepewTft::NORMAL));
  LanDiagnostics::displayMode.store(uint8_t(tftProfile));
  if(deviceType!=DEVICE_TFT && deviceType!=DEVICE_HEADLESS)deviceType=DEVICE_UNKNOWN;
  SerialTrace::event("DEVICE\tprofile=%s configured=%u command=DEVICE_TFT_or_DEVICE_HEADLESS",
    deviceTypeName(),(unsigned)(deviceType!=DEVICE_UNKNOWN));
  if(deviceType==DEVICE_UNKNOWN)SerialTrace::event("DEVICE\tnote=write_only_SPI_cannot_detect_TFT; use_USB_command_once");
  clockOtaEarlyBoot(FW_VERSION);
  pinMode(0,INPUT_PULLUP);
  if(displayEnabled()) {
    SPI.begin(TFT_SCK,15,TFT_MOSI,TFT_CS);
    tft.begin(tftProfile);drawHeader();
    SerialTrace::event("DISPLAY\ttype=ILI9341 resolution=320x240 SPI_SCK=%d SPI_MOSI=%d CS=%d DC=%d RST=%d",TFT_SCK,TFT_MOSI,TFT_CS,TFT_DC,TFT_RST);
    SerialTrace::event("DISPLAY\tprofile=%s software_rotation=%u rotation=%u spi_hz=%lu",
      PepewTft::name(tftProfile),unsigned(PepewTft::software(tftProfile)),
      unsigned(PepewTft::rotation(tftProfile)),(unsigned long)PepewTft::spiHz(tftProfile));
  } else {
    SerialTrace::event("DISPLAY\tstatus=disabled device=HEADLESS no_SPI_graphics");
  }
  healthy=chainCheck();
  SerialTrace::event("SELFTEST\talgorithm=HooHash result=%s",healthy?"PASS":"FAIL");
  bool shaOk=stratumHashCheck();
  SerialTrace::event("SELFTEST\talgorithm=Stratum_SHA256 result=%s",shaOk?"PASS":"FAIL");
  healthy=healthy && shaOk;
  if(!healthy) {
    if(displayEnabled()) {
      tft.setCursor(10,155);tft.setTextSize(2);tft.setTextColor(RED);
      tft.print("HASH TEST FAILED");
    }
    SerialTrace::event("FATAL\tselftest_failed=1");
    clockOtaFatalBootFailure();return;
  }
  dualWanted=!prefs.getBool("dual_off",false);
  if(!runOfflineBenchmark()) {
    healthy=false;
    SerialTrace::event("FATAL\tbenchmark_validation_failed=1");
    clockOtaFatalBootFailure();return;
  }
  line.reserve(4096); // avoid per-character heap churn on repeated Stratum messages
  shareQueue=xQueueCreate(96,sizeof(ShareCandidate));
  hashAuditBeganAt=millis();
  if(!shareQueue) {healthy=false;note("Share queue allocation failed");clockOtaFatalBootFailure();return;}
  // Priority 1 is intentionally modest: Wi-Fi/TFT responsiveness comes first.
  // Worker and Arduino loop time-slice on Core 1; Wi-Fi/price are on Core 0.
  if(xTaskCreatePinnedToCore(miningTask,"hoohash",12288,nullptr,1,&miningTaskHandle,1)!=pdPASS) {
    healthy=false;note("Mining worker start failed");clockOtaFatalBootFailure();return;
  }
  // Preferences were opened before display initialization to load profile.
  ssid=prefs.getString("ssid","");password=prefs.getString("pass","");
  wallet=prefs.getString("wallet","");
  worker=prefs.getString("worker","esp32");if(!worker.length())worker="esp32";
  // The pool labels workers from mining.authorize, NOT mining.subscribe.
  // Keep the configured base name intact in NVS and advertise version on every update.
  stratumWorker=worker+"-v" FW_VERSION;
  poolHost=prefs.getString("pool","pool.pepepow.net");
  if(!poolHost.length())poolHost="pool.pepepow.net";
  poolPort=prefs.getUShort("port",39333);if(!poolPort)poolPort=39333;
  poolRoute.configure(poolHost.c_str(),poolPort);
  primaryEdison=poolRoute.enabled;
  const String globalId=prefs.getString("global_id","");
  if(poolHost=="pool.pepepow.net" && poolPort==39333 && globalId.length()==32 && strspn(globalId.c_str(),"0123456789abcdef")==32)
    stratumWorker=String("pepewclock-")+globalId+"-v" FW_VERSION;
  SerialTrace::event("WORKER_ID\tconfigured=%s\tpool=%s",worker.c_str(),stratumWorker.c_str());
  poolPassword=prefs.getString("poolpass","x");if(!poolPassword.length())poolPassword="x";
  PepewMiningConfig stored={};
  if(prefs.getBytesLength("mining_cfg")==sizeof(stored)&&prefs.getBytes("mining_cfg",&stored,sizeof(stored))==sizeof(stored)&&pepewMiningConfigValid(stored))loadMiningConfig(stored);
  LanDiagnostics::setEndpoint(poolProfile(),poolPort,visit.number);
  visitWork.begin(rateSeconds());
  priceLock=xSemaphoreCreateMutex();
  // POSIX TZ sign is inverted: MSK-3 == UTC+03:00, no DST.
  // NTP supplies UTC; the saved IANA zone maps to local recurring POSIX rules.
  // Existing units without a saved zone keep their historical Moscow display.
  ownerTimezone=prefs.getString("timezone","");
  char tzRule[96];
  if(!PepewTimezone::resolve(ownerTimezone.c_str(),tzRule,sizeof(tzRule))){ownerTimezone="";strcpy(tzRule,"MSK-3");}
  configTzTime(tzRule,"pool.ntp.org","time.google.com","time.cloudflare.com");
  WiFi.setAutoReconnect(true);
  if(ssid.length() && wallet.length()) {
    WiFi.mode(WIFI_STA);WiFi.begin(ssid.c_str(),password.c_str());
    note("Connecting WiFi");
    LanDiagnostics::begin(FW_VERSION,deviceTypeName(),ssid,poolHost,poolPort,wallet,worker,ownerTimezone);
  } else startSetup();
  if(xTaskCreatePinnedToCore(priceTask,"price",12288,nullptr,1,nullptr,0)!=pdPASS)
    Serial.println("Price background task creation failed");
  clockOtaSetTransferHook(otaTransferHook);
  clockOtaStart();
  logSystemStatus("startup");
  SerialTrace::event("COMMAND\thelp=type_HELP_in_serial_monitor; newline_required=1");
  lastTftRecovery=millis();bucketSince=millis();
  if(!configure) paintDisplay(true);
}
void loop() {
  pool.reapCancelled();
  pollSerialConsole();
  logWifiTransition();
  static uint32_t pressed=0;static bool setupTriggered=false;
  if(digitalRead(0)==LOW) {
    if(!pressed)pressed=millis();
    if(!setupTriggered && !configure && !otaTransferRequested && millis()-pressed>3000) {
      setupTriggered=true;cancelSweep();drop("Setup button");startSetup();
    }
    else if(!setupTriggered && configure && setupWasConfigured && millis()-pressed>3000U){
      setupTriggered=true;WiFi.softAPdisconnect(true);ESP.restart();return;
    }
  } else {
    pressed=0;setupTriggered=false;
  }
  if(!healthy) {delay(500);return;}
  if(configure) {
    if(setupWasConfigured && millis()-setupStartedAt>=SETUP_TIMEOUT_MS) {WiFi.softAPdisconnect(true);ESP.restart();return;}
    if(setupDnsActive)setupDns.processNextRequest();
    if(displayEnabled()){
      const uint8_t state=WiFi.softAPgetStationNum()?1:0;
      if(state!=setupScreenState){setupScreenState=state;showSetupScreen();}
    }
    if(webStarted)web.handleClient();delay(2);return;
  }
  if(otaTransferRequested) {
    cancelSweep();
    LanDiagnostics::pause(true);
    if(!LanDiagnostics::isStopped()){delay(10);return;}
    if(dualRetired.exchange(false)){secondMiningTaskHandle=nullptr;}
    if(secondMiningTaskHandle){delay(10);return;} // release secondary context and task before TLS
    if(!otaTransferReady) {
      bootQrFinished=true;
      drop("OTA firmware transfer");
      otaTransferReady=true;
      Serial.printf("[OTA-DIAG] Mining stopped, Stratum closed; heap=%u maxAlloc=%u internalFree=%u\n",
        ESP.getFreeHeap(),ESP.getMaxAllocHeap(),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    }
    updateRate();
    if(millis()-lastUiTick>=1000UL) {lastUiTick=millis();paintDisplay();}
    delay(10);
    return;
  }
  LanDiagnostics::pause(false);
  const int8_t displayRequest=LanDiagnostics::displayModeRequest.exchange(-1);
  if(displayRequest>=0 && displayEnabled() && !otaTransferRequested &&
     !LanDiagnostics::resetRequested.load() && !LanDiagnostics::setupRequested.load()){
    const PepewTft::Mode next=PepewTft::valid(uint8_t(displayRequest));
    if(next!=tftProfile){
      if(prefs.putUChar("tft_mode",uint8_t(next))==1){
        SerialTrace::event("DISPLAY\tprofile_saved=%s source=LAN rebooting_to_apply=1",PepewTft::name(next));
        Serial.flush();delay(100);ESP.restart();return;
      }
      SerialTrace::event("ERROR\tdisplay_profile_save_failed source=LAN");
    }
  }
  const int8_t miningMode=LanDiagnostics::miningModeRequest.exchange(-1);
  if(miningMode>=0){
    dualWanted=miningMode==1;dualCooling=false;dualCooldownMs=0;prefs.putBool("dual_off",!dualWanted);
    if(!dualWanted){dualReason=1;dualMiningEnabled.store(false);dualRetire.store(true);}
    else tryEnableDual();
  }
  if(LanDiagnostics::timezoneChanged.exchange(false)){
    const String next=prefs.getString("timezone","");char rule[96];
    if(PepewTimezone::resolve(next.c_str(),rule,sizeof(rule))){
      setenv("TZ",rule,1);tzset();ownerTimezone=next;
      if(displayEnabled() && (!bootQrShown || bootQrFinished))paintDisplay(true);
    }
  }
  // Only Cuba currently needs a non-recurring, date-bound rule. Recheck after NTP
  // and once per minute thereafter; no additional network or mining task.
  static uint32_t lastExceptionalTzCheck=0;
  if(PepewTimezone::exceptional(ownerTimezone.c_str()) && millis()-lastExceptionalTzCheck>=60000UL){
    lastExceptionalTzCheck=millis();char rule[96];const char *currentRule=getenv("TZ");
    if(PepewTimezone::resolve(ownerTimezone.c_str(),rule,sizeof(rule)) && (!currentRule || strcmp(currentRule,rule)!=0)){
      setenv("TZ",rule,1);tzset();
      if(displayEnabled() && (!bootQrShown || bootQrFinished))paintDisplay(true);
    }
  }
  if(LanDiagnostics::resetRequested.exchange(false)){
    if(prefs.putBool("reset_pending",true)==1){
      cancelSweep();drop("Factory Reset");clockOtaSuspend(true);
      if(LanDiagnostics::suspendForSetup())eraseOwnerSettings();
      ESP.restart();return;
    }
    Serial.println("Factory Reset marker write failed; no settings erased.");
  }
  if(LanDiagnostics::setupRequested.exchange(false)){cancelSweep();drop("Web setup");startSetup();return;}
  pollMiningSettings();pollPoolSweep();
  if(WiFi.status()!=WL_CONNECTED){
    if(!wifiLostAt)wifiLostAt=millis();
    if(millis()-wifiLostAt>=WIFI_RECOVERY_MS && ssid.length() && wallet.length()){cancelSweep();drop("Wi-Fi recovery");startSetup();return;}
  }else wifiLostAt=0;
  if(otaTransferReady) {
    otaTransferReady=false;
    retryAt=millis()+1000UL;
    Serial.println("[OTA] transfer finished/aborted; resuming Stratum reconnect");
  }
  const uint32_t loopAt=millis();
  if(lastMiningLoopAt){const uint32_t gap=loopAt-lastMiningLoopAt;if(gap>loopMaxGap)loopMaxGap=gap;if(gap>=100U){++loopSlowCount;LanDiagnostics::recordEvent(LanDiagnostics::EV_LOOP_SLOW,0,activeGeneration(),gap,0,255,0,runPoolMaxMs,flushMaxMs);}}
  lastMiningLoopAt=loopAt;
  const uint8_t beforeWindow=autoPace.window;const uint32_t beforeGap=submitMinGapMs;
  runPool();pollDiffTrial();const uint32_t afterPool=millis();if(afterPool-loopAt>runPoolMaxMs)runPoolMaxMs=afterPool-loopAt;
  flushFoundShares();const uint32_t afterFlush=millis();if(afterFlush-afterPool>flushMaxMs)flushMaxMs=afterFlush-afterPool;
  if(beforeWindow!=autoPace.window||beforeGap!=submitMinGapMs)LanDiagnostics::recordEvent(LanDiagnostics::EV_PACE,0,activeGeneration(),submitMinGapMs,jobDiff,255,autoPace.window,beforeGap,beforeWindow);
  uint32_t now=millis();
  static uint32_t lastDualCheck=0;
  if(now-lastDualCheck>=5000U){
    lastDualCheck=now;
    if(dualRetired.exchange(false)){secondMiningTaskHandle=nullptr;dualRetire.store(false);}
    if(dualMiningEnabled.load()){
      uint32_t last0;portENTER_CRITICAL(&miningMux);last0=workerCoreLastHash[0];portEXIT_CRITICAL(&miningMux);
      const bool lowHeap=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<65000U;
      const bool stalled=active && authorized && online && now-dualEnabledAt>=30000U && (!last0 || now-last0>=30000U);
      if(lowHeap || stalled){
        dualReason=lowHeap?3:4;++dualFallbackCount;dualFallbackAt=now;dualCooling=true;
        dualCooldownMs=dualCooldownMs?std::min<uint32_t>(600000U,dualCooldownMs*2U):60000U;
        dualMiningEnabled.store(false);dualRetire.store(true);
        SerialTrace::event("MINER_MODE\tresult=SINGLE_AUTO_FALLBACK reason=%u cooldown_ms=%lu",(unsigned)dualReason,(unsigned long)dualCooldownMs);
      }else if(now-dualEnabledAt>=300000U)dualCooldownMs=0;
    }else if(dualWanted)tryEnableDual();
  }
  updateRate();
  publishLanSnapshot();
  const MinerSnapshot probationSnapshot=readMinerSnapshot();
  const bool workerHealthy=!active || !authorized || !online ||
    (probationSnapshot.lastHashAt && now-probationSnapshot.lastHashAt<30000UL);
  clockOtaHealthTick(healthy && miningTaskHandle && shareQueue && workerHealthy);
  if(bootQrShown && !bootQrFinished && now-bootQrAt>=15000UL){bootQrFinished=true;paintDisplay(true);}
  if(!bootQrFinished && displayEnabled() && WiFi.status()==WL_CONNECTED && LanDiagnostics::configured() && clockOtaGetUiStage()==OTA_UI_IDLE){
    if(!bootQrShown){bootQrShown=true;bootQrAt=now;showBootAccess();}

  }
  const bool bootOverlay=bootQrShown && !bootQrFinished;
  if(!bootOverlay && now-lastUiTick>=1000) {lastUiTick=now;paintDisplay();}
  // Pick animation is driven by actual recent hashing, not just network/job status.
  MinerSnapshot ms=readMinerSnapshot();
  bool moving=(active && authorized && online && ms.lastHashAt>0 && now-ms.lastHashAt<1500);
  if(!bootOverlay && moving && now-lastPickFrame>=330) {
    lastPickFrame=now;uint8_t frame=(now/330)%3;
    if(frame!=currentPickFrame) {currentPickFrame=frame;drawPick(frame,true);}
  } else if(!bootOverlay && !moving && currentPickFrame!=1) {
    currentPickFrame=1;drawPick(1,false);
  }
  if(WiFi.status()!=WL_CONNECTED && now-lastWifiTick>=15000) {
    lastWifiTick=now;WiFi.reconnect();
  }
  // Preventative TFT reinitialization; not a proven fix for hardware SPI failures.
  if(displayEnabled() && now-lastTftRecovery>=21600000UL) {
    lastTftRecovery=now;tft.begin(tftProfile);
    paintDisplay(true);Serial.println("TFT periodic reinit (6h)");
  }
  // Diagnostics: hash freshness, share queue, Wi-Fi, and pool state.
  // With these fields a 0 H/s reading can be traced to the actual cause.
  if(now-lastMinerStatus>=10000UL) {
    lastMinerStatus=now;
    // One concise multi-line diagnostic snapshot every 10 seconds.
    SerialTrace::event("MINER\tstatus=%s local30=%.2f H/s local1=%.2f H/s hashes=%llu found=%lu A=%lu(+%lu) R=%lu(+%lu)",
      status.c_str(),realRate,oneSecondRate,(unsigned long long)ms.hashes,
      (unsigned long)ms.found,(unsigned long)accepted,
      (unsigned long)(accepted-acceptedAtLastDiag),(unsigned long)rejected,
      (unsigned long)(rejected-rejectedAtLastDiag));
    SerialTrace::event("SHARES\tsubmitted=%lu pending=%u stale=%lu dropped=%lu queueDropped=%lu timeouts=%lu txFail=%lu ack=%lu gapMs=%lu diff=%.9g",
      (unsigned long)submittedShares,(unsigned)pendingCount,
      (unsigned long)staleCandidates,(unsigned long)droppedShares,
      (unsigned long)ms.queueDropped,(unsigned long)shareReplyTimeouts,
      (unsigned long)shareTxFailures,(unsigned long)shareAckCount,
      (unsigned long)submitMinGapMs,jobDiff);
    SerialTrace::event("HEALTH\theap=%u maxAlloc=%u lastHashMs=%lu lastJobMs=%lu active=%u auth=%u wifi=%u pool=%u",
      ESP.getFreeHeap(),ESP.getMaxAllocHeap(),
      (unsigned long)(ms.lastHashAt && (int32_t)(now-ms.lastHashAt)>=0 ? now-ms.lastHashAt : 0),
      (unsigned long)(now-lastJobAt),(unsigned)active,(unsigned)authorized,
      (unsigned)(WiFi.status()==WL_CONNECTED),(unsigned)online);
    // Expensive multi-window summaries run once per minute in NORMAL mode.
    if(SerialTrace::verboseEnabled() || now-lastRateDiag>=60000UL) {
      lastRateDiag=now;
      logShareFlow();
      logWindowComparison(60000UL);
      logWindowComparison(300000UL);
      logWindowComparison(600000UL);
    }
    acceptedAtLastDiag=accepted;rejectedAtLastDiag=rejected;
  }
  if(now-lastHashAuditAt>=60000UL) {
    lastHashAuditAt=now;
    const double runningSeconds=(double)(uint32_t)(now-hashAuditBeganAt)/1000.0;
    if(runningSeconds>0.5) {
      const double lifetimeHashesHps=(double)ms.hashes/runningSeconds;
      // Pool's accounting convention uses effectiveDiff*2^32 = wireDiff*65536 per accepted share.
      const double poolModelKhs=(acceptedWireDiffSum*65536.0/runningSeconds)/1000.0;
      // The local PoW share-target uses 0x0000ffff... baseline, 65535x easier
      // than pool's 2^32-accounting convention. This is NOT validated real work.
      const double targetModelHps=(acceptedWireDiffSum*(65536.0/65535.0))/runningSeconds;
      const double acceptedPct=ms.found? (100.0*(double)accepted/(double)ms.found):0.0;
      SerialTrace::event("HASH_AUDIT\tuptimeS=%.0f lifetime=%.2f H/s current30=%.2f H/s acceptedFoundPct=%.2f found=%lu A=%lu R=%lu",
        runningSeconds,lifetimeHashesHps,realRate,acceptedPct,
        (unsigned long)ms.found,(unsigned long)accepted,(unsigned long)rejected);
      SerialTrace::event("POOL_MODEL\taccounting=%.2f KH/s targetNormalized=%.2f H/s modelScale=65535 stochastic=1",
        poolModelKhs,targetModelHps);
    }
  }
  delay(1);
}