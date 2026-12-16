#include "cloud.h"
#include "config.h"
#include "protection.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <math.h>

// ------------------------------------------------------------- tiny flat-JSON helpers
// The server reply is a flat object such as {"ok":1,"cfg_ver":3,"v0uv":6.0,"cmd":"reset"}
static bool jnum(const String& body, const char* key, float& out) {
  String k = String("\"") + key + "\":";
  int p = body.indexOf(k);
  if (p < 0) return false;
  p += k.length();
  while (p < (int)body.length() && body[p] == ' ') p++;
  const char* s = body.c_str() + p;
  char* end = nullptr;
  float v = strtof(s, &end);
  if (end == s) return false;
  out = v;
  return true;
}

static bool jstr(const String& body, const char* key, String& out) {
  String k = String("\"") + key + "\":\"";
  int p = body.indexOf(k);
  if (p < 0) return false;
  p += k.length();
  int q = body.indexOf('"', p);
  if (q < 0) return false;
  out = body.substring(p, q);
  return true;
}

static String B(bool b) { return b ? "1" : "0"; }
static String N(float v, int d) { return isfinite(v) ? String(v, d) : String("null"); }

// ------------------------------------------------------------- build the report
static String buildPayload(const Snapshot& s, const Config& c) {
  String j;
  j.reserve(1200);
  j += "{\"fw\":\"" FW_VERSION "\",\"cfg_ver\":" + String((unsigned long)c.cloudVer);

  j += ",\"v\":[";
  for (int k = 0; k < NUM_V; k++) { if (k) j += ","; j += N(s.volt[k].cur, 3); }
  j += "],\"i\":[";
  for (int k = 0; k < NUM_I; k++) { if (k) j += ","; j += N(s.curr[k].cur, 4); }
  j += "],\"w\":[";
  for (int k = 0; k < NUM_V; k++) { if (k) j += ","; j += N(s.watt[k].cur, 3); }
  j += "],\"t\":[";
  for (int k = 0; k < NUM_T; k++) {
    if (k) j += ",";
    j += (s.tSensor[k] || !s.temp[k].seen) ? String("null") : N(s.temp[k].cur, 2);
  }
  j += "],\"d\":[";
  for (int k = 0; k < NUM_DOOR; k++) { if (k) j += ","; j += B(s.doorOpen[k]); }
  j += "],\"ir\":" + String(s.irMv[0]);
  j += ",\"emg\":" + String((int)s.emergency) + ",\"lock\":" + B(s.lockdown);

  j += ",\"alarms\":[";
  bool first = true;
  auto add = [&](const String& a) { if (!first) j += ","; j += "\"" + a + "\""; first = false; };
  for (int k = 0; k < NUM_V; k++) {
    if (s.vFault[k] == 1) add("V" + String(k + 1) + "_UNDER");
    if (s.vFault[k] == 2) add("V" + String(k + 1) + "_OVER");
  }
  for (int k = 0; k < NUM_I; k++) if (s.ocFault[k]) add("I" + String(k + 1) + "_OC");
  for (int k = 0; k < NUM_T; k++) {
    if (s.tFault[k]) add("T" + String(k + 1) + "_HOT");
    if (s.tSensor[k]) add("T" + String(k + 1) + "_SENSOR");
  }
  for (int k = 0; k < NUM_DOOR; k++) if (s.magFault[k]) add("DOOR" + String(k + 1));
  for (int k = 0; k < NUM_IR; k++) if (s.fireLatched[k]) { add("FIRE"); break; }
  if (s.emergency) add("EMERGENCY");
  if (s.lockdown) add("LOCKDOWN");
  j += "]";

  // the limits the device is actually using now
  j += ",\"cfg\":{";
  for (int k = 0; k < NUM_V; k++) {
    String n = String(k);
    j += "\"v" + n + "en\":" + B(c.v[k].en) + ",\"v" + n + "uv\":" + N(c.v[k].uv, 2) + ",\"v" + n + "ov\":" + N(c.v[k].ov, 2);
    j += ",\"i" + n + "en\":" + B(c.i[k].en) + ",\"i" + n + "oc\":" + N(c.i[k].oc, 2);
    j += ",\"w" + n + "lim\":" + N(c.wlim[k], 1);
    j += ",\"t" + n + "en\":" + B(c.t[k].en) + ",\"t" + n + "hi\":" + N(c.t[k].hi, 1) + ",";
  }
  for (int k = 0; k < NUM_DOOR; k++) {
    String n = String(k);
    j += "\"d" + n + "en\":" + B(c.d[k].en) + ",\"d" + n + "trip\":" + String(c.d[k].trip) + ",";
  }
  j += "\"ir\":" + String(c.irThr) + "}}";
  return j;
}

// ------------------------------------------------------------- apply the server reply
static void applyResponse(const String& body) {
  float ver;
  if (jnum(body, "cfg_ver", ver)) {
    Config c;
    protectionGetConfig(c);
    uint32_t sv = (uint32_t)ver;
    if (sv > c.cloudVer) {                       // newer limits available
      float x;
      for (int k = 0; k < NUM_V; k++) {
        String n = String(k);
        if (jnum(body, ("v" + n + "en").c_str(), x))  c.v[k].en = x != 0;
        if (jnum(body, ("v" + n + "uv").c_str(), x))  c.v[k].uv = x;
        if (jnum(body, ("v" + n + "ov").c_str(), x))  c.v[k].ov = x;
        if (jnum(body, ("i" + n + "en").c_str(), x))  c.i[k].en = x != 0;
        if (jnum(body, ("i" + n + "oc").c_str(), x))  c.i[k].oc = x;
        if (jnum(body, ("w" + n + "lim").c_str(), x)) c.wlim[k] = x;
        if (jnum(body, ("t" + n + "en").c_str(), x))  c.t[k].en = x != 0;
        if (jnum(body, ("t" + n + "hi").c_str(), x))  c.t[k].hi = x;
      }
      for (int k = 0; k < NUM_DOOR; k++) {
        String n = String(k);
        if (jnum(body, ("d" + n + "en").c_str(), x))   c.d[k].en = x != 0;
        if (jnum(body, ("d" + n + "trip").c_str(), x)) c.d[k].trip = (int)x;
      }
      if (jnum(body, "ir", x)) c.irThr = (int)x;
      c.cloudVer = sv;
      if (protectionSetConfig(c)) Serial.printf("cloud: applied limits version %lu\n", (unsigned long)sv);
      else Serial.println("cloud: limits refused (lockdown), will retry");
    }
  }
  String cmd;
  if (jstr(body, "cmd", cmd)) {
    Serial.printf("cloud: command '%s'\n", cmd.c_str());
    if (cmd == "reset") protectionReset();
    else if (cmd == "clear_minmax") protectionResetMinMax(MM_ALL, -1);
    else if (cmd == "emergency") protectionEmergency();
  }
}

// ------------------------------------------------------------- HTTP
static int postReport(const String& payload, String& reply) {
  HTTPClient http;
  WiFiClientSecure secure;
  WiFiClient plain;
  if (strncmp(CLOUD_URL, "https", 5) == 0) {
    secure.setInsecure();               // no certificate check (student project); see docs/SECURITY note
    http.begin(secure, CLOUD_URL);
  } else {
    http.begin(plain, CLOUD_URL);
  }
  http.setTimeout(8000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Key", CLOUD_DEVICE_KEY);
  int code = http.POST(payload);
  if (code == 200) reply = http.getString();
  http.end();
  return code;
}

static void cloudTask(void*) {
  vTaskDelay(pdMS_TO_TICKS(8000));      // let Wi-Fi come up
  uint32_t okCount = 0, failCount = 0;
  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      Snapshot s;
      Config c;
      protectionGetSnapshot(s);
      protectionGetConfig(c);
      String reply;
      int code = postReport(buildPayload(s, c), reply);
      if (code == 200) { okCount++; applyResponse(reply); }
      else { failCount++; Serial.printf("cloud: report failed (HTTP %d), ok=%lu fail=%lu\n", code, (unsigned long)okCount, (unsigned long)failCount); }
    }
    vTaskDelay(pdMS_TO_TICKS(CLOUD_INTERVAL_MS));
  }
}

void cloudBegin() {
  if (strlen(CLOUD_URL) == 0) { Serial.println("cloud: disabled (CLOUD_URL empty)"); return; }
  xTaskCreate(cloudTask, "cloud", 12288, nullptr, 1, nullptr);
}
