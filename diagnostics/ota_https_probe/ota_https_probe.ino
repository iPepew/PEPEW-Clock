// PEPEW Clock OTA HTTPS diagnostic (ESP32-S3, Arduino-ESP32 3.3.13).
// Standalone USB test. Does not flash OTA or modify NVS.
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>

static const char* HOST = "raw.githubusercontent.com";
static const char* URL = "https://raw.githubusercontent.com/iPepew/PEPEW-Clock/main/ota/stable.json";

String ask(const char* label) {
  Serial.printf("\n%s (type then Enter): ", label);
  while (!Serial.available()) delay(20);
  String value = Serial.readStringUntil('\n');
  value.trim();
  return value;
}
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(120000);
  delay(1500);
  Serial.println("\n[TEST] PEPEW OTA HTTPS diagnostics - no firmware update");
  Serial.println("[TEST] Arduino ESP32 core 3.3.13, Serial 115200");
  String ssid = ask("Wi-Fi SSID");
  String pass = ask("Wi-Fi password");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  pass = ""; // password is not logged or persisted by this sketch
  Serial.print("\n[WIFI] connecting");
  for (int i = 0; i < 60 && WiFi.status() != WL_CONNECTED; ++i) {
    delay(500); Serial.print(".");
  }
  Serial.printf("\n[WIFI] status=%d IP=%s RSSI=%d freeHeap=%u maxAlloc=%u\n",
    (int)WiFi.status(), WiFi.localIP().toString().c_str(), WiFi.RSSI(),
    ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  if (WiFi.status() != WL_CONNECTED) return;

  IPAddress ip;
  bool dns = WiFi.hostByName(HOST, ip);
  Serial.printf("[DNS] ok=%d host=%s ip=%s\n", dns, HOST, ip.toString().c_str());
  if (!dns) return;

  WiFiClient tcp;
  uint32_t t = millis();
  bool connected = tcp.connect(HOST, 443, 8000);
  Serial.printf("[TCP] port=443 connected=%d elapsed=%lu ms\n", connected, (unsigned long)(millis()-t));
  tcp.stop();
  if (!connected) return;

  configTime(0, 0, "pool.ntp.org", "time.google.com");
  time_t now = time(nullptr);
  for (int i=0; i<30 && now<1700000000; ++i) {delay(500); now=time(nullptr);}
  Serial.printf("[TIME] unix=%ld synchronized=%d\n", (long)now, now>=1700000000);
  if (now < 1700000000) return;

  WiFiClientSecure tls;
  tls.useBuiltinCACertBundle(); // certificate validation is mandatory
  t=millis();
  bool tlsOk=tls.connect(HOST,443,8000);
  Serial.printf("[TLS] connected=%d elapsed=%lu ms freeHeap=%u maxAlloc=%u\n",
    tlsOk,(unsigned long)(millis()-t),ESP.getFreeHeap(),ESP.getMaxAllocHeap());
  if (!tlsOk) {
    char msg[256]={0};
    tls.lastError(msg,sizeof(msg));
    Serial.printf("[TLS] lastError=%s\n",msg);
    tls.stop();
    return;
  }
  tls.stop();

  WiFiClientSecure secure;
  secure.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(10000);
  t=millis();
  if (!http.begin(secure,URL)) {
    Serial.println("[HTTP] begin failed");
    return;
  }
  int code=http.GET();
  Serial.printf("[HTTP] GET code=%d elapsed=%lu ms contentLength=%d freeHeap=%u\n",
    code,(unsigned long)(millis()-t),http.getSize(),ESP.getFreeHeap());
  if(code==200) {
    String body=http.getString();
    Serial.printf("[HTTP] received=%u bytes; contains 1.5.5=%d\n",
      (unsigned)body.length(),body.indexOf("\"1.5.5\"")>=0);
    // Do not dump the full manifest: status and size are enough for diagnostics.
  } else {
    Serial.printf("[HTTP] error=%s\n",http.errorToString(code).c_str());
    char msg[256]={0};
    secure.lastError(msg,sizeof(msg));
    Serial.printf("[TLS] lastError=%s\n",msg);
  }
  http.end();
  Serial.println("[TEST] completed. Copy this log to ChatGPT.");
}
void loop() { delay(1000); }
