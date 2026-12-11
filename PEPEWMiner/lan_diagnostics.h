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
#include "web_theme.h"
#include "web_panel.h"
#include "web_login.h"
#include "lan_auth_crypto.h"
#include "pepew_timezone.h"

namespace LanDiagnostics {
enum Mode : uint8_t { OFF=0, ECO=1, NORMAL=2, DEBUG=3 };
struct Snapshot {
  double uptime_s, local_hps, pool_mhs, accepted_wire_diff_sum, rejected_wire_diff_sum, wire_diff;
  uint64_t hashes, ack_latency_sum_ms;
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
  int32_t rssi_dbm;
  bool pool_connected, fast, auto_pace, active, authorized;
};
static QueueHandle_t snapshots=nullptr;
static std::atomic<uint8_t> mode{OFF};
static std::atomic<int8_t> miningModeRequest{-1};
static std::atomic<bool> started{false}, paused{false}, resetRequested{false}, setupRequested{false}, timezoneChanged{false};
static String resetNonce;
static uint32_t resetNonceAt=0, lastAuthFailure=0;
static bool authFailed=false;
static String loginNonce,sessionToken;
static uint32_t loginNonceAt=0,loginPeer=0,sessionPeer=0,sessionBorn=0,sessionSeen=0;
static std::atomic<uint32_t> pauseEpoch{0}, acknowledgedEpoch{0};
static String adminPassword, apiToken, csrf, deviceId, bootId;
static String fw, profile, networkName, poolName, walletAddress, workerName, timezoneName;
static uint16_t stratumPort=0;
static WebServer *management=nullptr, *metrics=nullptr;

inline String randomHex() {
  char b[33];
  snprintf(b,sizeof(b),"%08lx%08lx%08lx%08lx",(unsigned long)esp_random(),
    (unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random());
  return String(b);
}
inline bool validCredentials(const String &password,const String &token) {
  return password.length()>=8 && password.length()<=64 &&
    pepewPrintable(password.c_str(),password.length()) && token.length()>=32 &&
    token.length()<=64 && pepewSafeIdentifier(token.c_str(),token.length()) && password!=token;
}
inline bool loadCredentials(String &password,String &token) {
  Preferences p;if(!p.begin("pepewlan",true))return false;
  const String creds=p.getString("auth","");p.end();
  const int sep=creds.indexOf('\n');if(sep<0)return false;
  password=creds.substring(0,sep);token=creds.substring(sep+1);return validCredentials(password,token);
}
inline bool configureCredentials(const String &password,const String &token,bool disable) {
  if(!disable && !password.length() && !token.length())return true;
  String oldPass,oldToken;const bool existing=loadCredentials(oldPass,oldToken);
  const String nextPass=password.length()?password:oldPass;
  const String nextToken=token.length()?token:oldToken;
  if(!disable && !validCredentials(nextPass,nextToken))return false;
  Preferences p;if(!p.begin("pepewlan",false))return false;
  const String value=disable?String("disabled"):nextPass+"\n"+nextToken;
  bool ok=true;if(disable || !existing)ok=p.putUChar("mode",OFF)==sizeof(uint8_t);
  if(ok)ok=p.putString("auth",value)==value.length();
  p.end();return ok;
}
inline bool validCredentialChange(const String &password,const String &token,bool disable) {
  if(disable || (!password.length() && !token.length()))return true;
  String oldPass,oldToken;loadCredentials(oldPass,oldToken);
  return validCredentials(password.length()?password:oldPass,token.length()?token:oldToken);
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
  s.sendHeader("Content-Security-Policy","default-src 'none'; style-src 'unsafe-inline'; script-src 'self'; connect-src 'self' https://pool.pepepow.net; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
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
  if(ready) {
    html+=F("<dl><dt>Estimated pool rate</dt><dd id='poolrate'>");html+=String(s.pool_mhs,3);html+=F(" MH/s</dd><dt>Physical rate</dt><dd id='physicalrate'>");
    html+=String(s.local_hps,2);html+=F(" H/s</dd><dt>Accepted / Rejected</dt><dd id='shares'>");html+=String(s.accepted);html+=" / ";html+=String(s.rejected);
    html+=F("</dd><dt>Uptime</dt><dd id='uptime'>");html+=String(s.uptime_s,0);html+=F("</dd><dt>Pool connected</dt><dd id='connected'>");html+=(s.pool_connected?"Yes":"No");html+="</dd></dl>";
  } else html+=F("<dl><dt>Estimated pool rate</dt><dd id='poolrate'>--</dd><dt>Physical rate</dt><dd id='physicalrate'>--</dd><dt>Accepted / Rejected</dt><dd id='shares'>--</dd><dt>Uptime</dt><dd id='uptime'>--</dd><dt>Pool connected</dt><dd id='connected'>--</dd></dl>");
  html+=F("<p id='live-status' role='status'>Snapshot</p><h3>Physical hashrate history</h3><canvas id='ratechart' width='480' height='140' style='width:100%;height:auto' aria-label='Recent physical hashrate'></canvas><small id='ratechart-note'>Browser session only; no writes to flash.</small><h3>Mining cores</h3><dl><dt>Mode</dt><dd id='core-mode'>--</dd><dt>Core 0 / Core 1 completed hashes</dt><dd id='core-count'>--</dd><dt>Core 0 / Core 1 rate (sample interval)</dt><dd id='core-rate'>--</dd><dt>Found / accepted per core</dt><dd id='core-shares'>--</dd><dt>Dual state</dt><dd id='dual-state'>--</dd></dl><h3>Share flow</h3><dl><dt>Found / submitted / accepted</dt><dd id='share-flow'>--</dd><dt>Local stale / queue dropped</dt><dd id='stale-flow'>--</dd><dt>Stale reasons (clean / session / eviction / reused / invalid / unknown)</dt><dd id='stale-reasons'>--</dd><dt>ACK timeouts / late resolved</dt><dd id='late-flow'>--</dd><dt>Inflight / limit · gap</dt><dd id='inflight-flow'>--</dd><dt>Queue wait mean / max</dt><dd id='queue-age'>--</dd><dt>Pool reconnects</dt><dd id='reconnect-flow'>--</dd><dt>ACK mean / p95 bound / p99 bound</dt><dd id='ack-stat'>--</dd><dt>Pool reject (stale / duplicate / low diff / limit / other)</dt><dd id='reject-reasons'>--</dd><dt>Disconnect (ACK silent / stall / TCP / handshake / Wi-Fi)</dt><dd id='disconnect-reasons'>--</dd></dl><form method='post' action='/miner-mode'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><div class='row'><button class='secondary' name='mode' value='dual'>Dual (auto)</button><button class='secondary' name='mode' value='single'>Single</button></div></form><small>Single is saved across restarts. Dual is subject to available memory and network health.</small><h3>Boot benchmark</h3><dl><dt>Reference / optimized</dt><dd id='bench'>--</dd><dt>Matrix / BLAKE3 / preparation</dt><dd id='bench-stage'>--</dd></dl><p><a href='/snapshot.json?download=1'>Download device statistics (JSON)</a></p><script src='/panel.js' defer></script>");
  html+=F("</section><section id='settings'><h2>Settings (read only)</h2><dl><dt>Wi-Fi</dt><dd>");
  html+=escapeHtml(networkName);html+=F("</dd><dt>Wallet</dt><dd>");html+=escapeHtml(walletAddress);
  html+=F("</dd><dt>Pool</dt><dd>");html+=escapeHtml(poolName);html+=":";html+=String(stratumPort);
  html+=F("</dd><dt>Worker</dt><dd>");html+=escapeHtml(workerName);html+=F("</dd><dt>Clock time zone</dt><dd>");html+=escapeHtml(timezoneName.length()?timezoneName:String("Europe/Moscow (legacy default)"));html+=F("</dd></dl><p><a href='/timezone'>Change time zone</a></p><small>Open the setup wizard to change Wi-Fi, wallet or pool.</small><form method='post' action='/setup'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='secondary'>Open Setup Wizard</button></form></section><section id='diagnostics'><h2>Monitoring</h2><p>Current mode: <strong>");
  const uint8_t current=mode.load();html+=modeName(current);
  html+=F("</strong></p><form method='post' action='/diagnostics'><input type='hidden' name='csrf' value='");html+=csrf;
  html+=F("'><fieldset><legend>Monitoring mode</legend>");
  const char *labels[]={"OFF - disabled","ECO - 60 seconds","NORMAL - 10 seconds","DEBUG - 1 second"};
  for(uint8_t i=0;i<4;i++){html+=F("<label class='choice'><input type='radio' name='mode' value='");html+=String(i);html+="'";if(current==i)html+=" checked";html+="> ";html+=labels[i];html+="</label>";}
  html+=F("</fieldset><button type='submit'>Save &amp; Apply</button></form><small>Applies without restarting mining. HTTP on trusted LAN only; never forward ports. Windows Monitor uses a separate key.</small><form method='post' action='/key'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='secondary'>View / change monitoring key</button></form>");
  if(poolName=="pool.pepepow.net" && walletAddress.length() && walletAddress.length()<=128 && pepewSafeIdentifier(walletAddress.c_str(),walletAddress.length())){
    html+=F("<p><button type='button' class='secondary' id='edison-download' data-wallet='");html+=escapeHtml(walletAddress);html+=F("'>Download Edison statistics (JSON)</button><small id='edison-status' role='status'>Manual request from your browser.</small><a target='_blank' rel='noopener noreferrer' href='https://pool.pepepow.net/api/miner/");html+=escapeHtml(walletAddress);html+=F("'>Open Edison API directly</a></p>");
  }
  if(current!=OFF){html+=F("<p>API: ");html+=WiFi.localIP().toString();html+=F(":8080/api/v1/metrics</p>");}
  html+=F("</section><section id='system'><h2>System</h2><dl><dt>Profile</dt><dd>");html+=escapeHtml(profile);
  html+=F("</dd><dt>Device ID</dt><dd>");html+=deviceId;html+=F("</dd><dt>IP</dt><dd>");html+=WiFi.localIP().toString();
  html+=F("</dd></dl><small>Security: individual access password and monitoring key; no Internet exposure. <a href='/'>Refresh</a></small><form method='post' action='/logout'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='secondary'>Logout</button></form></section><section><h2>Factory Reset</h2><p>Erase personal settings and return to the setup screen. Firmware and OTA protection are preserved.</p><form method='post' action='/reset'><input type='hidden' name='csrf' value='");html+=csrf;html+=F("'><button class='danger'>Factory Reset</button></form></section>");html+=pepewPageEnd();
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
  String h=pepewPage(title,fw.c_str());h+=F("<h2>");h+=title;h+=F("</h2><p class='notice'>");h+=message;h+=F("</p><a href='/'>Return to panel</a>");h+=pepewPageEnd();management->send(code,"text/html; charset=utf-8",h);
}
inline void timezonePage(){
  if(!adminAccess())return;
  String h=pepewPage("Clock time zone",fw.c_str());
  h+=F("<h2>Clock time zone</h2><p>Set the clock using your phone or choose a city. Seasonal rules apply where available. Fixed offsets do not adjust for daylight saving.</p><form method='post' action='/timezone'><input type='hidden' name='csrf' value='");h+=csrf;
  h+=F("'><label for='timezone'>Time zone</label><input id='timezone' name='timezone' list='zones' maxlength='64' required autocomplete='off' value='");h+=escapeHtml(timezoneName);
  h+=F("'><datalist id='zones'><option value='Europe/Moscow'><option value='Europe/London'><option value='America/New_York'><option value='Asia/Tokyo'><option value='UTC'></datalist><button type='button' class='secondary' id='phonezone'>Use phone time zone</button><button type='button' class='secondary' id='fixedzone'>Use phone UTC offset only</button><small id='tznotice' aria-live='polite'>Confirm the detected zone before saving.</small><button>Save &amp; Apply</button></form><p><a href='/'>Cancel</a></p><script src='/timezone.js'></script>");h+=pepewPageEnd();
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
  String h=pepewPage("Open Setup Wizard",fw.c_str());h+=F("<h2>Open Setup Wizard?</h2><p>Mining pauses. Connect to the temporary PEPEW Wi-Fi using the QR code on the display, or USB serial on a headless clock.</p><form method='post' action='/setup/confirm'><input type='hidden' name='csrf' value='");h+=csrf;h+=F("'><button>Open Setup</button></form><p><a href='/'>Cancel</a></p>");h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void confirmSetup(){
  if(!verifiedPost())return;
  localMessage(200,"Opening Setup Wizard","Reconnect to the temporary PEPEW Wi-Fi shown on the clock. Mining will pause until setup ends.");
  setupRequested.store(true);
}
inline void keyPage(bool changed=false){
  String h=pepewPage("Monitoring key",fw.c_str());
  h+=F("<h2>Monitoring key</h2><p>Copy this key into Windows Monitor. It does not change automatically.</p><input readonly value='");h+=escapeHtml(apiToken);h+=F("'>");
  if(changed)h+=F("<p class='notice'>New key saved. The old key no longer works. Update Windows Monitor now.</p>");
  h+=F("<form method='post' action='/key/rotate'><input type='hidden' name='csrf' value='");h+=csrf;h+=F("'><label class='choice'><input type='checkbox' name='confirm' value='1' required> I understand that Windows Monitor needs the new key.</label><button class='secondary'>Generate new key</button></form><p><a href='/'>Return to panel</a></p>");h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void viewKey(){if(verifiedPost())keyPage();}
inline void rotateKey(){
  if(!verifiedPost())return;
  if(management->arg("confirm")!="1"){localMessage(400,"Confirmation required","Confirm that you will update Windows Monitor.");return;}
  const String next=randomHex(), value=adminPassword+"\n"+next;
  Preferences p;if(!p.begin("pepewlan",false)){localMessage(500,"Storage error","The existing key has not been changed.");return;}
  const bool saved=p.putString("auth",value)==value.length();p.end();
  if(!saved){localMessage(500,"Storage error","The new key could not be saved.");return;}
  apiToken=next;keyPage(true);
}
inline void resetWarning(){
  if(!verifiedPost())return;
  resetNonce="";String h=pepewPage("Factory Reset",fw.c_str());
  h+=F("<h2>Factory Reset</h2><p class='notice error'>This will permanently remove Wi-Fi, wallet, pool, worker, time zone, access password, monitoring key and monitoring mode. Firmware, device profile and OTA protection remain.</p><form method='post' action='/reset/review'><input type='hidden' name='csrf' value='");h+=csrf;h+=F("'><label class='choice'><input type='checkbox' name='understood' value='1' required> I understand that my personal settings will be removed.</label><button class='danger'>Continue</button></form><p><a href='/'>Cancel</a></p>");h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void resetReview(){
  if(!verifiedPost())return;
  if(management->arg("understood")!="1"){localMessage(400,"Confirmation required","Return to Factory Reset and confirm the warning.");return;}
  resetNonce=randomHex();resetNonceAt=millis();
  String h=pepewPage("Confirm Factory Reset",fw.c_str());h+=F("<h2>Are you sure?</h2><p>Type RESET and confirm. Your device will restart and show the initial QR setup screen.</p><form method='post' action='/reset/confirm'><input type='hidden' name='csrf' value='");h+=csrf;h+=F("'><input type='hidden' name='nonce' value='");h+=resetNonce;h+=F("'><label>Type RESET</label><input name='confirm' required pattern='RESET' maxlength='5' autocomplete='off'><button class='danger'>Confirm Factory Reset</button></form><p><a href='/'>Cancel</a></p>");h+=pepewPageEnd();management->send(200,"text/html; charset=utf-8",h);
}
inline void resetConfirm(){
  if(!verifiedPost())return;
  if(resetNonce.length()!=32 || millis()-resetNonceAt>120000UL || !sameSecret(management->arg("nonce"),resetNonce) || management->arg("confirm")!="RESET"){
    resetNonce="";localMessage(400,"Confirmation expired","Return to Factory Reset and repeat the confirmation.");return;
  }
  resetNonce="";localMessage(202,"Factory Reset requested","The device will erase personal settings and restart. Wait for the Smart Setup screen on the display.");
  resetRequested.store(true);
}
inline void sendSnapshot(WebServer &server,bool download) {
  Snapshot s={};if(xQueuePeek(snapshots,&s,0)!=pdTRUE){server.send(503,"text/plain","Snapshot not ready");return;}
  // All strings here are fixed firmware/profile labels or hex identifiers. No user credentials.
  char json[3600];
  const int len=snprintf(json,sizeof(json),
    "{\"schema\":1,\"device_id\":\"%s\",\"boot_id\":\"%s\",\"firmware\":\"%s\",\"profile\":\"%s\",\"mode\":\"%s\","
    "\"uptime_s\":%.3f,\"cpu_mhz\":%lu,\"local_hps\":%.5f,\"pool_mhs\":%.7f,\"hashes\":%llu,"
    "\"found\":%lu,\"submitted\":%lu,\"accepted\":%lu,\"rejected\":%lu,\"accepted_wire_diff_sum\":%.12g,\"rejected_wire_diff_sum\":%.12g,"
    "\"stale\":%lu,\"queue_dropped\":%lu,\"queue_depth\":%lu,\"ack_timeouts\":%lu,\"unmatched_acks\":%lu,\"abandoned\":%lu,\"inflight\":%lu,"
    "\"ack_count\":%lu,\"ack_latency_sum_ms\":%llu,\"wire_diff\":%.12g,\"gap_ms\":%lu,\"pace\":\"%s\",\"rssi_dbm\":%ld,"
    "\"heap_free\":%lu,\"heap_min\":%lu,\"psram_free\":%lu,\"max_alloc\":%lu,\"reconnects\":%lu,\"wifi_reconnects\":%lu,"
    "\"notify_clean\":%lu,\"notify_keep\":%lu,\"reset_reason\":%lu,\"pool_connected\":%s,\"active\":%s,\"authorized\":%s,"
    "\"matrix_ms\":%lu,\"matrix_count\":%lu,\"tx_failures\":%lu,\"last_job_ms\":%lu,\"last_hash_ms\":%lu,\"mining_stack_free\":%lu,\"pool_window_ms\":%lu,\"benchmark_hps\":%.5f,\"reference_hps\":%.5f,\"bench_prepare_us\":%llu,\"bench_first_us\":%llu,\"bench_matrix_us\":%llu,\"bench_final_us\":%llu,\"core0_hashes\":%llu,\"core1_hashes\":%llu,\"dual_requested\":%s,\"dual_wanted\":%s,\"dual_reason\":%lu,\"dual_fallbacks\":%lu,\"core0_found\":%lu,\"core1_found\":%lu,\"core0_accepted\":%lu,\"core1_accepted\":%lu,\"core0_hps\":%.4f,\"core1_hps\":%.4f,\"late_resolved\":%lu,\"tx_lost_candidates\":%lu,\"inflight_limit\":%lu,\"queue_age_count\":%lu,\"queue_age_max_ms\":%lu,\"queue_age_sum_ms\":%llu,\"stale_clean\":%lu,\"stale_session\":%lu,\"stale_evicted\":%lu,\"stale_reused\":%lu,\"stale_invalid\":%lu,\"stale_unknown\":%lu,\"ack_min_ms\":%lu,\"ack_max_ms\":%lu,\"ack_p95_upper_ms\":%lu,\"ack_p99_upper_ms\":%lu,\"reject_stale\":%lu,\"reject_duplicate\":%lu,\"reject_low_diff\":%lu,\"reject_rate_limit\":%lu,\"reject_other\":%lu,\"disconnect_ack_silent\":%lu,\"disconnect_ack_stall\":%lu,\"disconnect_tcp\":%lu,\"disconnect_handshake\":%lu,\"disconnect_wifi\":%lu}",
    deviceId.c_str(),bootId.c_str(),fw.c_str(),profile.c_str(),modeName(mode.load()),s.uptime_s,(unsigned long)s.cpu_mhz,s.local_hps,s.pool_mhs,(unsigned long long)s.hashes,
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
    (unsigned long)s.disconnect_ack_silent,(unsigned long)s.disconnect_ack_stall,(unsigned long)s.disconnect_tcp,(unsigned long)s.disconnect_handshake,(unsigned long)s.disconnect_wifi);
  if(len<0 || (size_t)len>=sizeof(json)){server.send(500,"text/plain","Snapshot too large");return;}
  if(download)server.sendHeader("Content-Disposition","attachment; filename=pepew-device-statistics.json");
  server.send(200,"application/json",json);
}

inline void serveAdminSnapshot(){
  if(!adminAccess())return;
  static uint32_t last=0;static bool seen=false;const uint32_t now=millis();
  if(seen && now-last<1000U){management->send(429,"text/plain","Rate limited");return;}last=now;seen=true;
  sendSnapshot(*management,management->arg("download")=="1");
}
inline void panelScript(){
  if(!adminAccess())return;
  management->send(200,"application/javascript",FPSTR(PEPEW_PANEL_JS));
}
inline void serveMetrics() {
  headers(*metrics);
  if(!localRequest(*metrics,8080) || mode.load()==OFF){metrics->send(403,"text/plain","Unavailable");return;}
  if(!sameSecret(metrics->header("Authorization"),String("Bearer ")+apiToken)){metrics->send(401,"text/plain","Unauthorized");return;}
  static uint32_t last=0;static bool seen=false;const uint32_t now=millis();
  if(seen && now-last<500){metrics->send(429,"text/plain","Rate limited");return;}last=now;seen=true;
  sendSnapshot(*metrics,false);
}

inline void closeServer(WebServer *&server) {
  if(server){if(server==management)clearSession();server->stop();delete server;server=nullptr;}
}
inline void task(void*) {
  const char *keys[]={"Authorization","Cookie"};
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
      if(management){management->collectHeaders(keys,2);management->on("/",HTTP_GET,serveHome);management->on("/login",HTTP_GET,loginPage);management->on("/login",HTTP_POST,loginSubmit);management->on("/login.js",HTTP_GET,loginScript);management->on("/logout",HTTP_POST,logout);management->on("/miner-mode",HTTP_POST,saveMiningMode);management->on("/snapshot.json",HTTP_GET,serveAdminSnapshot);management->on("/panel.js",HTTP_GET,panelScript);management->on("/diagnostics",HTTP_POST,saveMode);management->on("/timezone",HTTP_GET,timezonePage);management->on("/timezone",HTTP_POST,saveTimezone);management->on("/timezone.js",HTTP_GET,timezoneScript);management->on("/setup",HTTP_POST,openSetup);management->on("/setup/confirm",HTTP_POST,confirmSetup);management->on("/key",HTTP_POST,viewKey);management->on("/key/rotate",HTTP_POST,rotateKey);management->on("/reset",HTTP_POST,resetWarning);management->on("/reset/review",HTTP_POST,resetReview);management->on("/reset/confirm",HTTP_POST,resetConfirm);management->begin();}
    }
    if(mode.load()==OFF)closeServer(metrics);
    else if(!metrics){
      metrics=new(std::nothrow) WebServer(8080);
      if(metrics){metrics->collectHeaders(keys,1);metrics->on("/api/v1/metrics",HTTP_GET,serveMetrics);metrics->begin();}
    }
    if(sessionToken.length() && (millis()-sessionSeen>=1800000U || millis()-sessionBorn>=28800000U)){sessionToken="";csrf="";}
    if(management)management->handleClient();
    if(metrics && mode.load()!=OFF)metrics->handleClient();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
inline void begin(const char *version,const char *deviceProfile,const String &ssid,const String &poolHost,uint16_t port,const String &wallet,const String &worker,const String &zone) {
  Preferences p;if(!p.begin("pepewlan",true))return;
  const String creds=p.getString("auth","");const uint8_t saved=p.getUChar("mode",OFF);p.end();
  const int sep=creds.indexOf('\n');if(sep<0)return;
  adminPassword=creds.substring(0,sep);apiToken=creds.substring(sep+1);
  if(!validCredentials(adminPassword,apiToken))return;
  fw=version;profile=deviceProfile;networkName=ssid;poolName=poolHost;stratumPort=port;walletAddress=wallet;workerName=worker;timezoneName=zone;
  char id[17];snprintf(id,sizeof(id),"%012llx",(unsigned long long)ESP.getEfuseMac());deviceId=id;bootId=randomHex();csrf=randomHex();
  snapshots=xQueueCreate(1,sizeof(Snapshot));if(!snapshots)return;
  mode.store(saved<=DEBUG?saved:OFF);
  started.store(true);
  if(xTaskCreatePinnedToCore(task,"lan_diag",12288,nullptr,1,nullptr,0)!=pdPASS){
    started.store(false);vQueueDelete(snapshots);snapshots=nullptr;
  }
}
} // namespace LanDiagnostics
