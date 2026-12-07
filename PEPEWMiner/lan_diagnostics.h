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
#include <atomic>
#include <new>
#include "network_guard.h"

namespace LanDiagnostics {
enum Mode : uint8_t { OFF=0, ECO=1, NORMAL=2, DEBUG=3 };
struct Snapshot {
  double uptime_s, local_hps, pool_mhs, accepted_wire_diff_sum, rejected_wire_diff_sum, wire_diff;
  uint64_t hashes, ack_latency_sum_ms;
  uint32_t found, submitted, accepted, rejected, stale, queue_dropped, queue_depth;
  uint32_t ack_timeouts, unmatched_acks, abandoned, inflight, ack_count, gap_ms;
  uint32_t heap_free, heap_min, psram_free, max_alloc, reconnects, wifi_reconnects;
  uint32_t notify_clean, notify_keep, cpu_mhz, reset_reason, matrix_ms, matrix_count;
  uint32_t tx_failures, last_job_ms, last_hash_ms, mining_stack_free, pool_window_ms;
  int32_t rssi_dbm;
  bool pool_connected, fast, active, authorized;
};
static QueueHandle_t snapshots=nullptr;
static std::atomic<uint8_t> mode{OFF};
static std::atomic<bool> started{false}, paused{false};
static std::atomic<uint32_t> pauseEpoch{0}, acknowledgedEpoch{0};
static String adminPassword, apiToken, csrf, deviceId, bootId;
static String fw, profile, networkName, poolName, walletAddress, workerName;
static uint16_t stratumPort=0;
static WebServer *management=nullptr, *metrics=nullptr;

inline String randomHex() {
  char b[33];
  snprintf(b,sizeof(b),"%08lx%08lx%08lx%08lx",(unsigned long)esp_random(),
    (unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random());
  return String(b);
}
inline bool validCredentials(const String &password,const String &token) {
  return password.length()>=16 && password.length()<=64 &&
    pepewPrintable(password.c_str(),password.length()) && token.length()>=32 &&
    token.length()<=64 && pepewSafeIdentifier(token.c_str(),token.length()) && password!=token;
}
inline bool configureCredentials(const String &password,const String &token,bool disable) {
  if(!disable && !password.length() && !token.length())return true; // preserve current credentials
  if(!disable && !validCredentials(password,token))return false;
  Preferences p;
  if(!p.begin("pepewlan",false))return false;
  const String value=disable?String("disabled"):password+"\n"+token;
  bool ok=p.putUChar("mode",OFF)==sizeof(uint8_t);
  if(ok)ok=p.putString("auth",value)==value.length();
  p.end();return ok;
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
inline void publish(const Snapshot &s) {
  if(snapshots && started.load())xQueueOverwrite(snapshots,&s);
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
  s.sendHeader("Content-Security-Policy","default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
}
inline String escapeHtml(String s) {
  s.replace("&","&amp;");s.replace("<","&lt;");s.replace(">","&gt;");
  s.replace("\"","&quot;");s.replace("'","&#39;");return s;
}
inline bool adminAccess() {
  headers(*management);
  if(!localRequest(*management,80)){management->send(403,"text/plain","Local IPv4 only");return false;}
  if(!management->header("Authorization").startsWith("Digest ") || !management->authenticate("admin",adminPassword.c_str())) {
    management->requestAuthentication(DIGEST_AUTH,"PEPEW Clock","Authentication required");return false;
  }return true;
}
inline void serveHome() {
  if(!adminAccess())return;
  Snapshot s={};const bool ready=xQueuePeek(snapshots,&s,0)==pdTRUE;
  String html;html.reserve(3600);
  html=F("<!doctype html><html lang='en'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>PEPEW Clock LAN</title><style>body{background:#0c1420;color:#e8eef5;font:16px system-ui;margin:0;padding:20px}main{max-width:570px;margin:auto}section{background:#172438;border:1px solid #34465e;border-radius:16px;padding:18px;margin:12px 0}h1{color:#b9fa57;margin:0}h2{font-size:18px}dt{color:#a7bacd}dd{margin:0 0 10px;overflow-wrap:anywhere}select,button{font:inherit;padding:12px;border-radius:8px;margin:5px 0;max-width:100%}button{background:#b9fa57;border:0;color:#101927;font-weight:700}small{color:#a7bacd}nav a{color:#b9fa57;margin-right:12px}a{color:#b9fa57}</style><main><h1>PEPEW CLOCK</h1><p>Local Management &middot; ");
  html+=escapeHtml(fw);html+=F("</p><nav><a href='#overview'>Overview</a><a href='#settings'>Settings</a><a href='#diagnostics'>Diagnostics</a><a href='#system'>System</a></nav><section id='overview'><h2>Overview</h2>");
  if(ready) {
    html+=F("<dl><dt>Estimated pool rate</dt><dd>");html+=String(s.pool_mhs,3);html+=F(" MH/s</dd><dt>Physical rate</dt><dd>");
    html+=String(s.local_hps,2);html+=F(" H/s</dd><dt>Accepted / Rejected</dt><dd>");html+=String(s.accepted);html+=" / ";html+=String(s.rejected);
    html+=F("</dd><dt>Uptime (seconds)</dt><dd>");html+=String(s.uptime_s,0);html+=F("</dd><dt>Pool connected</dt><dd>");html+=(s.pool_connected?"Yes":"No");html+="</dd></dl>";
  } else html+=F("<p>Waiting for first snapshot.</p>");
  html+=F("</section><section id='settings'><h2>Settings (read only)</h2><dl><dt>Wi-Fi</dt><dd>");
  html+=escapeHtml(networkName);html+=F("</dd><dt>Wallet</dt><dd>");html+=escapeHtml(walletAddress);
  html+=F("</dd><dt>Pool</dt><dd>");html+=escapeHtml(poolName);html+=":";html+=String(stratumPort);
  html+=F("</dd><dt>Worker</dt><dd>");html+=escapeHtml(workerName);html+=F("</dd></dl><small>Change connection settings using the physical Setup AP.</small></section><section id='diagnostics'><h2>LAN Diagnostics</h2><p>Current mode: <strong>");
  const uint8_t current=mode.load();html+=modeName(current);
  html+=F("</strong></p><form method='post' action='/diagnostics'><input type='hidden' name='csrf' value='");html+=csrf;
  html+=F("'><label for='mode'>Monitoring mode</label><br><select id='mode' name='mode'>");
  const char *labels[]={"OFF - disabled","ECO - 60 seconds","NORMAL - 10 seconds","DEBUG - 1 second"};
  for(uint8_t i=0;i<4;i++){html+="<option value='";html+=String(i);html+="'";if(current==i)html+=" selected";html+=">";html+=labels[i];html+="</option>";}
  html+=F("</select><br><button type='submit'>Save &amp; Apply</button></form><small>Applies without restarting mining. HTTP on trusted LAN only; never forward ports. API uses the separate token set in Setup AP.</small>");
  if(current!=OFF){html+=F("<p>API: ");html+=WiFi.localIP().toString();html+=F(":8080/api/v1/metrics</p>");}
  html+=F("</section><section id='system'><h2>System</h2><dl><dt>Profile</dt><dd>");html+=escapeHtml(profile);
  html+=F("</dd><dt>Device ID</dt><dd>");html+=deviceId;html+=F("</dd><dt>IP</dt><dd>");html+=WiFi.localIP().toString();
  html+=F("</dd></dl><small>Security: individual admin password and API token; no Internet exposure. <a href='/'>Refresh</a></small></section></main></html>");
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
inline void serveMetrics() {
  headers(*metrics);
  if(!localRequest(*metrics,8080) || mode.load()==OFF){metrics->send(403,"text/plain","Unavailable");return;}
  if(!sameSecret(metrics->header("Authorization"),String("Bearer ")+apiToken)){metrics->send(401,"text/plain","Unauthorized");return;}
  static uint32_t last=0;static bool seen=false;const uint32_t now=millis();
  if(seen && now-last<500){metrics->send(429,"text/plain","Rate limited");return;}last=now;seen=true;
  Snapshot s={};if(xQueuePeek(snapshots,&s,0)!=pdTRUE){metrics->send(503,"text/plain","Snapshot not ready");return;}
  // All strings here are fixed firmware/profile labels or hex identifiers. No user credentials.
  char json[2400];
  const int len=snprintf(json,sizeof(json),
    "{\"schema\":1,\"device_id\":\"%s\",\"boot_id\":\"%s\",\"firmware\":\"%s\",\"profile\":\"%s\",\"mode\":\"%s\","
    "\"uptime_s\":%.3f,\"cpu_mhz\":%lu,\"local_hps\":%.5f,\"pool_mhs\":%.7f,\"hashes\":%llu,"
    "\"found\":%lu,\"submitted\":%lu,\"accepted\":%lu,\"rejected\":%lu,\"accepted_wire_diff_sum\":%.12g,\"rejected_wire_diff_sum\":%.12g,"
    "\"stale\":%lu,\"queue_dropped\":%lu,\"queue_depth\":%lu,\"ack_timeouts\":%lu,\"unmatched_acks\":%lu,\"abandoned\":%lu,\"inflight\":%lu,"
    "\"ack_count\":%lu,\"ack_latency_sum_ms\":%llu,\"wire_diff\":%.12g,\"gap_ms\":%lu,\"pace\":\"%s\",\"rssi_dbm\":%ld,"
    "\"heap_free\":%lu,\"heap_min\":%lu,\"psram_free\":%lu,\"max_alloc\":%lu,\"reconnects\":%lu,\"wifi_reconnects\":%lu,"
    "\"notify_clean\":%lu,\"notify_keep\":%lu,\"reset_reason\":%lu,\"pool_connected\":%s,\"active\":%s,\"authorized\":%s,"
    "\"matrix_ms\":%lu,\"matrix_count\":%lu,\"tx_failures\":%lu,\"last_job_ms\":%lu,\"last_hash_ms\":%lu,\"mining_stack_free\":%lu,\"pool_window_ms\":%lu}",
    deviceId.c_str(),bootId.c_str(),fw.c_str(),profile.c_str(),modeName(mode.load()),s.uptime_s,(unsigned long)s.cpu_mhz,s.local_hps,s.pool_mhs,(unsigned long long)s.hashes,
    (unsigned long)s.found,(unsigned long)s.submitted,(unsigned long)s.accepted,(unsigned long)s.rejected,s.accepted_wire_diff_sum,s.rejected_wire_diff_sum,
    (unsigned long)s.stale,(unsigned long)s.queue_dropped,(unsigned long)s.queue_depth,(unsigned long)s.ack_timeouts,(unsigned long)s.unmatched_acks,(unsigned long)s.abandoned,(unsigned long)s.inflight,
    (unsigned long)s.ack_count,(unsigned long long)s.ack_latency_sum_ms,s.wire_diff,(unsigned long)s.gap_ms,s.fast?"FAST":"SAFE",(long)s.rssi_dbm,
    (unsigned long)s.heap_free,(unsigned long)s.heap_min,(unsigned long)s.psram_free,(unsigned long)s.max_alloc,(unsigned long)s.reconnects,(unsigned long)s.wifi_reconnects,
    (unsigned long)s.notify_clean,(unsigned long)s.notify_keep,(unsigned long)s.reset_reason,s.pool_connected?"true":"false",s.active?"true":"false",s.authorized?"true":"false",
    (unsigned long)s.matrix_ms,(unsigned long)s.matrix_count,(unsigned long)s.tx_failures,(unsigned long)s.last_job_ms,(unsigned long)s.last_hash_ms,(unsigned long)s.mining_stack_free,(unsigned long)s.pool_window_ms);
  if(len<0 || (size_t)len>=sizeof(json)){metrics->send(500,"text/plain","Snapshot too large");return;}
  metrics->send(200,"application/json",json);
}
inline void closeServer(WebServer *&server) {
  if(server){server->stop();delete server;server=nullptr;}
}
inline void task(void*) {
  const char *keys[]={"Authorization"};
  for(;;) {
    if(paused.load()) {
      const uint32_t epoch=pauseEpoch.load();
      closeServer(metrics);closeServer(management);acknowledgedEpoch.store(epoch);
      vTaskDelay(pdMS_TO_TICKS(100));continue;
    }
    if(WiFi.getMode()!=WIFI_STA || WiFi.status()!=WL_CONNECTED || !privateAddress(WiFi.localIP())) {
      closeServer(metrics);closeServer(management);vTaskDelay(pdMS_TO_TICKS(100));continue;
    }
    if(!management){
      management=new(std::nothrow) WebServer(80);
      if(management){management->collectHeaders(keys,1);management->on("/",HTTP_GET,serveHome);management->on("/diagnostics",HTTP_POST,saveMode);management->begin();}
    }
    if(mode.load()==OFF)closeServer(metrics);
    else if(!metrics){
      metrics=new(std::nothrow) WebServer(8080);
      if(metrics){metrics->collectHeaders(keys,1);metrics->on("/api/v1/metrics",HTTP_GET,serveMetrics);metrics->begin();}
    }
    if(management)management->handleClient();
    if(metrics && mode.load()!=OFF)metrics->handleClient();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
inline void begin(const char *version,const char *deviceProfile,const String &ssid,const String &poolHost,uint16_t port,const String &wallet,const String &worker) {
  Preferences p;if(!p.begin("pepewlan",true))return;
  const String creds=p.getString("auth","");const uint8_t saved=p.getUChar("mode",OFF);p.end();
  const int sep=creds.indexOf('\n');if(sep<0)return;
  adminPassword=creds.substring(0,sep);apiToken=creds.substring(sep+1);
  if(!validCredentials(adminPassword,apiToken))return;
  fw=version;profile=deviceProfile;networkName=ssid;poolName=poolHost;stratumPort=port;walletAddress=wallet;workerName=worker;
  char id[17];snprintf(id,sizeof(id),"%012llx",(unsigned long long)ESP.getEfuseMac());deviceId=id;bootId=randomHex();csrf=randomHex();
  snapshots=xQueueCreate(1,sizeof(Snapshot));if(!snapshots)return;
  mode.store(saved<=DEBUG?saved:OFF);
  started.store(true);
  if(xTaskCreatePinnedToCore(task,"lan_diag",12288,nullptr,1,nullptr,0)!=pdPASS){
    started.store(false);vQueueDelete(snapshots);snapshots=nullptr;
  }
}
} // namespace LanDiagnostics
