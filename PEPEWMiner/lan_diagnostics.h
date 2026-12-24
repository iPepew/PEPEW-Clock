#pragma once
// Local-only, opt-in diagnostics. No network request is handled on the mining core.
// The Arduino loop publishes a POD snapshot; HTTP task owns its servers and NVS.
#include <Arduino.h>
#include "work_probe.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_heap_caps.h>
#include <esp_attr.h>
#include <lwip/sockets.h>
#include <errno.h>
#include "pepew_history.h"
#include <atomic>
#include <new>
#include "network_guard.h"
#include "mining_config.h"
#include "web_theme.h"
#include "web_panel.h"
#include "web_login.h"
#include "lan_auth_crypto.h"
#include "lan_owner_record.h"
#include "pepew_timezone.h"
#include "tft_profile.h"
#include "trace178.h"
#include "pool_sweep178.h"

namespace LanDiagnostics {
enum Mode : uint8_t { OFF=0, ECO=1, NORMAL=2, DEBUG=3, TRACE=4 };
static std::atomic<bool> exporting{false};
static std::atomic<uint32_t> suggestFor{0};
static std::atomic<uint8_t> sweepCommand{0},sweepState{0};
static QueueHandle_t sweepReports=nullptr;
inline void publishSweep(const PepewPoolSweepReport &report){
  if(sweepReports)xQueueOverwrite(sweepReports,&report);
  sweepState.store(report.state);
}
struct Snapshot {
  WorkProbe proof;
  uint32_t visit_jobs,visit_drops,visit_found,visit_sent,visit_stale,visit_timeouts,disconnect_kind,reject_kind,trial_session,suggest_reply,suggest_observed;
  double exposure,expected_seconds,requested_diff,applied_diff,announced_diff;
  double model_hps,net_diff;
  uint32_t visit_s,bits,last_accept_s,last_error,reject_run,retry_s;
  uint32_t visit_id,visit_accepted,visit_rejected;
  uint16_t pool_port;
  uint8_t pool_profile;
  char pool_host[81];
  double foztor_180_hps;
  double uptime_s, local_hps, pool_mhs, accepted_wire_diff_sum, rejected_wire_diff_sum, wire_diff;
  uint64_t hashes, ack_latency_sum_ms, sample_unix_s,visit_hashes;
  uint64_t core0_hashes, core1_hashes;
  bool dual_requested,dual_wanted;
  uint32_t dual_reason,dual_fallbacks,core0_found,core1_found,core0_accepted,core1_accepted;
  uint32_t late_resolved,tx_lost_candidates,inflight_limit,queue_age_count,queue_age_max_ms;
  uint64_t queue_age_sum_ms;
  uint32_t stale_clean,stale_session,stale_evicted,stale_reused,stale_invalid,stale_unknown;
  uint32_t ack_min_ms,ack_max_ms,ack_p95_upper_ms,ack_p99_upper_ms;
  uint32_t reject_stale,reject_duplicate,reject_low_diff,reject_rate_limit,reject_other;
  uint32_t disconnect_ack_silent,disconnect_ack_stall,disconnect_tcp,disconnect_handshake,disconnect_wifi;
  double core0_hps,core1_hps;
  double benchmark_hps, reference_hps;
  uint64_t bench_prepare_us, bench_first_us, bench_matrix_us, bench_final_us;
  uint32_t found, submitted, accepted, rejected, stale, queue_dropped, queue_depth;
  uint32_t ack_timeouts, unmatched_acks, abandoned, inflight, ack_count, gap_ms;
  uint32_t heap_free, heap_min, psram_free, max_alloc, reconnects, wifi_reconnects;
  uint32_t notify_clean, notify_keep, cpu_mhz, reset_reason, matrix_ms, matrix_count;
  uint32_t tx_failures, last_job_ms, last_hash_ms, mining_stack_free, pool_window_ms;
  uint32_t rx_bytes,rx_frames,session_rx_bytes,session_rx_frames,rx_byte_age_ms,rx_frame_age_ms,rx_budget_hits,rx_read_errors,rx_partial_bytes,rx_timeout_buffered,rx_timeout_partial,tx_frames,tx_bytes,tx_max_ms,loop_max_gap_ms,pool_loop_max_ms,flush_max_ms,loop_slow_count,sample_missed,internal_heap_free,core0_matrix_ms_total,core1_matrix_ms_total,core0_matrix_count,core1_matrix_count,core0_hash_age_ms,core1_hash_age_ms,logger_skipped,event_skipped;
  uint32_t tcp_rx_mode,tcp_recv_calls,tcp_recv_data,tcp_recv_empty,tcp_recv_interrupts,tcp_recv_eof,tcp_recv_errno,tcp_rx_buffered;
  uint32_t active_pool,pool_switches,primary_found,reserve_found,primary_submitted,reserve_submitted,primary_accepted,reserve_accepted,primary_rejected,reserve_rejected,primary_stale,reserve_stale,primary_timeouts,reserve_timeouts;
  double primary_diff,reserve_diff;
  bool pool_estimate_valid,endpoint_verified;
  int32_t rssi_dbm;
  bool pool_connected, fast, auto_pace, active, authorized;
};
static QueueHandle_t snapshots=nullptr;
static SemaphoreHandle_t historyLock=nullptr;
static PepewHistory<Snapshot> history;
enum EventKind : uint8_t {EV_CONNECT=1,EV_NOTIFY,EV_SUBMIT,EV_ACK,EV_TIMEOUT,EV_LATE_ACK,EV_UNMATCHED_ACK,EV_DISCONNECT,EV_TX_LOST,EV_RX_FRAME,EV_TX_FRAME,EV_RX_STATE,EV_PACE,EV_LOOP_SLOW,EV_TCP_STATE,EV_TCP_ERROR,EV_POOL_SWITCH,EV_POOL_FIRST_ACK,EV_REJECT_GUARD,EV_SESSION_RX,EV_SESSION_AGE,EV_SESSION_FLOW,EV_KEEPALIVE,EV_FLOW_CHECK,EV_RX_IDLE,EV_ACK_GUARD,EV_SUGGEST,EV_DIFFICULTY,EV_EXTRA,EV_TARGET_UNKNOWN,EV_PARSE_FAILURE,EV_VISIT_END,EV_STALE,EV_SUBSCRIPTION,EV_AUTHORIZATION,EV_DNS_FAIL,EV_CONNECT_FAIL,EV_DIFF_JOB};
enum DisconnectKind : uint8_t {DISC_OTHER=0,DISC_ACK_SILENT,DISC_ACK_STALL,DISC_TCP,DISC_HANDSHAKE,DISC_WIFI,DISC_SETUP,DISC_OTA,DISC_RESET,DISC_PROTOCOL,DISC_LOW_DIFF,DISC_IDLE,DISC_SETTINGS,DISC_OTHER_REJECT};
struct StratumEvent {
  uint64_t uptime_ms;
  double wire_diff;
  uint32_t request_id,generation,value,session,sequence,aux1,aux2;
  uint8_t kind,core,detail,pool;
  uint32_t visit_id;
  uint16_t port;
  uint8_t profile_id;
  uint32_t trace_id;
};
static PepewHistory<StratumEvent> stratumEvents,criticalEvents;
struct TraceRecord {
  uint64_t uptime_ms;
  uint32_t sequence,session,visit,generation,bytes,trace_id;
  uint8_t direction,profile;
  bool truncated;
  char shape[385];
};
static PepewHistory<TraceRecord> wireTrace;
static std::atomic<uint32_t> traceSkipped{0},traceTruncated{0},traceOverwritten{0},criticalSkipped{0},criticalOverwritten{0};
static uint32_t traceSequence=0;
static uint32_t lastTraceAlloc=0;
static bool traceAllocTried=false;
static std::atomic<uint32_t> eventSkipped{0};
static uint32_t eventSession=0,eventSequence=0;
static uint8_t activeEventPool=0,eventProfile=0;
static uint16_t eventPort=0;
static uint32_t eventVisit=0;
inline void setEndpoint(uint8_t id,uint16_t port,uint32_t visit){
  eventProfile=id;eventPort=port;eventVisit=visit;
}
inline void setActivePool(uint8_t next){activeEventPool=next;}
static uint8_t historyMode=OFF;
static bool traceTimed=false;
static uint32_t traceDeadline=0;
static uint32_t lastHistoryAllocation=0;
static bool historyAllocationTried=false;
static std::atomic<uint32_t> historySkipped{0};
static std::atomic<uint8_t> mode{OFF};
static std::atomic<int8_t> miningModeRequest{-1};
static std::atomic<int8_t> displayModeRequest{-1};
static std::atomic<uint8_t> displayMode{PepewTft::NORMAL};
static std::atomic<bool> started{false}, paused{false}, resetRequested{false}, setupRequested{false}, timezoneChanged{false};
static String resetNonce;
static uint32_t resetNonceAt=0, lastAuthFailure=0;
static bool authFailed=false;
static String loginNonce,sessionToken;
static uint32_t loginNonceAt=0,loginPeer=0,sessionPeer=0,sessionBorn=0,sessionSeen=0;
static std::atomic<uint32_t> pauseEpoch{0}, acknowledgedEpoch{0};
static String adminPassword, csrf, deviceId, bootId;
static String fw, profile, networkName, poolName, walletAddress, workerName, timezoneName;
static uint16_t stratumPort=0;
static QueueHandle_t miningConfigRequests=nullptr;
// 0 idle, 1 queued, 2 testing, 3 saved, 4 reverted, 5 storage failure, 6 unchanged.
static std::atomic<uint8_t> miningConfigState{0};
static PepewMiningConfig lanPending={};
inline void syncMiningConfig(){
  if(miningConfigState.load()==3){poolName=lanPending.host;stratumPort=lanPending.port;walletAddress=lanPending.wallet;workerName=lanPending.worker;}
}
static WebServer *management=nullptr;
// One writer (LAN task). Best-effort retained breadcrumb, not a crash dump.
struct ExportMark {uint32_t magic,phase,rows,bytes,uptime,stack;};
static RTC_NOINIT_ATTR volatile ExportMark exportMark;
static ExportMark previousExport={};
static uint32_t exportsStarted=0,exportsCompleted=0,exportsAborted=0;
static uint32_t historyReallocations=0,historyExplicitClears=0,historyModeChanges=0,historyLastResetMs=0;
inline void markExport(uint32_t phase,uint32_t rows,uint32_t bytes){
  exportMark.magic=0;exportMark.phase=phase;exportMark.rows=rows;exportMark.bytes=bytes;exportMark.uptime=millis();exportMark.stack=uxTaskGetStackHighWaterMark(nullptr);exportMark.magic=0x50455738U;
}

inline String randomHex() {
  char b[33];
  snprintf(b,sizeof(b),"%08lx%08lx%08lx%08lx",(unsigned long)esp_random(),
    (unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random());
  return String(b);
}
inline bool loadCredentials(String &password) {
  Preferences p;if(!p.begin("pepewlan",true))return false;
  const bool modern=p.isKey("owner_auth");const String value=p.getString(modern?"owner_auth":"auth","");p.end();
  char decoded[65];const bool ok=pepewDecodeOwnerRecord(value.c_str(),value.length(),modern,decoded);
  if(ok)password=decoded;memset(decoded,0,sizeof(decoded));return ok;
}
inline void migrateOwnerRecord(const String &password){
  // Keep the legacy NVS entry untouched during automatic migration, allowing
  // signed OTA rollback. No runtime use of its token. Explicit credential
  // changes disable the old entry to avoid re-enabling obsolete access.
  Preferences p;if(!p.begin("pepewlan",false))return;
  if(!p.isKey("owner_auth")){const String value=String("P:")+password;p.putString("owner_auth",value);}
  p.end();
}
inline bool configureCredentials(const String &password,bool disable) {
  if(!disable && !password.length())return true;
  if(!disable && !pepewOwnerPassword(password.c_str(),password.length()))return false;
  String oldPass;const bool existing=loadCredentials(oldPass);
  Preferences p;if(!p.begin("pepewlan",false))return false;
  const String value=disable?String("D"):String("P:")+password;
  bool ok=true;
  if(disable || !existing){
    const uint8_t selected=(!disable&&ESP.getFreePsram()>=2U*1024U*1024U)?NORMAL:OFF;
    ok=p.putUChar("mode",selected)==sizeof(uint8_t);
  }
  if(ok)ok=p.putString("owner_auth",value)==value.length();
  if(ok&&p.isKey("auth"))ok=p.putString("auth","disabled")==8U;
  p.end();return ok;
}
inline bool validCredentialChange(const String &password,bool disable) {
  return disable||!password.length()||pepewOwnerPassword(password.c_str(),password.length());
}
inline bool clearOwnerCredentials() {
  Preferences p;if(!p.begin("pepewlan",false))return false;
  const bool ok=p.clear();p.end();return ok;
}
inline const char *modeName(uint8_t m) {
  switch(m) {case ECO:return "ECO";case NORMAL:return "NORMAL";case DEBUG:return "DEBUG";case TRACE:return "TRACE";default:return "OFF";}
}
inline uint32_t intervalMs(uint8_t m) {
  switch(m) {case ECO:return 60000;case DEBUG:case TRACE:return 1000;default:return 10000;}
}
inline bool configured() {return started.load();}
inline uint8_t currentMode() {return sweepState.load()==PepewPoolSweep::RUNNING ? uint8_t(TRACE) : mode.load();}
inline bool isStopped() {return !started.load() || (paused.load() && acknowledgedEpoch.load()==pauseEpoch.load());}
inline void pause(bool value) {
  // The main loop is the only writer. Require a fresh task acknowledgement for every pause.
  if(value && !paused.load()){pauseEpoch.fetch_add(1);paused.store(true);}
  else if(!value)paused.store(false);
}
inline bool suspendForSetup() {
  pause(true);const uint32_t began=millis();
  while(!isStopped() && millis()-began<12000UL)delay(10);
  return isStopped();
}
inline void publish(const Snapshot &s,bool ecoDue) {
  if(!snapshots || !started.load())return;
  xQueueOverwrite(snapshots,&s);
  // Main-loop deadline is the only sampling clock. No second 10s gate.
  const uint8_t m=currentMode();
  if(m==OFF||paused.load()||(m==ECO&&!ecoDue))return;
  if(!historyLock||xSemaphoreTake(historyLock,0)!=pdTRUE){historySkipped.fetch_add(1);return;}
  if(historyMode!=m||!history.append(s))historySkipped.fetch_add(1);
  xSemaphoreGive(historyLock);
}
// Network-loop events only. No raw job ID, wallet, IP, nonce or password.
inline void recordEvent(uint8_t kind,uint32_t id,uint32_t generation,uint32_t value,double diff,uint8_t core,uint8_t detail,uint32_t aux1=0,uint32_t aux2=0,uint32_t trace_id=0){
  if(kind==EV_CONNECT)eventSession=value;
  const uint8_t m=currentMode();
  if(!started.load()||m==OFF||paused.load())return;
  if(m==ECO && (kind==EV_SUBMIT || (kind==EV_ACK&&detail==0)||kind==EV_RX_FRAME||kind==EV_TX_FRAME))return;
  const uint32_t seq=++eventSequence;
  if(!historyLock||xSemaphoreTake(historyLock,0)!=pdTRUE){eventSkipped.fetch_add(1);return;}
  StratumEvent e={uint64_t(esp_timer_get_time()/1000),diff,id,generation,value,eventSession,seq,aux1,aux2,kind,core,detail,activeEventPool,eventVisit,eventPort,eventProfile,trace_id};
  if(historyMode!=m||!stratumEvents.append(e))eventSkipped.fetch_add(1);
  // Separate low-volume control/failure journal protects handshakes from
  // high-frequency submit/ACK and RX/TX rotation.
  const bool critical=kind==EV_CONNECT||kind==EV_DISCONNECT||kind==EV_DIFFICULTY||
    kind==EV_SUGGEST||kind==EV_EXTRA||kind==EV_TARGET_UNKNOWN||kind==EV_PARSE_FAILURE||
    kind==EV_VISIT_END||kind==EV_POOL_SWITCH||kind==EV_REJECT_GUARD||kind==EV_SUBSCRIPTION||kind==EV_AUTHORIZATION||
    (kind==EV_RX_FRAME&&(detail==1||detail==2||detail==8))||
    (kind==EV_TX_FRAME&&(detail==1||detail==2));
  if(critical){
    const bool full=criticalEvents.capacity()&&criticalEvents.count()==criticalEvents.capacity();
    if(!criticalEvents.append(e))criticalSkipped.fetch_add(1);
    else if(full)criticalOverwritten.fetch_add(1);
  }
  xSemaphoreGive(historyLock);
}
// Only the networking loop invokes this, before parsing or sending. No raw
// packet is ever retained; the sanitizer returns a bounded shape.
inline bool traceEnabled(){return currentMode()==TRACE&&started.load()&&!paused.load();}
inline void appendSanitizedTrace(uint8_t kind,uint32_t generation,uint32_t traceId,size_t size,const PepewTraceShape &filtered){
  const uint32_t seq=++traceSequence;
  if(filtered.truncated)traceTruncated.fetch_add(1);
  if(!historyLock||xSemaphoreTake(historyLock,0)!=pdTRUE){traceSkipped.fetch_add(1);return;}
  TraceRecord t={};
  t.uptime_ms=uint64_t(esp_timer_get_time()/1000);t.sequence=seq;
  t.session=eventSession;t.visit=eventVisit;t.generation=generation;t.trace_id=traceId;
  t.bytes=size;t.direction=kind;t.profile=eventProfile;t.truncated=filtered.truncated;
  memcpy(t.shape,filtered.text,sizeof(t.shape));
  const bool full=wireTrace.capacity()&&wireTrace.count()==wireTrace.capacity();
  if(!wireTrace.append(t))traceSkipped.fetch_add(1);
  else if(full)traceOverwritten.fetch_add(1);
  xSemaphoreGive(historyLock);
}
inline void recordTrace(uint8_t direction,uint32_t generation,const char *bytes,size_t size){
  if(!traceEnabled())return;
  appendSanitizedTrace(direction,generation,0,size,pepewTraceShape(bytes,size));
}
inline void recordJobProof(uint32_t generation,const uint8_t header[76],const uint8_t target[32]){
  if(!traceEnabled())return;
  PepewTraceShape filtered={};const char digits[]="0123456789abcdef";
  for(unsigned i=0;i<108;++i){
    const uint8_t v=i<76?header[i]:target[i-76];
    filtered.text[i*2]=digits[v>>4];filtered.text[i*2+1]=digits[v&15];
  }
  appendSanitizedTrace(2,generation,0,108,filtered);
}
inline void recordCandidateProof(uint32_t generation,uint32_t traceId,const uint8_t header[76],uint32_t nonce,const uint8_t digest[32],const uint8_t target[32]){
  if(!traceEnabled())return;
  WorkProbe p={};p.capture(generation,header,nonce,digest,target);
  PepewTraceShape filtered={};p.hex(filtered.text);
  appendSanitizedTrace(3,generation,traceId,144,filtered);
}
inline void ensureTrace(){
  if(!historyLock)return;
  const uint8_t m=currentMode();
  if(m==OFF){
    if(!wireTrace.capacity()&&!criticalEvents.capacity()&&!traceSkipped.load()&&!criticalSkipped.load())return;
    xSemaphoreTake(historyLock,portMAX_DELAY);
    void *w=wireTrace.memory(),*c=criticalEvents.memory();
    wireTrace.attach(nullptr,0);criticalEvents.attach(nullptr,0);
    traceSkipped.store(0);traceTruncated.store(0);traceOverwritten.store(0);
    criticalSkipped.store(0);criticalOverwritten.store(0);
    xSemaphoreGive(historyLock);
    if(w)heap_caps_free(w);if(c)heap_caps_free(c);traceAllocTried=false;return;
  }
  if(criticalEvents.capacity()&&wireTrace.capacity())return;
  const uint32_t now=millis();
  if(traceAllocTried&&now-lastTraceAlloc<10000U)return;
  lastTraceAlloc=now;traceAllocTried=true;
  const size_t reserve=1024U*1024U+65536U;
  if(!criticalEvents.capacity()&&ESP.getFreePsram()>reserve+256*sizeof(StratumEvent)){
    void *p=heap_caps_malloc(256*sizeof(StratumEvent),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(p){xSemaphoreTake(historyLock,portMAX_DELAY);criticalEvents.attach(p,256);xSemaphoreGive(historyLock);}
  }
  if(!wireTrace.capacity()){
    for(size_t count=1024;count>=128;count/=2){
      if(ESP.getFreePsram()<=reserve+count*sizeof(TraceRecord))continue;
      void *p=heap_caps_malloc(count*sizeof(TraceRecord),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
      if(p){xSemaphoreTake(historyLock,portMAX_DELAY);wireTrace.attach(p,count);xSemaphoreGive(historyLock);break;}
    }
  }
}
// LAN task owns allocation. Keep at least 1 MiB PSRAM available to other
// subsystems and cap both rings to 5 MiB. Never allocate history in internal RAM.
inline void ensureHistory(){
  if(!historyLock)return;
  const uint8_t desired=currentMode();const uint32_t now=millis();
  if(historyMode==desired&&(desired==OFF||history.capacity()||stratumEvents.capacity()))return;
  const bool changed=historyMode!=desired;
  // Non-OFF mode changes affect sampling cadence, not recorded data. Keep both rings.
  if(changed&&desired!=OFF&&historyMode!=OFF&&(history.capacity()||stratumEvents.capacity())){
    xSemaphoreTake(historyLock,portMAX_DELAY);historyMode=desired;xSemaphoreGive(historyLock);return;
  }
  if(!changed&&historyAllocationTried&&now-lastHistoryAllocation<60000UL)return;
  lastHistoryAllocation=now;historyAllocationTried=true;
  xSemaphoreTake(historyLock,portMAX_DELAY);
  ++historyReallocations;historyLastResetMs=now;
  void *old=history.memory(),*oldEvents=stratumEvents.memory();history.attach(nullptr,0);stratumEvents.attach(nullptr,0);historyMode=desired;
  if(changed){historySkipped.store(0);eventSkipped.store(0);}
  xSemaphoreGive(historyLock);
  if(old)heap_caps_free(old);
  if(oldEvents)heap_caps_free(oldEvents);
  if(desired==OFF)return;
  const size_t traceBytes=wireTrace.capacity()*sizeof(TraceRecord)+criticalEvents.capacity()*sizeof(StratumEvent);
  const size_t reserve=1024U*1024U,capBytes=5U*1024U*1024U-traceBytes;
  // Bounded events: ECO important events only; NORMAL/DEBUG record full flow.
  size_t eventCount=desired==ECO?2048U:(desired>=DEBUG?32768U:16384U);
  void *eventMem=nullptr;
  const size_t eventFree=heap_caps_get_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  while(eventCount>=256 && !eventMem){
    if(eventFree>reserve+eventCount*sizeof(StratumEvent))eventMem=heap_caps_malloc(eventCount*sizeof(StratumEvent),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!eventMem)eventCount/=2;
  }
  if(eventMem){xSemaphoreTake(historyLock,portMAX_DELAY);stratumEvents.attach(eventMem,eventCount);xSemaphoreGive(historyLock);}
  const size_t freeBytes=heap_caps_get_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(freeBytes<=reserve)return;
  size_t available=freeBytes-reserve;
  const size_t eventBytes=eventMem?eventCount*sizeof(StratumEvent):0;
  if(available>capBytes-eventBytes)available=capBytes-eventBytes;
  const size_t largest=heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(available>largest)available=largest;
  size_t records=available/sizeof(Snapshot),wanted=pepewHistoryDesired(desired);
  if(records>wanted)records=wanted;
  void *memory=nullptr;
  while(records>=60 && !memory){
    memory=heap_caps_malloc(records*sizeof(Snapshot),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!memory)records/=2;
  }
  if(memory){
    xSemaphoreTake(historyLock,portMAX_DELAY);
    history.attach(memory,records);
    xSemaphoreGive(historyLock);
  }
}
inline void historySummary(String &html){
  html+=F("<div class='action-stack'><a class='action-button download' href='/logs.txt' download='pepew-log.txt'>Download Log (.txt)</a></div><div class='action-stack separated'><form method='post' action='/history/clear/review'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='action-button danger'>Clear Logs</button></form></div><small>RAM only. OFF or restart clears logs. TRACE rotates; export before switching off.</small>");
}
inline bool sameSecret(const String &a,const String &b) {
  if(a.length()!=b.length())return false;
  volatile uint8_t diff=0;
  for(size_t i=0;i<a.length();++i)diff|=(uint8_t)(a[i]^b[i]);
  return diff==0;
}
inline bool privateAddress(const IPAddress &ip) {
  return ip[0]==10 || (ip[0]==172 && ip[1]>=16 && ip[1]<=31) || (ip[0]==192 && ip[1]==168);
}
inline bool localRequest(WebServer &s,uint16_t port) {
  if(paused.load() || WiFi.getMode()!=WIFI_STA || WiFi.status()!=WL_CONNECTED)return false;
  const IPAddress local=WiFi.localIP(), peer=s.client().remoteIP(), mask=WiFi.subnetMask();
  const uint32_t m=(uint32_t)mask;
  if(!m || !privateAddress(local) || !privateAddress(peer) ||
    (((uint32_t)local&m)!=((uint32_t)peer&m)))return false;
  // Reject arbitrary Host values (DNS rebinding); only the numeric local IP is accepted.
  const String ip=local.toString(), host=s.hostHeader();
  return host==(ip+":"+String(port)) || (port==80 && host==ip);
}
inline void headers(WebServer &s) {
  s.sendHeader("Cache-Control","no-store");
  s.sendHeader("X-Content-Type-Options","nosniff");
  s.sendHeader("X-Frame-Options","DENY");
  s.sendHeader("Referrer-Policy","no-referrer");
  s.sendHeader("Content-Security-Policy","default-src 'none'; style-src 'unsafe-inline'; script-src 'self'; connect-src 'self'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
}
inline String escapeHtml(String s) {
  s.replace("&","&amp;");s.replace("<","&lt;");s.replace(">","&gt;");
  s.replace("\"","&quot;");s.replace("'","&#39;");return s;
}
inline bool localAdminRequest(){
  headers(*management);
  if(!localRequest(*management,80)){management->send(403,"text/plain","Local IPv4 only");return false;}
  return true;
}
inline bool cookieSession(){
  if(sessionToken.length()!=32 || sessionPeer!=(uint32_t)management->client().remoteIP())return false;
  const uint32_t now=millis();
  if(now-sessionSeen>=1800000U || now-sessionBorn>=28800000U){sessionToken="";csrf="";return false;}
  String cookies=management->header("Cookie");if(cookies.length()>1024)return false;
  while(cookies.length()){
    int sep=cookies.indexOf(';');String part=sep<0?cookies:cookies.substring(0,sep);part.trim();
    if(part.startsWith("pepew_lan=") && sameSecret(part.substring(10),sessionToken)){sessionSeen=now;return true;}
    if(sep<0)break;cookies=cookies.substring(sep+1);
  }
  return false;
}
inline void clearSession(){sessionToken="";csrf="";loginNonce="";}
inline bool adminAccess(){
  if(!localAdminRequest())return false;
  if(cookieSession())return true;
  if(management->method()==HTTP_GET && management->uri()=="/"){
    management->sendHeader("Location","/login");management->send(303,"text/plain","Sign in");
  }else management->send(401,"text/plain","Sign in required");
  return false;
}
inline void loginPage(){
  if(!localAdminRequest())return;
  if(cookieSession()){management->sendHeader("Location","/");management->send(303,"text/plain","");return;}
  loginNonce=randomHex();loginNonceAt=millis();loginPeer=(uint32_t)management->client().remoteIP();
  String h=pepewPage("Sign in",fw.c_str());
  h+=F("<p class='sub'>Local Access</p><section><h2>Sign in</h2><form id='login-form' method='post' action='/login' data-nonce='");h+=loginNonce;
  h+=F("'><label for='username'>Username</label><input id='username' autocomplete='username' value='admin' maxlength='16' required><label for='password'>Password</label><div class='row'><input id='password' type='password' autocomplete='current-password' minlength='8' maxlength='64' required><button type='button' class='secondary' id='show-password'>Show</button></div><button id='login-submit' disabled>Sign in</button><p id='login-status' role='status'></p><noscript>JavaScript is required for password proof.</noscript></form><small>Trusted local network only. Password proof is challenge-based; HTTP is not encrypted. Never expose ports to the Internet.</small></section><script src='/login.js' defer></script>");
  h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void loginScript(){
  if(!localAdminRequest())return;
  management->send(200,"application/javascript",FPSTR(PEPEW_LOGIN_JS));
}
inline void loginSubmit(){
  if(!localAdminRequest())return;
  const uint32_t now=millis();
  if(authFailed && now-lastAuthFailure<3000U){management->send(429,"text/plain","Wait before retrying");return;}
  const String nonce=management->arg("nonce"),proof=management->arg("proof");
  const bool valid=loginNonce.length()==32 && loginPeer==(uint32_t)management->client().remoteIP() &&
    now-loginNonceAt<60000U && sameSecret(nonce,loginNonce);
  loginNonce=""; // consume on every attempt, including failures
  uint8_t digest[32];char expected[65]={};
  if(valid && proof.length()==64 && management->arg("user")=="admin"){
    pepewLoginProof((const uint8_t*)adminPassword.c_str(),adminPassword.length(),nonce.c_str(),digest);
    const char digits[]="0123456789abcdef";
    for(unsigned i=0;i<32;++i){expected[2*i]=digits[digest[i]>>4];expected[2*i+1]=digits[digest[i]&15];}
    if(sameSecret(proof,String(expected))){
      authFailed=false;sessionToken=randomHex();csrf=randomHex();sessionPeer=(uint32_t)management->client().remoteIP();sessionBorn=sessionSeen=now;
      resetNonce="";
      management->sendHeader("Set-Cookie","pepew_lan="+sessionToken+"; Path=/; HttpOnly; SameSite=Strict");
      management->sendHeader("Location","/");management->send(303,"text/plain","");return;
    }
  }
  authFailed=true;lastAuthFailure=now;management->send(401,"text/plain","Invalid sign-in");
}
inline const char *displayLabel(PepewTft::Mode m){
  switch(m){
    case PepewTft::NORMAL:return "Landscape (standard)";
    case PepewTft::FLIP:return "Landscape (upside down)";
    case PepewTft::PORTRAIT:return "Portrait (fit)";
    case PepewTft::PORTRAITFLIP:return "Portrait (upside down, fit)";
    case PepewTft::PORTRAIT_SWAP:return "Portrait (swap red/blue)";
    case PepewTft::PORTRAITFLIP_SWAP:return "Portrait upside down (swap red/blue)";
    case PepewTft::ROTATE_90:return "Alternate module: rotate 90 degrees";
    case PepewTft::ROTATE_270:return "Alternate module: rotate 270 degrees";
    case PepewTft::ROTATE_0:return "Alternate module: rotate 0 degrees";
    case PepewTft::ROTATE_180:return "Alternate module: rotate 180 degrees";
    default:return PepewTft::name(m);
  }
}
inline void displaySettings(String &html){
  html+=F("<h3>Display</h3>");
  if(profile=="HEADLESS"){html+=F("<p>Display controls are unavailable in HEADLESS mode.</p>");return;}
  html+=F("<form method='post' action='/display-mode'><input type='hidden' name='csrf' value='");html+=csrf;
  html+=F("'><label for='display-mode'>Orientation / display profile</label><select name='display' id='display-mode'>");
  const PepewTft::Mode choices[]={PepewTft::NORMAL,PepewTft::FLIP,PepewTft::PORTRAIT,PepewTft::PORTRAITFLIP,
    PepewTft::ROTATE_90,PepewTft::ROTATE_270,PepewTft::ROTATE_0,PepewTft::ROTATE_180,
    PepewTft::SAFE,PepewTft::COMPAT,PepewTft::COMPATFLIP,PepewTft::COMPAT_SWAP,PepewTft::COMPATFLIP_SWAP,
    PepewTft::PORTRAIT_SWAP,PepewTft::PORTRAITFLIP_SWAP};
  const uint8_t selected=displayMode.load();
  for(PepewTft::Mode m:choices){
    html+=F("<option value='");html+=PepewTft::name(m);html+="'";
    if(selected==uint8_t(m))html+=F(" selected");
    html+=">";html+=displayLabel(m);html+=F("</option>");
  }
  html+=F("</select><small>Portrait fits the complete clock into the vertical screen. Alternate rotation profiles are for nonstandard modules. Applying a changed profile restarts the device; Wi-Fi and mining settings are retained.</small><button type='submit'>Apply display orientation</button></form><small>Backlight is hardware powered; brightness control requires a supported PWM backlight connection.</small>");
}
inline void miningSettings(String &html){
  syncMiningConfig();
  html+=F("<h3>Select Mining Pool</h3><form id='mining-settings' method='post' action='/mining-settings'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'>");
  const int selected=pepewPresetIndex(poolName.c_str(),stratumPort);
  for(int i=0;i<=4;i++){
    html+=F("<label class='pool-card'><input type='radio' name='preset' value='");html+=String(i);html+="'";
    if(i!=4){html+=F(" data-host='");html+=PEPEW_POOLS[i].host;html+=F("' data-port='");html+=String(PEPEW_POOLS[i].port);html+="'";}
    if(i==selected)html+=" checked";html+=F("><span><strong>");html+=i!=4?PEPEW_POOLS[i].name:"Custom Pool";html+=F("</strong><small>");
    if(i!=4){html+=PEPEW_POOLS[i].host;html+=":";html+=String(PEPEW_POOLS[i].port);}else html+="Manual Stratum settings";
    html+=F("</small></span></label>");
  }
  html+=F("<label>Wallet address</label><input name='wallet' maxlength='80' required value='");html+=escapeHtml(walletAddress);
  html+=F("'><label>Worker name</label><input name='worker' maxlength='24' value='");html+=escapeHtml(workerName);
  html+=F("'><details id='pool-advanced'");if(selected==4)html+=" open";
  html+=F("><summary>Advanced Pool Settings</summary><label>Stratum host</label><input name='host' maxlength='80' value='");html+=escapeHtml(poolName);
  html+=F("'><label>Port</label><input name='port' type='number' min='1' max='65535' value='");html+=String(stratumPort);
  html+=F("'><label>Pool password</label><input name='poolpass' type='password' maxlength='128' autocomplete='new-password'><small>Blank keeps the password for the same endpoint; a new preset uses its default.</small></details><button id='mining-save'>Save &amp; Apply</button><small>Saves immediately. The clock retries the selected pool until you change it.</small><p id='mining-result' role='status'></p></form>");
}
inline void serveHome() {
  if(!adminAccess())return;
  Snapshot s={};const bool ready=xQueuePeek(snapshots,&s,0)==pdTRUE;
  String html;html.reserve(3600);
  html=pepewPage("PEPEW Clock Local Access",fw.c_str());
  html+=F("<p class='sub'>Local Access</p><nav aria-label='Sections'><a href='#overview' aria-current='location'>Overview</a><a href='#settings'>Settings</a><a href='#diagnostics'>Logs</a><a href='#system'>System</a></nav><section id='overview'><h2>Overview</h2>");
  html+=F("<div class='overview-rates'><div><small id='rate-label'>Pool estimate</small><strong id='poolrate'>");
  if(ready&&s.pool_estimate_valid){html+=String(s.pool_mhs,3);html+=" MH/s";}
  else if(ready&&s.model_hps>0&&s.active&&s.authorized&&s.pool_connected){html+="~";html+=String(s.model_hps,2);html+=" H/s";}else html+="--";
  html+=F("</strong></div><div><small>Physical rate</small><strong id='physicalrate'>");
  if(ready){html+=String(s.local_hps,2);html+=" H/s";}else html+="--";
  html+=F("</strong></div></div><dl class='overview-rows'><dt>Status</dt><dd id='connected' data-state='");
  html+=(ready&&s.pool_connected&&s.authorized&&s.active?"running":"waiting");
  html+=F("'>");
  html+=(ready?(s.pool_connected?(s.authorized&&s.active?"Mining":"Waiting for work"):"Disconnected"):"--");
  html+=F("</dd><dt>Active pool</dt><dd id='active-pool'>");html+=(ready?pepewPoolLabel(s.pool_profile):"--");
  html+=F("</dd><div class='share-row'><dt>Shares</dt><dd id='shares'><span title='Accepted'>A<span id='share-a'>");
  if(ready)html+=String(s.visit_accepted);else html+="--";
  html+=F("</span></span> <span title='Rejected'>R<span id='share-r'>");
  if(ready)html+=String(s.visit_rejected);else html+="--";
  html+=F("</span></span></dd></div><dt>Mining mode</dt><dd id='core-mode'>");
  html+=(ready?(s.dual_requested?"Dual core":"Single core"):"--");
  html+=F("</dd><dt>Uptime</dt><dd id='uptime'>");
  if(ready){const uint64_t seconds=uint64_t(s.uptime_s);html+=String((unsigned long)(seconds/86400));html+="d ";html+=String((unsigned long)((seconds/3600)%24));html+="h ";html+=String((unsigned long)((seconds/60)%60));html+="m";}else html+="--";
  html+=F("</dd></dl><small id='live-status' role='status'>Snapshot</small><div class='action-stack'><a class='action-button' href='#diagnostics'>Download Logs</a></div><script src='/panel.js' defer></script>");
  html+=F("<details><summary>Mining diagnostics</summary><dl><dt>Server</dt><dd id='pool-server'>--</dd><dt>Rate source</dt><dd id='rate-source'>Waiting for snapshot</dd><dt>Foztor 180s (experimental)</dt><dd id='foztor-rate'>--</dd><dt>Accepted wire difficulty (session total)</dt><dd id='accepted-work'>--</dd><dt>Connection</dt><dd id='conn'>--</dd><dt>Jobs / last job</dt><dd id='jobs'>--</dd><dt>Candidates / submitted / pending</dt><dd id='flow'>--</dd><dt>Stale / timeouts</dt><dd id='loss'>--</dd><dt>Disconnects / last cause</dt><dd id='drops'>--</dd><dt>Expected candidates (visit)</dt><dd id='exposure'>--</dd><dt>Difficulty request</dt><dd id='suggest'>--</dd><dt>Last reject category</dt><dd id='reject-kind'>--</dd><dt>Share difficulty</dt><dd id='wire-diff'>--</dd><dt>Mean time per candidate (model)</dt><dd id='mean-time'>--</dd><dt>Network difficulty</dt><dd id='net-diff'>--</dd><dt>Accepted responses</dt><dd id='accept-ratio'>--</dd><dt>Last accepted</dt><dd id='last-accept'>--</dd><dt>Last reject code</dt><dd id='last-error'>--</dd><dt>Time on this pool</dt><dd id='pool-age'>--</dd></dl><small>Shares count Stratum responses. Pool credit requires confirmation on the worker dashboard.</small>");
  html+=F("<form id='trial' hidden method='post' action='/trial'><input type='hidden' name='csrf' value='");html+=csrf;
  html+=F("'><input id='trial-session' type='hidden' name='session'><label><input required name='confirm' value='yes' type='checkbox'> Operator confirms mining.suggest_difficulty support</label><small>One request per connection. Foztor retries after a reconnect only if the previous request was accepted and applied. The server may ignore it or disconnect.</small><button class='action-button'>Request difficulty 0.168</button></form></details>");
  html+=F("<details><summary>Pool compatibility test</summary>");
  PepewPoolSweepReport report={};if(sweepReports)xQueuePeek(sweepReports,&report,0);
  if(report.state==PepewPoolSweep::RUNNING){html+=F("<p>Testing ");html+=pepewPoolLabel(report.index);html+=F(". Remaining: ");html+=String(report.remaining_s);html+=F(" s. Refresh for progress.</p><form method='post' action='/pool-sweep'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button name='action' value='stop'>Stop test &amp; restore settings</button></form>");}
  else {html+=F("<p>Separate test worker: Edison, Foztor, Bowserlab and Zpool: 60 min each (4 hours total). Your saved settings are restored. An ACK alone does not confirm pool credit.</p><form method='post' action='/pool-sweep'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><label><input required name='confirm' value='yes' type='checkbox'> Start temporary mining on all four pools using my wallet</label><button name='action' value='start'>Test POOL</button></form>");}
  if(report.state>=PepewPoolSweep::COMPLETE){
    html+=F("<p>");html+=report.state==PepewPoolSweep::COMPLETE?"Test finished":"Test cancelled";html+=F(". See Download Log for report.</p>");
  }
  html+=F("</details></section><section id='settings'><h2>Settings</h2>");miningSettings(html);
  html+=F("<h3>Device Settings</h3><dl><dt>Wi-Fi</dt><dd>");html+=escapeHtml(networkName);html+=F("</dd><dt>Clock time zone</dt><dd>");html+=escapeHtml(timezoneName.length()?timezoneName:String("Europe/Moscow (legacy default)"));html+=F("</dd></dl><form method='post' action='/miner-mode'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><fieldset class='compact-mode'><legend>Mining mode</legend><div class='mode-grid'><button type='submit' class='action-button' name='mode' value='dual' id='mode-dual'>Dual (auto)</button><button type='submit' class='action-button' name='mode' value='single' id='mode-single'>Single</button></div><small>Single is saved across restarts.</small></fieldset></form><div class='action-stack'><a class='action-button' href='/timezone'>Change Time Zone</a><small>Change Wi-Fi or local access credentials only using the separate recovery wizard.</small><form method='post' action='/setup'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='action-button'>Wi-Fi &amp; Access Setup</button></form></div>");displaySettings(html);html+=F("</section><section id='diagnostics'><h2>Logs</h2><p>Current mode: <strong>");
  const uint8_t current=currentMode();html+=modeName(current);
  html+=F("</strong></p><form method='post' action='/diagnostics'><input type='hidden' name='csrf' value='");html+=csrf;
  html+=F("'><fieldset><legend>Data Logger mode</legend>");
  const char *labels[]={"OFF","ECO · 60 s","NORMAL · 10 s","DEBUG · 1 s","TRACE · 1 s + Stratum"};
  for(uint8_t i=0;i<5;i++){html+=F("<label class='choice'><input type='radio' name='mode' value='");html+=String(i);html+="'";if(current==i)html+=" checked";html+="> ";html+=labels[i];html+="</label>";}
  html+=F("<label>TRACE duration</label><select name='trace_duration'><option value='0'>Continuous</option><option value='15'>15 min</option><option value='60'>60 min</option></select></fieldset><button type='submit'>Save &amp; Apply</button></form>");
  historySummary(html);
  html+=F("</section><section id='system'><h2>System</h2><dl><dt>Profile</dt><dd>");html+=escapeHtml(profile);
  html+=F("</dd><dt>Device ID</dt><dd>");html+=deviceId;html+=F("</dd><dt>IP</dt><dd>");html+=WiFi.localIP().toString();
  html+=F("</dd></dl><small>Security: individual access password; no Internet exposure.</small><div class='action-stack'><a class='action-button' href='/'>Refresh</a><form method='post' action='/logout'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='action-button'>Logout</button></form></div></section><section><h2>Factory Reset</h2><p>Erase personal settings and return to the setup screen. Firmware and OTA protection are preserved.</p><form method='post' action='/reset'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='danger'>Factory Reset</button></form></section>");html+=pepewPageEnd();
  management->send(200,"text/html; charset=utf-8",html);
}
inline void saveMode() {
  if(!adminAccess())return;
  const String supplied=management->arg("csrf"), val=management->arg("mode");
  if(!sameSecret(supplied,csrf)){management->send(403,"text/plain","Invalid CSRF token");return;}
  if(val.length()!=1 || val[0]<'0' || val[0]>'4'){management->send(400,"text/plain","Invalid mode");return;}
  const uint8_t next=(uint8_t)(val[0]-'0');
  if(next==OFF&&sweepState.load()==PepewPoolSweep::RUNNING){management->send(409,"text/plain","Stop compatibility test before turning logging off");return;}
  const String duration=management->arg("trace_duration");
  if(duration.length()&&duration!="0"&&duration!="15"&&duration!="60"){management->send(400,"text/plain","Invalid TRACE duration");return;}
  const uint32_t minutes=next==TRACE?uint32_t(duration.toInt()):0;
  if(next!=mode.load()||next==TRACE){
    Preferences p;
    if(!p.begin("pepewlan",false)){management->send(500,"text/plain","NVS unavailable");return;}
    const bool saved=p.putUChar("mode",minutes?DEBUG:next)==sizeof(uint8_t);p.end();
    if(!saved){management->send(500,"text/plain","NVS write failed");return;}
    ++historyModeChanges;mode.store(next);traceTimed=minutes!=0;traceDeadline=millis()+minutes*60000U;
  }
  management->sendHeader("Location","/#diagnostics");management->send(303,"text/plain","Saved");
}
inline bool verifiedPost() {
  if(!adminAccess())return false;
  if(!sameSecret(management->arg("csrf"),csrf)){management->send(403,"text/plain","Invalid CSRF token");return false;}
  return true;
}
inline void requestSweep(){
  if(!verifiedPost())return;
  const String action=management->arg("action");
  if(action=="start"&&management->arg("confirm")=="yes"&&sweepState.load()!=PepewPoolSweep::RUNNING&&
     sweepCommand.load()==0&&miningConfigState.load()!=1&&miningConfigState.load()!=2&&mode.load()!=OFF&&sweepReports){
    sweepCommand.store(1);
  }else if(action=="stop"&&sweepState.load()==PepewPoolSweep::RUNNING)sweepCommand.store(2);
  else {management->send(409,"text/plain","Enable logging, finish settings changes and confirm the test.");return;}
  management->sendHeader("Location","/#overview");management->send(303,"text/plain","Pool test request queued");
}
inline void requestTrial(){
  if(!verifiedPost())return;
  if(sweepState.load()==PepewPoolSweep::RUNNING){management->send(409,"text/plain","Stop compatibility test before changing difficulty");return;}
  Snapshot s={};
  if(xQueuePeek(snapshots,&s,0)!=pdTRUE||s.pool_profile<1||s.pool_profile>3||
     !s.pool_connected||!s.authorized||!s.active||s.requested_diff>0||
     management->arg("session")!=String(s.trial_session)||management->arg("confirm")!="yes"){
    management->send(409,"text/plain","Refresh diagnostics and confirm pool support");return;
  }
  suggestFor.store(s.trial_session);
  management->sendHeader("Location","/#overview");management->send(303,"text/plain","Queued");
}
inline void saveMiningSettings(){
  if(!verifiedPost())return;
  syncMiningConfig();
  const uint8_t state=miningConfigState.load();
  if(state==1||state==2||!miningConfigRequests||resetRequested.load()||setupRequested.load()||sweepState.load()==PepewPoolSweep::RUNNING||sweepCommand.load()==1){management->send(409,"text/plain","Another device operation is active");return;}
  const String preset=management->arg("preset");
  if(preset.length()!=1||preset[0]<'0'||preset[0]>'4'){management->send(400,"text/plain","Invalid pool");return;}
  const int i=preset[0]-'0';
  String w=management->arg("wallet"),wr=management->arg("worker"),h=management->arg("host"),pp=management->arg("poolpass");
  w.trim();wr.trim();h.trim();pp.trim();if(!wr.length())wr="esp32";
  uint16_t port=0;
  if(i!=4){h=PEPEW_POOLS[i].host;port=PEPEW_POOLS[i].port;}
  else {const String p=management->arg("port");if(!pepewParsePort(p.c_str(),p.length(),port)){management->send(400,"text/plain","Invalid port");return;}}
  if(w.length()>80||wr.length()>24||h.length()>80||pp.length()>128){management->send(400,"text/plain","Invalid settings length");return;}
  if(strlen(w.c_str())!=w.length()||strlen(wr.c_str())!=wr.length()||strlen(h.c_str())!=h.length()||strlen(pp.c_str())!=pp.length()){management->send(400,"text/plain","Invalid characters");return;}
  PepewMiningConfig next={};next.magic=PEPEW_CONFIG_MAGIC;next.port=port;
  strcpy(next.wallet,w.c_str());strcpy(next.worker,wr.c_str());strcpy(next.host,h.c_str());
  strcpy(next.password,pp.length()?pp.c_str():(i!=4?PEPEW_POOLS[i].password:"x"));
  if(!pepewMiningConfigValid(next)){management->send(400,"text/plain","Check wallet, worker and pool settings");return;}
  if(!pp.length()&&h==poolName&&port==stratumPort)next.password[0]=0;
  lanPending=next;
  miningConfigState.store(1);
  if(xQueueSend(miningConfigRequests,&next,0)!=pdTRUE){miningConfigState.store(0);management->send(503,"text/plain","Request queue busy");return;}
  management->send(202,"text/plain","Saving settings...");
}
inline void miningSettingsStatus(){
  if(!adminAccess())return;
  syncMiningConfig();
  management->send(200,"text/plain",String(miningConfigState.load()));
}
inline void saveMiningMode(){
  if(!verifiedPost())return;
  const String value=management->arg("mode");
  if(value!="dual" && value!="single"){management->send(400,"text/plain","Invalid mining mode");return;}
  miningModeRequest.store(value=="dual"?1:0);
  management->sendHeader("Location","/#overview");management->send(303,"text/plain","Mining mode requested");
}
inline void logout(){
  if(!verifiedPost())return;
  clearSession();resetNonce="";
  management->sendHeader("Set-Cookie","pepew_lan=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
  management->sendHeader("Location","/login");management->send(303,"text/plain","");
}
inline void localMessage(int code,const char *title,const char *message) {
  String h=pepewPage(title,fw.c_str());h+=F("<h2>");h+=title;h+=F("</h2><p class='notice'>");h+=message;h+=F("</p><div class='action-stack'><a class='action-button' href='/'>Return to Panel</a></div>");h+=pepewPageEnd();management->send(code,"text/html; charset=utf-8",h);
}
inline void saveDisplayMode(){
  if(!verifiedPost())return;
  if(profile=="HEADLESS"){localMessage(409,"Display disabled","Enable DEVICE TFT using USB first.");return;}
  if(resetRequested.load()||setupRequested.load()||sweepState.load()==PepewPoolSweep::RUNNING||
     displayModeRequest.load()>=0||miningConfigState.load()==1||miningConfigState.load()==2){
    localMessage(409,"Device busy","Wait for the current operation to complete.");return;
  }
  const String value=management->arg("display");
  PepewTft::Mode next;
  if(value.length()>24||strlen(value.c_str())!=value.length()||!PepewTft::parse(value.c_str(),next)){
    localMessage(400,"Invalid display profile","Choose a profile from the Display settings.");return;
  }
  if(uint8_t(next)==displayMode.load()){
    localMessage(200,"Display unchanged","The selected profile is already active.");return;
  }
  // Response first, then the Arduino loop persists the request and restarts.
  localMessage(202,"Display orientation requested","The device will restart to apply the selected display profile. Wait and reconnect to the local panel.");
  displayModeRequest.store(int8_t(next));
}
inline void timezonePage(){
  if(!adminAccess())return;
  String h=pepewPage("Clock time zone",fw.c_str());
  h+=F("<h2>Clock time zone</h2><p>Set the clock using your phone or choose a city. Seasonal rules apply where available. Fixed offsets do not adjust for daylight saving.</p><form method='post' action='/timezone'><input type='hidden' name='csrf' value='");h+=csrf;
  h+=F("'><label for='timezone'>Time zone</label><input id='timezone' name='timezone' list='zones' maxlength='64' required autocomplete='off' value='");h+=escapeHtml(timezoneName);
  h+=F("'><datalist id='zones'><option value='Europe/Moscow'><option value='Europe/London'><option value='America/New_York'><option value='Asia/Tokyo'><option value='UTC'></datalist><button type='button' class='secondary' id='phonezone'>Use phone time zone</button><button type='button' class='secondary' id='fixedzone'>Use phone UTC offset only</button><small id='tznotice' aria-live='polite'>Confirm the detected zone before saving.</small><button>Save &amp; Apply</button></form><div class='action-stack'><a class='action-button' href='/'>Cancel</a></div><script src='/timezone.js'></script>");h+=pepewPageEnd();
  management->send(200,"text/html; charset=utf-8",h);
}
inline void timezoneScript(){
  if(!adminAccess())return;
  management->send(200,"application/javascript",F(R"JS(
const el=document.getElementById('timezone'),notice=document.getElementById('tznotice');
function fixed(){const n=-new Date().getTimezoneOffset();el.value='UTC'+(n<0?'-':'+')+String(Math.floor(Math.abs(n)/60)).padStart(2,'0')+':'+String(Math.abs(n)%60).padStart(2,'0');notice.textContent='Fixed offset selected. Update it manually if the local offset changes.';}
function phone(){try{const z=Intl.DateTimeFormat().resolvedOptions().timeZone;if(!z){fixed();return;}el.value=z;notice.textContent='Suggested by this phone: '+z+'. Confirm before saving.';}catch(_){fixed();}}
document.getElementById('phonezone').onclick=phone;document.getElementById('fixedzone').onclick=fixed;
try{if(Intl.supportedValuesOf)for(const z of Intl.supportedValuesOf('timeZone')){const o=document.createElement('option');o.value=z;document.getElementById('zones').appendChild(o);}}catch(_){}
if(!el.value)phone();
)JS"));
}
inline void saveTimezone(){
  if(!verifiedPost())return;
  const String name=management->arg("timezone");char rule[96];
  if(!PepewTimezone::resolve(name.c_str(),rule,sizeof(rule))){
    localMessage(400,"Unsupported time zone","Return to Clock time zone and choose a supported city or a fixed UTC offset.");return;
  }
  Preferences p;if(!p.begin("pepew",false)){localMessage(500,"Storage error","Time zone was not saved.");return;}
  const bool saved=p.putString("timezone",name)==name.length();p.end();
  if(!saved){localMessage(500,"Storage error","Time zone was not saved.");return;}
  timezoneName=name;timezoneChanged.store(true);
  localMessage(200,"Time zone saved","The clock will apply your new time zone without restarting mining.");
}
inline void openSetup(){
  if(!verifiedPost())return;
  String h=pepewPage("Open Setup Wizard",fw.c_str());h+=F("<h2>Open Setup Wizard?</h2><p>Mining pauses. Connect to the temporary PEPEW Wi-Fi using the QR code on the display, or USB serial on a headless clock.</p><form method='post' action='/setup/confirm'><input type='hidden' name='csrf' value='");h+=csrf;h+=F("'><button>Open Setup</button></form><div class='action-stack'><a class='action-button' href='/'>Cancel</a></div>");h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void confirmSetup(){
  if(!verifiedPost())return;
  localMessage(200,"Opening Setup Wizard","Reconnect to the temporary PEPEW Wi-Fi shown on the clock. Mining will pause until setup ends.");
  setupRequested.store(true);
}
inline void resetWarning(){
  if(!verifiedPost())return;
  resetNonce="";String h=pepewPage("Factory Reset",fw.c_str());
  h+=F("<h2>Factory Reset</h2><p class='notice error'>This will permanently remove Wi-Fi, wallet, pool, worker, time zone, access password and logger mode. Firmware, device profile and OTA protection remain.</p><form method='post' action='/reset/review'><input type='hidden' name='csrf' value='");h+=csrf;h+=F("'><label class='choice'><input type='checkbox' name='understood' value='1' required> I understand that my personal settings will be removed.</label><button class='danger'>Continue</button></form><div class='action-stack'><a class='action-button' href='/'>Cancel</a></div>");h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void resetReview(){
  if(!verifiedPost())return;
  if(management->arg("understood")!="1"){localMessage(400,"Confirmation required","Return to Factory Reset and confirm the warning.");return;}
  resetNonce=randomHex();resetNonceAt=millis();
  String h=pepewPage("Confirm Factory Reset",fw.c_str());h+=F("<h2>Are you sure?</h2><p>Type RESET and confirm. Your device will restart and show the initial QR setup screen.</p><form method='post' action='/reset/confirm'><input type='hidden' name='csrf' value='");h+=csrf;h+=F("'><input type='hidden' name='nonce' value='");h+=resetNonce;h+=F("'><label>Type RESET</label><input name='confirm' required pattern='RESET' maxlength='5' autocomplete='off'><button class='danger'>Confirm Factory Reset</button></form><div class='action-stack'><a class='action-button' href='/'>Cancel</a></div>");h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void resetConfirm(){
  if(!verifiedPost())return;
  if(resetNonce.length()!=32 || millis()-resetNonceAt>120000UL || !sameSecret(management->arg("nonce"),resetNonce) || management->arg("confirm")!="RESET"){
    resetNonce="";localMessage(400,"Confirmation expired","Return to Factory Reset and repeat the confirmation.");return;
  }
  resetNonce="";localMessage(202,"Factory Reset requested","The device will erase personal settings and restart. Wait for the Smart Setup screen on the display.");
  resetRequested.store(true);
}
inline int formatSnapshotJson(const Snapshot &s,char *json,size_t capacity) {
  // All strings here are fixed firmware/profile labels or hex identifiers.
  char proofHex[289];s.proof.hex(proofHex);
  return snprintf(json,capacity,
    "{\"proof_generation\":%lu,\"proof_hex\":\"%s\",\"visit_hashes\":%llu,\"visit_jobs\":%lu,\"visit_drops\":%lu,\"visit_found\":%lu,\"visit_sent\":%lu,\"visit_stale\":%lu,\"visit_timeouts\":%lu,\"disconnect_kind\":%lu,\"reject_kind\":%lu,\"trial_session\":%lu,\"suggest_reply\":%lu,\"exposure\":%.10g,\"expected_seconds\":%.10g,\"requested_diff\":%.10g,\"applied_diff\":%.10g,\"announced_diff\":%.10g,\"suggest_observed\":%lu,"
    "\"visit_s\":%lu,\"model_hps\":%.9g,\"net_diff\":%.12g,\"nbits\":\"%08lx\",\"last_accept_s\":%lu,\"last_error\":%lu,\"reject_run\":%lu,\"retry_s\":%lu,\"rate_model\":\"%s\","
    "\"schema\":1,\"device_id\":\"%s\",\"boot_id\":\"%s\",\"firmware\":\"%s\",\"profile\":\"%s\",\"mode\":\"%s\","
    "\"sample_unix_s\":%llu,\"uptime_s\":%.3f,\"cpu_mhz\":%lu,\"local_hps\":%.5f,\"pool_mhs\":%.7f,\"foztor_180_hps\":%.5f,\"hashes\":%llu,"
    "\"found\":%lu,\"submitted\":%lu,\"accepted\":%lu,\"rejected\":%lu,\"accepted_wire_diff_sum\":%.12g,\"rejected_wire_diff_sum\":%.12g,"
    "\"stale\":%lu,\"queue_dropped\":%lu,\"queue_depth\":%lu,\"ack_timeouts\":%lu,\"unmatched_acks\":%lu,\"abandoned\":%lu,\"inflight\":%lu,"
    "\"ack_count\":%lu,\"ack_latency_sum_ms\":%llu,\"wire_diff\":%.12g,\"gap_ms\":%lu,\"pace\":\"%s\",\"rssi_dbm\":%ld,"
    "\"heap_free\":%lu,\"heap_min\":%lu,\"psram_free\":%lu,\"max_alloc\":%lu,\"reconnects\":%lu,\"wifi_reconnects\":%lu,"
    "\"notify_clean\":%lu,\"notify_keep\":%lu,\"reset_reason\":%lu,\"pool_connected\":%s,\"active\":%s,\"authorized\":%s,"
    "\"matrix_ms\":%lu,\"matrix_count\":%lu,\"tx_failures\":%lu,\"last_job_ms\":%lu,\"last_hash_ms\":%lu,\"mining_stack_free\":%lu,\"pool_window_ms\":%lu,\"benchmark_hps\":%.5f,\"reference_hps\":%.5f,\"bench_prepare_us\":%llu,\"bench_first_us\":%llu,\"bench_matrix_us\":%llu,\"bench_final_us\":%llu,\"core0_hashes\":%llu,\"core1_hashes\":%llu,\"dual_requested\":%s,\"dual_wanted\":%s,\"dual_reason\":%lu,\"dual_fallbacks\":%lu,\"core0_found\":%lu,\"core1_found\":%lu,\"core0_accepted\":%lu,\"core1_accepted\":%lu,\"core0_hps\":%.4f,\"core1_hps\":%.4f,\"late_resolved\":%lu,\"tx_lost_candidates\":%lu,\"inflight_limit\":%lu,\"queue_age_count\":%lu,\"queue_age_max_ms\":%lu,\"queue_age_sum_ms\":%llu,\"stale_clean\":%lu,\"stale_session\":%lu,\"stale_evicted\":%lu,\"stale_reused\":%lu,\"stale_invalid\":%lu,\"stale_unknown\":%lu,\"ack_min_ms\":%lu,\"ack_max_ms\":%lu,\"ack_p95_upper_ms\":%lu,\"ack_p99_upper_ms\":%lu,\"reject_stale\":%lu,\"reject_duplicate\":%lu,\"reject_low_diff\":%lu,\"reject_rate_limit\":%lu,\"reject_other\":%lu,\"disconnect_ack_silent\":%lu,\"disconnect_ack_stall\":%lu,\"disconnect_tcp\":%lu,\"disconnect_handshake\":%lu,\"disconnect_wifi\":%lu,\"rx_bytes\":%lu,\"rx_frames\":%lu,\"session_rx_bytes\":%lu,\"session_rx_frames\":%lu,\"rx_byte_age_ms\":%lu,\"rx_frame_age_ms\":%lu,\"rx_budget_hits\":%lu,\"rx_read_errors\":%lu,\"rx_partial_bytes\":%lu,\"rx_timeout_buffered\":%lu,\"rx_timeout_partial\":%lu,\"tx_frames\":%lu,\"tx_bytes\":%lu,\"tx_max_ms\":%lu,\"loop_max_gap_ms\":%lu,\"pool_loop_max_ms\":%lu,\"flush_max_ms\":%lu,\"loop_slow_count\":%lu,\"sample_missed\":%lu,\"internal_heap_free\":%lu,\"core0_matrix_ms_total\":%lu,\"core1_matrix_ms_total\":%lu,\"core0_matrix_count\":%lu,\"core1_matrix_count\":%lu,\"core0_hash_age_ms\":%lu,\"core1_hash_age_ms\":%lu,\"logger_skipped\":%lu,\"event_skipped\":%lu,\"tcp_rx_mode\":%lu,\"tcp_recv_calls\":%lu,\"tcp_recv_data\":%lu,\"tcp_recv_empty\":%lu,\"tcp_recv_interrupts\":%lu,\"tcp_recv_eof\":%lu,\"tcp_recv_errno\":%lu,\"tcp_rx_buffered\":%lu,\"active_pool\":%lu,\"pool_switches\":%lu,\"primary_found\":%lu,\"reserve_found\":%lu,\"primary_submitted\":%lu,\"reserve_submitted\":%lu,\"primary_accepted\":%lu,\"reserve_accepted\":%lu,\"primary_rejected\":%lu,\"reserve_rejected\":%lu,\"primary_stale\":%lu,\"reserve_stale\":%lu,\"primary_timeouts\":%lu,\"reserve_timeouts\":%lu,\"primary_diff\":%.12g,\"reserve_diff\":%.12g,\"pool_estimate_valid\":%s,\"endpoint_verified\":%s,\"pool_label\":\"%s\",\"pool_host\":\"%s\",\"pool_port\":%u,\"visit_id\":%lu,\"visit_accepted\":%lu,\"visit_rejected\":%lu}",
    (unsigned long)s.proof.generation,proofHex,(unsigned long long)s.visit_hashes,
    (unsigned long)s.visit_jobs,(unsigned long)s.visit_drops,(unsigned long)s.visit_found,(unsigned long)s.visit_sent,(unsigned long)s.visit_stale,(unsigned long)s.visit_timeouts,(unsigned long)s.disconnect_kind,(unsigned long)s.reject_kind,(unsigned long)s.trial_session,(unsigned long)s.suggest_reply,s.exposure,s.expected_seconds,s.requested_diff,s.applied_diff,s.announced_diff,(unsigned long)s.suggest_observed,
    (unsigned long)s.visit_s,s.model_hps,s.net_diff,(unsigned long)s.bits,(unsigned long)s.last_accept_s,
    (unsigned long)s.last_error,(unsigned long)s.reject_run,(unsigned long)s.retry_s,
    s.pool_profile==0?"edison_300s":(s.pool_profile<4?"experimental_ack":"none"),
    deviceId.c_str(),bootId.c_str(),fw.c_str(),profile.c_str(),modeName(currentMode()),(unsigned long long)s.sample_unix_s,s.uptime_s,(unsigned long)s.cpu_mhz,s.local_hps,s.pool_mhs,s.foztor_180_hps,(unsigned long long)s.hashes,
    (unsigned long)s.found,(unsigned long)s.submitted,(unsigned long)s.accepted,(unsigned long)s.rejected,s.accepted_wire_diff_sum,s.rejected_wire_diff_sum,
    (unsigned long)s.stale,(unsigned long)s.queue_dropped,(unsigned long)s.queue_depth,(unsigned long)s.ack_timeouts,(unsigned long)s.unmatched_acks,(unsigned long)s.abandoned,(unsigned long)s.inflight,
    (unsigned long)s.ack_count,(unsigned long long)s.ack_latency_sum_ms,s.wire_diff,(unsigned long)s.gap_ms,s.auto_pace?"AUTO":(s.fast?"FAST":"SAFE"),(long)s.rssi_dbm,
    (unsigned long)s.heap_free,(unsigned long)s.heap_min,(unsigned long)s.psram_free,(unsigned long)s.max_alloc,(unsigned long)s.reconnects,(unsigned long)s.wifi_reconnects,
    (unsigned long)s.notify_clean,(unsigned long)s.notify_keep,(unsigned long)s.reset_reason,s.pool_connected?"true":"false",s.active?"true":"false",s.authorized?"true":"false",
    (unsigned long)s.matrix_ms,(unsigned long)s.matrix_count,(unsigned long)s.tx_failures,(unsigned long)s.last_job_ms,(unsigned long)s.last_hash_ms,(unsigned long)s.mining_stack_free,(unsigned long)s.pool_window_ms,s.benchmark_hps,s.reference_hps,
    (unsigned long long)s.bench_prepare_us,(unsigned long long)s.bench_first_us,(unsigned long long)s.bench_matrix_us,(unsigned long long)s.bench_final_us,
    (unsigned long long)s.core0_hashes,(unsigned long long)s.core1_hashes,s.dual_requested?"true":"false",s.dual_wanted?"true":"false",
    (unsigned long)s.dual_reason,(unsigned long)s.dual_fallbacks,(unsigned long)s.core0_found,(unsigned long)s.core1_found,
    (unsigned long)s.core0_accepted,(unsigned long)s.core1_accepted,s.core0_hps,s.core1_hps,
    (unsigned long)s.late_resolved,(unsigned long)s.tx_lost_candidates,(unsigned long)s.inflight_limit,(unsigned long)s.queue_age_count,(unsigned long)s.queue_age_max_ms,(unsigned long long)s.queue_age_sum_ms,
    (unsigned long)s.stale_clean,(unsigned long)s.stale_session,(unsigned long)s.stale_evicted,(unsigned long)s.stale_reused,(unsigned long)s.stale_invalid,(unsigned long)s.stale_unknown,
    (unsigned long)s.ack_min_ms,(unsigned long)s.ack_max_ms,(unsigned long)s.ack_p95_upper_ms,(unsigned long)s.ack_p99_upper_ms,
    (unsigned long)s.reject_stale,(unsigned long)s.reject_duplicate,(unsigned long)s.reject_low_diff,(unsigned long)s.reject_rate_limit,(unsigned long)s.reject_other,
    (unsigned long)s.disconnect_ack_silent,(unsigned long)s.disconnect_ack_stall,(unsigned long)s.disconnect_tcp,(unsigned long)s.disconnect_handshake,(unsigned long)s.disconnect_wifi,
    (unsigned long)s.rx_bytes,(unsigned long)s.rx_frames,(unsigned long)s.session_rx_bytes,(unsigned long)s.session_rx_frames,(unsigned long)s.rx_byte_age_ms,(unsigned long)s.rx_frame_age_ms,(unsigned long)s.rx_budget_hits,(unsigned long)s.rx_read_errors,(unsigned long)s.rx_partial_bytes,(unsigned long)s.rx_timeout_buffered,(unsigned long)s.rx_timeout_partial,(unsigned long)s.tx_frames,(unsigned long)s.tx_bytes,(unsigned long)s.tx_max_ms,(unsigned long)s.loop_max_gap_ms,(unsigned long)s.pool_loop_max_ms,(unsigned long)s.flush_max_ms,(unsigned long)s.loop_slow_count,(unsigned long)s.sample_missed,(unsigned long)s.internal_heap_free,(unsigned long)s.core0_matrix_ms_total,(unsigned long)s.core1_matrix_ms_total,(unsigned long)s.core0_matrix_count,(unsigned long)s.core1_matrix_count,(unsigned long)s.core0_hash_age_ms,(unsigned long)s.core1_hash_age_ms,(unsigned long)s.logger_skipped,(unsigned long)s.event_skipped,
    (unsigned long)s.tcp_rx_mode,(unsigned long)s.tcp_recv_calls,(unsigned long)s.tcp_recv_data,(unsigned long)s.tcp_recv_empty,(unsigned long)s.tcp_recv_interrupts,(unsigned long)s.tcp_recv_eof,(unsigned long)s.tcp_recv_errno,(unsigned long)s.tcp_rx_buffered,(unsigned long)s.active_pool,(unsigned long)s.pool_switches,(unsigned long)s.primary_found,(unsigned long)s.reserve_found,(unsigned long)s.primary_submitted,(unsigned long)s.reserve_submitted,(unsigned long)s.primary_accepted,(unsigned long)s.reserve_accepted,(unsigned long)s.primary_rejected,(unsigned long)s.reserve_rejected,(unsigned long)s.primary_stale,(unsigned long)s.reserve_stale,(unsigned long)s.primary_timeouts,(unsigned long)s.reserve_timeouts,s.primary_diff,s.reserve_diff,s.pool_estimate_valid?"true":"false",s.endpoint_verified?"true":"false",pepewPoolLabel(s.pool_profile),s.pool_host,(unsigned)s.pool_port,(unsigned long)s.visit_id,(unsigned long)s.visit_accepted,(unsigned long)s.visit_rejected);
}

inline void sendSnapshot(WebServer &server,bool download) {
  Snapshot s={};if(xQueuePeek(snapshots,&s,0)!=pdTRUE){server.send(503,"text/plain","Snapshot not ready");return;}
  constexpr size_t cap=6656;
  char *json=(char*)heap_caps_malloc(cap,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(!json){server.send(503,"text/plain","Snapshot memory unavailable");return;}
  const int len=formatSnapshotJson(s,json,cap);
  if(len<0 || (size_t)len>=cap){heap_caps_free(json);server.send(500,"text/plain","Snapshot too large");return;}
  if(download)server.sendHeader("Content-Disposition","attachment; filename=pepew-device-statistics.json");
  server.send(200,"application/json",json);heap_caps_free(json);
}

inline const char *eventName(uint8_t kind){
  switch(kind){case EV_DNS_FAIL:return "DNS_FAIL";case EV_CONNECT_FAIL:return "CONNECT_FAIL";case EV_DIFF_JOB:return "DIFF_JOB";case EV_SUBSCRIPTION:return "SUBSCRIPTION";case EV_AUTHORIZATION:return "AUTHORIZATION";case EV_STALE:return "STALE";case EV_PARSE_FAILURE:return "PARSE_FAILURE";case EV_VISIT_END:return "VISIT_END";case EV_SUGGEST:return "SUGGEST";case EV_DIFFICULTY:return "DIFFICULTY";case EV_EXTRA:return "EXTRA";case EV_TARGET_UNKNOWN:return "TARGET_UNKNOWN";case EV_CONNECT:return "CONNECT";case EV_NOTIFY:return "NOTIFY";case EV_SUBMIT:return "SUBMIT";case EV_ACK:return "ACK";case EV_TIMEOUT:return "TIMEOUT";case EV_LATE_ACK:return "LATE_ACK";case EV_UNMATCHED_ACK:return "UNMATCHED_ACK";case EV_DISCONNECT:return "DISCONNECT";case EV_TX_LOST:return "TX_LOST";case EV_RX_FRAME:return "RX_FRAME";case EV_TX_FRAME:return "TX_FRAME";case EV_RX_STATE:return "RX_STATE";case EV_PACE:return "PACE";case EV_LOOP_SLOW:return "LOOP_SLOW";case EV_TCP_STATE:return "TCP_STATE";case EV_TCP_ERROR:return "TCP_ERROR";case EV_POOL_SWITCH:return "POOL_SWITCH";case EV_POOL_FIRST_ACK:return "POOL_FIRST_ACK";case EV_REJECT_GUARD:return "REJECT_GUARD";case EV_SESSION_RX:return "SESSION_RX";case EV_SESSION_AGE:return "SESSION_AGE";case EV_KEEPALIVE:return "KEEPALIVE";case EV_FLOW_CHECK:return "FLOW_CHECK";case EV_RX_IDLE:return "RX_IDLE";case EV_ACK_GUARD:return "ACK_GUARD";case EV_SESSION_FLOW:return "SESSION_FLOW";default:return "UNKNOWN";}
}
// Nonblocking socket writes, not NetworkClient::write retry loops. A hard
// deadline and idle deadline cover every chunk, including response headers.
class LogWriter {
  int fd_;uint32_t start_,progress_;
 public:
  uint32_t bytes=0;
  explicit LogWriter(int fd):fd_(fd),start_(millis()),progress_(start_){}
  bool write(const char *p,size_t n){
    while(n){
      const uint32_t now=millis();
      if(paused.load()||now-start_>=120000U||now-progress_>=3000U||fd_<0)return false;
      const size_t count=n>4096U?4096U:n;
      const int sent=::send(fd_,p,count,MSG_DONTWAIT);
      if(sent>0){p+=sent;n-=sent;bytes+=sent;progress_=millis();}
      else if(sent<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR)return false;
      // Always allow the idle task and secondary mining worker to run.
      vTaskDelay(1);
    }
    return true;
  }
  bool chunk(const char *p,size_t n){
    char header[24];const int k=snprintf(header,sizeof(header),"%x\r\n",(unsigned)n);
    return k>0&&size_t(k)<sizeof(header)&&write(header,k)&&write(p,n)&&write("\r\n",2);
  }
  bool finish(){return write("0\r\n\r\n",5);}
};
inline void serveUnifiedLog(){
  if(!adminAccess())return;
  if(!historyLock){management->send(503,"text/plain","History unavailable");return;}
  const bool plain=management->uri()=="/logs.txt";
  // Formatting/batching storage lives in PSRAM, never on the LAN task stack.
  constexpr size_t RECORD=6656,BATCH=12288;
  char *mem=(char*)heap_caps_malloc(RECORD+BATCH,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(!mem){management->send(503,"text/plain","Not enough PSRAM for export");return;}
  char *record=mem,*batch=mem+RECORD;
  PepewHistory<Snapshot>::Range hr={};PepewHistory<StratumEvent>::Range er={},cr={};PepewHistory<TraceRecord>::Range tr={};
  Snapshot current={};const bool haveCurrent=xQueuePeek(snapshots,&current,0)==pdTRUE;
  xSemaphoreTake(historyLock,portMAX_DELAY);
  const bool hp=history.pin(hr),ep=stratumEvents.pin(er),cp=criticalEvents.pin(cr),tp=wireTrace.pin(tr);
  const size_t hc=history.capacity(),ec=stratumEvents.capacity(),tc=wireTrace.capacity(),cc=criticalEvents.capacity();
  xSemaphoreGive(historyLock);
  exporting.store(true);
  ++exportsStarted;markExport(1,0,0);
  LogWriter out(management->client().fd());size_t used=0;uint32_t rows=0,hs=0,es=0;
  const char *headers=plain?
    "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Disposition: attachment; filename=pepew-log.txt\r\n":
    "HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\nContent-Disposition: attachment; filename=pepew-log.ndjson\r\n";
  const char *common="Transfer-Encoding: chunked\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\n\r\n";
  bool ok=out.write(headers,strlen(headers))&&out.write(common,strlen(common));
  auto flush=[&](){if(!ok)return false;if(!used)return true;ok=out.chunk(batch,used);used=0;markExport(2,rows,out.bytes);return ok;};
  auto append=[&](char *p,size_t n){
    if(plain)n=pepewFlatLog(p,n);
    if(!ok||n+1>BATCH)return false;
    if(used+n+1>BATCH&&!flush())return false;
    memcpy(batch+used,p,n);used+=n;batch[used++]='\n';++rows;
    if((rows&7U)==0)vTaskDelay(2);
    return true;
  };
  auto addSnapshot=[&](const Snapshot &s,const char *type){
    const int prefix=snprintf(record,RECORD,"{\"type\":\"%s\",\"data\":",type);
    if(prefix<=0||size_t(prefix)>=RECORD-2)return false;
    const int n=formatSnapshotJson(s,record+prefix,RECORD-prefix-2);
    if(n<=0||size_t(n)>=RECORD-prefix-2)return false;
    record[prefix+n]='}';record[prefix+n+1]=0;return append(record,prefix+n+1);
  };
  int n=snprintf(record,RECORD,"{\"type\":\"meta\",\"schema\":2,\"firmware\":\"%s\",\"boot_id\":\"%s\",\"history_first\":%llu,\"history_end\":%llu,\"events_first\":%llu,\"events_end\":%llu,\"history_capacity\":%u,\"event_capacity\":%u,\"sample_skips\":%u,\"event_skips\":%u,\"reset_reason\":%u,\"prior_export_phase\":%u,\"prior_export_rows\":%u,\"prior_export_bytes\":%u,\"prior_export_uptime_ms\":%u,\"prior_export_stack_free\":%u,\"exports_started\":%u,\"exports_completed\":%u,\"exports_aborted\":%u,\"history_reallocations\":%u,\"history_explicit_clears\":%u,\"history_mode_changes\":%u,\"history_last_reset_ms\":%u}",fw.c_str(),bootId.c_str(),(unsigned long long)hr.first,(unsigned long long)hr.end,(unsigned long long)er.first,(unsigned long long)er.end,(unsigned)hc,(unsigned)ec,(unsigned)historySkipped.load(),(unsigned)eventSkipped.load(),(unsigned)esp_reset_reason(),(unsigned)previousExport.phase,(unsigned)previousExport.rows,(unsigned)previousExport.bytes,(unsigned)previousExport.uptime,(unsigned)previousExport.stack,(unsigned)exportsStarted,(unsigned)exportsCompleted,(unsigned)exportsAborted,(unsigned)historyReallocations,(unsigned)historyExplicitClears,(unsigned)historyModeChanges,(unsigned)historyLastResetMs);
  ok=ok&&n>0&&size_t(n)<RECORD&&append(record,n);
  n=snprintf(record,RECORD,"{\"type\":\"trace_meta\",\"trace_capacity\":%u,\"critical_capacity\":%u,\"trace_first\":%llu,\"trace_end\":%llu,\"critical_first\":%llu,\"critical_end\":%llu,\"trace_skipped\":%u,\"trace_truncated\":%u,\"trace_overwritten\":%u,\"critical_skipped\":%u,\"critical_overwritten\":%u}",(unsigned)tc,(unsigned)cc,(unsigned long long)tr.first,(unsigned long long)tr.end,(unsigned long long)cr.first,(unsigned long long)cr.end,(unsigned)traceSkipped.load(),(unsigned)traceTruncated.load(),(unsigned)traceOverwritten.load(),(unsigned)criticalSkipped.load(),(unsigned)criticalOverwritten.load());
  ok=ok&&n>0&&size_t(n)<RECORD&&append(record,n);
  if(ok&&haveCurrent)ok=addSnapshot(current,"snapshot");
  PepewPoolSweepReport report={};
  if(ok&&sweepReports&&xQueuePeek(sweepReports,&report,0)==pdTRUE&&report.state){
    for(const auto &row:report.rows){
      if(!row.finished)continue;
      // No pool-side credit assertion is possible without independent evidence.
      const char *result=row.accepted?"ACK_OBSERVED_CREDIT_UNVERIFIED":(row.sent?"NO_ACK_INVESTIGATE":(row.found?"FOUND_NOT_SENT":(row.jobs==0?"NO_JOBS":(row.hashes==0?"NO_HASHES":(row.exposure<3?"INSUFFICIENT_EXPOSURE":"NO_CANDIDATE_INVESTIGATE")))));
      n=snprintf(record,RECORD,"{\"type\":\"compatibility_test\",\"state\":%u,\"pool\":\"%s\",\"duration_s\":%lu,\"difficulty\":%.12g,\"hashes\":%llu,\"exposure\":%.12g,\"zero_share_probability\":%.12g,\"any_share_probability\":%.12g,\"jobs\":%lu,\"found\":%lu,\"sent\":%lu,\"accepted\":%lu,\"rejected\":%lu,\"stale\":%lu,\"timeouts\":%lu,\"drops\":%lu,\"result\":\"%s\"}",(unsigned)report.state,pepewPoolLabel(row.profile),(unsigned long)row.duration_s,row.difficulty,(unsigned long long)row.hashes,row.exposure,exp(-row.exposure),-expm1(-row.exposure),(unsigned long)row.jobs,(unsigned long)row.found,(unsigned long)row.sent,(unsigned long)row.accepted,(unsigned long)row.rejected,(unsigned long)row.stale,(unsigned long)row.timeouts,(unsigned long)row.drops,result);
      ok=n>0&&size_t(n)<RECORD&&append(record,n);if(!ok)break;
      n=snprintf(record,RECORD,"{\"type\":\"shadow_validation\",\"pool\":\"%s\",\"core0_checks\":%lu,\"core1_checks\":%lu,\"core0_mismatches\":%lu,\"core1_mismatches\":%lu}",pepewPoolLabel(row.profile),(unsigned long)row.shadowChecks[0],(unsigned long)row.shadowChecks[1],(unsigned long)row.shadowMismatches[0],(unsigned long)row.shadowMismatches[1]);
      ok=n>0&&size_t(n)<RECORD&&append(record,n);if(!ok)break;
      n=snprintf(record,RECORD,"{\"type\":\"virtual_difficulty\",\"pool\":\"%s\",\"hashes\":%llu,\"hits_8bit\":%llu,\"hits_12bit\":%llu,\"hits_16bit\":%llu,\"expected_8bit_uniform\":%.9g,\"expected_12bit_uniform\":%.9g,\"expected_16bit_uniform\":%.9g}",pepewPoolLabel(row.profile),(unsigned long long)row.hashes,(unsigned long long)row.virtualHits[0],(unsigned long long)row.virtualHits[1],(unsigned long long)row.virtualHits[2],double(row.hashes)/256.0,double(row.hashes)/4096.0,double(row.hashes)/65536.0);
      ok=n>0&&size_t(n)<RECORD&&append(record,n);if(!ok)break;
      if(row.best.generation){
        char proof[289];row.best.hex(proof);
        n=snprintf(record,RECORD,"{\"type\":\"pool_best_hash_proof\",\"pool\":\"%s\",\"generation\":%lu,\"header_digest_target\":\"%s\"}",pepewPoolLabel(row.profile),(unsigned long)row.best.generation,proof);
        ok=n>0&&size_t(n)<RECORD&&append(record,n);if(!ok)break;
      }
    }
  }
  for(uint64_t seq=hr.first;ok&&hp&&seq<hr.end;++seq){
    Snapshot s={};xSemaphoreTake(historyLock,portMAX_DELAY);const bool found=history.read(seq,s);xSemaphoreGive(historyLock);
    ok=!paused.load()&&found&&addSnapshot(s,"sample");if(ok)++hs;
  }
  auto addEvent=[&](const StratumEvent &e,const char *type){
    const int n=snprintf(record,RECORD,"{\"type\":\"%s\",\"uptime_ms\":%llu,\"event\":\"%s\",\"request_id\":%lu,\"generation\":%lu,\"value\":%lu,\"wire_diff\":%.12g,\"core\":%u,\"detail\":%u,\"session\":%lu,\"sequence\":%lu,\"aux1\":%lu,\"aux2\":%lu,\"pool\":%u,\"pool_label\":\"%s\",\"pool_port\":%u,\"visit_id\":%lu,\"trace_id\":%lu}",type,(unsigned long long)e.uptime_ms,eventName(e.kind),(unsigned long)e.request_id,(unsigned long)e.generation,(unsigned long)e.value,e.wire_diff,(unsigned)e.core,(unsigned)e.detail,(unsigned long)e.session,(unsigned long)e.sequence,(unsigned long)e.aux1,(unsigned long)e.aux2,(unsigned)e.pool,pepewPoolLabel(e.profile_id),(unsigned)e.port,(unsigned long)e.visit_id,(unsigned long)e.trace_id);
    return n>0&&size_t(n)<RECORD&&append(record,n);
  };
  for(uint64_t seq=er.first;ok&&ep&&seq<er.end;++seq){
    StratumEvent e={};xSemaphoreTake(historyLock,portMAX_DELAY);const bool found=stratumEvents.read(seq,e);xSemaphoreGive(historyLock);
    ok=!paused.load()&&found&&addEvent(e,"event");if(ok)++es;
  }
  uint32_t cs=0,ts=0;
  for(uint64_t seq=cr.first;ok&&cp&&seq<cr.end;++seq){
    StratumEvent e={};xSemaphoreTake(historyLock,portMAX_DELAY);const bool found=criticalEvents.read(seq,e);xSemaphoreGive(historyLock);
    ok=!paused.load()&&found&&addEvent(e,"critical");if(ok)++cs;
  }
  for(uint64_t seq=tr.first;ok&&tp&&seq<tr.end;++seq){
    TraceRecord t={};xSemaphoreTake(historyLock,portMAX_DELAY);const bool found=wireTrace.read(seq,t);xSemaphoreGive(historyLock);
    n=snprintf(record,RECORD,"{\"type\":\"trace\",\"uptime_ms\":%llu,\"sequence\":%lu,\"session\":%lu,\"visit_id\":%lu,\"generation\":%lu,\"trace_id\":%lu,\"pool_label\":\"%s\",\"direction\":\"%s\",\"bytes\":%lu,\"truncated\":%s,\"shape\":\"%s\"}",(unsigned long long)t.uptime_ms,(unsigned long)t.sequence,(unsigned long)t.session,(unsigned long)t.visit,(unsigned long)t.generation,(unsigned long)t.trace_id,pepewPoolLabel(t.profile),t.direction==0?"RX":t.direction==1?"TX":t.direction==2?"JOB_HEADER_TARGET":"CANDIDATE_PROOF",(unsigned long)t.bytes,t.truncated?"true":"false",t.shape);
    ok=!paused.load()&&found&&n>0&&size_t(n)<RECORD&&append(record,n);if(ok)++ts;
  }
  xSemaphoreTake(historyLock,portMAX_DELAY);if(hp)history.unpin();if(ep)stratumEvents.unpin();if(cp)criticalEvents.unpin();if(tp)wireTrace.unpin();xSemaphoreGive(historyLock);
  n=snprintf(record,RECORD,"{\"type\":\"end\",\"complete\":true,\"samples\":%u,\"events\":%u,\"critical\":%u,\"trace\":%u,\"sample_skips\":%u,\"event_skips\":%u,\"trace_skips\":%u,\"lan_stack_free\":%u}",(unsigned)hs,(unsigned)es,(unsigned)cs,(unsigned)ts,(unsigned)historySkipped.load(),(unsigned)eventSkipped.load(),(unsigned)traceSkipped.load(),(unsigned)uxTaskGetStackHighWaterMark(nullptr));
  ok=ok&&n>0&&size_t(n)<RECORD&&append(record,n)&&flush()&&out.finish();
  if(ok)++exportsCompleted;else ++exportsAborted;
  markExport(ok?3:4,rows,out.bytes);
  exporting.store(false);
  heap_caps_free(mem);management->client().stop();
}
inline void reviewClearHistory(){
  if(!verifiedPost())return;
  String h=pepewPage("Clear History",fw.c_str());
  h+=F("<section><h2>Clear History?</h2><p class='notice error'>Delete all recorded samples and Stratum events from RAM. Mining and lifetime counters are not reset.</p><div class='action-stack'><form method='post' action='/history/clear'><input type='hidden' name='csrf' value='");h+=csrf;
  h+=F("'><label class='choice'><input type='checkbox' name='confirm' value='1' required> I understand that recorded history will be deleted.</label><button class='action-button danger'>Confirm Clear History</button></form><a class='action-button' href='/#diagnostics'>Cancel</a></div></section>");
  h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void clearHistory(){
  if(!verifiedPost())return;
  if(management->arg("confirm")!="1"){management->send(400,"text/plain","Confirmation required");return;}
  if(historyLock){xSemaphoreTake(historyLock,portMAX_DELAY);++historyExplicitClears;historyLastResetMs=millis();history.clear();stratumEvents.clear();wireTrace.clear();criticalEvents.clear();historySkipped.store(0);eventSkipped.store(0);traceSkipped.store(0);traceTruncated.store(0);traceOverwritten.store(0);criticalSkipped.store(0);criticalOverwritten.store(0);xSemaphoreGive(historyLock);}
  management->sendHeader("Location","/#diagnostics");management->send(303,"text/plain","History cleared");
}
inline void serveAdminSnapshot(){
  if(!adminAccess())return;
  // Manual attachment and live UI polling have independent 1s rate limits.
  static uint32_t last[2]={};static bool seen[2]={};const uint32_t now=millis();
  const unsigned kind=management->arg("download")=="1"?1U:0U;
  if(seen[kind] && now-last[kind]<1000U){management->send(429,"text/plain","Rate limited");return;}last[kind]=now;seen[kind]=true;
  sendSnapshot(*management,management->arg("download")=="1");
}
inline void panelScript(){
  if(!adminAccess())return;
  management->send(200,"application/javascript",FPSTR(PEPEW_PANEL_JS));
}
inline void closeServer(WebServer *&server) {
  if(server){if(server==management)clearSession();server->stop();delete server;server=nullptr;}
}
inline void task(void*) {
  const char *keys[]={"Cookie"};
  for(;;) {
    if(paused.load()) {
      const uint32_t epoch=pauseEpoch.load();
      closeServer(management);acknowledgedEpoch.store(epoch);
      vTaskDelay(pdMS_TO_TICKS(100));continue;
    }
    if(traceTimed&&int32_t(millis()-traceDeadline)>=0){traceTimed=false;++historyModeChanges;mode.store(DEBUG);}
    ensureTrace();ensureHistory();
    if(WiFi.getMode()!=WIFI_STA || WiFi.status()!=WL_CONNECTED || !privateAddress(WiFi.localIP())) {
      closeServer(management);vTaskDelay(pdMS_TO_TICKS(100));continue;
    }
    if(!management){
      management=new(std::nothrow) WebServer(80);
      if(management){management->collectHeaders(keys,1);management->on("/",HTTP_GET,serveHome);management->on("/login",HTTP_GET,loginPage);management->on("/login",HTTP_POST,loginSubmit);management->on("/login.js",HTTP_GET,loginScript);management->on("/logout",HTTP_POST,logout);management->on("/miner-mode",HTTP_POST,saveMiningMode);management->on("/display-mode",HTTP_POST,saveDisplayMode);management->on("/trial",HTTP_POST,requestTrial);management->on("/pool-sweep",HTTP_POST,requestSweep);management->on("/mining-settings",HTTP_POST,saveMiningSettings);management->on("/mining-settings/status",HTTP_GET,miningSettingsStatus);management->on("/snapshot.json",HTTP_GET,serveAdminSnapshot);management->on("/logs.ndjson",HTTP_GET,serveUnifiedLog);management->on("/logs.txt",HTTP_GET,serveUnifiedLog);management->on("/history/clear/review",HTTP_POST,reviewClearHistory);management->on("/history/clear",HTTP_POST,clearHistory);management->on("/panel.js",HTTP_GET,panelScript);management->on("/diagnostics",HTTP_POST,saveMode);management->on("/timezone",HTTP_GET,timezonePage);management->on("/timezone",HTTP_POST,saveTimezone);management->on("/timezone.js",HTTP_GET,timezoneScript);management->on("/setup",HTTP_POST,openSetup);management->on("/setup/confirm",HTTP_POST,confirmSetup);management->on("/reset",HTTP_POST,resetWarning);management->on("/reset/review",HTTP_POST,resetReview);management->on("/reset/confirm",HTTP_POST,resetConfirm);management->begin();}
    }
    if(sessionToken.length() && (millis()-sessionSeen>=1800000U || millis()-sessionBorn>=28800000U)){sessionToken="";csrf="";}
    if(management)management->handleClient();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
inline void begin(const char *version,const char *deviceProfile,const String &ssid,const String &poolHost,uint16_t port,const String &wallet,const String &worker,const String &zone) {
  if(!loadCredentials(adminPassword))return;
  migrateOwnerRecord(adminPassword);
  Preferences p;if(!p.begin("pepewlan",true))return;
  const uint8_t saved=p.getUChar("mode",OFF);p.end();
  if(exportMark.magic==0x50455738U && esp_reset_reason()!=ESP_RST_POWERON){previousExport={exportMark.magic,exportMark.phase,exportMark.rows,exportMark.bytes,exportMark.uptime,exportMark.stack};}
  exportMark.magic=0;
  fw=version;profile=deviceProfile;networkName=ssid;poolName=poolHost;stratumPort=port;walletAddress=wallet;workerName=worker;timezoneName=zone;
  char id[17];snprintf(id,sizeof(id),"%012llx",(unsigned long long)ESP.getEfuseMac());deviceId=id;bootId=randomHex();csrf=randomHex();
  snapshots=xQueueCreate(1,sizeof(Snapshot));if(!snapshots)return;
  miningConfigRequests=xQueueCreate(1,sizeof(PepewMiningConfig));
  sweepReports=xQueueCreate(1,sizeof(PepewPoolSweepReport));
  historyLock=xSemaphoreCreateMutex(); // failure disables history, not LAN or mining
  mode.store(saved<=TRACE?saved:OFF);
  started.store(true);
  if(xTaskCreatePinnedToCore(task,"lan_diag",12288,nullptr,1,nullptr,0)!=pdPASS){
    started.store(false);vQueueDelete(snapshots);snapshots=nullptr;
    if(miningConfigRequests){vQueueDelete(miningConfigRequests);miningConfigRequests=nullptr;}
    if(sweepReports){vQueueDelete(sweepReports);sweepReports=nullptr;}
    if(historyLock){vSemaphoreDelete(historyLock);historyLock=nullptr;}
  }
}
} // namespace LanDiagnostics
