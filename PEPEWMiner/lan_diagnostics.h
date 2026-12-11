#pragma once
// Local-only, opt-in diagnostics. No network request is handled on the mining core.
// The Arduino loop publishes a POD snapshot; HTTP task owns its servers and NVS.
#include <Arduino.h>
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
#include "pepew_history.h"
#include <atomic>
#include <new>
#include "network_guard.h"
#include "web_theme.h"
#include "web_panel.h"
#include "web_login.h"
#include "lan_auth_crypto.h"
#include "lan_owner_record.h"
#include "pepew_timezone.h"

namespace LanDiagnostics {
enum Mode : uint8_t { OFF=0, ECO=1, NORMAL=2, DEBUG=3 };
struct Snapshot {
  double uptime_s, local_hps, pool_mhs, accepted_wire_diff_sum, rejected_wire_diff_sum, wire_diff;
  uint64_t hashes, ack_latency_sum_ms, sample_unix_s;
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
  int32_t rssi_dbm;
  bool pool_connected, fast, auto_pace, active, authorized;
};
static QueueHandle_t snapshots=nullptr;
static SemaphoreHandle_t historyLock=nullptr;
static PepewHistory<Snapshot> history;
enum EventKind : uint8_t {EV_CONNECT=1,EV_NOTIFY,EV_SUBMIT,EV_ACK,EV_TIMEOUT,EV_LATE_ACK,EV_UNMATCHED_ACK,EV_DISCONNECT,EV_TX_LOST,EV_RX_FRAME,EV_TX_FRAME,EV_RX_STATE,EV_PACE,EV_LOOP_SLOW};
enum DisconnectKind : uint8_t {DISC_OTHER=0,DISC_ACK_SILENT,DISC_ACK_STALL,DISC_TCP,DISC_HANDSHAKE,DISC_WIFI,DISC_SETUP,DISC_OTA,DISC_RESET,DISC_PROTOCOL};
struct StratumEvent {
  uint64_t uptime_ms;
  double wire_diff;
  uint32_t request_id,generation,value,session,sequence,aux1,aux2;
  uint8_t kind,core,detail;
};
static PepewHistory<StratumEvent> stratumEvents;
static std::atomic<uint32_t> eventSkipped{0};
static uint32_t eventSession=0,eventSequence=0;
static uint8_t historyMode=OFF;
static uint32_t lastHistoryAllocation=0;
static bool historyAllocationTried=false;
static std::atomic<uint32_t> historySkipped{0};
static std::atomic<uint8_t> mode{OFF};
static std::atomic<int8_t> miningModeRequest{-1};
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
static WebServer *management=nullptr;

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
  switch(m) {case ECO:return "ECO";case NORMAL:return "NORMAL";case DEBUG:return "DEBUG";default:return "OFF";}
}
inline uint32_t intervalMs(uint8_t m) {
  switch(m) {case ECO:return 60000;case DEBUG:return 1000;default:return 10000;}
}
inline bool configured() {return started.load();}
inline uint8_t currentMode() {return mode.load();}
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
  const uint8_t m=mode.load();
  if(m==OFF||paused.load()||(m==ECO&&!ecoDue))return;
  if(!historyLock||xSemaphoreTake(historyLock,0)!=pdTRUE){historySkipped.fetch_add(1);return;}
  if(historyMode!=m||!history.append(s))historySkipped.fetch_add(1);
  xSemaphoreGive(historyLock);
}
// Network-loop events only. No raw job ID, wallet, IP, nonce or password.
inline void recordEvent(uint8_t kind,uint32_t id,uint32_t generation,uint32_t value,double diff,uint8_t core,uint8_t detail,uint32_t aux1=0,uint32_t aux2=0){
  if(kind==EV_CONNECT)eventSession=value;
  const uint8_t m=mode.load();
  if(!started.load()||m==OFF||paused.load())return;
  if(m==ECO && (kind==EV_SUBMIT || (kind==EV_ACK&&detail==0)||kind==EV_RX_FRAME||kind==EV_TX_FRAME))return;
  const uint32_t seq=++eventSequence;
  if(!historyLock||xSemaphoreTake(historyLock,0)!=pdTRUE){eventSkipped.fetch_add(1);return;}
  StratumEvent e={uint64_t(esp_timer_get_time()/1000),diff,id,generation,value,eventSession,seq,aux1,aux2,kind,core,detail};
  if(historyMode!=m||!stratumEvents.append(e))eventSkipped.fetch_add(1);
  xSemaphoreGive(historyLock);
}
// LAN task owns allocation. Keep at least 1 MiB PSRAM available to other
// subsystems and cap both rings to 5 MiB. Never allocate history in internal RAM.
inline void ensureHistory(){
  if(!historyLock)return;
  const uint8_t desired=mode.load();const uint32_t now=millis();
  if(historyMode==desired&&(desired==OFF||history.capacity()||stratumEvents.capacity()))return;
  const bool changed=historyMode!=desired;
  if(!changed&&historyAllocationTried&&now-lastHistoryAllocation<60000UL)return;
  lastHistoryAllocation=now;historyAllocationTried=true;
  xSemaphoreTake(historyLock,portMAX_DELAY);
  void *old=history.memory(),*oldEvents=stratumEvents.memory();history.attach(nullptr,0);stratumEvents.attach(nullptr,0);historyMode=desired;
  if(changed){historySkipped.store(0);eventSkipped.store(0);}
  xSemaphoreGive(historyLock);
  if(old)heap_caps_free(old);
  if(oldEvents)heap_caps_free(oldEvents);
  if(desired==OFF)return;
  const size_t reserve=1024U*1024U,capBytes=5U*1024U*1024U;
  // Bounded events: ECO important events only; NORMAL/DEBUG record full flow.
  size_t eventCount=desired==ECO?2048U:(desired==DEBUG?32768U:16384U);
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
  size_t count=0,capacity=0,eventCount=0,eventCapacity=0;double seconds=0;
  if(historyLock){
    Snapshot first={},last={};
    xSemaphoreTake(historyLock,portMAX_DELAY);
    count=history.count();capacity=history.capacity();eventCount=stratumEvents.count();eventCapacity=stratumEvents.capacity();const auto r=history.range();
    if(count&&history.read(r.first,first)&&history.read(r.end-1,last))seconds=last.uptime_s-first.uptime_s;
    xSemaphoreGive(historyLock);
  }
  html+=F("<h3>Built-in Data Logger</h3><dl><dt>History samples</dt><dd>");
  html+=String((unsigned long)count);html+=" / ";html+=String((unsigned long)capacity);
  html+=F("</dd><dt>Recorded span (minutes)</dt><dd>");html+=String(seconds/60.0,1);
  html+=F("</dd><dt>Allocated PSRAM (KiB)</dt><dd>");html+=String((unsigned long)((capacity*sizeof(Snapshot)+eventCapacity*sizeof(StratumEvent))/1024U));
  html+=F("</dd><dt>Skipped samples</dt><dd>");html+=String((unsigned long)historySkipped.load());
  html+=F("</dd><dt>Stratum events</dt><dd>");html+=String((unsigned long)eventCount);html+=" / ";html+=String((unsigned long)eventCapacity);
  html+=F("</dd><dt>Skipped events</dt><dd>");html+=String((unsigned long)eventSkipped.load());
  html+=F("</dd></dl><small>RAM only. Restart, mode change or OFF clears history. Capacity depends on free PSRAM. Long downloads may temporarily skip samples instead of overwriting pinned data.</small><h3>Download statistics</h3><div class='action-stack'><a class='action-button download' href='/history.csv' download='pepew-history.csv'>Download History (CSV)</a><a class='action-button download' href='/history.jsonl' download='pepew-history.jsonl'>Download History (JSONL)</a><a class='action-button download' href='/stratum-events.csv' download='pepew-stratum-events.csv'>Download Stratum Log (CSV)</a><a class='action-button download' href='/snapshot.json?download=1' download='pepew-device-statistics.json'>Download Device Statistics (JSON)</a></div><div class='action-stack separated'><form method='post' action='/history/clear/review'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='action-button danger'>Clear History</button></form></div>");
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
inline void serveHome() {
  if(!adminAccess())return;
  Snapshot s={};const bool ready=xQueuePeek(snapshots,&s,0)==pdTRUE;
  String html;html.reserve(3600);
  html=pepewPage("PEPEW Clock Local Access",fw.c_str());
  html+=F("<p class='sub'>Local Access</p><nav aria-label='Sections'><a href='#overview' aria-current='location'>Overview</a><a href='#settings'>Settings</a><a href='#diagnostics'>Monitoring</a><a href='#system'>System</a></nav><section id='overview'><h2>Overview</h2>");
  html+=F("<div class='overview-rates'><div><small>Pool estimate</small><strong id='poolrate'>");
  if(ready){html+=String(s.pool_mhs,3);html+=" MH/s";}else html+="--";
  html+=F("</strong></div><div><small>Physical rate</small><strong id='physicalrate'>");
  if(ready){html+=String(s.local_hps,2);html+=" H/s";}else html+="--";
  html+=F("</strong></div></div><dl class='overview-rows'><dt>Status</dt><dd id='connected' data-state='");
  html+=(ready&&s.pool_connected&&s.authorized&&s.active?"running":"waiting");
  html+=F("'>");
  html+=(ready?(s.pool_connected?(s.authorized&&s.active?"Mining":"Waiting for work"):"Disconnected"):"--");
  html+=F("</dd><dt>Accepted / Rejected</dt><dd id='shares'>");
  if(ready){html+=String(s.accepted);html+=" / ";html+=String(s.rejected);}else html+="--";
  html+=F("</dd><dt>Mining mode</dt><dd id='core-mode'>");
  html+=(ready?(s.dual_requested?"Dual core":"Single core"):"--");
  html+=F("</dd><dt>Uptime</dt><dd id='uptime'>");
  if(ready){const uint64_t seconds=uint64_t(s.uptime_s);html+=String((unsigned long)(seconds/86400));html+="d ";html+=String((unsigned long)((seconds/3600)%24));html+="h ";html+=String((unsigned long)((seconds/60)%60));html+="m";}else html+="--";
  html+=F("</dd></dl><small id='live-status' role='status'>Snapshot</small><div class='action-stack'><a class='action-button' href='#diagnostics'>Download Logs</a></div><script src='/panel.js' defer></script>");
  html+=F("</section><section id='settings'><h2>Settings</h2><dl><dt>Wi-Fi</dt><dd>");
  html+=escapeHtml(networkName);html+=F("</dd><dt>Wallet</dt><dd>");html+=escapeHtml(walletAddress);
  html+=F("</dd><dt>Pool</dt><dd>");html+=escapeHtml(poolName);html+=":";html+=String(stratumPort);
  html+=F("</dd><dt>Worker</dt><dd>");html+=escapeHtml(workerName);html+=F("</dd><dt>Clock time zone</dt><dd>");html+=escapeHtml(timezoneName.length()?timezoneName:String("Europe/Moscow (legacy default)"));html+=F("</dd></dl><form method='post' action='/miner-mode'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><fieldset class='compact-mode'><legend>Mining mode</legend><div class='mode-grid'><button type='submit' class='action-button' name='mode' value='dual' id='mode-dual'>Dual (auto)</button><button type='submit' class='action-button' name='mode' value='single' id='mode-single'>Single</button></div><small>Single is saved across restarts.</small></fieldset></form><div class='action-stack'><a class='action-button' href='/timezone'>Change Time Zone</a><small>Open the setup wizard to change Wi-Fi, wallet or pool.</small><form method='post' action='/setup'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='action-button'>Open Setup Wizard</button></form></div></section><section id='diagnostics'><h2>Monitoring</h2><p>Current mode: <strong>");
  const uint8_t current=mode.load();html+=modeName(current);
  html+=F("</strong></p><form method='post' action='/diagnostics'><input type='hidden' name='csrf' value='");html+=csrf;
  html+=F("'><fieldset><legend>Data Logger mode</legend>");
  const char *labels[]={"OFF - disabled","ECO - 60 seconds / up to 7 days","NORMAL - 10 seconds / up to 24 hours","DEBUG - 1 second / up to 1 hour"};
  for(uint8_t i=0;i<4;i++){html+=F("<label class='choice'><input type='radio' name='mode' value='");html+=String(i);html+="'";if(current==i)html+=" checked";html+="> ";html+=labels[i];html+="</label>";}
  html+=F("</fieldset><button type='submit'>Save &amp; Apply</button></form><small>Applies without restarting mining. HTTP on trusted LAN only; never forward ports.</small>");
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
  if(val.length()!=1 || val[0]<'0' || val[0]>'3'){management->send(400,"text/plain","Invalid mode");return;}
  const uint8_t next=(uint8_t)(val[0]-'0');
  if(next!=mode.load()){
    Preferences p;
    if(!p.begin("pepewlan",false)){management->send(500,"text/plain","NVS unavailable");return;}
    const bool saved=p.putUChar("mode",next)==sizeof(uint8_t);p.end();
    if(!saved){management->send(500,"text/plain","NVS write failed");return;}
    mode.store(next);
  }
  management->sendHeader("Location","/#diagnostics");management->send(303,"text/plain","Saved");
}
inline bool verifiedPost() {
  if(!adminAccess())return false;
  if(!sameSecret(management->arg("csrf"),csrf)){management->send(403,"text/plain","Invalid CSRF token");return false;}
  return true;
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
  return snprintf(json,capacity,
    "{\"schema\":1,\"device_id\":\"%s\",\"boot_id\":\"%s\",\"firmware\":\"%s\",\"profile\":\"%s\",\"mode\":\"%s\","
    "\"sample_unix_s\":%llu,\"uptime_s\":%.3f,\"cpu_mhz\":%lu,\"local_hps\":%.5f,\"pool_mhs\":%.7f,\"hashes\":%llu,"
    "\"found\":%lu,\"submitted\":%lu,\"accepted\":%lu,\"rejected\":%lu,\"accepted_wire_diff_sum\":%.12g,\"rejected_wire_diff_sum\":%.12g,"
    "\"stale\":%lu,\"queue_dropped\":%lu,\"queue_depth\":%lu,\"ack_timeouts\":%lu,\"unmatched_acks\":%lu,\"abandoned\":%lu,\"inflight\":%lu,"
    "\"ack_count\":%lu,\"ack_latency_sum_ms\":%llu,\"wire_diff\":%.12g,\"gap_ms\":%lu,\"pace\":\"%s\",\"rssi_dbm\":%ld,"
    "\"heap_free\":%lu,\"heap_min\":%lu,\"psram_free\":%lu,\"max_alloc\":%lu,\"reconnects\":%lu,\"wifi_reconnects\":%lu,"
    "\"notify_clean\":%lu,\"notify_keep\":%lu,\"reset_reason\":%lu,\"pool_connected\":%s,\"active\":%s,\"authorized\":%s,"
    "\"matrix_ms\":%lu,\"matrix_count\":%lu,\"tx_failures\":%lu,\"last_job_ms\":%lu,\"last_hash_ms\":%lu,\"mining_stack_free\":%lu,\"pool_window_ms\":%lu,\"benchmark_hps\":%.5f,\"reference_hps\":%.5f,\"bench_prepare_us\":%llu,\"bench_first_us\":%llu,\"bench_matrix_us\":%llu,\"bench_final_us\":%llu,\"core0_hashes\":%llu,\"core1_hashes\":%llu,\"dual_requested\":%s,\"dual_wanted\":%s,\"dual_reason\":%lu,\"dual_fallbacks\":%lu,\"core0_found\":%lu,\"core1_found\":%lu,\"core0_accepted\":%lu,\"core1_accepted\":%lu,\"core0_hps\":%.4f,\"core1_hps\":%.4f,\"late_resolved\":%lu,\"tx_lost_candidates\":%lu,\"inflight_limit\":%lu,\"queue_age_count\":%lu,\"queue_age_max_ms\":%lu,\"queue_age_sum_ms\":%llu,\"stale_clean\":%lu,\"stale_session\":%lu,\"stale_evicted\":%lu,\"stale_reused\":%lu,\"stale_invalid\":%lu,\"stale_unknown\":%lu,\"ack_min_ms\":%lu,\"ack_max_ms\":%lu,\"ack_p95_upper_ms\":%lu,\"ack_p99_upper_ms\":%lu,\"reject_stale\":%lu,\"reject_duplicate\":%lu,\"reject_low_diff\":%lu,\"reject_rate_limit\":%lu,\"reject_other\":%lu,\"disconnect_ack_silent\":%lu,\"disconnect_ack_stall\":%lu,\"disconnect_tcp\":%lu,\"disconnect_handshake\":%lu,\"disconnect_wifi\":%lu,\"rx_bytes\":%lu,\"rx_frames\":%lu,\"session_rx_bytes\":%lu,\"session_rx_frames\":%lu,\"rx_byte_age_ms\":%lu,\"rx_frame_age_ms\":%lu,\"rx_budget_hits\":%lu,\"rx_read_errors\":%lu,\"rx_partial_bytes\":%lu,\"rx_timeout_buffered\":%lu,\"rx_timeout_partial\":%lu,\"tx_frames\":%lu,\"tx_bytes\":%lu,\"tx_max_ms\":%lu,\"loop_max_gap_ms\":%lu,\"pool_loop_max_ms\":%lu,\"flush_max_ms\":%lu,\"loop_slow_count\":%lu,\"sample_missed\":%lu,\"internal_heap_free\":%lu,\"core0_matrix_ms_total\":%lu,\"core1_matrix_ms_total\":%lu,\"core0_matrix_count\":%lu,\"core1_matrix_count\":%lu,\"core0_hash_age_ms\":%lu,\"core1_hash_age_ms\":%lu,\"logger_skipped\":%lu,\"event_skipped\":%lu}",
    deviceId.c_str(),bootId.c_str(),fw.c_str(),profile.c_str(),modeName(mode.load()),(unsigned long long)s.sample_unix_s,s.uptime_s,(unsigned long)s.cpu_mhz,s.local_hps,s.pool_mhs,(unsigned long long)s.hashes,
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
    (unsigned long)s.rx_bytes,(unsigned long)s.rx_frames,(unsigned long)s.session_rx_bytes,(unsigned long)s.session_rx_frames,(unsigned long)s.rx_byte_age_ms,(unsigned long)s.rx_frame_age_ms,(unsigned long)s.rx_budget_hits,(unsigned long)s.rx_read_errors,(unsigned long)s.rx_partial_bytes,(unsigned long)s.rx_timeout_buffered,(unsigned long)s.rx_timeout_partial,(unsigned long)s.tx_frames,(unsigned long)s.tx_bytes,(unsigned long)s.tx_max_ms,(unsigned long)s.loop_max_gap_ms,(unsigned long)s.pool_loop_max_ms,(unsigned long)s.flush_max_ms,(unsigned long)s.loop_slow_count,(unsigned long)s.sample_missed,(unsigned long)s.internal_heap_free,(unsigned long)s.core0_matrix_ms_total,(unsigned long)s.core1_matrix_ms_total,(unsigned long)s.core0_matrix_count,(unsigned long)s.core1_matrix_count,(unsigned long)s.core0_hash_age_ms,(unsigned long)s.core1_hash_age_ms,(unsigned long)s.logger_skipped,(unsigned long)s.event_skipped);
}

inline void sendSnapshot(WebServer &server,bool download) {
  Snapshot s={};if(xQueuePeek(snapshots,&s,0)!=pdTRUE){server.send(503,"text/plain","Snapshot not ready");return;}
  char json[4608];const int len=formatSnapshotJson(s,json,sizeof(json));
  if(len<0 || (size_t)len>=sizeof(json)){server.send(500,"text/plain","Snapshot too large");return;}
  if(download)server.sendHeader("Content-Disposition","attachment; filename=pepew-device-statistics.json");
  server.send(200,"application/json",json);
}

inline int formatHistoryCsv(const Snapshot &s,char *buffer,size_t size){
  return snprintf(buffer,size,"%s,%s,%llu,%.3f,%.5f,%.7f,%.4f,%.4f,%llu,%llu,%llu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%llu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%llu,%.12g,%.12g,%.12g,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%ld,%u,%u,%u,%.5f,%.5f,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu",fw.c_str(),bootId.c_str(),(unsigned long long)s.sample_unix_s,s.uptime_s,s.local_hps,s.pool_mhs,s.core0_hps,s.core1_hps,(unsigned long long)s.hashes,(unsigned long long)s.core0_hashes,(unsigned long long)s.core1_hashes,(unsigned long)s.found,(unsigned long)s.submitted,(unsigned long)s.accepted,(unsigned long)s.rejected,(unsigned long)s.stale,(unsigned long)s.queue_dropped,(unsigned long)s.queue_depth,(unsigned long)s.ack_timeouts,(unsigned long)s.late_resolved,(unsigned long)s.abandoned,(unsigned long)s.inflight,(unsigned long)s.inflight_limit,(unsigned long)s.gap_ms,(unsigned long)s.ack_count,(unsigned long long)s.ack_latency_sum_ms,(unsigned long)s.ack_min_ms,(unsigned long)s.ack_max_ms,(unsigned long)s.ack_p95_upper_ms,(unsigned long)s.ack_p99_upper_ms,(unsigned long)s.stale_clean,(unsigned long)s.stale_session,(unsigned long)s.stale_evicted,(unsigned long)s.stale_reused,(unsigned long)s.stale_invalid,(unsigned long)s.stale_unknown,(unsigned long)s.reject_stale,(unsigned long)s.reject_duplicate,(unsigned long)s.reject_low_diff,(unsigned long)s.reject_rate_limit,(unsigned long)s.reject_other,(unsigned long)s.core0_found,(unsigned long)s.core1_found,(unsigned long)s.core0_accepted,(unsigned long)s.core1_accepted,(unsigned long)s.dual_reason,(unsigned long)s.dual_fallbacks,(unsigned long)s.reconnects,(unsigned long)s.wifi_reconnects,(unsigned long)s.disconnect_ack_silent,(unsigned long)s.disconnect_ack_stall,(unsigned long)s.disconnect_tcp,(unsigned long)s.disconnect_handshake,(unsigned long)s.disconnect_wifi,(unsigned long)s.notify_clean,(unsigned long)s.notify_keep,(unsigned long)s.tx_failures,(unsigned long)s.tx_lost_candidates,(unsigned long)s.queue_age_count,(unsigned long)s.queue_age_max_ms,(unsigned long long)s.queue_age_sum_ms,s.wire_diff,s.accepted_wire_diff_sum,s.rejected_wire_diff_sum,(unsigned long)s.heap_free,(unsigned long)s.heap_min,(unsigned long)s.psram_free,(unsigned long)s.max_alloc,(unsigned long)s.matrix_ms,(unsigned long)s.matrix_count,(unsigned long)s.last_job_ms,(unsigned long)s.last_hash_ms,(unsigned long)s.mining_stack_free,(unsigned long)s.cpu_mhz,(long)s.rssi_dbm,(unsigned)s.dual_requested,(unsigned)s.pool_connected,(unsigned)s.active,s.benchmark_hps,s.reference_hps,(unsigned long)s.rx_bytes,(unsigned long)s.rx_frames,(unsigned long)s.session_rx_bytes,(unsigned long)s.session_rx_frames,(unsigned long)s.rx_byte_age_ms,(unsigned long)s.rx_frame_age_ms,(unsigned long)s.rx_budget_hits,(unsigned long)s.rx_read_errors,(unsigned long)s.rx_partial_bytes,(unsigned long)s.rx_timeout_buffered,(unsigned long)s.rx_timeout_partial,(unsigned long)s.tx_frames,(unsigned long)s.tx_bytes,(unsigned long)s.tx_max_ms,(unsigned long)s.loop_max_gap_ms,(unsigned long)s.pool_loop_max_ms,(unsigned long)s.flush_max_ms,(unsigned long)s.loop_slow_count,(unsigned long)s.sample_missed,(unsigned long)s.internal_heap_free,(unsigned long)s.core0_matrix_ms_total,(unsigned long)s.core1_matrix_ms_total,(unsigned long)s.core0_matrix_count,(unsigned long)s.core1_matrix_count,(unsigned long)s.core0_hash_age_ms,(unsigned long)s.core1_hash_age_ms,(unsigned long)s.logger_skipped,(unsigned long)s.event_skipped);
}
inline void exportHistory(bool csv){
  if(!adminAccess())return;
  if(!historyLock){management->send(503,"text/plain","History unavailable");return;}
  PepewHistory<Snapshot>::Range range;
  xSemaphoreTake(historyLock,portMAX_DELAY);const bool pinned=history.pin(range);xSemaphoreGive(historyLock);
  if(!pinned){management->send(404,"text/plain","No recorded history");return;}
  management->sendHeader("Content-Disposition",csv?"attachment; filename=pepew-history.csv":"attachment; filename=pepew-history.jsonl");
  management->setContentLength(CONTENT_LENGTH_UNKNOWN);
  management->send(200,csv?"text/csv; charset=utf-8":"application/x-ndjson","");
  if(csv)management->sendContent("firmware,boot_id,sample_unix_s,uptime_s,local_hps,pool_mhs,core0_hps,core1_hps,hashes,core0_hashes,core1_hashes,found,submitted,accepted,rejected,stale,queue_dropped,queue_depth,ack_timeouts,late_resolved,abandoned,inflight,inflight_limit,gap_ms,ack_count,ack_latency_sum_ms,ack_min_ms,ack_max_ms,ack_p95_upper_ms,ack_p99_upper_ms,stale_clean,stale_session,stale_evicted,stale_reused,stale_invalid,stale_unknown,reject_stale,reject_duplicate,reject_low_diff,reject_rate_limit,reject_other,core0_found,core1_found,core0_accepted,core1_accepted,dual_reason,dual_fallbacks,reconnects,wifi_reconnects,disconnect_ack_silent,disconnect_ack_stall,disconnect_tcp,disconnect_handshake,disconnect_wifi,notify_clean,notify_keep,tx_failures,tx_lost_candidates,queue_age_count,queue_age_max_ms,queue_age_sum_ms,wire_diff,accepted_wire_diff_sum,rejected_wire_diff_sum,heap_free,heap_min,psram_free,max_alloc,matrix_ms,matrix_count,last_job_ms,last_hash_ms,mining_stack_free,cpu_mhz,rssi_dbm,dual_active,pool_connected,active,benchmark_hps,reference_hps,rx_bytes,rx_frames,session_rx_bytes,session_rx_frames,rx_byte_age_ms,rx_frame_age_ms,rx_budget_hits,rx_read_errors,rx_partial_bytes,rx_timeout_buffered,rx_timeout_partial,tx_frames,tx_bytes,tx_max_ms,loop_max_gap_ms,pool_loop_max_ms,flush_max_ms,loop_slow_count,sample_missed,internal_heap_free,core0_matrix_ms_total,core1_matrix_ms_total,core0_matrix_count,core1_matrix_count,core0_hash_age_ms,core1_hash_age_ms,logger_skipped,event_skipped\n");
  const uint32_t startedAt=millis();bool complete=true;
  char buffer[4608];
  for(uint64_t seq=range.first;seq<range.end;++seq){
    if(paused.load()||millis()-startedAt>=90000UL||!management->client().connected()){complete=false;break;}
    Snapshot s={};
    xSemaphoreTake(historyLock,portMAX_DELAY);const bool ok=history.read(seq,s);xSemaphoreGive(historyLock);
    if(!ok){complete=false;break;}
    const int len=csv?formatHistoryCsv(s,buffer,sizeof(buffer)):formatSnapshotJson(s,buffer,sizeof(buffer));
    if(len<0||size_t(len)+1>=sizeof(buffer)){complete=false;break;}
    buffer[len]='\n';buffer[len+1]=0;
    management->sendContent(buffer,size_t(len)+1);
    // Yield regularly to Wi-Fi, Stratum and the secondary mining worker.
    if((seq&7U)==7U)vTaskDelay(1);
  }
  xSemaphoreTake(historyLock,portMAX_DELAY);history.unpin();xSemaphoreGive(historyLock);
  if(complete&&!paused.load()&&management->client().connected())management->sendContent("");
  else management->client().stop(); // incomplete chunked response; no false success
}
inline void serveHistoryCsv(){exportHistory(true);}
inline void serveHistoryJsonl(){exportHistory(false);}
inline const char *eventName(uint8_t kind){
  switch(kind){case EV_CONNECT:return "CONNECT";case EV_NOTIFY:return "NOTIFY";case EV_SUBMIT:return "SUBMIT";case EV_ACK:return "ACK";case EV_TIMEOUT:return "TIMEOUT";case EV_LATE_ACK:return "LATE_ACK";case EV_UNMATCHED_ACK:return "UNMATCHED_ACK";case EV_DISCONNECT:return "DISCONNECT";case EV_TX_LOST:return "TX_LOST";case EV_RX_FRAME:return "RX_FRAME";case EV_TX_FRAME:return "TX_FRAME";case EV_RX_STATE:return "RX_STATE";case EV_PACE:return "PACE";case EV_LOOP_SLOW:return "LOOP_SLOW";default:return "UNKNOWN";}
}
inline void serveStratumEvents(){
  if(!adminAccess())return;
  if(!historyLock){management->send(503,"text/plain","History unavailable");return;}
  PepewHistory<StratumEvent>::Range range;
  xSemaphoreTake(historyLock,portMAX_DELAY);const bool pinned=stratumEvents.pin(range);xSemaphoreGive(historyLock);
  if(!pinned){management->send(404,"text/plain","No recorded Stratum events");return;}
  management->sendHeader("Content-Disposition","attachment; filename=pepew-stratum-events.csv");
  management->setContentLength(CONTENT_LENGTH_UNKNOWN);management->send(200,"text/csv; charset=utf-8","");
  management->sendContent("uptime_ms,event,request_id,generation,value,wire_diff,core,detail,session,sequence,aux1,aux2\n");
  const uint32_t began=millis();bool complete=true;char row[256];
  for(uint64_t seq=range.first;seq<range.end;++seq){
    if(paused.load()||millis()-began>=90000UL||!management->client().connected()){complete=false;break;}
    StratumEvent e={};
    xSemaphoreTake(historyLock,portMAX_DELAY);const bool ok=stratumEvents.read(seq,e);xSemaphoreGive(historyLock);
    if(!ok){complete=false;break;}
    const int n=snprintf(row,sizeof(row),"%llu,%s,%lu,%lu,%lu,%.12g,%u,%u,%lu,%lu,%lu,%lu\n",(unsigned long long)e.uptime_ms,eventName(e.kind),(unsigned long)e.request_id,(unsigned long)e.generation,(unsigned long)e.value,e.wire_diff,(unsigned)e.core,(unsigned)e.detail,(unsigned long)e.session,(unsigned long)e.sequence,(unsigned long)e.aux1,(unsigned long)e.aux2);
    if(n<0||size_t(n)>=sizeof(row)){complete=false;break;}
    management->sendContent(row,size_t(n));if((seq&15U)==15U)vTaskDelay(1);
  }
  xSemaphoreTake(historyLock,portMAX_DELAY);stratumEvents.unpin();xSemaphoreGive(historyLock);
  if(complete&&!paused.load()&&management->client().connected())management->sendContent("");else management->client().stop();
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
  if(historyLock){xSemaphoreTake(historyLock,portMAX_DELAY);history.clear();stratumEvents.clear();historySkipped.store(0);eventSkipped.store(0);xSemaphoreGive(historyLock);}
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
    ensureHistory();
    if(WiFi.getMode()!=WIFI_STA || WiFi.status()!=WL_CONNECTED || !privateAddress(WiFi.localIP())) {
      closeServer(management);vTaskDelay(pdMS_TO_TICKS(100));continue;
    }
    if(!management){
      management=new(std::nothrow) WebServer(80);
      if(management){management->collectHeaders(keys,1);management->on("/",HTTP_GET,serveHome);management->on("/login",HTTP_GET,loginPage);management->on("/login",HTTP_POST,loginSubmit);management->on("/login.js",HTTP_GET,loginScript);management->on("/logout",HTTP_POST,logout);management->on("/miner-mode",HTTP_POST,saveMiningMode);management->on("/snapshot.json",HTTP_GET,serveAdminSnapshot);management->on("/history.csv",HTTP_GET,serveHistoryCsv);management->on("/history.jsonl",HTTP_GET,serveHistoryJsonl);management->on("/stratum-events.csv",HTTP_GET,serveStratumEvents);management->on("/history/clear/review",HTTP_POST,reviewClearHistory);management->on("/history/clear",HTTP_POST,clearHistory);management->on("/panel.js",HTTP_GET,panelScript);management->on("/diagnostics",HTTP_POST,saveMode);management->on("/timezone",HTTP_GET,timezonePage);management->on("/timezone",HTTP_POST,saveTimezone);management->on("/timezone.js",HTTP_GET,timezoneScript);management->on("/setup",HTTP_POST,openSetup);management->on("/setup/confirm",HTTP_POST,confirmSetup);management->on("/reset",HTTP_POST,resetWarning);management->on("/reset/review",HTTP_POST,resetReview);management->on("/reset/confirm",HTTP_POST,resetConfirm);management->begin();}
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
  fw=version;profile=deviceProfile;networkName=ssid;poolName=poolHost;stratumPort=port;walletAddress=wallet;workerName=worker;timezoneName=zone;
  char id[17];snprintf(id,sizeof(id),"%012llx",(unsigned long long)ESP.getEfuseMac());deviceId=id;bootId=randomHex();csrf=randomHex();
  snapshots=xQueueCreate(1,sizeof(Snapshot));if(!snapshots)return;
  historyLock=xSemaphoreCreateMutex(); // failure disables history, not LAN or mining
  mode.store(saved<=DEBUG?saved:OFF);
  started.store(true);
  if(xTaskCreatePinnedToCore(task,"lan_diag",12288,nullptr,1,nullptr,0)!=pdPASS){
    started.store(false);vQueueDelete(snapshots);snapshots=nullptr;
    if(historyLock){vSemaphoreDelete(historyLock);historyLock=nullptr;}
  }
}
} // namespace LanDiagnostics
