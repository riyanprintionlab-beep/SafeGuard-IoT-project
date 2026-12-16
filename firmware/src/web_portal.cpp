#include "web_portal.h"
#include "config.h"
#include "protection.h"
#include "web_page.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <math.h>

static WebServer server(80);

static String B(bool b) { return b ? "true" : "false"; }

static bool auth() {
#if WEB_AUTH_ENABLED
  if (!server.authenticate(WEB_USER, WEB_PASS)) {
    server.requestAuthentication();
    return false;
  }
#endif
  return true;
}

static void handleRoot() {
  if (!auth()) return;
  server.send_P(200, "text/html", INDEX_HTML);
}

// ------------------------------------------------- colour class of a number
// 0 = normal (white), 1 = near a limit (yellow), 2 = on / over a limit (red)
enum { K_VOLT = 0, K_CURR = 1, K_WATT = 2, K_TEMP = 3 };

static int cls(int kind, int idx, float val, const Config& c) {
  const float W = WARN_FRAC;
  switch (kind) {
    case K_VOLT: {
      const VoltCfg& x = c.v[idx];
      if (!x.en) return 0;
      if (val <= x.uv || val >= x.ov) return 2;
      if (val <= x.uv * (1.0f + W) || val >= x.ov * (1.0f - W)) return 1;
      return 0;
    }
    case K_CURR: {
      const CurrCfg& x = c.i[idx];
      if (!x.en) return 0;
      if (val >= x.oc) return 2;
      if (val >= x.oc * (1.0f - W)) return 1;
      return 0;
    }
    case K_WATT: {
      float lim = c.wlim[idx];
      if (lim <= 0) return 0;
      if (val >= lim) return 2;
      if (val >= lim * (1.0f - W)) return 1;
      return 0;
    }
    case K_TEMP: {
      const TempCfg& x = c.t[idx];
      if (!x.en) return 0;
      if (val >= x.hi) return 2;
      if (val >= x.hi - W * fabsf(x.hi)) return 1;
      return 0;
    }
  }
  return 0;
}

// {"x":live,"c":class,"mn":min,"cn":class,"mx":max,"cx":class}   (null when not available)
static String stat(const Stat& s, int kind, int idx, int dec, const Config& c, bool liveOk = true) {
  String j = "\"x\":";
  j += (liveOk && s.seen) ? String(s.cur, dec) : String("null");
  j += ",\"c\":" + String(liveOk && s.seen ? cls(kind, idx, s.cur, c) : 0);
  j += ",\"mn\":";
  j += s.has ? String(s.mn, dec) : String("null");
  j += ",\"cn\":" + String(s.has ? cls(kind, idx, s.mn, c) : 0);
  j += ",\"mx\":";
  j += s.has ? String(s.mx, dec) : String("null");
  j += ",\"cx\":" + String(s.has ? cls(kind, idx, s.mx, c) : 0);
  return j;
}

// ----------------------------------------------------------------- status
static void handleStatus() {
  if (!auth()) return;
  Snapshot s;
  Config c;
  protectionGetSnapshot(s);
  protectionGetConfig(c);

  String j;
  j.reserve(2400);
  j += "{\"up\":" + String((unsigned long)s.uptime);
  j += ",\"emg\":" + String((int)s.emergency);
  j += ",\"lock\":" + B(s.lockdown);
  j += ",\"fault\":" + B(s.anyFault);
  j += ",\"relay\":" + B(s.relayClosed);
  j += ",\"sta\":" + B(WiFi.status() == WL_CONNECTED);
  j += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
  j += ",\"apip\":\"" + WiFi.softAPIP().toString() + "\"";

  j += ",\"v\":[";
  for (int k = 0; k < NUM_V; k++) {
    if (k) j += ",";
    j += "{" + stat(s.volt[k], K_VOLT, k, 2, c) + ",\"f\":" + String((int)s.vFault[k]) + "}";
  }
  j += "],\"i\":[";
  for (int k = 0; k < NUM_I; k++) {
    if (k) j += ",";
    j += "{" + stat(s.curr[k], K_CURR, k, 3, c) + ",\"f\":" + B(s.ocFault[k]) + "}";
  }
  j += "],\"w\":[";
  for (int k = 0; k < NUM_V; k++) {
    if (k) j += ",";
    j += "{" + stat(s.watt[k], K_WATT, k, 2, c) + "}";
  }
  j += "],\"t\":[";
  for (int k = 0; k < NUM_T; k++) {
    if (k) j += ",";
    j += "{" + stat(s.temp[k], K_TEMP, k, 1, c, !s.tSensor[k]) + ",\"f\":" + B(s.tFault[k]) +
         ",\"s\":" + B(s.tSensor[k]) + "}";
  }
  j += "],\"d\":[";
  for (int k = 0; k < NUM_DOOR; k++) {
    if (k) j += ",";
    j += "{\"hd\":" + String(s.hallDelta[k]) + ",\"open\":" + B(s.doorOpen[k]) + ",\"f\":" + B(s.magFault[k]) + "}";
  }
  j += "],\"ir\":[";
  for (int k = 0; k < NUM_IR; k++) {
    if (k) j += ",";
    j += "{\"mv\":" + String(s.irMv[k]) + ",\"live\":" + B(s.fireLive[k]) + ",\"f\":" + B(s.fireLatched[k]) + "}";
  }
  j += "]}";
  server.send(200, "application/json", j);
}

// ----------------------------------------------------------------- config
static void handleConfigGet() {
  if (!auth()) return;
  Config c;
  protectionGetConfig(c);
  String j;
  j.reserve(900);
  j += "{\"v\":[";
  for (int k = 0; k < NUM_V; k++) {
    if (k) j += ",";
    j += "{\"en\":" + B(c.v[k].en) + ",\"uv\":" + String(c.v[k].uv, 2) + ",\"ov\":" + String(c.v[k].ov, 2) + "}";
  }
  j += "],\"i\":[";
  for (int k = 0; k < NUM_I; k++) {
    if (k) j += ",";
    j += "{\"en\":" + B(c.i[k].en) + ",\"oc\":" + String(c.i[k].oc, 2) + "}";
  }
  j += "],\"w\":[";
  for (int k = 0; k < NUM_V; k++) {
    if (k) j += ",";
    j += String(c.wlim[k], 1);
  }
  j += "],\"t\":[";
  for (int k = 0; k < NUM_T; k++) {
    if (k) j += ",";
    j += "{\"en\":" + B(c.t[k].en) + ",\"hi\":" + String(c.t[k].hi, 1) + "}";
  }
  j += "],\"d\":[";
  for (int k = 0; k < NUM_DOOR; k++) {
    if (k) j += ",";
    j += "{\"en\":" + B(c.d[k].en) + ",\"trip\":" + String(c.d[k].trip) + "}";
  }
  j += "],\"ir\":" + String(c.irThr) + "}";
  server.send(200, "application/json", j);
}

static void bad() { server.send(400, "text/plain", "invalid values"); }

// POST /api/cfg   m=volt|curr|watt|temp|door|fire  + that module's fields only
static void handleConfigPost() {
  if (!auth()) return;
  String m = server.arg("m");
  Config c;
  protectionGetConfig(c);

  if (m == "volt") {
    for (int k = 0; k < NUM_V; k++) {
      String n = String(k);
      if (server.hasArg("en" + n)) c.v[k].en = server.arg("en" + n).toInt() != 0;
      if (server.hasArg("uv" + n)) c.v[k].uv = server.arg("uv" + n).toFloat();
      if (server.hasArg("ov" + n)) c.v[k].ov = server.arg("ov" + n).toFloat();
      if (c.v[k].uv < 0 || c.v[k].ov > 32 || c.v[k].uv >= c.v[k].ov) { bad(); return; }
    }
  } else if (m == "curr") {
    for (int k = 0; k < NUM_I; k++) {
      String n = String(k);
      if (server.hasArg("en" + n)) c.i[k].en = server.arg("en" + n).toInt() != 0;
      if (server.hasArg("oc" + n)) c.i[k].oc = server.arg("oc" + n).toFloat();
      if (c.i[k].oc <= 0 || c.i[k].oc > 5) { bad(); return; }
    }
  } else if (m == "watt") {
    for (int k = 0; k < NUM_V; k++) {
      String n = String(k);
      if (server.hasArg("wl" + n)) c.wlim[k] = server.arg("wl" + n).toFloat();
      if (c.wlim[k] < 0 || c.wlim[k] > 1000) { bad(); return; }
    }
  } else if (m == "temp") {
    for (int k = 0; k < NUM_T; k++) {
      String n = String(k);
      if (server.hasArg("en" + n)) c.t[k].en = server.arg("en" + n).toInt() != 0;
      if (server.hasArg("hi" + n)) c.t[k].hi = server.arg("hi" + n).toFloat();
      if (c.t[k].hi < -40 || c.t[k].hi > 150) { bad(); return; }
    }
  } else if (m == "door") {
    for (int k = 0; k < NUM_DOOR; k++) {
      String n = String(k);
      if (server.hasArg("en" + n))   c.d[k].en = server.arg("en" + n).toInt() != 0;
      if (server.hasArg("trip" + n)) c.d[k].trip = server.arg("trip" + n).toInt();
      if (c.d[k].trip < 5 || c.d[k].trip > 1500) { bad(); return; }
    }
  } else if (m == "fire") {
    if (server.hasArg("ir")) c.irThr = server.arg("ir").toInt();
    if (c.irThr < 5 || c.irThr > 3000) { bad(); return; }
  } else {
    bad();
    return;
  }

  if (!protectionSetConfig(c)) { server.send(403, "text/plain", "lockdown"); return; }
  server.send(200, "text/plain", "OK");
}

// POST /api/cal   m=volt|curr|temp|door  ch=N  act=gain|zero|baseline  val=measured value
static void handleCal() {
  if (!auth()) return;
  String m = server.arg("m");
  String a = server.arg("act");
  int ch = server.arg("ch").toInt();
  float val = server.arg("val").toFloat();
  int rc = OP_BAD;
  if (m == "volt" && a == "gain")          rc = protectionCalVolt(ch, val);
  else if (m == "curr" && a == "zero")     rc = protectionCalCurrZero(ch);
  else if (m == "curr" && a == "gain")     rc = protectionCalCurrGain(ch, val);
  else if (m == "temp" && a == "gain")     rc = protectionCalTemp(ch, val);
  else if (m == "door" && a == "baseline") rc = protectionCalDoors();
  server.send(rc == OP_OK ? 200 : (rc == OP_LOCKED ? 403 : 400), "text/plain", "");
}

// POST /api/mm   m=all|volt|curr|watt|temp   ch=N (optional, default all channels)
static void handleMinMax() {
  if (!auth()) return;
  String m = server.arg("m");
  int ch = server.hasArg("ch") ? server.arg("ch").toInt() : -1;
  int which = -1;
  if (m == "all") which = MM_ALL;
  else if (m == "volt") which = MM_VOLT;
  else if (m == "curr") which = MM_CURR;
  else if (m == "watt") which = MM_WATT;
  else if (m == "temp") which = MM_TEMP;
  if (which < 0) { bad(); return; }
  protectionResetMinMax(which, ch);
  server.send(200, "text/plain", "OK");
}

static void handleReset() {
  if (!auth()) return;
  server.send(protectionReset() ? 200 : 403, "text/plain", "");
}

static void handleEmergency() {
  if (!auth()) return;
  protectionEmergency();
  server.send(200, "text/plain", "OK");
}

void webBegin() {
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_AP_STA);                 // own hotspot AND local-WiFi client
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setTxPower(WIFI_POWER_11dBm);      // lower radio current peaks
  Serial.printf("AP  \"%s\"  http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

  if (strlen(STA_SSID) > 0) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(STA_SSID, STA_PASS);
    Serial.printf("Connecting to \"%s\" (non-blocking)...\n", STA_SSID);
  }

  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/config", HTTP_GET, handleConfigGet);
  server.on("/api/cfg", HTTP_POST, handleConfigPost);
  server.on("/api/cal", HTTP_POST, handleCal);
  server.on("/api/mm", HTTP_POST, handleMinMax);
  server.on("/api/reset", HTTP_POST, handleReset);
  server.on("/api/emergency", HTTP_POST, handleEmergency);
  server.begin();
}

void webLoop() {
  server.handleClient();

  static bool wasUp = false;
  bool up = WiFi.status() == WL_CONNECTED;
  if (up && !wasUp) Serial.printf("WiFi connected: http://%s\n", WiFi.localIP().toString().c_str());
  wasUp = up;
}
